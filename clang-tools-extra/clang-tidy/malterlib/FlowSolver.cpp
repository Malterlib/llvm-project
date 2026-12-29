//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "FlowSolver.h"
#include "ActorAnnotations.h"
#include "ClosureBindings.h"
#include "CoroutineUtils.h"
#include "FlowCells.h"
#include "FlowLowering.h"
#include "FlowRules.h"
#include "ListEffects.h"
#include "StorageModel.h"
#include "TypeSummary.h"
#include "clang/AST/DeclCXX.h"
#include "clang/AST/DeclObjC.h"
#include "clang/AST/ExprObjC.h"
#include "clang/Basic/SourceManager.h"
#include "llvm/ADT/BitVector.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/ScopeExit.h"
#include "llvm/ADT/SetVector.h"
#include "llvm/ADT/SmallPtrSet.h"
#include <algorithm>
#include <array>
#include <deque>
#include <functional>
#include <set>

namespace clang::tidy::malterlib::flow {

/// In CImpl::CutsAt, of a register.
static constexpr unsigned RegisterBit = 1u << 31;

// Values.

static bool lessIdentity(CTarget Left, CTarget Right) {
  return Left.identity() < Right.identity();
}

void CValue::add(CTarget Target) {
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

/// Whether the sorted \p Into has every target of the sorted \p From, mutable
/// where that is. (A few targets are searched for in many: most joins add
/// nothing to a set that has grown large.)
static bool hasTargets(llvm::ArrayRef<CTarget> Into,
                       llvm::ArrayRef<CTarget> From) {
  if (From.size() > Into.size())
    return false;
  const bool bSearch = From.size() < Into.size() / 16;
  const CTarget *At = Into.begin();
  for (const CTarget Each : From) {
    if (bSearch)
      At = std::lower_bound(At, Into.end(), Each, lessIdentity);
    else
      while (At != Into.end() && lessIdentity(*At, Each))
        ++At;
    if (At == Into.end() || At->identity() != Each.identity() ||
        (Each.mut() && !At->mut()))
      return false;
  }
  return true;
}

bool CValue::join(const CValue &Other) {
  bool bChanged = false;
  if (Other.bStale && !bStale) {
    bStale = true;
    bChanged = true;
  }
  if (!hasTargets(Targets, Other.Targets)) {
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

CHeldValue::CHeldValue(CValue Value) {
  auto Made = llvm::makeIntrusiveRefCnt<CNode>();
  Made->nPlaces = llvm::count_if(Value.Targets, [](CTarget Target) {
    return Target.kind() == ETarget::Place;
  });
  Made->Value = std::move(Value);
  Node = std::move(Made);
}

bool CHeldValue::join(const CHeldValue &Other, unsigned Cell,
                      CLastJoins &Last) {
  if (Node == Other.Node)
    return false;
  const CValue &Into = **this, &From = *Other;
  // (Of a few targets, asking for the last join costs as much as another.)
  CJoin *Known = nullptr;
  if (Into.Targets.size() + From.Targets.size() > 16) {
    Known = &Last[Cell];
    if (Known->Into.Node == Node && Known->From.Node == Other.Node) {
      const bool bChanged = Known->bChanged;
      *this = Known->Result;
      return bChanged;
    }
    Known->Into = *this;
    Known->From = Other;
  }
  // Most often one has all that the other does: that one is the result.
  const bool bSameKept = Into.Kept == From.Kept && Into.Holds == From.Holds;
  bool bChanged = false;
  if (bSameKept && (Into.bStale || !From.bStale) &&
      hasTargets(Into.Targets, From.Targets)) {
    // Nothing is added.
  } else if (bSameKept && (From.bStale || !Into.bStale) &&
             hasTargets(From.Targets, Into.Targets)) {
    *this = Other;
    bChanged = true;
  } else {
    CValue Joined = Into;
    if (Joined.join(From)) {
      *this = CHeldValue(std::move(Joined));
      bChanged = true;
    }
  }
  if (Known) {
    Known->Result = *this;
    Known->bChanged = bChanged;
  }
  return bChanged;
}

const CHeldCells::CMap &CHeldCells::none() {
  static const CMap None;
  return None;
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

class CFlowSolver::CImpl {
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
  /// What the root converts to an integer or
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
  /// A store that joins whatever its destination (a callee's may-write
  /// through what it is given, calleeStores).
  bool bJoining = false;
  std::vector<CPointState> Points;
  /// The locals given to a call that gives them back by its declaration
  /// (CFlowSolver::givenBackLocal).
  llvm::SmallPtrSet<const Decl *, 4> GivenBackLocals;
  /// What each object keeps by a parameter declared DMibKeepsArgument of a
  /// constructor or member function called on it (CFlowSolver::keptBy).
  llvm::DenseMap<unsigned, CValue> KeptBy;
  unsigned nKeptVersion = 0;
  /// The objects of KeptBy that are parts of each object, held in it by value:
  /// up to PartDepth steps in, no pointer or reference on the way.
  llvm::DenseMap<unsigned, llvm::SmallVector<unsigned, 1>> KeptByParts;
  static constexpr unsigned PartDepth = 8;

  /// What the solve reads that it fills itself and that isn't in the states:
  /// what an object keeps (KeptBy with KeptByParts, also that it keeps nothing
  /// yet), a member of StoredInMemory, and an OPEN cell of a local that is
  /// given with what it holds (carried). All of it only grows, and no block is
  /// taken again for it (of an OPEN cell that is loaded they are, OpenLoaders):
  /// what a block makes of it depends on how often it is taken. So where any of
  /// it grew after it was read, a solve that takes blocks less often than
  /// bPlain can give something else.
  enum class ERead : uint8_t { Kept, StoredInMemory, OpenGiven };
  llvm::DenseSet<std::pair<unsigned, const void *>> WasRead;
  bool bGrewAfterRead = false;
  static std::pair<unsigned, const void *> readKey(ERead Read, unsigned Id,
                                                   const Decl *Member) {
    return {Id * 4 + static_cast<unsigned>(Read), Member};
  }
  void isRead(ERead Read, unsigned Id, const Decl *Member = nullptr) {
    if (!bPlain && Work)
      WasRead.insert(readKey(Read, Id, Member));
  }
  void hasGrown(ERead Read, unsigned Id, const Decl *Member = nullptr) {
    if (!bPlain && Work && !bGrewAfterRead)
      bGrewAfterRead = WasRead.contains(readKey(Read, Id, Member));
  }
  /// Whether each local that has ended stays in the states (endedDropped): the
  /// second solve of a root whose first can't be relied on (solve).
  bool bPlain = false;
  /// Whether an entry was dropped that is there with bPlain.
  bool bAnyDropped = false;

  /// What the object \p Id keeps, null when nothing: THE way the solve reads
  /// KeptBy.
  const CValue *keptIn(unsigned Id) {
    isRead(ERead::Kept, Id);
    const auto Found = KeptBy.find(Id);
    return Found == KeptBy.end() ? nullptr : &Found->second;
  }
  /// Adds \p Value to what the object \p Id keeps.
  void keep(unsigned Id, const CValue &Value) {
    if (keptOf(Id).join(Value)) {
      hasGrown(ERead::Kept, Id);
      ++nKeptVersion;
    }
  }
  /// The entry of KeptBy of the object \p Id, for something it keeps to be
  /// added (keep).
  CValue &keptOf(unsigned Id) {
    const auto [It, bNew] = KeptBy.try_emplace(Id);
    if (bNew) {
      hasGrown(ERead::Kept, Id);
      // (Up to a root: another one can have a higher number.)
      int At = static_cast<int>(Id);
      for (unsigned nSteps = 0; nSteps < PartDepth; ++nSteps) {
        const CPlace &Place = Places[static_cast<unsigned>(At)].Place;
        if (Place.Path.empty() || Place.Path.back().Kind == EStep::Deref)
          break;
        At = Places[static_cast<unsigned>(At)].Parent;
        if (At < 0)
          break;
        KeptByParts[static_cast<unsigned>(At)].push_back(Id);
        hasGrown(ERead::Kept, static_cast<unsigned>(At));
      }
    }
    return It->second;
  }
  /// The members stored into in objects that have no cells: what such an object
  /// holds, KeptBy doesn't tell.
  llvm::DenseSet<const Decl *> StoredInMemory;
  bool storedInMemory(const FieldDecl *Field) {
    isRead(ERead::StoredInMemory, 0, Field);
    return StoredInMemory.contains(Field);
  }
  /// Of a copy or move the compiler makes from \p From into \p Into: what
  /// the copied object designates (KeptBy of it and what holds it).
  void copyKeptBy(const CValue &Into, const CValue &From) {
    if (!IR.bLentByDeclaration)
      return;
    CValue Kept;
    for (const CTarget Target : From.Targets)
      if (Target.kind() == ETarget::Place)
        for (int At = static_cast<int>(Target.id()); At >= 0;
             At = Places[static_cast<unsigned>(At)].Parent)
          if (const CValue *Found = keptIn(static_cast<unsigned>(At)))
            Kept.join(*Found);
    // (And what a part of it designates, by the same part of the copy.)
    llvm::SmallVector<std::pair<llvm::SmallVector<CStep, 2>, CValue>, 2> Parts;
    for (const CTarget Target : From.Targets)
      if (Target.kind() == ETarget::Place)
        if (const auto Under = KeptByParts.find(Target.id());
            Under != KeptByParts.end())
          for (const unsigned Id : Under->second) {
            llvm::SmallVector<CStep, 2> Steps;
            for (unsigned At = Id; At != Target.id();
                 At = static_cast<unsigned>(Places[At].Parent))
              Steps.push_back(Places[At].Place.Path.back());
            Parts.push_back({std::move(Steps), *keptIn(Id)});
          }
    for (const auto &[Steps, Designated] : Parts)
      for (const CTarget Target : Into.Targets)
        if (Target.kind() == ETarget::Place) {
          unsigned Part = Target.id();
          for (const CStep &Step : llvm::reverse(Steps))
            Part = stepPlace(Part, Step);
          keep(Part, Designated);
        }
    if (!Kept.Targets.empty())
      for (const CTarget Target : Into.Targets)
        if (Target.kind() == ETarget::Place)
          keep(Target.id(), Kept);
  }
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
  llvm::DenseMap<const void *, bool> OwnerLocalsClosed;
  std::set<unsigned> *Work = nullptr;
  /// The pointer locals of a coroutine loaded after a suspension.
  llvm::DenseSet<unsigned> AfterSuspension;
  /// The EXACT cells a load may read while they hold no value
  /// (readWithoutValue).
  llvm::DenseSet<unsigned> ReadWithoutValue;
  /// The temporaries (their root places) a load or a call may use before they
  /// have their value (temporaryUsedWithoutValue).
  llvm::DenseSet<unsigned> TemporaryWithoutValue;
  void usedTemporary(const CState &S, unsigned Id) {
    if (Places[Places[Id].Root].Place.Root == ERoot::Temporary &&
        !hasItsValue(S, Id))
      TemporaryWithoutValue.insert(Places[Id].Root);
  }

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
  CValue initial(unsigned Cell);
  /// `uninit`, what most cells hold before they are given something and once
  /// they have ended: one for all of them.
  const CHeldValue Nothing{[] {
    CValue Value;
    Value.add(CTarget::make(ETarget::Uninit, 0, false));
    return Value;
  }()};
  bool startsWithNothing(unsigned Cell) const {
    return Places[Cell].Object < 0 ||
           !Plan.Objects[Places[Cell].Object].bParameter ||
           Places[Places[Cell].Root].Place.Context;
  }
  CHeldValue initialHeld(unsigned Cell) {
    return startsWithNothing(Cell) ? Nothing : CHeldValue(initial(Cell));
  }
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
  /// The objects of this root that \p Call, which gives what a closure in place
  /// returns, designates by the bindings: a local, what a reference parameter
  /// refers to. (Not one the closure has its own copy of; a pointer is what the
  /// rules ask the bindings for.)
  CValue givenByClosure(CState &S, const CallExpr *Call) {
    CValue Given;
    CClosureCall Through;
    const CXXMethodDecl *Operator = resultOfClosure(Call, Context, Through);
    // (Or one that a block which is called where it is written returns.)
    const BlockExpr *Block = Operator ? nullptr : blockCalledBy(Call);
    if (!Operator && !Block)
      return Given;
    // Whether the closure has a copy of its own of a variable.
    auto OwnCopy = [&](const VarDecl *Variable) {
      if (Block)
        return blockHasCopy(Block->getBlockDecl(), Variable);
      return llvm::any_of(Operator->getParent()->captures(),
                          [&](const LambdaCapture &Each) {
                            return Each.capturesVariable() &&
                                   Each.getCapturedVar() == Variable &&
                                   Each.getCaptureKind() == LCK_ByCopy;
                          });
    };
    llvm::SmallVector<const VarDecl *, 2> Variables;
    const QualType Type = Operator ? Operator->getReturnType()
                                   : Block->getFunctionType()->getReturnType();
    if (Type->isReferenceType() || Type->isPointerType()) {
      designatedVariables(Call, Type->isReferenceType(), Context, Variables);
      // (A pointer that a block captured, or reads out of an object that it
      // did: what that holds here.)
      llvm::SmallVector<const Expr *, 2> Returned;
      if (Block && Type->isPointerType())
        returnedValues(Block->getBody(), Returned);
      for (const Expr *Each : Returned) {
        llvm::SmallVector<const FieldDecl *, 2> Members;
        const VarDecl *Object = objectReadFrom(Each, Members);
        if (const auto *Name = dyn_cast<DeclRefExpr>(withoutKeeping(Each));
            !Object && Name)
          if (const auto *Pointer = dyn_cast<VarDecl>(Name->getDecl());
              Pointer && Pointer->hasLocalStorage() &&
              Pointer->getType()->isPointerType())
            Object = Pointer;
        if (!Object || dyn_cast<Decl>(Object->getDeclContext()) != IR.Owner)
          continue;
        CPlace Place;
        Place.Root = ERoot::Local;
        Place.setAnchor(Object);
        for (const FieldDecl *Member : Members)
          Place.Path.push_back({EStep::Field, Member, -1});
        CValue Read;
        Read.add(CTarget::make(ETarget::Place, intern(Place), true));
        Given.join(load(S, Read));
      }
    } else {
      llvm::SmallVector<const Expr *, 2> Returned;
      llvm::SmallVector<CView, 2> Views;
      if (Operator)
        returnedValues(Operator, Returned);
      else
        returnedValues(Block->getBody(), Returned);
      for (const Expr *Each : Returned)
        viewsMadeIn(Each, Views);
      for (const CView &Each : Views)
        designatedVariables(Each.Value, Each.bPlace, Context, Variables);
    }
    for (const VarDecl *Variable : Variables) {
      const QualType Of = Variable->getType();
      if (dyn_cast<Decl>(Variable->getDeclContext()) != IR.Owner ||
          Of->isPointerType() || !Variable->hasLocalStorage() ||
          OwnCopy(Variable))
        continue;
      if (Of->isReferenceType() && !isa<ParmVarDecl>(Variable))
        continue;
      CPlace Place;
      Place.Root = Of->isReferenceType() ? ERoot::ParamReferent : ERoot::Local;
      Place.setAnchor(Variable);
      Given.add(CTarget::make(ETarget::Place, intern(Place),
                              !Of.getNonReferenceType().isConstQualified()));
    }
    return Given;
  }
  /// What the objects of a class that the closures \p Closures designates
  /// captured, by copy or by reference, hold: what they keep and their pointers
  /// and references, never the closure or the objects.
  /// None when one of them isn't followed: it can be anything the captures
  /// refer to.
  std::optional<CValue> heldByCaptures(CState &S, const CValue &Closures) {
    CValue Held;
    bool bFollowed = true;
    auto Gather = [&](unsigned Object, const CXXRecordDecl *Class,
                      auto &&Self) -> void {
      const CValue *Kept = keptIn(Object);
      if (Kept)
        Held.join(*Kept);
      if (!Class || !Class->hasDefinition())
        return;
      for (const FieldDecl *Field : Class->fields()) {
        const QualType Type = Field->getType();
        const CXXRecordDecl *Part = Type->getAsCXXRecordDecl();
        if (!Part && !Type->isPointerType() && !Type->isReferenceType())
          continue;
        const unsigned Member = stepPath(Object, {{EStep::Field, Field, -1}});
        if (Part)
          Self(Member, Part, Self);
        else {
          CValue Place;
          Place.add(CTarget::make(ETarget::Place, Member, true));
          const CValue Loaded = load(S, Place);
          // (What a member in a cell holds, where anything is told of it; of an
          // object without cells, as of a class with a written destructor or
          // copy, what it was declared to keep.)
          bFollowed &= Kept
                           ? inCell(Member) || !storedInMemory(Field)
                           : inCell(Member) &&
                                 llvm::any_of(Loaded.Targets, [](CTarget Each) {
                                   return Each.kind() != ETarget::Unknown &&
                                          Each.kind() != ETarget::Uninit;
                                 });
          // (A temporary's end isn't judged where it is read from the object.)
          bFollowed &= llvm::none_of(Loaded.Targets, [&](CTarget Each) {
            return Each.kind() == ETarget::Place &&
                   Places[Each.id()].Place.Root == ERoot::Temporary;
          });
          Held.join(Loaded);
        }
      }
    };
    for (const CTarget Closure : Closures.Targets) {
      const CXXRecordDecl *Class =
          Closure.kind() == ETarget::Place &&
                  !Places[Closure.id()].Type.isNull()
              ? Places[Closure.id()].Type->getAsCXXRecordDecl()
              : nullptr;
      if (!Class || !Class->isLambda())
        continue;
      for (const FieldDecl *Captured : Class->fields()) {
        const CXXRecordDecl *Of =
            Captured->getType().getNonReferenceType()->getAsCXXRecordDecl();
        if (!Of)
          continue;
        const unsigned Member =
            stepPath(Closure.id(), {{EStep::Field, Captured, -1}});
        // (Of another closure, what its captures hold in turn.)
        if (!Captured->getType()->isReferenceType()) {
          Gather(Member, Of, Gather);
          continue;
        }
        CValue Place;
        Place.add(CTarget::make(ETarget::Place, Member, true));
        for (const CTarget Object : load(S, Place).Targets)
          if (Object.kind() == ETarget::Place)
            Gather(Object.id(), Of, Gather);
      }
    }
    if (!bFollowed)
      return std::nullopt;
    return Held;
  }
  /// What the value of an argument \p Argument, given to a parameter of type
  /// \p Parameter, holds: what a copy of it, or what is moved from it, refers
  /// to, never the argument object.
  CValue heldByArgument(CState &S, const CValue &Argument,
                        QualType Parameter) {
    CValue Held = Parameter->isReferenceType() || Parameter->isPointerType()
                      ? load(S, Argument)
                      : Argument;
    // (An object given by value: what it holds, not the callee's copy.)
    if (Parameter->isRecordType())
      Held = load(S, Argument);
    for (const CTarget Target : Argument.Targets) {
      if (Target.kind() != ETarget::Place)
        continue;
      for (int At = static_cast<int>(Target.id()); At >= 0;
           At = Places[static_cast<unsigned>(At)].Parent)
        if (const CValue *Found = keptIn(static_cast<unsigned>(At)))
          Held.join(*Found);
    }
    for (const CTarget Target : carried(S, Argument).Targets)
      if (llvm::none_of(Argument.Targets, [&](const CTarget Each) {
            return Each.identity() == Target.identity();
          }))
        Held.add(Target);
    return Held;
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
  bool settle(CHeldValue &Value) {
    if (Value.places() <= Options.TargetCap)
      return false;
    CValue Settled = *Value;
    if (!settle(Settled))
      return false;
    Value = std::move(Settled);
    return true;
  }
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
  /// Of an `unwound`, the cells of what it leaves, when each of those objects
  /// has one: they hold nothing then, whatever they did. None when end has more
  /// to tell.
  const std::optional<llvm::SmallVector<unsigned, 0>> &
  cellsLeft(unsigned Block, unsigned Index);
  llvm::DenseMap<unsigned, std::optional<llvm::SmallVector<unsigned, 0>>>
      CellsLeft;
  bool targetsExact(const CValue &Value) const;
  void checkExact(const CValue &Value);

  // Transfers.
  CValue valueOf(const CState &S, const COperand &Operand);
  void transfer(CState &S, unsigned Block, unsigned Index);
  void call(CState &S, const FunctionDecl *Callee, ECallForm Form,
            llvm::ArrayRef<CValue> Arguments, const CInstruction &Instruction,
            const CValue *ResultObject);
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
  bool refine(CState &S, unsigned Block, bool bTrue);
  bool pointerTest(unsigned Register, bool bTrue, unsigned &Pointer,
                   bool &bNonNull) const;
  bool joinState(CState &Into, const CState &From, const llvm::BitVector *Live,
                 unsigned KeptAt = ~0u);
  /// Joins \p From into the state that is kept at the entry of \p Block, and
  /// takes the block again when that changed it.
  void reach(unsigned Block, const CState &From);
  /// Cuts of \p From, about to be joined into the state at \p Block, what was
  /// cut there before (bCutsStay). Before the join, not in it: that is where a
  /// solve spends its time, and hardly any has something to cut.
  void cutWhatStays(CState &From, unsigned Block);
  /// How often the target cap cut what a cell (or, with RegisterBit, a
  /// register) holds at the entry of a block, and the most of any.
  llvm::DenseMap<std::pair<unsigned, unsigned>, unsigned> CutsAt;
  unsigned nMostCuts = 0;
  /// Whether what was cut there stays cut: the places that the next pass brings
  /// are cut too. Only once the solve is again where it was (cameBack): from
  /// there it would come back without end, as the cap takes the places out and
  /// the pass brings them again. From then an entry can be cut once more, the
  /// first time, and else only grows, so the solve ends.
  bool bCutsStay = false;
  /// ALL that decides how a solve goes on: the blocks to take, the states kept,
  /// what OPEN cells hold and what objects keep, and of what is only ever added
  /// to, how much there is. What a solve fills and doesn't read isn't in it,
  /// nor what is worked out once from the function or from its own key. A
  /// relation that a solve reads and fills must be added here: a solve that
  /// ends would else be taken for one that is where it was.
  struct CWhere {
    std::set<unsigned> Queue;
    std::array<size_t, 8> Added;
    std::vector<CState> In;
    llvm::DenseMap<unsigned, CValue> Open, KeptBy;
  };
  std::array<size_t, 8> added() const;
  std::optional<CWhere> Was;
  unsigned nWhereAsked = 0;
  /// Whether the solve, with \p Queue to take, is where it was before: each
  /// step follows from that alone, so it would come here again without end. A
  /// solve that ends never is.
  bool cameBack(const std::set<unsigned> &Queue);
  /// Of each cell (CHeldValue::join).
  CHeldValue::CLastJoins LastJoins;
  static void onlyLive(CState &S, const llvm::BitVector &Live);

  void prepare();
  /// False when the root is to be solved again with bPlain.
  bool solve();
  void run(unsigned Block, CState S, std::set<unsigned> *Work);
  /// Of each block, whether its entry state is kept: the entry's, and where
  /// paths meet.
  std::vector<bool> Kept;
  /// Of each block, whether it is an exception's way out of the function: one
  /// `unwound`, and then only blocks that end what the caller made. While
  /// solving, the state is taken there without what it leaves: a cell without
  /// an entry holds nothing, as one of an object that has ended does.
  llvm::BitVector WaysOut;
  void findWaysOut();
  /// What of \p S goes on where \p Way, one of WaysOut, leaves to.
  CState goesOut(const CState &S, unsigned Way);
  void leaveBy(unsigned Way, const CState &S);
  /// The places that leaveBy was told of.
  llvm::DenseSet<unsigned> Left;
  /// The cells of by-value parameters whose first value (initial), which makes
  /// a place, wasn't asked for yet: a join asks for it where one side has an
  /// entry for the cell.
  llvm::SmallSetVector<unsigned, 4> InitialsPending;
  llvm::DenseSet<unsigned> InitialsAsked;
  /// Whether at most one of them has an entry in \p S or where \p Way leaves
  /// to: of more, the order the joins make their places in is the maps'.
  bool fewPending(const CState &S, unsigned Way) const;
  void pendInitials(const CCellObject &Object, const CCells &Named);
  /// Whether nothing in the root tells a cell that has ended from one without
  /// an entry (endedDropped), for the objects that dropsEnded tells.
  bool bEndedDropped = false;
  bool endedDropped() const;
  /// Of an object of one cell, which each store of it replaces (EStoreEffect),
  /// also the first after it ended, and which isn't given by the caller.
  bool dropsEnded(int Object) const {
    return Object >= 0 && Plan.Objects[Object].Kind == ECellKind::Scalar &&
           !Plan.Objects[Object].bParameter;
  }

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
  return Id;
}

void CFlowSolver::CImpl::finish(unsigned Id) {
  const CPlace Place = Places[Id].Place;
  if (Place.Path.empty()) {
    CSolverPlace &Made = Places[Id];
    Made.Root = Id;
    Made.Type = rootType(Place);
    if (const QualType Held = Place.Root == ERoot::This
                                  ? QualType()
                                  : atomicPointerType(Made.Type);
        !Held.isNull())
      Made.Type = Held;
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
  // (An atomic pointer holds what its pointer slot holds.)
  if (const QualType Held = atomicPointerType(Made.Type); !Held.isNull())
    Made.Type = Held;
  Made.Object = Up.Object;
  Made.bThroughMemory = Up.bThroughMemory || Step.Kind == EStep::Deref ||
                        (Step.Kind == EStep::Any && Step.Index > 0);
  Made.bConcrete = Up.bConcrete && !isWildcard(Step);
  Made.bEndsInAny = Step.Kind == EStep::Any;
  Made.Depth = Up.Depth + (Step.Kind == EStep::Any ? 0 : 1);
}

unsigned CFlowSolver::CImpl::stepPlace(unsigned Id, CStep Step) {
  // (The budget's work: a step reads and copies the place's whole path.)
  // Past the path limit: `Any` takes every step (SOLVER.md §1). (With the
  // lists: a member taken so past the path limit's `Any` that is one the
  // phase rows follow, or an object holding one, is what no one place names
  // there: a cut, phaseCut.)
  if (Places[Id].bEndsInAny) {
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
  if (Step.Kind != EStep::Any && Places[Id].Depth >= Options.PathLimit) {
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
  return intern(Place);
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
    return Parent;
  case EStep::Deref:
    if (Parent.isNull())
      return {};
    if (Parent->isReferenceType() || Parent->isAnyPointerType() ||
        Parent->isBlockPointerType())
      return Parent->getPointeeType();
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

void CFlowSolver::CImpl::pendInitials(const CCellObject &Object,
                                      const CCells &Named) {
  // (As initial asks.)
  if (Object.bParameter && !Object.bTaken)
    for (const unsigned Cell : Named.Cells)
      if (!Places[Places[Cell].Root].Place.Context &&
          !InitialsAsked.contains(Cell))
        InitialsPending.insert(Cell);
}

bool CFlowSolver::CImpl::endedDropped() const {
  // Not across a suspension, which makes what has an entry stale. Not where a
  // join can ask for the first values of several cells of parameters (initial),
  // which it does in the order of the map: only a cell that is given something
  // here has an entry on one side of it alone.
  llvm::SmallDenseSet<int, 4> Given;
  bool bSeveral = false;
  auto Mentioned = [&](const COperand &Operand) {
    if (Operand.Kind != EOperand::Place && Operand.Kind != EOperand::Object &&
        Operand.Kind != EOperand::Address)
      return;
    const int Object = Places[Operand.Id].Object;
    if (Object < 0 || !Plan.Objects[Object].bParameter ||
        Plan.Objects[Object].bTaken)
      return;
    Given.insert(Object);
    bSeveral |= Plan.Objects[Object].Kind != ECellKind::Scalar &&
                Plan.Objects[Object].Kind != ECellKind::Handle;
  };
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Each : Block.Instructions)
      switch (Each.Op) {
      case EOp::Suspend:
        return false;
      case EOp::Load:
      case EOp::Param:
      case EOp::Decl:
      case EOp::Ends:
      case EOp::Unwound:
        break;
      default:
        Mentioned(Each.Target);
        for (const COperand &Operand : Each.Operands)
          Mentioned(Operand);
        break;
      }
  return !bSeveral && Given.size() <= 1;
}

const CCells &CFlowSolver::CImpl::cellsOf(unsigned Id) {
  if (const auto It = CellCache.find(Id); It != CellCache.end())
    return It->second;
  CCells Made;
  if (Places[Id].Object < 0)
    return CellCache[Id] = std::move(Made);
  const CCellObject &Object = Plan.Objects[Places[Id].Object];
  const unsigned Root = Places[Id].Root;
  if (Object.Kind == ECellKind::Scalar || Object.Kind == ECellKind::Handle) {
    // One cell: a member of a trusted handle is a joining store into it (no
    // aggregate holds one, §1.C.1).
    Made.Cells.push_back(Root);
    Made.bExact = Id == Root;
    pendInitials(Object, Made);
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
  pendInitials(Object, Made);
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
  // (KeptConstParameters: the place of a buffer owner stands for its
  // elements, as a part a declaration gives designates its object: what a
  // value loaded out of it points to is what an element points to, reached
  // from it through a pointer, never its own buffer: a pointer element's
  // pointee isn't a part of the container.)
  const bool bElements = IR.bLentByDeclaration && !Type.isNull() &&
                         ownsBuffer(ownerKindOf(Type, Context));
  Value.add(
      placeTarget(stepPlace(Id, bElements ? CStep{EStep::Any, nullptr, 1}
                                          : CStep{EStep::Deref, nullptr, -1})));
  if (Type.isNull() ||
      (!Declared->isReferenceType() &&
       (Type->isAnyPointerType() || Type->isBlockPointerType() ||
        Type->isMemberPointerType())))
    Value.add(CTarget::make(ETarget::Null, 0, false));
  return Value;
}

CValue CFlowSolver::CImpl::initial(unsigned Cell) {
  // Before the root stores into it: what a by-value parameter was given
  // (its declaration's, as of memory); `uninit` of anything else, also of a
  // parameter of a closure's body lowered where it runs, which each run gives.
  if (startsWithNothing(Cell))
    return *Nothing;
  if (InitialsAsked.insert(Cell).second)
    InitialsPending.remove(Cell);
  return memoryValue(Cell);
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
  if (const auto It = S.Cells->find(Cell); It != S.Cells->end())
    return *It->second;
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
      for (const FieldDecl *Field : Class->fields())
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
  usedTemporary(S, Id);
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
      CValue Held = cellValue(S, Cell);
      bStale |= Held.bStale;
      if (Named.Cells.size() == 1)
        Value = std::move(Held);
      else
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
    // An element of an array of pointers declared so (staticStorageArray).
    case EOp::Element: {
      if (Defining.Target.Kind == EOperand::Place) {
        Add(staticArrayOf(IR.Places[Defining.Target.Id]));
        break;
      }
      llvm::SmallVector<const Decl *, 2> Arrays;
      namedDeclarations(Defining.Target, Arrays, Seen);
      for (const Decl *Array : Arrays)
        Add(staticStorageArray(Array) ? Array : nullptr);
      break;
    }
    case EOp::Base:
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
      if (!bExact)
        isRead(ERead::OpenGiven, Cell);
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
    else bMut |= Target.mut();
  }
  Kept.add(CTarget::make(ETarget::Unknown, 0, bMut));
  // The places the cap cut: the instruction leaves them.
  capped(Value, Kept);
  Value = std::move(Kept);
  return true;
}

static const FieldDecl *captureMemberOf(const CXXRecordDecl *Closure,
                                        const Decl *Anchor);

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
  if ((bFilling || bInitializing) && bOnePlace && !S.Cells->count(Cell))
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
    const CHeldValue Held(std::move(Settled));
    for (const unsigned Cell : Named.Cells) {
      // (The budget's work: each target stored into a cell; past it, the
      // solve stops.)
      if (!bForeign &&
          storeEffect(S, Destination, Id, Cell, Stored) != EStoreEffect::Join) {
        S.Cells.change()[Cell] = Held;
        continue;
      }
      auto [It, bNew] = S.Cells.change().try_emplace(Cell);
      if (bNew)
        It->second = initial(Cell);
      It->second.join(Held, Cell, LastJoins);
      settle(It->second);
    }
    return;
  }
  // OPEN: joined into its contents; what loaded it is taken again.
  for (const unsigned Cell : Named.Cells) {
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
    hasGrown(ERead::OpenGiven, Cell);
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
    if (Target.kind() == ETarget::Place) {
      if (IR.bLentByDeclaration && !inCell(Target.id()))
        if (const auto &Path = Places[Target.id()].Place.Path;
            !Path.empty() && Path.back().Kind == EStep::Field)
          if (StoredInMemory.insert(Path.back().Declaration).second)
            hasGrown(ERead::StoredInMemory, 0, Path.back().Declaration);
      storePlace(S, Destination, Target.id(), Value, Stored);
    }
    bUnknown |= Target.kind() == ETarget::Unknown;
  }
  // A destination that can't be told: a store into memory, which joins into
  // every OPEN cell of the type stored (it can't name an EXACT one, by the
  // pass; reviews/solver-5 U1): none does nothing.
  if (bUnknown)
    for (const unsigned Cell : openCells()) {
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
  // `uninit` (or what can't be told) from then, as one without an entry does;
  // an OPEN one and memory are as they are.
  CValue Value;
  Value.add(bBegins ? unknownTarget(CurrentSite)
                    : CTarget::make(ETarget::Uninit, 0, false));
  for (const CTarget Target : Ended.Targets)
    if (Target.kind() == ETarget::Place && isExactCell(Target.id())) {
      storePlace(S, Ended, Target.id(), Value);
      // (A cell without an entry holds its initial content: what has ended
      // costs the joins after it nothing. A closure's body lowered at each of
      // its runs has places of its own in each.)
      if (!Places[Places[Target.id()].Root].Place.Context &&
          !(bEndedDropped && dropsEnded(Places[Target.id()].Object)))
        continue;
      const llvm::SmallVector<unsigned, 4> Cells(
          cellsOf(Target.id()).Cells.begin(), cellsOf(Target.id()).Cells.end());
      for (const unsigned Cell : Cells)
        if (const auto It = S.Cells->find(Cell);
            It != S.Cells->end() && *It->second == initial(Cell)) {
          S.Cells.change().erase(Cell);
          bAnyDropped |= !Places[Places[Target.id()].Root].Place.Context;
        }
    }
}

const std::optional<llvm::SmallVector<unsigned, 0>> &
CFlowSolver::CImpl::cellsLeft(unsigned Block, unsigned Index) {
  const auto [It, bNew] = CellsLeft.try_emplace(FirstSite[Block] + Index);
  if (!bNew)
    return It->second;
  llvm::SmallVector<unsigned, 0> Cells;
  for (const COperand &Place : IR.Blocks[Block].Instructions[Index].Operands) {
    if (Place.Kind != EOperand::Place && Place.Kind != EOperand::Object)
      return It->second;
    if (!isExactCell(Place.Id))
      continue;
    // (Of one cell, whose content a store replaces, storeEffect, and which
    // stays, end.)
    if (!Places[Place.Id].bConcrete ||
        Places[Places[Place.Id].Root].Place.Context ||
        (bEndedDropped && dropsEnded(Places[Place.Id].Object)) ||
        cellsOf(Place.Id).Cells != llvm::ArrayRef(Place.Id))
      return It->second;
    Cells.push_back(Place.Id);
  }
  It->second = std::move(Cells);
  return It->second;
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

/// Whether \p Variable, captured by a closure, is a whole object: a variable of
/// its own type, or a reference bound to one (not to a member or an element,
/// nor a parameter, which its caller binds).
static bool wholeVariable(const VarDecl *Variable) {
  for (int Depth = 0; Variable && Depth < 16; ++Depth) {
    if (!Variable->getType()->isReferenceType())
      return true;
    const Expr *Init =
        isa<ParmVarDecl>(Variable) ? nullptr : Variable->getInit();
    const auto *Named =
        Init ? dyn_cast<DeclRefExpr>(Init->IgnoreParenImpCasts()) : nullptr;
    Variable = Named ? dyn_cast<VarDecl>(Named->getDecl()) : nullptr;
  }
  return false;
}

/// Whether \p Place is a whole local or temporary: also one a closure captures,
/// by reference the variable, by copy the closure's own member.
static bool wholeLocalPlace(const CPlace &Place) {
  const bool bClosureMember = [&] {
    if (Place.Path.empty() || Place.Path[0].Kind != EStep::Field)
      return false;
    const auto *Field =
        dyn_cast_or_null<FieldDecl>(Place.Path[0].Declaration);
    const auto *Closure =
        Field ? dyn_cast<CXXRecordDecl>(Field->getParent()) : nullptr;
    if (!Closure || !Closure->isLambda())
      return false;
    if (!Field->getType()->isReferenceType())
      return Place.Path.size() == 1;
    // (By reference: what the variable is, an init capture's its initializer.)
    if (Place.Path.size() > 2 ||
        (Place.Path.size() == 2 && Place.Path[1].Kind != EStep::Deref))
      return false;
    llvm::DenseMap<const ValueDecl *, FieldDecl *> Captures;
    FieldDecl *ThisField = nullptr;
    Closure->getCaptureFields(Captures, ThisField);
    for (const auto &[Variable, Captured] : Captures)
      if (Captured == Field)
        return wholeVariable(dyn_cast<VarDecl>(Variable));
    return false;
  }();
  switch (Place.Root) {
  case ERoot::Local:
  case ERoot::Temporary:
    return Place.Path.empty() || bClosureMember;
  case ERoot::This:
    return bClosureMember;
  case ERoot::Captured:
    return Place.Path.empty() &&
           wholeVariable(dyn_cast_or_null<VarDecl>(Place.anchorDecl()));
  case ERoot::ParamReferent:
  case ERoot::Global:
  case ERoot::ThreadLocal:
  case ERoot::StaticLiteral:
  case ERoot::Heap:
  case ERoot::ReturnSlot:
  case ERoot::Exception:
  case ERoot::Synthetic:
  case ERoot::MakerObject:
    return false;
  }
  return false;
}

/// Whether what a method declares nothing of its parameter of the type \p Given
/// returns by \p Result can refer to the argument, as it can of a function: a
/// reference or pointer that isn't to const, where the types allow it. Of a
/// number given by reference, only a pointer or reference to its own type.
static bool changeableGivenBack(QualType Result, QualType Given,
                                const ASTContext &Context,
                                CTypeSummary *Types) {
  if (!Given->isReferenceType() && !Given->isPointerType())
    return false;
  const QualType Object = Given->isPointerType() ? Given->getPointeeType()
                                                 : Given.getNonReferenceType();
  if (Object.isConstQualified() || Object->isFunctionType())
    return false;
  const bool bRefers = Result->isReferenceType() || Result->isPointerType();
  if (!bRefers && !Result->isRecordType())
    return false;
  if (Object->isArithmeticType() || Object->isEnumeralType())
    return bRefers &&
           (Given->isPointerType()
                ? mayBeOrCarry(Result->getPointeeType(), Object, Context)
                : Context.hasSameUnqualifiedType(Result->getPointeeType(),
                                                 Object));
  return Types && Types->canHold(Result, Object);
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
  // A local given to a parameter that gives it back by its declaration
  // (givesArgumentBack), of a call giving an lvalue reference or a pointer
  // (not a move's rvalue reference): what the result designates may be it
  // (KeptConstParameters' lent local).
  // (An argument of a type that can't carry a view given by value is never
  // given back.)
  const auto *Member = dyn_cast_or_null<CXXMethodDecl>(Callee);
  const unsigned Shift = Form == ECallForm::Call && Member &&
                                 Member->isImplicitObjectMemberFunction()
                             ? 1
                             : 0;
  auto ByValueViewFree = [&](unsigned iArgument) {
    if (iArgument < Shift || iArgument - Shift >= Callee->getNumParams())
      return false;
    const QualType Parameter =
        Callee->getParamDecl(iArgument - Shift)->getType();
    return !Parameter->isReferenceType() && !Parameter->isPointerType() &&
           !Parameter->isDependentType() && !canReferBack(Parameter, Context);
  };
  if (Form == ECallForm::Call && Callee &&
      (Callee->getReturnType()->isLValueReferenceType() ||
       Callee->getReturnType()->isPointerType()))
    for (unsigned iArgument = 0; iArgument < Arguments.size(); ++iArgument)
      if (givesArgumentBack(Callee, iArgument) &&
          !(IR.bLentByDeclaration && ByValueViewFree(iArgument)))
        for (const CTarget Target : Arguments[iArgument].Targets)
          if (Target.kind() == ETarget::Place &&
              Places[Target.id()].Place.Root == ERoot::Local)
            if (const Decl *Local = Places[Target.id()].Place.anchorDecl())
              GivenBackLocals.insert(Local);
  // An object that keeps what a parameter declared DMibKeepsArgument of its
  // constructor or member function is given (KeptConstParameters): the
  // argument itself (keepsArgumentItself), and what a copy of its value
  // refers to by the parameter's type (canReferBack).
  if (IR.bLentByDeclaration && Callee) {
    const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
    const bool bObjectFirst = Form == ECallForm::Call && Method &&
                              Method->isImplicitObjectMemberFunction() &&
                              !isa<CXXConstructorDecl>(Method);
    const CValue *Object = Form == ECallForm::Construct         ? ResultObject
                           : bObjectFirst && !Arguments.empty() ? &Arguments[0]
                                                                : nullptr;
    const unsigned Offset = bObjectFirst ? 1 : 0;
    if (Object)
      for (unsigned i = 0;
           i < Callee->getNumParams() && i + Offset < Arguments.size(); ++i) {
        if (!keepsArgument(Callee, i))
          continue;
        const CValue &Given = Arguments[i + Offset];
        const QualType Type = Callee->getParamDecl(i)->getType();
        CValue Kept;
        if (keepsArgumentItself(Callee, i))
          Kept.join(Given);
        if (canReferBack(Type.getNonReferenceType(), Context))
          Kept.join(Type->isReferenceType() ? load(S, Given) : Given);
        for (const CTarget Target : Object->Targets)
          if (Target.kind() == ETarget::Place)
            keep(Target.id(), Kept);
      }
    // A copy or move the compiler makes: what the copied object designates.
    if (Object && copiesDesignations(Callee) && Offset < Arguments.size())
      copyKeptBy(*Object, Arguments[Offset]);
    // A result by value that contains or holds a view of what a parameter
    // declared so is given (resultRefersToParameter): it keeps the argument
    // (of an object given by value, the object, whose designations it
    // keeps).
    const unsigned First = Method && Method->isImplicitObjectMemberFunction() &&
                                   !isa<CXXConstructorDecl>(Method)
                               ? 1
                               : 0;
    if (Form == ECallForm::Call && ResultObject &&
        !Callee->getReturnType()->isReferenceType() &&
        !Callee->getReturnType()->isPointerType())
      for (unsigned i = 0;
           i < Callee->getNumParams() && i + First < Arguments.size(); ++i)
        if (resultDesignatesParameter(Callee, i))
          for (const CTarget Target : ResultObject->Targets)
            if (Target.kind() == ETarget::Place)
              keep(Target.id(), Arguments[i + First]);
    // Of a parameter declared DMibResultHoldsCopyOfArgument, what the argument
    // holds.
    if (Form == ECallForm::Call && ResultObject)
      for (unsigned i = 0;
           i < Callee->getNumParams() && i + First < Arguments.size(); ++i)
        if (resultHoldsCopyOfParameter(Callee, i)) {
          const CValue Held = heldByArgument(S, Arguments[i + First],
                                             Callee->getParamDecl(i)->getType());
          for (const CTarget Target : ResultObject->Targets)
            if (Target.kind() == ETarget::Place)
              keep(Target.id(), Held);
        }
    // Of the object form, the object it is called on.
    if (Form == ECallForm::Call && ResultObject && First == 1 &&
        !Arguments.empty() && resultDesignatesObject(Callee) &&
        !Callee->getReturnType()->isReferenceType() &&
        !Callee->getReturnType()->isPointerType())
      for (const CTarget Target : ResultObject->Targets)
        if (Target.kind() == ETarget::Place)
          keep(Target.id(), Arguments[0]);
  }
  CValue Result;
  // What a callee's body converts of what it is given: this root's own
  // conversions too (a conversion summary is of every callee it calls).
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
    // (KeptConstParameters: but for what the method declares to give back, or
    // can by its types.)
    for (unsigned i = 0; IR.bLentByDeclaration && i < Arguments.size(); ++i) {
      const ParmVarDecl *Given = messageParameter(Instruction, i);
      if (resultDesignatesParameter(Given)) {
        for (const CTarget Target : Arguments[i].Targets)
          if (Target.kind() == ETarget::Place &&
              Places[Target.id()].Place.Root == ERoot::Local)
            if (const Decl *Local = Places[Target.id()].Place.anchorDecl())
              GivenBackLocals.insert(Local);
        if (ResultObject)
          for (const CTarget Target : ResultObject->Targets)
            if (Target.kind() == ETarget::Place) {
              const auto [It, bNew] = KeptBy.try_emplace(Target.id());
              if (It->second.join(Arguments[i]) || bNew) {
                hasGrown(ERead::Kept, Target.id());
                ++nKeptVersion;
              }
            }
      } else if (!Given ||
                 !changeableGivenBack(cast<ObjCMessageExpr>(Instruction.Source)
                                          ->getMethodDecl()
                                          ->getReturnType(),
                                      Given->getType(), Context, Types))
        continue;
      Result.join(Arguments[i]);
    }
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
  } else {
    // (A call the lists say gives an entry of a listed collection gives that
    // entry and nothing else, of an annotated collection or not: no
    // `unknown` beside it (the coordinator's decision on the second audit's
    // F6; an accessor returning such an entry keeps its summary).)
    // (A pointer it gives may be null: a lookup that finds nothing.)
    // (KeptConstParameters: a callee that declares where its result comes
    // from, its body verified against that, gives a part or view of those
    // sources or null, nothing else: no `unknown` beside them, so a store
    // through it into a local's part is the local's.)
    const bool bDeclaredSources = IR.bLentByDeclaration &&
                                  Form == ECallForm::Call && Callee &&
                                  declaresResultSources(Callee);
    if (bDeclaredSources) {
      if (!Callee->getReturnType()->isReferenceType())
        Result.add(CTarget::make(ETarget::Null, 0, false));
      // (Or an object with static storage, which nothing names: what is put
      // there is kept.)
      if (returnsPartOrStatic(Callee))
        Result.add(unknownTarget(CurrentSite));
    } else
      Result.add(unknownTarget(CurrentSite));
    if (IR.bLentByDeclaration && Form == ECallForm::Call)
      Result.join(
          givenByClosure(S, dyn_cast_or_null<CallExpr>(Instruction.Source)));
    // (A pointer or reference to new storage that holds what an argument
    // holds, DMibResultHoldsCopyOfArgument: a view of that, which is what it
    // must not outlive.)
    if (IR.bLentByDeclaration && Form == ECallForm::Call && Callee &&
        !ResultObject)
      for (unsigned i = 0;
           i < Callee->getNumParams() && i + Shift < Arguments.size(); ++i)
        if (resultHoldsCopyOfParameter(Callee, i))
          Result.join(heldByArgument(S, Arguments[i + Shift],
                                     Callee->getParamDecl(i)->getType()));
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
      // (KeptConstParameters: a parameter by reference or pointer to const
      // gives back nothing of its argument unless declared to,
      // givesNothingBack, whatever the result's type can refer to.)
      // (A call through a value, a function pointer, a pointer to member or
      // a block, names no function, and a type carries no declaration of what
      // a result designates: it designates nothing it was given.)
      const bool bThroughValue =
          Instruction.Op == EOp::Call &&
          static_cast<ECall>(Instruction.Kind) == ECall::Indirect;
      // (KeptConstParameters: a pointer result, by its declared type, can't
      // be the address of an integer, bool or enumeration given by reference
      // or pointer (an in/out size or status), a whole local, when it points to
      // another object type that can't be that integer nor carry a pointer to
      // it (mayBeOrCarry): `CNode *fg_Find(int &_Size)` gives a node, not
      // `_Size`, while a `void *` or `char *` result may well be one that is
      // given by its address. The
      // declared type decides; a declaration that the call gives the argument
      // back decides first.)
      const bool bIntegerReferenceUnrelated = [&] {
        if (!IR.bLentByDeclaration || Form != ECallForm::Call || !Callee ||
            ResultType.isNull() || !ResultType->isPointerType() ||
            iArgument < Shift || iArgument - Shift >= Callee->getNumParams())
          return false;
        const QualType Given = Callee->getParamDecl(iArgument - Shift)->getType();
        if (Given->isDependentType())
          return false;
        // (Of a pointer parameter the out parameter form, `int *o_pExact`,
        // `&Status`: of one integer, bool, enumeration or number, not a
        // buffer of characters or bytes, whose elements a result may well
        // point into.)
        if (!Given->isReferenceType() &&
            !(Given->isPointerType() &&
              !Given->getPointeeType()->isCharType() &&
              !Given->getPointeeType()->isChar8Type() &&
              !Given->getPointeeType()->isStdByteType()))
          return false;
        const QualType Referent = Given->isPointerType()
                                      ? Given->getPointeeType()
                                      : Given.getNonReferenceType();
        if (!(Referent->isIntegralOrEnumerationType() ||
              Referent->isFloatingType()) ||
            (Given->isPointerType() &&
             (Referent->isWideCharType() || Referent->isChar16Type() ||
              Referent->isChar32Type())))
          return false;
        // (Given by reference it is beside what is made, `void *f_Alloc(umint
        // &_Size)`, `m_Pool.f_New(_ID, this)`, whatever it is a part of: only a
        // pointer to its own type can be a view of it. Anything else that is one
        // is declared so. R221, R237.)
        if (Given->isReferenceType())
          return ResultType->getPointeeType()
                     .getCanonicalType()
                     .getUnqualifiedType() !=
                 Referent.getCanonicalType().getUnqualifiedType();
        // Of a WHOLE local (or temporary) integer alone: a member, a base, an
        // element or a decayed array also gives the object around it back (a
        // container-of, an object placed in a buffer of integers).
        for (const CTarget Target : Arguments[iArgument].Targets) {
          if (Target.kind() == ETarget::Null)
            continue;
          if (Target.kind() != ETarget::Place)
            return false;
          const CPlace &Object = Places[Target.id()].Place;
          const QualType Whole = Places[Target.id()].Type;
          if (!wholeLocalPlace(Object) || Whole.isNull() ||
              !(Whole.getNonReferenceType()->isIntegralOrEnumerationType() ||
                Whole.getNonReferenceType()->isFloatingType()))
            return false;
        }
        return !mayBeOrCarry(ResultType->getPointeeType(), Referent, Context);
      }();
      // (Of a closure what its body gives back, not each argument whose type
      // would do.)
      const bool bNotOfClosure =
          IR.bLentByDeclaration && Form == ECallForm::Call && Callee &&
          iArgument >= Shift &&
          !closureMayGiveBack(dyn_cast<CXXMethodDecl>(Callee), iArgument - Shift,
                              IR.Owner, Context);
      const bool bRefers =
          !(IR.bLentByDeclaration && Form == ECallForm::Call &&
            (givesNothingBack(Callee, iArgument) || bThroughValue)) &&
          // (Declared to give it back, by DMibReturnsReachable() reached
          // through what its type can't tell: the declaration decides.)
          ((IR.bLentByDeclaration && Form == ECallForm::Call &&
            givesArgumentBack(Callee, iArgument)) ||
           (!bIntegerReferenceUnrelated && !bNotOfClosure &&
            resultMayReferToOperand(Contracts, Contract, Callee, Form,
                                    ResultType, iArgument, Objects, Context,
                                    Types)));
      if (bRefers) {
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
        // (D27: of a view type (ViewTypes) or a class declared an iterator
        // (DMibEntryIterator), a member declared DMibReturnsPart() or
        // DMibReturnsReachable() gives what the view designates, the
        // collection it views, not the view.)
        const auto DeclaredIterator = [&](const CXXRecordDecl *Class) {
          for (const CXXRecordDecl *Each = Class; Each;
               Each = dyn_cast_or_null<CXXRecordDecl>(Each->getDeclContext()))
            for (const TagDecl *Redeclared : Each->redecls())
              for (const auto *Annotation :
                   Redeclared->specific_attrs<AnnotateAttr>())
                if (Annotation->getAnnotation() == "malterlib-entry-iterator")
                  return true;
          return false;
        };
        // (Of a class declared an iterator (DMibEntryIterator), its
        // `operator *`, `operator ->` and conversion operators give the
        // entry it designates, as a member declared so does: what a range-for
        // over such an iterator object takes from it, what a conversion to the
        // entry pointer gives.)
        const bool bIteratorAccess =
            IR.bLentByDeclaration && Form == ECallForm::Call &&
            iArgument == 0 && Offset == 1 && Method &&
            (isa<CXXConversionDecl>(Method) ||
             Method->getOverloadedOperator() == OO_Star ||
             Method->getOverloadedOperator() == OO_Arrow) &&
            DeclaredIterator(Method->getParent());
        std::optional<CValue> Held;
        if (IR.bLentByDeclaration && Form == ECallForm::Call &&
            iArgument == 0 && Offset == 1 && Method->getParent()->isLambda() &&
            closureGives(Method, Context) == EClosureGives::Held)
          Held = heldByCaptures(S, Arguments[iArgument]);
        if (Held) {
          // (A closure in place that gives back what an object it captured
          // holds: that, never the closure or the object.)
          Result.join(*Held);
        } else if (IR.bLentByDeclaration && Form == ECallForm::Call &&
                   iArgument == 0 && Offset == 1 &&
                   (resultDesignatesObject(Callee) || bIteratorAccess) &&
                   (isDefaultViewType(
                        Context.getCanonicalTagType(Method->getParent()),
                        Context) ||
                    DeclaredIterator(Method->getParent()))) {
          // (KeptConstParameters: the object form of a view type (ViewTypes)
          // gives what the view designates, as a copy of the view does: what
          // it keeps (KeptBy of it and what holds it), never the view
          // object.)
          for (const CTarget Target : Arguments[iArgument].Targets) {
            if (Target.kind() != ETarget::Place)
              continue;
            for (int At = static_cast<int>(Target.id()); At >= 0;
                 At = Places[static_cast<unsigned>(At)].Parent)
              if (const CValue *Found = keptIn(static_cast<unsigned>(At))) {
                Result.join(*Found);
                // (A local it designates is given back by this call, as by
                // a parameter declared so: lent, judged where it is kept.)
                for (const CTarget Kept : Found->Targets)
                  if (Kept.kind() == ETarget::Place &&
                      Places[Kept.id()].Place.Root == ERoot::Local)
                    if (const Decl *Local =
                            Places[Kept.id()].Place.anchorDecl())
                      GivenBackLocals.insert(Local);
              }
          }
        } else if (IR.bLentByDeclaration && !Parameter.isNull() &&
                   !ResultType.isNull() && Parameter->isReferenceType() &&
                   !ResultType->isReferenceType() &&
                   Parameter.getNonReferenceType()->isPointerType() &&
                   Parameter.getNonReferenceType()
                           .getCanonicalType()
                           .getUnqualifiedType() ==
                       ResultType.getCanonicalType().getUnqualifiedType()) {
          // (KeptConstParameters: a pointer by value given of a reference to
          // a pointer of its type is that pointer's value, what it points
          // to, not the pointer: `fg_Min(pA, pB)`.)
          Result.join(load(S, Arguments[iArgument]));
        } else if (IR.bLentByDeclaration && !Parameter.isNull() &&
                   !ResultType.isNull() && Parameter->isPointerType() &&
                   Parameter->getPointeeType()->isPointerType() &&
                   ResultType->isPointerType() &&
                   Parameter->getPointeeType()
                           .getCanonicalType()
                           .getUnqualifiedType() ==
                       ResultType.getCanonicalType().getUnqualifiedType()) {
          // (KeptConstParameters: a pointer to a pointer of the result's own
          // type, what a call that fills or makes one is given the address
          // of (`pExtension = fg_Create(&pExtension)`), gives a pointer of
          // that type, which is what the slot holds or another one, never
          // the address of the slot, which is not of the result's type.)
          Result.join(load(S, Arguments[iArgument]));
        } else if (IR.bLentByDeclaration && Form == ECallForm::Call && Callee &&
                   iArgument >= Offset &&
                   iArgument - Offset < Callee->getNumParams() &&
                   resultReachableFromParameter(Callee, iArgument - Offset) &&
                   !returnsPartOfParameter(Callee, iArgument - Offset) &&
                   !Arguments[iArgument].Targets.empty() &&
                   llvm::all_of(
                       Arguments[iArgument].Targets,
                       [&](const CTarget Target) {
                         // (A local pointer given by reference: what is
                         // reachable from it is what it points to, never the
                         // local pointer, of a result that isn't a pointer
                         // of its own type.)
                         if (Target.kind() != ETarget::Place ||
                             ResultType.isNull() ||
                             !(ResultType->isReferenceType() ||
                               ResultType->isPointerType()))
                           return false;
                         const QualType Held = Places[Target.id()].Type;
                         return !Held.isNull() && Held->isPointerType() &&
                                Held.getCanonicalType().getUnqualifiedType() !=
                                    ResultType->getPointeeType()
                                        .getCanonicalType()
                                        .getUnqualifiedType();
                       })) {
          Result.join(load(S, Arguments[iArgument]));
        } else if (!Parameter.isNull() &&
                   (Parameter->isReferenceType() ||
                    Parameter->isPointerType()) &&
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
  // (KeptConstParameters: a result by value that can't carry a view, by its
  // instantiated type (an arithmetic or enumeration value, a class holding
  // no view), designates nothing, whatever the callee's declarations or a
  // forward in its body say of what it is given.)
  if (IR.bLentByDeclaration && Form == ECallForm::Call && Callee) {
    // (Of the call as written where it is instantiated: the callee's
    // declared result may name its template's parameters.)
    const auto *Made = dyn_cast_or_null<CallExpr>(Instruction.Source);
    const QualType Given = Made ? Made->getType() : Callee->getReturnType();
    const bool bByValue =
        Made ? Made->isPRValue() : !Callee->getReturnType()->isReferenceType();
    if (bByValue && !Given.isNull() && !Given->isPointerType() &&
        !Given->isVoidType() && !Given->isDependentType() &&
        !canReferBack(Given, Context)) {
      CValue Plain;
      Plain.bStale = Result.bStale;
      for (const CTarget Target : Result.Targets)
        if (Target.kind() != ETarget::Place)
          Plain.add(Target);
      Result = std::move(Plain);
    }
  }
  if (ResultObject)
    store(S, *ResultObject, Result);
  else
    setRegister(S, Instruction.Result, std::move(Result));
  // What a summarized callee writes through what it is given; of a
  // constructor, also into the object it makes.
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
          S.Cells.change()[Cell] = After;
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
            if (Target.kind() != ETarget::Place) {
              Held.push_back(unknownTarget(CurrentSite));
              continue;
            }
            bool bStale = false;
            const CValue Loaded = loadPlace(
                S, stepPlace(Target.id(), {EStep::Field, Member, -1}), bStale);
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
        if (Target.kind() != ETarget::Place) {
          More.push_back(Target);
          continue;
        }
        if (Step.Kind == EStep::Deref ||
            (Step.Kind == EStep::Any && Step.Index > 0)) {
          // What it held on the default's entry: what it holds here.
          bool bStale = false;
          const CValue Held = loadPlace(S, Target.id(), bStale);
          for (const CTarget Each : Held.Targets)
            if (Each.kind() != ETarget::Null)
              More.push_back(Each.withMut(Each.mut() && Target.mut()));
        } else {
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
        const CValue Of = placeOf(Target.id());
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
    // A closure keeps what its captures hold (KeptConstParameters): of a
    // capture by reference the captured object, of one by copy what the copy
    // designates.
    if (IR.bLentByDeclaration)
      for (const CTarget Target : Destination.Targets) {
        if (Target.kind() != ETarget::Place)
          continue;
        const int Closure = Places[Target.id()].Parent;
        if (Closure < 0)
          continue;
        const QualType Type = Places[static_cast<unsigned>(Closure)].Type;
        if (const CXXRecordDecl *Class =
                Type.isNull() ? nullptr : Type->getAsCXXRecordDecl();
            Class && Class->isLambda())
          keep(static_cast<unsigned>(Closure), Value);
      }
    break;
  }
  case EOp::Call: {
    llvm::SmallVector<CValue, 4> Arguments;
    for (const COperand &Operand : Instruction.Operands) {
      Arguments.push_back(valueOf(S, Operand));
      for (const CTarget Target : Arguments.back().Targets)
        if (Target.kind() == ETarget::Place)
          usedTemporary(S, Target.id());
    }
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
        copyKeptBy(Arguments[0], Arguments[1]);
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
    for (const COperand &Operand : Instruction.Operands) {
      Arguments.push_back(valueOf(S, Operand));
      for (const CTarget Target : Arguments.back().Targets)
        if (Target.kind() == ETarget::Place)
          usedTemporary(S, Target.id());
    }
    const CValue Made = valueOf(S, Instruction.Target);
    const auto *Constructor =
        dyn_cast_or_null<CXXConstructorDecl>(Instruction.Declaration);
    // A trivial default constructor sets nothing; a trivial copy or move,
    // or a trusted handle's own, is a cell copy.
    if (Constructor && Constructor->isTrivial() &&
        Constructor->isDefaultConstructor()) {
      break;
    }
    if (Constructor && Constructor->isCopyOrMoveConstructor() &&
        (Constructor->isTrivial() || isTrustedOperation(Constructor, Types)) &&
        Arguments.size() == 1) {
      if (!copyCells(S, Made, Arguments[0]))
        store(S, Made, load(S, Arguments[0]));
      copyKeptBy(Made, Arguments[0]);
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
      // Somewhere in the array the pointer is into, never the same
      // element: of an element, the element `*`; of anything else,
      // somewhere in or around the object (SOLVER.md §3).
      const unsigned Id = Target.id();
      const int Parent = Places[Id].Parent;
      // (With the lists: a constant offset past 0 into what a pointer points
      // to, `p[1]`, is that element of it, one place: of an element of a
      // known index, the element that far past it; of what a pointer points
      // to, its element of the offset. CInstruction::Offset.)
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
    for (auto &[Cell, Value] : S.Cells.change())
      if (!Value->bStale) {
        CValue Stale = *Value;
        Stale.bStale = true;
        Value = std::move(Stale);
      }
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
  case EOp::Param:
    // (Of a closure's body lowered where something runs it: given again. What a
    // reference refers to is no cell.)
    if (Instruction.Context && Instruction.Target.Kind == EOperand::Place &&
        inCell(Instruction.Target.Id))
      for (const unsigned Cell : cellsOf(Instruction.Target.Id).Cells)
        S.Cells.change()[Cell] = memoryValue(Cell);
    break;
  case EOp::Coret:
  case EOp::Throw:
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
    if (const auto &Cells = cellsLeft(Block, Index)) {
      auto &Held = S.Cells.change();
      for (const unsigned Cell : *Cells)
        Held[Cell] = Nothing;
      break;
    }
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

void CFlowSolver::CImpl::onlyLive(CState &S, const llvm::BitVector &Live) {
  // The registers not live there are dropped by remove_if: the map closes
  // the gap an erase leaves by moving a later entry into it, so erasing
  // while iterating skips entries and erases buckets that hold none (the
  // count wrapped below zero, and each insertion then doubled the table).
  S.Registers.remove_if([&](const auto &Entry) {
    return Entry.first >= Live.size() || !Live.test(Entry.first);
  });
}

void CFlowSolver::CImpl::cutWhatStays(CState &From, unsigned Block) {
  for (const auto &[Cell, Has] : *In[Block].Cells) {
    if (!CutsAt.contains({Block, Cell}))
      continue;
    const auto It = From.Cells->find(Cell);
    const CHeldValue Held =
        It == From.Cells->end() ? initialHeld(Cell) : It->second;
    if (!Held.places())
      continue;
    CValue Cut = *Held;
    settle(Cut, 0, true);
    From.Cells.change()[Cell] = std::move(Cut);
  }
  for (auto &[Register, Value] : From.Registers)
    if (CutsAt.contains({Block, Register | RegisterBit}))
      settle(Value, Register, true);
}

void CFlowSolver::CImpl::reach(unsigned Block, const CState &From) {
  bool bChanged;
  if (bCutsStay) {
    CState Cut = From;
    cutWhatStays(Cut, Block);
    bChanged = joinState(In[Block], Cut, &LiveIn[Block], Block);
  } else
    bChanged = joinState(In[Block], From, &LiveIn[Block], Block);
  if (bChanged)
    Work->insert(Block);
}

bool CFlowSolver::CImpl::joinState(CState &Into, const CState &From,
                                   const llvm::BitVector *Live,
                                   unsigned KeptAt) {
  if (!From.bReached)
    return false;
  if (!Into.bReached) {
    Into = From;
    if (Live)
      onlyLive(Into, *Live);
    return true;
  }
  bool bChanged = false;
  // Cell by cell: a cell one side has no entry for holds its initial
  // content there.
  bool bPastCap = false;
  if (!Into.Cells.sameAs(From.Cells)) {
    auto &Cells = Into.Cells.change();
    auto Join = [&](CHeldValue &Held, unsigned Cell, const CHeldValue &Value) {
      if (!Held.join(Value, Cell, LastJoins))
        return false;
      bPastCap |= Held.places() > Options.TargetCap;
      return true;
    };
    unsigned nBoth = 0;
    for (auto &[Cell, Value] : Cells) {
      const auto It = From.Cells->find(Cell);
      if (It == From.Cells->end()) {
        bChanged |= Join(Value, Cell, initialHeld(Cell));
        continue;
      }
      ++nBoth;
      if (!Value.sameAs(It->second))
        bChanged |= Join(Value, Cell, It->second);
    }
    if (nBoth != From.Cells->size())
      for (const auto &[Cell, Value] : *From.Cells) {
        auto [It, bNew] = Cells.try_emplace(Cell);
        if (!bNew)
          continue;
        It->second = initialHeld(Cell);
        Join(It->second, Cell, Value);
        bChanged = true;
      }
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
  if (Into.Given != From.Given &&
      !std::includes(From.Given.begin(), From.Given.end(), Into.Given.begin(),
                     Into.Given.end())) {
    llvm::SmallVector<unsigned, 4> Both;
    std::set_intersection(Into.Given.begin(), Into.Given.end(),
                          From.Given.begin(), From.Given.end(),
                          std::back_inserter(Both));
    Into.Given = std::move(Both);
    bChanged = true;
  }
  // The cap on what the joins made.
  if (bChanged) {
    if (bPastCap)
      for (auto &[Cell, Value] : Into.Cells.change())
        if (settle(Value) && KeptAt != ~0u)
          nMostCuts = std::max(nMostCuts, ++CutsAt[{KeptAt, Cell}]);
    for (auto &[Register, Value] : Into.Registers)
      if (settle(Value, Register) && KeptAt != ~0u)
        nMostCuts =
            std::max(nMostCuts, ++CutsAt[{KeptAt, Register | RegisterBit}]);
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
      nullptr);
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
  bEndedDropped = !bPlain && endedDropped();
  // (D1a) What the closure's makers gave its captures, as this solve's
  // values (never of a callee's body, never without the lists).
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

void CFlowSolver::CImpl::findWaysOut() {
  const unsigned nBlocks = IR.Blocks.size();
  WaysOut.resize(nBlocks);
  for (unsigned Block = 0; Block < nBlocks; ++Block) {
    const CBlock &Made = IR.Blocks[Block];
    if (!Kept[Block] && Made.Instructions.size() == 1 &&
        Made.Instructions[0].Op == EOp::Unwound &&
        llvm::all_of(Made.Successors, [&](const CEdge &Edge) {
          const CBlock &To = IR.Blocks[Edge.Block];
          return Edge.Block != IR.Exit && Kept[Edge.Block] &&
                 To.Successors.empty() &&
                 llvm::all_of(To.Instructions, [](const CInstruction &Each) {
                   return Each.Op == EOp::Ends;
                 });
        }))
      WaysOut.set(Block);
  }
}

bool CFlowSolver::CImpl::fewPending(const CState &S, unsigned Way) const {
  unsigned nPending = 0;
  for (const unsigned Cell : InitialsPending)
    if (S.Cells->count(Cell) ||
        llvm::any_of(IR.Blocks[Way].Successors, [&](const CEdge &Edge) {
          return In[Edge.Block].Cells->count(Cell);
        }))
      ++nPending;
  return nPending <= 1;
}

CState CFlowSolver::CImpl::goesOut(const CState &S, unsigned Way) {
  CState Out;
  Out.bReached = S.bReached;
  Out.bSuspended = S.bSuspended;
  const CBlock &Made = IR.Blocks[Way];
  // (Nothing asks for it where no instruction follows.)
  if (InitialsPending.empty() &&
      llvm::all_of(Made.Successors, [&](const CEdge &Edge) {
        return IR.Blocks[Edge.Block].Instructions.empty();
      }))
    return Out;
  Out.Given = S.Given;
  llvm::BitVector Ended(IR.Places.size());
  for (const COperand &Place : Made.Instructions[0].Operands)
    // (A closure's own parameters, in a run, end there too.)
    if (isExactCell(Place.Id) &&
        (!Plan.Objects[Places[Place.Id].Object].bParameter ||
         Places[Place.Id].Place.Context))
      Ended.set(Place.Id);
  for (const auto &[Cell, Value] : *S.Cells) {
    const unsigned Root = Places[Cell].Root;
    if (Root >= Ended.size() || !Ended.test(Root))
      Out.Cells.change().try_emplace(Cell, Value);
  }
  for (const auto &[Register, Value] : S.Registers)
    if (Register < LiveIn[Way].size() && LiveIn[Way].test(Register))
      Out.Registers.try_emplace(Register, Value);
  return Out;
}

void CFlowSolver::CImpl::leaveBy(unsigned Way, const CState &S) {
  // (The cells of what ends are places, made in this order.)
  for (const COperand &Place : IR.Blocks[Way].Instructions[0].Operands)
    if (Left.insert(Place.Id).second && isExactCell(Place.Id))
      cellsOf(Place.Id);
  CurrentSite = FirstSite[Way] + 1;
  for (const CEdge &Edge : IR.Blocks[Way].Successors)
    reach(Edge.Block, S);
}

void CFlowSolver::CImpl::run(unsigned Block, CState S,
                             std::set<unsigned> *Work) {
  // The block, then on along every successor that only it reaches, with the
  // state in hand: a state is kept only where paths meet (SOLVER.md §4).
  // Without Work, a replay: the points, what is returned, the exit state,
  // the assertion.
  ChainStart = Block;
  struct CChained {
    unsigned Block;
    CState State;
    /// Only what goes out by it (goesOut).
    bool bLeaves = false;
  };
  llvm::SmallVector<CChained, 4> Chain;
  Chain.push_back({Block, std::move(S)});
  while (!Chain.empty()) {
    auto [At, State, bLeaves] = std::move(Chain.back());
    Chain.pop_back();
    if (Work)
      ++Passes[At];
    if (bLeaves) {
      leaveBy(At, State);
      continue;
    }
    if (!Work) {
      // The assertion on the state the block starts with.
      for (const auto &[Cell, Value] : *State.Cells)
        checkExact(*Value);
    }
    CState Before;
    const CBlock &Made = IR.Blocks[At];
    const unsigned nInstructions = Made.Instructions.size();
    const bool bThrowing = nInstructions && Made.Instructions.back().bThrows;
    // The way out that an exception of its last instruction takes, if it takes
    // one and no other way.
    unsigned Way = ~0u;
    if (Work && bThrowing && Made.Terminator != ETerminator::Branch)
      for (const CEdge &Edge : Made.Successors)
        if (Edge.Kind == EEdge::Exception) {
          Way = Way == ~0u && WaysOut.test(Edge.Block) ? Edge.Block : ~0u;
          if (Way == ~0u)
            break;
        }
    for (unsigned Index = 0; Index < nInstructions; ++Index) {
      // (Past the budget: the solve stops.)
      if (bThrowing && Index + 1 == nInstructions) {
        if (Way != ~0u && !fewPending(State, Way))
          Way = ~0u;
        Before = Way != ~0u ? goesOut(State, Way) : State;
      }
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
      // (In the replay nothing asks what follows it, and its cells are places.)
      if (!Work && WaysOut.test(At))
        break;
      transfer(State, At, Index);
    }
    if (!Work && At == IR.Exit)
      Exit = State;
    CurrentSite = FirstSite[At] + nInstructions;
    unsigned nThrown = 0;
    if (bThrowing)
      nThrown = llvm::count_if(Made.Successors, [](const CEdge &Edge) {
        return Edge.Kind == EEdge::Exception;
      });
    // The place in the chain of the block that the state itself goes on to, not
    // a copy of it, once every edge has what it needs of it.
    size_t iGoesOn = ~size_t(0);
    for (unsigned iEdge = 0; iEdge < Made.Successors.size(); ++iEdge) {
      const CEdge &Edge = Made.Successors[iEdge];
      const bool bThrown = Edge.Kind == EEdge::Exception && bThrowing;
      if (bThrown && Way != ~0u) {
        // (Of several that the instruction gave an entry, in the map's order.)
        if (InitialsPending.size() > 1)
          for (const auto &[Cell, Value] : *State.Cells)
            if (InitialsPending.contains(Cell) && !Before.Cells->count(Cell))
              initial(Cell);
        joinState(Before, goesOut(State, Way), nullptr);
        Chain.push_back({Way, std::move(Before), /*bLeaves=*/true});
        continue;
      }
      const bool bRefined =
          Made.Terminator == ETerminator::Branch && iEdge < 2;
      if (!bThrown && !bRefined) {
        if (Kept[Edge.Block]) {
          if (Work)
            reach(Edge.Block, State);
        } else if (iGoesOn == ~size_t(0)) {
          iGoesOn = Chain.size();
          Chain.push_back({Edge.Block, CState()});
        } else {
          CState Next;
          joinState(Next, State, &LiveIn[Edge.Block]);
          Chain.push_back({Edge.Block, std::move(Next)});
        }
        continue;
      }
      CState Out;
      if (bThrown) {
        // The way out of a throwing instruction: it may have thrown before
        // or after what it did.
        if (--nThrown)
          Out = Before;
        else
          Out = std::move(Before);
        joinState(Out, State, nullptr);
      } else
        Out = State;
      if (bRefined && !refine(Out, At, iEdge == 0))
        continue;
      if (!Kept[Edge.Block]) {
        onlyLive(Out, LiveIn[Edge.Block]);
        Chain.push_back({Edge.Block, std::move(Out)});
      } else if (Work)
        reach(Edge.Block, Out);
    }
    if (iGoesOn != ~size_t(0)) {
      onlyLive(State, LiveIn[Chain[iGoesOn].Block]);
      Chain[iGoesOn].State = std::move(State);
    }
  }
}

std::array<size_t, 8> CFlowSolver::CImpl::added() const {
  size_t nLoaders = 0;
  for (const auto &[Cell, Blocks] : OpenLoaders)
    nLoaders += Blocks.size();
  // (InitialsPending loses only what InitialsAsked gets. KeptByParts gets
  // something only with an entry of KeptBy. No answer is known that Functions
  // or InitialsPending changes: they only make the comparison stricter, so that
  // it is of all that is added to.)
  return {Places.size(),     Functions.size(),      nLoaders,
          CappedOpen.size(), StoredInMemory.size(), InitialsAsked.size(),
          Left.size(),       InitialsPending.size()};
}

bool CFlowSolver::CImpl::cameBack(const std::set<unsigned> &Queue) {
  auto SameEntries = [](const auto &A, const auto &B, auto Same) {
    return A.size() == B.size() && llvm::all_of(A, [&](const auto &Each) {
             const auto It = B.find(Each.first);
             return It != B.end() && Same(Each.second, It->second);
           });
  };
  auto SameValue = [](const CValue &A, const CValue &B) { return A == B; };
  auto SameHeld = [](const CHeldValue &A, const CHeldValue &B) {
    return A.sameAs(B) || *A == *B;
  };
  auto SameState = [&](const CState &A, const CState &B) {
    return A.bReached == B.bReached && A.bSuspended == B.bSuspended &&
           A.Given == B.Given &&
           (A.Cells.sameAs(B.Cells) ||
            SameEntries(*A.Cells, *B.Cells, SameHeld)) &&
           SameEntries(A.Registers, B.Registers, SameValue);
  };
  if (Was && Was->Queue == Queue && Was->Added == added() &&
      llvm::equal(Was->In, In, SameState) &&
      SameEntries(Was->Open, Open, SameValue) &&
      SameEntries(Was->KeptBy, KeptBy, SameValue))
    return true;
  // (Compared with where it was at the last power of two: however long the
  // round is that it goes, one of them is on it and as long ago.)
  if (llvm::isPowerOf2_32(++nWhereAsked))
    Was = CWhere{Queue, added(), In, Open, KeptBy};
  return false;
}

bool CFlowSolver::CImpl::solve() {
  // (The meter of this solve, with the phase rows: every join, addition and
  // place of it and of the rules' verification counted.)
  prepare();
  const unsigned nBlocks = IR.Blocks.size();
  In.assign(nBlocks, CState());
  Passes.assign(nBlocks, 0);
  if (IR.Entry >= nBlocks)
    return true;
  // A state is kept at the entry, and at each block more than one edge
  // reaches.
  std::vector<unsigned> nPredecessors(nBlocks, 0);
  for (const CBlock &Made : IR.Blocks)
    for (const CEdge &Edge : Made.Successors)
      ++nPredecessors[Edge.Block];
  Kept.assign(nBlocks, false);
  for (unsigned Block = 0; Block < nBlocks; ++Block)
    Kept[Block] = Block == IR.Entry || nPredecessors[Block] != 1;
  findWaysOut();
  In[IR.Entry].bReached = true;
  // In the blocks' order, which is the order they run in where there is
  // one: a block is taken again when what reaches it changed, or an OPEN
  // cell it loaded grew.
  std::set<unsigned> Queue{IR.Entry};
  Work = &Queue;
  while (!Queue.empty()) {
    // (Asked only once one entry was cut often, which every solve without end
    // comes to: few that end do. How often tells nothing more: in one that ends
    // it can be as often as pointers are handed on, 137 times in a ring of
    // 200.)
    if (nMostCuts > 32 && !bCutsStay && cameBack(Queue)) {
      bCutsStay = true;
      Was.reset();
    }
    const unsigned Block = *Queue.begin();
    Queue.erase(Queue.begin());
    if (!In[Block].bReached)
      continue;
    run(Block, In[Block], &Queue);
    // (Nor past the target cap: what is cut comes back, up to it, with the next
    // pass over the same state.)
    if (bAnyDropped && (bGrewAfterRead || Stats.TargetCapHits))
      return false;
  }
  Work = nullptr;
  Was.reset();
  Stats.Roots = 1;
  Stats.Blocks = nBlocks;
  for (unsigned Block = 0; Block < nBlocks; ++Block) {
    Stats.Instructions += IR.Blocks[Block].Instructions.size();
    Stats.MaxEntries =
        std::max<unsigned>(Stats.MaxEntries, In[Block].Cells->size());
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
  LastJoins.clear();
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
  return true;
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

void CFlowSolver::solve() {
  if (Impl->solve())
    return;
  auto Again = std::make_unique<CImpl>(Impl->IR, Impl->Context, Impl->Contracts,
                                       Impl->Defaults, Impl->Options);
  Again->bPlain = true;
  Again->Visit = std::move(Impl->Visit);
  Again->LeaveVisit = std::move(Impl->LeaveVisit);
  Impl = std::move(Again);
  Impl->solve();
}

void CFlowSolver::release() {
  std::vector<CState>().swap(Impl->In);
  std::vector<CPointState>().swap(Impl->Points);
}

const CValue &CFlowSolver::returned() const { return Impl->Returned; }

const CSolverStats &CFlowSolver::stats() const { return Impl->Stats; }

const CFunctionIR &CFlowSolver::ir() const { return Impl->IR; }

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

bool CFlowSolver::temporaryUsedWithoutValue(unsigned Place) const {
  return Impl->TemporaryWithoutValue.contains(Impl->Places[Place].Root);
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

bool CFlowSolver::givenBackLocal(const Decl *Local) const {
  return Impl->GivenBackLocals.contains(Local);
}

const CValue *CFlowSolver::keptBy(unsigned Place) const {
  const auto Found = Impl->KeptBy.find(Place);
  return Found == Impl->KeptBy.end() ? nullptr : &Found->second;
}

unsigned CFlowSolver::keptVersion() const { return Impl->nKeptVersion; }

const CInstruction *CFlowSolver::siteInstruction(unsigned Site) const {
  if (!Site || Site >= Impl->Sites.size())
    return nullptr;
  const auto [Block, Index] = Impl->Sites[Site];
  const CBlock &Made = Impl->IR.Blocks[Block];
  return Index < Made.Instructions.size() ? &Made.Instructions[Index] : nullptr;
}

bool CFlowSolver::isExact(unsigned Place) const {
  return Impl->isExactCell(Place);
}

bool CFlowSolver::ownerOwnsOwn(unsigned Place) const {
  return true;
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
  for (const auto &[Cell, Value] : *State.Cells) {
    if (I.Places[I.Places[Cell].Root].Place.Root == ERoot::Temporary &&
        !bTemporaries)
      continue;
    Lines.push_back({placeText(Cell), I.valueText(*Value, SM)});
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
