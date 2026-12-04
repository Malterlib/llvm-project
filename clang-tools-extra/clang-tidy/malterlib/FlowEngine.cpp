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
#include <set>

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
  if (const llvm::StringRef Engine = EngineOption.trim(); !Engine.empty()) {
    if (Engine != "old" && Engine != "new" && Engine != "both")
      BadEngine = Engine.str();
    else
      Forced = engineOf(Engine);
  }
  // The names of the rules: an annotation of any rule of the new engine.
  static const EAnnotation Every[] = {
      EAnnotation::StaticStorage,       EAnnotation::ActorEntriesOf,
      EAnnotation::ReturnsThreadLocal,  EAnnotation::ReturnsGivenThreadLocal,
      EAnnotation::ReturnsPart,         EAnnotation::NotGivenBack,
      EAnnotation::KeepsGivenFunction,  EAnnotation::RunsGivenFunctionInPlace,
      EAnnotation::SetInConstructor,    EAnnotation::ConstMember};
  llvm::SmallVector<llvm::StringRef, 4> Names;
  NewEngineRules.split(Names, ';', -1, false);
  for (llvm::StringRef Name : Names) {
    if (Name.trim().empty())
      continue;
    NewRules.push_back(Name.trim().str());
    if (llvm::none_of(Every, [&](EAnnotation Each) {
          return annotationName(Each) == Name.trim();
        }))
      UnknownRules.push_back(Name.trim().str());
  }
  // A list with a name of no rule: the default rules.
  if (!UnknownRules.empty()) {
    NewRules.clear();
    Names.clear();
    DefaultNewEngineRules.split(Names, ';', -1, false);
    for (llvm::StringRef Name : Names)
      if (!Name.trim().empty())
        NewRules.push_back(Name.trim().str());
  }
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

bool bodyRule(llvm::ArrayRef<CRow> Rule) {
  return !Rule.empty() && llvm::all_of(Rule, [](const CRow &Row) {
    switch (Row.Cell) {
    case ECell::Sink:
      return Row.Site == ESite::Return || Row.Site == ESite::Kept ||
             Row.Site == ESite::Vouched || Row.Site == ESite::AwaitedCall ||
             Row.Site == ESite::InPlaceCall;
    // Judged only as a value form by the proof at the rule's own sinks.
    case ECell::Source:
      return Row.Proof != EProof::StaticOrNull;
    // What lets the kept callable go, at a use in the body itself.
    case ECell::Leaving:
      return Row.Site == ESite::LetGo;
    case ECell::Call:
      return false;
    }
    return false;
  });
}

bool inCarryingBody(const Decl *Owner, EAnnotation Rule) {
  if (!Owner)
    return false;
  auto Carrying = [&](const DeclContext *In) {
    const auto *Function = dyn_cast<FunctionDecl>(In);
    return Function && llvm::any_of(ruleAnnotations(Rule), [&](EAnnotation Each) {
             return carries(Function, Each);
           });
  };
  const DeclContext *In = Owner->getDeclContext();
  if (const auto *Function = dyn_cast<FunctionDecl>(Owner)) {
    if (Carrying(Function))
      return true;
  } else if (isa<ParmVarDecl>(Owner) && In && isa<FunctionDecl>(In))
    In = In->getParent();
  for (; In; In = In->getParent())
    if (Carrying(In))
      return true;
  return false;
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
      verifyRows(Engine.rowsOf(Entry.Root), *Solver, Engine.Context,
                 Engine.Types, Engine.scopedReport(Entry.Root, Report),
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

llvm::ArrayRef<CRow>
CFlowEngine::rowsOf(const CRoot &Root,
                    llvm::SmallVectorImpl<EAnnotation> *Warns,
                    llvm::SmallVectorImpl<EAnnotation> *Bodies) {
  // The rules, each by its first annotation, in the order of the rows, and
  // whether each is a body rule: once.
  if (Keys.empty())
    for (const CRow &Row : Rows)
      if (!llvm::is_contained(Keys, ruleAnnotations(Row.Annotation).front())) {
        Keys.push_back(ruleAnnotations(Row.Annotation).front());
        llvm::SmallVector<CRow, 16> Rule;
        for (const CRow &Each : Rows)
          if (ruleAnnotations(Each.Annotation).front() == Keys.back())
            Rule.push_back(Each);
        BodyKeys.push_back(bodyRule(Rule));
      }
  const Decl *Owner = ownerOf(Root);
  unsigned Set = 0;
  for (size_t i = 0; i < Keys.size(); ++i) {
    const bool bBody = BodyKeys[i];
    if (bBody && !inCarryingBody(Owner, Keys[i]))
      continue;
    // The members that never change: only a root whose code can hold one of
    // their sinks; in the debug mode every root (scopedReport checks it).
    if (Keys[i] == EAnnotation::SetInConstructor && !fixedScoped(Root)) {
      if (Exclusions)
        Set |= 1u << i;
      continue;
    }
    Set |= 1u << i;
    if (Bodies && bBody)
      Bodies->push_back(Keys[i]);
    if (Warns &&
        (bBody || (Declared && llvm::is_contained(*Declared, Keys[i]))))
      Warns->push_back(Keys[i]);
  }
  auto [It, bNew] = RowSets.try_emplace(Set);
  if (bNew)
    for (const CRow &Row : Rows)
      if (Set & (1u << (llvm::find(Keys,
                                   ruleAnnotations(Row.Annotation).front()) -
                        Keys.begin())))
        It->second.push_back(Row);
  return It->second;
}

bool CFlowEngine::fixedScoped(const CRoot &Root) {
  const auto Key = std::make_pair(
      Root.Default ? static_cast<const void *>(Root.Default)
                   : static_cast<const void *>(ownerOf(Root)),
      static_cast<unsigned>(Root.Kind));
  if (const auto It = FixedScoped.find(Key); It != FixedScoped.end())
    return It->second;
  const bool bSet = llvm::any_of(Rows, [](const CRow &Row) {
    return Row.Annotation == EAnnotation::SetInConstructor;
  });
  const bool bConst = llvm::any_of(Rows, [](const CRow &Row) {
    return Row.Annotation == EAnnotation::ConstMember;
  });
  const bool bScoped = rootMayChangeFixed(
      Root, Context, *ConstFacts,
      [&](const FieldDecl *Field) {
        return bSet && carries(Field, EAnnotation::SetInConstructor);
      },
      [&](const FieldDecl *Field) {
        return bConst && carries(Field, EAnnotation::ConstMember);
      });
  // The debug mode: a second, independent answer (rootNamesFixedPlainly)
  // that says yes where the scoping says no is a defect of the scoping.
  if (Exclusions && !bScoped &&
      rootNamesFixedPlainly(
          Root, Context, *ConstFacts,
          [&](const FieldDecl *Field) {
            return bSet && carries(Field, EAnnotation::SetInConstructor);
          },
          [&](const FieldDecl *Field) {
            return bConst && carries(Field, EAnnotation::ConstMember);
          })) {
    const SourceManager &SM = Context.getSourceManager();
    const Decl *Owner = ownerOf(Root);
    const auto *Named = dyn_cast_or_null<NamedDecl>(Owner);
    BodyRootsDiffer.push_back(
        (Owner ? SM.getExpansionLoc(Owner->getLocation()).printToString(SM)
               : std::string("?")) +
        " " + (Named ? Named->getQualifiedNameAsString() : "?") +
        " (a root the plain walk finds naming a member that never changes, "
        "outside the scope)");
  }
  FixedScoped[Key] = bScoped;
  return bScoped;
}

std::function<void(const CRowFinding &)>
CFlowEngine::scopedReport(const CRoot &Root,
                          std::function<void(const CRowFinding &)> Report) {
  if (!Exclusions || fixedScoped(Root))
    return Report;
  return [this, Root, Report](const CRowFinding &Finding) {
    if (Finding.Annotation != EAnnotation::SetInConstructor &&
        Finding.Annotation != EAnnotation::ConstMember) {
      Report(Finding);
      return;
    }
    const SourceManager &SM = Context.getSourceManager();
    const Decl *Owner = ownerOf(Root);
    const auto *Named = dyn_cast_or_null<NamedDecl>(Owner);
    BodyRootsDiffer.push_back(
        (Owner ? SM.getExpansionLoc(Owner->getLocation()).printToString(SM)
               : std::string("?")) +
        " " + (Named ? Named->getQualifiedNameAsString() : "?") +
        " (a finding of the members that never change in a root whose code "
        "names none of them)");
  };
}

void CFlowEngine::run(std::function<void(const CRowFinding &)> Report,
                      std::function<void(const CRefusedRoot &)> Refused) {
  if (bRun)
    return;
  bRun = true;
  Defaults->Report = Report;
  Lowering.Exclusions = Exclusions;
  ConstFacts = std::make_unique<CCastAwayConstFacts>(
      CastAwayConst ? *CastAwayConst : castAwayConstBuiltInOptions());
  Lowering.ConstFacts = ConstFacts.get();
  Lowering.bFixedFacts = llvm::any_of(Rows, [](const CRow &Row) {
    return Row.Annotation == EAnnotation::SetInConstructor ||
           Row.Annotation == EAnnotation::ConstMember;
  });
  const SourceManager &SM = Context.getSourceManager();
  // The declarations carrying an annotation of this work, met by the root
  // finder's walk (the translation unit with instantiations).
  std::vector<const Decl *> AnnotatedDecls;
  // A body rule's roots are in the definitions carrying its annotation
  // (rowsOf): when only body rules run, the roots are found in those alone.
  // The debug mode (what the gates read) also finds them in the whole
  // translation unit, for the accounting and to compare the two.
  const bool bWithin = llvm::all_of(Rows, [&](const CRow &Row) {
    llvm::SmallVector<CRow, 16> Rule;
    for (const CRow &Each : Rows)
      if (ruleAnnotations(Each.Annotation).front() ==
          ruleAnnotations(Row.Annotation).front())
        Rule.push_back(Each);
    return bodyRule(Rule);
  });
  std::vector<CRoot> Whole, InBodies;
  if (!bWithin || Exclusions)
    Whole = rootsOf(Context, Exclusions, true, &AnnotatedDecls);
  if (!BodyDefinitions.empty() && (bWithin || Exclusions))
    InBodies = rootsOf(Context, nullptr, false, nullptr, BodyDefinitions);
  const std::vector<CRoot> &Roots = bWithin ? InBodies : Whole;
  if (Exclusions) {
    // The roots a body rule has, found both ways (CONTRACTS.md §2.5.0 point
    // 11: a listing the gate trusts is itself gated).
    auto BodyOwners = [&](llvm::ArrayRef<CRoot> Of) {
      std::map<std::pair<const Decl *, unsigned>, const CRoot *> Owners;
      for (const CRoot &Root : Of) {
        llvm::SmallVector<EAnnotation, 4> Unused, Bodies;
        if (notVerified(Root, SM))
          continue;
        rowsOf(Root, &Unused, &Bodies);
        if (!Bodies.empty())
          Owners.try_emplace({ownerOf(Root), static_cast<unsigned>(Root.Kind)},
                             &Root);
      }
      return Owners;
    };
    const auto InWhole = BodyOwners(Whole);
    const auto InDefinitions = BodyOwners(InBodies);
    // What the run then doesn't look at: no rule that runs has it.
    if (bWithin) {
      std::set<std::pair<const Decl *, unsigned>> Looked;
      for (const CRoot &Root : InBodies)
        Looked.insert({ownerOf(Root), static_cast<unsigned>(Root.Kind)});
      for (const CRoot &Root : Whole)
        if (!notVerified(Root, SM) &&
            !Looked.count({ownerOf(Root), static_cast<unsigned>(Root.Kind)}))
          Exclusions->add("selection", EExclusion::NoRuleHas,
                          ownerOf(Root) ? ownerOf(Root)->getLocation()
                                        : SourceLocation());
    }
    auto Describe = [&](const CRoot &Root, const char *Where) {
      const auto *Named = dyn_cast_or_null<NamedDecl>(ownerOf(Root));
      return (ownerOf(Root) ? SM.getExpansionLoc(ownerOf(Root)->getLocation())
                                  .printToString(SM)
                            : std::string("?")) +
             " " + (Named ? Named->getQualifiedNameAsString() : "?") +
             " (a root a body rule has, found only " + Where + ")";
    };
    for (const auto &[Key, Root] : InWhole)
      if (!InDefinitions.count(Key))
        BodyRootsDiffer.push_back(
            Describe(*Root, "in the whole translation unit"));
    for (const auto &[Key, Root] : InDefinitions)
      if (!InWhole.count(Key))
        BodyRootsDiffer.push_back(
            Describe(*Root, "in the definitions carrying the annotation"));
  }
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
      // No rule evaluates anything in a root it doesn't have.
      const llvm::ArrayRef<CRow> Had = rowsOf(*Root);
      if (Had.empty())
        continue;
      CLoweringStats Unused;
      Unused.ConstFacts = Lowering.ConstFacts;
      Unused.bFixedFacts = Lowering.bFixedFacts;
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
      Scratch.RemovesFrom = Credits.RemovesFrom;
      Scratch.bInPlaceAssumed = true;
      CFlowSolver Solver(*IR, Context, Contracts, *Defaults);
      verifyRows(Had, Solver, Context, Types, [](const CRowFinding &) {},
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
  Credits.RemovesFrom = RemovesFrom;
  Credits.Keeps = Keeps;
  Credits.bConstCheckEnabled = CastAwayConst && CastAwayConst->bEnabled;
  Credits.EachAnnotated =
      [&AnnotatedDecls](llvm::function_ref<void(const Decl *)> Each) {
        for (const Decl *Declared : AnnotatedDecls)
          Each(Declared);
      };
  // Every refused root a rule has is warned when the translation unit
  // declares anything carrying an annotation that rule verifies
  // (CONTRACTS.md §5.14, §2.5.0 after the fifth audit): no need is computed
  // per function; a body rule has only the roots of the functions carrying
  // its annotation, and warns each of them (rowsOf).
  if (!Declared) {
    Declared.emplace();
    if (declaresAnnotated(
            Context,
            [&](const Decl *Each) {
              for (const CRow &Row : Rows)
                if (declaredWith(Each, Row.Annotation))
                  return true;
              return false;
            },
            Lowering.bFixedFacts))
      for (const CRow &Row : Rows)
        if (!llvm::is_contained(*Declared,
                                ruleAnnotations(Row.Annotation).front()))
          Declared->push_back(ruleAnnotations(Row.Annotation).front());
  }
  Lowering.bAnnotated = !Declared->empty();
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
    llvm::SmallVector<EAnnotation, 4> Warns, Bodies;
    const llvm::ArrayRef<CRow> Had = rowsOf(Root, &Warns, &Bodies);
    if (Had.empty()) {
      if (Exclusions)
        Exclusions->add("selection", EExclusion::NoRuleHas,
                        Owner ? Owner->getLocation() : SourceLocation());
      continue;
    }
    for (const EAnnotation Key : Bodies)
      if (!llvm::is_contained(BodyRulesWithRoots, Key))
        BodyRulesWithRoots.push_back(Key);
    const size_t nRefused = Lowering.RefusedAt.size();
    if (Root.Default) {
      // A default's root: solved (and verified) once, by the first use
      // that asks, or here.
      if (!Defaults->solutionOf(Root.Default) &&
          Lowering.RefusedAt.size() > nRefused && Owner) {
        Refusals.insert(Owner);
        if (!Warns.empty())
          Refused({Owner, Lowering.RefusedAt.back().At,
                   Lowering.RefusedAt.back().Use,
                   Lowering.RefusedAt.back().Reason, Warns});
      }
      continue;
    }
    std::unique_ptr<CFunctionIR> IR = lowerRoot(Root, Context, Lowering);
    if (!IR) {
      if (Lowering.RefusedAt.size() > nRefused) {
        if (Owner)
          Refusals.insert(Owner);
        if (!Warns.empty())
          Refused({Owner, Lowering.RefusedAt.back().At,
                   Lowering.RefusedAt.back().Use,
                   Lowering.RefusedAt.back().Reason, Warns});
      }
      continue;
    }
    // Its findings are kept until it is known to be analysed: a default it
    // applies that isn't analysed (refused or failed; the solver counts each
    // use it couldn't apply) makes the root one that isn't, refused where it
    // applies that default (CONTRACTS.md §2.5.0 after the seventh audit).
    std::vector<CRowFinding> Found;
    CFlowSolver Solver(*IR, Context, Contracts, *Defaults);
    verifyRows(Had, Solver, Context, Types,
               scopedReport(Root,
                            [&](const CRowFinding &Finding) {
                              Found.push_back(Finding);
                            }),
               &Credits, Defaults.get());
    Solver.solve();
    if (const CSolverStats &Solved = Solver.stats(); Solved.DefaultsUnsolved) {
      if (Owner)
        Refusals.insert(Owner);
      if (!Warns.empty())
        Refused({Owner,
                 !Solved.DefaultsUnsolvedAt.empty()
                     ? Solved.DefaultsUnsolvedAt.front()
                 : Owner ? Owner->getLocation()
                         : SourceLocation(),
                 SourceLocation(),
                 "a default argument or member initializer that isn't "
                 "analysed",
                 Warns});
      continue;
    }
    for (const CRowFinding &Finding : Found)
      Report(Finding);
  }
  // Pointer formation is a NAMING rule (CONTRACTS.md §2.0.3, §2.5.0 after
  // the fifth audit): each reference the lowering's traversal finds to a
  // function with a parameter a row verifies, or to a data member a row
  // verifies, that isn't a direct call's callee or the binder's target.
  // Only a rule that has rows of what leaves by a naming (a view, a pointer
  // formation) names anything.
  if (llvm::none_of(Rows, [](const CRow &Row) {
        return Row.Cell == ECell::Leaving &&
               (Row.Site == ESite::MutableViewEscapes ||
                Row.Site == ESite::PointerFormation);
      })) {
    Credits.RootAsks = nullptr;
    Credits.EachAnnotated = nullptr;
    return;
  }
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
  Credits.RemovesFrom = nullptr;
}

} // namespace clang::tidy::malterlib::flow
