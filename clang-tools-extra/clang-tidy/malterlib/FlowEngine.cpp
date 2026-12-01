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

void CFlowEngine::run(std::function<bool(const CRoot &)> Wanted,
                      std::function<void(const CRowFinding &)> Report,
                      std::function<void(const CRefusedRoot &)> Refused) {
  if (bRun)
    return;
  bRun = true;
  Defaults->Wanted = Wanted;
  Defaults->Report = Report;
  const std::vector<CRoot> Roots = rootsOf(Context, nullptr, true);
  // The hand-out rule's one cross-root question: whether a lambda's own
  // root, or the root of a closure made in it (a lambda or a block, at any
  // depth), names a declaration: a member step to it or a place of it, in
  // any form a read can take (a conditional of places, a reference bound to
  // it, a cast); each root lowered once, on demand.
  llvm::DenseMap<const Decl *, llvm::SmallVector<const CRoot *, 1>> ByClosure;
  for (const CRoot &Root : Roots) {
    if (Root.Kind == ERootKind::Lambda && Root.Function)
      if (const auto *Method = dyn_cast<CXXMethodDecl>(Root.Function))
        ByClosure[Method->getParent()].push_back(&Root);
    if (Root.Kind == ERootKind::Block && Root.Block)
      ByClosure[Root.Block->getBlockDecl()].push_back(&Root);
  }
  // Of each closure (a lambda class, a block), what its own roots name, and
  // the closures they make that leave.
  struct CLoads {
    llvm::DenseSet<const Decl *> Loaded;
    llvm::SmallVector<const Decl *, 2> Made;
  };
  llvm::DenseMap<const Decl *, CLoads> Own;
  auto OwnLoads = [&](const Decl *Closure) -> const CLoads & {
    const auto Emplaced = Own.try_emplace(Closure);
    CLoads &Into = Emplaced.first->second;
    if (Emplaced.second)
      for (const CRoot *Root : ByClosure.lookup(Closure)) {
        CLoweringStats Unused;
        std::unique_ptr<CFunctionIR> IR = lowerRoot(*Root, Context, Unused);
        if (!IR)
          continue;
        // What the root names: a member step's member, each place's own
        // declaration (a target or an operand of any instruction).
        auto Name = [&](const COperand &Operand) {
          if (Operand.Kind == EOperand::Place ||
              Operand.Kind == EOperand::Address ||
              Operand.Kind == EOperand::Object)
            Into.Loaded.insert(declarationNamed(IR->Places[Operand.Id]));
        };
        for (const CBlock &Block : IR->Blocks)
          for (const CInstruction &Each : Block.Instructions) {
            if (Each.Op == EOp::MkClosure &&
                static_cast<EClosure>(Each.Kind) == EClosure::Leaves &&
                Each.Declaration)
              Into.Made.push_back(Each.Declaration);
            if (Each.Op == EOp::Field)
              Into.Loaded.insert(Each.Declaration);
            Name(Each.Target);
            for (const COperand &Operand : Each.Operands)
              Name(Operand);
          }
      }
    return Into;
  };
  llvm::DenseMap<const Decl *, llvm::DenseSet<const Decl *>> Loaded;
  Credits.RootLoads = [&, OwnLoads](const Decl *Closure, const Decl *Member) {
    auto [It, bNew] = Loaded.try_emplace(Closure);
    if (bNew) {
      // The closures reachable by making, each once.
      llvm::DenseSet<const Decl *> Seen{Closure};
      llvm::SmallVector<const Decl *, 4> Work{Closure};
      while (!Work.empty()) {
        const CLoads &Each = OwnLoads(Work.pop_back_val());
        It->second.insert(Each.Loaded.begin(), Each.Loaded.end());
        for (const Decl *Made : Each.Made)
          if (Seen.insert(Made).second)
            Work.push_back(Made);
      }
    }
    return Member && It->second.contains(Member);
  };
  // Every refused root is warned when the translation unit declares anything
  // carrying an annotation the rows verify (CONTRACTS.md §5.14, §2.5.0 after
  // the fifth audit): no need is computed per function.
  const bool bAnnotated = declaresAnnotated(Context, [&](const Decl *Declared) {
    for (const CRow &Row : Rows)
      if (carries(Declared, Row.Annotation))
        return true;
    return false;
  });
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
        if (bAnnotated)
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
        if (bAnnotated)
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
  Credits.RootLoads = nullptr;
}

} // namespace clang::tidy::malterlib::flow
