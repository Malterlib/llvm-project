//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "FlowEngine.h"
#include "ActorAnnotations.h"
#include "CoroutineUtils.h"
#include "FlowCells.h"
#include "ListEffects.h"
#include "TypeSummary.h"
#include "clang/AST/ParentMapContext.h"
#include "clang/Basic/SourceManager.h"
#include "llvm/ADT/ScopeExit.h"
#include <functional>
#include <set>

namespace clang::tidy::malterlib::flow {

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
    // What lets the kept callable go, at a use in the body itself; a
    // pointer to a function carrying the annotation leaving where it is
    // formed (the definitions that form one are the rule's too:
    // CFlowEngine::FormingDefinitions).
    case ECell::Leaving:
      return Row.Site == ESite::LetGo || Row.Site == ESite::FunctionLeaves;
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

bool CFlowEngine::inFormingDefinition(const Decl *Owner) const {
  if (!Owner || FormingDefinitions.empty())
    return false;
  if (FormingDefinitions.contains(Owner->getCanonicalDecl()))
    return true;
  for (const DeclContext *In = Owner->getDeclContext(); In;
       In = In->getParent())
    if (const auto *Function = dyn_cast<FunctionDecl>(In);
        Function && FormingDefinitions.contains(Function->getCanonicalDecl()))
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
/// Of the phase rows' callee summaries: the definition of \p Callee whose
/// solved body a call takes the result of (CFlowSolver::calleeSummary): a
/// function (a member function of an implicit object or not), not an
/// override's possible target (not virtual, or final), with a body in the
/// unit, not a template's pattern; null of any other. Its result is taken
/// when it is a reference or a pointer (of any type: a pointer to `void` or
/// to bytes is as much a transport of what it is made from); its conversions
/// of what it is given whatever it returns.
static const FunctionDecl *summarizedDefinition(const FunctionDecl *Callee);
static bool listedOwnCode(const Decl *Code, const ASTContext &Context,
                          const CListLists *Lists);

/// The reason a root is refused for the phase rule when its solve passed the
/// budget \p Which (CSolveBudget): of its work, of the places
/// it made, or a callee's summary it applies passed its own.
static const char *phaseBudgetReason(CSolverStats::EBudget Which) {
  switch (Which) {
  case CSolverStats::EBudget::Work:
    return "code whose solve exceeds the phase rule's work budget (the "
           "option PhaseWorkBudget)";
  case CSolverStats::EBudget::Places:
    return "code whose solve exceeds the phase rule's place budget (the "
           "option PhasePlaceBudget)";
  case CSolverStats::EBudget::Callee:
  case CSolverStats::EBudget::None:
    return "a call of a function whose summary exceeds the phase rule's "
           "budget (the options PhaseWorkBudget and PhasePlaceBudget)";
  }
  llvm_unreachable("a budget");
}

/// Of D1b (CDefaultSolutions::closureWrites): whether the closure root \p IR
/// may write \p Variable, which it captures by reference (`Captured`), or let
/// it be written. Every use of a place rooted at it (any path), or of a
/// register made from one by a step, an address, a dereference, a move or a
/// conversion, is a READ when it is: the place a `load` reads; the object of
/// an owner's access, of a share, or of a const member function; the source
/// of an owner's assignment or copy; an argument given to a parameter that is
/// a reference or a pointer to const; its address bound into a reference
/// member of a closure that doesn't write it (\p Asked, recursively); its
/// declaration and ends. Anything else (a store into it, its address stored
/// or converted, given by a changeable reference, returned, unknown) is a
/// WRITE. The closed uses of CFlowSolver's ownerLocalClosed, plus reads.
static bool writesCaptured(const CFunctionIR &IR, const VarDecl *Variable,
                           CDefaultSolutions &Asked) {
  llvm::DenseSet<unsigned> Made;
  auto Names = [&](const COperand &Operand) {
    switch (Operand.Kind) {
    case EOperand::Place:
    case EOperand::Address:
    case EOperand::Object:
      return Operand.Id < IR.Places.size() &&
             IR.Places[Operand.Id].Root == ERoot::Captured &&
             IR.Places[Operand.Id].anchorDecl() ==
                 Variable;
    case EOperand::Register:
      return Made.contains(Operand.Id);
    case EOperand::None:
    case EOperand::Null:
    case EOperand::Number:
    case EOperand::Function:
    case EOperand::Unknown:
      return false;
    }
    return false;
  };
  // The registers made from it, to a fixed point.
  for (bool bGrew = true; bGrew;) {
    bGrew = false;
    for (const CBlock &Block : IR.Blocks)
      for (const CInstruction &Each : Block.Instructions) {
        if (!Each.Result || Made.contains(Each.Result))
          continue;
        bool bFrom = false;
        switch (Each.Op) {
        case EOp::Field:
        case EOp::Base:
        case EOp::Element:
        case EOp::Deref:
        case EOp::Addr:
          bFrom = Names(Each.Target);
          break;
        case EOp::Move:
        case EOp::Pointer:
        case EOp::PtrAdd:
          bFrom = Names(Each.Target) || llvm::any_of(Each.Operands, Names);
          break;
        default:
          break;
        }
        if (bFrom) {
          Made.insert(Each.Result);
          bGrew = true;
        }
      }
  }
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Each : Block.Instructions) {
      switch (Each.Op) {
      // (Its declaration and ends; the steps that make a register of it,
      // judged where that register is used.)
      case EOp::Decl:
      case EOp::Ends:
      case EOp::Unwound:
      case EOp::EndLife:
      case EOp::Field:
      case EOp::Base:
      case EOp::Element:
      case EOp::Deref:
      case EOp::Addr:
      case EOp::Move:
      case EOp::Pointer:
      case EOp::PtrAdd:
        continue;
      case EOp::Load:
        if (llvm::any_of(Each.Operands, Names))
          return true;
        continue;
      case EOp::Store: {
        if (Names(Each.Target))
          return true;
        for (size_t k = 0; k < Each.Operands.size(); ++k) {
          if (!Names(Each.Operands[k]))
            continue;
          // (Its address bound into a reference member of a closure made
          // here: a read when that closure doesn't write it.)
          const CPlace *Into =
              Each.Target.Kind == EOperand::Place &&
                      Each.Target.Id < IR.Places.size()
                  ? &IR.Places[Each.Target.Id]
                  : nullptr;
          const auto *Member =
              Into && !Into->Path.empty() &&
                      Into->Path.back().Kind == EStep::Field
                  ? dyn_cast_or_null<FieldDecl>(Into->Path.back().Declaration)
                  : nullptr;
          const auto *Closure =
              Member ? dyn_cast<CXXRecordDecl>(Member->getParent()) : nullptr;
          if (k == 0 && static_cast<EStore>(Each.Kind) == EStore::Bind &&
              Closure && Closure->isLambda() &&
              Member->getType()->isReferenceType() &&
              !Asked.closureWrites(Closure, Variable))
            continue;
          return true;
        }
        continue;
      }
      case EOp::Call:
      case EOp::Construct: {
        if (Names(Each.Target) || Names(Each.Callee))
          return true;
        const auto *Callee = dyn_cast_or_null<FunctionDecl>(Each.Declaration);
        const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
        const unsigned Shift = Each.Op == EOp::Call && Method &&
                                       Method->isImplicitObjectMemberFunction()
                                   ? 1
                                   : 0;
        for (size_t k = 0; k < Each.Operands.size(); ++k) {
          if (!Names(Each.Operands[k]))
            continue;
          if (Each.Op == EOp::Call && k == 0 &&
              (Each.bOwnerAccess || Each.OwnerValue == EOwnerValue::Share ||
               (Shift && Method->isConst())))
            continue;
          if (Each.Op == EOp::Call && k == 1 &&
              Each.OwnerValue == EOwnerValue::Assign)
            continue;
          if (Each.Op == EOp::Construct && k == 0 &&
              Each.OwnerValue == EOwnerValue::Copy)
            continue;
          if (Callee && k >= Shift && k - Shift < Callee->getNumParams())
            if (const QualType Type =
                    Callee->getParamDecl(k - Shift)->getType();
                (Type->isReferenceType() || Type->isPointerType()) &&
                Type->getPointeeType().isConstQualified())
              continue;
          // (Given to a listed container's own function, a forwarding
          // reference included: it doesn't change what it is given, the
          // lists' trust, as the fresh-key index has it (freshKeyIndex's
          // bListed): `f_Remove(Key)` of a rollback guard only reads the key.)
          if (k >= Shift &&
              llvm::any_of(Each.ListEffects,
                           [](const CInstruction::CListFact &Fact) {
                             return Fact.Operand == 0 &&
                                    Fact.Receiver == EListReceiver::Collection &&
                                    !Fact.bWrittenUnlisted;
                           }))
            continue;
          return true;
        }
        continue;
      }
      default:
        if (Names(Each.Target) || Names(Each.Callee) ||
            llvm::any_of(Each.Operands, Names) ||
            llvm::any_of(Each.Ends,
                         [&](const CEnd &End) { return Names(End.Object); }))
          return true;
        continue;
      }
    }
  for (const CDiscard &Each : IR.Bindings)
    if (Names(Each.Value))
      return true;
  return false;
}

class CFlowEngine::CDefaults : public CDefaultSolutions {
public:
  CDefaults(CFlowEngine &Engine) : Engine(Engine), Plain(*this) {}

  void add(const CRoot &Root) {
    for (auto &Each : Roots)
      if (std::unique_ptr<CEntry> &Slot = Each[Root.Default]; !Slot)
        Slot = std::make_unique<CEntry>(Root);
  }

  const CFlowSolver *solutionOfDefault(const Decl *Declared,
                                       const void *Key) override {
    return solutionOfDefault(Declared, Key, true);
  }

  const CFlowSolver *solutionOf(const void *Key) override {
    return solutionOf(Key, true);
  }

  /// The solve of the default \p Key that a solve with the lists applies
  /// (\p bLists: lowered with them where the phase rows have the default's
  /// root, verified for the phase rows only), or one without them (every
  /// other rule's, as of a root the phase rows don't have): THE RULES ARE
  /// INDEPENDENT (rulesOf).
  const CFlowSolver *solutionOf(const void *Key, bool bLists) {
    ++nAsked;
    const auto It = Roots[bLists].find(Key);
    if (It == Roots[bLists].end())
      return nullptr;
    // By its pointer: the solve below adds the roots of the defaults it
    // applies (solutionOfDefault), which can move the map's slots.
    CEntry &Entry = *It->second;
    if (Entry.bStarted)
      return Entry.Solved;
    Entry.bStarted = true;
    const llvm::ArrayRef<CRow> Had = Engine.rowsOf(Entry.Root);
    const CListLists *const With = bLists ? Engine.listsFor(Had) : nullptr;
    // (A default the phase rows don't have: the solve without the lists is
    // the one of both.)
    if (bLists && !With) {
      Entry.Solved = solutionOf(Key, false);
      return Entry.Solved;
    }
    // (The lowering's counts are the run's.)
    const CListLists *const Lists = Engine.Lowering.Lists;
    Engine.Lowering.Lists = With;
    Entry.IR = lowerRoot(Entry.Root, Engine.Context, Engine.Lowering);
    Engine.Lowering.Lists = Lists;
    if (!Entry.IR)
      return nullptr;
    // (Of a root with the phase rows, the only reader.)
    if (Entry.IR->bListFacts)
      Entry.IR->bListedOwnCode =
          listedOwnCode(ownerOf(Entry.Root), Engine.Context, Engine.Lists);
    CDefaultSolutions &Applied = of(*Entry.IR);
    auto Solver = std::make_unique<CFlowSolver>(*Entry.IR, Engine.Context,
                                                Engine.Contracts, Applied);
    if (Report &&
        !notVerified(Entry.Root, Engine.Context.getSourceManager()))
      verifyRows(Engine.rulesOf(Had, bLists), *Solver, Engine.Context,
                 Engine.Types, Engine.scopedReport(Entry.Root, Report),
                 &Engine.Credits, &Applied);
    Solver->solve();
    Solver->release();
    // (Past its budget: a default that isn't analysed; every
    // root applying it is refused, as for any default not analysed.)
    if (Solver->overBudget()) {
      OverBudgetDefaults[Key] = Solver->stats().PhaseBudget;
      return nullptr;
    }
    Entry.Solver = std::move(Solver);
    Entry.Solved = Entry.Solver.get();
    return Entry.Solved;
  }

  const CFlowSolver *solutionOfDefault(const Decl *Declared, const void *Key,
                                       bool bLists) {
    const std::optional<CRoot> Root = defaultRootOf(Declared, Key);
    if (!Root)
      return nullptr;
    add(*Root);
    return solutionOf(Key, bLists);
  }

  /// The defaults a solve of \p IR applies and asks (with the lists or
  /// without them).
  CDefaultSolutions &of(const CFunctionIR &IR) {
    return IR.bListFacts ? static_cast<CDefaultSolutions &>(*this) : Plain;
  }

  /// Which budget the default \p Key's solve passed (None: it didn't).
  CSolverStats::EBudget overBudgetDefault(const void *Key) const {
    return OverBudgetDefaults.lookup(Key);
  }

  /// Of the phase rows (the lists given, CLoweringStats::Lists): a callee's
  /// body, solved once (not verified here: it is a root of its own), whose
  /// result a call of it takes (CFlowSolver::calleeSummary, where what it is
  /// given reaches a place they follow): a function (a member function of an
  /// implicit object or not), not an override's possible target (not
  /// virtual, or final), with a body in the unit, not a template's pattern,
  /// that returns a reference or a pointer (of any type): what it returns of
  /// its object and of what it is given.
  const CFlowSolver *solutionOfCallee(const FunctionDecl *Callee, bool &bOpen,
                                      bool &bOverBudget) override {
    bOpen = false;
    bOverBudget = false;
    const FunctionDecl *Definition = summarizedDefinition(Callee);
    if (!Engine.Lists || !Definition)
      return nullptr;
    // (A listed collection's or an owner's own code is never walked: the
    // lists and the owner facts decide its calls' results, stores and
    // conversions.)
    if (listedOwnCode(Definition, Engine.Context, Engine.Lists))
      return nullptr;
    std::unique_ptr<CCallee> &Slot = Callees[Definition];
    if (!Slot)
      Slot = std::make_unique<CCallee>();
    // (By its pointer: the solves below add callees, which can move the
    // map's slots.)
    CCallee &Made = *Slot;
    // (A summary whose solve passed its budget: none, and the solve asking
    // it stops too: the root is refused for the phase rule.)
    if (Made.bOverBudget) {
      bOverBudget = true;
      return nullptr;
    }
    if (Made.Depth >= 0) {
      // A recursive call (direct or mutual): the summary made so far, null
      // at first (the empty result); every summary being made from the
      // one on the stack above it depends on it.
      bOpen = true;
      consult(static_cast<unsigned>(Made.Depth));
      return Made.Solver.get();
    }
    if (Made.bFinal)
      return Made.Solver.get();
    // A summary that isn't final, made from summaries still being made on
    // the stack: made once per round of each of them (Rounds). While every
    // round it read from is the stack's round there, a solve of it again
    // reads the same summaries and gives the same one (from its own as it
    // starts, a fixed point): the one made is the answer, also an empty one.
    if (Made.Entry && current(Made)) {
      for (const auto &[Depth, Round] : Made.Rounds)
        consult(Depth);
      return Made.Solver.get();
    }
    if (!Made.Entry) {
      CRoot Root;
      // A closure's call operator (each specialization of a generic one) is
      // lowered as the closure's own root (D2): its `this` is the object the
      // closure captured and its captures are the members of the closure
      // object it is called on, which the caller translates. Without that
      // root (a closure met only as a type) there is no summary: the contract
      // decides.
      if (const auto *Method = dyn_cast<CXXMethodDecl>(Definition);
          Method && Method->getParent()->isLambda() &&
          Method->getOverloadedOperator() == OO_Call) {
        const auto Found = Lambdas.find(Definition);
        if (Found == Lambdas.end()) {
          Made.bFinal = true;
          return nullptr;
        }
        Root = Found->second;
      } else {
        Root.Kind = ERootKind::Function;
        Root.Function = Definition;
      }
      Made.Entry = std::make_unique<CEntry>(Root);
      // (Lowered with the run's facts, its counts not the run's: it is
      // counted as a root of its own.)
      CLoweringStats Facts;
      Facts.ConstFacts = Engine.Lowering.ConstFacts;
      Facts.bFixedFacts = Engine.Lowering.bFixedFacts;
      Facts.bLentByDeclaration = Engine.Lowering.bLentByDeclaration;
      Facts.Lists = Engine.Lists;
      Made.Entry->IR = lowerRoot(Root, Engine.Context, Facts);
      if (!Made.Entry->IR) {
        Made.bFinal = true;
        return nullptr;
      }
      Made.Entry->IR->bCalleeBody = true;
    }
    // THE LEAST FIXED POINT: solved from the summary
    // made so far (none: the empty result) until a solve gives the summary
    // it was solved from. A summary that depends on one still being made
    // below it on the stack is that one's partial result: made again when
    // asked after it (not final). Past RecursionRounds solves the contract
    // decides (null: the call's result may be any of its object and
    // arguments, every member they hold).
    const unsigned Depth = static_cast<unsigned>(Open.size());
    Made.Depth = static_cast<int>(Depth);
    Made.Rounds.clear();
    Open.push_back(&Made);
    unsigned Below = ~0u;
    for (unsigned Round = 0;; ++Round) {
      Made.Consulted = ~0u;
      Made.Round = ++nRounds;
      auto Solver = std::make_unique<CFlowSolver>(*Made.Entry->IR, Engine.Context,
                                                  Engine.Contracts, *this);
      Solver->solve();
      Solver->release();
      // (Past its budget: no summary; final, so that every
      // solve asking it stops whatever the order of the asks.)
      if (Solver->overBudget()) {
        Made.bOverBudget = true;
        Made.Solver.reset();
        Below = ~0u;
        break;
      }
      const bool bSelf = Made.Consulted == Depth;
      if (Made.Consulted < Depth)
        Below = std::min(Below, Made.Consulted);
      const bool bSame = Made.Solver && Made.Solver->sameSummary(*Solver);
      Made.Solver = std::move(Solver);
      if (!bSelf || bSame)
        break;
      if (Round + 1 >= RecursionRounds) {
        ++RecursionCapHits;
        Made.Solver.reset();
        Below = ~0u;
        break;
      }
    }
    Open.pop_back();
    Made.Depth = -1;
    // (A body whose solve cut a dereference into what the phase rows follow
    // past the path limit has no summary: the contract decides, every
    // member its object and arguments hold.)
    if (Made.Solver && Made.Solver->stats().PhaseCuts)
      Made.Solver.reset();
    Made.bFinal = Below == ~0u;
    if (Made.bOverBudget) {
      Made.Rounds.clear();
      bOverBudget = true;
      return nullptr;
    }
    // (Of the rounds read, those of the summaries still on the stack.)
    llvm::erase_if(Made.Rounds, [&](const std::pair<unsigned, uint64_t> &Read) {
      return Read.first >= Depth;
    });
    if (Made.bFinal)
      Made.Rounds.clear();
    else
      for (const auto &[Read, Round] : Made.Rounds)
        consult(Read);
    return Made.Solver.get();
  }

  bool followedPlace(const CPlace &Place, QualType Type) override {
    for (const CStep &Step : Place.Path)
      if (Step.Declaration && followedDeclaration(Step.Declaration))
        return true;
    return !Type.isNull() &&
           (Engine.phaseHoldsType(Type) || Engine.phaseHoldsFlag(Type));
  }

  /// entriesFollowed of \p Declared, once per declaration of the run (it reads
  /// the declaration's annotations; the solver asks it of every step of every
  /// place it settles).
  bool followedDeclaration(const Decl *Declared) {
    const auto [It, bNew] = Followed.try_emplace(Declared, false);
    if (bNew)
      It->second = entriesFollowed(Declared);
    return It->second;
  }

  bool followedClass(const CXXRecordDecl *Class) override {
    return Class &&
           (Engine.phaseHoldsType(Engine.Context.getCanonicalTagType(Class)) ||
            Engine.phaseHoldsFlag(Engine.Context.getCanonicalTagType(Class)));
  }

  bool closureWrites(const CXXRecordDecl *Closure,
                     const VarDecl *Variable) override {
    const auto Key = std::make_pair(static_cast<const Decl *>(Closure), Variable);
    // (A closure being scanned that is asked again, through a closure it
    // makes: a cycle counts as a write.)
    if (const auto It = Writes.find(Key); It != Writes.end())
      return It->second != 0;
    Writes[Key] = 2;
    bool bWrites = false;
    const auto Found = ClosureRoots.find(Closure);
    if (!Closure || Found == ClosureRoots.end() || Found->second.empty())
      bWrites = true;
    else
      for (const CRoot &Root : Found->second) {
        const CFunctionIR *IR = closureIR(Root);
        if (!IR || writesCaptured(*IR, Variable, *this)) {
          bWrites = true;
          break;
        }
      }
    Writes[Key] = bWrites ? 1 : 0;
    return bWrites;
  }

  std::function<void(const CRowFinding &)> Report;
  /// Of each closure's call operator (each specialization of a generic one),
  /// the closure's own root, which its summary is lowered as (D2): the roots
  /// the root finder made with their lambda expression, not of a closure type
  /// met only as a type.
  llvm::DenseMap<const FunctionDecl *, CRoot> Lambdas;
  /// Of each closure class, every root of it (D1b's scan, closureWrites).
  llvm::DenseMap<const Decl *, llvm::SmallVector<CRoot, 1>> ClosureRoots;
  /// How many times a solution was asked (the debug mode's check that a
  /// root whose solve is skipped applies no default).
  unsigned nAsked = 0;

private:
  struct CEntry {
    CEntry(const CRoot &Root) : Root(Root) {}
    CRoot Root;
    bool bStarted = false;
    std::unique_ptr<CFunctionIR> IR;
    std::unique_ptr<CFlowSolver> Solver;
    /// Its solve (its own, or the one without the lists it shares).
    const CFlowSolver *Solved = nullptr;
  };
  /// The defaults as a solve without the lists applies them: each default's
  /// solve without the lists; the other questions as the run's.
  class CPlain final : public CDefaultSolutions {
  public:
    CPlain(CDefaults &All) : All(All) {}
    const CFlowSolver *solutionOf(const void *Key) override {
      return All.solutionOf(Key, false);
    }
    const CFlowSolver *solutionOfDefault(const Decl *Declared,
                                         const void *Key) override {
      return All.solutionOfDefault(Declared, Key, false);
    }
    const CFlowSolver *solutionOfCallee(const FunctionDecl *Callee,
                                        bool &bOpen,
                                        bool &bOverBudget) override {
      return All.solutionOfCallee(Callee, bOpen, bOverBudget);
    }
    bool followedPlace(const CPlace &Place, QualType Type) override {
      return All.followedPlace(Place, Type);
    }
    bool followedClass(const CXXRecordDecl *Class) override {
      return All.followedClass(Class);
    }
    bool closureWrites(const CXXRecordDecl *Closure,
                       const VarDecl *Variable) override {
      return All.closureWrites(Closure, Variable);
    }

  private:
    CDefaults &All;
  };
  CFlowEngine &Engine;
  CPlain Plain;
  /// Of each default, by its key: its solve with the lists ([1]) and
  /// without them ([0]).
  llvm::DenseMap<const void *, std::unique_ptr<CEntry>> Roots[2];
  /// The defaults whose solve passed its budget (overBudgetDefault).
  llvm::DenseMap<const void *, CSolverStats::EBudget> OverBudgetDefaults;
  /// Of followedDeclaration: entriesFollowed by declaration.
  llvm::DenseMap<const Decl *, bool> Followed;
  /// Of closureWrites (D1b): by closure and variable, 0 not written, 1
  /// written, 2 being scanned; each closure root's lowering, once (null: it
  /// doesn't lower).
  llvm::DenseMap<std::pair<const Decl *, const VarDecl *>, char> Writes;
  llvm::DenseMap<const FunctionDecl *, std::unique_ptr<CFunctionIR>> ClosureIRs;
  const CFunctionIR *closureIR(const CRoot &Root) {
    const auto [It, bNew] = ClosureIRs.try_emplace(Root.Function, nullptr);
    if (bNew) {
      // (With the run's lists: the owners' list facts, which the scan's reads
      // name as ownerLocalClosed's closed uses do.)
      CLoweringStats Facts;
      Facts.ConstFacts = Engine.Lowering.ConstFacts;
      Facts.bFixedFacts = Engine.Lowering.bFixedFacts;
      Facts.bLentByDeclaration = Engine.Lowering.bLentByDeclaration;
      Facts.Lists = Engine.Lists;
      std::unique_ptr<CFunctionIR> IR = lowerRoot(Root, Engine.Context, Facts);
      ClosureIRs[Root.Function] = std::move(IR);
    }
    return ClosureIRs.find(Root.Function)->second.get();
  }
  /// A callee's summary: its body's lowering, its solve (the last one, the
  /// fixed point once final), the depth of its making on Open while it is
  /// made (-1 after), the shallowest depth of a summary being made that a
  /// solve of it asked for (~0u: none).
  struct CCallee {
    std::unique_ptr<CEntry> Entry;
    std::unique_ptr<CFlowSolver> Solver;
    int Depth = -1;
    unsigned Consulted = ~0u;
    bool bFinal = false;
    /// Its solve passed its budget: no summary, final.
    bool bOverBudget = false;
    /// While it is on the stack, its round being solved (a number of the
    /// run's, never reused); of a summary that isn't final, each summary on
    /// the stack it read (directly or through another summary that isn't
    /// final), by its depth, with that summary's round then.
    uint64_t Round = 0;
    llvm::SmallVector<std::pair<unsigned, uint64_t>, 4> Rounds;
  };
  /// A summary being made read the one at \p Depth on the stack (in the round
  /// that one is in): the innermost summary being made depends on it.
  void consult(unsigned Depth) {
    CCallee &Asker = *Open.back();
    Asker.Consulted = std::min(Asker.Consulted, Depth);
    const std::pair<unsigned, uint64_t> Read{Depth, Open[Depth]->Round};
    if (!llvm::is_contained(Asker.Rounds, Read))
      Asker.Rounds.push_back(Read);
  }
  /// Whether each round \p Made (not final) read is still the stack's.
  bool current(const CCallee &Made) const {
    return llvm::all_of(Made.Rounds,
                        [&](const std::pair<unsigned, uint64_t> &Read) {
                          return Read.first < Open.size() &&
                                 Open[Read.first]->Round == Read.second;
                        });
  }
  uint64_t nRounds = 0;
  llvm::DenseMap<const FunctionDecl *, std::unique_ptr<CCallee>> Callees;
  /// The summaries being made, the outermost first.
  std::vector<CCallee *> Open;
  /// The solves of one recursive summary before the contract decides.
  static constexpr unsigned RecursionRounds = 16;

public:
  /// How often a recursive summary didn't reach its fixed point within
  /// RecursionRounds (the contract decided).
  unsigned RecursionCapHits = 0;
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
    if (bBody && !inCarryingBody(Owner, Keys[i]) && !inFormingDefinition(Owner))
      continue;
    // The members that never change: only a root whose code can hold one of
    // their sinks; in the debug mode every root (scopedReport checks it).
    if (Keys[i] == EAnnotation::SetInConstructor && !fixedScoped(Root)) {
      if (Exclusions)
        Set |= 1u << i;
      continue;
    }
    // The phase rows: only a root whose code can hold one of their sinks.
    if (Keys[i] == EAnnotation::ActorEntries)
      if (phaseGate(Root)) {
        // (The root, whose gate's exit is recorded with the answer that holds
        // at the end of the run, recordGates.)
        if (Gates && Gates->Record && Owner)
          GateRoots.try_emplace(
              std::make_pair(static_cast<const Decl *>(Owner),
                             static_cast<unsigned>(Root.Kind)),
              Root);
        continue;
      }
    Set |= 1u << i;
    if (Bodies && bBody)
      Bodies->push_back(Keys[i]);
    if (Warns &&
        (bBody || (Declared && llvm::is_contained(*Declared, Keys[i]))))
      Warns->push_back(Keys[i]);
  }
  return rowSet(Set);
}

bool CFlowEngine::listedRule(EAnnotation Key) const {
  switch (Key) {
  case EAnnotation::ActorEntries:
  case EAnnotation::ActorEntryCleared:
    return true;
  case EAnnotation::ActorEntriesOf:
  case EAnnotation::StaticStorage:
  case EAnnotation::ReturnsThreadLocal:
  case EAnnotation::ReturnsGivenThreadLocal:
  case EAnnotation::ReturnsPart:
  case EAnnotation::NotGivenBack:
  case EAnnotation::KeepsGivenFunction:
  case EAnnotation::RunsGivenFunctionInPlace:
  case EAnnotation::SetInConstructor:
  case EAnnotation::ConstMember:
  case EAnnotation::KeepsArgument:
    return false;
  }
  return false;
}

llvm::ArrayRef<CRow> CFlowEngine::rulesOf(llvm::ArrayRef<CRow> Had,
                                          bool bListed) {
  unsigned Set = 0;
  for (const CRow &Row : Had) {
    const EAnnotation Key = ruleAnnotations(Row.Annotation).front();
    if (listedRule(Key) == bListed)
      Set |= 1u << (llvm::find(Keys, Key) - Keys.begin());
  }
  return rowSet(Set);
}

llvm::ArrayRef<CRow> CFlowEngine::rowSet(unsigned Set) {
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

static const FunctionDecl *summarizedDefinition(const FunctionDecl *Callee) {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
  if (!Callee ||
      (Method && (Method->isVirtual() && !Method->hasAttr<FinalAttr>() &&
                  !Method->getParent()->hasAttr<FinalAttr>())) ||
      (Method && Method->isExplicitObjectMemberFunction()))
    return nullptr;
  // (Its definition, which the lowering lowers as any root's.)
  const FunctionDecl *Definition = Callee->getDefinition();
  if (!Definition || Definition->isTemplated() || Definition->isInvalidDecl())
    return nullptr;
  return Definition;
}

/// Whether \p Code is a listed collection's or an
/// owner's own code: a member function (also a static one) of a class of
/// NodeStableContainers or a buffer owner (isListedContainer), or of an owner
/// of OwnerTypes, or a closure written in such a function. The lists and the
/// owner facts decide what its calls give, store and convert (it is never
/// summarized), and the phase rows don't judge its body: what the user's
/// code gives it is judged at the user's call (the configuration's trust:
/// listing a class says its functions keep the lists' promises).
static bool listedOwnCode(const Decl *Code, const ASTContext &Context,
                          const CListLists *Lists) {
  const DeclContext *In = nullptr;
  if (Code)
    In = isa<DeclContext>(Code) ? cast<DeclContext>(Code)
                                : Code->getDeclContext();
  for (; In; In = In->getParent()) {
    const auto *Record = dyn_cast<CXXRecordDecl>(In);
    if (!Record || Record->isLambda())
      continue;
    const QualType Type = Context.getCanonicalTagType(Record);
    // (The innermost class that isn't a closure decides; a class related to
    // a listed container is its own code too: nested in it, its iterators,
    // its views, its node class, the coordinator's D3 decision of
    // 2026-12-13, relatedContainerOf.)
    return isListedContainer(Type, Context) ||
           ownerKindOf(Type, Context) != EOwnerKind::None ||
           (Lists && relatedContainerOf(Record, *Lists, Context));
  }
  return false;
}

const CListLists *CFlowEngine::listsFor(llvm::ArrayRef<CRow> Had) const {
  if (!Lists)
    return nullptr;
  for (const CRow &Row : Had)
    if (ruleAnnotations(Row.Annotation).front() == EAnnotation::ActorEntries)
      return Lists;
  return nullptr;
}

/// Whether \p Seeds give a capture a place (not only null, a function or
/// what can't be told), or a captured object handles (CClosureSeeds::
/// Handles).
static bool seedsPlace(const CClosureSeeds &Seeds) {
  auto Any = [](const auto &Map) {
    for (const auto &Each : Map)
      for (const CSeedTarget &Target : Each.second)
        if (Target.Kind == ETarget::Place)
          return true;
    return false;
  };
  return Any(Seeds.ByCopy) || Any(Seeds.Designates) || Any(Seeds.Holds) ||
         !Seeds.Handles.empty() || !Seeds.FollowsUnnamed.empty();
}

std::optional<EGate> CFlowEngine::phaseGate(const CRoot &Root) {
  // (Every gate open: every root scoped, the debug mode `ungated`.)
  if (Gates && Gates->bUngated)
    return std::nullopt;
  // (A closure's root its makers seeded with a place (D1a): what its
  // captures hold reaches it by the seed, not by what its code names; the
  // body follows what a keeping into a capture gave it (F1b), so it is
  // judged: asked before the answer is kept, since the seeds come with the
  // makers' verification.) (And one a closure object was captured into:
  // how its body uses that object is scanned, the eighth review's F1,
  // CVerification::closureUses.)
  if (Root.Kind == ERootKind::Lambda)
    if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Root.Function))
      if (const auto It = Credits.Seeds.find(Method->getParent());
          (It != Credits.Seeds.end() && seedsPlace(It->second)) ||
          Credits.HoldClosures.contains(Method->getParent()))
        return std::nullopt;
  const auto Key = std::make_pair(
      Root.Default ? static_cast<const void *>(Root.Default)
                   : static_cast<const void *>(ownerOf(Root)),
      static_cast<unsigned>(Root.Kind));
  if (const auto It = PhaseScoped.find(Key); It != PhaseScoped.end())
    return It->second;
  // (The rows run only for the sinks of a phase flag's holders, the
  // translation unit declaring no member the collection rule follows: only a
  // root with such a sink in its own code can have a finding.)
  if (bPhaseFlagsOnly)
    return PhaseScoped[Key] = flagsOnlyGate(Root);
  // (A listed collection's or an owner's own code is judged as any code but
  // for what it does to its own object, which the lists decide at the user's
  // call: CFunctionIR::bListedOwnCode, ESilent::ListedOwnObject; a function
  // of it that nothing judged can enter by a parameter has nothing else.)
  if (listedCodeTakesNothing(Root))
    return PhaseScoped[Key] = EGate::ListedOwnCodeNoArgument;
  CFlagScan Scan = flagScan(Root);
  if (!rootMayChangeFixed(
          Root, Context, *ConstFacts,
          [](const FieldDecl *Field) { return entriesFollowed(Field); },
          [](const FieldDecl *) { return false; },
          // An entry unlinked by another list (sink 7), of a list that can't
          // be told: judged by type, wherever it is called. A member function
          // of a class whose objects hold a followed member whose result its
          // body gives (the summary, CFlowSolver::calleeSummary): what it
          // returns of its object, called on `this` too.
          [this](const FunctionDecl *Callee) {
            if (unlinkedParameterOf(dyn_cast<CXXMethodDecl>(Callee)))
              return true;
            const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
            return Method && summarizedDefinition(Callee) &&
                   (Callee->getReturnType()->isReferenceType() ||
                    Callee->getReturnType()->isPointerType()) &&
                   phaseHoldsType(
                       Context.getCanonicalTagType(Method->getParent()));
          },
          // A holder of such members, or a container of holders (sinks 3 to
          // 6): its replacement, end or move removes from them wherever it
          // is.
          [this](QualType Type) { return phaseHoldsType(Type); },
          // What a cast that takes const away gives of a listed container or
          // a holder (a getter's `const_cast<TCMap<...> &>(f_Items())`, which
          // names no member): the rows judge the members it may be.
          [this](QualType Type) { return phaseFollowsType(Type); },
          // A holder of a phase flag moved out, made again or ended by
          // `delete` (entriesFlag): its flag taken or overwritten; a sink of
          // the check's record (flagScan).
          [&Scan](const Expr *E) { return Scan.sink(E); },
          [&Scan](QualType Type) { return Scan.named(Type); }))
    return PhaseScoped[Key] = EGate::NoPhaseSink;
  return PhaseScoped[Key] = std::nullopt;
}

bool CFlowEngine::listedCodeTakesNothing(const CRoot &Root) {
  return Root.Kind == ERootKind::Function && Root.Function &&
         listedOwnCode(ownerOf(Root), Context, Lists) &&
         llvm::none_of(Root.Function->parameters(), [&](const ParmVarDecl *Each) {
           const QualType Type = Each->getType();
           if (writtenWithTemplateParameter(Type) ||
               listedArgumentType(Type, Context))
             return false;
           // (Any level of a reference or pointer that isn't to const, or a
           // class by value, which can hold one.)
           QualType Level = Type;
           while (Level->isReferenceType() || Level->isPointerType()) {
             Level = Level->getPointeeType();
             if (!Level.isConstQualified())
               return true;
           }
           return Level->getAsCXXRecordDecl() != nullptr;
         });
}

std::optional<EGate> CFlowEngine::flagsOnlyGate(const CRoot &Root) {
  // (The sink's declarations first, the cheaper question.)
  if (!flagSinkMayBeIn(Root))
    return EGate::FlagsOnlyNoSinkOwner;
  CFlagScan Scan = flagScan(Root);
  if (!rootMayChangeFixed(
          Root, Context, *ConstFacts, [](const FieldDecl *) { return false; },
          [](const FieldDecl *) { return false; }, nullptr, nullptr, nullptr,
          [&Scan](const Expr *E) { return Scan.sink(E); },
          [&Scan](QualType Type) { return Scan.named(Type); }))
    return EGate::FlagsOnlyNoSink;
  // (A function of a listed collection's or an owner's own code that no
  // parameter can bring anything into: ListedOwnObject's, as in phaseGate.)
  if (listedCodeTakesNothing(Root))
    return EGate::ListedOwnCodeNoArgument;
  return std::nullopt;
}

CFlowEngine::CFlagScan CFlowEngine::flagScan(const CRoot &Root) {
  CFlagScan Scan{*this};
  Scan.bErasedOwner = FlagRecord && !FlagRecord->Erased.empty() &&
                      flagSinkMayBeIn(Root, /*bErased=*/true);
  return Scan;
}

bool CFlowEngine::CFlagScan::sink(const Expr *E) {
  if (!Engine.FlagRecord)
    return false;
  if (Engine.FlagRecord->Sinks.contains(E))
    return true;
  // A type-erased operand: a holder only if the root also names one, or a
  // call gives the pointer (what the call's summary gives the rows).
  const auto It = Engine.FlagRecord->Erased.find(E);
  if (It == Engine.FlagRecord->Erased.end())
    return false;
  bErased = true;
  return bNamesHolder || Engine.erasedFromCall(It->second);
}

bool CFlowEngine::CFlagScan::named(QualType Type) {
  if (!bErasedOwner || bNamesHolder || Type.isNull())
    return false;
  Type = Type.getNonReferenceType();
  if (Type->isPointerType())
    Type = Type->getPointeeType();
  if (Type->isDependentType() || !Engine.phaseHoldsFlag(Type))
    return false;
  bNamesHolder = true;
  return bErased;
}

bool CFlowEngine::erasedFromCall(const Expr *Operand) {
  if (!Operand)
    return false;
  // (A call, or a local initialized by one, whose result the rows can take
  // as a place: one the solver summarizes, a member function of a class that
  // holds a phase flag (followedClass); any other call's result is what
  // can't be told, of no class here, which no flag judgement takes,
  // NotAPlace.)
  Operand = Operand->IgnoreParenCasts();
  if (const auto *Ref = dyn_cast<DeclRefExpr>(Operand))
    if (const auto *Local = dyn_cast<VarDecl>(Ref->getDecl());
        Local && Local->isLocalVarDecl() && Local->getInit())
      Operand = Local->getInit()->IgnoreParenCasts();
  const auto *Call = dyn_cast<CallExpr>(Operand);
  const auto *Method =
      Call ? dyn_cast_or_null<CXXMethodDecl>(Call->getDirectCallee()) : nullptr;
  return Method &&
         phaseHoldsFlag(Context.getCanonicalTagType(Method->getParent()));
}

bool CFlowEngine::flagSinkMayBeIn(const CRoot &Root, bool bErased) {
  // (Once: the declarations each sink is written in, from the innermost one
  // its parents reach out through the declaration contexts around it. A sink
  // in a default argument or a default member initializer is code of the
  // roots that use it too: then every root is scanned.)
  if (!bFlagSinkOwnersKnown) {
    bFlagSinkOwnersKnown = true;
    llvm::SmallVector<std::pair<const Stmt *, bool>, 0> Sinks;
    if (FlagRecord) {
      for (const Stmt *Sink : FlagRecord->Sinks)
        Sinks.push_back({Sink, false});
      for (const auto &[Sink, Operand] : FlagRecord->Erased)
        Sinks.push_back({Sink, true});
    }
    for (const auto &[Sink, bSinkErased] : Sinks) {
      llvm::DenseSet<const Decl *> &Owners =
          bSinkErased ? ErasedSinkOwners : FlagSinkOwners;
      llvm::SmallVector<DynTypedNode, 4> Work{DynTypedNode::create(*Sink)};
      llvm::DenseSet<const void *> Seen;
      while (!Work.empty() && !bFlagSinkAnywhere) {
        const DynTypedNode Node = Work.pop_back_val();
        if (!Seen.insert(Node.getMemoizationData()).second)
          continue;
        // (A lambda's or a block's body: its call operator or its block,
        // the root its code is, besides the code around it.)
        if (const auto *Lambda = Node.get<LambdaExpr>())
          if (const CXXMethodDecl *Operator = Lambda->getCallOperator()) {
            Owners.insert(Operator);
            Owners.insert(Operator->getCanonicalDecl());
          }
        if (const auto *Block = Node.get<BlockExpr>())
          Owners.insert(Block->getBlockDecl());
        if (const auto *Declared = Node.get<Decl>()) {
          for (const Decl *Each = Declared; Each;
               Each = Each->getDeclContext()
                          ? dyn_cast<Decl>(Each->getDeclContext())
                          : nullptr) {
            if (isa<ParmVarDecl, FieldDecl>(Each))
              bFlagSinkAnywhere = true;
            Owners.insert(Each->getCanonicalDecl());
            Owners.insert(Each);
          }
          continue;
        }
        for (const DynTypedNode &Parent : Context.getParents(Node))
          Work.push_back(Parent);
      }
    }
  }
  if (bFlagSinkAnywhere || Root.Default)
    return true;
  const Decl *Owner = ownerOf(Root);
  if (!Owner)
    return false;
  auto In = [&](const llvm::DenseSet<const Decl *> &Owners) {
    return Owners.contains(Owner) || Owners.contains(Owner->getCanonicalDecl());
  };
  return In(ErasedSinkOwners) || (!bErased && In(FlagSinkOwners));
}

bool CFlowEngine::phaseHoldsType(QualType Type) {
  const auto [It, bNew] = HoldsActorEntries.try_emplace(
      Type.getNonReferenceType()
          .getCanonicalType()
          .getUnqualifiedType()
          .getTypePtr(),
      false);
  if (bNew) {
    llvm::SmallVector<const FieldDecl *, 4> Held, Elements;
    phaseHeldEntries(Type, Held, Elements, Context, &HoldsNoEntries);
    It->second = !Held.empty() || !Elements.empty();
    // (Or an owner of any kind that refers to such a holder: what it refers
    // to is handed out with it)
    QualType Referred;
    if (!It->second &&
        referringOwner(Type.getNonReferenceType()->getAsCXXRecordDecl(),
                       &Referred) &&
        !Referred.isNull()) {
      llvm::SmallVector<const FieldDecl *, 4> Of, OfElements;
      phaseHeldEntries(Referred, Of, OfElements, Context, &HoldsNoEntries);
      HoldsActorEntries[Type.getNonReferenceType()
                            .getCanonicalType()
                            .getUnqualifiedType()
                            .getTypePtr()] = !Of.empty() || !OfElements.empty();
    }
    return HoldsActorEntries[Type.getNonReferenceType()
                                 .getCanonicalType()
                                 .getUnqualifiedType()
                                 .getTypePtr()];
  }
  return It->second;
}

bool CFlowEngine::phaseHoldsFlag(QualType Type) {
  // (The one answer per class, shared with the check's matchers.)
  return holdsPhaseFlag(Type.getNonReferenceType());
}

bool CFlowEngine::phaseFollowsType(QualType Type) {
  return isListedContainer(Type.getNonReferenceType(), Context) ||
         phaseHoldsType(Type);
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

bool CFlowEngine::holdsCarrying(QualType Type, EAnnotation Annotation) {
  if (Type.isNull())
    return true;
  const auto *Class = Type.getNonReferenceType()
                          ->getBaseElementTypeUnsafe()
                          ->getAsCXXRecordDecl();
  if (!Class || !Class->hasDefinition())
    return false;
  Class = Class->getDefinition();
  const auto [It, bNew] = HoldsCarrying.try_emplace(
      {Class, static_cast<unsigned>(Annotation)}, false);
  if (!bNew)
    return It->second;
  bool bHolds = false;
  for (const CXXBaseSpecifier &Base : Class->bases())
    bHolds = bHolds || holdsCarrying(Base.getType(), Annotation);
  for (const FieldDecl *Field : Class->fields())
    bHolds = bHolds || carries(Field, Annotation) ||
             (!Field->getType()->isReferenceType() &&
              holdsCarrying(Field->getType(), Annotation));
  HoldsCarrying[{Class, static_cast<unsigned>(Annotation)}] = bHolds;
  return bHolds;
}

/// The type of the object \p Place of \p IR designates, null when it can't
/// be told.
static QualType placeTypeOf(const CPlace &Place, const CFunctionIR &IR,
                            ASTContext &Context) {
  QualType Type;
  switch (Place.Root) {
  case ERoot::Local:
  case ERoot::ParamReferent:
  case ERoot::Global:
  case ERoot::ThreadLocal:
  case ERoot::Captured:
    if (const auto *Value = dyn_cast_or_null<ValueDecl>(
            Place.anchorDecl()))
      Type = Value->getType();
    break;
  case ERoot::This:
    if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(IR.Owner))
      Type = Context.getCanonicalTagType(Method->getParent());
    break;
  case ERoot::ReturnSlot:
    if (const auto *Function = dyn_cast_or_null<FunctionDecl>(IR.Owner))
      Type = Function->getReturnType();
    break;
  case ERoot::StaticLiteral:
  case ERoot::Temporary:
  case ERoot::Heap:
  case ERoot::Exception:
  case ERoot::MakerObject:
    Type = Place.Type;
    break;
  case ERoot::Synthetic:
    return QualType();
  }
  for (const CStep &Step : Place.Path) {
    if (Type.isNull())
      return Type;
    Type = Type.getNonReferenceType();
    switch (Step.Kind) {
    case EStep::Field:
      if (const auto *Field = dyn_cast_or_null<FieldDecl>(Step.Declaration))
        Type = Field->getType();
      else
        return QualType();
      break;
    case EStep::Base:
      if (const auto *Base = dyn_cast_or_null<CXXRecordDecl>(Step.Declaration))
        Type = Context.getCanonicalTagType(Base);
      else
        return QualType();
      break;
    case EStep::Element:
      if (const ArrayType *Array = Context.getAsArrayType(Type))
        Type = Array->getElementType();
      else if (Type->isPointerType())
        Type = Type->getPointeeType();
      else
        return QualType();
      break;
    case EStep::Deref:
      if (Type->isPointerType())
        Type = Type->getPointeeType();
      break;
    case EStep::Any:
      return QualType();
    }
  }
  return Type;
}

bool CFlowEngine::carrying(const Decl *Declared, EAnnotation Annotation) {
  if (!Declared)
    return false;
  const auto [It, bNew] = Carrying.try_emplace(
      {Declared, static_cast<unsigned>(Annotation)}, false);
  if (bNew)
    It->second = carries(Declared, Annotation);
  return It->second;
}

bool CFlowEngine::calleeCarrying(const FunctionDecl *Callee,
                                 EAnnotation Annotation) {
  if (!Callee)
    return false;
  const auto [It, bNew] = CalleeCarrying.try_emplace(
      {Callee, static_cast<unsigned>(Annotation)}, false);
  if (bNew)
    It->second = carrying(Callee, Annotation) ||
                 llvm::any_of(Callee->parameters(),
                              [&](const ParmVarDecl *Parameter) {
                                return carrying(Parameter, Annotation);
                              });
  return It->second;
}

/// Whether the function of \p IR has a parameter the axiom of RULES §0 is
/// checked on (EAnnotation::KeepsArgument), and an instruction through which
/// what it designates could be kept: a store not named a local's, a return,
/// a closure that leaves, a call or construction (a parameter declared
/// DMibKeepsArgument), what can't be told.
static bool constParameterCanBeKept(const CFunctionIR &IR) {
  const auto *Function = dyn_cast_or_null<FunctionDecl>(IR.Owner);
  if (!Function || llvm::none_of(Function->parameters(),
                                 [](const ParmVarDecl *Parameter) {
                                   return carries(Parameter,
                                                  EAnnotation::KeepsArgument);
                                 }))
    return false;
  const QualType Result = Function->getReturnType();
  const bool bGivesView = Result->isReferenceType() || Result->isPointerType();
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Made : Block.Instructions)
      switch (Made.Op) {
      case EOp::Ret:
        if (bGivesView)
          return true;
        break;
      case EOp::RampRet:
      case EOp::Unknown:
        return true;
      case EOp::Call:
      case EOp::Construct:
        if (const auto *Callee =
                dyn_cast_or_null<FunctionDecl>(Made.Declaration))
          for (unsigned i = 0; i < Callee->getNumParams(); ++i)
            if (keepsArgument(Callee, i))
              return true;
        break;
      case EOp::MkClosure:
        if (static_cast<EClosure>(Made.Kind) == EClosure::Leaves)
          return true;
        break;
      case EOp::Store:
        if (Made.Target.Kind != EOperand::Place ||
            Made.Target.Id >= IR.Places.size() ||
            (IR.Places[Made.Target.Id].Root != ERoot::Local &&
             IR.Places[Made.Target.Id].Root != ERoot::Temporary))
          return true;
        break;
      default:
        break;
      }
  return false;
}

bool CFlowEngine::solveNeeded(const CRoot &Root, const CFunctionIR &IR,
                              llvm::ArrayRef<CRow> Had,
                              const llvm::BitVector *Kept) {
  // Each row by its cell and site (no default: a site added decides here):
  // what the verification judges there, asked of the IR below.
  llvm::SmallVector<EAnnotation, 4> NamedRules, CopiedRules, FormedRules;
  bool bCast = false;
  auto Add = [](llvm::SmallVectorImpl<EAnnotation> &Into, EAnnotation Rule) {
    if (!llvm::is_contained(Into, Rule))
      Into.push_back(Rule);
  };
  for (const CRow &Row : Had) {
    switch (Row.Cell) {
    case ECell::Source:
    case ECell::Call:
      // Read at the root's own sinks only.
      continue;
    case ECell::Sink:
    case ECell::Leaving:
      break;
    }
    switch (Row.Site) {
    case ESite::Load:
    case ESite::CallResult:
    case ESite::AwaitResult:
    case ESite::CollectionElement:
    case ESite::KeptParameter:
    case ESite::MemberElement:
    case ESite::CallParameter:
      continue;
    // Judged where the declaration is formed into a pointer: the naming
    // rule, outside the solve.
    case ESite::PointerFormation:
      continue;
    // A pointer to a function carrying the annotation, formed in the root:
    // judged where it leaves.
    case ESite::FunctionLeaves:
      Add(FormedRules, Row.Annotation);
      continue;
    // A parameter the axiom is checked on (by reference or pointer to const)
    // and a way out of the frame its referent could take.
    case ESite::ConstParameterKept:
      if (constParameterCanBeKept(IR))
        return true;
      continue;
    // A store into what the IR names carrying the annotation; a whole copy
    // of an object holding a member that carries it (a member read before
    // it has its value).
    case ESite::Store:
      Add(NamedRules, Row.Annotation);
      Add(CopiedRules, Row.Annotation);
      continue;
    // A view of what the IR names carrying the annotation, or a cast that
    // removes const from what traces to no declaration (judged by type).
    case ESite::MutableViewEscapes:
      Add(NamedRules, Row.Annotation);
      bCast = true;
      continue;
    // What the IR names: a callee's or an actor call's target's parameter,
    // the function's own result, an annotated collection.
    case ESite::Argument:
    case ESite::Return:
    case ESite::Coreturn:
    case ESite::BoundArgument:
    case ESite::CollectionConstruct:
    case ESite::CollectionAssign:
    case ESite::CollectionCall:
    case ESite::SlotResult:
      Add(NamedRules, Row.Annotation);
      continue;
    // The members that never change: the roots rowsOf scopes them to.
    case ESite::Changed:
    case ESite::HolderChanged:
    case ESite::FixedViewLeaves:
      if (fixedScoped(Root))
        return true;
      continue;
    // The phase rows: the roots rowsOf scopes them to.
    case ESite::EntriesLost:
    case ESite::EntriesHandedOut:
      if (phaseScoped(Root))
        return true;
      continue;
    // A removal of a member a pointer is declared to be cleared with: the
    // phase rows find it (entriesCleared), in the roots they scope.
    case ESite::Removal:
      continue;
    // Judged on the function's own body, which a rule of these has only
    // where the root is in it (rowsOf): every such root.
    case ESite::Kept:
    case ESite::Vouched:
    case ESite::AwaitedCall:
    case ESite::InPlaceCall:
    case ESite::LetGo:
      return true;
    }
  }
  auto Named = [&](const Decl *Declared) {
    return Declared && llvm::any_of(NamedRules, [&](EAnnotation Rule) {
             return carrying(Declared, Rule);
           });
  };
  auto Callee = [&](const Decl *Declared) {
    const auto *Function = dyn_cast_or_null<FunctionDecl>(Declared);
    return Function && llvm::any_of(NamedRules, [&](EAnnotation Rule) {
             return calleeCarrying(Function, Rule);
           });
  };
  auto Formed = [&](const Decl *Declared) {
    return Declared && llvm::any_of(FormedRules, [&](EAnnotation Rule) {
             return carrying(Declared, Rule);
           });
  };
  auto Copied = [&](QualType Type) {
    return llvm::any_of(CopiedRules, [&](EAnnotation Rule) {
      return holdsCarrying(Type, Rule);
    });
  };
  // A capture written, of a lambda (its field) or a block (named by the
  // variable it copies): the capture credits other roots' solves read
  // (SOLVER.md §9k), written where a store's destination is one: a place
  // isCaptureMember holds of, the one predicate CVerification::store asks
  // (also a lambda's field a lambda that captured it by reference names as
  // its root). A store's destination is one only where the root uses such a
  // place other than by loading what it holds: as a store's destination,
  // its address, an operand (a call's result may refer to its object or an
  // argument), a `field` step to it.
  auto CaptureMember = [](const Decl *Declared) {
    return isa_and_nonnull<VarDecl>(Declared) ||
           (isa_and_nonnull<FieldDecl>(Declared) &&
            cast<FieldDecl>(Declared)->getParent()->isLambda());
  };
  auto Capture = [&](const COperand &Operand) {
    if ((Operand.Kind != EOperand::Place &&
         Operand.Kind != EOperand::Address &&
         Operand.Kind != EOperand::Object) ||
        Operand.Id >= IR.Places.size())
      return false;
    return isCaptureMember(IR.Places[Operand.Id]);
  };
  if (Named(IR.Owner))
    return true;
  if (!NamedRules.empty()) {
    for (const CPlace &Place : IR.Places) {
      switch (Place.Root) {
      case ERoot::Local:
      case ERoot::ParamReferent:
      case ERoot::Global:
      case ERoot::ThreadLocal:
      case ERoot::Captured:
      case ERoot::Synthetic:
        if (Named(Place.anchorDecl()))
          return true;
        break;
      case ERoot::This:
      case ERoot::StaticLiteral:
      case ERoot::Temporary:
      case ERoot::Heap:
      case ERoot::ReturnSlot:
      case ERoot::Exception:
      case ERoot::MakerObject:
        break;
      }
      for (const CStep &Step : Place.Path)
        if (Named(Step.Declaration))
          return true;
    }
    for (const CDiscard &Discard : IR.Discards)
      if (Named(Discard.Declared))
        return true;
  }
  for (unsigned iBlock = 0; iBlock < IR.Blocks.size(); ++iBlock) {
    if (Kept && !Kept->test(iBlock))
      continue;
    for (const CInstruction &Made : IR.Blocks[iBlock].Instructions) {
      // A closure made, a default applied.
      if (Made.Op == EOp::MkClosure || Made.Op == EOp::Default)
        return true;
      if ((Made.Op != EOp::Load && Capture(Made.Target)) ||
          Capture(Made.Callee) || llvm::any_of(Made.Operands, Capture))
        return true;
      if (Made.Op == EOp::Field && CaptureMember(Made.Declaration))
        return true;
      if (!FormedRules.empty() &&
          ((Made.Op == EOp::FormFn && Formed(Made.Declaration)) ||
           llvm::any_of(Made.Operands, [&](const COperand &Operand) {
             return Operand.Kind == EOperand::Function &&
                    Formed(Operand.Function);
           })))
        return true;
      if (bCast && Made.Op == EOp::Pointer &&
          static_cast<EPointer>(Made.Kind) == EPointer::Unconst &&
          (Made.bUntraced || Made.bUntracedPlace))
        return true;
      if (!CopiedRules.empty()) {
        if (Made.Op == EOp::Store && !Made.Operands.empty() &&
            Made.Operands[0].Kind == EOperand::Object &&
            Copied(Made.Operands[0].Id < IR.Places.size()
                       ? placeTypeOf(IR.Places[Made.Operands[0].Id], IR,
                                     Context)
                       : QualType()))
          return true;
        if (const auto *Method =
                dyn_cast_or_null<CXXMethodDecl>(Made.Declaration))
          if (const auto *Constructor = dyn_cast<CXXConstructorDecl>(Method);
              ((Constructor && Constructor->isCopyOrMoveConstructor()) ||
               Method->isCopyAssignmentOperator() ||
               Method->isMoveAssignmentOperator()) &&
              Copied(Context.getCanonicalTagType(Method->getParent())))
            return true;
      }
      if (NamedRules.empty())
        continue;
      if (Named(Made.Declaration) || Named(Made.Awaited) ||
          llvm::any_of(Made.Traced, Named) ||
          llvm::any_of(Made.OperandTraced,
                       [&](const auto &Each) { return Named(Each.second); }))
        return true;
      // The callee's parameters; the target of an actor call the binder
      // models and its parameters (boundCallOf's targets: what the lowering
      // recorded, a function given as an operand, `f_Bind`'s template
      // argument).
      if (Callee(Made.Declaration) || Callee(Made.Awaited) ||
          Callee(Made.BoundTarget) ||
          llvm::any_of(Made.Operands, [&](const COperand &Operand) {
            return Operand.Kind == EOperand::Function &&
                   Callee(Operand.Function);
          }))
        return true;
      if (const auto *Binder = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
          Binder && Binder->getIdentifier() &&
          (Binder->getName() == "f_Bind" ||
           Binder->getName() == "f_BindByValue"))
        if (const TemplateArgumentList *Arguments =
                Binder->getTemplateSpecializationArgs())
          for (const TemplateArgument &Argument : Arguments->asArray())
            if (Argument.getKind() == TemplateArgument::Declaration &&
                Callee(Argument.getAsDecl()))
              return true;
    }
  }
  return false;
}

void CFlowEngine::run(std::function<void(const CRowFinding &)> Report,
                      std::function<void(const CRefusedRoot &)> Refused) {
  if (bRun)
    return;
  bRun = true;
  Defaults->Report = Report;
  // The phase rows' budget of a solve: the phase rule's
  // options, with its lists.
  if (Lists)
    Defaults->Budget = {Lists->WorkBudget, Lists->PlaceBudget};
  Lowering.Exclusions = Exclusions;
  ConstFacts = std::make_unique<CCastAwayConstFacts>(
      CastAwayConst ? *CastAwayConst : castAwayConstBuiltInOptions());
  Lowering.ConstFacts = ConstFacts.get();
  Lowering.Lists = Lists;
  Lowering.bFixedFacts = llvm::any_of(Rows, [](const CRow &Row) {
    return Row.Annotation == EAnnotation::SetInConstructor ||
           Row.Annotation == EAnnotation::ConstMember;
  });
  Lowering.bLentByDeclaration = llvm::any_of(Rows, [](const CRow &Row) {
    return Row.Site == ESite::ConstParameterKept;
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
  // (D3) The classes related to the listed containers of the unit (every
  // listed container template's, before the first question: the answers
  // don't depend on their order) and of the members the phase rows follow:
  // their code is the containers' own (listedOwnCode).
  if (Lists)
    registerAllListedContainers(*Lists, Context);
  if (Lists)
    for (const Decl *Declared : AnnotatedDecls)
      if (const auto *Field = dyn_cast<FieldDecl>(Declared);
          Field && entriesFollowed(Field))
        registerListedContainer(Field->getType(), *Lists, Context);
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
      if (const auto *Method = dyn_cast<CXXMethodDecl>(Root.Function)) {
        ByClosure[Method->getParent()].push_back(&Root);
        Defaults->ClosureRoots[Method->getParent()].push_back(Root);
        if (Root.Lambda && !Root.bUnparented)
          Defaults->Lambdas.try_emplace(Root.Function, Root);
      }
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
      // No rule evaluates anything in a root it doesn't have. (Each rule on
      // the solve of its own run, with the lists or without them, rulesOf.)
      const llvm::ArrayRef<CRow> RootRows = rowsOf(*Root);
      for (const bool bListed : {true, false}) {
        const llvm::ArrayRef<CRow> Had =
            listsFor(RootRows) ? rulesOf(RootRows, bListed)
            : bListed          ? llvm::ArrayRef<CRow>()
                               : RootRows;
        if (Had.empty())
          continue;
        CLoweringStats Unused;
        Unused.ConstFacts = Lowering.ConstFacts;
        Unused.bFixedFacts = Lowering.bFixedFacts;
        Unused.bLentByDeclaration = Lowering.bLentByDeclaration;
        Unused.Lists = listsFor(Had);
        std::unique_ptr<CFunctionIR> IR = lowerRoot(*Root, Context, Unused);
        // A root that isn't analysed asks everything (CVerification::askedOf):
        // what it reads can't be told.
        if (!IR) {
          Into.Asked.insert(nullptr);
          continue;
        }
        if (!bListed || !listsFor(RootRows) || rulesOf(RootRows, false).empty())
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
        // (Its findings are dropped; the removals it meets aren't verified.)
        CFlowSolver Solver(*IR, Context, Contracts, Defaults->of(*IR));
        verifyRows(Had, Solver, Context, Types, [](const CRowFinding &) {},
                   &Scratch, &Defaults->of(*IR));
        Solver.solve();
        // (Past its budget: not analysed, so it asks everything.)
        if (Solver.overBudget())
          Into.Asked.insert(nullptr);
      }
    }
    return Into;
  };
  llvm::DenseMap<const Decl *, std::unique_ptr<llvm::DenseSet<const Decl *>>>
      Asks;
  Credits.RootAsks =
      [&, OwnAsks](const Decl *Closure) -> const llvm::DenseSet<const Decl *> * {
    std::unique_ptr<llvm::DenseSet<const Decl *>> &Slot = Asks[Closure];
    if (Slot)
      return Slot.get();
    // By its pointer: OwnAsks solves roots, whose defaults, verified for the
    // first time there, can ask another closure (an insertion here that moves
    // the map's slots).
    Slot = std::make_unique<llvm::DenseSet<const Decl *>>();
    llvm::DenseSet<const Decl *> *Into = Slot.get();
    // The closures reachable by making, each once.
    llvm::DenseSet<const Decl *> Seen{Closure};
    llvm::SmallVector<const Decl *, 4> Work{Closure};
    while (!Work.empty()) {
      const COwn &Each = OwnAsks(Work.pop_back_val());
      Into->insert(Each.Asked.begin(), Each.Asked.end());
      for (const Decl *Made : Each.Made)
        if (Seen.insert(Made).second)
          Work.push_back(Made);
    }
    return Into;
  };
  // The slots and collections of each rule by type, for a cast that removes
  // const from what names no declaration (CONTRACTS.md §2.5.0): one walk of
  // the translation unit, when first asked.
  Credits.bListViews = Exclusions && Exclusions->bList;
  Credits.RemovesFrom = RemovesFrom;
  Credits.Silences = Silences;
  Credits.Keeps = Keeps;
  Credits.FlagRecord = FlagRecord;
  Credits.bConstCheckEnabled = CastAwayConst && CastAwayConst->bEnabled;
  // Also those the traversal scope leaves out, a precompiled header's (an
  // annotated declaration is a fact wherever it is declared), read when
  // first asked.
  bool bOutsideScopeRead = false;
  Credits.EachAnnotated =
      [&](llvm::function_ref<void(const Decl *)> Each) {
        if (!bOutsideScopeRead) {
          bOutsideScopeRead = true;
          llvm::DenseSet<const Decl *> Met(AnnotatedDecls.begin(),
                                           AnnotatedDecls.end());
          eachAnnotatedOutsideScope(Context, false, [&](const Decl *Declared) {
            if (Met.insert(Declared).second)
              AnnotatedDecls.push_back(Declared);
            return true;
          });
        }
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
  // (F1b, ESilent::FollowedIntoClosure) The phase rows' findings at keepings
  // into closures' captures that the closures' bodies follow, with the order
  // of the root that made them; and of each closure class, the first order
  // of its roots and whether one of them isn't analysed for the phase rows
  // (refused, over the budget, not lowered or not verified with the lists).
  struct CClosureAnalysed {
    unsigned First = ~0u;
    bool bNotAnalysed = false;
    /// Its roots (each specialization of its call operator).
    llvm::SmallPtrSet<const Decl *, 2> Roots;
    /// Whether one of its roots is a coroutine (its IR has a coroutine's
    /// parts).
    bool bCoroutine = false;
  };
  std::vector<std::pair<CRowFinding, unsigned>> FollowedFindings;
  llvm::DenseMap<const CXXRecordDecl *, CClosureAnalysed> ClosuresAnalysed;
  unsigned Order = 0;
  for (const CRoot &Root : Roots) {
    // (Of a closure's root: whether it is analysed, set where it is.)
    const unsigned ThisOrder = Order++;
    bool bAnalysed = false, bInert = false, bCoroutine = false;
    const auto *ClosureMethod = Root.Kind == ERootKind::Lambda
                                    ? dyn_cast_or_null<CXXMethodDecl>(
                                          Root.Function)
                                    : nullptr;
    auto NoteClosure = llvm::make_scope_exit([&] {
      if (!ClosureMethod)
        return;
      CClosureAnalysed &Each = ClosuresAnalysed[ClosureMethod->getParent()];
      Each.First = std::min(Each.First, ThisOrder);
      Each.Roots.insert(Root.Function);
      Each.bCoroutine |= bCoroutine;
      Each.bNotAnalysed |= !bAnalysed && !bInert;
    });
    if (const std::optional<EExclusion> Reason = notVerified(Root, SM)) {
      if (Exclusions)
        Exclusions->add("selection", *Reason,
                        ownerOf(Root) ? ownerOf(Root)->getLocation()
                                      : SourceLocation());
      continue;
    }
    const Decl *Owner = ownerOf(Root);
    llvm::SmallVector<EAnnotation, 4> RootWarns, Bodies;
    const llvm::ArrayRef<CRow> RootRows = rowsOf(Root, &RootWarns, &Bodies);
    // (Of a closure's root that holds no sink of the phase rows: analysed as
    // one that gives nothing, by the scoping's proof, phaseScoped; F1b.)
    if (ClosureMethod &&
        llvm::any_of(Rows,
                     [](const CRow &Row) {
                       return ruleAnnotations(Row.Annotation).front() ==
                              EAnnotation::ActorEntries;
                     }) &&
        !phaseScoped(Root))
      bInert = true;
    if (RootRows.empty()) {
      if (Exclusions)
        Exclusions->add("selection", EExclusion::NoRuleHas,
                        Owner ? Owner->getLocation() : SourceLocation());
      continue;
    }
    for (const EAnnotation Key : Bodies)
      if (!llvm::is_contained(BodyRulesWithRoots, Key))
        BodyRulesWithRoots.push_back(Key);
    // THE RULES ARE INDEPENDENT (rulesOf): a root with rows of a rule judged
    // with the lists is lowered, solved and verified once with them for those
    // rules, then once without them for every other rule, as a root without
    // the first is; each pass is refused and reported on its own.
    llvm::ArrayRef<CRow> Passes[2] = {{}, RootRows};
    llvm::SmallVector<EAnnotation, 4> PassWarns[2];
    if (listsFor(RootRows)) {
      Passes[0] = rulesOf(RootRows, true);
      Passes[1] = rulesOf(RootRows, false);
      for (const EAnnotation Each : RootWarns)
        PassWarns[listedRule(Each) ? 0 : 1].push_back(Each);
    } else
      PassWarns[1] = RootWarns;
    for (unsigned Pass = 0; Pass < 2; ++Pass) {
      const llvm::ArrayRef<CRow> Had = Passes[Pass];
      if (Had.empty())
        continue;
      const llvm::SmallVector<EAnnotation, 4> &Warns = PassWarns[Pass];
      const size_t nRefused = Lowering.RefusedAt.size();
      // (The pass with the lists: the phase rows'.)
      const bool bLists = listsFor(Had) != nullptr;
      if (Root.Default) {
        // A default's root: solved (and verified) once, by the first use
        // that asks, or here.
        if (!Defaults->solutionOf(Root.Default, bLists) && Owner) {
          if (Lowering.RefusedAt.size() > nRefused) {
            Refusals.insert(Owner);
            if (!Warns.empty())
              Refused({Owner, Lowering.RefusedAt.back().At,
                       Lowering.RefusedAt.back().Use,
                       Lowering.RefusedAt.back().Reason, Warns});
          } else if (const CSolverStats::EBudget Which =
                         bLists ? Defaults->overBudgetDefault(Root.Default)
                                : CSolverStats::EBudget::None;
                     Which != CSolverStats::EBudget::None) {
            // (Past the phase rows' budget: not analysed for them, as any
            // default not analysed is to the roots applying it; the refusal
            // names the phase rule only.)
            Refusals.insert(Owner);
            llvm::SmallVector<EAnnotation, 4> Phase;
            for (const EAnnotation Each : Warns)
              if (Each == EAnnotation::ActorEntries)
                Phase.push_back(Each);
            if (!Phase.empty())
              Refused({Owner, Owner->getLocation(), SourceLocation(),
                       phaseBudgetReason(Which), Phase});
          }
        }
        continue;
      }
      // THE ONE PLACE where a root's solve is skipped: one that can give
      // nothing (solveNeeded, SOLVER.md §9k), neither solved nor verified (its
      // rows judge nothing outside the solve either: a folded reference's
      // binding names its place), asked during its lowering once what the
      // question reads is final (CNeedQuestion): the rest of its lowering
      // isn't made either. The debug mode lowers, verifies and solves every
      // root and checks that one whose solve would be skipped gives nothing:
      // no finding, no capture credit, no default asked; and that the question
      // asked of the whole IR answers the same. It runs every rule; the check
      // is of the roots the run without it skips: by the rules the translation
      // unit declares something of, and of their findings.
      auto Declares = [&](EAnnotation Annotation) {
        return Declared &&
               llvm::is_contained(*Declared,
                                  ruleAnnotations(Annotation).front());
      };
      llvm::SmallVector<CRow, 16> Declaring;
      if (Exclusions)
        for (const CRow &Row : Had)
          if (Declares(Row.Annotation))
            Declaring.push_back(Row);
      const llvm::ArrayRef<CRow> Asked =
          Exclusions ? llvm::ArrayRef<CRow>(Declaring) : Had;
      auto Needed = [&](const CFunctionIR &Early, const llvm::BitVector &Kept) {
        return solveNeeded(Root, Early, Asked, &Kept);
      };
      CNeedQuestion Need;
      Need.Needed = Needed;
      Need.bSkipUnneeded = !Exclusions;
      Lowering.Lists = listsFor(Had);
      std::unique_ptr<CFunctionIR> IR =
          lowerRoot(Root, Context, Lowering, &Need);
      Lowering.Lists = Lists;
      if (IR && IR->bListFacts)
        IR->bListedOwnCode = listedOwnCode(ownerOf(Root), Context, this->Lists);
      if (IR)
        bCoroutine = llvm::any_of(IR->Contexts, [](const CContextInfo &Each) {
          return Each.Kind == EContext::CoroutinePart;
        });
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
      const bool bNeeded =
          Exclusions || !Need.Answer ? solveNeeded(Root, *IR, Asked)
                                     : *Need.Answer;
      if (Exclusions && Need.Answer && *Need.Answer != bNeeded) {
        const auto *Named = dyn_cast_or_null<NamedDecl>(Owner);
        BodyRootsDiffer.push_back(
            (Owner ? SM.getExpansionLoc(Owner->getLocation()).printToString(SM)
                   : std::string("?")) +
            " " + (Named ? Named->getQualifiedNameAsString() : "?") +
            " (a root whose solve's need, asked during its lowering, differs "
            "from the need of its whole IR)");
      }
      if (!bNeeded && !Exclusions) {
        // (A root that can give nothing: analysed, by solveNeeded.)
        if (IR->bListFacts)
          bAnalysed = true;
        continue;
      }
      // Its findings are kept until it is known to be analysed: a default it
      // applies that isn't analysed (refused or failed; the solver counts each
      // use it couldn't apply) makes the root one that isn't, refused where it
      // applies that default (CONTRACTS.md §2.5.0 after the seventh audit).
      std::vector<CRowFinding> Found;
      // (D1a) A closure's root, verified after its makers (the root finder's
      // pre-order): what they gave its captures, joined to its defaults. (A
      // copy: the replay records the seeds of the closures this root makes.)
      CSolverOptions Options;
      CClosureSeeds Seeds;
      if (Root.Kind == ERootKind::Lambda && IR->bListFacts)
        if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Root.Function))
          if (const auto It = Credits.Seeds.find(Method->getParent());
              It != Credits.Seeds.end()) {
            Seeds = It->second;
            Options.Seeds = &Seeds;
          }
      CFlowSolver Solver(*IR, Context, Contracts, Defaults->of(*IR), Options);
      verifyRows(Had, Solver, Context, Types,
                 scopedReport(Root,
                              [&](const CRowFinding &Finding) {
                                Found.push_back(Finding);
                              }),
                 &Credits, &Defaults->of(*IR));
      {
        const unsigned nAsked = Defaults->nAsked;
        std::optional<CCaptureCredits> Before;
        if (!bNeeded) {
          Before.emplace();
          Before->Static = Credits.Static;
          Before->Proven = Credits.Proven;
          Before->EntryOf = Credits.EntryOf;
          Before->InPlaceEntryOf = Credits.InPlaceEntryOf;
        }
        Solver.solve();
        if (Before) {
          auto SameEntries = [&] {
            if (Before->EntryOf.size() != Credits.EntryOf.size())
              return false;
            for (const auto &[Key, Each] : Credits.EntryOf) {
              const auto It = Before->EntryOf.find(Key);
              if (It == Before->EntryOf.end() || !(It->second == Each))
                return false;
            }
            return true;
          };
          auto SameInPlace = [&] {
            if (Before->InPlaceEntryOf.size() != Credits.InPlaceEntryOf.size())
              return false;
            for (const auto &[Key, Each] : Credits.InPlaceEntryOf) {
              const auto It = Before->InPlaceEntryOf.find(Key);
              if (It == Before->InPlaceEntryOf.end() ||
                  It->second.bAny != Each.bAny ||
                  It->second.Entries != Each.Entries)
                return false;
            }
            return true;
          };
          const char *Gave =
              llvm::any_of(Found,
                           [&](const CRowFinding &Finding) {
                             return Declares(Finding.Annotation);
                           })
                  ? "a finding"
              : Defaults->nAsked != nAsked ? "a default"
              : Solver.stats().DefaultsUnsolved ? "a default not analysed"
              : Before->Static != Credits.Static ||
                      Before->Proven != Credits.Proven || !SameEntries() ||
                      !SameInPlace()
                  ? "a capture credit"
                  : nullptr;
          if (Gave) {
            const auto *Named = dyn_cast_or_null<NamedDecl>(Owner);
            BodyRootsDiffer.push_back(
                (Owner ? SM.getExpansionLoc(Owner->getLocation())
                             .printToString(SM)
                       : std::string("?")) +
                " " + (Named ? Named->getQualifiedNameAsString() : "?") +
                " (a root whose solve is skipped gave " + Gave + ")");
          }
        }
      }
      // THE BUDGET: a solve with the phase rows that passed its
      // budget (CSolveBudget, CSolverStats::PhaseBudget) stopped and judged
      // nothing: the root is refused for the phase rule, reported where the
      // root warns it (only the pass with the lists has a budget; its other
      // rules are the other pass's).
      // (Refused for the phase rule past the solve: a cut or an object that
      // isn't a cell judged, below.)
      bool bPhaseRefused = false;
      if (Solver.overBudget()) {
        llvm::SmallVector<EAnnotation, 4> Phase;
        for (const EAnnotation Each : Warns)
          if (Each == EAnnotation::ActorEntries)
            Phase.push_back(Each);
        if (!Phase.empty())
          Refused({Owner,
                   Solver.stats().PhaseBudgetAt.isValid()
                       ? Solver.stats().PhaseBudgetAt
                   : Owner ? Owner->getLocation()
                           : SourceLocation(),
                   SourceLocation(), phaseBudgetReason(Solver.stats().PhaseBudget),
                   Phase});
        continue;
      }
      if (const CSolverStats &Stats = Solver.stats(); Stats.DefaultsUnsolved) {
        if (Owner)
          Refusals.insert(Owner);
        if (!Warns.empty())
          Refused({Owner,
                   !Stats.DefaultsUnsolvedAt.empty()
                       ? Stats.DefaultsUnsolvedAt.front()
                   : Owner ? Owner->getLocation()
                           : SourceLocation(),
                   SourceLocation(),
                   "a default argument or member initializer that isn't "
                   "analysed",
                   Warns});
        continue;
      }
      // A dereference past the solver's path limit into an object holding a
      // member the phase rows follow (CSolverStats::PhaseCuts): no one place
      // names what is reached there, so the root is refused for the phase
      // rule, reported where the root warns it.
      // (Only where the rows judged what was cut: a root that only reads there
      // is analysed)
      if (const CSolverStats &Solved = Solver.stats();
          Solved.PhaseCuts && Solved.PhaseCutsJudged) {
        auto bPhase = [](EAnnotation Annotation) {
          return ruleAnnotations(Annotation).front() == EAnnotation::ActorEntries;
        };
        llvm::SmallVector<EAnnotation, 4> Phase;
        for (const EAnnotation Each : Warns)
          if (bPhase(Each))
            Phase.push_back(Each);
        if (!Phase.empty())
          Refused({Owner,
                   !Solved.PhaseCutAt.empty() ? Solved.PhaseCutAt.front()
                   : Owner                    ? Owner->getLocation()
                                              : SourceLocation(),
                   SourceLocation(),
                   "a chain of pointers longer than the solver follows into "
                   "an object holding a collection the phase rule follows",
                   Phase});
        llvm::erase_if(Found, [&](const CRowFinding &Finding) {
          return bPhase(Finding.Annotation);
        });
        bPhaseRefused = true;
      }
      // A view of a followed place
      // stored by a summarized constructor or member function into a frame
      // object that is no cell (CSolverStats::PhaseUncelled): what it holds is
      // lost to the solver, so the root is refused for the phase rule.
      if (const CSolverStats &Solved = Solver.stats(); Solved.PhaseUncelled) {
        auto bPhase = [](EAnnotation Annotation) {
          return ruleAnnotations(Annotation).front() == EAnnotation::ActorEntries;
        };
        llvm::SmallVector<EAnnotation, 4> Phase;
        for (const EAnnotation Each : Warns)
          if (bPhase(Each))
            Phase.push_back(Each);
        if (!Phase.empty())
          Refused({Owner,
                   !Solved.PhaseUncelledAt.empty() ? Solved.PhaseUncelledAt.front()
                   : Owner ? Owner->getLocation()
                           : SourceLocation(),
                   SourceLocation(),
                   !Solved.PhaseUncelledTooLarge.empty() &&
                           Solved.PhaseUncelledTooLarge.front()
                       ? "an object made or set by code that keeps a view of a "
                         "collection the phase rule follows in an object too "
                         "large for the solver's cells"
                       : "an object made or set by code that keeps a view of a "
                         "collection the phase rule follows in a form the "
                         "solver doesn't name (a union, a virtual or repeated "
                         "base, an anonymous member)",
                   Phase});
        llvm::erase_if(Found, [&](const CRowFinding &Finding) {
          return bPhase(Finding.Annotation);
        });
        bPhaseRefused = true;
      }
      if (IR->bListFacts)
        bAnalysed = !bPhaseRefused;
      for (const CRowFinding &Finding : Found)
        if (Finding.FollowedInto || Finding.OutParameterOf)
          FollowedFindings.emplace_back(Finding, ThisOrder);
        else
          Report(Finding);
    }
  }
  // (F1b) A keeping into a closure's capture is followed into the closure's
  // body: its findings are made only when a root of that closure isn't
  // analysed after the root that made it (with the seed it recorded).
  // (The eighth review's F1) A closure's store into a local of its maker it
  // captures by reference is its out-parameter: made only when the store may
  // not reach the maker's local by a call the maker's solve sees: some
  // closure from the one that stores to the local's function (each enclosing
  // closure between) may leave (an object of it used otherwise than as the
  // object of a direct call of its call operator, or captured into a closure
  // that may leave or whose body wasn't scanned), wasn't made in a scanned
  // root, or isn't analysed.
  llvm::DenseMap<const Decl *, bool> Leaves;
  std::function<bool(const Decl *, unsigned)> MayLeave =
      [&](const Decl *Closure, unsigned Depth) -> bool {
    if (const auto It = Leaves.find(Closure); It != Leaves.end())
      return It->second;
    // (A cycle of captures, or one too deep: may leave.)
    Leaves[Closure] = true;
    bool bLeaves = true;
    const auto Uses = Credits.ClosureUses.find(Closure);
    const auto Analysed =
        ClosuresAnalysed.find(dyn_cast<CXXRecordDecl>(Closure));
    if (Depth < 64 && Uses != Credits.ClosureUses.end() &&
        Uses->second.bMade && !Uses->second.bLeaves &&
        Analysed != ClosuresAnalysed.end() &&
        !Analysed->second.bNotAnalysed) {
      bLeaves = false;
      for (const Decl *Into : Uses->second.CapturedInto) {
        const auto IntoUses = Credits.ClosureUses.find(Into);
        const auto IntoAnalysed =
            ClosuresAnalysed.find(dyn_cast<CXXRecordDecl>(Into));
        if (IntoUses == Credits.ClosureUses.end() ||
            IntoAnalysed == ClosuresAnalysed.end() ||
            llvm::any_of(IntoAnalysed->second.Roots,
                         [&](const Decl *Root) {
                           return !IntoUses->second.Scanned.contains(Root);
                         }) ||
            MayLeave(Into, Depth + 1)) {
          bLeaves = true;
          break;
        }
      }
    }
    Leaves[Closure] = bLeaves;
    return bLeaves;
  };
  auto OutParameterReaches = [&](const CRowFinding &Finding) {
    // (The function the local is declared in; each closure from the one that
    // stores, out through the closures it is written in, to that function.)
    const DeclContext *Owner = Finding.OutParameter->getDeclContext();
    const CXXRecordDecl *Closure = Finding.OutParameterOf;
    for (unsigned n = 0; Closure && n < 64; ++n) {
      if (MayLeave(Closure, 0))
        return false;
      const DeclContext *WrittenIn = Closure->getDeclContext();
      if (WrittenIn == Owner)
        return true;
      const auto *Enclosing = dyn_cast_or_null<CXXMethodDecl>(WrittenIn);
      if (!Enclosing || !Enclosing->getParent()->isLambda())
        return false;
      Closure = Enclosing->getParent();
    }
    return false;
  };
  for (const auto &[Finding, Maker] : FollowedFindings) {
    if (Finding.FollowedInto) {
      const auto It = ClosuresAnalysed.find(Finding.FollowedInto);
      if (It != ClosuresAnalysed.end() && !It->second.bNotAnalysed &&
          It->second.First > Maker &&
          !(Finding.bFollowedIfStays && MayLeave(Finding.FollowedInto, 0)) &&
          !(Finding.bFollowedNotCoroutine && It->second.bCoroutine))
        continue;
    }
    if (Finding.OutParameterOf && Finding.OutParameter &&
        OutParameterReaches(Finding))
      continue;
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
    recordGates();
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
  Credits.Silences = nullptr;
  recordGates();
}

void CFlowEngine::recordGates() {
  // (Each root the gate was asked of, once per owner and kind, with the
  // answer that holds at the end: a closure's root its makers' seeds admit
  // later has no exit.)
  for (const auto &[Key, Root] : GateRoots) {
    const std::optional<EGate> Gate = phaseGate(Root);
    if (!Gate)
      continue;
    CGateExit Exit;
    Exit.Reason = *Gate;
    Exit.Root = Key.first;
    Exit.At = Key.first->getBody();
    if (!Exit.At)
      if (const auto *Variable = dyn_cast<VarDecl>(Key.first))
        Exit.At = Variable->getInit();
    Gates->Record(Exit);
  }
  GateRoots.clear();
}

} // namespace clang::tidy::malterlib::flow
