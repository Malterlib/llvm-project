//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "FlowSolver.h"
#include "clang/AST/DeclCXX.h"
#include "clang/Basic/SourceManager.h"
#include "llvm/ADT/BitVector.h"
#include "llvm/ADT/STLExtras.h"
#include <algorithm>
#include <functional>
#include <set>

namespace clang::tidy::malterlib::flow {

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
  DefaultsUnsolved += Other.DefaultsUnsolved;
  DefaultsUnsolvedAt.insert(DefaultsUnsolvedAt.end(),
                            Other.DefaultsUnsolvedAt.begin(),
                            Other.DefaultsUnsolvedAt.end());
}

CDefaultSolutions::~CDefaultSolutions() = default;

// The solver.

namespace {

/// A place of the solver: the IR's places first, with their ids, then the
/// ones the solver makes (SOLVER.md §1).
struct CSolverPlace {
  CPlace Place;
  int Parent = -1;
  QualType Type;
  /// Its root is a local or a temporary, and no step leaves the object.
  bool bFrame = false;
  /// What it holds before anything is stored in it is `uninit`: a part of a
  /// local, a temporary, a heap object, an exception, the return slot, or of
  /// the object a constructor makes.
  bool bUninit = false;
  /// Every step is one place: no unknown element, member or `Any`.
  bool bConcrete = true;
  /// Of static or thread storage duration.
  bool bGlobal = false;
  bool bHeap = false;
  /// The number of steps, `Any` not counted.
  unsigned Depth = 0;
  bool bEndsInAny = false;
  llvm::SmallVector<unsigned, 2> Children;
  /// The children that are a base subobject, whose entries hold for the
  /// members of that base named on the parent.
  llvm::SmallVector<unsigned, 1> BaseChildren;
  /// Whether a child stands for several places (isWildcard).
  bool bWildcardChildren = false;
};

/// What a point recorded: the state before its instruction.
struct CPointState {
  unsigned Block = 0;
  unsigned Index = 0;
  CState State;
};

} // namespace

class CFlowSolver::CImpl {
public:
  CImpl(const CFunctionIR &IR, ASTContext &Context,
        const CContractResolver &Contracts, CDefaultSolutions &Defaults,
        CSolverOptions Options)
      : IR(IR), Context(Context), Contracts(Contracts), Defaults(Defaults),
        Options(Options) {}

  const CFunctionIR &IR;
  ASTContext &Context;
  const CContractResolver &Contracts;
  CDefaultSolutions &Defaults;
  CSolverOptions Options;
  CSolverStats Stats;

  std::vector<CSolverPlace> Places;
  std::map<std::vector<uintptr_t>, unsigned> PlaceIds;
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

  std::vector<CState> In;
  std::vector<unsigned> Passes;
  CState Exit;
  CValue Returned;
  std::vector<CPointState> Points;
  bool bReplaying = false;
  unsigned CurrentSite = 0;

  // Places.
  unsigned intern(const CPlace &Place);
  void finish(unsigned Id);
  unsigned stepPlace(unsigned Id, CStep Step);
  QualType rootType(const CPlace &Place) const;
  QualType stepType(QualType Parent, const CStep &Step) const;
  /// Whether what the place holds can designate a place: not a number.
  bool canPoint(unsigned Id) const {
    const QualType Type = Places[Id].Type;
    if (Type.isNull() || Type->isReferenceType())
      return true;
    const QualType Canonical = Type.getCanonicalType();
    return !(Canonical->isArithmeticType() || Canonical->isEnumeralType());
  }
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

  // The environment.
  CValue initial(unsigned Id) const;
  int find(const CPlace &Place) const;
  void aliasesOf(unsigned Id, llvm::SmallVectorImpl<unsigned> &Out) const;
  /// Whether a step of the place stands for several places.
  bool isWildcardPlace(unsigned Id) const { return !Places[Id].bConcrete; }
  CValue lookup(const CState &S, unsigned Id) const;
  CValue contents(const CState &S, unsigned Id) const;
  template <typename F>
  void forEachUnder(unsigned Id, bool bCross, F &&Fn) const;
  bool isEscaped(const CState &S, unsigned Id) const;
  bool strongable(const CState &S, unsigned Id) const;
  void settle(CState &S, CValue &Value);
  void joinValue(CState &S, CValue &Into, const CValue &From);
  void strongStore(CState &S, unsigned Id, CValue Value);
  void weakStore(CState &S, unsigned Id, const CValue &Value);
  void deepAdd(CState &S, unsigned Id, const CValue &Value);
  void deepStore(CState &S, unsigned Id, const CValue &Value,
                 llvm::DenseSet<unsigned> &Visited);
  void store(CState &S, const CValue &Destination, const CValue &Value);
  void writeUnknown(CState &S, const CValue &Value);
  void escape(CState &S, const CValue &Value);
  void havoc(CState &S, unsigned Site);
  void setRegister(CState &S, unsigned Register, CValue Value);

  // Transfers.
  CValue valueOf(const CState &S, const COperand &Operand) const;
  void transfer(CState &S, unsigned Block, unsigned Index);
  void call(CState &S, const FunctionDecl *Callee, ECallForm Form,
            llvm::ArrayRef<CValue> Arguments, const CInstruction &Instruction,
            const CValue *ResultObject);
  void applyDefault(CState &S, const CInstruction &Instruction);
  bool refine(CState &S, unsigned Block, bool bTrue) const;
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
static std::vector<uintptr_t> keyOf(const CPlace &Place) {
  std::vector<uintptr_t> Key{static_cast<uintptr_t>(Place.Root),
                             reinterpret_cast<uintptr_t>(Place.Anchor),
                             Place.Context};
  for (const CStep &Step : Place.Path) {
    Key.push_back(static_cast<uintptr_t>(Step.Kind));
    Key.push_back(reinterpret_cast<uintptr_t>(Step.Declaration));
    Key.push_back(static_cast<uintptr_t>(static_cast<intptr_t>(Step.Index)));
  }
  return Key;
}

unsigned CFlowSolver::CImpl::intern(const CPlace &Place) {
  auto [It, bNew] = PlaceIds.try_emplace(keyOf(Place), Places.size());
  if (!bNew)
    return It->second;
  const unsigned Id = Places.size();
  Places.emplace_back();
  Places[Id].Place = Place;
  finish(Id);
  return Id;
}

void CFlowSolver::CImpl::finish(unsigned Id) {
  const CPlace Place = Places[Id].Place;
  if (Place.Path.empty()) {
    CSolverPlace &Made = Places[Id];
    Made.Type = rootType(Place);
    Made.bFrame = Place.Root == ERoot::Local || Place.Root == ERoot::Temporary;
    const auto *Variable =
        Place.Root == ERoot::Local
            ? dyn_cast_or_null<VarDecl>(static_cast<const Decl *>(Place.Anchor))
            : nullptr;
    Made.bUninit = (Place.Root == ERoot::Local &&
                    !isa_and_nonnull<ParmVarDecl>(Variable)) ||
                   Place.Root == ERoot::Temporary ||
                   Place.Root == ERoot::Heap ||
                   Place.Root == ERoot::Exception ||
                   Place.Root == ERoot::ReturnSlot ||
                   (Place.Root == ERoot::This && bConstructor);
    Made.bGlobal =
        Place.Root == ERoot::Global || Place.Root == ERoot::ThreadLocal;
    Made.bHeap = Place.Root == ERoot::Heap;
    return;
  }
  CPlace Prefix = Place;
  Prefix.Path.pop_back();
  const unsigned Parent = intern(Prefix);
  const CStep Step = Place.Path.back();
  const CSolverPlace &Up = Places[Parent];
  CSolverPlace &Made = Places[Id];
  Made.Parent = Parent;
  Made.Type = stepType(Up.Type, Step);
  const bool bLeaves = Step.Kind == EStep::Deref;
  Made.bFrame = Up.bFrame && !bLeaves && Step.Kind != EStep::Any;
  Made.bUninit = Up.bUninit && !bLeaves;
  Made.bConcrete = Up.bConcrete && Step.Kind != EStep::Any &&
                   !(Step.Kind == EStep::Element && Step.Index < 0) &&
                   !(Step.Kind == EStep::Field && !Step.Declaration);
  Made.bGlobal = Up.bGlobal;
  Made.bHeap = Up.bHeap;
  Made.bEndsInAny = Step.Kind == EStep::Any;
  Made.Depth = Up.Depth + (Step.Kind == EStep::Any ? 0 : 1);
  Places[Parent].Children.push_back(Id);
  if (Step.Kind == EStep::Any || (Step.Kind == EStep::Element && Step.Index < 0) ||
      (Step.Kind == EStep::Field && !Step.Declaration))
    Places[Parent].bWildcardChildren = true;
  if (Step.Kind == EStep::Base)
    Places[Parent].BaseChildren.push_back(Id);
}

unsigned CFlowSolver::CImpl::stepPlace(unsigned Id, CStep Step) {
  if (Places[Id].bEndsInAny)
    return Id;
  // A member of a base subobject is named by its declaration on the object
  // (LOWERING.md §1).
  if (Step.Kind == EStep::Field)
    while (!Places[Id].Place.Path.empty() &&
           Places[Id].Place.Path.back().Kind == EStep::Base)
      Id = Places[Id].Parent;
  CPlace Place = Places[Id].Place;
  if (Step.Kind != EStep::Any && Places[Id].Depth >= Options.PathLimit) {
    if (!bReplaying) {
      ++Stats.PathLimitHits;
      if (Stats.PathLimitAt.size() < 16)
        Stats.PathLimitAt.push_back(siteLocation(CurrentSite));
    }
    Step = {EStep::Any, nullptr, -1};
  }
  Place.Path.push_back(Step);
  return intern(Place);
}

QualType CFlowSolver::CImpl::rootType(const CPlace &Place) const {
  const auto *Declared =
      dyn_cast_or_null<ValueDecl>(static_cast<const Decl *>(Place.Anchor));
  switch (Place.Root) {
  case ERoot::Local:
  case ERoot::Global:
  case ERoot::ThreadLocal:
    return Declared ? Declared->getType() : QualType();
  case ERoot::ParamReferent:
  case ERoot::Captured:
    return Declared ? Declared->getType().getNonReferenceType() : QualType();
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

// The environment.

CValue CFlowSolver::CImpl::initial(unsigned Id) const {
  // What a place holds before the root stores anything in it: `uninit`, or
  // what it points to on entry, `place.Deref` (CONTRACTS.md §1).
  CValue Value;
  const bool bUninit = Places[Id].bUninit;
  const bool bEndsInAny = Places[Id].bEndsInAny;
  const QualType Declared = Places[Id].Type;
  if (bUninit) {
    Value.add(CTarget::make(ETarget::Uninit, 0, false));
    return Value;
  }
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
  // The pointee, a target that can change what it shows unless it is
  // const; past the path limit, the place itself. The solver's place table
  // is a cache that lookups add to.
  if (bEndsInAny) {
    Value.add(CTarget::make(ETarget::Place, Id, true));
    return Value;
  }
  auto *Self = const_cast<CImpl *>(this);
  const unsigned Pointee = Self->stepPlace(Id, {EStep::Deref, nullptr, -1});
  Value.add(placeTarget(Pointee));
  return Value;
}

/// Whether \p Step stands for several places: an element at an index that
/// can't be told, a member a member pointer gives, a subplace past the path
/// limit.
static bool isWildcard(const CStep &Step) {
  return (Step.Kind == EStep::Element && Step.Index < 0) ||
         (Step.Kind == EStep::Field && !Step.Declaration) ||
         Step.Kind == EStep::Any;
}

/// Whether the wildcard \p Wild may be the place \p Step makes.
static bool wildcardCovers(const CStep &Wild, const CStep &Step) {
  if (Step.Kind == EStep::Deref || &Wild == &Step)
    return false;
  switch (Wild.Kind) {
  case EStep::Element:
    return Step.Kind == EStep::Element;
  case EStep::Field:
    return Step.Kind == EStep::Field;
  case EStep::Any:
    return true;
  case EStep::Base:
  case EStep::Deref:
    return false;
  }
  return false;
}

int CFlowSolver::CImpl::find(const CPlace &Place) const {
  const auto It = PlaceIds.find(keyOf(Place));
  return It == PlaceIds.end() ? -1 : static_cast<int>(It->second);
}

void CFlowSolver::CImpl::aliasesOf(unsigned Id,
                                   llvm::SmallVectorImpl<unsigned> &Out) const {
  // The places there are that \p Id may be, through its wildcard steps,
  // and that may be it.
  llvm::SmallVector<CStep, 4> Suffix;
  for (unsigned At = Id; Places[At].Parent >= 0; At = Places[At].Parent) {
    const CStep &Step = Places[At].Place.Path.back();
    if (Step.Kind == EStep::Deref)
      break;
    if (!isWildcard(Step) && !Places[Places[At].Parent].bWildcardChildren) {
      Suffix.push_back(Step);
      continue;
    }
    for (const unsigned Sibling : Places[Places[At].Parent].Children) {
      if (Sibling == At)
        continue;
      const CStep &Other = Places[Sibling].Place.Path.back();
      if (!(isWildcard(Step) && wildcardCovers(Step, Other)) &&
          !(isWildcard(Other) && wildcardCovers(Other, Step)))
        continue;
      CPlace Alias = Places[Sibling].Place;
      Alias.Path.append(Suffix.rbegin(), Suffix.rend());
      if (const int Found = find(Alias); Found >= 0)
        Out.push_back(Found);
    }
    Suffix.push_back(Step);
  }
}

CValue CFlowSolver::CImpl::lookup(const CState &S, unsigned Id) const {
  CValue Result;
  bool bCrossed = false;
  bool bMutPath = true;
  // What the places it may be, or that may be it, hold; their entries never
  // decide alone.
  if (!S.Env.empty()) {
    llvm::SmallVector<unsigned, 4> Aliases;
    aliasesOf(Id, Aliases);
    for (const unsigned Alias : Aliases)
      if (const auto It = S.Env.find(Alias); It != S.Env.end())
        Result.join(It->second.Value);
  }
  for (unsigned At = Id;;) {
    if (const auto It = S.Env.find(At); It != S.Env.end()) {
      if (!bCrossed) {
        Result.join(It->second.Value);
        if (It->second.bWhole)
          return Result;
      } else if (bMutPath)
        Result.join(It->second.Deep);
    }
    const CSolverPlace &Place = Places[At];
    if (Place.Parent < 0)
      break;
    const CStep &Step = Place.Place.Path.back();
    // A member of a base subobject that has an entry of its own.
    if (!bCrossed && Step.Kind == EStep::Field)
      for (const unsigned Base : Places[Place.Parent].BaseChildren)
        if (covers(Places[Base].Place.Path.back(), Step))
          if (const auto It = S.Env.find(Base); It != S.Env.end()) {
            Result.join(It->second.Value);
            if (It->second.bWhole)
              return Result;
          }
    if (Step.Kind == EStep::Deref) {
      bCrossed = true;
      bMutPath &= mutOf(At);
    }
    At = Place.Parent;
  }
  // An element at an index that can't be told of an array whose every
  // element has an entry holds what they hold.
  if (const int Parent = Places[Id].Parent;
      Parent >= 0 && Places[Id].Place.Path.back().Kind == EStep::Element &&
      Places[Id].Place.Path.back().Index < 0 && !Places[Parent].Type.isNull())
    if (const auto *Array = Context.getAsConstantArrayType(Places[Parent].Type);
        Array && Array->getSize().ule(8)) {
      const unsigned nElements = Array->getSize().getZExtValue();
      unsigned nTracked = 0;
      for (const unsigned Sibling : Places[Parent].Children) {
        const CStep &Step = Places[Sibling].Place.Path.back();
        if (Step.Kind == EStep::Element && Step.Index >= 0 &&
            static_cast<unsigned>(Step.Index) < nElements &&
            S.Env.count(Sibling))
          ++nTracked;
      }
      if (nElements && nTracked == nElements)
        return Result;
    }
  Result.join(initial(Id));
  if (Places[Id].bGlobal && !S.GlobalHavoc.empty())
    Result.join(S.GlobalHavoc);
  return Result;
}

template <typename F>
void CFlowSolver::CImpl::forEachUnder(unsigned Id, bool bCross,
                                      F &&Fn) const {
  // The place, its subplaces in the same object, and with bCross those
  // reached through pointers that can change what they show; a base
  // subobject's members named on its object too.
  llvm::SmallVector<unsigned, 16> Work{Id};
  llvm::DenseSet<unsigned> Seen;
  if (const CSolverPlace &Place = Places[Id];
      Place.Parent >= 0 && Place.Place.Path.back().Kind == EStep::Base)
    for (const unsigned Sibling : Places[Place.Parent].Children)
      if (Places[Sibling].Place.Path.back().Kind == EStep::Field &&
          covers(Place.Place.Path.back(), Places[Sibling].Place.Path.back()))
        Work.push_back(Sibling);
  while (!Work.empty()) {
    const unsigned At = Work.pop_back_val();
    if (!Seen.insert(At).second)
      continue;
    Fn(At);
    for (const unsigned Child : Places[At].Children) {
      const EStep Kind = Places[Child].Place.Path.back().Kind;
      if (Kind == EStep::Deref && (!bCross || !mutOf(Child)))
        continue;
      Work.push_back(Child);
    }
  }
}

bool CFlowSolver::CImpl::isEscaped(const CState &S, unsigned Id) const {
  if (S.Escaped.empty())
    return false;
  for (int At = Id; At >= 0; At = Places[At].Parent)
    if (S.Escaped.contains(At))
      return true;
  return false;
}

bool CFlowSolver::CImpl::strongable(const CState &S, unsigned Id) const {
  // One place, which nothing else can write: no unknown step, not one of
  // the objects a `new` stands for, its address not left.
  return Places[Id].bConcrete && !Places[Id].bHeap && !isEscaped(S, Id);
}

void CFlowSolver::CImpl::settle(CState &S, CValue &Value) {
  // The target cap: past it the places leave and the value is `unknown`,
  // which absorbs places from then on (SOLVER.md §4).
  unsigned nPlaces = 0;
  for (const CTarget Target : Value.Targets)
    nPlaces += Target.kind() == ETarget::Place;
  if (nPlaces <= Options.TargetCap)
    return;
  if (!bReplaying) {
    ++Stats.TargetCapHits;
    if (Stats.TargetCapAt.size() < 16)
      Stats.TargetCapAt.push_back(siteLocation(CurrentSite));
  }
  CValue Left;
  CValue Kept;
  Kept.bStale = Value.bStale;
  Kept.Kept = Value.Kept;
  Kept.Holds = Value.Holds;
  bool bMut = false;
  for (const CTarget Target : Value.Targets) {
    if (Target.kind() == ETarget::Place) {
      Left.add(Target);
      bMut |= Target.mut();
    } else
      Kept.add(Target);
  }
  Kept.add(CTarget::make(ETarget::Unknown, 0, bMut));
  Value = std::move(Kept);
  escape(S, Left);
}

void CFlowSolver::CImpl::joinValue(CState &S, CValue &Into,
                                   const CValue &From) {
  const bool bCapped = llvm::any_of(Into.Targets, [](CTarget Target) {
    return Target.kind() == ETarget::Unknown && Target.id() == 0;
  });
  if (!bCapped) {
    Into.join(From);
    settle(S, Into);
    return;
  }
  CValue Places_;
  CValue Rest = From;
  Rest.Targets.clear();
  for (const CTarget Target : From.Targets)
    (Target.kind() == ETarget::Place ? Places_ : Rest).add(Target);
  Into.join(Rest);
  escape(S, Places_);
}

void CFlowSolver::CImpl::setRegister(CState &S, unsigned Register,
                                     CValue Value) {
  if (!Register)
    return;
  settle(S, Value);
  S.Registers[Register] = std::move(Value);
}

void CFlowSolver::CImpl::strongStore(CState &S, unsigned Id, CValue Value) {
  settle(S, Value);
  llvm::SmallVector<unsigned, 8> Under;
  forEachUnder(Id, false, [&](unsigned At) { Under.push_back(At); });
  for (const unsigned At : Under)
    S.Env.erase(At);
  CEntry &Entry = S.Env[Id];
  Entry.Value = std::move(Value);
  Entry.bWhole = true;
}

void CFlowSolver::CImpl::weakStore(CState &S, unsigned Id,
                                   const CValue &Value) {
  llvm::SmallVector<unsigned, 8> Tracked;
  llvm::SmallVector<unsigned, 4> Aliases;
  aliasesOf(Id, Aliases);
  for (const unsigned Alias : Aliases)
    if (isWildcardPlace(Id))
      forEachUnder(Alias, false, [&](unsigned At) {
        if (S.Env.count(At))
          Tracked.push_back(At);
      });
  forEachUnder(Id, false, [&](unsigned At) {
    if (S.Env.count(At))
      Tracked.push_back(At);
  });
  for (const unsigned At : Tracked)
    joinValue(S, S.Env[At].Value, Value);
  if (!S.Env.count(Id))
    joinValue(S, S.Env[Id].Value, Value);
}

void CFlowSolver::CImpl::deepAdd(CState &S, unsigned Id,
                                 const CValue &Value) {
  // Value added to the place, to every subplace and to what is reached
  // through pointers that can change what they show.
  weakStore(S, Id, Value);
  llvm::SmallVector<unsigned, 8> Tracked;
  forEachUnder(Id, true, [&](unsigned At) {
    if (S.Env.count(At))
      Tracked.push_back(At);
  });
  for (const unsigned At : Tracked)
    joinValue(S, S.Env[At].Value, Value);
  joinValue(S, S.Env[Id].Deep, Value);
}

void CFlowSolver::CImpl::deepStore(CState &S, unsigned Id, const CValue &Value,
                                   llvm::DenseSet<unsigned> &Visited) {
  // What an unknown write through a view of the place may change: the place,
  // what is in it, and what it points to through views that can change what
  // they show, transitively (CONTRACTS.md §1, Mutate).
  // What it points to is taken before the write adds to it. A target that
  // can't be told is a place of its own, which no place the solver tracks
  // is (SOLVER.md §3).
  llvm::SmallVector<unsigned, 8> Work{Id};
  while (!Work.empty()) {
    const unsigned At = Work.pop_back_val();
    if (!Visited.insert(At).second)
      continue;
    forEachUnder(At, true, [&](unsigned Under) {
      const auto It = S.Env.find(Under);
      if (It == S.Env.end() || !canPoint(Under))
        return;
      for (const CTarget Target : It->second.Value.Targets) {
        if (!Target.mut())
          continue;
        if (Target.kind() == ETarget::Place)
          Work.push_back(Target.id());
      }
    });
    deepAdd(S, At, Value);
  }
}

void CFlowSolver::CImpl::writeUnknown(CState &S, const CValue &Value) {
  // A write through a view that can't be told: into anything that has left,
  // and any variable of static storage duration.
  llvm::SmallVector<unsigned, 8> Escaped(S.Escaped.begin(), S.Escaped.end());
  llvm::sort(Escaped);
  for (const unsigned Place : Escaped)
    deepAdd(S, Place, Value);
  llvm::SmallVector<unsigned, 8> Globals;
  for (const auto &[Place, Entry] : S.Env)
    if (Places[Place].bGlobal)
      Globals.push_back(Place);
  llvm::sort(Globals);
  for (const unsigned Place : Globals) {
    joinValue(S, S.Env[Place].Value, Value);
    joinValue(S, S.Env[Place].Deep, Value);
  }
  joinValue(S, S.GlobalHavoc, Value);
}

void CFlowSolver::CImpl::store(CState &S, const CValue &Destination,
                               const CValue &Value) {
  // Strong into one place that can be told and nothing else writes, weak
  // otherwise; what goes into a place that isn't the frame's leaves
  // (CONTRACTS.md §1).
  unsigned nPlaces = 0;
  unsigned Only = 0;
  bool bLeaves = false;
  for (const CTarget Target : Destination.Targets) {
    if (Target.kind() == ETarget::Place) {
      ++nPlaces;
      Only = Target.id();
      bLeaves |= !Places[Only].bFrame || isEscaped(S, Only);
    } else if (Target.kind() == ETarget::Unknown) {
      bLeaves = true;
    }
  }
  // A target that can't be told is a place of its own: what goes there
  // leaves, and no place the solver tracks changes (SOLVER.md §3).
  const bool bUnknown = llvm::any_of(Destination.Targets, [](CTarget Target) {
    return Target.kind() == ETarget::Unknown;
  });
  if (bLeaves)
    escape(S, Value);
  if (nPlaces == 1 && !bUnknown && strongable(S, Only))
    strongStore(S, Only, Value);
  else
    for (const CTarget Target : Destination.Targets)
      if (Target.kind() == ETarget::Place)
        weakStore(S, Target.id(), Value);
}

void CFlowSolver::CImpl::escape(CState &S, const CValue &Value) {
  // A place whose address leaves, and what is reached from it.
  llvm::SmallVector<unsigned, 8> Work;
  for (const CTarget Target : Value.Targets)
    if (Target.kind() == ETarget::Place)
      Work.push_back(Target.id());
  while (!Work.empty()) {
    const unsigned At = Work.pop_back_val();
    if (!S.Escaped.insert(At).second)
      continue;
    forEachUnder(At, true, [&](unsigned Under) {
      const auto It = S.Env.find(Under);
      if (It == S.Env.end())
        return;
      for (const CValue *Held : {&It->second.Value, &It->second.Deep})
        for (const CTarget Target : Held->Targets)
          if (Target.kind() == ETarget::Place &&
              !S.Escaped.contains(Target.id()))
            Work.push_back(Target.id());
    });
  }
}

void CFlowSolver::CImpl::havoc(CState &S, unsigned Site) {
  // Code that can't be told ran: what has left, and every variable of
  // static storage duration, may hold what can't be told.
  CValue Unknown;
  Unknown.add(unknownTarget(Site));
  writeUnknown(S, Unknown);
}

// Transfers.

CValue CFlowSolver::CImpl::valueOf(const CState &S,
                                   const COperand &Operand) const {
  CValue Value;
  switch (Operand.Kind) {
  case EOperand::None:
  case EOperand::Number:
    break;
  case EOperand::Place:
  case EOperand::Address:
  case EOperand::Object:
    Value.add(placeTarget(Operand.Id));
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
    Value.add(CTarget::make(
        ETarget::Function,
        const_cast<CImpl *>(this)->functionId(Operand.Function), false));
    break;
  case EOperand::Unknown:
    Value.add(unknownTarget(CurrentSite));
    break;
  }
  return Value;
}

CValue CFlowSolver::CImpl::contents(const CState &S, unsigned Id) const {
  CValue Result = lookup(S, Id);
  forEachUnder(Id, false, [&](unsigned At) {
    if (const auto It = S.Env.find(At); It != S.Env.end())
      Result.join(It->second.Value);
  });
  return Result;
}

void CFlowSolver::CImpl::call(CState &S, const FunctionDecl *Callee,
                              ECallForm Form,
                              llvm::ArrayRef<CValue> Arguments,
                              const CInstruction &Instruction,
                              const CValue *ResultObject) {
  const CCallContract Contract =
      Contracts.contractOf(Callee, Arguments.size(), Form);
  CValue Result;
  if (!Contract.bResolved) {
    // Everything given leaves; what has left may change; the result can't
    // be told (CONTRACTS.md §1).
    for (const CValue &Argument : Arguments)
      escape(S, Argument);
    havoc(S, CurrentSite);
    Result.add(unknownTarget(CurrentSite));
  } else {
    CValue Unknown;
    Unknown.add(unknownTarget(CurrentSite));
    for (unsigned iArgument = 0; iArgument < Arguments.size(); ++iArgument) {
      const CValue &Argument = Arguments[iArgument];
      switch (Contract.Arguments[iArgument].Transfer) {
      case ETransfer::Copy:
      case ETransfer::Read:
        break;
      case ETransfer::Mutate:
      case ETransfer::Move: {
        llvm::DenseSet<unsigned> Visited;
        for (const CTarget Target : Argument.Targets)
          if (Target.mut() && Target.kind() == ETarget::Place)
            deepStore(S, Target.id(), Unknown, Visited);
        break;
      }
      case ETransfer::Escape:
        escape(S, Argument);
        break;
      }
    }
    if (Contract.Result == EResult::Argument &&
        Contract.ResultArgument < Arguments.size()) {
      Result = Arguments[Contract.ResultArgument];
    } else {
      Result.add(unknownTarget(CurrentSite));
      for (unsigned iArgument = 0; iArgument < Arguments.size(); ++iArgument) {
        if (!Contract.Arguments[iArgument].bResultMayRefer)
          continue;
        Result.join(Arguments[iArgument]);
        // A class given by value: also what is in it.
        for (const CTarget Target : Arguments[iArgument].Targets)
          if (Target.kind() == ETarget::Place &&
              Places[Target.id()].bFrame &&
              Places[Target.id()].Place.Root == ERoot::Temporary)
            Result.join(contents(S, Target.id()));
      }
      Result.bStale = false;
    }
  }
  if (ResultObject)
    store(S, *ResultObject, Result);
  else
    setRegister(S, Instruction.Result, std::move(Result));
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

bool CFlowSolver::CImpl::refine(CState &S, unsigned Block, bool bTrue) const {
  // A pointer compared with null, the one refinement (CONTRACTS.md §1): on
  // the way it isn't null, not `null`; on the way it is, `null`; a way that
  // can't be taken isn't.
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
        Kind == ETarget::Null || Kind == ETarget::Unknown || Kind == ETarget::Uninit;
    if (bNonNull && Kind != ETarget::Null)
      After.add(Target);
  }
  if (!bNonNull) {
    if (!bMayBeNull)
      return false;
    After.add(CTarget::make(ETarget::Null, 0, false));
  } else if (After.Targets.empty())
    return false;
  auto *Self = const_cast<CImpl *>(this);
  // The place it was loaded from, when it still holds it.
  if (const auto Def = Definitions.find(Pointer); Def != Definitions.end()) {
    const CInstruction &Loaded =
        IR.Blocks[Def->second.first].Instructions[Def->second.second];
    if (Loaded.Op == EOp::Load) {
      const CValue From = valueOf(S, Loaded.Target);
      if (From.Targets.size() == 1 &&
          From.Targets[0].kind() == ETarget::Place &&
          strongable(S, From.Targets[0].id())) {
        CValue Held = lookup(S, From.Targets[0].id());
        Held.bStale = Before.bStale;
        if (Held == Before) {
          CValue Stored = After;
          Self->strongStore(S, From.Targets[0].id(), Stored);
        }
      }
    }
  }
  S.Registers[Pointer] = std::move(After);
  return true;
}

void CFlowSolver::CImpl::applyDefault(CState &S,
                                      const CInstruction &Instruction) {
  // The default's root applied at its use (SOLVER.md §6): its result, what
  // it stored outside its own frame, what it let leave, each with what its
  // entry state held replaced by what this state holds there.
  const CFlowSolver *Solved = Defaults.solutionOf(Instruction.Key);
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
    if (!Solved) {
      havoc(S, CurrentSite);
      const auto *Field = dyn_cast_or_null<FieldDecl>(Instruction.Declaration);
      for (const CTarget Target : Object.Targets)
        if (Target.kind() == ETarget::Place && Field)
          weakStore(S, stepPlace(Target.id(), {EStep::Field, Field, -1}),
                    Unknown);
      if (!ResultObject.Targets.empty())
        store(S, ResultObject, Unknown);
      setRegister(S, Instruction.Result, Unknown);
    }
    return;
  }
  const CImpl &Default = *Solved->Impl;
  const CState &End = Default.Exit;
  llvm::DenseMap<unsigned, CValue> Translated;
  // The places of the default's place Id in this state.
  std::function<CValue(unsigned)> placeOf = [&](unsigned Id) -> CValue {
    if (const auto It = Translated.find(Id); It != Translated.end())
      return It->second;
    const CSolverPlace &Place = Default.Places[Id];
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
        Root.Context = Instruction.Context;
        Result.add(placeTarget(intern(Root)));
        break;
      case ERoot::Local:
      case ERoot::ParamReferent:
      case ERoot::Global:
      case ERoot::ThreadLocal:
      case ERoot::StaticLiteral:
      case ERoot::Captured:
        Result.add(placeTarget(intern(Root)));
        break;
      }
    } else {
      const CValue Parent = placeOf(Place.Parent);
      const CStep Step = Place.Place.Path.back();
      for (const CTarget Target : Parent.Targets) {
        if (Target.kind() != ETarget::Place) {
          Result.add(Target);
          continue;
        }
        if (Step.Kind == EStep::Deref) {
          // What it pointed to on the default's entry: what it holds here.
          CValue Held = lookup(S, Target.id());
          for (const CTarget Each : Held.Targets)
            Result.add(Each.withMut(Each.mut() && Target.mut()));
        } else {
          const unsigned Made = stepPlace(Target.id(), Step);
          Result.add(placeTarget(Made).withMut(Target.mut() && mutOf(Made)));
        }
      }
    }
    Translated[Id] = Result;
    return Result;
  };
  auto valueIn = [&](const CValue &Value) {
    CValue Result;
    for (const CTarget Target : Value.Targets) {
      switch (Target.kind()) {
      case ETarget::Place:
        for (const CTarget Each : placeOf(Target.id()).Targets)
          Result.add(Each.withMut(Each.mut() && Target.mut()));
        break;
      case ETarget::Null:
      case ETarget::Uninit:
        Result.add(Target);
        break;
      case ETarget::Function:
        Result.add(CTarget::make(ETarget::Function,
                                 functionId(Default.Functions[Target.id()]),
                                 Target.mut()));
        break;
      case ETarget::Unknown:
        Result.add(unknownTarget(CurrentSite).withMut(Target.mut()));
        break;
      }
    }
    return Result;
  };
  // Everything translated against the state before the use, then applied.
  struct CWrite {
    CValue Places;
    CValue Value;
    CValue Deep;
    bool bWhole = false;
  };
  llvm::SmallVector<std::pair<unsigned, unsigned>, 16> Order;
  for (const auto &[Place, Entry] : End.Env)
    if (Default.Places[Place].Place.Root != ERoot::Local)
      Order.push_back({Default.Places[Place].Depth, Place});
  llvm::sort(Order);
  std::vector<CWrite> Writes;
  for (const auto &[Depth, Place] : Order) {
    const CEntry &Entry = End.Env.find(Place)->second;
    Writes.push_back({placeOf(Place), valueIn(Entry.Value),
                      valueIn(Entry.Deep), Entry.bWhole});
  }
  CValue Left;
  for (const unsigned Place : End.Escaped)
    if (Default.Places[Place].Place.Root != ERoot::Local)
      Left.join(placeOf(Place));
  CValue Result = valueIn(Default.Returned);
  for (const CWrite &Write : Writes) {
    if (Write.bWhole)
      store(S, Write.Places, Write.Value);
    else {
      bool bLeaves = false;
      for (const CTarget Target : Write.Places.Targets) {
        if (Target.kind() == ETarget::Place) {
          weakStore(S, Target.id(), Write.Value);
          bLeaves |= !Places[Target.id()].bFrame;
        } else if (Target.kind() == ETarget::Unknown) {
          bLeaves = true;
        }
      }
      if (bLeaves)
        escape(S, Write.Value);
    }
    if (!Write.Deep.empty())
      for (const CTarget Target : Write.Places.Targets)
        if (Target.kind() == ETarget::Place)
          deepAdd(S, Target.id(), Write.Deep);
  }
  escape(S, Left);
  if (!End.GlobalHavoc.empty())
    havoc(S, CurrentSite);
  setRegister(S, Instruction.Result, std::move(Result));
}

void CFlowSolver::CImpl::transfer(CState &S, unsigned Block, unsigned Index) {
  const CInstruction &Instruction = IR.Blocks[Block].Instructions[Index];
  CurrentSite = FirstSite[Block] + Index;
  switch (Instruction.Op) {
  case EOp::Field:
  case EOp::Base:
  case EOp::Element: {
    const CValue Base = valueOf(S, Instruction.Target);
    CValue Result;
    Result.bStale = Base.bStale;
    CStep Step{EStep::Field, Instruction.Declaration, Instruction.Index};
    if (Instruction.Op == EOp::Base)
      Step.Kind = EStep::Base;
    else if (Instruction.Op == EOp::Element)
      Step.Kind = EStep::Element;
    for (const CTarget Target : Base.Targets) {
      if (Target.kind() != ETarget::Place) {
        Result.add(Target);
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
    const CValue From = valueOf(S, Instruction.Target);
    CValue Result;
    bool bStale = false;
    for (const CTarget Target : From.Targets) {
      switch (Target.kind()) {
      case ETarget::Place: {
        const bool bFrame = Places[Target.id()].bFrame;
        const QualType Type = Places[Target.id()].Type.isNull()
                                  ? QualType()
                                  : Places[Target.id()].Type.getCanonicalType();
        CValue Held;
        // A whole class or array: what is in it, and what can't be told of
        // its parts without entries.
        if (!Type.isNull() && (Type->isRecordType() || Type->isArrayType())) {
          Held = contents(S, Target.id());
          Held.add(unknownTarget(CurrentSite));
        } else
          Held = lookup(S, Target.id());
        // A load from the frame gives what was stored there, stale if it
        // was stored before a suspension; from anywhere else a fresh value.
        if (bFrame)
          bStale |= Held.bStale;
        Held.bStale = false;
        Result.join(Held);
        break;
      }
      case ETarget::Unknown:
        Result.add(unknownTarget(CurrentSite));
        break;
      case ETarget::Function:
        Result.add(Target);
        break;
      case ETarget::Null:
      case ETarget::Uninit:
        break;
      }
    }
    Result.bStale = bStale;
    setRegister(S, Instruction.Result, std::move(Result));
    break;
  }
  case EOp::Store: {
    if (Instruction.Operands.empty())
      break;
    const CValue Destination = valueOf(S, Instruction.Target);
    const COperand &Given = Instruction.Operands[0];
    CValue Value = Given.Kind == EOperand::Object ? contents(S, Given.Id)
                                                  : valueOf(S, Given);
    store(S, Destination, Value);
    break;
  }
  case EOp::Call: {
    llvm::SmallVector<CValue, 4> Arguments;
    for (const COperand &Operand : Instruction.Operands)
      Arguments.push_back(valueOf(S, Operand));
    const CValue ResultObject = valueOf(S, Instruction.Target);
    const CValue *Into = Instruction.Target ? &ResultObject : nullptr;
    if (static_cast<ECall>(Instruction.Kind) != ECall::Indirect) {
      call(S, dyn_cast_or_null<FunctionDecl>(Instruction.Declaration),
           ECallForm::Call, Arguments, Instruction, Into);
      break;
    }
    // Through a function value: each function it can be, joined; anything
    // else, a call that can't be told (CONTRACTS.md §1).
    const CValue Callee = valueOf(S, Instruction.Callee);
    const bool bFunctions =
        !Callee.Targets.empty() &&
        llvm::all_of(Callee.Targets, [](CTarget Target) {
          return Target.kind() == ETarget::Function;
        });
    if (!bFunctions) {
      call(S, nullptr, ECallForm::Call, Arguments, Instruction, Into);
      break;
    }
    CState Joined;
    for (const CTarget Target : Callee.Targets) {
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
    call(S, dyn_cast_or_null<FunctionDecl>(Instruction.Declaration),
         ECallForm::Construct, Arguments, Instruction, &Made);
    break;
  }
  case EOp::Dtor: {
    if (!Instruction.Declaration)
      break;
    const CValue Object = valueOf(S, Instruction.Target);
    call(S, dyn_cast<FunctionDecl>(Instruction.Declaration),
         ECallForm::Destroy, {Object}, Instruction, nullptr);
    break;
  }
  case EOp::Pointer: {
    const CValue Given = Instruction.Operands.empty()
                             ? valueOf(S, Instruction.Target)
                             : valueOf(S, Instruction.Operands[0]);
    CValue Result;
    Result.bStale = Given.bStale;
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
      case EPointer::Derived: {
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
        Result.add(Target);
        break;
      case EPointer::Const:
        Result.add(Target.withMut(false));
        break;
      case EPointer::Unconst:
        Result.add(Target.withMut(true));
        break;
      case EPointer::FromInt:
      case EPointer::ToInt:
        break;
      }
    }
    if (Kind == EPointer::FromInt)
      Result.add(unknownTarget(CurrentSite));
    setRegister(S, Instruction.Result, std::move(Result));
    break;
  }
  case EOp::PtrAdd: {
    const CValue Given = Instruction.Operands.empty()
                             ? CValue()
                             : valueOf(S, Instruction.Operands[0]);
    CValue Result;
    Result.bStale = Given.bStale;
    for (const CTarget Target : Given.Targets) {
      if (Target.kind() != ETarget::Place) {
        Result.add(Target);
        continue;
      }
      // Another element of the array the pointer is into; a pointer to an
      // object that isn't an element stays at it.
      const int Parent = Places[Target.id()].Parent;
      if (Parent >= 0 &&
          Places[Target.id()].Place.Path.back().Kind == EStep::Element)
        Result.add(placeTarget(stepPlace(Parent, {EStep::Element, nullptr, -1}))
                       .withMut(Target.mut()));
      else
        Result.add(Target);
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
    // A closure that leaves lets go what it captured: by reference the
    // places, by copy the values (CONTRACTS.md §1).
    if (static_cast<EClosure>(Instruction.Kind) == EClosure::Leaves)
      for (const CTarget Target : valueOf(S, Instruction.Target).Targets)
        if (Target.kind() == ETarget::Place)
          escape(S, contents(S, Target.id()));
    break;
  case EOp::Suspend:
    // Every value was made before the suspension.
    for (auto &[Place, Entry] : S.Env)
      Entry.Value.bStale = true;
    for (auto &[Register, Value] : S.Registers)
      Value.bStale = true;
    break;
  case EOp::Ret:
  case EOp::RampRet:
    if (!Instruction.Operands.empty()) {
      const CValue Value = valueOf(S, Instruction.Operands[0]);
      if (Instruction.Op == EOp::Ret && bReplaying)
        Returned.join(Value);
      // A default's value goes to its use, not to the caller.
      if (Instruction.Operands[0].Kind != EOperand::Object &&
          !(Instruction.Op == EOp::Ret &&
            IR.Kind == ERootKind::DefaultArgument))
        escape(S, Value);
    }
    break;
  case EOp::Coret:
  case EOp::Throw:
  case EOp::Decl:
  case EOp::Param:
  case EOp::FormFn:
  case EOp::Point:
    break;
  case EOp::InitDone:
    if (Instruction.Target.Kind == EOperand::Place) {
      auto It = llvm::lower_bound(S.HasValue, Instruction.Target.Id);
      if (It == S.HasValue.end() || *It != Instruction.Target.Id)
        S.HasValue.insert(It, Instruction.Target.Id);
    }
    break;
  case EOp::ScopeEnd:
  case EOp::Expire:
  case EOp::EndLife: {
    // The object ends: what is left of it has no value.
    CValue Ended;
    Ended.add(CTarget::make(ETarget::Uninit, 0, false));
    for (const CTarget Target : valueOf(S, Instruction.Target).Targets)
      if (Target.kind() == ETarget::Place)
        strongStore(S, Target.id(), Ended);
    break;
  }
  case EOp::CatchParam: {
    CValue Thrown;
    Thrown.add(unknownTarget(CurrentSite));
    for (const CTarget Target : valueOf(S, Instruction.Target).Targets)
      if (Target.kind() == ETarget::Place)
        strongStore(S, Target.id(), Thrown);
    break;
  }
  case EOp::Default:
    applyDefault(S, Instruction);
    break;
  case EOp::Unknown: {
    // What isn't modelled: every operand leaves, the result can't be told.
    for (const COperand &Operand : Instruction.Operands)
      escape(S, valueOf(S, Operand));
    havoc(S, CurrentSite);
    CValue Result;
    Result.add(unknownTarget(CurrentSite));
    setRegister(S, Instruction.Result, std::move(Result));
    break;
  }
  }
}

bool CFlowSolver::CImpl::joinState(CState &Into, const CState &From,
                                   const llvm::BitVector *Live) {
  if (!From.bReached)
    return false;
  if (!Into.bReached) {
    Into = From;
    if (Live)
      for (auto It = Into.Registers.begin(); It != Into.Registers.end();) {
        auto Current = It++;
        if (Current->first >= Live->size() || !Live->test(Current->first))
          Into.Registers.erase(Current);
      }
    return true;
  }
  bool bChanged = false;
  // An entry of only one side adds to what the other holds there.
  for (auto &[Place, Entry] : Into.Env)
    if (!From.Env.count(Place) && Entry.bWhole) {
      Entry.bWhole = false;
      bChanged = true;
    }
  for (const auto &[Place, Entry] : From.Env) {
    auto [It, bNew] = Into.Env.try_emplace(Place);
    if (bNew) {
      It->second.Value = Entry.Value;
      It->second.Deep = Entry.Deep;
      It->second.bWhole = false;
      bChanged = true;
      continue;
    }
    if (It->second.bWhole && !Entry.bWhole) {
      It->second.bWhole = false;
      bChanged = true;
    }
    bChanged |= It->second.Value.join(Entry.Value);
    bChanged |= It->second.Deep.join(Entry.Deep);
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
  // Has its value on every path.
  llvm::SmallVector<unsigned, 4> Both;
  std::set_intersection(Into.HasValue.begin(), Into.HasValue.end(),
                        From.HasValue.begin(), From.HasValue.end(),
                        std::back_inserter(Both));
  if (Both.size() != Into.HasValue.size()) {
    Into.HasValue = std::move(Both);
    bChanged = true;
  }
  for (const unsigned Place : From.Escaped)
    bChanged |= Into.Escaped.insert(Place).second;
  bChanged |= Into.GlobalHavoc.join(From.GlobalHavoc);
  // The cap on what the joins made.
  if (bChanged) {
    llvm::SmallVector<unsigned, 8> Keys;
    for (const auto &[Place, Entry] : Into.Env)
      Keys.push_back(Place);
    for (const unsigned Place : Keys) {
      CEntry &Entry = Into.Env[Place];
      settle(Into, Entry.Value);
      settle(Into, Entry.Deep);
    }
    for (auto &[Register, Value] : Into.Registers)
      settle(Into, Value);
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
}

void CFlowSolver::CImpl::prepare() {
  bConstructor = isa_and_nonnull<CXXConstructorDecl>(IR.Owner);
  // The IR's places keep their ids; their prefixes are interned after them.
  Places.resize(IR.Places.size());
  for (unsigned Id = 0; Id < IR.Places.size(); ++Id) {
    Places[Id].Place = IR.Places[Id];
    PlaceIds.emplace(keyOf(IR.Places[Id]), Id);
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
  const unsigned nBlocks = IR.Blocks.size();
  FirstSite.resize(nBlocks);
  for (unsigned Block = 0; Block < nBlocks; ++Block) {
    FirstSite[Block] = Sites.size();
    for (unsigned Index = 0; Index < IR.Blocks[Block].Instructions.size();
         ++Index) {
      Sites.push_back({Block, Index});
      const CInstruction &Instruction = IR.Blocks[Block].Instructions[Index];
      if (Instruction.Result)
        Definitions.try_emplace(Instruction.Result, Block, Index);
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
  // Without Work, a replay: the points, what is returned, the exit state.
  llvm::SmallVector<std::pair<unsigned, CState>, 4> Chain;
  Chain.push_back({Block, std::move(S)});
  while (!Chain.empty()) {
    auto [At, State] = std::move(Chain.back());
    Chain.pop_back();
    if (Work)
      ++Passes[At];
    CState Before;
    const CBlock &Made = IR.Blocks[At];
    const unsigned nInstructions = Made.Instructions.size();
    const bool bThrowing = nInstructions && Made.Instructions.back().bThrows;
    for (unsigned Index = 0; Index < nInstructions; ++Index) {
      if (bThrowing && Index + 1 == nInstructions)
        Before = State;
      if (!Work && Made.Instructions[Index].Op == EOp::Point)
        Points.push_back({At, Index, State});
      transfer(State, At, Index);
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
  // one: a block is taken again only when what reaches it changed.
  std::set<unsigned> Work{IR.Entry};
  while (!Work.empty()) {
    const unsigned Block = *Work.begin();
    Work.erase(Work.begin());
    run(Block, In[Block], &Work);
  }
  Stats.Roots = 1;
  Stats.Blocks = nBlocks;
  for (unsigned Block = 0; Block < nBlocks; ++Block) {
    Stats.Instructions += IR.Blocks[Block].Instructions.size();
    Stats.MaxEntries =
        std::max<unsigned>(Stats.MaxEntries, In[Block].Env.size());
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
  bReplaying = false;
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
    Text = "fn " + Functions[Target.id()]->getQualifiedNameAsString();
    return Text;
  case ETarget::Unknown: {
    if (Target.id() == 0)
      return Target.mut() ? "unknown(cap)" : "unknown(cap) const";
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

const CState &CFlowSolver::exitState() const { return Impl->Exit; }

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

void CFlowSolver::dumpPoints(llvm::raw_ostream &Out,
                             const SourceManager &SM) const {
  const CImpl &I = *Impl;
  for (const CPointState &Point : I.Points) {
    const CInstruction &Instruction =
        I.IR.Blocks[Point.Block].Instructions[Point.Index];
    if (Instruction.Index >= 0 &&
        static_cast<size_t>(Instruction.Index) < I.IR.PointLabels.size() &&
        I.IR.PointLabels[Instruction.Index] == "exit")
      continue;
    Out << "point ";
    if (Instruction.Index >= 0 &&
        static_cast<size_t>(Instruction.Index) < I.IR.PointLabels.size())
      Out << I.IR.PointLabels[Instruction.Index];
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
              llvm::StringRef(I.IR.PointLabels[Instruction.Index])
                  .ends_with("+temporaries"));
  }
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
  const CImpl &I = *Impl;
  {
    const CState &S = State;
    // Each place with an entry, by what it holds; of the temporaries only
    // those still alive.
    std::vector<std::pair<std::string, std::string>> Lines;
    for (const auto &[Place, Entry] : S.Env) {
      if (I.Places[Place].Place.Root == ERoot::Temporary && !bTemporaries)
        continue;
      const CValue Held = I.lookup(S, Place);
      Lines.push_back({placeText(Place), I.valueText(Held, SM)});
    }
    llvm::sort(Lines);
    for (const auto &[Place, Value] : Lines)
      Out << "  " << Place << " = " << Value << "\n";
    std::vector<std::string> Texts;
    for (const unsigned Place : S.Escaped)
      Texts.push_back(placeText(Place));
    llvm::sort(Texts);
    if (!Texts.empty()) {
      Out << "  escaped:";
      for (const std::string &Text : Texts)
        Out << " " << Text;
      Out << "\n";
    }
    Texts.clear();
    for (const unsigned Place : S.HasValue)
      Texts.push_back(placeText(Place));
    llvm::sort(Texts);
    if (!Texts.empty() || I.bConstructor) {
      Out << "  has-value:";
      for (const std::string &Text : Texts)
        Out << " " << Text;
      Out << "\n";
    }
    if (!S.GlobalHavoc.empty())
      Out << "  globals: " << I.valueText(S.GlobalHavoc, SM) << "\n";
  }
}

} // namespace clang::tidy::malterlib::flow
