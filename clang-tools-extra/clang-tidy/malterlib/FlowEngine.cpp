//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "FlowEngine.h"
#include "TypeSummary.h"
#include "clang/Basic/SourceManager.h"

namespace clang::tidy::malterlib::flow {

EEngine engineOf(llvm::StringRef Text) {
  if (Text == "new")
    return EEngine::New;
  if (Text == "both")
    return EEngine::Both;
  return EEngine::Old;
}

CEngineSelection::CEngineSelection(llvm::StringRef EngineOption,
                                   llvm::StringRef NewEngineRules) {
  if (!EngineOption.trim().empty())
    Forced = engineOf(EngineOption.trim());
  llvm::SmallVector<llvm::StringRef, 4> Names;
  NewEngineRules.split(Names, ';', -1, false);
  for (llvm::StringRef Name : Names)
    if (!Name.trim().empty())
      NewRules.push_back(Name.trim().str());
}

EEngine CEngineSelection::of(EAnnotation Annotation) const {
  if (Forced)
    return *Forced;
  // A rule is named by any of its annotations (list D's two are one rule).
  for (EAnnotation Each : ruleAnnotations(Annotation))
    if (llvm::is_contained(NewRules, annotationName(Each)))
      return EEngine::New;
  return EEngine::Old;
}

bool CEngineSelection::anyNew(llvm::ArrayRef<EAnnotation> Annotations) const {
  return llvm::any_of(Annotations, [&](EAnnotation Each) {
    return of(Each) != EEngine::Old;
  });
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

std::optional<EExclusion> notVerified(const CRoot &Root,
                                      const SourceManager &SM) {
  const Decl *Owner = ownerOf(Root);
  if (!Owner)
    return EExclusion::NoLocation;
  if (Owner->isInvalidDecl())
    return EExclusion::InvalidDeclaration;
  if (SM.isInSystemHeader(Owner->getLocation()))
    return EExclusion::SystemHeaderCode;
  if (Owner->isTemplated())
    return EExclusion::TemplatedPattern;
  return std::nullopt;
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
    if (Report &&
        !notVerified(Entry.Root, Engine.Context.getSourceManager()))
      verifyRows(Engine.Rows, *Solver, Engine.Context, Engine.Types, Report,
                 &Engine.Credits, this);
    Solver->solve();
    Solver->release();
    Entry.Solver = std::move(Solver);
    return Entry.Solver.get();
  }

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

void CFlowEngine::run(std::function<void(const CRowFinding &)> Report,
                      std::function<void(const CRefusedRoot &)> Refused) {
  if (bRun)
    return;
  bRun = true;
  Defaults->Report = Report;
  Lowering.Exclusions = Exclusions;
  const SourceManager &SM = Context.getSourceManager();
  // The declarations carrying an annotation of this work, met by the root
  // finder's walk (the translation unit with instantiations).
  std::vector<const Decl *> AnnotatedDecls;
  const std::vector<CRoot> Roots =
      rootsOf(Context, Exclusions, true, &AnnotatedDecls);
  // The hand-out rule's one cross-root question (CONTRACTS.md §2.5.0, after
  // the seventh audit): the "has its value" questions the rule's evaluation
  // asks in a lambda's own root and in the root of every closure made in it
  // (a lambda or a block, at any depth). Each root is lowered, solved and
  // verified once more for its record, on demand, with its findings dropped
  // (the root's own run reports them).
  llvm::DenseMap<const Decl *, llvm::SmallVector<const CRoot *, 1>> ByClosure;
  for (const CRoot &Root : Roots) {
    if (Root.Kind == ERootKind::Lambda && Root.Function)
      if (const auto *Method = dyn_cast<CXXMethodDecl>(Root.Function))
        ByClosure[Method->getParent()].push_back(&Root);
    if (Root.Kind == ERootKind::Block && Root.Block)
      ByClosure[Root.Block->getBlockDecl()].push_back(&Root);
  }
  // Of each closure (a lambda class, a block), what its own roots ask, and
  // the closures they make that leave.
  struct COwn {
    llvm::DenseSet<const Decl *> Asked;
    llvm::SmallVector<const Decl *, 2> Made;
  };
  llvm::DenseMap<const Decl *, std::unique_ptr<COwn>> Own;
  auto OwnAsks = [&](const Decl *Closure) -> const COwn & {
    std::unique_ptr<COwn> &Slot = Own[Closure];
    if (Slot)
      return *Slot;
    Slot = std::make_unique<COwn>();
    COwn &Into = *Slot;
    for (const CRoot *Root : ByClosure.lookup(Closure)) {
      CLoweringStats Unused;
      std::unique_ptr<CFunctionIR> IR = lowerRoot(*Root, Context, Unused);
      // A root that isn't analysed asks everything (CVerification::askedOf):
      // what it reads can't be told.
      if (!IR) {
        Into.Asked.insert(nullptr);
        continue;
      }
      for (const CBlock &Block : IR->Blocks)
        for (const CInstruction &Each : Block.Instructions)
          if (Each.Op == EOp::MkClosure &&
              static_cast<EClosure>(Each.Kind) == EClosure::Leaves &&
              Each.Declaration)
            Into.Made.push_back(Each.Declaration);
      CCaptureCredits Scratch;
      Scratch.Static = Credits.Static;
      Scratch.Proven = Credits.Proven;
      Scratch.Asked = &Into.Asked;
      CFlowSolver Solver(*IR, Context, Contracts, *Defaults);
      verifyRows(Rows, Solver, Context, Types, [](const CRowFinding &) {},
                 &Scratch, Defaults.get());
      Solver.solve();
    }
    return Into;
  };
  llvm::DenseMap<const Decl *, std::unique_ptr<llvm::DenseSet<const Decl *>>>
      Asks;
  Credits.RootAsks =
      [&, OwnAsks](const Decl *Closure) -> const llvm::DenseSet<const Decl *> * {
    std::unique_ptr<llvm::DenseSet<const Decl *>> &Slot = Asks[Closure];
    if (!Slot) {
      Slot = std::make_unique<llvm::DenseSet<const Decl *>>();
      // The closures reachable by making, each once.
      llvm::DenseSet<const Decl *> Seen{Closure};
      llvm::SmallVector<const Decl *, 4> Work{Closure};
      while (!Work.empty()) {
        const COwn &Each = OwnAsks(Work.pop_back_val());
        Slot->insert(Each.Asked.begin(), Each.Asked.end());
        for (const Decl *Made : Each.Made)
          if (Seen.insert(Made).second)
            Work.push_back(Made);
      }
    }
    return Slot.get();
  };
  // The slots and collections of each rule by type, for a cast that removes
  // const from what names no declaration (CONTRACTS.md §2.5.0): one walk of
  // the translation unit, when first asked.
  Credits.bListViews = Exclusions && Exclusions->bList;
  Credits.EachAnnotated =
      [&AnnotatedDecls](llvm::function_ref<void(const Decl *)> Each) {
        for (const Decl *Declared : AnnotatedDecls)
          Each(Declared);
      };
  // Every refused root is warned when the translation unit declares anything
  // carrying an annotation the rows verify (CONTRACTS.md §5.14, §2.5.0 after
  // the fifth audit): no need is computed per function.
  const bool bAnnotated =
      Annotated ? *Annotated
                : declaresAnnotated(Context, [&](const Decl *Declared) {
                    for (const CRow &Row : Rows)
                      if (declaredWith(Declared, Row.Annotation))
                        return true;
                    return false;
                  });
  for (const CRoot &Root : Roots)
    if (Root.Default)
      Defaults->add(Root);
  for (const CRoot &Root : Roots) {
    if (const std::optional<EExclusion> Reason = notVerified(Root, SM)) {
      if (Exclusions)
        Exclusions->add("selection", *Reason,
                        ownerOf(Root) ? ownerOf(Root)->getLocation()
                                      : SourceLocation());
      continue;
    }
    const Decl *Owner = ownerOf(Root);
    const size_t nRefused = Lowering.RefusedAt.size();
    if (Root.Default) {
      // A default's root: solved (and verified) once, by the first use
      // that asks, or here.
      if (!Defaults->solutionOf(Root.Default) &&
          Lowering.RefusedAt.size() > nRefused && Owner) {
        Refusals.insert(Owner);
        if (bAnnotated)
          Refused({Owner, Lowering.RefusedAt.back().At,
                   Lowering.RefusedAt.back().Use,
                   Lowering.RefusedAt.back().Reason});
      }
      continue;
    }
    std::unique_ptr<CFunctionIR> IR = lowerRoot(Root, Context, Lowering);
    if (!IR) {
      if (Lowering.RefusedAt.size() > nRefused) {
        if (Owner)
          Refusals.insert(Owner);
        if (bAnnotated)
          Refused({Owner, Lowering.RefusedAt.back().At,
                   Lowering.RefusedAt.back().Use,
                   Lowering.RefusedAt.back().Reason});
      }
      continue;
    }
    // Its findings are kept until it is known to be analysed: a default it
    // applies that isn't analysed (refused or failed; the solver counts each
    // use it couldn't apply) makes the root one that isn't, refused where it
    // applies that default (CONTRACTS.md §2.5.0 after the seventh audit).
    std::vector<CRowFinding> Found;
    CFlowSolver Solver(*IR, Context, Contracts, *Defaults);
    verifyRows(Rows, Solver, Context, Types,
               [&](const CRowFinding &Finding) { Found.push_back(Finding); },
               &Credits, Defaults.get());
    Solver.solve();
    if (const CSolverStats &Solved = Solver.stats(); Solved.DefaultsUnsolved) {
      if (Owner)
        Refusals.insert(Owner);
      if (bAnnotated)
        Refused({Owner,
                 !Solved.DefaultsUnsolvedAt.empty()
                     ? Solved.DefaultsUnsolvedAt.front()
                 : Owner ? Owner->getLocation()
                         : SourceLocation(),
                 SourceLocation(),
                 "a default argument or member initializer that isn't "
                 "analysed"});
      continue;
    }
    for (const CRowFinding &Finding : Found)
      Report(Finding);
  }
  // Pointer formation is a NAMING rule (CONTRACTS.md §2.0.3, §2.5.0 after
  // the fifth audit): each reference the lowering's traversal finds to a
  // function with a parameter a row verifies, or to a data member a row
  // verifies, that isn't a direct call's callee or the binder's target.
  namedReferences(
      Context, Roots, [&](const CNamedReference &Reference) {
    // A non-const view of an annotated slot formed in the initializer of an
    // object with static storage duration: a leaving, found by naming
    // (CONTRACTS.md §2.5.0 after the eighth audit; a constant initializer is
    // lowered to its value, which keeps nothing of what it names).
    if (Reference.Kind == CNamedReference::EKind::View) {
      for (const CRow &Row : Rows)
        if (Row.Cell == ECell::Leaving &&
            Row.Site == ESite::MutableViewEscapes &&
            carries(Reference.Named, Row.Annotation)) {
          CRowFinding Finding;
          Finding.Kind = CRowFinding::EKind::Unfollowed;
          Finding.Annotation = Row.Annotation;
          Finding.At = Reference.At;
          Finding.Anchor = Reference.Location;
          Finding.Declared = Reference.Named;
          Report(Finding);
          return;
        }
      return;
    }
    for (const CRow &Row : Rows) {
      if (Row.Cell != ECell::Leaving || Row.Site != ESite::PointerFormation)
        continue;
      CRowFinding Finding;
      Finding.Annotation = Row.Annotation;
      Finding.At = Reference.At;
      Finding.Anchor = Reference.Location;
      Finding.Declared = Reference.Named;
      if (Reference.Kind == CNamedReference::EKind::View)
        continue;
      // A pointer to a data member declared with the annotation, also one
      // whose annotation is a misuse (§4: it credits nothing, but the old
      // engine reports the pointer; of DMibStaticStorage the same as
      // `carries`).
      if (Reference.Kind == CNamedReference::EKind::DataMember) {
        if (!declaredWith(Reference.Named, Row.Annotation))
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
  },
      Exclusions);
  Credits.RootAsks = nullptr;
  Credits.EachAnnotated = nullptr;
}

} // namespace clang::tidy::malterlib::flow
