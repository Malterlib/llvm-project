//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "FlowEngine.h"
#include "TypeSummary.h"

namespace clang::tidy::malterlib::flow {

EEngine engineOf(llvm::StringRef Text) {
  if (Text == "new")
    return EEngine::New;
  if (Text == "both")
    return EEngine::Both;
  return EEngine::Old;
}

const Decl *ownerOf(const CRoot &Root) {
  switch (Root.Kind) {
  case ERootKind::Function:
  case ERootKind::Lambda:
    return Root.Function;
  case ERootKind::VariableInitializer:
    return Root.Variable;
  case ERootKind::DefaultArgument:
    return Root.Parameter;
  case ERootKind::DefaultInitializer:
    return Root.Field;
  case ERootKind::Block:
    return Root.Block ? Root.Block->getBlockDecl() : nullptr;
  case ERootKind::ObjCMethod:
    return Root.Method;
  }
  return nullptr;
}

/// The defaults' roots, lowered and solved once each when a use asks or the
/// run reaches them (SOLVER.md §6); each verified as it is solved.
class CFlowEngine::CDefaults : public CDefaultSolutions {
public:
  CDefaults(CFlowEngine &Engine) : Engine(Engine) {}

  void add(const CRoot &Root) { Roots.try_emplace(Root.Default, Root); }

  const CFlowSolver *solutionOfDefault(const Decl *Declared,
                                       const void *Key) override {
    const std::optional<CRoot> Root = defaultRootOf(Declared, Key);
    if (!Root)
      return nullptr;
    add(*Root);
    return solutionOf(Key);
  }

  const CFlowSolver *solutionOf(const void *Key) override {
    const auto It = Roots.find(Key);
    if (It == Roots.end())
      return nullptr;
    CEntry &Entry = It->second;
    if (Entry.bStarted)
      return Entry.Solver.get();
    Entry.bStarted = true;
    Entry.IR = lowerRoot(Entry.Root, Engine.Context, Engine.Lowering);
    if (!Entry.IR)
      return nullptr;
    auto Solver = std::make_unique<CFlowSolver>(*Entry.IR, Engine.Context,
                                                Engine.Contracts, *this);
    if (Report && (!Wanted || Wanted(Entry.Root)))
      verifyRows(Engine.Rows, *Solver, Engine.Context, Engine.Types, Report,
                 &Engine.Credits);
    Solver->solve();
    Solver->release();
    Entry.Solver = std::move(Solver);
    return Entry.Solver.get();
  }

  std::function<bool(const CRoot &)> Wanted;
  std::function<void(const CRowFinding &)> Report;

private:
  struct CEntry {
    CEntry(const CRoot &Root) : Root(Root) {}
    CRoot Root;
    bool bStarted = false;
    std::unique_ptr<CFunctionIR> IR;
    std::unique_ptr<CFlowSolver> Solver;
  };
  CFlowEngine &Engine;
  llvm::DenseMap<const void *, CEntry> Roots;
};

CFlowEngine::CFlowEngine(ASTContext &Context, llvm::ArrayRef<CRow> Rows,
                         llvm::ArrayRef<llvm::StringRef> FutureTypes)
    : Context(Context), Rows(Rows),
      OwnTypes(std::make_unique<CTypeSummary>(Context)),
      Contracts(Rows, OwnTypes.get(), FutureTypes, &Credits),
      Defaults(std::make_unique<CDefaults>(*this)) {
  Types = OwnTypes.get();
}

CFlowEngine::~CFlowEngine() = default;

/// Whether a rule of \p Rows needs the body of the refused root \p Refused
/// (CONTRACTS.md §5.14): a declaration it refers to, or a parameter of a
/// function it names, or a member of a class of what it evaluates or
/// declares, carries an annotation the rows are of.
static bool needsBody(llvm::ArrayRef<CRow> Rows, const CRefusal &Refused) {
  auto Carried = [&](const Decl *Declared) {
    for (const CRow &Row : Rows)
      if (carries(Declared, Row.Annotation))
        return true;
    return false;
  };
  for (const Decl *Declared : Refused.Referred) {
    if (Carried(Declared))
      return true;
    if (const auto *Function = dyn_cast<FunctionDecl>(Declared))
      for (const ParmVarDecl *Parameter : Function->parameters())
        if (Carried(Parameter))
          return true;
  }
  for (const CXXRecordDecl *Class : Refused.Classes)
    if (anyMember(Class, Carried))
      return true;
  return false;
}

void CFlowEngine::run(std::function<bool(const CRoot &)> Wanted,
                      std::function<void(const CRowFinding &)> Report,
                      std::function<void(const CRefusedRoot &)> Refused) {
  if (bRun)
    return;
  bRun = true;
  Defaults->Wanted = Wanted;
  Defaults->Report = Report;
  const std::vector<CRoot> Roots = rootsOf(Context, nullptr, true);
  for (const CRoot &Root : Roots)
    if (Root.Default)
      Defaults->add(Root);
  for (const CRoot &Root : Roots) {
    if (!Wanted(Root))
      continue;
    const Decl *Owner = ownerOf(Root);
    const size_t nRefused = Lowering.RefusedAt.size();
    if (Root.Default) {
      // A default's root: solved (and verified) once, by the first use
      // that asks, or here.
      if (!Defaults->solutionOf(Root.Default) &&
          Lowering.RefusedAt.size() > nRefused && Owner) {
        Refusals.insert(Owner);
        if (needsBody(Rows, refusalOf(Root, Context)))
          Refused({Owner, Lowering.RefusedAt.back().first,
                   Lowering.RefusedAt.back().second});
      }
      continue;
    }
    std::unique_ptr<CFunctionIR> IR = lowerRoot(Root, Context, Lowering);
    if (!IR) {
      if (Lowering.RefusedAt.size() > nRefused) {
        if (Owner)
          Refusals.insert(Owner);
        if (needsBody(Rows, refusalOf(Root, Context)))
          Refused({Owner, Lowering.RefusedAt.back().first,
                   Lowering.RefusedAt.back().second});
      }
      continue;
    }
    CFlowSolver Solver(*IR, Context, Contracts, *Defaults);
    verifyRows(Rows, Solver, Context, Types, Report, &Credits);
    Solver.solve();
  }
  // Pointer formation is a NAMING rule (CONTRACTS.md §2.0.3, §2.5.0 after
  // the fifth audit): each reference the lowering's traversal finds to a
  // function with a parameter a row verifies, or to a data member a row
  // verifies, that isn't a direct call's callee or the binder's target.
  namedReferences(Context, [&](const CNamedReference &Reference) {
    for (const CRow &Row : Rows) {
      if (Row.Cell != ECell::Leaving || Row.Site != ESite::PointerFormation)
        continue;
      CRowFinding Finding;
      Finding.At = Reference.At;
      Finding.Anchor = Reference.Location;
      Finding.Declared = Reference.Named;
      if (Reference.Kind == CNamedReference::EKind::DataMember) {
        if (!carries(Reference.Named, Row.Annotation))
          continue;
        Finding.Kind = CRowFinding::EKind::PointerToMember;
        Report(Finding);
        return;
      }
      const auto *Function = dyn_cast<FunctionDecl>(Reference.Named);
      if (!Function)
        return;
      for (const ParmVarDecl *Parameter : Function->parameters())
        if (carries(Parameter, Row.Annotation)) {
          const auto *Method = dyn_cast<CXXMethodDecl>(Function);
          Finding.Kind =
              Reference.Kind == CNamedReference::EKind::Lambda ||
                      (Method && Method->getParent()->isLambda())
                  ? CRowFinding::EKind::PointerToLambda
                  : CRowFinding::EKind::PointerToFunction;
          Finding.Parameter = Parameter;
          Report(Finding);
          return;
        }
    }
  });
}

} // namespace clang::tidy::malterlib::flow
