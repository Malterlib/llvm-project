//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "FlowSolver.h"
#include "ASTSnapshot.h"
#include "CoroutineUtils.h"
#include "FlowCells.h"
#include "FlowLowering.h"
#include "ListEffects.h"
#include "TypeSummary.h"
#include "clang/AST/DeclCXX.h"
#include "clang/Basic/SourceManager.h"
#include "llvm/ADT/BitVector.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/ScopeExit.h"
#include <algorithm>
#include <deque>
#include <functional>
#include <set>

namespace clang::tidy::malterlib::flow {

// Values.

static bool lessIdentity(CTarget Left, CTarget Right) {
  return Left.identity() < Right.identity();
}

CWorkMeter *&currentWorkMeter() {
  static thread_local CWorkMeter *Meter = nullptr;
  return Meter;
}

/// Counts \p Units on the meter of the solve on this thread; whether that
/// solve passed its budget (then nothing grows any more).
static bool meterStopped(uint64_t Units) {
  CWorkMeter *Meter = currentWorkMeter();
  if (!Meter)
    return false;
  if (Meter->stopped())
    return true;
  Meter->spend(Units);
  return false;
}

void CValue::add(CTarget Target) {
  if (meterStopped(1 + Targets.size() / 16))
    return;
  auto It = llvm::lower_bound(Targets, Target, lessIdentity);
  if (It != Targets.end() && It->identity() == Target.identity()) {
    if (Target.mut())
      *It = It->withMut(true);
    return;
  }
  Targets.insert(It, Target);
}

void CValue::addAll(llvm::SmallVectorImpl<CTarget> &More) {
  if (More.empty())
    return;
  llvm::stable_sort(More, lessIdentity);
  CValue Sorted;
  Sorted.Targets.reserve(More.size());
  for (const CTarget Target : More) {
    if (!Sorted.Targets.empty() &&
        Sorted.Targets.back().identity() == Target.identity()) {
      if (Target.mut())
        Sorted.Targets.back() = Sorted.Targets.back().withMut(true);
      continue;
    }
    Sorted.Targets.push_back(Target);
  }
  join(Sorted);
}

/// Joins the sorted \p From into the sorted \p Into; whether it changed.
static bool joinSorted(llvm::SmallVectorImpl<uint32_t> &Into,
                       llvm::ArrayRef<uint32_t> From) {
  if (From.empty())
    return false;
  llvm::SmallVector<uint32_t, 4> Merged;
  std::set_union(Into.begin(), Into.end(), From.begin(), From.end(),
                 std::back_inserter(Merged));
  if (Merged.size() == Into.size())
    return false;
  Into.assign(Merged.begin(), Merged.end());
  return true;
}

bool CValue::join(const CValue &Other) {
  if (meterStopped(1 + Targets.size() + Other.Targets.size()))
    return false;
  bool bChanged = false;
  if (Other.bStale && !bStale) {
    bStale = true;
    bChanged = true;
  }
  if (!Other.Targets.empty()) {
    llvm::SmallVector<CTarget, 4> Merged;
    Merged.reserve(Targets.size() + Other.Targets.size());
    unsigned iLeft = 0, iRight = 0;
    while (iLeft < Targets.size() || iRight < Other.Targets.size()) {
      if (iRight == Other.Targets.size() ||
          (iLeft < Targets.size() &&
           Targets[iLeft].identity() < Other.Targets[iRight].identity())) {
        Merged.push_back(Targets[iLeft++]);
        continue;
      }
      if (iLeft == Targets.size() ||
          Other.Targets[iRight].identity() < Targets[iLeft].identity()) {
        Merged.push_back(Other.Targets[iRight++]);
        bChanged = true;
        continue;
      }
      const CTarget Left = Targets[iLeft++];
      const CTarget Right = Other.Targets[iRight++];
      if (Right.mut() && !Left.mut())
        bChanged = true;
      Merged.push_back(Left.withMut(Left.mut() || Right.mut()));
    }
    if (bChanged)
      Targets.assign(Merged.begin(), Merged.end());
  }
  bChanged |= joinSorted(Kept, Other.Kept);
  bChanged |= joinSorted(Holds, Other.Holds);
  return bChanged;
}

void CSolverStats::merge(const CSolverStats &Other) {
  Roots += Other.Roots;
  Blocks += Other.Blocks;
  Instructions += Other.Instructions;
  if (Other.MaxPasses > MaxPasses) {
    MaxPasses = Other.MaxPasses;
    MaxPassesAt = Other.MaxPassesAt;
  }
  MaxEntries = std::max(MaxEntries, Other.MaxEntries);
  MaxRegisters = std::max(MaxRegisters, Other.MaxRegisters);
  TargetCapHits += Other.TargetCapHits;
  PathLimitHits += Other.PathLimitHits;
  TargetCapAt.insert(TargetCapAt.end(), Other.TargetCapAt.begin(),
                     Other.TargetCapAt.end());
  PathLimitAt.insert(PathLimitAt.end(), Other.PathLimitAt.begin(),
                     Other.PathLimitAt.end());
  PhaseCuts += Other.PhaseCuts;
  PhaseCutsJudged += Other.PhaseCutsJudged;
  PhaseUncelled += Other.PhaseUncelled;
  PhaseUncelledAt.insert(PhaseUncelledAt.end(), Other.PhaseUncelledAt.begin(),
                         Other.PhaseUncelledAt.end());
  PhaseUncelledTooLarge.insert(PhaseUncelledTooLarge.end(),
                               Other.PhaseUncelledTooLarge.begin(),
                               Other.PhaseUncelledTooLarge.end());
  PhaseCutAt.insert(PhaseCutAt.end(), Other.PhaseCutAt.begin(),
                    Other.PhaseCutAt.end());
  if (PhaseBudget == EBudget::None) {
    PhaseBudget = Other.PhaseBudget;
    PhaseBudgetAt = Other.PhaseBudgetAt;
  }
  BudgetWork = std::max(BudgetWork, Other.BudgetWork);
  BudgetPlaces = std::max(BudgetPlaces, Other.BudgetPlaces);
  DefaultsUnsolved += Other.DefaultsUnsolved;
  DefaultsUnsolvedAt.insert(DefaultsUnsolvedAt.end(),
                            Other.DefaultsUnsolvedAt.begin(),
                            Other.DefaultsUnsolvedAt.end());
  CellObjects += Other.CellObjects;
  OpenObjects += Other.OpenObjects;
  DeepObjects += Other.DeepObjects;
  LargeObjects += Other.LargeObjects;
  for (const auto &[UpTo, Count] : Other.CellsUpTo)
    CellsUpTo[UpTo] += Count;
  if (Other.MaxObjectCells > MaxObjectCells) {
    MaxObjectCells = Other.MaxObjectCells;
    MaxObjectCellsAt = Other.MaxObjectCellsAt;
  }
  CoreturnArguments += Other.CoreturnArguments;
  CoreturnExempt += Other.CoreturnExempt;
  RangeForObjects += Other.RangeForObjects;
  RangeForOpen += Other.RangeForOpen;
  for (const auto &[By, Count] : Other.RangeForOpenBy)
    RangeForOpenBy[By] += Count;
  OnlyByC3 += Other.OnlyByC3;
  PointersOnlyByC3 += Other.PointersOnlyByC3;
  for (const auto &[Row, Count] : Other.TakenBy)
    TakenBy[Row] += Count;
  ExactTargets += Other.ExactTargets;
  for (const SourceLocation At : Other.ExactTargetsAt)
    if (ExactTargetsAt.size() < 16)
      ExactTargetsAt.push_back(At);
  PointersAfterSuspension += Other.PointersAfterSuspension;
  PointersAfterSuspensionExact += Other.PointersAfterSuspensionExact;
  for (const auto &Each : Other.OpenPointersAt)
    if (OpenPointersAt.size() < 64)
      OpenPointersAt.push_back(Each);
  OpenRequeues += Other.OpenRequeues;
}

CDefaultSolutions::~CDefaultSolutions() = default;

// The solver.

namespace {

/// A place of the solver: the IR's places first, with their ids, then the
/// ones the solver makes (SOLVER.md §1).
struct CSolverPlace {
  CPlace Place;
  int Parent = -1;
  /// The place its path starts at (itself when it has no steps).
  unsigned Root = 0;
  QualType Type;
  /// The cell-kind frame object it is in (CONTRACTS.md §1.C.1), or -1.
  int Object = -1;
  /// Its path goes through a pointer (`Deref`, or `Any` past one): memory,
  /// whatever its root.
  bool bThroughMemory = false;
  /// Every step is one place: no unknown element, member or `Any`.
  bool bConcrete = true;
  /// The number of steps, `Any` not counted.
  unsigned Depth = 0;
  /// Its last step is `Any` (past the path limit, in memory), which takes
  /// every further step.
  bool bEndsInAny = false;
};

/// What a point recorded: the state before its instruction.
struct CPointState {
  unsigned Block = 0;
  unsigned Index = 0;
  CState State;
};

/// The cells a place names (CONTRACTS.md §1.C.1).
struct CCells {
  llvm::SmallVector<unsigned, 2> Cells;
  /// It is exactly one cell: one place, no wildcard, not a member of a
  /// handle.
  bool bExact = false;
};

/// What a store does to one EXACT cell it may name.
enum class EStoreEffect : uint8_t {
  /// The cell holds the value from then.
  Replace,
  /// An initialization through a wildcard of a cell that holds nothing of
  /// its own yet (an array filler): the cell holds the value.
  Fill,
  /// The cell holds what it held and the value.
  Join,
  /// A store of another type than its destination's (a place seen through
  /// another type): every cell of the object holds what it held, the value
  /// and what can't be told.
  Foreign,
};

} // namespace

class CFlowSolver::CImpl : public CWorkMeter {
public:
  CImpl(const CFunctionIR &IR, ASTContext &Context,
        const CContractResolver &Contracts, CDefaultSolutions &Defaults,
        CSolverOptions Options)
      : IR(IR), Context(Context), Contracts(Contracts), Defaults(Defaults),
        Types(Contracts.types()), Options(Options) {}

  const CFunctionIR &IR;
  ASTContext &Context;
  const CContractResolver &Contracts;
  CDefaultSolutions &Defaults;
  CTypeSummary *Types;
  CSolverOptions Options;
  CSolverStats Stats;
  /// The pass's decision: which cell-kind frame objects are OPEN.
  CCellPlan Plan;

  /// A deque: a place is added only at the end, and what refers to one
  /// (`place()`, the rules' `const CPlace &`, a transfer's `CSolverPlace &`)
  /// stays valid while more are interned (code review 1, item 9; review 2,
  /// items 1 and 2).
  std::deque<CSolverPlace> Places;
  CPlaceIds PlaceIds;
  std::vector<const FunctionDecl *> Functions;
  llvm::DenseMap<const FunctionDecl *, unsigned> FunctionIds;
  /// Of each site (an instruction; 0 is the target cap), its block and
  /// index; of each block, its first site.
  std::vector<std::pair<unsigned, unsigned>> Sites{{0, 0}};
  std::vector<unsigned> FirstSite;
  /// Of each register, the first instruction that defines it.
  llvm::DenseMap<unsigned, std::pair<unsigned, unsigned>> Definitions;
  std::vector<llvm::BitVector> LiveIn;
  bool bConstructor = false;
  /// A default's root, whose `This` and `ReturnSlot` are the use's objects.
  bool bDefault = false;
  bool bCoroutine = false;

  std::vector<CState> In;
  std::vector<unsigned> Passes;
  CState Exit;
  CValue Returned;
  /// Of a default member initializer's root: what it stores into the object
  /// it initializes (its value, at the use).
  CValue StoredToThis;
  /// With the lists (IR.bListFacts): what the root converts to an integer or
  /// other bytes (`ptr toint`, `ptr bits` to what isn't const, `ptr dynamic`
  /// to `void` that isn't const), also in the callees whose conversions a
  /// call of it takes (calleeConversions); Changeable: what it makes a pointer
  /// from (`ptr fromint`). Of a callee's body, its conversion summary: the
  /// places of what its parameters refer or point to among them are its
  /// callers' (calleeConversions).
  CValue Converted, ConvertedChangeable;
  /// Of a callee's body lowered with the lists (IR.bCalleeBody): what it
  /// stores through its parameters, by the place stored into (what a
  /// reference parameter refers to, what a by-value parameter points to as
  /// it starts, and inside them), joined over every store: what a call of
  /// it writes into what it gives (its out-parameters, calleeStores). Of a
  /// constructor's body, also what it (with its member initializers) stores
  /// into the object it makes: the made object's content.
  std::map<unsigned, CValue> ParameterStores;
  /// Whether \p Id is in the object a constructor's body makes (rooted at
  /// its `this`), in a callee's body.
  bool madeObjectOf(unsigned Id) const;
  /// Of the parameter whose referent (or pointee as it starts) \p Id is in,
  /// in a callee's body: the parameter, or null.
  const Decl *parameterOf(unsigned Id) const;
  /// Whether \p Id is a variable a closure's call operator captures by
  /// reference (or inside one), in its body lowered as a callee (D2): its
  /// out-parameter, what the closure object's reference member of the
  /// capture holds at the call (the eighth review's F1).
  bool capturedOutOf(unsigned Id) const;
  /// A store that joins whatever its destination (a callee's may-write
  /// through what it is given, calleeStores).
  bool bJoining = false;
  /// Whether the target cap keeps place \p Id (with the lists, the phase
  /// rows'): a place they follow (a member they follow, inside one, an
  /// object holding one: bounded by the unit's annotated members) or one of
  /// the root's own frame objects (a handle among them: bounded by the IR).
  bool keptByCap(unsigned Id);
  /// Records a cut of the path limit that loses what the phase rows follow
  /// (CSolverStats::PhaseCuts): the root is refused for their rule.
  llvm::DenseSet<unsigned> CutPlaces;
  void phaseCut() {
    ++Stats.PhaseCuts;
    if (Stats.PhaseCutAt.size() < 16)
      Stats.PhaseCutAt.push_back(siteLocation(CurrentSite));
  }
  std::vector<CPointState> Points;
  /// THE BUDGET (with the lists, CDefaultSolutions::Budget):
  /// the work counted so far, and whether the solve passed its budget: then
  /// it stops (every loop of the fixpoint ends at its next step) and nothing
  /// is replayed. Counted before the replay only: the replay runs the fixpoint
  /// once more and makes nothing new.
  uint64_t Spent = 0;
  bool bOverBudget = false;
  void overBudget(CSolverStats::EBudget Which) {
    if (bOverBudget)
      return;
    bOverBudget = true;
    Stats.PhaseBudget = Which;
    Stats.PhaseBudgetAt = siteLocation(CurrentSite);
  }
  /// (Counted in the replay too: the rules' verification runs there, and
  /// in every join and addition of a value and every place made, through
  /// the meter of the solve, currentWorkMeter.)
  void spend(uint64_t Units) override {
    if (!IR.bListFacts)
      return;
    Spent += Units;
    if (Defaults.Budget.Work && Spent > Defaults.Budget.Work)
      overBudget(CSolverStats::EBudget::Work);
  }
  bool stopped() const override { return bOverBudget; }
  bool bReplaying = false;
  unsigned CurrentSite = 0;
  /// The kept block the block being run was reached from.
  unsigned ChainStart = 0;
  /// The instruction transferred is an array filler's, or a store that
  /// initializes (of elements through `Elem(*)`: each it hasn't given
  /// anything yet).
  bool bFilling = false;
  bool bInitializing = false;

  /// The contents of the OPEN cells (flow-insensitive, CONTRACTS.md
  /// §1.C.1), and the kept blocks whose runs loaded each.
  llvm::DenseMap<unsigned, CValue> Open;
  /// The OPEN cells whose places the target cap cut: every place stored into
  /// one afterwards is cut too (storePlace).
  llvm::DenseSet<unsigned> CappedOpen;
  llvm::DenseMap<unsigned, llvm::SmallVector<unsigned, 2>> OpenLoaders;
  /// With the lists: of an owner's
  /// place whose value a copy, an assignment or a share made from another
  /// owner (CInstruction::OwnerValue), what it refers to: what that one
  /// referred to (flow-insensitive, joined; an assigned one also what it
  /// referred to before), and the kept blocks whose runs read each. An
  /// owner's place with none refers to its own place stepped `Deref`.
  llvm::DenseMap<unsigned, CValue> OwnerRefers;
  llvm::DenseMap<unsigned, llvm::SmallVector<unsigned, 2>> OwnerReaders;
  /// What the owners \p Owner designates refer to (OwnerRefers), each read
  /// registered.
  CValue ownerReferent(const CValue &Owner);
  /// Whether the owner at \p Id is a local of the root whose value only its
  /// making, its assignments from another owner and its copies, accesses and
  /// shares use: nothing the solver doesn't follow can give it one (each
  /// local once, OwnerLocalsClosed).
  bool ownerLocalClosed(unsigned Id);
  /// Whether \p Id is a frame object by value (a local, a temporary, the
  /// return slot, or a part of one) of a referring owner's class.
  bool frameOwner(unsigned Id) const;
  /// Whether the place \p Id is a view of what the phase rows follow: a
  /// followed member named with no entry step after it, or a holder that
  /// isn't the actor (PhaseUncelled).
  bool viewOfFollowed(unsigned Id);
  /// Of the refusal of a view stored beyond the cells (PhaseUncelled): a
  /// view of a followed collection, viewOfFollowed, but of a place somewhere
  /// in an object (its last step `Any`) only where its path names a followed
  /// member: a moved object that holds no view the solver tracks (a
  /// functor's members, what a holder's other members hold) is none.
  bool viewStoredUncelled(unsigned Id);
  /// Whether the place \p Id is in a member that is a listed collection
  /// (isListedContainer): its own representation.
  bool inListedCollection(unsigned Id) const;
  /// The frame owners made from a new object (CInstruction::bOwnerNew).
  llvm::DenseSet<unsigned> OwnerNew;
  llvm::DenseMap<const void *, bool> OwnerLocalsClosed;
  /// An owner that refers to what another refers to (CInstruction::
  /// OwnerValue, with the lists): the object made or assigned, or the
  /// result, refers to what the owner it was given refers to; a trivial copy
  /// or assignment too.
  void ownerValue(const CInstruction &Instruction, ECallForm Form,
                  llvm::ArrayRef<CValue> Arguments, const CValue *ResultObject);
  /// Joins \p Referred into what the owner at \p Place refers to
  /// (\p bAssigned: also what it referred to before); the readers of it run
  /// again when it grows.
  void ownerRefersJoin(unsigned Place, const CValue &Referred, bool bAssigned);
  std::set<unsigned> *Work = nullptr;
  /// The pointer locals of a coroutine loaded after a suspension.
  llvm::DenseSet<unsigned> AfterSuspension;
  /// The EXACT cells a load may read while they hold no value
  /// (readWithoutValue).
  llvm::DenseSet<unsigned> ReadWithoutValue;

  // Places.
  unsigned intern(const CPlace &Place);
  void finish(unsigned Id);
  unsigned stepPlace(unsigned Id, CStep Step);
  unsigned stepPath(unsigned Id, llvm::ArrayRef<CStep> Suffix);
  QualType rootType(const CPlace &Place) const;
  QualType stepType(QualType Parent, const CStep &Step) const;
  bool mutOf(unsigned Id) const {
    return Places[Id].Type.isNull() || !Places[Id].Type.isConstQualified();
  }
  CTarget placeTarget(unsigned Id) const {
    return CTarget::make(ETarget::Place, Id, mutOf(Id));
  }
  CTarget unknownTarget(unsigned Site) const {
    return CTarget::make(ETarget::Unknown, Site, true);
  }
  unsigned functionId(const FunctionDecl *Function);
  bool covers(const CStep &Base, const CStep &Field) const;

  // Cells and memory.
  bool inCell(unsigned Id) const {
    return Places[Id].Object >= 0 && !Places[Id].bThroughMemory;
  }
  bool isExactObject(int Object) const {
    return Object >= 0 && !Plan.Objects[Object].bTaken;
  }
  bool isExactCell(unsigned Id) const {
    return inCell(Id) && isExactObject(Places[Id].Object);
  }
  std::map<unsigned, CCells> CellCache;
  const CCells &cellsOf(unsigned Id);
  void leaves(unsigned Id, llvm::SmallVectorImpl<unsigned> &Out);
  void leafPaths(QualType Type, llvm::SmallVectorImpl<CStep> &Prefix,
                 std::vector<llvm::SmallVector<CStep, 4>> &Out);
  CValue memoryValue(unsigned Id);
  /// Of a closure's root (D1a, Options.Seeds): the seeds as values of this
  /// solve, interned at prepare: by a by-copy capture member, and by a
  /// by-reference captured variable what it designates (a reference) and what
  /// it holds (any other).
  llvm::DenseMap<const FieldDecl *, CValue> SeedByCopy;
  llvm::DenseMap<const VarDecl *, CValue> SeedDesignates, SeedHolds;
  CValue seedValue(llvm::ArrayRef<CSeedTarget> Seed);
  /// The seed joined to the default of the place \p Id (memoryValue): of
  /// `This.Field(F)`, a by-copy capture; of `Captured(v)`, what v holds.
  const CValue *seedOfMemory(unsigned Id) const;
  CValue initial(unsigned Cell);
  CValue &openContents(unsigned Cell);
  CValue cellValue(const CState &S, unsigned Cell);
  bool hasItsValue(const CState &S, unsigned Id) const;
  /// Whether \p Id, or a place it is in, is in Given (directly, or as a
  /// member of a base subobject given).
  bool inGiven(const CState &S, unsigned Id) const;
  void markGiven(CState &S, unsigned Id) {
    auto It = llvm::lower_bound(S.Given, Id);
    if (It == S.Given.end() || *It != Id)
      S.Given.insert(It, Id);
  }
  /// Whether \p Value names a place that doesn't have its value
  /// (hasItsValue): a call given one is no source (CONTRACTS.md §2.5 (1)).
  bool underInitialization(const CState &S, const CValue &Value) const {
    return llvm::any_of(Value.Targets, [&](CTarget Target) {
      return Target.kind() == ETarget::Place && !hasItsValue(S, Target.id());
    });
  }
  CValue loadPlace(CState &S, unsigned Id, bool &bStale);
  CValue load(CState &S, const CValue &From,
              llvm::ArrayRef<const Decl *> Named = {});
  /// Of each register, every instruction that defines it (a conditional
  /// move defines one in each arm): what namedDeclarations reads.
  llvm::DenseMap<unsigned, llvm::SmallVector<std::pair<unsigned, unsigned>, 1>>
      AllDefinitions;
  void namedDeclarations(const COperand &Operand,
                         llvm::SmallVectorImpl<const Decl *> &Out,
                         llvm::DenseSet<unsigned> &Seen) const;
  /// The source row a load of a place whose own declaration is \p Own, by
  /// an operand naming \p Named, gives: the first of them that carries one.
  /// \p bLost: a place whose declaration the solver lost (unknown, past a
  /// limit), which alone takes what the operand names.
  const Decl *sourceOf(const Decl *Own, bool bOwnMember, bool bLost,
                       llvm::ArrayRef<const Decl *> Named,
                       ESynthetic &Kind) const;
  /// The rules' visitor of the uses of views (setLeaveVisitor), and THE
  /// table that raises it.
  std::function<void(unsigned, unsigned, unsigned, CState &, const CValue &,
                     const CValue &, bool)>
      LeaveVisit;
  void viewUses(CState &S, unsigned Block, unsigned Index);
  CValue carried(CState &S, const CValue &Value);
  /// In the replay, where the target cap cut the Mut places of \p From that
  /// \p Made doesn't show: the instruction leaves them (LeaveVisit).
  void capped(const CValue &From, const CValue &Made);
  /// A `Synthetic` of \p Kind made from \p Declared, the type it points to
  /// or refers to being \p Type.
  CTarget syntheticTarget(const Decl *Declared, ESynthetic Kind,
                          QualType Type);
  /// THE source evaluation (CONTRACTS.md §2.5.0): what a source row gives,
  /// its `Synthetic` and null (an annotated value may be null).
  CValue sourceValue(const Decl *Declared, ESynthetic Kind, QualType Type) {
    CValue Value;
    Value.add(syntheticTarget(Declared, Kind, Type));
    Value.add(CTarget::make(ETarget::Null, 0, false));
    return Value;
  }
  /// The rules' visitor of the replay (CFlowSolver::setVisitor).
  std::function<void(unsigned, unsigned, CState &)> Visit;
  /// The target cap; with \p bCapped every place is cut, of a value stored
  /// into an OPEN cell the cap cut before. Whether it cut any.
  bool settle(CValue &Value, unsigned Register = 0, bool bCapped = false);
  /// Whether a value made from \p From is Stale.
  bool derivedStale(llvm::ArrayRef<const CValue *> From) const;
  void setRegister(CState &S, unsigned Register, CValue Value);
  EStoreEffect storeEffect(const CState &S, const CValue &Destination,
                           unsigned Id, unsigned Cell, QualType Stored) const;
  void storePlace(CState &S, const CValue &Destination, unsigned Id,
                  const CValue &Value, QualType Stored = {});
  void store(CState &S, const CValue &Destination, const CValue &Value,
             QualType Stored = {});
  /// The cells of the OPEN objects, what a store into memory may reach.
  const std::vector<unsigned> &openCells();
  std::vector<unsigned> OpenCells;
  bool bOpenCellsKnown = false;
  bool copyCells(CState &S, const CValue &Destination, const CValue &Source);
  void end(CState &S, const CValue &Ended, bool bBegins);
  bool targetsExact(const CValue &Value) const;
  void checkExact(const CValue &Value);

  // Transfers.
  CValue valueOf(const CState &S, const COperand &Operand);
  void transfer(CState &S, unsigned Block, unsigned Index);
  void call(CState &S, const FunctionDecl *Callee, ECallForm Form,
            llvm::ArrayRef<CValue> Arguments, const CInstruction &Instruction,
            const CValue *ResultObject);
  /// Whether \p Callee, called by \p Instruction, is an access of a class
  /// related to a listed container (D3, relatedContainerKnown): a member
  /// function giving a reference or pointer that makes no iterator or view
  /// and removes nothing.
  bool relatedAccess(const FunctionDecl *Callee,
                     const CInstruction &Instruction,
                     const ASTContext &Context) const;
  /// \p Place as an entry: itself when a step of it is an entry's, else its
  /// entry (`Element` EntryIndex).
  unsigned entryOfPlace(unsigned Place);
  bool trustedCall(CState &S, const FunctionDecl *Callee,
                   llvm::ArrayRef<CValue> Arguments,
                   const CInstruction &Instruction, const CValue *Into);
  void applyDefault(CState &S, const CInstruction &Instruction);
  CValue translated(CState &S, const CImpl &Other, const CValue &Object,
                    const CValue &ResultObject, unsigned Context,
                    const CValue &Value,
                    const llvm::DenseMap<const Decl *, CValue> *Parameters =
                        nullptr,
                    const CXXRecordDecl *Closure = nullptr);
  /// Of a call, the result its callee's solved body gives (a getter's
  /// summary, CDefaultSolutions::solutionOfCallee), into \p Result; false
  /// when there is none to apply.
  bool calleeSummary(CState &S, const FunctionDecl *Callee,
                     llvm::ArrayRef<CValue> Arguments, unsigned Context,
                     CValue &Result);
  /// Of calleeSummary: whether the call is summarized: \p Callee is a member
  /// function of a class whose objects hold a followed member
  /// (CDefaultSolutions::followedClass), or what it is given (its object
  /// included) reaches a followed place (followedPlace) at any depth, by
  /// what the places hold in \p S.
  bool summarizedAt(CState &S, const FunctionDecl *Callee,
                    llvm::ArrayRef<CValue> Arguments);
  /// Of a call of \p Callee given \p Arguments (its object first), where it
  /// is summarized (summarizedAt): its body's conversions (Converted) of what
  /// each parameter refers or points to, as of the arguments given here,
  /// each with the operand it is given by (\p Changeable: of
  /// ConvertedChangeable). False when there is none to apply.
  bool calleeConversions(
      CState &S, const FunctionDecl *Callee, llvm::ArrayRef<CValue> Arguments,
      unsigned Context, bool bChangeable,
      llvm::SmallVectorImpl<std::pair<unsigned, CValue>> &Out);
  /// Of a call of \p Callee given \p Arguments (its object first), where it
  /// is summarized (summarizedAt): what its body stores through what it is
  /// given (ParameterStores), stored into what the arguments designate here
  /// (joined): its out-parameters.
  void calleeStores(CState &S, const FunctionDecl *Callee,
                    llvm::ArrayRef<CValue> Arguments, unsigned Context,
                    const CValue *Made = nullptr);
  bool refine(CState &S, unsigned Block, bool bTrue);
  bool pointerTest(unsigned Register, bool bTrue, unsigned &Pointer,
                   bool &bNonNull) const;
  bool joinState(CState &Into, const CState &From,
                 const llvm::BitVector *Live);

  void prepare();
  void solve();
  void run(unsigned Block, CState S, std::set<unsigned> *Work);
  /// Of each block, whether its entry state is kept: the entry's, and where
  /// paths meet.
  std::vector<bool> Kept;

  std::string targetText(CTarget Target, const SourceManager &SM) const;
  std::string valueText(const CValue &Value, const SourceManager &SM) const;
  SourceLocation siteLocation(unsigned Site) const;
};

// Places.

/// The key of \p Place in the interning map.
static CPlaceKey keyOf(const CPlace &Place) {
  CPlaceKey Key{static_cast<uintptr_t>(Place.Root),
               reinterpret_cast<uintptr_t>(Place.anchorKey()), Place.Context};
  for (const CStep &Step : Place.Path) {
    Key.push_back(static_cast<uintptr_t>(Step.Kind));
    Key.push_back(reinterpret_cast<uintptr_t>(Step.Declaration));
    Key.push_back(static_cast<uintptr_t>(static_cast<intptr_t>(Step.Index)));
  }
  return Key;
}

/// Whether \p Step stands for several places: an element at an index that
/// can't be told, a member a member pointer gives, a subplace past the path
/// limit.
static bool isWildcard(const CStep &Step) {
  return (Step.Kind == EStep::Element && Step.Index < 0) ||
         (Step.Kind == EStep::Field && !Step.Declaration) ||
         Step.Kind == EStep::Any;
}

unsigned CFlowSolver::CImpl::intern(const CPlace &Place) {
  const auto [Known, bNew] = PlaceIds.intern(keyOf(Place), Places.size());
  if (!bNew)
    return Known;
  const unsigned Id = Places.size();
  Places.emplace_back();
  Places[Id].Place = Place;
  finish(Id);
  // (The places the solve makes, past the IR's own.)
  if (IR.bListFacts && !bReplaying && Defaults.Budget.Places &&
      Places.size() - IR.Places.size() > Defaults.Budget.Places)
    overBudget(CSolverStats::EBudget::Places);
  return Id;
}

void CFlowSolver::CImpl::finish(unsigned Id) {
  const CPlace Place = Places[Id].Place;
  if (Place.Path.empty()) {
    CSolverPlace &Made = Places[Id];
    Made.Root = Id;
    Made.Type = rootType(Place);
    Made.Object = Plan.objectOf(Place);
    return;
  }
  CPlace Prefix = Place;
  Prefix.Path.pop_back();
  const unsigned Parent = intern(Prefix);
  const CStep Step = Place.Path.back();
  const CSolverPlace &Up = Places[Parent];
  CSolverPlace &Made = Places[Id];
  Made.Parent = Parent;
  Made.Root = Up.Root;
  Made.Type = stepType(Up.Type, Step);
  Made.Object = Up.Object;
  Made.bThroughMemory = Up.bThroughMemory || Step.Kind == EStep::Deref ||
                        (Step.Kind == EStep::Any && Step.Index > 0);
  Made.bConcrete = Up.bConcrete && !isWildcard(Step);
  Made.bEndsInAny = Step.Kind == EStep::Any;
  Made.Depth = Up.Depth + (Step.Kind == EStep::Any ? 0 : 1);
}

unsigned CFlowSolver::CImpl::stepPlace(unsigned Id, CStep Step) {
  // (The budget's work: a step reads and copies the place's whole path.)
  spend(Places[Id].Place.Path.size() + 1);
  // Past the path limit: `Any` takes every step (SOLVER.md §1). (With the
  // lists: a member taken so past the path limit's `Any` that is one the
  // phase rows follow, or an object holding one, is what no one place names
  // there: a cut, phaseCut.)
  if (Places[Id].bEndsInAny) {
    if (IR.bListFacts && Step.Kind == EStep::Field &&
        (Places[Id].Place.Path.back().Index == 1 ||
         Places[Id].Place.Path.back().Index == 3)) {
      CPlace Last;
      Last.Path.push_back(Step);
      if (Defaults.followedPlace(Last, stepType(QualType(), Step))) {
        phaseCut();
        CutPlaces.insert(Id);
      }
    }
    return Id;
  }
  // A member of a base subobject is named by its declaration on the object
  // (LOWERING.md §1), and a base of a base is a base of the object: when that
  // base occurs once in the object (N6).
  if ((Step.Kind == EStep::Field || Step.Kind == EStep::Base) &&
      !Places[Id].Place.Path.empty() &&
      Places[Id].Place.Path.back().Kind == EStep::Base) {
    unsigned Object = Id;
    while (!Places[Object].Place.Path.empty() &&
           Places[Object].Place.Path.back().Kind == EStep::Base)
      Object = Places[Object].Parent;
    const CXXRecordDecl *Named =
        Step.Kind == EStep::Base
            ? dyn_cast_or_null<CXXRecordDecl>(Step.Declaration)
            : (isa_and_nonnull<FieldDecl>(Step.Declaration)
                   ? dyn_cast<CXXRecordDecl>(
                         cast<FieldDecl>(Step.Declaration)->getParent())
                   : nullptr);
    const QualType Type = Places[Object].Type;
    if (!Named || Type.isNull() ||
        uniqueBase(Type->getAsCXXRecordDecl(), Named))
      Id = Object;
  }
  CPlace Place = Places[Id].Place;
  // (With the lists: A RECURRENCE IS WIDENED. A member stepped on a place
  // whose path
  // names the same member earlier, `p->m_pNext` repeated (`Field(m_pNext)
  // .Deref` ... `Field(m_pNext)`), is that earlier member: one summary place
  // for every node of the recurring structure, as an unknown index is one for
  // every element, under which the members the phase rows follow stay named
  // and are judged as on any node. Also by value: a member
  // can't recur on a path of steps each of its place's own class (a class
  // can't hold itself by value), so a recurrence without a dereference
  // between is a place taken as another class (an intrusive tree's slot
  // `&m_pRoot` taken as a link whose `m_Next[0]` it is): the same summary
  // place. Before, such a recurrence was a place one step deeper each time
  // (a step by value into a followed place isn't cut by the path limit), a
  // fixpoint without end. Only a chain of distinct steps reaches the path
  // limit.)
  if (IR.bListFacts && Step.Kind == EStep::Field && Step.Declaration)
    for (size_t j = 0; j < Place.Path.size(); ++j)
      if (Place.Path[j].Kind == EStep::Field &&
          Place.Path[j].Declaration == Step.Declaration) {
        CPlace Widened = Place;
        Widened.Path.resize(j + 1);
        return intern(Widened);
      }
  // (With the lists, a base step isn't stepped past the limit: it names
  // the same object, and bases don't recurse; past it the base would be an
  // `Any`, no one place, where the phase rows compare places. Nor a step
  // by value, a member or an element, into a place the phase rows follow
  //: objects nest by value finitely; a dereference
  // can recur, and one into an object that holds a member they follow is
  // a cut they can't judge: the root is refused for the phase rule.)
  bool bFollowedByValue = false, bCut = false;
  if (IR.bListFacts && Step.Kind != EStep::Any &&
      Step.Kind != EStep::Base && Places[Id].Depth >= Options.PathLimit) {
    CPlace Made = Place;
    Made.Path.push_back(Step);
    const QualType Type = stepType(Places[Id].Type, Step);
    if (Step.Kind == EStep::Deref) {
      // (Into an object that holds a member they follow, or through a
      // reference or pointer member itself declared DMibActorEntries: what
      // a dereference past the limit no longer names. Inside a member they
      // follow, past an entry or its storage's own pointers, it names no
      // other collection: one of M's own is reached by the walk of M.)
      CPlace Last;
      if (!Place.Path.empty() && Place.Path.back().Kind == EStep::Field)
        Last.Path.push_back(Place.Path.back());
      if (Defaults.followedPlace(Last, Type)) {
        phaseCut();
        bCut = true;
      }
    } else
      bFollowedByValue = Defaults.followedPlace(Made, Type);
  }
  if (Step.Kind != EStep::Any &&
      !(IR.bListFacts && Step.Kind == EStep::Base) && !bFollowedByValue &&
      Places[Id].Depth >= Options.PathLimit) {
    if (!bReplaying) {
      ++Stats.PathLimitHits;
      if (Stats.PathLimitAt.size() < 16)
        Stats.PathLimitAt.push_back(siteLocation(CurrentSite));
    }
    // No cell-kind object is nested deeper than K (CONTRACTS.md §1.C.1): a
    // step past it leaves the object (a `Deref`) or is in memory already.
    Step = {EStep::Any, nullptr, 1};
  }
  Place.Path.push_back(Step);
  const unsigned Made = intern(Place);
  if (bCut)
    CutPlaces.insert(Made);
  return Made;
}

unsigned CFlowSolver::CImpl::stepPath(unsigned Id,
                                      llvm::ArrayRef<CStep> Suffix) {
  for (const CStep &Step : Suffix)
    Id = stepPlace(Id, Step);
  return Id;
}

QualType CFlowSolver::CImpl::rootType(const CPlace &Place) const {
  // The anchor is a declaration only of the roots that name one (of the
  // others a statement or nothing): it is cast only there.
  auto Declared = [&]() {
    return dyn_cast_or_null<ValueDecl>(Place.anchorDecl());
  };
  switch (Place.Root) {
  case ERoot::Local:
  case ERoot::Global:
  case ERoot::ThreadLocal:
    if (const ValueDecl *Variable = Declared())
      return Variable->getType();
    return {};
  case ERoot::ParamReferent:
  case ERoot::Captured:
    if (const ValueDecl *Variable = Declared())
      return Variable->getType().getNonReferenceType();
    return {};
  case ERoot::This:
    if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(IR.Owner))
      return Method->getFunctionObjectParameterType();
    if (const auto *Field = dyn_cast_or_null<FieldDecl>(IR.Owner))
      return Context.getCanonicalTagType(Field->getParent());
    return {};
  case ERoot::ReturnSlot:
    if (const auto *Function = dyn_cast_or_null<FunctionDecl>(IR.Owner))
      return Function->getReturnType();
    if (const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(IR.Owner))
      return Parameter->getType().getNonReferenceType();
    return {};
  case ERoot::StaticLiteral:
  case ERoot::Temporary:
  case ERoot::Heap:
  case ERoot::Exception:
  case ERoot::Synthetic:
  case ERoot::MakerObject:
    return Place.Type;
  }
  return {};
}

QualType CFlowSolver::CImpl::stepType(QualType Parent,
                                      const CStep &Step) const {
  switch (Step.Kind) {
  case EStep::Field: {
    const auto *Member = dyn_cast_or_null<ValueDecl>(Step.Declaration);
    if (!Member)
      return {};
    QualType Type = Member->getType();
    const auto *Field = dyn_cast<FieldDecl>(Member);
    if (!Parent.isNull() && Parent.isConstQualified() &&
        !Type->isReferenceType() && !(Field && Field->isMutable()))
      Type.addConst();
    return Type;
  }
  case EStep::Base: {
    const auto *Class = dyn_cast_or_null<CXXRecordDecl>(Step.Declaration);
    if (!Class)
      return {};
    QualType Type = Context.getCanonicalTagType(Class);
    if (!Parent.isNull())
      Type = Context.getQualifiedType(Type, Parent.getQualifiers());
    return Type;
  }
  case EStep::Element:
    if (!Parent.isNull())
      if (const ArrayType *Array = Context.getAsArrayType(Parent))
        return Array->getElementType();
    // (With the lists, THE TYPE OF AN ENTRY: what an entry of a collection
    // designates is its element
    // (elementTypesOf: a class among them first), with the collection's
    // constness, for every reader of the place's type: an owner's access on
    // it, the holder rows, generic code, the view relation.)
    if (IR.bListFacts && Step.Index == EntryIndex)
      if (const QualType Element = entryTypeOf(Parent, Context);
          !Element.isNull())
        return Context.getQualifiedType(
            Element, Parent.getNonReferenceType().getQualifiers());
    return Parent;
  case EStep::Deref:
    if (Parent.isNull())
      return {};
    if (Parent->isReferenceType() || Parent->isAnyPointerType() ||
        Parent->isBlockPointerType())
      return Parent->getPointeeType();
    // (What an owner owns, of an owner's access: CInstruction::bOwnerAccess.)
    if (const auto It = IR.OwnedTypes.find(
            Parent.getCanonicalType().getUnqualifiedType().getTypePtr());
        It != IR.OwnedTypes.end())
      return It->second;
    return {};
  case EStep::Any:
    return {};
  }
  return {};
}

unsigned CFlowSolver::CImpl::functionId(const FunctionDecl *Function) {
  auto [It, bNew] = FunctionIds.try_emplace(Function, Functions.size());
  if (bNew)
    Functions.push_back(Function);
  return It->second;
}

bool CFlowSolver::CImpl::covers(const CStep &Base, const CStep &Field) const {
  // Whether the member Field names is one of the base subobject's.
  const auto *Class = dyn_cast_or_null<CXXRecordDecl>(Base.Declaration);
  const auto *Member = dyn_cast_or_null<FieldDecl>(Field.Declaration);
  if (!Class || !Member)
    return false;
  const auto *Owner = dyn_cast<CXXRecordDecl>(Member->getParent());
  if (!Owner || !Class->hasDefinition())
    return false;
  return Owner->getCanonicalDecl() == Class->getCanonicalDecl() ||
         Class->isDerivedFrom(Owner);
}

// Cells and memory.

void CFlowSolver::CImpl::leaves(unsigned Id,
                                llvm::SmallVectorImpl<unsigned> &Out) {
  // Every cell under a place of an aggregate or array object: a member's,
  // recursively; of an array, each element below 8 and any element. No
  // cell-kind object is nested deeper than K (CONTRACTS.md §1.C.1).
  if (Places[Id].bEndsInAny) {
    Out.push_back(Id);
    return;
  }
  const QualType Type = Places[Id].Type.isNull()
                            ? QualType()
                            : Places[Id].Type.getCanonicalType();
  if (!Type.isNull() && !Type->isReferenceType()) {
    if (const auto *Array = dyn_cast<ConstantArrayType>(Type.getTypePtr())) {
      // The any-element cell only of an array with elements past 8.
      const uint64_t nAll = Array->getSize().getLimitedValue();
      const uint64_t nElements = std::min<uint64_t>(nAll, 8);
      for (unsigned iElement = 0; iElement < nElements; ++iElement)
        leaves(stepPlace(Id,
                         {EStep::Element, nullptr, static_cast<int>(iElement)}),
               Out);
      if (nAll > 8)
        leaves(stepPlace(Id, {EStep::Element, nullptr, -1}), Out);
      return;
    }
    if (const auto *Class = Type->getAsCXXRecordDecl();
        Class && Class->hasDefinition() && !isTrustedHandleType(Type, Types)) {
      llvm::SmallVector<const FieldDecl *, 8> Fields;
      cellFields(Class, Fields);
      for (const FieldDecl *Field : Fields)
        leaves(stepPlace(Id, {EStep::Field, Field, -1}), Out);
      return;
    }
  }
  Out.push_back(Id);
}

const CCells &CFlowSolver::CImpl::cellsOf(unsigned Id) {
  if (const auto It = CellCache.find(Id); It != CellCache.end())
    return It->second;
  CCells Made;
  const CCellObject &Object = Plan.Objects[Places[Id].Object];
  const unsigned Root = Places[Id].Root;
  if (Object.Kind == ECellKind::Scalar || Object.Kind == ECellKind::Handle) {
    // One cell: a member of a trusted handle is a joining store into it (no
    // aggregate holds one, §1.C.1).
    Made.Cells.push_back(Root);
    Made.bExact = Id == Root;
    return CellCache[Id] = std::move(Made);
  }
  // Along the path, every place each step may name.
  llvm::SmallVector<unsigned, 4> Frontier{Root};
  bool bWild = false;
  // A copy: stepPlace may add places, and Places may move.
  const llvm::SmallVector<CStep, 2> Path = Places[Id].Place.Path;
  for (const CStep &Step : Path) {
    llvm::SmallVector<unsigned, 8> Next;
    bool bStop = false;
    for (const unsigned At : Frontier) {
      const QualType Type = Places[At].Type.isNull()
                                ? QualType()
                                : Places[At].Type.getCanonicalType();
      if (Step.Kind == EStep::Field && Step.Declaration) {
        Next.push_back(stepPlace(At, Step));
      } else if (Step.Kind == EStep::Field) {
        bWild = true;
        if (const auto *Class =
                Type.isNull() ? nullptr : Type->getAsCXXRecordDecl();
            Class && Class->hasDefinition()) {
          llvm::SmallVector<const FieldDecl *, 8> Fields;
          cellFields(Class, Fields);
          for (const FieldDecl *Field : Fields)
            Next.push_back(stepPlace(At, {EStep::Field, Field, -1}));
        }
        else
          leaves(At, Next);
      } else if (Step.Kind == EStep::Element && Step.Index >= 0) {
        Next.push_back(stepPlace(At, Step));
      } else if (Step.Kind == EStep::Element && Step.Index != EntryIndex) {
        bWild = true;
        uint64_t nAll = 9;
        if (const auto *Array =
                Type.isNull() ? nullptr
                              : dyn_cast<ConstantArrayType>(Type.getTypePtr()))
          nAll = Array->getSize().getLimitedValue();
        for (unsigned iElement = 0; iElement < std::min<uint64_t>(nAll, 8);
             ++iElement)
          Next.push_back(stepPlace(
              At, {EStep::Element, nullptr, static_cast<int>(iElement)}));
        if (nAll > 8)
          Next.push_back(stepPlace(At, Step));
      } else {
        // A base (of an object a constructor made: a member of a base is
        // named on the object; the base whole is the whole object), `Any` or
        // an entry of a
        // collection (what its list call gives, wherever it is): the whole
        // subobject.
        bWild = true;
        bStop = true;
        leaves(At, Next);
      }
    }
    Frontier.assign(Next.begin(), Next.end());
    if (bStop)
      break;
  }
  for (const unsigned At : Frontier)
    leaves(At, Made.Cells);
  llvm::sort(Made.Cells);
  Made.Cells.erase(std::unique(Made.Cells.begin(), Made.Cells.end()),
                   Made.Cells.end());
  Made.bExact = !bWild && Made.Cells.size() == 1;
  return CellCache[Id] = std::move(Made);
}

void CFlowSolver::CImpl::leafPaths(
    QualType Type, llvm::SmallVectorImpl<CStep> &Prefix,
    std::vector<llvm::SmallVector<CStep, 4>> &Out) {
  // The paths of the cells of an object of \p Type, relative to it.
  if (!Type.isNull() && !Type->isReferenceType()) {
    const QualType Canonical = Type.getCanonicalType();
    if (const auto *Array =
            dyn_cast<ConstantArrayType>(Canonical.getTypePtr())) {
      const uint64_t nAll = Array->getSize().getLimitedValue();
      const uint64_t nElements = std::min<uint64_t>(nAll, 8);
      for (int iElement = nAll > 8 ? -1 : 0;
           iElement < static_cast<int>(nElements); ++iElement) {
        Prefix.push_back({EStep::Element, nullptr, iElement});
        leafPaths(Array->getElementType(), Prefix, Out);
        Prefix.pop_back();
      }
      return;
    }
    if (const auto *Class = Canonical->getAsCXXRecordDecl();
        Class && Class->hasDefinition() &&
        !isTrustedHandleType(Canonical, Types)) {
      llvm::SmallVector<const FieldDecl *, 8> Fields;
      cellFields(Class, Fields);
      for (const FieldDecl *Field : Fields) {
        Prefix.push_back({EStep::Field, Field, -1});
        leafPaths(Field->getType(), Prefix, Out);
        Prefix.pop_back();
      }
      return;
    }
  }
  Out.emplace_back(Prefix.begin(), Prefix.end());
}

CValue CFlowSolver::CImpl::memoryValue(unsigned Id) {
  // What the declaration of a place of memory says it holds: what it holds,
  // `Held(place)` (the place `P.Deref`), of which nothing more is known; a
  // pointer may be null (CONTRACTS.md §1.A).
  CValue Value;
  if (Places[Id].bEndsInAny) {
    Value.add(CTarget::make(ETarget::Place, Id, true));
    Value.add(CTarget::make(ETarget::Null, 0, false));
    return Value;
  }
  const QualType Declared = Places[Id].Type;
  const QualType Type = Declared.isNull()
                            ? QualType()
                            : Declared.getCanonicalType().getNonReferenceType();
  if (!Type.isNull() && Declared->isNullPtrType()) {
    Value.add(CTarget::make(ETarget::Null, 0, false));
    return Value;
  }
  if (!Type.isNull() && !Declared->isReferenceType() &&
      (Type->isArithmeticType() || Type->isEnumeralType() ||
       Type->isFunctionType() || Type->isVectorType()))
    return Value;
  Value.add(placeTarget(stepPlace(Id, {EStep::Deref, nullptr, -1})));
  if (Type.isNull() ||
      (!Declared->isReferenceType() &&
       (Type->isAnyPointerType() || Type->isBlockPointerType() ||
        Type->isMemberPointerType())))
    Value.add(CTarget::make(ETarget::Null, 0, false));
  // (D1a: joined with what the closure's makers gave the capture; the
  // default stays, a seed only adds.)
  if (const CValue *Seed = seedOfMemory(Id))
    Value.join(*Seed);
  return Value;
}

CValue CFlowSolver::CImpl::seedValue(llvm::ArrayRef<CSeedTarget> Seed) {
  CValue Value;
  for (const CSeedTarget &Each : Seed)
    switch (Each.Kind) {
    case ETarget::Place: {
      // (The root, then the path stepped as the solver steps: the path limit
      // applies.)
      CPlace Root = Each.Place;
      Root.Path.clear();
      Value.add(CTarget::make(ETarget::Place,
                              stepPath(intern(Root), Each.Place.Path),
                              Each.bMut));
      break;
    }
    case ETarget::Null:
    case ETarget::Uninit:
      Value.add(CTarget::make(Each.Kind, 0, false));
      break;
    case ETarget::Function:
      Value.add(CTarget::make(ETarget::Function, functionId(Each.Function),
                              Each.bMut));
      break;
    case ETarget::Unknown:
      Value.add(unknownTarget(0).withMut(Each.bMut));
      break;
    }
  return Value;
}

const CValue *CFlowSolver::CImpl::seedOfMemory(unsigned Id) const {
  if (SeedByCopy.empty() && SeedHolds.empty())
    return nullptr;
  const CPlace &Place = Places[Id].Place;
  if (Place.Root == ERoot::This && Place.Path.size() == 1 &&
      Place.Path[0].Kind == EStep::Field)
    if (const auto *Member = dyn_cast_or_null<FieldDecl>(Place.Path[0].Declaration))
      if (const auto It = SeedByCopy.find(Member); It != SeedByCopy.end())
        return &It->second;
  if (Place.Root == ERoot::Captured && Place.Path.empty())
    if (const auto *Variable =
            dyn_cast_or_null<VarDecl>(Place.anchorDecl()))
      if (const auto It = SeedHolds.find(Variable); It != SeedHolds.end())
        return &It->second;
  return nullptr;
}

CValue CFlowSolver::CImpl::initial(unsigned Cell) {
  // Before the root stores into it: what a by-value parameter was given
  // (its declaration's, as of memory); `uninit` of anything else.
  if (Places[Cell].Object >= 0 && Plan.Objects[Places[Cell].Object].bParameter)
    return memoryValue(Cell);
  CValue Value;
  Value.add(CTarget::make(ETarget::Uninit, 0, false));
  return Value;
}

CValue &CFlowSolver::CImpl::openContents(unsigned Cell) {
  // What the root stores into it, joined, plus what can't be told (CONTRACTS.md
  // §1.C.1); of a parameter also what it was given.
  auto [It, bNew] = Open.try_emplace(Cell);
  if (bNew) {
    if (Places[Cell].Object >= 0 &&
        Plan.Objects[Places[Cell].Object].bParameter)
      It->second = memoryValue(Cell);
    It->second.add(unknownTarget(0).withMut(true));
  }
  return It->second;
}

CValue CFlowSolver::CImpl::cellValue(const CState &S, unsigned Cell) {
  if (const auto It = S.Cells.find(Cell); It != S.Cells.end())
    return It->second;
  return initial(Cell);
}

bool CFlowSolver::CImpl::inGiven(const CState &S, unsigned Id) const {
  for (int At = Id; At >= 0; At = Places[At].Parent) {
    if (llvm::binary_search(S.Given, static_cast<unsigned>(At)))
      return true;
    // A member named on the object of a base subobject that has its value.
    if (Places[At].Parent >= 0 &&
        Places[At].Place.Path.back().Kind == EStep::Field) {
      const unsigned Parent = Places[At].Parent;
      for (const unsigned Base : S.Given)
        if (Places[Base].Parent == static_cast<int>(Parent) &&
            Places[Base].Place.Path.back().Kind == EStep::Base &&
            covers(Places[Base].Place.Path.back(),
                   Places[At].Place.Path.back()))
          return true;
    }
  }
  return false;
}

bool CFlowSolver::CImpl::hasItsValue(const CState &S, unsigned Id) const {
  // THE predicate "has its value" (CONTRACTS.md §2.5.0): over Given only.
  if (Places[Id].bThroughMemory)
    return true;
  const CPlace &Root = Places[Places[Id].Root].Place;
  switch (Root.Root) {
  case ERoot::This: {
    // A default member initializer runs while its object is being made:
    // after the bases and the members declared before its own member, which
    // have their values in every use (a constructor and braces initialize in
    // that order); the object itself and the members after it don't.
    if (IR.Kind == ERootKind::DefaultInitializer) {
      const auto *Own = dyn_cast_or_null<FieldDecl>(IR.Owner);
      const llvm::ArrayRef<CStep> Path = Places[Id].Place.Path;
      if (!Own || Path.empty())
        return false;
      if (Path[0].Kind == EStep::Base)
        return true;
      const auto *Member = dyn_cast_or_null<FieldDecl>(Path[0].Declaration);
      if (Path[0].Kind != EStep::Field || !Member)
        return false;
      if (Member->getParent() == Own->getParent())
        return Member->getFieldIndex() < Own->getFieldIndex();
      const auto *Class = dyn_cast<CXXRecordDecl>(Own->getParent());
      const auto *Base = dyn_cast<CXXRecordDecl>(Member->getParent());
      return Class && Base && Class->hasDefinition() &&
             Class->isDerivedFrom(Base);
    }
    const auto *Constructor = dyn_cast_or_null<CXXConstructorDecl>(IR.Owner);
    if (!bConstructor || !Constructor)
      return true;
    // The whole object made (a delegating constructor).
    if (llvm::binary_search(S.Given, Places[Id].Root))
      return true;
    const CXXRecordDecl *Class = Constructor->getParent();
    auto BaseGiven = [&](const CXXRecordDecl *Base) {
      return llvm::any_of(S.Given, [&](unsigned Each) {
        const CPlace &Place = Places[Each].Place;
        return Place.Root == ERoot::This && Place.Path.size() == 1 &&
               Place.Path[0].Kind == EStep::Base && Place.Path[0].Declaration &&
               cast<CXXRecordDecl>(Place.Path[0].Declaration)
                       ->getCanonicalDecl() == Base->getCanonicalDecl();
      });
    };
    // In a base's initializer (a base isn't made yet) nothing of `This` has
    // its value.
    if (Class->hasDefinition()) {
      for (const CXXBaseSpecifier &Base : Class->bases())
        if (const auto *Made = Base.getType()->getAsCXXRecordDecl();
            Made && !BaseGiven(Made))
          return false;
      for (const CXXBaseSpecifier &Base : Class->vbases())
        if (const auto *Made = Base.getType()->getAsCXXRecordDecl();
            Made && !BaseGiven(Made))
          return false;
    }
    // The object itself: once every member has its value too.
    if (Places[Id].Place.Path.empty()) {
      for (const FieldDecl *Field : snapshotOf(Class->fields()))
        if (!llvm::any_of(S.Given, [&](unsigned Each) {
              const CPlace &Place = Places[Each].Place;
              return Place.Root == ERoot::This && Place.Path.size() == 1 &&
                     Place.Path[0].Kind == EStep::Field &&
                     Place.Path[0].Declaration == Field;
            }))
          return false;
      return true;
    }
    return inGiven(S, Id);
  }
  case ERoot::Local:
  case ERoot::Temporary:
    return inGiven(S, Id);
  case ERoot::ParamReferent:
  case ERoot::Global:
  case ERoot::ThreadLocal:
  case ERoot::StaticLiteral:
  case ERoot::Heap:
  case ERoot::Captured:
  case ERoot::ReturnSlot:
  case ERoot::Exception:
  case ERoot::Synthetic:
  case ERoot::MakerObject:
    return true;
  }
  return true;
}

CValue CFlowSolver::CImpl::loadPlace(CState &S, unsigned Id, bool &bStale) {
  if (!inCell(Id)) {
    // Memory: what the declaration says; of the object a constructor
    // makes, nothing before its initializer has run (CONTRACTS.md §1).
    CValue Value = memoryValue(Id);
    if (!hasItsValue(S, Id))
      Value.add(CTarget::make(ETarget::Uninit, 0, false));
    return Value;
  }
  const CCells &Named = cellsOf(Id);
  const int Object = Places[Id].Object;
  CValue Value;
  if (isExactObject(Object)) {
    for (const unsigned Cell : Named.Cells) {
      const CValue Held = cellValue(S, Cell);
      bStale |= Held.bStale;
      Value.join(Held);
    }
    // States only grow while solving: a read without a value on a solved
    // state is seen on the way there.
    if (llvm::any_of(Value.Targets, [](CTarget Target) {
          return Target.kind() == ETarget::Uninit;
        }))
      ReadWithoutValue.insert(Id);
  } else {
    // OPEN: its contents, stale where a suspension may have run.
    for (const unsigned Cell : Named.Cells) {
      Value.join(openContents(Cell));
      if (!bReplaying && Work) {
        auto &Loaders = OpenLoaders[Cell];
        if (!llvm::is_contained(Loaders, ChainStart))
          Loaders.push_back(ChainStart);
      }
    }
    bStale |= S.bSuspended;
  }
  // The pointer locals of a coroutine used after a suspension (counted).
  if (bReplaying && bCoroutine && S.bSuspended &&
      Places[Places[Id].Root].Place.Root == ERoot::Local &&
      Plan.Objects[Object].Kind == ECellKind::Scalar &&
      !Plan.Objects[Object].Type.isNull() &&
      Plan.Objects[Object].Type->isPointerType())
    AfterSuspension.insert(Object);
  Value.bStale = false;
  return Value;
}

void CFlowSolver::CImpl::namedDeclarations(
    const COperand &Operand, llvm::SmallVectorImpl<const Decl *> &Out,
    llvm::DenseSet<unsigned> &Seen) const {
  // What names nothing is recorded too (null, once): one arm of a
  // conditional naming nothing says the operand doesn't name one declaration.
  auto Add = [&](const Decl *Declared) {
    if (!llvm::is_contained(Out, Declared))
      Out.push_back(Declared);
  };
  switch (Operand.Kind) {
  case EOperand::Place:
  case EOperand::Address:
  case EOperand::Object:
    Add(declarationNamed(IR.Places[Operand.Id]));
    return;
  case EOperand::Register:
    break;
  case EOperand::None:
  case EOperand::Null:
  case EOperand::Function:
  case EOperand::Number:
  case EOperand::Unknown:
    Add(nullptr);
    return;
  }
  if (!Seen.insert(Operand.Id).second)
    return;
  const auto It = AllDefinitions.find(Operand.Id);
  if (It == AllDefinitions.end()) {
    Add(nullptr);
    return;
  }
  for (const auto &[Block, Index] : It->second) {
    const CInstruction &Defining = IR.Blocks[Block].Instructions[Index];
    switch (Defining.Op) {
    case EOp::Field:
      // A member step names its member, whatever the object is.
      Add(Defining.Declaration);
      break;
    case EOp::Move:
      for (const COperand &Arm : Defining.Operands)
        namedDeclarations(Arm, Out, Seen);
      break;
    case EOp::Addr:
      namedDeclarations(Defining.Target, Out, Seen);
      break;
    case EOp::Pointer:
      // A conversion of a pointer keeps what it points to, but one made
      // from an integer.
      if (static_cast<EPointer>(Defining.Kind) != EPointer::FromInt)
        namedDeclarations(Defining.Operands.empty() ? Defining.Target
                                                    : Defining.Operands[0],
                          Out, Seen);
      break;
    case EOp::Deref:
      // The places an address formed here designates: what the address names
      // (an `addr`, a conditional of them, a conversion); of a loaded value,
      // nothing.
      namedDeclarations(Defining.Target, Out, Seen);
      break;
    case EOp::Base:
    case EOp::Element:
    case EOp::Load:
    case EOp::Call:
      Add(nullptr);
      break;
    case EOp::Store:
    case EOp::Construct:
    case EOp::PtrAdd:
    case EOp::Compute:
    case EOp::MkClosure:
    case EOp::Suspend:
    case EOp::Ret:
    case EOp::Coret:
    case EOp::RampRet:
    case EOp::Throw:
    case EOp::InitDone:
    case EOp::Decl:
    case EOp::Ends:
    case EOp::Unwound:
    case EOp::EndLife:
    case EOp::Param:
    case EOp::CatchParam:
    case EOp::FormFn:
    case EOp::Default:
    case EOp::Point:
    case EOp::Unknown:
      break;
    }
  }
}

const Decl *CFlowSolver::CImpl::sourceOf(const Decl *Own, bool bOwnMember,
                                         bool bLost,
                                         llvm::ArrayRef<const Decl *> Named,
                                         ESynthetic &Kind) const {
  // Per place (CONTRACTS.md §2.5.0, after the second audit): a place that
  // names a declaration is that declaration's source or none; only a place
  // the solver can't name (unknown, past a limit) is the source the operand
  // names, when every declaration it may name gives the same (one arm of a
  // conditional naming an annotated declaration says nothing of the other).
  if (Own)
    return Contracts.loadSource(Own, Kind, bOwnMember) ? Own : nullptr;
  if (!bLost)
    return nullptr;
  const Decl *Found = nullptr;
  for (const Decl *Each : Named) {
    ESynthetic EachKind;
    if (!Each || !Contracts.loadSource(Each, EachKind, isa<FieldDecl>(Each)))
      return nullptr;
    if (Found && EachKind != Kind)
      return nullptr;
    Found = Found ? Found : Each;
    Kind = EachKind;
  }
  return Found;
}

CValue CFlowSolver::CImpl::carried(CState &S, const CValue &Value) {
  CValue Out = Value;
  for (const CTarget Target : Value.Targets) {
    if (Target.kind() != ETarget::Place || !inCell(Target.id()))
      continue;
    const ERoot Root = Places[Places[Target.id()].Root].Place.Root;
    if (Root != ERoot::Local && Root != ERoot::Temporary)
      continue;
    const bool bExact = isExactObject(Places[Target.id()].Object);
    for (const unsigned Cell : cellsOf(Places[Target.id()].Root).Cells) {
      const CValue &Held = bExact ? cellValue(S, Cell) : openContents(Cell);
      for (const CTarget Each : Held.Targets)
        Out.add(Each);
      Out.bStale |= Held.bStale;
    }
  }
  return Out;
}

void CFlowSolver::CImpl::viewUses(CState &S, unsigned Block, unsigned Index) {
  // THE table of what each instruction does with an operand that may carry
  // a view (CONTRACTS.md §2.5.0, after the fifth audit): one switch over the
  // instruction kinds, no default. A non-const view of a slot is CONSUMED
  // where it is formed, or it LEAVES there: it passes through the registers
  // of its expression only (an address, a dereference, a place step, a
  // conditional or comma, a conversion to a base, a derived class, adding
  // const: NONE here; removing const forms a view again), is the destination
  // of a store (the store is then the sink), is read through, or is only
  // tested (NONE); every other use LEAVES, reported there: stored anywhere
  // (any local too), given to a call or a construction, captured, returned,
  // converted to an integer or to other bytes, stepped. No view is followed
  // through a cell.
  const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
  // Whether the view is const is decided where it is formed (the lowering's
  // CInstruction::ConstViews, read by the leaving row; CONTRACTS.md §2.5.0,
  // 2026-12-03), never here: not by the parameter it is given to.
  auto Leaves = [&](unsigned iOperand, const COperand &Operand) {
    if (!Operand)
      return;
    const CValue Value = valueOf(S, Operand);
    LeaveVisit(Block, Index, iOperand, S, Value, Value, false);
  };
  auto LeavesAll = [&]() {
    for (unsigned iOperand = 0; iOperand < Made.Operands.size(); ++iOperand)
      Leaves(iOperand, Made.Operands[iOperand]);
  };
  switch (Made.Op) {
  case EOp::Call: {
    // LEAVE: each operand and the callee value.
    const bool bIndirect = callNotNamed(static_cast<ECall>(Made.Kind));
    for (unsigned iOperand = 0; iOperand < Made.Operands.size(); ++iOperand)
      Leaves(iOperand, Made.Operands[iOperand]);
    if (bIndirect)
      Leaves(~0u, Made.Callee);
    break;
  }
  case EOp::Construct: {
    // LEAVE: each argument.
    for (unsigned iOperand = 0; iOperand < Made.Operands.size(); ++iOperand)
      Leaves(iOperand, Made.Operands[iOperand]);
    break;
  }
  case EOp::Store:
    // The destination is a place written (judged by the sinks); the value
    // stored LEAVES, wherever it is stored.
    if (!Made.Operands.empty())
      Leaves(0, Made.Operands[0]);
    break;
  case EOp::Ret:
    // LEAVE, of the root and of a lambda called in place.
    if (!Made.Operands.empty())
      Leaves(0, Made.Operands[0]);
    break;
  case EOp::RampRet:
  case EOp::Unknown:
    LeavesAll();
    break;
  case EOp::MkClosure:
    // A closure that leaves takes everything it holds with it, what it
    // captures by reference included: LEAVE, where it is made; one called in
    // place is spliced, its captures stored into it (a store: LEAVE).
    if (static_cast<EClosure>(Made.Kind) == EClosure::Leaves)
      Leaves(~0u, Made.Target);
    break;
  case EOp::Pointer:
    // NONE: a step to a base or a derived class, adding const; a cast that
    // removes const FORMS a non-const view where it is written (CONTRACTS.md
    // §2.5.0, "A cast that removes const forms a view"): its operand is given
    // to the leaving row, which judges what it names where the view is used
    // and reports what can't be told here; LEAVE a conversion to an integer
    // or to other bytes, and every other kind. A glvalue's reinterpretation
    // converts its address (Target).
    switch (static_cast<EPointer>(Made.Kind)) {
    case EPointer::Base:
    case EPointer::Derived:
    case EPointer::Const:
      break;
    case EPointer::Unconst:
      if (!Made.Operands.empty())
        Leaves(0, Made.Operands[0]);
      break;
    case EPointer::Bits:
    case EPointer::ToInt:
    case EPointer::FromInt:
    case EPointer::Dynamic:
    case EPointer::OrNull:
      if (Made.Operands.empty())
        Leaves(~0u, Made.Target);
      else
        LeavesAll();
      break;
    }
    break;
  case EOp::PtrAdd:
    // Pointer arithmetic: LEAVE.
    LeavesAll();
    break;
  case EOp::Compute:
    // A test (a comparison for equality, a negation, a truth) makes a number
    // that carries nothing: NONE; any other computation: LEAVE.
    switch (static_cast<ECompute>(Made.Kind)) {
    case ECompute::Equal:
    case ECompute::NotEqual:
    case ECompute::Not:
    case ECompute::Truth:
      break;
    case ECompute::Other:
      LeavesAll();
      break;
    }
    break;
  case EOp::Field:
  case EOp::Base:
  case EOp::Element:
    // A step of the place in Target: NONE; an index or a member pointer
    // given: LEAVE.
    LeavesAll();
    break;
  // NONE: the formation (judged where it is used), a conditional or comma, a
  // place register, a read through it; a `co_return`'s value and a
  // `co_yield`'s leave by the promise's call; an exception object is made by
  // stores into what isn't the frame; a default's use is judged in its own
  // root; the rest act on places.
  case EOp::Addr:
  case EOp::Move:
  case EOp::Deref:
  case EOp::Load:
  case EOp::Coret:
  case EOp::Throw:
  case EOp::Suspend:
  case EOp::Default:
  case EOp::InitDone:
  case EOp::Decl:
  case EOp::Ends:
  case EOp::Unwound:
  case EOp::EndLife:
  case EOp::Param:
  case EOp::CatchParam:
  case EOp::FormFn:
  case EOp::Point:
    break;
  }
}

void CFlowSolver::CImpl::capped(const CValue &From, const CValue &Made) {
  if (!bReplaying || !LeaveVisit)
    return;
  CValue Lost;
  for (const CTarget Target : From.Targets)
    if (Target.kind() == ETarget::Place && Target.mut() &&
        llvm::none_of(Made.Targets, [&](CTarget Each) {
          return Each.identity() == Target.identity();
        }))
      Lost.add(Target);
  if (Lost.Targets.empty() || CurrentSite >= Sites.size())
    return;
  // The instruction whose value the cap cut LEAVES what it no longer shows.
  const auto [Block, Index] = Sites[CurrentSite];
  CState Unused;
  LeaveVisit(Block, Index, ~0u, Unused, Lost, Lost, false);
}

CTarget CFlowSolver::CImpl::syntheticTarget(const Decl *Declared,
                                            ESynthetic Kind, QualType Type) {
  CPlace Made;
  Made.Root = ERoot::Synthetic;
  Made.setAnchor(Declared);
  Made.Context = static_cast<unsigned>(Kind);
  Made.Type = Type;
  return placeTarget(intern(Made)).withMut(false);
}

CValue CFlowSolver::CImpl::load(CState &S, const CValue &From,
                                llvm::ArrayRef<const Decl *> Named) {
  // What a source row's `Synthetic` points to or refers to.
  auto SourceType = [](QualType Type) {
    if (Type.isNull())
      return Type;
    return Type->isPointerType() ? Type->getPointeeType()
                                 : Type.getNonReferenceType();
  };
  CValue Result;
  bool bStale = false;
  for (const CTarget Target : From.Targets) {
    switch (Target.kind()) {
    case ETarget::Place: {
      CValue Held = loadPlace(S, Target.id(), bStale);
      // A source row (CONTRACTS.md §2, cell (1)), keyed by the declaration
      // the place's last step names, or the operand loaded from names
      // (§2.5.0: whatever the solver knows of the object): a load of an
      // annotated declaration after it has its value gives a `Synthetic`;
      // what it holds before it has its value (`uninit`), and `null`, stay.
      // An EXACT cell given a value on every way has its value, whatever it
      // was given.
      ESynthetic Kind;
      const CPlace &Loaded = Places[Target.id()].Place;
      if (const Decl *Declared = sourceOf(
              declarationNamed(Loaded),
              !Loaded.Path.empty() && Loaded.Path.back().Kind == EStep::Field,
              Places[Target.id()].bEndsInAny, Named, Kind)) {
        // Before it has its value it holds `uninit` (an EXACT cell holds it
        // itself until something is stored); `null` and `uninit` stay; what
        // it was given is what the declaration says.
        if (!hasItsValue(S, Target.id()))
          Held.add(CTarget::make(ETarget::Uninit, 0, false));
        CValue Given;
        bool bSome = false;
        for (const CTarget Each : Held.Targets) {
          if (Each.kind() == ETarget::Null || Each.kind() == ETarget::Uninit)
            Given.add(Each);
          else
            bSome = true;
        }
        if (bSome) {
          QualType Type = Places[Target.id()].Type;
          if (Type.isNull())
            if (const auto *Value = dyn_cast<ValueDecl>(Declared))
              Type = Value->getType();
          Given.join(sourceValue(Declared, Kind, SourceType(Type)));
        }
        Held = std::move(Given);
      }
      Result.join(Held);
      break;
    }
    case ETarget::Unknown: {
      // Memory the solver can't name, read through an operand that names an
      // annotated declaration: that declaration's source.
      ESynthetic Kind;
      if (const Decl *Declared = sourceOf(nullptr, false, true, Named, Kind)) {
        const auto *Value = dyn_cast<ValueDecl>(Declared);
        Result.join(sourceValue(Declared, Kind,
                                SourceType(Value ? Value->getType()
                                                 : QualType())));
        break;
      }
      Result.add(unknownTarget(CurrentSite));
      break;
    }
    case ETarget::Function:
      Result.add(Target);
      break;
    case ETarget::Null:
    case ETarget::Uninit:
      break;
    }
  }
  Result.bStale = bStale;
  return Result;
}

bool CFlowSolver::CImpl::settle(CValue &Value, unsigned Register,
                                bool bCapped) {
  // The target cap: past it the value is `unknown`, the top (SOLVER.md §4).
  // Never of a place register nor of a register in M(o): they are bounded
  // by the root's places, and a store through one must reach every cell it
  // may name (CONTRACTS.md §1.C.2, reviews/solver-5 U1).
  if (Register &&
      ((Register < IR.RegisterPlaces.size() && IR.RegisterPlaces[Register]) ||
       Plan.Mentioning.contains(Register)))
    return false;
  unsigned nPlaces = 0;
  for (const CTarget Target : Value.Targets)
    nPlaces += Target.kind() == ETarget::Place;
  if (!nPlaces || (nPlaces <= Options.TargetCap && !bCapped))
    return false;
  // With the lists (the phase rows'), the cap never makes a place they
  // follow `unknown` (keptByCap): "unknown is not M" holds only where M
  // left through a row; only the other places are cut.
  if (IR.bListFacts &&
      llvm::all_of(Value.Targets, [&](CTarget Target) {
        return Target.kind() != ETarget::Place || keptByCap(Target.id());
      }))
    return false;
  if (!bReplaying && !bCapped) {
    ++Stats.TargetCapHits;
    if (Stats.TargetCapAt.size() < 16)
      Stats.TargetCapAt.push_back(siteLocation(CurrentSite));
  }
  CValue Kept;
  Kept.bStale = Value.bStale;
  Kept.Kept = Value.Kept;
  Kept.Holds = Value.Holds;
  bool bMut = false;
  for (const CTarget Target : Value.Targets) {
    if (Target.kind() != ETarget::Place)
      Kept.add(Target);
    else if (IR.bListFacts && keptByCap(Target.id()))
      Kept.add(Target);
    else
      bMut |= Target.mut();
  }
  Kept.add(CTarget::make(ETarget::Unknown, 0, bMut));
  // The places the cap cut: the instruction leaves them.
  capped(Value, Kept);
  Value = std::move(Kept);
  return true;
}

bool CFlowSolver::CImpl::keptByCap(unsigned Id) {
  if (Defaults.followedPlace(Places[Id].Place, Places[Id].Type))
    return true;
  // The root's own frame objects and their parts (no dereference): a
  // finite set, the IR's.
  const CPlace &Root = Places[Places[Id].Root].Place;
  if (Root.Root != ERoot::Local && Root.Root != ERoot::Temporary)
    return false;
  return !Places[Id].bThroughMemory;
}

const Decl *CFlowSolver::CImpl::parameterOf(unsigned Id) const {
  int At = static_cast<int>(Id);
  int Below = -1;
  while (Places[At].Parent >= 0) {
    Below = At;
    At = Places[At].Parent;
  }
  const CPlace &Root = Places[At].Place;
  const auto *Parameter =
      dyn_cast_or_null<ParmVarDecl>(Root.anchorDecl());
  if (!Parameter)
    return nullptr;
  if (Root.Root == ERoot::ParamReferent ||
      (Root.Root == ERoot::Local && Below >= 0 &&
       Places[Below].Place.Path.back().Kind == EStep::Deref))
    return Parameter;
  return nullptr;
}

static const FieldDecl *captureMemberOf(const CXXRecordDecl *Closure,
                                        const Decl *Anchor);
static const CXXRecordDecl *closureOf(const CFunctionIR &Body);

bool CFlowSolver::CImpl::capturedOutOf(unsigned Id) const {
  int At = static_cast<int>(Id);
  while (Places[At].Parent >= 0)
    At = Places[At].Parent;
  const CPlace &Root = Places[At].Place;
  return Root.Root == ERoot::Captured &&
         captureMemberOf(closureOf(IR), Root.anchorDecl()) != nullptr;
}

bool CFlowSolver::CImpl::madeObjectOf(unsigned Id) const {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(IR.Owner);
  if (!Method || !Method->isImplicitObjectMemberFunction())
    return false;
  int At = static_cast<int>(Id);
  while (Places[At].Parent >= 0)
    At = Places[At].Parent;
  return Places[At].Place.Root == ERoot::This;
}

bool CFlowSolver::CImpl::derivedStale(
    llvm::ArrayRef<const CValue *> From) const {
  // THE ONE PLACE Stale is decided for what a transfer makes (CONTRACTS.md
  // §1.C.1 "Stale"): kept by everything derived from a Stale value (a move,
  // a pointer, field or element step, a call result that may refer to a
  // Stale argument, a trusted handle's step or accessor); only a load from
  // memory after the suspension (loadPlace), or a value made from values
  // that aren't Stale, is fresh. A value that refers to nothing (a number,
  // null) gives nothing stale to what is made from it.
  return llvm::any_of(From, [](const CValue *Value) {
    return Value && Value->bStale &&
           llvm::any_of(Value->Targets, [](CTarget Target) {
             return Target.kind() == ETarget::Place ||
                    Target.kind() == ETarget::Unknown ||
                    Target.kind() == ETarget::Function;
           });
  });
}

void CFlowSolver::CImpl::setRegister(CState &S, unsigned Register,
                                     CValue Value) {
  if (!Register)
    return;
  settle(Value, Register);
  S.Registers[Register] = std::move(Value);
}

EStoreEffect CFlowSolver::CImpl::storeEffect(const CState &S,
                                             const CValue &Destination,
                                             unsigned Id, unsigned Cell,
                                             QualType Stored) const {
  // THE ONE PLACE that decides whether a store replaces (CONTRACTS.md
  // §1.C.1): a store of another type than its destination's is foreign; a
  // store into one place, with no wildcard, that covers the whole cell (the
  // cell is the place or inside it; a member of a handle, whose one cell is
  // the whole object, doesn't cover it) replaces; an initialization into
  // one place through a wildcard fills a cell that has nothing of its own
  // yet; anything else joins.
  if (!Stored.isNull() && !Places[Id].Type.isNull() &&
      Stored.getCanonicalType().getUnqualifiedType() !=
          Places[Id]
              .Type.getNonReferenceType()
              .getCanonicalType()
              .getUnqualifiedType())
    return EStoreEffect::Foreign;
  if (bJoining)
    return EStoreEffect::Join;
  const bool bOnePlace = Destination.Targets.size() == 1 &&
                         Destination.Targets[0].kind() == ETarget::Place;
  if (bOnePlace && Places[Id].bConcrete) {
    for (int At = static_cast<int>(Cell); At >= 0; At = Places[At].Parent)
      if (static_cast<unsigned>(At) == Id)
        return EStoreEffect::Replace;
  }
  if ((bFilling || bInitializing) && bOnePlace && !S.Cells.count(Cell))
    return EStoreEffect::Fill;
  return EStoreEffect::Join;
}

void CFlowSolver::CImpl::storePlace(CState &S, const CValue &Destination,
                                    unsigned Id, const CValue &Value,
                                    QualType Stored) {
  // Memory isn't remembered (it is checked against its declaration at the
  // store, by the rules).
  if (!inCell(Id))
    return;
  CValue Settled = Value;
  // Of another type: into every cell of the object, with what can't be
  // told (§1.C.1).
  const bool bForeign = storeEffect(S, Destination, Id, Places[Id].Root,
                                    Stored) == EStoreEffect::Foreign;
  if (bForeign)
    Settled.add(unknownTarget(CurrentSite));
  const CCells &Named = cellsOf(bForeign ? Places[Id].Root : Id);
  const int Object = Places[Id].Object;
  settle(Settled);
  if (isExactObject(Object)) {
    for (const unsigned Cell : Named.Cells) {
      // (The budget's work: each target stored into a cell; past it, the
      // solve stops.)
      if (bOverBudget)
        return;
      spend(Settled.Targets.size());
      if (!bForeign &&
          storeEffect(S, Destination, Id, Cell, Stored) != EStoreEffect::Join) {
        S.Cells[Cell] = Settled;
        continue;
      }
      auto [It, bNew] = S.Cells.try_emplace(Cell);
      if (bNew)
        It->second = initial(Cell);
      It->second.join(Settled);
      settle(It->second);
    }
    return;
  }
  // OPEN: joined into its contents; what loaded it is taken again.
  for (const unsigned Cell : Named.Cells) {
    if (bOverBudget)
      return;
    spend(Settled.Targets.size());
    CValue Added = Settled;
    Added.bStale = false;
    // Once the cap cut the cell's places, what is stored into it is cut the
    // same way, so that its contents only grow: a place it held before the
    // cut, stored again, would be a change that takes the loaders again, and
    // when they store it in turn, again without end.
    if (CappedOpen.contains(Cell))
      settle(Added, 0, true);
    CValue &Contents = openContents(Cell);
    if (!Contents.join(Added))
      continue;
    // A cut is made on a copy: it can visit the rules (capped), which can
    // load an OPEN cell and so add to Open.
    if (Contents.Targets.size() > Options.TargetCap) {
      CValue Cut = Contents;
      if (settle(Cut)) {
        Open[Cell] = std::move(Cut);
        CappedOpen.insert(Cell);
      }
    }
    if (bReplaying || !Work)
      continue;
    for (const unsigned Block : OpenLoaders.lookup(Cell))
      if (Work->insert(Block).second)
        ++Stats.OpenRequeues;
  }
}

void CFlowSolver::CImpl::store(CState &S, const CValue &Destination,
                               const CValue &Value, QualType Stored) {
  bool bUnknown = false;
  for (const CTarget Target : Destination.Targets) {
    // (Past the budget: the solve stops.)
    if (bOverBudget)
      return;
    if (Target.kind() == ETarget::Place) {
      storePlace(S, Destination, Target.id(), Value, Stored);
      if (IR.bCalleeBody && IR.bListFacts &&
          (parameterOf(Target.id()) || madeObjectOf(Target.id()) ||
           capturedOutOf(Target.id())))
        ParameterStores[Target.id()].join(Value);
    }
    bUnknown |= Target.kind() == ETarget::Unknown;
  }
  // A destination that can't be told: a store into memory, which joins into
  // every OPEN cell of the type stored (it can't name an EXACT one, by the
  // pass; reviews/solver-5 U1): none does nothing.
  if (bUnknown)
    for (const unsigned Cell : openCells()) {
      if (bOverBudget)
        return;
      const QualType Type = Places[Cell].Type;
      if (!Stored.isNull() && !Type.isNull() &&
          Stored.getCanonicalType().getUnqualifiedType() !=
              Type.getNonReferenceType().getCanonicalType().getUnqualifiedType())
        continue;
      storePlace(S, Destination, Cell, Value, QualType());
    }
}

const std::vector<unsigned> &CFlowSolver::CImpl::openCells() {
  // Every cell of every OPEN object, once per root.
  if (!bOpenCellsKnown) {
    bOpenCellsKnown = true;
    for (const CCellObject &Object : Plan.Objects)
      if (Object.bTaken)
        if (Object.Place != ~0u)
          for (const unsigned Cell : cellsOf(Object.Place).Cells)
            OpenCells.push_back(Cell);
  }
  return OpenCells;
}

bool CFlowSolver::CImpl::copyCells(CState &S, const CValue &Destination,
                                   const CValue &Source) {
  // A cell copy (CONTRACTS.md §1.C.1): every cell of the source loaded and
  // stored into the same cell of the destination. False when it isn't one
  // object into one object of the same type.
  if (Destination.Targets.size() != 1 || Source.Targets.size() != 1 ||
      Destination.Targets[0].kind() != ETarget::Place ||
      Source.Targets[0].kind() != ETarget::Place)
    return false;
  const unsigned To = Destination.Targets[0].id();
  const unsigned From = Source.Targets[0].id();
  const QualType ToType = Places[To].Type, FromType = Places[From].Type;
  if (ToType.isNull() || FromType.isNull() ||
      ToType.getCanonicalType().getUnqualifiedType() !=
          FromType.getCanonicalType().getUnqualifiedType())
    return false;
  if (!inCell(To))
    return true;
  std::vector<llvm::SmallVector<CStep, 4>> Paths;
  llvm::SmallVector<CStep, 4> Prefix;
  leafPaths(ToType.getNonReferenceType(), Prefix, Paths);
  // Every value first, from the state before the copy.
  std::vector<CValue> Values;
  for (const auto &Path : Paths) {
    bool bStale = false;
    CValue Value = loadPlace(S, stepPath(From, Path), bStale);
    Value.bStale = bStale;
    Values.push_back(std::move(Value));
  }
  for (unsigned iPath = 0; iPath < Paths.size(); ++iPath) {
    CValue Leaf;
    Leaf.add(placeTarget(stepPath(To, Paths[iPath])));
    store(S, Leaf, Values[iPath]);
  }
  return true;
}

void CFlowSolver::CImpl::end(CState &S, const CValue &Ended, bool bBegins) {
  // An object ends (or a catch parameter begins): an EXACT cell holds
  // `uninit` (or what can't be told) from then; an OPEN one and memory are
  // as they are.
  CValue Value;
  Value.add(bBegins ? unknownTarget(CurrentSite)
                    : CTarget::make(ETarget::Uninit, 0, false));
  for (const CTarget Target : Ended.Targets)
    if (Target.kind() == ETarget::Place && isExactCell(Target.id()))
      storePlace(S, Ended, Target.id(), Value);
}

bool CFlowSolver::CImpl::targetsExact(const CValue &Value) const {
  // An object declared `const` is EXACT whatever takes its address
  // (CONTRACTS.md §1.C.1): its address may be a value.
  for (const CTarget Target : Value.Targets)
    if (Target.kind() == ETarget::Place && isExactCell(Target.id()) &&
        !Plan.Objects[Places[Target.id()].Object].bConst)
      return true;
  return false;
}

void CFlowSolver::CImpl::checkExact(const CValue &Value) {
  // THE ASSERTION (CONTRACTS.md §1.C.2): no value has an EXACT cell as a
  // target; one that has is a defect of the pass.
  if (!targetsExact(Value))
    return;
  ++Stats.ExactTargets;
  if (Stats.ExactTargetsAt.size() < 16)
    Stats.ExactTargetsAt.push_back(siteLocation(CurrentSite));
}

// Transfers.

CValue CFlowSolver::CImpl::valueOf(const CState &S, const COperand &Operand) {
  CValue Value;
  switch (Operand.Kind) {
  case EOperand::None:
  case EOperand::Number:
    break;
  case EOperand::Place:
  case EOperand::Object:
    Value.add(placeTarget(Operand.Id));
    break;
  case EOperand::Address:
    Value.add(placeTarget(Operand.Id));
    // The address of a weak variable (or of a part of one) is null when
    // nothing defines it.
    if (const CPlace &Place = IR.Places[Operand.Id];
        Place.Root == ERoot::Global || Place.Root == ERoot::ThreadLocal)
      if (const auto *Variable = dyn_cast_or_null<VarDecl>(
              Place.anchorDecl());
          Variable && Variable->isWeak())
        Value.add(CTarget::make(ETarget::Null, 0, false));
    break;
  case EOperand::Register:
    if (const auto It = S.Registers.find(Operand.Id);
        It != S.Registers.end())
      Value = It->second;
    break;
  case EOperand::Null:
    Value.add(CTarget::make(ETarget::Null, 0, false));
    break;
  case EOperand::Function:
    Value.add(
        CTarget::make(ETarget::Function, functionId(Operand.Function), false));
    // The address of a weak function is null when nothing defines it.
    if (Operand.Function && Operand.Function->isWeak())
      Value.add(CTarget::make(ETarget::Null, 0, false));
    break;
  case EOperand::Unknown:
    Value.add(unknownTarget(CurrentSite));
    break;
  }
  // (D1a: of a closure's root, a place in what a captured reference
  // designates is also each object its makers bound it to, the same steps
  // from there; joined, the `Captured` place stays.)
  if ((Operand.Kind == EOperand::Place || Operand.Kind == EOperand::Object ||
       Operand.Kind == EOperand::Address) &&
      !SeedDesignates.empty() && Operand.Id < IR.Places.size())
    if (const CPlace &Place = IR.Places[Operand.Id];
        Place.Root == ERoot::Captured)
      if (const auto It = SeedDesignates.find(dyn_cast_or_null<VarDecl>(
              Place.anchorDecl()));
          It != SeedDesignates.end()) {
        const bool bMut = mutOf(Operand.Id);
        for (const CTarget Seed : It->second.Targets)
          Value.add(Seed.kind() == ETarget::Place
                        ? CTarget::make(ETarget::Place,
                                        stepPath(Seed.id(), Place.Path),
                                        Seed.mut() && bMut)
                        : Seed);
      }
  return Value;
}

bool refersUntyped(QualType Type, ASTContext &Context, CTypeSummary *Types) {
  if (Type.isNull())
    return true;
  const QualType Canonical = Type.getCanonicalType();
  if (Canonical->isReferenceType() || Canonical->isAnyPointerType() ||
      Canonical->isBlockPointerType() || Canonical->isMemberPointerType())
    return true;
  if (Canonical->isIntegerType() && !Canonical->isBooleanType() &&
      Context.getTypeSize(Canonical) >= Context.getTypeSize(Context.VoidPtrTy))
    return true;
  return Types && Canonical->isRecordType() && Types->is(Canonical, KindHandle);
}

bool resultMayReferToOperand(const CContractResolver &Contracts,
                             const CCallContract &Contract,
                             const FunctionDecl *Callee, ECallForm Form,
                             QualType ResultType, unsigned iOperand,
                             llvm::ArrayRef<QualType> Objects,
                             ASTContext &Context, CTypeSummary *Types) {
  if (!Callee || refersUntyped(ResultType, Context, Types) ||
      !Contract.bResolved || iOperand >= Contract.Arguments.size() ||
      Contract.Arguments[iOperand].bResultMayRefer)
    return true;
  return llvm::any_of(Objects, [&](QualType Object) {
    return Contracts.resultMayReferTo(Callee, Form, Object);
  });
}

bool CFlowSolver::CImpl::relatedAccess(const FunctionDecl *Callee,
                                       const CInstruction &Instruction,
                                       const ASTContext &Context) const {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
  // (Not of a listed container itself, the entry class of another, a map of
  // collections' inner collection: its own functions are what the lists
  // say, an entry's key a view of its representation.)
  if (!Method || !Method->isImplicitObjectMemberFunction() ||
      !relatedContainerKnown(Method->getParent(), Context) ||
      isListedContainer(Context.getCanonicalTagType(Method->getParent()),
                        Context))
    return false;
  const QualType Result = Method->getReturnType();
  if (!Result->isReferenceType() && !Result->isPointerType())
    return false;
  // (What makes another iterator or view, or removes, is a handle's own
  // function: not an access.)
  return llvm::none_of(Instruction.ListEffects,
                       [](const CInstruction::CListFact &Fact) {
                         return Fact.Operand == 0 &&
                                (Fact.Effect == EListEffect::MakesIterator ||
                                 Fact.Effect == EListEffect::MakesView ||
                                 Fact.Effect == EListEffect::Removes ||
                                 Fact.Effect == EListEffect::Consumes ||
                                 Fact.Effect == EListEffect::MovesElements);
                       });
}

unsigned CFlowSolver::CImpl::entryOfPlace(unsigned Place) {
  for (const CStep &Step : Places[Place].Place.Path)
    if (Step.Kind == EStep::Element && Step.Index == EntryIndex)
      return Place;
  return stepPlace(Place, {EStep::Element, nullptr, EntryIndex});
}

void CFlowSolver::CImpl::call(CState &S, const FunctionDecl *Callee,
                              ECallForm Form,
                              llvm::ArrayRef<CValue> Arguments,
                              const CInstruction &Instruction,
                              const CValue *ResultObject) {
  // No call changes an EXACT cell; what any argument refers to is memory
  // or an OPEN cell (CONTRACTS.md §1.C.1). The result: `unknown` and the
  // targets it was given that it can refer to.
  const CCallContract Contract =
      Contracts.contractOf(Callee, Arguments.size(), Form);
  CValue Result;
  // What a callee's body converts of what it is given: this root's own
  // conversions too (a conversion summary is of every callee it calls).
  if (IR.bListFacts && Form == ECallForm::Call)
    for (const bool bChangeable : {false, true}) {
      llvm::SmallVector<std::pair<unsigned, CValue>, 2> Converts;
      if (calleeConversions(S, Callee, Arguments, Instruction.Context,
                            bChangeable, Converts))
        for (const auto &[Operand, Value] : Converts)
          (bChangeable ? ConvertedChangeable : Converted).join(Value);
    }
  // A source row (CONTRACTS.md §2, cell (1)): a call of a function annotated
  // on its result, or the await of one, gives a `Synthetic`.
  ESynthetic Kind;
  const FunctionDecl *Source = Instruction.Awaited ? Instruction.Awaited : Callee;
  if (Source && Form != ECallForm::Construct &&
      Contracts.callSource(Source, Instruction.Awaited != nullptr, Kind) &&
      llvm::none_of(Arguments, [&](const CValue &Argument) {
        return underInitialization(S, Argument);
      })) {
    QualType Type = Callee ? Callee->getReturnType() : QualType();
    if (!Type.isNull())
      Type = Type->isPointerType() ? Type->getPointeeType()
                                   : Type.getNonReferenceType();
    Result.join(sourceValue(Source, Kind, Type));
  } else if (Form == ECallForm::Call && Instruction.Op == EOp::Call &&
             static_cast<ECall>(Instruction.Kind) == ECall::Message) {
    // An Objective-C message send, code that isn't known (T13): what it is
    // given is judged where it is given (given away); what it returns is what
    // can't be told, no view of what it was given.
    Result.add(unknownTarget(CurrentSite));
  } else if (Form == ECallForm::Call && IR.bListFacts && !Arguments.empty() &&
             relatedAccess(Callee, Instruction, Context)) {
    // (The coordinator's D3 decision) An access of a class related to a
    // listed container (an iterator's `*`, `->` or conversion to its node, a
    // node's key or value: a reference or pointer it gives that makes no
    // other iterator or view) gives the container's entry, no view and no
    // handle: of each place of its object, that place as an entry (already
    // one, or its entry), nothing of its other arguments; its body is never
    // walked (FlowEngine listedOwnCode).
    // (An object that is an entry already, a node: itself; an iterator or
    // a view: the entry of what it holds.)
    for (const CTarget Target : Arguments[0].Targets) {
      if (Target.kind() != ETarget::Place) {
        Result.add(Target);
        continue;
      }
      if (entryOfPlace(Target.id()) == Target.id()) {
        Result.add(Target);
        continue;
      }
      CValue Object;
      Object.add(Target);
      const CValue Held = load(S, Object);
      // (Holding no place the solver knows: the entry of the handle itself,
      // which stands for its collection, CVerification's handles.)
      if (llvm::none_of(Held.Targets, [](const CTarget &Each) {
            return Each.kind() == ETarget::Place;
          }))
        Result.add(CTarget::make(ETarget::Place, entryOfPlace(Target.id()),
                                 Target.mut()));
      for (const CTarget Each : Held.Targets) {
        // (What the solver has of its own contents, a place within the
        // object itself: the handle's own entry.)
        bool bWithin = false;
        for (int Up = Each.kind() == ETarget::Place
                          ? static_cast<int>(Each.id())
                          : -1;
             Up >= 0 && !bWithin; Up = Places[static_cast<unsigned>(Up)].Parent)
          bWithin = static_cast<unsigned>(Up) == Target.id();
        Result.add(Each.kind() != ETarget::Place ? Each
                   : bWithin ? CTarget::make(ETarget::Place,
                                             entryOfPlace(Target.id()),
                                             Each.mut())
                             : CTarget::make(ETarget::Place,
                                             entryOfPlace(Each.id()),
                                             Each.mut()));
      }
    }
    Result.bStale = derivedStale({&Arguments[0]});
  } else if (Contract.bResolved && Contract.Result == EResult::Argument &&
      Contract.ResultArgument < Arguments.size()) {
    Result = Arguments[Contract.ResultArgument];
    // `as_const`: a view that can't change what it shows.
    const QualType ResultType = Callee->getReturnType();
    if ((ResultType->isReferenceType() || ResultType->isAnyPointerType()) &&
        ResultType->getPointeeType().isConstQualified()) {
      CValue Const;
      Const.bStale = derivedStale({&Result});
      for (const CTarget Target : Result.Targets)
        Const.add(Target.withMut(false));
      Result = std::move(Const);
    }
  } else if (Form == ECallForm::Call && Instruction.bOwnerAccess &&
             !Arguments.empty()) {
    // An owner's access (the lists' fact): what its object owns or refers to,
    // of each place of its object (shallow: changeable unless given as
    // const): its own place stepped `Deref`, or what the owner it was copied
    // from referred to (OwnerRefers).
    const QualType Given = Callee->getReturnType()->getPointeeType();
    for (const CTarget Target : ownerReferent(Arguments[0]).Targets)
      Result.add(Target.kind() == ETarget::Place
                     ? Target.withMut(!Given.isConstQualified())
                     : Target);
    Result.bStale = derivedStale({&Arguments[0]});
  } else if (Form == ECallForm::Call &&
             llvm::none_of(Instruction.ListEffects,
                           [](const CInstruction::CListFact &Fact) {
                             return Fact.bGivesEntry;
                           }) &&
             calleeSummary(S, Callee, Arguments, Instruction.Context, Result)) {
    // A callee's result: what its solved body returns of its object and of
    // what it is given (an entry a list call gives aside: the lists').
  } else {
    // (A call the lists say gives an entry of a listed collection gives that
    // entry and nothing else, of an annotated collection or not: no
    // `unknown` beside it (the coordinator's decision on the second audit's
    // F6; an accessor returning such an entry keeps its summary).)
    // (A pointer it gives may be null: a lookup that finds nothing.)
    if (!(IR.bListFacts &&
          llvm::any_of(Instruction.ListEffects,
                       [](const CInstruction::CListFact &Fact) {
                         return Fact.bGivesEntry &&
                                Fact.Receiver == EListReceiver::Collection;
                       })))
      Result.add(unknownTarget(CurrentSite));
    else if (!Callee || !Callee->getReturnType()->isReferenceType())
      Result.add(CTarget::make(ETarget::Null, 0, false));
    QualType ResultType;
    if (Form == ECallForm::Construct && ResultObject &&
        ResultObject->Targets.size() == 1 &&
        ResultObject->Targets[0].kind() == ETarget::Place)
      ResultType = Places[ResultObject->Targets[0].id()].Type;
    else if (Callee)
      ResultType = Callee->getReturnType();
    llvm::SmallVector<const CValue *, 4> Referred;
    for (unsigned iArgument = 0; iArgument < Arguments.size(); ++iArgument) {
      llvm::SmallVector<QualType, 4> Objects;
      for (const CTarget Target : Arguments[iArgument].Targets)
        if (Target.kind() == ETarget::Place &&
            !Places[Target.id()].Type.isNull())
          Objects.push_back(Places[Target.id()].Type);
      // Of a listed collection a call gives no entry of where the lists
      // decide that (listsDecideEntry): a reference or pointer it gives is a
      // view of its representation, whatever its type
      // can refer to by the contract (what the collection's own pointers
      // point to is its representation too, A5).
      const bool bRepresentation =
          !ResultType.isNull() &&
          (ResultType->isReferenceType() || ResultType->isAnyPointerType()) &&
          llvm::any_of(Instruction.ListEffects,
                       [&](const CInstruction::CListFact &Fact) {
                         return Fact.Operand == iArgument &&
                                Fact.Receiver == EListReceiver::Collection &&
                                !Fact.bWrittenUnlisted && !Fact.bGivesEntry &&
                                listsDecideEntry(Fact.Effect);
                       });
      // (A call the lists say gives an entry of a listed collection gives
      // that entry only, the lists' trust: no other argument is joined into
      // its result, a lookup's key included.)
      const bool bEntryOnly =
          llvm::any_of(Instruction.ListEffects,
                       [&](const CInstruction::CListFact &Fact) {
                         return Fact.bGivesEntry && Fact.Operand != iArgument;
                       });
      const bool bRefers =
          bRepresentation ||
          (!bEntryOnly && !(Instruction.bOwnerOther && iArgument == 0) &&
           resultMayReferToOperand(Contracts, Contract, Callee, Form,
                                   ResultType, iArgument, Objects, Context,
                                   Types));
      if (bRepresentation) {
        // (Somewhere in its representation, also reached through its own
        // pointers: `Any` 3 after the collection's place.)
        for (const CTarget Target : Arguments[iArgument].Targets)
          Result.add(Target.kind() == ETarget::Place
                         ? CTarget::make(ETarget::Place,
                                         stepPlace(Target.id(),
                                                   {EStep::Any, nullptr, 3}),
                                         Target.mut())
                         : Target);
        Referred.push_back(&Arguments[iArgument]);
      } else if (bRefers) {
        // Given through a reference or pointer to const, it comes back a
        // view that can't change it (converting to const clears Mut).
        const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
        const unsigned Offset =
            Form == ECallForm::Call && Method &&
                    Method->isImplicitObjectMemberFunction()
                ? 1
                : 0;
        const QualType Parameter =
            Callee && iArgument >= Offset &&
                    iArgument - Offset < Callee->getNumParams()
                ? Callee->getParamDecl(iArgument - Offset)->getType()
                : QualType();
        // Of a collection a list call gives an entry of (the phase rows'
        // lists): an entry of each place it designates, not the place itself.
        if (llvm::any_of(Instruction.ListEffects,
                         [&](const CInstruction::CListFact &Fact) {
                           return Fact.bGivesEntry && Fact.Operand == iArgument;
                         })) {
          for (const CTarget Target : Arguments[iArgument].Targets)
            Result.add(Target.kind() == ETarget::Place
                           ? CTarget::make(ETarget::Place,
                                           stepPlace(Target.id(),
                                                     {EStep::Element, nullptr,
                                                      EntryIndex}),
                                           Target.mut())
                           : Target);
        } else if (!Parameter.isNull() &&
            (Parameter->isReferenceType() || Parameter->isPointerType()) &&
            Parameter->getPointeeType().isConstQualified()) {
          CValue Const = Arguments[iArgument];
          for (CTarget &Target : Const.Targets)
            Target = Target.withMut(false);
          Result.join(Const);
        } else
          Result.join(Arguments[iArgument]);
        Referred.push_back(&Arguments[iArgument]);
      }
    }
    // A result that may refer to a Stale argument is Stale (an identity-like
    // callee doesn't launder it; reviews/solver-5 S1).
    Result.bStale = derivedStale(Referred);
  }
  if (ResultObject)
    store(S, *ResultObject, Result);
  else
    setRegister(S, Instruction.Result, std::move(Result));
  ownerValue(Instruction, Form, Arguments, ResultObject);
  // What a summarized callee writes through what it is given; of a
  // constructor, also into the object it makes.
  if (IR.bListFacts && Form == ECallForm::Call)
    calleeStores(S, Callee, Arguments, Instruction.Context);
  else if (IR.bListFacts && Form == ECallForm::Construct && ResultObject)
    calleeStores(S, Callee, Arguments, Instruction.Context, ResultObject);
}

void CFlowSolver::CImpl::ownerValue(const CInstruction &Instruction,
                                    ECallForm Form,
                                    llvm::ArrayRef<CValue> Arguments,
                                    const CValue *ResultObject) {
  const CValue *Into = nullptr;
  const CValue *From = nullptr;
  bool bAssigned = false;
  switch (Instruction.OwnerValue) {
  case EOwnerValue::None:
    break;
  case EOwnerValue::Copy:
    if (Form == ECallForm::Construct && !Arguments.empty())
      Into = ResultObject, From = &Arguments[0];
    break;
  case EOwnerValue::Assign:
    if (Form == ECallForm::Call && Arguments.size() >= 2)
      Into = &Arguments[0], From = &Arguments[1], bAssigned = true;
    break;
  case EOwnerValue::Share:
    if (Form == ECallForm::Call && !Arguments.empty())
      Into = ResultObject, From = &Arguments[0];
    break;
  case EOwnerValue::Made:
    // (Its own place stepped `Deref`: one object, the same at each access;
    // whether it is the root's own is the positive proof the rows ask for
    // (ownerOwnsOwn): made from a new object (bOwnerNew). A default local
    // nothing else can give a value to
    // (ownerLocalClosed): nothing, null until it is assigned.)
    if (ResultObject && IR.bListFacts)
      for (const CTarget Target : ResultObject->Targets)
        if (Target.kind() == ETarget::Place) {
          CValue Own;
          if (Instruction.bOwnerNew)
            OwnerNew.insert(Target.id());
          if (Instruction.bOwnerNew || Form != ECallForm::Construct ||
              !Arguments.empty() || !ownerLocalClosed(Target.id()))
            Own.add(placeTarget(
                stepPlace(Target.id(), {EStep::Deref, nullptr, -1})));
          ownerRefersJoin(Target.id(), Own, false);
        }
    break;
  }
  if (Into && From && IR.bListFacts) {
    const CValue Referred = ownerReferent(*From);
    for (const CTarget Target : Into->Targets)
      if (Target.kind() == ETarget::Place)
        ownerRefersJoin(Target.id(), Referred, bAssigned);
  }
}

bool CFlowSolver::CImpl::viewOfFollowed(unsigned Id) {
  const CPlace &Place = Places[Id].Place;
  // (The root's own frame object by value, a local copy of a holder, up to
  // the first member the rows follow it holds (and that collection's own
  // storage past it): its collections are its own, never judged.)
  if (Place.Root == ERoot::Local || Place.Root == ERoot::Temporary) {
    bool bOwnCopy = true;
    for (const CStep &Step : Place.Path) {
      if (Step.Kind == EStep::Field) {
        CPlace One;
        One.Path.push_back(Step);
        if (Defaults.followedPlace(One, QualType()))
          break;
        continue;
      }
      if (Step.Kind == EStep::Base ||
          (Step.Kind == EStep::Element && Step.Index != EntryIndex))
        continue;
      bOwnCopy = false;
      break;
    }
    if (bOwnCopy)
      return false;
  }
  // (A member the rows follow named with no entry step after it: the
  // collection, inside it or its storage; an entry of it is no view of it.)
  bool bView = false;
  for (const CStep &Step : Places[Id].Place.Path) {
    if (Step.Kind == EStep::Element && Step.Index == EntryIndex) {
      bView = false;
      continue;
    }
    CPlace One;
    One.Path.push_back(Step);
    if (Step.Kind == EStep::Field && Defaults.followedPlace(One, QualType()))
      bView = true;
  }
  if (bView)
    return true;
  // (A holder of such members, not the actor: its own members are no view
  // the rows take; nor a new object, `new` made, whose collections are its
  // own.)
  if (Place.Root == ERoot::Heap)
    return false;
  const QualType Type = Places[Id].Type;
  const CXXRecordDecl *Class =
      Type.isNull() ? nullptr : Type.getNonReferenceType()->getAsCXXRecordDecl();
  return Class && !derivesFromActorClass(Class) &&
         Defaults.followedPlace(CPlace(), Type);
}

bool CFlowSolver::CImpl::inListedCollection(unsigned Id) const {
  for (const CStep &Step : Places[Id].Place.Path)
    if (const auto *Field = Step.Kind == EStep::Field
                                ? dyn_cast_or_null<FieldDecl>(Step.Declaration)
                                : nullptr;
        Field && isListedContainer(Field->getType(), Context))
      return true;
  return false;
}

bool CFlowSolver::CImpl::viewStoredUncelled(unsigned Id) {
  const CPlace &Place = Places[Id].Place;
  if (Place.Path.empty() || Place.Path.back().Kind != EStep::Any)
    return viewOfFollowed(Id);
  bool bView = false;
  for (const CStep &Step : Place.Path) {
    if (Step.Kind == EStep::Element && Step.Index == EntryIndex) {
      bView = false;
      continue;
    }
    CPlace One;
    One.Path.push_back(Step);
    if (Step.Kind == EStep::Field && Defaults.followedPlace(One, QualType()))
      bView = true;
  }
  return bView;
}

bool CFlowSolver::CImpl::frameOwner(unsigned Id) const {
  const CPlace &Object = Places[Id].Place;
  if (Object.Root != ERoot::Local && Object.Root != ERoot::Temporary &&
      Object.Root != ERoot::ReturnSlot)
    return false;
  for (const CStep &Step : Object.Path)
    if (Step.Kind != EStep::Field && Step.Kind != EStep::Base &&
        (Step.Kind != EStep::Element || Step.Index == EntryIndex))
      return false;
  const QualType Type = Places[Id].Type;
  return !Type.isNull() &&
         referringOwner(Type.getNonReferenceType()->getAsCXXRecordDecl());
}

bool CFlowSolver::CImpl::ownerLocalClosed(unsigned Id) {
  const CPlace &Local = Places[Id].Place;
  if (Local.Root != ERoot::Local || !Local.Path.empty())
    return false;
  if (const auto It = OwnerLocalsClosed.find(Local.anchorKey());
      It != OwnerLocalsClosed.end())
    return It->second;
  auto Names = [&](const COperand &Operand) {
    if ((Operand.Kind != EOperand::Place && Operand.Kind != EOperand::Address &&
         Operand.Kind != EOperand::Object) ||
        Operand.Id >= IR.Places.size())
      return false;
    const CPlace &Each = IR.Places[Operand.Id];
    return Each.Root == ERoot::Local && Each.anchorKey() == Local.anchorKey() &&
           Each.Context == Local.Context;
  };
  // (D1b: its address bound into a by-reference capture of a closure whose
  // roots don't write it, CDefaultSolutions::closureWrites: a use of it as
  // the closed ones are. The scan's list of reads, CFlowEngine's
  // writesCaptured, mirrors the closed uses here.)
  const auto *Variable =
      dyn_cast_or_null<VarDecl>(Local.anchorDecl());
  auto CapturedUnwritten = [&](const CInstruction &Made, size_t k) {
    if (Made.Op != EOp::Store || k != 0 || !Variable ||
        static_cast<EStore>(Made.Kind) != EStore::Bind ||
        Made.Operands[k].Kind != EOperand::Address ||
        Made.Target.Kind != EOperand::Place ||
        Made.Target.Id >= IR.Places.size())
      return false;
    const CPlace &Into = IR.Places[Made.Target.Id];
    const auto *Member =
        !Into.Path.empty() && Into.Path.back().Kind == EStep::Field
            ? dyn_cast_or_null<FieldDecl>(Into.Path.back().Declaration)
            : nullptr;
    const auto *Closure =
        Member ? dyn_cast<CXXRecordDecl>(Member->getParent()) : nullptr;
    if (!Closure || !Closure->isLambda() ||
        !Member->getType()->isReferenceType())
      return false;
    llvm::DenseMap<const ValueDecl *, FieldDecl *> Fields;
    FieldDecl *ThisField = nullptr;
    Closure->getCaptureFields(Fields, ThisField);
    return Fields.lookup(Variable) == Member &&
           !Defaults.closureWrites(Closure, Variable);
  };
  bool bClosed = true;
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Made : Block.Instructions) {
      if (Made.Op == EOp::Decl || Made.Op == EOp::Ends ||
          Made.Op == EOp::Unwound || Made.Op == EOp::EndLife)
        continue;
      // (Its making; the object of one of its accesses, its assignment or a
      // share; the source of a copy or an assignment of another.)
      if (Names(Made.Target) && Made.Op == EOp::Construct &&
          Made.OwnerValue != EOwnerValue::None)
        continue;
      for (size_t k = 0; k < Made.Operands.size() && bClosed; ++k)
        if (Names(Made.Operands[k]) &&
            !(Made.Op == EOp::Call && k == 0 &&
              (Made.bOwnerAccess || Made.OwnerValue == EOwnerValue::Assign ||
               Made.OwnerValue == EOwnerValue::Share)) &&
            !(Made.Op == EOp::Call && k == 1 &&
              Made.OwnerValue == EOwnerValue::Assign) &&
            !(Made.Op == EOp::Construct && k == 0 &&
              Made.OwnerValue == EOwnerValue::Copy) &&
            !CapturedUnwritten(Made, k))
          bClosed = false;
      if (Names(Made.Target) || Names(Made.Callee))
        bClosed = false;
    }
  for (const CDiscard &Each : IR.Bindings)
    if (Names(Each.Value))
      bClosed = false;
  OwnerLocalsClosed[Local.anchorKey()] = bClosed;
  return bClosed;
}

CValue CFlowSolver::CImpl::ownerReferent(const CValue &Owner) {
  CValue Referred;
  for (const CTarget Target : Owner.Targets) {
    if (Target.kind() != ETarget::Place) {
      if (Target.kind() != ETarget::Null)
        Referred.add(unknownTarget(CurrentSite));
      continue;
    }
    if (!bReplaying && Work) {
      auto &Readers = OwnerReaders[Target.id()];
      if (!llvm::is_contained(Readers, ChainStart))
        Readers.push_back(ChainStart);
    }
    if (const auto It = OwnerRefers.find(Target.id()); It != OwnerRefers.end())
      Referred.join(It->second);
    else
      Referred.add(
          placeTarget(stepPlace(Target.id(), {EStep::Deref, nullptr, -1})));
  }
  return Referred;
}

void CFlowSolver::CImpl::ownerRefersJoin(unsigned Place, const CValue &Referred,
                                         bool bAssigned) {
  CValue Before;
  if (bAssigned && !OwnerRefers.contains(Place))
    Before.add(placeTarget(stepPlace(Place, {EStep::Deref, nullptr, -1})));
  CValue &Refers = OwnerRefers[Place];
  bool bGrew = Refers.join(Before);
  bGrew |= Refers.join(Referred);
  if (!bGrew || bReplaying || !Work)
    return;
  for (const unsigned Block : OwnerReaders.lookup(Place))
    Work->insert(Block);
}

bool CFlowSolver::CImpl::trustedCall(CState &S, const FunctionDecl *Callee,
                                     llvm::ArrayRef<CValue> Arguments,
                                     const CInstruction &Instruction,
                                     const CValue *Into) {
  // A trusted operation of a trusted handle (CONTRACTS.md §1.C.6), on a
  // handle's cell.
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
  if (!Method || Arguments.empty() || !isTrustedOperation(Callee, Types))
    return false;
  const CValue &Object = Arguments[0];
  bool bCell = false;
  for (const CTarget Target : Object.Targets)
    bCell |= Target.kind() == ETarget::Place && inCell(Target.id());
  if (!bCell)
    return false;
  const QualType ResultType = Method->getReturnType();
  const auto *Own = Method->getParent();
  const bool bItself =
      (ResultType->isReferenceType() || ResultType->isPointerType()) &&
      ResultType->getPointeeType()->getAsCXXRecordDecl() &&
      ResultType->getPointeeType()->getAsCXXRecordDecl()->getCanonicalDecl() ==
          Own->getCanonicalDecl();
  CValue Result;
  if (Method->isCopyAssignmentOperator() ||
      Method->isMoveAssignmentOperator()) {
    // Copies the targets.
    if (Arguments.size() < 2 || !copyCells(S, Object, Arguments[1]))
      store(S, Object, load(S, Arguments.size() < 2 ? CValue() : Arguments[1]));
    Result = Object;
  } else if (isa<CXXDestructorDecl>(Method)) {
    return true;
  } else if (Method->getOverloadedOperator() == OO_PlusPlus ||
             Method->getOverloadedOperator() == OO_MinusMinus ||
             Method->getOverloadedOperator() == OO_PlusEqual ||
             Method->getOverloadedOperator() == OO_MinusEqual ||
             (Method->getIdentifier() && (Method->getName() == "f_Next" ||
                                          Method->getName() == "f_Prev"))) {
    // Within the same owner, or null: the targets it had, or null.
    CValue Moved = load(S, Object);
    // A postfix one gives the handle as it was.
    if (!bItself)
      Result = Moved;
    Moved.add(CTarget::make(ETarget::Null, 0, false));
    // A step of a Stale handle is Stale (§1.C.1 "Stale").
    Moved.bStale = derivedStale({&Moved});
    store(S, Object, Moved);
    if (bItself)
      Result = Object;
  } else if (bItself) {
    Result = Object;
  } else {
    // A const member or a conversion: what the handle points to, never the
    // handle.
    Result = load(S, Object);
    if (!(ResultType->isReferenceType() || ResultType->isAnyPointerType()))
      Result.add(unknownTarget(CurrentSite));
    // (Of a class related to a listed container, an access: the entry of
    // what it points to, D3; no part of what it points to as an object.)
    else if (IR.bListFacts && relatedAccess(Callee, Instruction, Context)) {
      CValue Entries;
      Entries.bStale = Result.bStale;
      for (const CTarget Target : Result.Targets)
        Entries.add(Target.kind() == ETarget::Place
                        ? CTarget::make(ETarget::Place,
                                        entryOfPlace(Target.id()),
                                        Target.mut())
                        : Target);
      Result = std::move(Entries);
    }
  }
  if (Into)
    store(S, *Into, Result);
  else
    setRegister(S, Instruction.Result, std::move(Result));
  return true;
}

bool CFlowSolver::CImpl::pointerTest(unsigned Register, bool bTrue,
                                     unsigned &Pointer,
                                     bool &bNonNull) const {
  const auto It = Definitions.find(Register);
  if (It == Definitions.end())
    return false;
  const CInstruction &Defined =
      IR.Blocks[It->second.first].Instructions[It->second.second];
  if (Defined.Op != EOp::Compute)
    return false;
  switch (static_cast<ECompute>(Defined.Kind)) {
  case ECompute::Other:
    return false;
  case ECompute::Truth:
    if (Defined.Operands.size() != 1 ||
        Defined.Operands[0].Kind != EOperand::Register)
      return false;
    Pointer = Defined.Operands[0].Id;
    bNonNull = bTrue;
    return true;
  case ECompute::Not:
    if (Defined.Operands.size() != 1 ||
        Defined.Operands[0].Kind != EOperand::Register)
      return false;
    return pointerTest(Defined.Operands[0].Id, !bTrue, Pointer, bNonNull);
  case ECompute::Equal:
  case ECompute::NotEqual: {
    if (Defined.Operands.size() != 2)
      return false;
    const COperand &Left = Defined.Operands[0];
    const COperand &Right = Defined.Operands[1];
    const COperand *Tested = nullptr;
    if (Left.Kind == EOperand::Null && Right.Kind == EOperand::Register)
      Tested = &Right;
    else if (Right.Kind == EOperand::Null && Left.Kind == EOperand::Register)
      Tested = &Left;
    if (!Tested)
      return false;
    Pointer = Tested->Id;
    bNonNull = static_cast<ECompute>(Defined.Kind) == ECompute::Equal ? !bTrue
                                                                      : bTrue;
    return true;
  }
  }
  return false;
}

bool CFlowSolver::CImpl::refine(CState &S, unsigned Block, bool bTrue) {
  // A pointer compared with null, the one refinement: on the way it isn't
  // null, not `null`; on the way it is, `null`; a way that can't be taken
  // isn't. The null way is ruled out only for a value whose targets include
  // none of `null`, `unknown`, `uninit` and `Held` (CONTRACTS.md §1.C.1).
  const CBlock &Made = IR.Blocks[Block];
  if (Made.Condition.Kind != EOperand::Register)
    return true;
  unsigned Pointer = 0;
  bool bNonNull = false;
  if (!pointerTest(Made.Condition.Id, bTrue, Pointer, bNonNull))
    return true;
  const auto It = S.Registers.find(Pointer);
  if (It == S.Registers.end() || It->second.Targets.empty())
    return true;
  const CValue Before = It->second;
  CValue After = Before;
  After.Targets.clear();
  bool bMayBeNull = false;
  for (const CTarget Target : Before.Targets) {
    const ETarget Kind = Target.kind();
    bMayBeNull |=
        Kind == ETarget::Null || Kind == ETarget::Unknown ||
        Kind == ETarget::Uninit ||
        (Kind == ETarget::Place && !Places[Target.id()].Place.Path.empty() &&
         (Places[Target.id()].Place.Path.back().Kind == EStep::Deref ||
          (Places[Target.id()].bEndsInAny &&
           Places[Target.id()].bThroughMemory)));
    if (bNonNull && Kind != ETarget::Null)
      After.add(Target);
  }
  if (!bNonNull) {
    if (!bMayBeNull)
      return false;
    After.add(CTarget::make(ETarget::Null, 0, false));
  } else if (After.Targets.empty())
    return false;
  // The EXACT cell it was loaded from, when it still holds it.
  if (const auto Def = Definitions.find(Pointer); Def != Definitions.end()) {
    const CInstruction &Loaded =
        IR.Blocks[Def->second.first].Instructions[Def->second.second];
    if (Loaded.Op == EOp::Load) {
      const CValue From = valueOf(S, Loaded.Target);
      if (From.Targets.size() == 1 &&
          From.Targets[0].kind() == ETarget::Place &&
          isExactCell(From.Targets[0].id()) &&
          cellsOf(From.Targets[0].id()).bExact) {
        const unsigned Cell = cellsOf(From.Targets[0].id()).Cells[0];
        CValue Held = cellValue(S, Cell);
        Held.bStale = Before.bStale;
        if (Held == Before)
          S.Cells[Cell] = After;
      }
    }
  }
  S.Registers[Pointer] = std::move(After);
  return true;
}

/// Of a closure class \p Closure, the reference member of its capture by
/// reference that the closure's root names `Captured` with the anchor
/// \p Anchor (the captured variable, or an enclosing closure's copy of it,
/// referredByCapture); null of anything else.
static const FieldDecl *captureMemberOf(const CXXRecordDecl *Closure,
                                        const Decl *Anchor) {
  if (!Closure || !Closure->isLambda())
    return nullptr;
  llvm::DenseMap<const ValueDecl *, FieldDecl *> Fields;
  FieldDecl *ThisField = nullptr;
  Closure->getCaptureFields(Fields, ThisField);
  for (const LambdaCapture &Capture : Closure->captures())
    if (Capture.capturesVariable() && Capture.getCaptureKind() == LCK_ByRef &&
        static_cast<const Decl *>(
            referredByCapture(Closure, Capture.getCapturedVar())) ==
            static_cast<const Decl *>(Anchor))
      if (const FieldDecl *Member = Fields.lookup(Capture.getCapturedVar());
          Member && Member->getType()->isReferenceType())
        return Member;
  return nullptr;
}

/// Of a callee's body lowered as a closure's own root (D2), the closure's
/// class; null of any other.
static const CXXRecordDecl *closureOf(const CFunctionIR &Body) {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Body.Owner);
  return Body.Kind == ERootKind::Lambda && Method ? Method->getParent()
                                                   : nullptr;
}

CValue CFlowSolver::CImpl::translated(
    CState &S, const CImpl &Other, const CValue &Object,
    const CValue &ResultObject, unsigned Context, const CValue &Value,
    const llvm::DenseMap<const Decl *, CValue> *Parameters,
    const CXXRecordDecl *Closure) {
  // What another root's value \p Value (of its places, at its entry) is in
  // this state: its `this` the object \p Object, its return slot
  // \p ResultObject, what it held where it dereferences what it holds here
  // (a default's result, SOLVER.md §6; a getter's, its summary). Of a
  // closure's call operator (\p Closure, D2): what it captured by reference,
  // what the reference member of the closure object \p Object holds.
  llvm::DenseMap<unsigned, CValue> Translated;
  // The places of the default's place Id in this state.
  std::function<CValue(unsigned)> placeOf = [&](unsigned Id) -> CValue {
    if (const auto It = Translated.find(Id); It != Translated.end())
      return It->second;
    // (Past the budget: nothing more is made.)
    if (bOverBudget)
      return CValue();
    const CSolverPlace &Place = Other.Places[Id];
    CValue Result;
    if (Place.Parent < 0) {
      CPlace Root = Place.Place;
      switch (Root.Root) {
      case ERoot::ReturnSlot:
        Result = ResultObject;
        break;
      case ERoot::This:
        Result = Object;
        break;
      case ERoot::Temporary:
      case ERoot::Heap:
      case ERoot::Exception:
        Root.Context = Context;
        Result.add(placeTarget(intern(Root)));
        break;
      // (Of a callee's summary: what a reference parameter refers to, the
      // argument given for it.)
      case ERoot::ParamReferent:
        if (Parameters)
          if (const auto It = Parameters->find(
                  Root.anchorDecl());
              It != Parameters->end()) {
            Result = It->second;
            break;
          }
        Result.add(placeTarget(intern(Root)));
        break;
      // (Of a closure's call operator, D2: what the closure object's
      // reference member of the capture holds, the captured object in the
      // caller's frame.)
      case ERoot::Captured:
        if (const FieldDecl *Member = captureMemberOf(Closure, Root.anchorDecl());
            Member && !Object.Targets.empty()) {
          llvm::SmallVector<CTarget, 8> Held;
          for (const CTarget Target : Object.Targets) {
            if (bOverBudget)
              return CValue();
            if (Target.kind() != ETarget::Place) {
              Held.push_back(unknownTarget(CurrentSite));
              continue;
            }
            bool bStale = false;
            const CValue Loaded = loadPlace(
                S, stepPlace(Target.id(), {EStep::Field, Member, -1}), bStale);
            spend(Loaded.Targets.size());
            for (const CTarget Each : Loaded.Targets)
              if (Each.kind() != ETarget::Null)
                Held.push_back(Each);
          }
          Result.addAll(Held);
          break;
        }
        Result.add(placeTarget(intern(Root)));
        break;
      case ERoot::Local:
      case ERoot::Global:
      case ERoot::ThreadLocal:
      case ERoot::StaticLiteral:
      case ERoot::Synthetic:
      case ERoot::MakerObject:
        Result.add(placeTarget(intern(Root)));
        break;
      }
    } else if (const CSolverPlace &Up = Other.Places[Place.Parent];
               Parameters && Up.Parent < 0 &&
               Up.Place.Root == ERoot::Local &&
               Place.Place.Path.back().Kind == EStep::Deref &&
               Parameters->contains(Up.Place.anchorDecl())) {
      // (What a by-value parameter points to as the callee starts: what the
      // argument given for it points to.)
      Result = Parameters->find(Up.Place.anchorDecl())
                   ->second;
    } else {
      const CValue Parent = placeOf(Place.Parent);
      const CStep Step = Place.Place.Path.back();
      // (Gathered and added at once: a value of many targets.)
      // (The budget's work: each target gathered; past it, nothing more.)
      llvm::SmallVector<CTarget, 8> More;
      for (const CTarget Target : Parent.Targets) {
        if (bOverBudget)
          return CValue();
        if (Target.kind() != ETarget::Place) {
          More.push_back(Target);
          continue;
        }
        if (Step.Kind == EStep::Deref ||
            (Step.Kind == EStep::Any && Step.Index > 0)) {
          // What it held on the default's entry: what it holds here.
          bool bStale = false;
          const CValue Held = loadPlace(S, Target.id(), bStale);
          spend(Held.Targets.size());
          for (const CTarget Each : Held.Targets)
            if (Each.kind() != ETarget::Null)
              More.push_back(Each.withMut(Each.mut() && Target.mut()));
        } else {
          spend(1);
          const unsigned Made = stepPlace(Target.id(), Step);
          More.push_back(placeTarget(Made).withMut(Target.mut() && mutOf(Made)));
        }
      }
      Result.addAll(More);
    }
    Translated[Id] = Result;
    return Result;
  };
  auto valueIn = [&](const CValue &Value) {
    llvm::SmallVector<CTarget, 8> More;
    for (const CTarget Target : Value.Targets) {
      switch (Target.kind()) {
      case ETarget::Place: {
        if (bOverBudget)
          return CValue();
        const CValue Of = placeOf(Target.id());
        spend(Of.Targets.size());
        for (const CTarget Each : Of.Targets)
          More.push_back(Each.withMut(Each.mut() && Target.mut()));
        break;
      }
      case ETarget::Null:
      case ETarget::Uninit:
        More.push_back(Target);
        break;
      case ETarget::Function:
        More.push_back(CTarget::make(ETarget::Function,
                                     functionId(Other.Functions[Target.id()]),
                                     Target.mut()));
        break;
      case ETarget::Unknown:
        More.push_back(unknownTarget(CurrentSite).withMut(Target.mut()));
        break;
      }
    }
    CValue Result;
    Result.addAll(More);
    return Result;
  };
  return valueIn(Value);
}

/// Whether \p Object and \p Given are both classes, neither the other nor
/// derived from it.
static bool unrelatedClasses(QualType Object, QualType Given) {
  if (Object.isNull() || Given.isNull())
    return false;
  const auto *Of = Object.getNonReferenceType()->getAsCXXRecordDecl();
  const auto *To = Given.getNonReferenceType()->getAsCXXRecordDecl();
  if (!Of || !To || !Of->hasDefinition() || !To->hasDefinition())
    return false;
  return Of->getCanonicalDecl() != To->getCanonicalDecl() &&
         !Of->isDerivedFrom(To) && !To->isDerivedFrom(Of);
}

bool CFlowSolver::CImpl::calleeSummary(CState &S, const FunctionDecl *Callee,
                                      llvm::ArrayRef<CValue> Arguments,
                                      unsigned Context, CValue &Result) {
  // A function whose solved body (CDefaultSolutions::solutionOfCallee, with
  // the phase rows' lists) returns only places of its own object, of what its
  // reference parameters refer to, or of what its by-value parameters point
  // to as it starts: those places of the object it is called on and of the
  // arguments it is given, as they are held here. Only in a root lowered
  // with the lists (the phase rows').
  if (!Callee || !IR.bListFacts)
    return false;
  const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
  const unsigned Shift =
      Method && Method->isImplicitObjectMemberFunction() ? 1 : 0;
  // (Of a reference or a pointer, of any type.)
  const QualType Returns = Callee->getReturnType();
  if (Arguments.size() < Shift + Callee->getNumParams() ||
      !(Returns->isReferenceType() || Returns->isPointerType()) ||
      !summarizedAt(S, Callee, Arguments))
    return false;
  bool bOpen = false, bCalleeOverBudget = false;
  const CFlowSolver *Solved =
      Defaults.solutionOfCallee(Callee, bOpen, bCalleeOverBudget);
  if (bCalleeOverBudget) {
    overBudget(CSolverStats::EBudget::Callee);
    return false;
  }
  // (A call of a callee whose summary is being made: the summary so far,
  // from the empty result: the least fixed point.)
  if (bOpen && (!Solved || !Solved->Impl->Exit.bReached)) {
    llvm::SmallVector<const CValue *, 4> Given;
    for (const CValue &Argument : Arguments)
      Given.push_back(&Argument);
    Result.bStale = derivedStale(Given);
    return true;
  }
  if (!Solved || !Solved->Impl->Exit.bReached)
    return false;
  const CImpl &Body = *Solved->Impl;
  // The arguments by the parameters of the body's own declaration (its
  // definition's).
  const auto *Owner = dyn_cast_or_null<FunctionDecl>(Body.IR.Owner);
  if (!Owner || Owner->getNumParams() != Callee->getNumParams())
    return false;
  llvm::DenseMap<const Decl *, CValue> Parameters;
  for (unsigned i = 0; i < Owner->getNumParams(); ++i)
    Parameters[Owner->getParamDecl(i)] = Arguments[Shift + i];
  const CXXRecordDecl *const Closure = closureOf(Body.IR);
  bool bPlace = false;
  for (const CTarget Target : Body.Returned.Targets) {
    if (Target.kind() == ETarget::Null)
      continue;
    if (Target.kind() != ETarget::Place)
      return false;
    int Id = static_cast<int>(Target.id());
    int Below = -1;
    while (Body.Places[Id].Parent >= 0) {
      Below = Id;
      Id = Body.Places[Id].Parent;
    }
    const CPlace &Root = Body.Places[Id].Place;
    const bool bParameter =
        Parameters.contains(Root.anchorDecl());
    // (Of a closure's call operator, D2: also what it captured by reference,
    // through the closure object it is called on.)
    if (!((Root.Root == ERoot::This && Shift) ||
          (Root.Root == ERoot::ParamReferent && bParameter) ||
          (Root.Root == ERoot::Local && bParameter && Below >= 0 &&
           Body.Places[Below].Place.Path.back().Kind == EStep::Deref) ||
          (Root.Root == ERoot::Captured && Shift &&
           captureMemberOf(Closure, Root.anchorDecl()))))
      return false;
    bPlace = true;
  }
  if (!bPlace && !bOpen)
    return false;
  const CValue Translated =
      translated(S, Body, Shift ? Arguments[0] : CValue(), CValue(), Context,
                 Body.Returned, &Parameters, Closure);
  // Through a reference or pointer to const, a view that can't change what it
  // shows.
  const QualType ResultType = Callee->getReturnType();
  const bool bConst =
      (ResultType->isReferenceType() || ResultType->isAnyPointerType()) &&
      ResultType->getPointeeType().isConstQualified();
  for (const CTarget Target : Translated.Targets)
    Result.add(bConst ? Target.withMut(false) : Target);
  llvm::SmallVector<const CValue *, 4> Given;
  for (const CValue &Argument : Arguments)
    Given.push_back(&Argument);
  Result.bStale = derivedStale(Given);
  return true;
}

bool CFlowSolver::CImpl::calleeConversions(
    CState &S, const FunctionDecl *Callee, llvm::ArrayRef<CValue> Arguments,
    unsigned Context, bool bChangeable,
    llvm::SmallVectorImpl<std::pair<unsigned, CValue>> &Out) {
  if (!Callee || !IR.bListFacts)
    return false;
  const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
  const unsigned Shift =
      Method && Method->isImplicitObjectMemberFunction() ? 1 : 0;
  if (Arguments.size() < Shift + Callee->getNumParams() ||
      !summarizedAt(S, Callee, Arguments))
    return false;
  bool bOpen = false, bCalleeOverBudget = false;
  const CFlowSolver *Solved =
      Defaults.solutionOfCallee(Callee, bOpen, bCalleeOverBudget);
  if (bCalleeOverBudget) {
    overBudget(CSolverStats::EBudget::Callee);
    return false;
  }
  if (!Solved)
    return false;
  const CImpl &Body = *Solved->Impl;
  const CValue &Of = bChangeable ? Body.ConvertedChangeable : Body.Converted;
  const auto *Owner = dyn_cast_or_null<FunctionDecl>(Body.IR.Owner);
  if (Of.Targets.empty() || !Owner ||
      Owner->getNumParams() != Callee->getNumParams())
    return false;
  llvm::DenseMap<const Decl *, CValue> Parameters;
  for (unsigned i = 0; i < Owner->getNumParams(); ++i)
    Parameters[Owner->getParamDecl(i)] = Arguments[Shift + i];
  // Of each parameter, the places of what it refers to (`ParamReferent`) or
  // points to as it starts (`Local(p).Deref`) among them, as calleeSummary
  // reads a result's; of its object, the body's own root judges them.
  for (unsigned i = 0; i < Owner->getNumParams(); ++i) {
    const Decl *const Parameter = Owner->getParamDecl(i);
    CValue Group;
    for (const CTarget Target : Of.Targets) {
      if (Target.kind() != ETarget::Place)
        continue;
      int Id = static_cast<int>(Target.id());
      int Below = -1;
      while (Body.Places[Id].Parent >= 0) {
        Below = Id;
        Id = Body.Places[Id].Parent;
      }
      const CPlace &Root = Body.Places[Id].Place;
      if (Root.anchorDecl() != Parameter)
        continue;
      if (Root.Root == ERoot::ParamReferent ||
          (Root.Root == ERoot::Local && Below >= 0 &&
           Body.Places[Below].Place.Path.back().Kind == EStep::Deref))
        Group.add(Target);
    }
    if (Group.Targets.empty())
      continue;
    Out.push_back({Shift + i, translated(S, Body,
                                          Shift ? Arguments[0] : CValue(),
                                          CValue(), Context, Group,
                                          &Parameters, closureOf(Body.IR))});
  }
  return !Out.empty();
}

void CFlowSolver::CImpl::calleeStores(CState &S, const FunctionDecl *Callee,
                                      llvm::ArrayRef<CValue> Arguments,
                                      unsigned Context, const CValue *Made) {
  if (!Callee || !IR.bListFacts)
    return;
  const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
  // (A construction's arguments are its parameters' only: the object it
  // makes is \p Made.)
  const unsigned Shift =
      !Made && Method && Method->isImplicitObjectMemberFunction() ? 1 : 0;
  if (Arguments.size() < Shift + Callee->getNumParams() ||
      !summarizedAt(S, Callee, Arguments))
    return;
  bool bOpen = false, bCalleeOverBudget = false;
  const CFlowSolver *Solved =
      Defaults.solutionOfCallee(Callee, bOpen, bCalleeOverBudget);
  if (bCalleeOverBudget) {
    overBudget(CSolverStats::EBudget::Callee);
    return;
  }
  if (!Solved)
    return;
  const CImpl &Body = *Solved->Impl;
  const auto *Owner = dyn_cast_or_null<FunctionDecl>(Body.IR.Owner);
  if (Body.ParameterStores.empty() || !Owner ||
      Owner->getNumParams() != Callee->getNumParams())
    return;
  llvm::DenseMap<const Decl *, CValue> Parameters;
  for (unsigned i = 0; i < Owner->getNumParams(); ++i)
    Parameters[Owner->getParamDecl(i)] = Arguments[Shift + i];
  const CValue Object = Made ? *Made : Shift ? Arguments[0] : CValue();
  const bool bMakes = Made || (Shift && (Method->isCopyAssignmentOperator() ||
                                         Method->isMoveAssignmentOperator()));
  // What the body stores into each place of what it is given, as of the
  // arguments given here, joined into those places (may-write: the body
  // stores on some path), of the type stored (what a destination that
  // can't be told reaches).
  for (const auto &[Id, Value] : Body.ParameterStores) {
    if (bOverBudget)
      return;
    CValue Place;
    Place.add(Body.placeTarget(Id));
    CValue Into = translated(S, Body, Object, CValue(), Context, Place,
                             &Parameters, closureOf(Body.IR));
    // (Of a closure's by-reference capture, its out-parameter: the places
    // the closure object's reference member was bound to; a reference is
    // never bound again, so what can't be told of it (the object's memory
    // joined after its address was given) is no destination.)
    if (Body.capturedOutOf(Id))
      llvm::erase_if(Into.Targets, [](const CTarget Target) {
        return Target.kind() != ETarget::Place;
      });
    const CValue Stored = translated(S, Body, Object, CValue(), Context, Value,
                                     &Parameters, closureOf(Body.IR));
    const QualType Type = Body.Places[Id].Type;
    // (Into a frame object that is no cell a constructor or an assignment
    // makes, a view of a place the phase rows follow: lost to the solver; the
    // root is refused for the phase rule. What other functions store through
    // their parameters, a swap's temporary, is judged by their own rows.)
    if (!bReplaying && bMakes)
      for (const CTarget Target : Into.Targets) {
        if (Target.kind() != ETarget::Place || inCell(Target.id()))
          continue;
        const CPlace &Root = Places[Places[Target.id()].Root].Place;
        if (Root.Root != ERoot::Local && Root.Root != ERoot::Temporary)
          continue;
        // (Outside the cell invariant by its shape: a union member, a virtual
        // or repeated base, an anonymous member; or of a cell shape too large
        // or nested too deep for the cells (NY18, the coordinator's decision).)
        if (const QualType Object = Places[Places[Target.id()].Root].Type;
            isConstructedCellShape(Object) && !tooLargeForCells(Object))
          continue;
        // (Into a listed collection's own representation, a collection moved
        // or copied into the object: the collection itself, no view kept.)
        if (inListedCollection(Target.id()))
          continue;
        if (llvm::any_of(Stored.Targets, [&](const CTarget Each) {
              return Each.kind() == ETarget::Place &&
                     viewStoredUncelled(Each.id());
            })) {
          ++Stats.PhaseUncelled;
          if (Stats.PhaseUncelledAt.size() < 16) {
            const QualType Object = Places[Places[Target.id()].Root].Type;
            Stats.PhaseUncelledAt.push_back(siteLocation(CurrentSite));
            Stats.PhaseUncelledTooLarge.push_back(
                isConstructedCellShape(Object) && tooLargeForCells(Object));
          }
          break;
        }
      }
    bJoining = true;
    store(S, Into, Stored,
          Type.isNull() ? QualType() : Type.getNonReferenceType());
    bJoining = false;
  }
}

bool CFlowSolver::CImpl::summarizedAt(CState &S, const FunctionDecl *Callee,
                                      llvm::ArrayRef<CValue> Arguments) {
  if (const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
      Method && Defaults.followedClass(Method->getParent()))
    return true;
  // The places of each depth, each once; the next depth what they hold (as
  // a load reads it, without its accounting: a read of no value is the
  // load's to count; an open cell's loader is registered, so that the call
  // is transferred again when what it holds grows).
  llvm::SmallVector<unsigned, 16> Pending;
  llvm::DenseSet<unsigned> Seen;
  auto Add = [&](const CValue &Value) {
    for (const CTarget Target : Value.Targets)
      if (Target.kind() == ETarget::Place && Seen.insert(Target.id()).second)
        Pending.push_back(Target.id());
  };
  for (const CValue &Argument : Arguments)
    Add(Argument);
  while (!Pending.empty()) {
    const unsigned Id = Pending.pop_back_val();
    if (Defaults.followedPlace(Places[Id].Place, Places[Id].Type))
      return true;
    // (In a callee's body solved for its summary, what a parameter refers or
    // points to is a caller's place: any may be followed.)
    // (So is what a closure's call operator captured by reference, its
    // maker's: capturedOutOf.)
    if (IR.bCalleeBody)
      if (const CPlace &Root = Places[Places[Id].Root].Place;
          ((Root.Root == ERoot::ParamReferent || Root.Root == ERoot::Local) &&
           isa_and_nonnull<ParmVarDecl>(Root.anchorDecl())) ||
          capturedOutOf(Id))
        return true;
    if (!inCell(Id)) {
      Add(memoryValue(Id));
      continue;
    }
    const int Object = Places[Id].Object;
    for (const unsigned Cell : cellsOf(Id).Cells) {
      if (isExactObject(Object)) {
        Add(cellValue(S, Cell));
        continue;
      }
      Add(openContents(Cell));
      if (!bReplaying && Work) {
        auto &Loaders = OpenLoaders[Cell];
        if (!llvm::is_contained(Loaders, ChainStart))
          Loaders.push_back(ChainStart);
      }
    }
  }
  return false;
}

void CFlowSolver::CImpl::applyDefault(CState &S,
                                      const CInstruction &Instruction) {
  // The default's root applied at its use (SOLVER.md §6): its result (of a
  // default member initializer, what it stores into the object), with what
  // its entry state held replaced by what this state holds there. A default
  // can't name the use's cells; what it does to the object it initializes
  // is, when that object is a cell-kind frame object, taken by the pass
  // (OPEN) unless the initializer is plain and lowered as a store.
  const CFlowSolver *Solved = Defaults.solutionOf(Instruction.Key);
  if (!Solved)
    Solved =
        Defaults.solutionOfDefault(Instruction.Declaration, Instruction.Key);
  const CValue Object = Instruction.Operands.empty()
                            ? CValue()
                            : valueOf(S, Instruction.Operands[0]);
  const CValue ResultObject = valueOf(S, Instruction.Target);
  CValue Unknown;
  Unknown.add(unknownTarget(CurrentSite));
  if (!Solved || !Solved->Impl->Exit.bReached) {
    if (!bReplaying && !Solved) {
      ++Stats.DefaultsUnsolved;
      if (Stats.DefaultsUnsolvedAt.size() < 16)
        Stats.DefaultsUnsolvedAt.push_back(siteLocation(CurrentSite));
    }
    if (!ResultObject.Targets.empty())
      store(S, ResultObject, Unknown);
    setRegister(S, Instruction.Result, Unknown);
    return;
  }
  const CImpl &Default = *Solved->Impl;
  // A default member initializer gives what it stores into the object; a
  // default argument what it returns.
  CValue Result = translated(
      S, Default, Object, ResultObject, Instruction.Context,
      IR.Kind == ERootKind::DefaultInitializer ||
              Default.IR.Kind == ERootKind::DefaultInitializer
          ? Default.StoredToThis
          : Default.Returned);
  if (!ResultObject.Targets.empty())
    store(S, ResultObject, Result);
  // The object of a default member initializer that isn't plain (taken,
  // OPEN): its member gets the value, joined.
  if (!Object.Targets.empty())
    if (const auto *Field =
            dyn_cast_or_null<FieldDecl>(Instruction.Declaration))
      for (const CTarget Target : Object.Targets)
        if (Target.kind() == ETarget::Place)
          storePlace(S, Object,
                     stepPlace(Target.id(), {EStep::Field, Field, -1}), Result);
  setRegister(S, Instruction.Result, std::move(Result));
}

void CFlowSolver::CImpl::transfer(CState &S, unsigned Block, unsigned Index) {
  const CInstruction &Instruction = IR.Blocks[Block].Instructions[Index];
  CurrentSite = FirstSite[Block] + Index;
  bFilling = Instruction.Context < IR.Contexts.size() &&
             IR.Contexts[Instruction.Context].Kind == EContext::Filler;
  switch (Instruction.Op) {
  case EOp::Field:
  case EOp::Base:
  case EOp::Element: {
    const CValue Base = valueOf(S, Instruction.Target);
    CValue Result;
    Result.bStale = derivedStale({&Base});
    CStep Step{EStep::Field, Instruction.Declaration, Instruction.Index};
    if (Instruction.Op == EOp::Base)
      Step.Kind = EStep::Base;
    else if (Instruction.Op == EOp::Element)
      Step.Kind = EStep::Element;
    for (const CTarget Target : Base.Targets) {
      if (Target.kind() != ETarget::Place) {
        Result.add(Target);
        // (With the lists: a member the phase rows follow, or one holding
        // such members, of an object that can't be told at all (no place
        // among what it may be), `fg_Some()->m_Items` of a function without
        // a body here: that member of SOME object,
        // never the own one; the object a place of its own, rooted at the
        // step as an object made there (else what is done to
        // it names no member the rows can judge, where the definition makes
        // each named use of an annotated member one).)
        if (Target.kind() == ETarget::Unknown && IR.bListFacts &&
            Step.Kind == EStep::Field &&
            llvm::none_of(Base.Targets, [](const CTarget &Each) {
              return Each.kind() == ETarget::Place;
            }))
          if (const auto *Field =
                  dyn_cast_or_null<FieldDecl>(Instruction.Declaration)) {
            CPlace Last;
            Last.Path.push_back(Step);
            if (const auto *Class = dyn_cast<CXXRecordDecl>(Field->getParent());
                Class && Defaults.followedPlace(Last, Field->getType())) {
              CPlace Object;
              Object.Root = ERoot::Heap;
              Object.setAnchor(Instruction.Source);
              Object.Context = Instruction.Context;
              Object.Type = Context.getCanonicalTagType(Class);
              Result.add(placeTarget(stepPlace(intern(Object), Step))
                             .withMut(Target.mut() || Field->isMutable()));
            }
          }
        continue;
      }
      const unsigned Made = stepPlace(Target.id(), Step);
      const auto *Field = dyn_cast_or_null<FieldDecl>(Instruction.Declaration);
      const bool bMut = (Target.mut() || (Field && Field->isMutable())) &&
                        mutOf(Made);
      Result.add(placeTarget(Made).withMut(bMut));
    }
    setRegister(S, Instruction.Result, std::move(Result));
    break;
  }
  case EOp::Deref:
  case EOp::Addr:
  case EOp::Move:
    // A pointer's targets are the places it designates, and the other way.
    setRegister(S, Instruction.Result,
                valueOf(S, Instruction.Op == EOp::Move
                               ? (Instruction.Operands.empty()
                                      ? COperand()
                                      : Instruction.Operands[0])
                               : Instruction.Target));
    break;
  case EOp::Load: {
    llvm::SmallVector<const Decl *, 2> Named;
    llvm::DenseSet<unsigned> Seen;
    namedDeclarations(Instruction.Target, Named, Seen);
    setRegister(S, Instruction.Result,
                load(S, valueOf(S, Instruction.Target), Named));
    break;
  }
  case EOp::Store: {
    if (Instruction.Operands.empty())
      break;
    const CValue Destination = valueOf(S, Instruction.Target);
    const COperand &Given = Instruction.Operands[0];
    CValue Value;
    if (Given.Kind == EOperand::Object) {
      CValue Source;
      Source.add(placeTarget(Given.Id));
      if (copyCells(S, Destination, Source))
        break;
      Value = load(S, Source);
    } else
      Value = valueOf(S, Given);
    // (NY18, the coordinator's decision: a view of a place
    // the phase rows follow stored into a frame object of a cell shape too
    // large or nested too deep for the cells: lost to the solver; the root is
    // refused for the phase rule, as of a constructor's store, below.)
    if (!bReplaying && IR.bListFacts)
      for (const CTarget Target : Destination.Targets) {
        if (Target.kind() != ETarget::Place || inCell(Target.id()))
          continue;
        const CSolverPlace &Root = Places[Places[Target.id()].Root];
        if ((Root.Place.Root != ERoot::Local &&
             Root.Place.Root != ERoot::Temporary) ||
            !isConstructedCellShape(Root.Type) ||
            !tooLargeForCells(Root.Type) || inListedCollection(Target.id()))
          continue;
        if (llvm::any_of(Value.Targets, [&](const CTarget Each) {
              return Each.kind() == ETarget::Place &&
                     viewStoredUncelled(Each.id());
            })) {
          ++Stats.PhaseUncelled;
          if (Stats.PhaseUncelledAt.size() < 16) {
            Stats.PhaseUncelledAt.push_back(siteLocation(CurrentSite));
            Stats.PhaseUncelledTooLarge.push_back(true);
          }
          break;
        }
      }
    bInitializing = static_cast<EStore>(Instruction.Kind) == EStore::Init;
    // A member of an object being initialized has its value from here.
    if (bInitializing)
      for (const CTarget Target : Destination.Targets)
        if (Target.kind() == ETarget::Place)
          markGiven(S, Target.id());
    // A default member initializer's value: what it stores into the object.
    if (bDefault && IR.Kind == ERootKind::DefaultInitializer && bReplaying)
      for (const CTarget Target : Destination.Targets)
        if (Target.kind() == ETarget::Place &&
            Places[Places[Target.id()].Root].Place.Root == ERoot::This)
          StoredToThis.join(Value);
    store(S, Destination, Value, Instruction.Type);
    bInitializing = false;
    break;
  }
  case EOp::Call: {
    llvm::SmallVector<CValue, 4> Arguments;
    for (const COperand &Operand : Instruction.Operands)
      Arguments.push_back(valueOf(S, Operand));
    const CValue ResultObject = valueOf(S, Instruction.Target);
    const CValue *Into = Instruction.Target ? &ResultObject : nullptr;
    if (!callNotNamed(static_cast<ECall>(Instruction.Kind))) {
      const auto *Callee =
          dyn_cast_or_null<FunctionDecl>(Instruction.Declaration);
      // A trivial assignment of a cell-kind object: a cell copy.
      if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
          Method && Method->isTrivial() &&
          (Method->isCopyAssignmentOperator() ||
           Method->isMoveAssignmentOperator()) &&
          Arguments.size() == 2) {
        // Into several places, or what can't be told: each joins what the
        // source holds. The result is the object.
        if (!copyCells(S, Arguments[0], Arguments[1]))
          store(S, Arguments[0], load(S, Arguments[1]));
        ownerValue(Instruction, ECallForm::Call, Arguments, Into);
        if (Into)
          store(S, *Into, Arguments[0]);
        else
          setRegister(S, Instruction.Result, Arguments[0]);
        break;
      }
      if (trustedCall(S, Callee, Arguments, Instruction, Into))
        break;
      call(S, Callee, ECallForm::Call, Arguments, Instruction, Into);
      break;
    }
    // Through a function value: each function it can be, joined; anything
    // else, a call that can't be told (CONTRACTS.md §1). A null callee is
    // no call.
    const CValue Callee = valueOf(S, Instruction.Callee);
    unsigned nFunctions = 0;
    bool bOther = false;
    for (const CTarget Target : Callee.Targets) {
      nFunctions += Target.kind() == ETarget::Function;
      bOther |=
          Target.kind() != ETarget::Function && Target.kind() != ETarget::Null;
    }
    if (bOther || !nFunctions) {
      call(S, nullptr, ECallForm::Call, Arguments, Instruction, Into);
      break;
    }
    CState Joined;
    for (const CTarget Target : Callee.Targets) {
      if (Target.kind() != ETarget::Function)
        continue;
      CState Each = S;
      call(Each, Functions[Target.id()], ECallForm::Call, Arguments,
           Instruction, Into);
      joinState(Joined, Each, nullptr);
    }
    S = std::move(Joined);
    break;
  }
  case EOp::Construct: {
    llvm::SmallVector<CValue, 4> Arguments;
    for (const COperand &Operand : Instruction.Operands)
      Arguments.push_back(valueOf(S, Operand));
    const CValue Made = valueOf(S, Instruction.Target);
    const auto *Constructor =
        dyn_cast_or_null<CXXConstructorDecl>(Instruction.Declaration);
    // A trivial default constructor sets nothing; a trivial copy or move,
    // or a trusted handle's own, is a cell copy.
    if (Constructor && Constructor->isTrivial() &&
        Constructor->isDefaultConstructor()) {
      ownerValue(Instruction, ECallForm::Construct, Arguments, &Made);
      break;
    }
    if (Constructor && Constructor->isCopyOrMoveConstructor() &&
        (Constructor->isTrivial() || isTrustedOperation(Constructor, Types)) &&
        Arguments.size() == 1) {
      if (!copyCells(S, Made, Arguments[0]))
        store(S, Made, load(S, Arguments[0]));
      ownerValue(Instruction, ECallForm::Construct, Arguments, &Made);
      break;
    }
    call(S,
         Constructor ? Constructor
                     : dyn_cast_or_null<FunctionDecl>(Instruction.Declaration),
         ECallForm::Construct, Arguments, Instruction, &Made);
    break;
  }
  case EOp::Ends:
    // The lifetimes of a set of objects end (LOWERING.md §5.11): an EXACT
    // cell holds `uninit` from then. A destructor changes nothing the
    // solver remembers: whatever it can reach is memory or OPEN
    // (CONTRACTS.md §1.C); it is an event for the rules.
    for (const CEnd &End : Instruction.Ends)
      end(S, valueOf(S, End.Object), false);
    break;
  case EOp::Pointer: {
    const CValue Given = Instruction.Operands.empty()
                             ? valueOf(S, Instruction.Target)
                             : valueOf(S, Instruction.Operands[0]);
    CValue Result;
    Result.bStale = derivedStale({&Given});
    const auto Kind = static_cast<EPointer>(Instruction.Kind);
    if (IR.bListFacts)
      switch (conversionOf(Instruction)) {
      case EConversion::None:
        break;
      case EConversion::Converted:
        Converted.join(Given);
        break;
      case EConversion::Changeable:
        ConvertedChangeable.join(Given);
        break;
      }
    for (const CTarget Target : Given.Targets) {
      switch (Kind) {
      case EPointer::Base:
        if (Target.kind() == ETarget::Place && Instruction.Declaration)
          Result.add(placeTarget(stepPlace(
                         Target.id(),
                         {EStep::Base, Instruction.Declaration, -1}))
                         .withMut(Target.mut()));
        else
          Result.add(Target);
        break;
      case EPointer::Derived:
      case EPointer::Dynamic: {
        unsigned Id = Target.id();
        if (Target.kind() == ETarget::Place &&
            !Places[Id].Place.Path.empty() &&
            Places[Id].Place.Path.back().Kind == EStep::Base)
          Result.add(placeTarget(Places[Id].Parent).withMut(Target.mut()));
        else
          Result.add(Target);
        break;
      }
      case EPointer::Bits:
        // (With the lists: bytes made a pointer to the class of the object
        // they point to again, `static_cast<CMap *>(pRaw)`, designate that
        // object again, changeably unless the pointer made is to const: the
        // bytes carried it as no view (below), the cast back is the object
        // again and what is done through it is judged where it is done.)
        if (IR.bListFacts && Target.kind() == ETarget::Place &&
            !Instruction.Type.isNull() &&
            Instruction.Type->getAsCXXRecordDecl() &&
            !Places[Target.id()].Type.isNull() &&
            Places[Target.id()].Type.getNonReferenceType()->getAsCXXRecordDecl() &&
            !unrelatedClasses(Places[Target.id()].Type, Instruction.Type)) {
          Result.add(Target.withMut(!Instruction.Type.isConstQualified()));
          break;
        }
        [[fallthrough]];
      case EPointer::ToInt:
        // An integer, or other bytes, carries the targets of the pointer it
        // was made from (CONTRACTS.md §1.C.1), but not as a view: a view
        // converted so leaves where it is converted (viewUses), and is not
        // followed through what is made from it (§2.5.0).
        Result.add(Target.withMut(false));
        break;
      case EPointer::FromInt:
      case EPointer::OrNull:
        Result.add(Target);
        break;
      case EPointer::Const:
        Result.add(Target.withMut(false));
        break;
      case EPointer::Unconst:
        // (With the lists: of a whole object of a class unrelated to the one
        // it gives, somewhere inside it, bUnconstInside.)
        if (Instruction.bUnconstInside && Target.kind() == ETarget::Place &&
            unrelatedClasses(Places[Target.id()].Type, Instruction.Type)) {
          Result.add(placeTarget(stepPlace(Target.id(), {EStep::Any, nullptr, 0}))
                         .withMut(true));
          break;
        }
        Result.add(Target.withMut(true));
        break;
      }
    }
    // A pointer made from an integer: its targets and what can't be told;
    // a `dynamic_cast` or a non-throwing allocation: its targets or null
    // (CONTRACTS.md §1.C.1).
    if (Kind == EPointer::FromInt)
      Result.add(unknownTarget(CurrentSite));
    if (Kind == EPointer::Dynamic || Kind == EPointer::OrNull)
      Result.add(CTarget::make(ETarget::Null, 0, false));
    setRegister(S, Instruction.Result, std::move(Result));
    break;
  }
  case EOp::PtrAdd: {
    const CValue Given = Instruction.Operands.empty()
                             ? CValue()
                             : valueOf(S, Instruction.Operands[0]);
    CValue Result;
    Result.bStale = derivedStale({&Given});
    for (const CTarget Target : Given.Targets) {
      if (Target.kind() != ETarget::Place) {
        Result.add(Target);
        continue;
      }
      // (With the lists: a step by a constant zero, `&mp_M + 0`, is the same
      // place. CInstruction::bZeroStep.)
      if (IR.bListFacts && Instruction.bZeroStep) {
        Result.add(Target);
        continue;
      }
      // Somewhere in the array the pointer is into, never the same
      // element: of an element, the element `*`; of anything else,
      // somewhere in or around the object (SOLVER.md §3).
      const unsigned Id = Target.id();
      const int Parent = Places[Id].Parent;
      // (With the lists: a constant offset past 0 into what a pointer points
      // to, `p[1]`, is that element of it, one place: of an element of a
      // known index, the element that far past it; of what a pointer points
      // to, its element of the offset. CInstruction::Offset.)
      if (IR.bListFacts && Instruction.bOffsetKnown && Instruction.Offset > 0 &&
          Instruction.Offset < (1 << 30) && !Places[Id].Place.Path.empty()) {
        const CStep &Last = Places[Id].Place.Path.back();
        if (Parent >= 0 && Last.Kind == EStep::Element && Last.Index >= 0 &&
            Last.Index < (1 << 30)) {
          Result.add(placeTarget(stepPlace(Parent,
                                           {EStep::Element, nullptr,
                                            Last.Index + static_cast<int>(
                                                             Instruction.Offset)}))
                         .withMut(Target.mut()));
          continue;
        }
        if (Last.Kind == EStep::Deref) {
          Result.add(placeTarget(stepPlace(Id, {EStep::Element, nullptr,
                                                static_cast<int>(
                                                    Instruction.Offset)}))
                         .withMut(Target.mut()));
          continue;
        }
      }
      // (An entry stepped is an entry.)
      if (Parent >= 0 && Places[Id].Place.Path.back().Kind == EStep::Element) {
        Result.add(placeTarget(
                       stepPlace(Parent,
                                 {EStep::Element, nullptr,
                                  Places[Id].Place.Path.back().Index ==
                                          EntryIndex
                                      ? EntryIndex
                                      : -1}))
                       .withMut(Target.mut()));
        continue;
      }
      Result.add(CTarget::make(ETarget::Place,
                               stepPlace(Id, {EStep::Any, nullptr, 2}),
                               Target.mut()));
    }
    setRegister(S, Instruction.Result, std::move(Result));
    break;
  }
  case EOp::Compute: {
    // A number; `uninit` when computed from a value that has none.
    CValue Result;
    for (const COperand &Operand : Instruction.Operands)
      if (llvm::any_of(valueOf(S, Operand).Targets, [](CTarget Target) {
            return Target.kind() == ETarget::Uninit;
          }))
        Result.add(CTarget::make(ETarget::Uninit, 0, false));
    setRegister(S, Instruction.Result, std::move(Result));
    break;
  }
  case EOp::MkClosure:
    // What it captures was stored into its fields.
    break;
  case EOp::Suspend:
    // Every value was made before the suspension; an EXACT cell keeps its
    // contents (nothing else can name it); an OPEN cell's loads are stale
    // from here.
    for (auto &[Cell, Value] : S.Cells)
      Value.bStale = true;
    for (auto &[Register, Value] : S.Registers)
      Value.bStale = true;
    S.bSuspended = true;
    break;
  case EOp::Ret:
  case EOp::RampRet:
    if (!Instruction.Operands.empty() && Instruction.Op == EOp::Ret &&
        bReplaying)
      Returned.join(valueOf(S, Instruction.Operands[0]));
    break;
  case EOp::Decl:
    if (Instruction.Target.Kind == EOperand::Place)
      markGiven(S, Instruction.Target.Id);
    break;
  case EOp::Coret:
  case EOp::Throw:
  case EOp::Param:
  case EOp::FormFn:
  case EOp::Point:
  case EOp::Unknown:
    // What `unknown` can do to what it is given is what an OPEN cell and
    // memory already allow; its result can't be told.
    if (Instruction.Op == EOp::Unknown) {
      CValue Result;
      Result.add(unknownTarget(CurrentSite));
      setRegister(S, Instruction.Result, std::move(Result));
    }
    break;
  case EOp::InitDone:
    if (Instruction.Target.Kind == EOperand::Place)
      markGiven(S, Instruction.Target.Id);
    break;
  case EOp::EndLife:
    end(S, valueOf(S, Instruction.Target), false);
    break;
  case EOp::Unwound:
    // On an exception's way, the frame places it leaves hold no object any
    // more; no destructor is applied (SOLVER.md §3).
    for (const COperand &Place : Instruction.Operands)
      end(S, valueOf(S, Place), false);
    break;
  case EOp::CatchParam:
    end(S, valueOf(S, Instruction.Target), true);
    break;
  case EOp::Default:
    applyDefault(S, Instruction);
    break;
  }
  // THE ASSERTION, on what the instruction made: its value (not a place
  // register, which names its places), what it stored.
  if (bReplaying) {
    if (Instruction.Result && Instruction.Result < IR.RegisterPlaces.size() &&
        !IR.RegisterPlaces[Instruction.Result] &&
        !Plan.Mentioning.contains(Instruction.Result))
      if (const auto It = S.Registers.find(Instruction.Result);
          It != S.Registers.end())
        checkExact(It->second);
    if (Instruction.Op == EOp::Store && !Instruction.Operands.empty() &&
        Instruction.Operands[0].Kind != EOperand::Object &&
        !(Instruction.Operands[0].Kind == EOperand::Register &&
          Plan.Mentioning.contains(Instruction.Operands[0].Id)))
      checkExact(valueOf(S, Instruction.Operands[0]));
  }
}

bool CFlowSolver::CImpl::joinState(CState &Into, const CState &From,
                                   const llvm::BitVector *Live) {
  if (!From.bReached)
    return false;
  if (!Into.bReached) {
    Into = From;
    // The registers not live there are dropped by remove_if: the map closes
    // the gap an erase leaves by moving a later entry into it, so erasing
    // while iterating skips entries and erases buckets that hold none (the
    // count wrapped below zero, and each insertion then doubled the table).
    if (Live)
      Into.Registers.remove_if([&](const auto &Entry) {
        return Entry.first >= Live->size() || !Live->test(Entry.first);
      });
    return true;
  }
  bool bChanged = false;
  // Cell by cell: a cell one side has no entry for holds its initial
  // content there.
  for (auto &[Cell, Value] : Into.Cells)
    if (!From.Cells.count(Cell))
      bChanged |= Value.join(initial(Cell));
  for (const auto &[Cell, Value] : From.Cells) {
    auto [It, bNew] = Into.Cells.try_emplace(Cell);
    if (bNew) {
      It->second = initial(Cell);
      It->second.join(Value);
      bChanged = true;
      continue;
    }
    bChanged |= It->second.join(Value);
  }
  for (const auto &[Register, Value] : From.Registers) {
    if (Live && (Register >= Live->size() || !Live->test(Register)))
      continue;
    auto [It, bNew] = Into.Registers.try_emplace(Register, Value);
    if (bNew) {
      bChanged = true;
      continue;
    }
    bChanged |= It->second.join(Value);
  }
  if (From.bSuspended && !Into.bSuspended) {
    Into.bSuspended = true;
    bChanged = true;
  }
  // Given its value on every path.
  llvm::SmallVector<unsigned, 4> Both;
  std::set_intersection(Into.Given.begin(), Into.Given.end(),
                        From.Given.begin(), From.Given.end(),
                        std::back_inserter(Both));
  if (Both.size() != Into.Given.size()) {
    Into.Given = std::move(Both);
    bChanged = true;
  }
  // The cap on what the joins made.
  if (bChanged) {
    for (auto &[Cell, Value] : Into.Cells)
      settle(Value);
    for (auto &[Register, Value] : Into.Registers)
      settle(Value, Register);
  }
  return bChanged;
}

/// Calls \p Fn with each register \p Instruction reads.
template <typename F>
static void forEachUse(const CInstruction &Instruction, F &&Fn) {
  if (Instruction.Target.Kind == EOperand::Register)
    Fn(Instruction.Target.Id);
  if (Instruction.Callee.Kind == EOperand::Register)
    Fn(Instruction.Callee.Id);
  for (const COperand &Operand : Instruction.Operands)
    if (Operand.Kind == EOperand::Register)
      Fn(Operand.Id);
  for (const CEnd &End : Instruction.Ends)
    if (End.Object.Kind == EOperand::Register)
      Fn(End.Object.Id);
}

void CFlowSolver::CImpl::prepare() {
  bConstructor = isa_and_nonnull<CXXConstructorDecl>(IR.Owner);
  bDefault = IR.Kind == ERootKind::DefaultArgument ||
             IR.Kind == ERootKind::DefaultInitializer;
  // A coroutine: a root that returns to its caller by `rampret`.
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Made : Block.Instructions)
      bCoroutine |= Made.Op == EOp::RampRet;
  // The pass, before solving (CONTRACTS.md §1.C.2).
  // (A solve with the lists, which only the phase rows and
  // DMibActorEntryCleared are verified on (CFlowEngine::rulesOf): a variable
  // bound into a closure's by-reference capture whose roots only read it
  // stays a cell. Every other rule's solve is without the lists: such a
  // variable isn't tracked, by the value rules' closed list.)
  Plan = planCells(
      IR, Context, Contracts, Types,
      IR.bListFacts ? std::function<bool(const CXXRecordDecl *,
                                         const VarDecl *)>(
                          [this](const CXXRecordDecl *Closure,
                                 const VarDecl *Variable) {
                            return !Defaults.closureWrites(Closure, Variable);
                          })
                    : nullptr);
  Stats.CellObjects += Plan.Objects.size();
  Stats.DeepObjects += Plan.DeepObjects;
  Stats.LargeObjects += Plan.LargeObjects;
  for (const auto &[UpTo, Count] : Plan.CellsUpTo)
    Stats.CellsUpTo[UpTo] += Count;
  if (Plan.MaxObjectCells > Stats.MaxObjectCells) {
    Stats.MaxObjectCells = Plan.MaxObjectCells;
    Stats.MaxObjectCellsAt = Plan.MaxObjectCellsAt;
  }
  for (const CCellObject &Object : Plan.Objects)
    Stats.OnlyByC3 += Object.bTaken && !Object.bAtInstruction &&
                      !Object.bAlsoByInstruction &&
                      llvm::StringRef(Object.Row).starts_with("27");
  for (const CCellObject &Object : Plan.Objects)
    if (Object.bTaken) {
      ++Stats.OpenObjects;
      ++Stats.TakenBy[Object.Row];
    }
  Stats.CoreturnArguments += Plan.CoreturnArguments;
  Stats.CoreturnExempt += Plan.CoreturnExempt;
  // A range-based `for`'s iterators (implicit variables `__begin…`,
  // `__end…`): how many, how many OPEN, by what.
  for (const CCellObject &Object : Plan.Objects) {
    if (Object.Place == ~0u || IR.Places[Object.Place].Root != ERoot::Local)
      continue;
    const auto *Variable = dyn_cast_or_null<VarDecl>(
        IR.Places[Object.Place].anchorDecl());
    if (!Variable || !Variable->isImplicit() || !Variable->getIdentifier() ||
        !(Variable->getName().starts_with("__begin") ||
          Variable->getName().starts_with("__end")))
      continue;
    ++Stats.RangeForObjects;
    if (!Object.bTaken)
      continue;
    ++Stats.RangeForOpen;
    std::string By = Object.Row;
    if (Object.bAtInstruction)
      if (const Decl *Taker =
              IR.Blocks[Object.Block].Instructions[Object.Index].Declaration)
        By += " | " + dumpName(Taker);
    ++Stats.RangeForOpenBy[By];
  }
  // The IR's places keep their ids; their prefixes are interned after them.
  Places.resize(IR.Places.size());
  for (unsigned Id = 0; Id < IR.Places.size(); ++Id) {
    Places[Id].Place = IR.Places[Id];
    PlaceIds.intern(keyOf(IR.Places[Id]), Id);
  }
  // Roots first, then by length, so that a parent is finished first.
  std::vector<unsigned> Order(IR.Places.size());
  for (unsigned Id = 0; Id < Order.size(); ++Id)
    Order[Id] = Id;
  llvm::stable_sort(Order, [&](unsigned Left, unsigned Right) {
    return IR.Places[Left].Path.size() < IR.Places[Right].Path.size();
  });
  for (const unsigned Id : Order)
    finish(Id);
  // (D1a) What the closure's makers gave its captures, as this solve's
  // values (never of a callee's body, never without the lists).
  if (Options.Seeds && IR.bListFacts && !IR.bCalleeBody &&
      IR.Kind == ERootKind::Lambda) {
    for (const auto &[Member, Seed] : Options.Seeds->ByCopy)
      SeedByCopy[Member] = seedValue(Seed);
    for (const auto &[Variable, Seed] : Options.Seeds->Designates)
      SeedDesignates[Variable] = seedValue(Seed);
    for (const auto &[Variable, Seed] : Options.Seeds->Holds)
      SeedHolds[Variable] = seedValue(Seed);
  }
  const unsigned nBlocks = IR.Blocks.size();
  FirstSite.resize(nBlocks);
  for (unsigned Block = 0; Block < nBlocks; ++Block) {
    FirstSite[Block] = Sites.size();
    for (unsigned Index = 0; Index < IR.Blocks[Block].Instructions.size();
         ++Index) {
      Sites.push_back({Block, Index});
      const CInstruction &Instruction = IR.Blocks[Block].Instructions[Index];
      if (Instruction.Result) {
        Definitions.try_emplace(Instruction.Result, Block, Index);
        AllDefinitions[Instruction.Result].push_back({Block, Index});
      }
    }
    // A block's terminator is a site too, after its instructions.
    Sites.push_back({Block, IR.Blocks[Block].Instructions.size()});
  }
  // The registers live at each block's entry.
  const unsigned nRegisters = IR.RegisterSources.size();
  std::vector<llvm::BitVector> Uses(nBlocks, llvm::BitVector(nRegisters));
  std::vector<llvm::BitVector> Defs(nBlocks, llvm::BitVector(nRegisters));
  for (unsigned Block = 0; Block < nBlocks; ++Block) {
    for (const CInstruction &Instruction : IR.Blocks[Block].Instructions) {
      forEachUse(Instruction, [&](unsigned Register) {
        if (Register < nRegisters && !Defs[Block].test(Register))
          Uses[Block].set(Register);
      });
      if (Instruction.Result && Instruction.Result < nRegisters)
        Defs[Block].set(Instruction.Result);
    }
    if (IR.Blocks[Block].Condition.Kind == EOperand::Register &&
        IR.Blocks[Block].Condition.Id < nRegisters &&
        !Defs[Block].test(IR.Blocks[Block].Condition.Id))
      Uses[Block].set(IR.Blocks[Block].Condition.Id);
  }
  LiveIn = Uses;
  for (bool bChanged = true; bChanged;) {
    bChanged = false;
    for (unsigned Block = nBlocks; Block-- > 0;) {
      llvm::BitVector Out(nRegisters);
      for (const CEdge &Edge : IR.Blocks[Block].Successors)
        Out |= LiveIn[Edge.Block];
      Out.reset(Defs[Block]);
      Out |= Uses[Block];
      if (Out != LiveIn[Block]) {
        LiveIn[Block] = std::move(Out);
        bChanged = true;
      }
    }
  }
}

void CFlowSolver::CImpl::run(unsigned Block, CState S,
                             std::set<unsigned> *Work) {
  // The block, then on along every successor that only it reaches, with the
  // state in hand: a state is kept only where paths meet (SOLVER.md §4).
  // Without Work, a replay: the points, what is returned, the exit state,
  // the assertion.
  ChainStart = Block;
  llvm::SmallVector<std::pair<unsigned, CState>, 4> Chain;
  Chain.push_back({Block, std::move(S)});
  while (!Chain.empty()) {
    auto [At, State] = std::move(Chain.back());
    Chain.pop_back();
    if (Work)
      ++Passes[At];
    if (!Work) {
      // The assertion on the state the block starts with.
      for (const auto &[Cell, Value] : State.Cells)
        checkExact(Value);
    }
    CState Before;
    const CBlock &Made = IR.Blocks[At];
    const unsigned nInstructions = Made.Instructions.size();
    const bool bThrowing = nInstructions && Made.Instructions.back().bThrows;
    for (unsigned Index = 0; Index < nInstructions; ++Index) {
      // (Past the budget: the solve stops.)
      if (bOverBudget)
        return;
      if (bThrowing && Index + 1 == nInstructions)
        Before = State;
      if (!Work && Made.Instructions[Index].Op == EOp::Point)
        Points.push_back({At, Index, State});
      if (!Work && Visit) {
        CurrentSite = FirstSite[At] + Index;
        Visit(At, Index, State);
      }
      if (!Work && LeaveVisit) {
        CurrentSite = FirstSite[At] + Index;
        viewUses(State, At, Index);
      }
      transfer(State, At, Index);
      spend(1);
    }
    if (!Work && At == IR.Exit)
      Exit = State;
    CurrentSite = FirstSite[At] + nInstructions;
    for (unsigned iEdge = 0; iEdge < Made.Successors.size(); ++iEdge) {
      const CEdge &Edge = Made.Successors[iEdge];
      // The way out of a throwing instruction: it may have thrown before
      // or after what it did.
      CState Out;
      const CState *From = &State;
      if (Edge.Kind == EEdge::Exception && bThrowing) {
        Out = Before;
        joinState(Out, State, nullptr);
        From = &Out;
      }
      CState Refined;
      if (Made.Terminator == ETerminator::Branch && iEdge < 2) {
        Refined = *From;
        if (!refine(Refined, At, iEdge == 0))
          continue;
        From = &Refined;
      }
      if (!Kept[Edge.Block]) {
        CState Next;
        joinState(Next, *From, &LiveIn[Edge.Block]);
        Chain.push_back({Edge.Block, std::move(Next)});
        continue;
      }
      if (Work && joinState(In[Edge.Block], *From, &LiveIn[Edge.Block]))
        Work->insert(Edge.Block);
    }
  }
}

void CFlowSolver::CImpl::solve() {
  // (The meter of this solve, with the phase rows: every join, addition and
  // place of it and of the rules' verification counted.)
  CWorkMeter *const Outer = currentWorkMeter();
  if (IR.bListFacts)
    currentWorkMeter() = this;
  auto Restore =
      llvm::make_scope_exit([Outer] { currentWorkMeter() = Outer; });
  prepare();
  const unsigned nBlocks = IR.Blocks.size();
  In.assign(nBlocks, CState());
  Passes.assign(nBlocks, 0);
  if (IR.Entry >= nBlocks)
    return;
  // A state is kept at the entry, and at each block more than one edge
  // reaches.
  std::vector<unsigned> nPredecessors(nBlocks, 0);
  for (const CBlock &Made : IR.Blocks)
    for (const CEdge &Edge : Made.Successors)
      ++nPredecessors[Edge.Block];
  Kept.assign(nBlocks, false);
  for (unsigned Block = 0; Block < nBlocks; ++Block)
    Kept[Block] = Block == IR.Entry || nPredecessors[Block] != 1;
  In[IR.Entry].bReached = true;
  // In the blocks' order, which is the order they run in where there is
  // one: a block is taken again when what reaches it changed, or an OPEN
  // cell it loaded grew.
  std::set<unsigned> Queue{IR.Entry};
  Work = &Queue;
  while (!Queue.empty() && !bOverBudget) {
    const unsigned Block = *Queue.begin();
    Queue.erase(Queue.begin());
    if (!In[Block].bReached)
      continue;
    run(Block, In[Block], &Queue);
  }
  Work = nullptr;
  Stats.BudgetWork = Spent;
  Stats.BudgetPlaces = IR.bListFacts ? Places.size() - IR.Places.size() : 0;
  // (Past the budget: no replay; the root is refused for the phase rule, a
  // callee gives no summary.)
  if (bOverBudget)
    return;
  Stats.Roots = 1;
  Stats.Blocks = nBlocks;
  for (unsigned Block = 0; Block < nBlocks; ++Block) {
    Stats.Instructions += IR.Blocks[Block].Instructions.size();
    Stats.MaxEntries =
        std::max<unsigned>(Stats.MaxEntries, In[Block].Cells.size());
    Stats.MaxRegisters =
        std::max<unsigned>(Stats.MaxRegisters, In[Block].Registers.size());
    if (Passes[Block] > Stats.MaxPasses) {
      Stats.MaxPasses = Passes[Block];
      Stats.MaxPassesAt = siteLocation(FirstSite[Block]);
    }
  }
  // Once more from each kept state that was reached.
  bReplaying = true;
  for (unsigned Block = 0; Block < nBlocks; ++Block)
    if (Kept[Block] && In[Block].bReached)
      run(Block, In[Block], nullptr);
  for (const auto &[Cell, Value] : Open)
    checkExact(Value);
  checkExact(Returned);
  bReplaying = false;
  // (With the replay's own work, the rules' verification.)
  Stats.BudgetWork = Spent;
  for (const unsigned Object : AfterSuspension) {
    ++Stats.PointersAfterSuspension;
    const CCellObject &Each = Plan.Objects[Object];
    Stats.PointersAfterSuspensionExact += !Each.bTaken;
    Stats.PointersOnlyByC3 += Each.bTaken && !Each.bAtInstruction &&
                              !Each.bAlsoByInstruction &&
                              llvm::StringRef(Each.Row).starts_with("27");
    if (Each.bTaken && Stats.OpenPointersAt.size() < 64 && Each.Place != ~0u)
      Stats.OpenPointersAt.push_back(
          {Each.bAtInstruction
               ? IR.Blocks[Each.Block].Instructions[Each.Index].Anchor
               : SourceLocation(),
           flow::placeText(IR, Each.Place) + " by " + Each.Row});
  }
  llvm::sort(Points, [](const CPointState &Left, const CPointState &Right) {
    return std::tie(Left.Block, Left.Index) < std::tie(Right.Block, Right.Index);
  });
}

SourceLocation CFlowSolver::CImpl::siteLocation(unsigned Site) const {
  if (!Site || Site >= Sites.size())
    return {};
  const auto [Block, Index] = Sites[Site];
  const CBlock &Made = IR.Blocks[Block];
  for (unsigned At = Index; At < Made.Instructions.size(); ++At)
    if (Made.Instructions[At].Anchor.isValid())
      return Made.Instructions[At].Anchor;
  for (unsigned At = std::min<unsigned>(Index, Made.Instructions.size());
       At-- > 0;)
    if (Made.Instructions[At].Anchor.isValid())
      return Made.Instructions[At].Anchor;
  return {};
}

// The dump.

std::string CFlowSolver::CImpl::targetText(CTarget Target,
                                           const SourceManager &SM) const {
  std::string Text;
  switch (Target.kind()) {
  case ETarget::Place:
    Text = flow::placeText(IR, Places[Target.id()].Place);
    break;
  case ETarget::Null:
    return "null";
  case ETarget::Uninit:
    return "uninit";
  case ETarget::Function:
    Text = "fn " + dumpName(Functions[Target.id()]);
    return Text;
  case ETarget::Unknown: {
    if (Target.id() == 0)
      return Target.mut() ? "unknown(any)" : "unknown(any) const";
    Text = "unknown";
    const SourceLocation Location = siteLocation(Target.id());
    if (Location.isValid()) {
      const PresumedLoc Presumed =
          SM.getPresumedLoc(SM.getExpansionLoc(Location));
      if (Presumed.isValid())
        Text += "@" + std::to_string(Presumed.getLine()) + ":" +
                std::to_string(Presumed.getColumn());
    }
    break;
  }
  }
  if (!Target.mut())
    Text += " const";
  return Text;
}

std::string CFlowSolver::CImpl::valueText(const CValue &Value,
                                          const SourceManager &SM) const {
  std::vector<std::string> Texts;
  for (const CTarget Target : Value.Targets)
    Texts.push_back(targetText(Target, SM));
  llvm::sort(Texts);
  Texts.erase(std::unique(Texts.begin(), Texts.end()), Texts.end());
  std::string Text = "{";
  for (unsigned i = 0; i < Texts.size(); ++i)
    Text += (i ? ", " : "") + Texts[i];
  Text += "}";
  if (Value.bStale)
    Text += " stale";
  return Text;
}

CFlowSolver::CFlowSolver(const CFunctionIR &IR, ASTContext &Context,
                         const CContractResolver &Contracts,
                         CDefaultSolutions &Defaults, CSolverOptions Options)
    : Impl(std::make_unique<CImpl>(IR, Context, Contracts, Defaults,
                                   Options)) {}

CFlowSolver::~CFlowSolver() = default;

void CFlowSolver::solve() { Impl->solve(); }

void CFlowSolver::release() {
  std::vector<CState>().swap(Impl->In);
  std::vector<CPointState>().swap(Impl->Points);
}

bool CFlowSolver::calleeConversions(
    CState &S, const CInstruction &Made, bool bChangeable,
    llvm::SmallVectorImpl<std::pair<unsigned, CValue>> &Out) {
  if (Made.Op != EOp::Call ||
      callNotNamed(static_cast<ECall>(Made.Kind)))
    return false;
  llvm::SmallVector<CValue, 4> Arguments;
  for (const COperand &Operand : Made.Operands)
    Arguments.push_back(Impl->valueOf(S, Operand));
  return Impl->calleeConversions(
      S, dyn_cast_or_null<FunctionDecl>(Made.Declaration), Arguments,
      Made.Context, bChangeable, Out);
}

const CValue &CFlowSolver::returned() const { return Impl->Returned; }

const CClosureSeeds *CFlowSolver::seeds() const {
  return Impl->IR.bListFacts && !Impl->IR.bCalleeBody &&
                 Impl->IR.Kind == ERootKind::Lambda
             ? Impl->Options.Seeds
             : nullptr;
}

bool CFlowSolver::sameSummary(const CFlowSolver &Other) const {
  // Each target by what it names (a place by its key, its interning: the
  // same in every solve of the root), never by its number in the solve.
  auto Keys = [](const CImpl &Of, const CValue &Value) {
    std::set<std::vector<uintptr_t>> Made;
    for (const CTarget Target : Value.Targets) {
      std::vector<uintptr_t> Key{static_cast<uintptr_t>(Target.kind()),
                                 static_cast<uintptr_t>(Target.mut())};
      switch (Target.kind()) {
      case ETarget::Place: {
        const CPlaceKey Place = keyOf(Of.Places[Target.id()].Place);
        Key.insert(Key.end(), Place.begin(), Place.end());
        break;
      }
      case ETarget::Function:
        Key.push_back(reinterpret_cast<uintptr_t>(Of.Functions[Target.id()]));
        break;
      case ETarget::Unknown:
        Key.push_back(Target.id());
        break;
      case ETarget::Null:
      case ETarget::Uninit:
        break;
      }
      Made.insert(std::move(Key));
    }
    return Made;
  };
  const CImpl &Left = *Impl;
  const CImpl &Right = *Other.Impl;
  if (Left.Exit.bReached != Right.Exit.bReached ||
      Keys(Left, Left.Returned) != Keys(Right, Right.Returned) ||
      Keys(Left, Left.Converted) != Keys(Right, Right.Converted) ||
      Keys(Left, Left.ConvertedChangeable) !=
          Keys(Right, Right.ConvertedChangeable) ||
      Left.ParameterStores.size() != Right.ParameterStores.size())
    return false;
  std::map<std::vector<uintptr_t>, std::set<std::vector<uintptr_t>>> Stores;
  for (const auto &[Id, Value] : Left.ParameterStores) {
    const CPlaceKey Place = keyOf(Left.Places[Id].Place);
    Stores[std::vector<uintptr_t>(Place.begin(), Place.end())] =
        Keys(Left, Value);
  }
  for (const auto &[Id, Value] : Right.ParameterStores) {
    const CPlaceKey Place = keyOf(Right.Places[Id].Place);
    const auto It =
        Stores.find(std::vector<uintptr_t>(Place.begin(), Place.end()));
    if (It == Stores.end() || It->second != Keys(Right, Value))
      return false;
  }
  return true;
}

const CSolverStats &CFlowSolver::stats() const { return Impl->Stats; }

bool CFlowSolver::phaseCutPlace(unsigned Place) const {
  for (int At = static_cast<int>(Place); At >= 0;
       At = Impl->Places[static_cast<unsigned>(At)].Parent)
    if (Impl->CutPlaces.contains(static_cast<unsigned>(At)))
      return true;
  return false;
}

void CFlowSolver::noteCutJudged() { ++Impl->Stats.PhaseCutsJudged; }

const CFunctionIR &CFlowSolver::ir() const { return Impl->IR; }

bool CFlowSolver::overBudget() const { return Impl->bOverBudget; }

std::string CFlowSolver::valueText(const CValue &Value,
                                   const SourceManager &SM) const {
  return Impl->valueText(Value, SM);
}

std::string CFlowSolver::placeText(unsigned Place) const {
  return flow::placeText(Impl->IR, Impl->Places[Place].Place);
}

void CFlowSolver::setVisitor(
    std::function<void(unsigned Block, unsigned Index, CState &S)> Visit) {
  Impl->Visit = std::move(Visit);
}

CValue CFlowSolver::valueOf(CState &S, const COperand &Operand) {
  return Impl->valueOf(S, Operand);
}

CValue CFlowSolver::load(CState &S, const CValue &From,
                         llvm::ArrayRef<const Decl *> Named) {
  return Impl->load(S, From, Named);
}

bool CFlowSolver::hasItsValue(const CState &S, unsigned Place) const {
  return Impl->hasItsValue(S, Place);
}

bool CFlowSolver::readWithoutValue(unsigned Place) const {
  return Impl->ReadWithoutValue.contains(Place);
}

unsigned CFlowSolver::interned(const CPlace &Place) {
  return Impl->intern(Place);
}

unsigned CFlowSolver::stepped(unsigned Place, llvm::ArrayRef<CStep> Path) {
  return Impl->stepPath(Place, Path);
}

void CFlowSolver::namedDeclarations(
    const COperand &Operand, llvm::SmallVectorImpl<const Decl *> &Out) const {
  llvm::DenseSet<unsigned> Seen;
  Impl->namedDeclarations(Operand, Out, Seen);
}

void CFlowSolver::setLeaveVisitor(
    std::function<void(unsigned Block, unsigned Index, unsigned Operand,
                       CState &S, const CValue &Own, const CValue &Carried,
                       bool bFollowed)>
        Visit) {
  Impl->LeaveVisit = std::move(Visit);
}

CValue CFlowSolver::carried(CState &S, const CValue &Value) {
  return Impl->carried(S, Value);
}

const CPlace &CFlowSolver::place(unsigned Place) const {
  return Impl->Places[Place].Place;
}

QualType CFlowSolver::placeType(unsigned Place) const {
  return Impl->Places[Place].Type;
}

int CFlowSolver::parentOf(unsigned Place) const {
  return Impl->Places[Place].Parent;
}

bool CFlowSolver::isExact(unsigned Place) const {
  return Impl->isExactCell(Place);
}

bool CFlowSolver::ownerOwnsOwn(unsigned Place) const {
  return !Impl->IR.bListFacts || !Impl->frameOwner(Place) ||
         Impl->OwnerNew.contains(Place);
}

CValue CFlowSolver::ownerReferent(unsigned Place) {
  CValue Owner;
  Owner.add(Impl->placeTarget(Place));
  return Impl->ownerReferent(Owner);
}

const CCellObject *CFlowSolver::cellObject(unsigned Place) const {
  if (Place >= Impl->Places.size() || Impl->Places[Place].Object < 0)
    return nullptr;
  return &Impl->Plan.Objects[Impl->Places[Place].Object];
}

const FunctionDecl *CFlowSolver::functionOf(CTarget Target) const {
  return Target.kind() == ETarget::Function &&
                 Target.id() < Impl->Functions.size()
             ? Impl->Functions[Target.id()]
             : nullptr;
}

void CFlowSolver::dumpCells(llvm::raw_ostream &Out,
                            const SourceManager &SM) const {
  flow::dumpCells(Impl->Plan, Impl->IR, Out, SM);
}

void CFlowSolver::dumpPoints(llvm::raw_ostream &Out,
                             const SourceManager &SM) const {
  const CImpl &I = *Impl;
  // Each labelled point in the IR's order, with the state of each way that
  // reaches it; one that no state reaches: unreachable, for the solver; then
  // those whose blocks the lowering left out as unreachable, by label.
  llvm::DenseSet<int> InIR;
  for (unsigned Block = 0; Block < I.IR.Blocks.size(); ++Block)
    for (unsigned Index = 0; Index < I.IR.Blocks[Block].Instructions.size();
         ++Index) {
      const CInstruction &Instruction = I.IR.Blocks[Block].Instructions[Index];
      if (Instruction.Op != EOp::Point || Instruction.Index < 0 ||
          static_cast<size_t>(Instruction.Index) >= I.IR.PointLabels.size())
        continue;
      InIR.insert(Instruction.Index);
      const std::string &Label = I.IR.PointLabels[Instruction.Index];
      if (Label == "exit")
        continue;
      bool bReached = false;
      for (const CPointState &Point : I.Points) {
        if (Point.Block != Block || Point.Index != Index)
          continue;
        bReached = true;
        Out << "point " << Label;
        if (Instruction.Anchor.isValid()) {
          const PresumedLoc Presumed =
              SM.getPresumedLoc(SM.getExpansionLoc(Instruction.Anchor));
          if (Presumed.isValid())
            Out << " @" << Presumed.getLine();
        }
        if (Instruction.Context)
          Out << " ctx " << Instruction.Context;
        Out << "\n";
        dumpState(Point.State, Out, SM,
                  llvm::StringRef(Label).ends_with("+temporaries"));
      }
      if (!bReached)
        Out << "point " << Label << ": unreachable\n";
    }
  std::vector<std::string> LeftOut;
  for (unsigned Label = 0; Label < I.IR.PointLabels.size(); ++Label)
    if (!InIR.contains(static_cast<int>(Label)) &&
        I.IR.PointLabels[Label] != "exit")
      LeftOut.push_back(I.IR.PointLabels[Label]);
  llvm::sort(LeftOut);
  for (const std::string &Label : LeftOut)
    Out << "point " << Label << ": unreachable\n";
  // Asked for by a point "exit": where the root returns, what every path
  // there leaves, the exceptional and the destroying ones too.
  const bool bExit = llvm::is_contained(I.IR.PointLabels, "exit");
  if (bExit && I.Exit.bReached) {
    Out << "exit\n";
    dumpState(I.Exit, Out, SM, false);
  }
}

void CFlowSolver::dumpState(const CState &State, llvm::raw_ostream &Out,
                            const SourceManager &SM, bool bTemporaries) const {
  CImpl &I = *Impl;
  // Each EXACT cell with an entry, by what it holds; each OPEN cell the
  // root stored into, by its contents; of the temporaries only with
  // bTemporaries.
  std::vector<std::pair<std::string, std::string>> Lines;
  for (const auto &[Cell, Value] : State.Cells) {
    if (I.Places[I.Places[Cell].Root].Place.Root == ERoot::Temporary &&
        !bTemporaries)
      continue;
    Lines.push_back({placeText(Cell), I.valueText(Value, SM)});
  }
  for (const auto &[Cell, Value] : I.Open) {
    if (I.Places[I.Places[Cell].Root].Place.Root == ERoot::Temporary &&
        !bTemporaries)
      continue;
    CValue Shown = Value;
    Shown.bStale = State.bSuspended;
    Lines.push_back({placeText(Cell) + " open", I.valueText(Shown, SM)});
  }
  llvm::sort(Lines);
  for (const auto &[Place, Value] : Lines)
    Out << "  " << Place << " = " << Value << "\n";
  std::vector<std::string> Texts;
  // The parts of `This` given their value (the frame objects aren't shown).
  for (const unsigned Place : State.Given)
    if (I.Places[I.Places[Place].Root].Place.Root == ERoot::This)
      Texts.push_back(placeText(Place));
  llvm::sort(Texts);
  if (!Texts.empty() || I.bConstructor) {
    Out << "  has-value:";
    for (const std::string &Text : Texts)
      Out << " " << Text;
    Out << "\n";
  }
}

} // namespace clang::tidy::malterlib::flow
