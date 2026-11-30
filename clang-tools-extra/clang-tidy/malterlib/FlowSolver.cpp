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
  /// The place its path starts at (itself when it has no steps).
  unsigned Root = 0;
  QualType Type;
  /// A frame object or a containment subplace of one: it is private while
  /// its object hasn't left (CONTRACTS.md §1.A). Everything else is memory.
  bool bFrame = false;
  /// What it holds before anything is stored in it is `uninit`: a part of a
  /// local that isn't a parameter, or of a temporary.
  bool bUninit = false;
  /// Every step is one place: no unknown element, member or `Any`.
  bool bConcrete = true;
  /// The number of steps, `Any` not counted.
  unsigned Depth = 0;
  /// Its last step is `Any` (past the path limit), which takes every
  /// further step but a `Deref` of a frame place.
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
  /// A default's root, whose `This` and `ReturnSlot` are the use's objects.
  bool bDefault = false;

  std::vector<CState> In;
  std::vector<unsigned> Passes;
  CState Exit;
  CValue Returned;
  std::vector<CPointState> Points;
  bool bReplaying = false;
  unsigned CurrentSite = 0;
  /// The instruction transferred is an array filler's.
  bool bFilling = false;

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

  // Private places and memory.
  bool isPrivate(const CState &S, unsigned Id) const {
    return Places[Id].bFrame && !S.Left.contains(Places[Id].Root);
  }
  CValue memoryValue(unsigned Id);
  CValue initial(unsigned Id);
  CValue sourced(unsigned Id);
  CValue load(CState &S, unsigned Id);
  bool hasValue(const CState &S, unsigned Id) const;
  int find(const CPlace &Place) const;
  void variantsOf(unsigned Id,
                  llvm::SmallVectorImpl<std::pair<unsigned, unsigned>> &Out);
  CValue lookup(const CState &S, unsigned Id);
  CValue contents(const CState &S, unsigned Id);
  template <typename F> void forEachUnder(unsigned Id, F &&Fn) const;
  void settle(CState &S, CValue &Value);
  void joinValue(CState &S, CValue &Into, const CValue &From);
  void strongStore(CState &S, unsigned Id, CValue Value,
                   llvm::ArrayRef<unsigned> Sources = {});
  void weakStore(CState &S, unsigned Id, const CValue &Value);
  void store(CState &S, const CValue &Destination, const CValue &Value);
  bool copyObject(CState &S, const CValue &Destination, const CValue &Source);
  void leave(CState &S, const CValue &Value, bool bConstView = false);
  void leavePlace(CState &S, unsigned Id, bool bMut);
  CValue reach(CState &S, const CValue &Value, bool *bMutInside);
  void setRegister(CState &S, unsigned Register, CValue Value);

  // Transfers.
  CValue valueOf(const CState &S, const COperand &Operand);
  void transfer(CState &S, unsigned Block, unsigned Index);
  void call(CState &S, const FunctionDecl *Callee, ECallForm Form,
            llvm::ArrayRef<CValue> Arguments, const CInstruction &Instruction,
            const CValue *ResultObject);
  void end(CState &S, const CValue &Ended, bool bBegins);
  void applyDefault(CState &S, const CInstruction &Instruction);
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
  if (Step.Kind == EStep::Deref)
    return false;
  switch (Wild.Kind) {
  case EStep::Element:
    return Step.Kind == EStep::Element;
  case EStep::Field:
    return Step.Kind == EStep::Field;
  case EStep::Any:
    return Wild.Index <= 0;
  case EStep::Base:
  case EStep::Deref:
    return false;
  }
  return false;
}

static bool sameStep(const CStep &Left, const CStep &Right) {
  return Left.Kind == Right.Kind && Left.Declaration == Right.Declaration &&
         Left.Index == Right.Index;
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
    Made.Root = Id;
    Made.Type = rootType(Place);
    // The frame: the root's locals and temporaries; of a default, also the
    // objects of its use it makes (CONTRACTS.md §1.A).
    Made.bFrame =
        Place.Root == ERoot::Local || Place.Root == ERoot::Temporary ||
        (bDefault &&
         (Place.Root == ERoot::This || Place.Root == ERoot::ReturnSlot));
    const auto *Variable =
        Place.Root == ERoot::Local
            ? dyn_cast_or_null<VarDecl>(static_cast<const Decl *>(Place.Anchor))
            : nullptr;
    Made.bUninit = (Place.Root == ERoot::Local &&
                    !isa_and_nonnull<ParmVarDecl>(Variable)) ||
                   Place.Root == ERoot::Temporary;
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
  // Through a pointer is memory; `Any` of index 1 is somewhere reached
  // through one.
  const bool bLeaves =
      Step.Kind == EStep::Deref || (Step.Kind == EStep::Any && Step.Index > 0);
  Made.bFrame = Up.bFrame && !bLeaves;
  Made.bUninit = Up.bUninit && !bLeaves;
  Made.bConcrete = Up.bConcrete && !isWildcard(Step);
  Made.bEndsInAny = Step.Kind == EStep::Any;
  Made.Depth = Up.Depth + (Step.Kind == EStep::Any ? 0 : 1);
  Places[Parent].Children.push_back(Id);
  if (isWildcard(Step))
    Places[Parent].bWildcardChildren = true;
  if (Step.Kind == EStep::Base)
    Places[Parent].BaseChildren.push_back(Id);
}

unsigned CFlowSolver::CImpl::stepPlace(unsigned Id, CStep Step) {
  // Past the path limit: `Any` takes every step, but a frame place's
  // `Deref`, which leaves the object (SOLVER.md §1).
  if (Places[Id].bEndsInAny) {
    if (Step.Kind != EStep::Deref || !Places[Id].bFrame)
      return Id;
    Step = {EStep::Any, nullptr, 1};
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
  if (Step.Kind != EStep::Any && Places[Id].Depth >= Options.PathLimit) {
    if (!bReplaying) {
      ++Stats.PathLimitHits;
      if (Stats.PathLimitAt.size() < 16)
        Stats.PathLimitAt.push_back(siteLocation(CurrentSite));
    }
    Step = {EStep::Any, nullptr,
            Step.Kind == EStep::Deref || !Places[Id].bFrame ? 1 : -1};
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

// Private places and memory.

CValue CFlowSolver::CImpl::memoryValue(unsigned Id) {
  // What the declaration of a place of memory says it holds: what it holds,
  // `Held(place)` (the place `P.Deref`), of which nothing more is known; a
  // pointer may be null (CONTRACTS.md §1.A).
  CValue Value;
  if (Places[Id].bEndsInAny) {
    Value.add(CTarget::make(
        ETarget::Place,
        Places[Id].bFrame ? stepPlace(Id, {EStep::Deref, nullptr, -1}) : Id,
        true));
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
  return Value;
}

CValue CFlowSolver::CImpl::initial(unsigned Id) {
  // A private place before the root stores anything in it: `uninit` of a
  // local or a temporary, what it was given of a by-value parameter (its
  // declaration's, as of memory).
  if (Places[Id].bUninit) {
    CValue Value;
    Value.add(CTarget::make(ETarget::Uninit, 0, false));
    return Value;
  }
  return memoryValue(Id);
}

CValue CFlowSolver::CImpl::sourced(unsigned Id) {
  // What a subplace of a copy holds of its source's: the source's initial
  // content, or what the declaration of memory says.
  return Places[Id].bFrame ? initial(Id) : memoryValue(Id);
}

bool CFlowSolver::CImpl::hasValue(const CState &S, unsigned Id) const {
  // Of the object a constructor makes: whether the member or base the place
  // is in has had its initializer on every path.
  for (int At = Id; At >= 0; At = Places[At].Parent) {
    if (llvm::binary_search(S.HasValue, static_cast<unsigned>(At)))
      return true;
    if (Places[At].Parent >= 0 &&
        Places[At].Place.Path.back().Kind == EStep::Field)
      for (const unsigned Base : Places[Places[At].Parent].BaseChildren)
        if (covers(Places[Base].Place.Path.back(),
                   Places[At].Place.Path.back()) &&
            llvm::binary_search(S.HasValue, Base))
          return true;
  }
  return false;
}

CValue CFlowSolver::CImpl::load(CState &S, unsigned Id) {
  if (isPrivate(S, Id))
    return lookup(S, Id);
  // Memory: what the declaration says; of the object a constructor makes,
  // nothing before its initializer has run (CONTRACTS.md §1).
  CValue Value = memoryValue(Id);
  if (bConstructor && Places[Places[Id].Root].Place.Root == ERoot::This &&
      Places[Id].bFrame == false && !hasValue(S, Id)) {
    bool bThrough = false;
    for (int At = Id; Places[At].Parent >= 0; At = Places[At].Parent)
      bThrough |= Places[At].Place.Path.back().Kind == EStep::Deref ||
                  (Places[At].Place.Path.back().Kind == EStep::Any &&
                   Places[At].Place.Path.back().Index > 0);
    if (!bThrough)
      Value.add(CTarget::make(ETarget::Uninit, 0, false));
  }
  return Value;
}

int CFlowSolver::CImpl::find(const CPlace &Place) const {
  const auto It = PlaceIds.find(keyOf(Place));
  return It == PlaceIds.end() ? -1 : static_cast<int>(It->second);
}

void CFlowSolver::CImpl::variantsOf(
    unsigned Id, llvm::SmallVectorImpl<std::pair<unsigned, unsigned>> &Out) {
  // The places \p Id may be, or that may be it, through the wildcard steps
  // of its path or of its siblings', each with the depth of the first step
  // where it differs from Id (SOLVER.md §2).
  llvm::SmallVector<unsigned, 8> Chain;
  for (int At = Id; At >= 0; At = Places[At].Parent)
    Chain.push_back(At);
  std::reverse(Chain.begin(), Chain.end());
  const unsigned nSteps = Chain.size() - 1;
  // Depth-first over the alternatives at each step.
  std::function<void(unsigned, unsigned, int)> Walk =
      [&](unsigned Depth, unsigned At, int Diverged) {
        if (Depth == nSteps) {
          if (Diverged >= 0)
            Out.push_back({At, static_cast<unsigned>(Diverged)});
          return;
        }
        const CStep &Step = Places[Chain[Depth + 1]].Place.Path.back();
        for (const unsigned Child : Places[At].Children) {
          const CStep &Other = Places[Child].Place.Path.back();
          const bool bSame = sameStep(Other, Step);
          if (!bSame && !(Places[At].bWildcardChildren &&
                          ((isWildcard(Other) && wildcardCovers(Other, Step)) ||
                           (isWildcard(Step) && wildcardCovers(Step, Other)))))
            continue;
          Walk(Depth + 1, Child,
               Diverged >= 0 ? Diverged
               : bSame       ? -1
                             : static_cast<int>(Depth));
        }
      };
  Walk(0, Chain[0], -1);
}

CValue CFlowSolver::CImpl::lookup(const CState &S, unsigned Id) {
  // The value of a private place: its prefixes' entries in the same object,
  // up to a Whole one; then those of the places it may be (variants); then
  // its initial content.
  CValue Result;
  // From \p From up its prefixes; of a variant only those longer than
  // \p Common, the length of the path it shares with Id.
  auto Walk = [&](unsigned From, int Common) {
    llvm::SmallVector<CStep, 4> Suffix;
    for (unsigned At = From;;) {
      if (Common >= 0 &&
          Places[At].Place.Path.size() <= static_cast<unsigned>(Common))
        return false;
      if (const auto It = S.Env.find(At); It != S.Env.end()) {
        const CEntry &Entry = It->second;
        if (Suffix.empty() || Entry.Sources.empty())
          Result.join(Entry.Value);
        else {
          llvm::SmallVector<CStep, 4> Path(Suffix.rbegin(), Suffix.rend());
          for (const unsigned Source : Entry.Sources)
            Result.join(sourced(stepPath(Source, Path)));
        }
        if (Entry.bWhole)
          return true;
      }
      const CSolverPlace &Place = Places[At];
      if (Place.Parent < 0)
        return false;
      const CStep &Step = Place.Place.Path.back();
      // A member of a base subobject that has an entry of its own.
      if (Step.Kind == EStep::Field)
        for (const unsigned Base : Places[Place.Parent].BaseChildren)
          if (covers(Places[Base].Place.Path.back(), Step))
            if (const auto It = S.Env.find(Base); It != S.Env.end()) {
              Result.join(It->second.Value);
              if (It->second.bWhole)
                return true;
            }
      Suffix.push_back(Step);
      At = Place.Parent;
    }
  };
  if (S.Env.empty())
    return initial(Id);
  llvm::SmallVector<std::pair<unsigned, unsigned>, 4> Variants;
  variantsOf(Id, Variants);
  for (const auto &[Variant, Common] : Variants)
    Walk(Variant, static_cast<int>(Common));
  if (Walk(Id, -1))
    return Result;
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
            S.Env.count(Sibling) && S.Env.find(Sibling)->second.bWhole)
          ++nTracked;
      }
      if (nElements && nTracked == nElements)
        return Result;
    }
  Result.join(initial(Id));
  return Result;
}

template <typename F>
void CFlowSolver::CImpl::forEachUnder(unsigned Id, F &&Fn) const {
  // The place and its subplaces in the same object; a base subobject's
  // members named on its object too.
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
    for (const unsigned Child : Places[At].Children)
      if (Places[Child].bFrame == Places[At].bFrame)
        Work.push_back(Child);
  }
}

CValue CFlowSolver::CImpl::contents(const CState &S, unsigned Id) {
  // Everything a private object holds: its value and its parts' entries.
  CValue Result = lookup(S, Id);
  forEachUnder(Id, [&](unsigned At) {
    if (const auto It = S.Env.find(At); It != S.Env.end())
      Result.join(It->second.Value);
  });
  return Result;
}

void CFlowSolver::CImpl::settle(CState &S, CValue &Value) {
  // The target cap: past it the value is `unknown`, the top, and its
  // private places leave (SOLVER.md §4).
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
  leave(S, Left);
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
  // A capped value absorbs places: they leave.
  CValue Absorbed;
  CValue Rest = From;
  Rest.Targets.clear();
  for (const CTarget Target : From.Targets)
    (Target.kind() == ETarget::Place ? Absorbed : Rest).add(Target);
  Into.join(Rest);
  leave(S, Absorbed);
}

void CFlowSolver::CImpl::setRegister(CState &S, unsigned Register,
                                     CValue Value) {
  if (!Register)
    return;
  settle(S, Value);
  S.Registers[Register] = std::move(Value);
}

void CFlowSolver::CImpl::strongStore(CState &S, unsigned Id, CValue Value,
                                     llvm::ArrayRef<unsigned> Sources) {
  settle(S, Value);
  if (!isPrivate(S, Id))
    return;
  llvm::SmallVector<unsigned, 8> Under;
  forEachUnder(Id, [&](unsigned At) { Under.push_back(At); });
  for (const unsigned At : Under)
    S.Env.erase(At);
  CEntry &Entry = S.Env[Id];
  Entry.Value = std::move(Value);
  Entry.Sources.assign(Sources.begin(), Sources.end());
  llvm::sort(Entry.Sources);
  Entry.Sources.erase(std::unique(Entry.Sources.begin(), Entry.Sources.end()),
                      Entry.Sources.end());
  Entry.bWhole = true;
}

void CFlowSolver::CImpl::weakStore(CState &S, unsigned Id,
                                   const CValue &Value) {
  if (!isPrivate(S, Id))
    return;
  // Into every entry under the place (a Whole one there would otherwise
  // hide it), and an added entry of its own.
  llvm::SmallVector<unsigned, 8> Tracked;
  forEachUnder(Id, [&](unsigned At) {
    if (S.Env.count(At))
      Tracked.push_back(At);
  });
  for (const unsigned At : Tracked)
    joinValue(S, S.Env[At].Value, Value);
  if (!S.Env.count(Id))
    joinValue(S, S.Env[Id].Value, Value);
}

void CFlowSolver::CImpl::store(CState &S, const CValue &Destination,
                               const CValue &Value) {
  // Into one private place that can be told, strong; into several, weak;
  // into memory, or where it can't be told, the value leaves and nothing is
  // remembered (CONTRACTS.md §1.A).
  llvm::SmallVector<unsigned, 4> Private;
  bool bMemory = false;
  for (const CTarget Target : Destination.Targets) {
    if (Target.kind() == ETarget::Place)
      if (isPrivate(S, Target.id()))
        Private.push_back(Target.id());
      else
        bMemory = true;
    else if (Target.kind() == ETarget::Unknown)
      bMemory = true;
  }
  if (bMemory)
    leave(S, Value);
  // An array filler: every element without a value of its own gets it.
  if (bFilling && Private.size() == 1 && !bMemory &&
      Places[Private[0]].Parent >= 0 &&
      Places[Private[0]].Place.Path.back().Kind == EStep::Element &&
      Places[Private[0]].Place.Path.back().Index < 0 &&
      Places[Places[Private[0]].Parent].bConcrete) {
    const unsigned Array = Places[Private[0]].Parent;
    llvm::SmallVector<std::pair<unsigned, CEntry>, 8> Written;
    forEachUnder(Array, [&](unsigned At) {
      if (At != Array)
        if (const auto It = S.Env.find(At); It != S.Env.end())
          Written.push_back({At, It->second});
    });
    strongStore(S, Array, Value);
    for (auto &[At, Entry] : Written)
      S.Env[At] = std::move(Entry);
    return;
  }
  if (Private.size() == 1 && !bMemory && Places[Private[0]].bConcrete)
    strongStore(S, Private[0], Value);
  else
    for (const unsigned Place : Private)
      weakStore(S, Place, Value);
}

bool CFlowSolver::CImpl::copyObject(CState &S, const CValue &Destination,
                                    const CValue &Source) {
  // A memberwise copy (a trivial or defaulted copy or move): of a private
  // object, its tracked contents, of memory, what the declarations say
  // (SOLVER.md §3). False when it isn't one object into one object.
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
  const bool bFromPrivate = isPrivate(S, From);
  if (!isPrivate(S, To) || !Places[To].bConcrete) {
    // Into memory: what the source holds leaves.
    if (bFromPrivate)
      leave(S, contents(S, From));
    if (isPrivate(S, To))
      weakStore(S, To, bFromPrivate ? contents(S, From) : memoryValue(From));
    return true;
  }
  if (!bFromPrivate) {
    const unsigned Sources[] = {From};
    strongStore(S, To, memoryValue(From), Sources);
    return true;
  }
  // What governs the source's parts without entries: the Whole entry at or
  // above it, or its initial content.
  llvm::SmallVector<CStep, 4> Suffix;
  llvm::SmallVector<unsigned, 1> Sources{From};
  bool bExact = true;
  for (unsigned At = From;;) {
    if (const auto It = S.Env.find(At); It != S.Env.end()) {
      if (!It->second.bWhole) {
        bExact = false;
        break;
      }
      Sources.clear();
      llvm::SmallVector<CStep, 4> Path(Suffix.rbegin(), Suffix.rend());
      for (const unsigned Source : It->second.Sources)
        Sources.push_back(stepPath(Source, Path));
      break;
    }
    if (Places[At].Parent < 0)
      break;
    Suffix.push_back(Places[At].Place.Path.back());
    At = Places[At].Parent;
  }
  // A place the source may be through a wildcard that has an entry can't be
  // copied part by part.
  llvm::SmallVector<std::pair<unsigned, unsigned>, 4> Variants;
  variantsOf(From, Variants);
  for (const auto &[Variant, Common] : Variants)
    for (int At = Variant; At >= 0 && Places[At].Place.Path.size() > Common;
         At = Places[At].Parent)
      bExact &= !S.Env.count(At);
  if (!bExact) {
    CValue All = contents(S, From);
    All.add(unknownTarget(CurrentSite));
    strongStore(S, To, All);
    return true;
  }
  // The entries under the source, as they are now, then the copy.
  llvm::SmallVector<std::pair<llvm::SmallVector<CStep, 4>, CEntry>, 8> Copied;
  forEachUnder(From, [&](unsigned At) {
    if (At == From)
      return;
    const auto It = S.Env.find(At);
    if (It == S.Env.end())
      return;
    llvm::SmallVector<CStep, 4> Path;
    for (unsigned Up = At; Up != From && Places[Up].Parent >= 0;
         Up = Places[Up].Parent)
      Path.push_back(Places[Up].Place.Path.back());
    std::reverse(Path.begin(), Path.end());
    Copied.push_back({Path, It->second});
  });
  strongStore(S, To, lookup(S, From), Sources);
  for (auto &[Path, Entry] : Copied)
    S.Env[stepPath(To, Path)] = Entry;
  return true;
}

void CFlowSolver::CImpl::leavePlace(CState &S, unsigned Id, bool bMut) {
  // THE leaving rule (CONTRACTS.md §1.A, SOLVER.md §3's table): a frame
  // object whose address leaves with a view that can change it is memory
  // from here, and so is every private object its contents refer to with
  // such a view; one a const view of leaves keeps its contents and may come
  // back from calls, and what it refers to with a view that can change it
  // leaves.
  llvm::SmallVector<std::pair<unsigned, bool>, 8> Work{{Id, bMut}};
  while (!Work.empty()) {
    const auto [At, bChange] = Work.pop_back_val();
    if (!Places[At].bFrame)
      continue;
    const unsigned Root = Places[At].Root;
    if (S.Left.contains(Root))
      continue;
    if (!bChange && !S.Exposed.insert(Root).second)
      continue;
    // What it holds, before it is forgotten.
    llvm::SmallVector<unsigned, 8> Under;
    forEachUnder(Root, [&](unsigned Under_) {
      if (S.Env.count(Under_))
        Under.push_back(Under_);
    });
    for (const unsigned Each : Under)
      for (const CTarget Target : S.Env[Each].Value.Targets)
        if (Target.kind() == ETarget::Place && Places[Target.id()].bFrame)
          Work.push_back({Target.id(), Target.mut()});
    if (bChange) {
      S.Left.insert(Root);
      S.Exposed.erase(Root);
      for (const unsigned Each : Under)
        S.Env.erase(Each);
    }
  }
}

void CFlowSolver::CImpl::leave(CState &S, const CValue &Value,
                               bool bConstView) {
  for (const CTarget Target : Value.Targets)
    if (Target.kind() == ETarget::Place && isPrivate(S, Target.id()))
      leavePlace(S, Target.id(), Target.mut() && !bConstView);
}

CValue CFlowSolver::CImpl::reach(CState &S, const CValue &Value,
                                 bool *bMutInside) {
  // The private places the value's private targets refer to through what
  // they hold, transitively, each with the view it is held by; whether one
  // is held by a view that can change it.
  CValue Reached;
  llvm::SmallVector<unsigned, 8> Work;
  llvm::DenseSet<unsigned> Seen;
  for (const CTarget Target : Value.Targets)
    if (Target.kind() == ETarget::Place && isPrivate(S, Target.id()))
      Work.push_back(Places[Target.id()].Root);
  while (!Work.empty()) {
    const unsigned Root = Work.pop_back_val();
    if (!Seen.insert(Root).second)
      continue;
    forEachUnder(Root, [&](unsigned At) {
      const auto It = S.Env.find(At);
      if (It == S.Env.end())
        return;
      for (const CTarget Target : It->second.Value.Targets)
        if (Target.kind() == ETarget::Place && isPrivate(S, Target.id())) {
          Reached.add(Target);
          if (Target.mut() && bMutInside)
            *bMutInside = true;
          Work.push_back(Places[Target.id()].Root);
        }
    });
  }
  return Reached;
}

// Transfers.

CValue CFlowSolver::CImpl::valueOf(const CState &S, const COperand &Operand) {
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
    Value.add(
        CTarget::make(ETarget::Function, functionId(Operand.Function), false));
    break;
  case EOperand::Unknown:
    Value.add(unknownTarget(CurrentSite));
    break;
  }
  return Value;
}

/// Whether \p Function is a copy or move (constructor or assignment) that
/// copies member by member: trivial, or defaulted.
static bool isMemberwiseCopy(const FunctionDecl *Function) {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Function);
  if (!Method || !(Method->isTrivial() || Method->isDefaulted()))
    return false;
  if (const auto *Constructor = dyn_cast<CXXConstructorDecl>(Method))
    return Constructor->isCopyOrMoveConstructor();
  return Method->isCopyAssignmentOperator() ||
         Method->isMoveAssignmentOperator();
}

void CFlowSolver::CImpl::call(CState &S, const FunctionDecl *Callee,
                              ECallForm Form,
                              llvm::ArrayRef<CValue> Arguments,
                              const CInstruction &Instruction,
                              const CValue *ResultObject) {
  const CCallContract Contract =
      Contracts.contractOf(Callee, Arguments.size(), Form);
  // The result, from the state before the call: what it can't be told of,
  // what it was given that it can refer to and the private places reached
  // from that, the exposed objects it can refer to (CONTRACTS.md §1.A).
  CValue Result;
  if (Contract.bResolved && Contract.Result == EResult::Argument &&
      Contract.ResultArgument < Arguments.size()) {
    Result = Arguments[Contract.ResultArgument];
    // `as_const`: a view that can't change what it shows.
    const QualType ResultType = Callee->getReturnType();
    if ((ResultType->isReferenceType() || ResultType->isAnyPointerType()) &&
        ResultType->getPointeeType().isConstQualified()) {
      CValue Const;
      Const.bStale = Result.bStale;
      for (const CTarget Target : Result.Targets)
        Const.add(Target.withMut(false));
      Result = std::move(Const);
    }
  } else if (Form != ECallForm::Destroy) {
    Result.add(unknownTarget(CurrentSite));
    for (unsigned iArgument = 0; iArgument < Arguments.size(); ++iArgument) {
      // By the parameter's type, or by the argument's own (a derived
      // object given as its base, S8b).
      bool bRefers =
          !Contract.bResolved || Contract.Arguments[iArgument].bResultMayRefer;
      for (const CTarget Target : Arguments[iArgument].Targets)
        if (!bRefers && Target.kind() == ETarget::Place &&
            !Places[Target.id()].Type.isNull())
          bRefers = Contracts.resultMayReferTo(Callee, Form,
                                               Places[Target.id()].Type);
      if (!bRefers)
        continue;
      Result.join(Arguments[iArgument]);
      Result.join(reach(S, Arguments[iArgument], nullptr));
    }
    for (const unsigned Exposed : S.Exposed)
      if (!Contract.bResolved ||
          Contracts.resultMayReferTo(Callee, Form, Places[Exposed].Type))
        Result.add(CTarget::make(ETarget::Place, Exposed, false));
    Result.bStale = false;
  }
  // What leaves: every argument, but one only read through a const view
  // that holds no view that can change a private object; of a destructor,
  // what the object holds.
  for (unsigned iArgument = 0; iArgument < Arguments.size(); ++iArgument) {
    const CValue &Argument = Arguments[iArgument];
    if (Form == ECallForm::Destroy && iArgument == 0) {
      for (const CTarget Target : Argument.Targets)
        if (Target.kind() == ETarget::Place && isPrivate(S, Target.id()))
          leave(S, contents(S, Target.id()));
      continue;
    }
    const ETransfer Transfer = Contract.bResolved
                                   ? Contract.Arguments[iArgument].Transfer
                                   : ETransfer::Escape;
    if (Transfer == ETransfer::Read) {
      bool bMutInside = false;
      reach(S, Argument, &bMutInside);
      if (bMutInside)
        leave(S, Argument, /*bConstView=*/true);
      continue;
    }
    leave(S, Argument);
  }
  if (ResultObject)
    store(S, *ResultObject, Result);
  else
    setRegister(S, Instruction.Result, std::move(Result));
}

void CFlowSolver::CImpl::end(CState &S, const CValue &Ended, bool bBegins) {
  // An object ends (or a catch parameter begins): a private place holds
  // `uninit` (or what can't be told) from then, strongly when it is one
  // place; a frame object that ends is no one's any more, private again;
  // memory isn't remembered.
  CValue Value;
  Value.add(bBegins ? unknownTarget(CurrentSite)
                    : CTarget::make(ETarget::Uninit, 0, false));
  unsigned nPlaces = 0;
  for (const CTarget Target : Ended.Targets)
    nPlaces += Target.kind() == ETarget::Place;
  for (const CTarget Target : Ended.Targets) {
    if (Target.kind() != ETarget::Place || !Places[Target.id()].bFrame)
      continue;
    const unsigned Id = Target.id();
    if (nPlaces == 1 && Places[Id].bConcrete) {
      if (Places[Id].Parent < 0) {
        S.Left.erase(Id);
        S.Exposed.erase(Id);
      }
      strongStore(S, Id, Value);
    } else
      weakStore(S, Id, Value);
  }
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
  // A pointer compared with null, the one refinement (CONTRACTS.md §1): on
  // the way it isn't null, not `null`; on the way it is, `null`; a way that
  // can't be taken isn't. What memory holds may be null whatever its
  // targets say (CONTRACTS.md §1.A).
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
        (Kind == ETarget::Place && !Places[Target.id()].bFrame &&
         !Places[Target.id()].Place.Path.empty() &&
         (Places[Target.id()].Place.Path.back().Kind == EStep::Deref ||
          Places[Target.id()].bEndsInAny));
    if (bNonNull && Kind != ETarget::Null)
      After.add(Target);
  }
  if (!bNonNull) {
    if (!bMayBeNull)
      return false;
    After.add(CTarget::make(ETarget::Null, 0, false));
  } else if (After.Targets.empty())
    return false;
  // The private place it was loaded from, when it still holds it.
  if (const auto Def = Definitions.find(Pointer); Def != Definitions.end()) {
    const CInstruction &Loaded =
        IR.Blocks[Def->second.first].Instructions[Def->second.second];
    if (Loaded.Op == EOp::Load) {
      const CValue From = valueOf(S, Loaded.Target);
      if (From.Targets.size() == 1 &&
          From.Targets[0].kind() == ETarget::Place &&
          isPrivate(S, From.Targets[0].id()) &&
          Places[From.Targets[0].id()].bConcrete) {
        CValue Held = lookup(S, From.Targets[0].id());
        Held.bStale = Before.bStale;
        if (Held == Before)
          strongStore(S, From.Targets[0].id(), After);
      }
    }
  }
  S.Registers[Pointer] = std::move(After);
  return true;
}

void CFlowSolver::CImpl::applyDefault(CState &S,
                                      const CInstruction &Instruction) {
  // The default's root applied at its use (SOLVER.md §6): its result, what
  // it stored in the use's objects, what it let leave, each with what its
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
      // As a call that can't be told, given the object.
      leave(S, Object);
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
        if (Step.Kind == EStep::Deref ||
            (Step.Kind == EStep::Any && Step.Index > 0)) {
          // What it held on the default's entry: what it holds here.
          for (const CTarget Each : load(S, Target.id()).Targets)
            if (Each.kind() != ETarget::Null)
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
    CValue Value = valueIn(Entry.Value);
    // A copy in the default: its subplaces' sources, as values.
    for (const unsigned Source : Entry.Sources)
      Value.join(valueIn(const_cast<CImpl &>(Default).sourced(Source)));
    Writes.push_back({placeOf(Place), std::move(Value), Entry.bWhole});
  }
  CValue Leaving;
  for (const unsigned Root : End.Left)
    if (Default.Places[Root].Place.Root != ERoot::Local)
      Leaving.join(placeOf(Root));
  CValue Exposing;
  for (const unsigned Root : End.Exposed)
    if (Default.Places[Root].Place.Root != ERoot::Local)
      Exposing.join(placeOf(Root));
  CValue Result = valueIn(Default.Returned);
  for (const CWrite &Write : Writes) {
    if (Write.bWhole)
      store(S, Write.Places, Write.Value);
    else {
      bool bMemory = false;
      for (const CTarget Target : Write.Places.Targets) {
        if (Target.kind() == ETarget::Place && isPrivate(S, Target.id()))
          weakStore(S, Target.id(), Write.Value);
        else if (Target.kind() == ETarget::Place ||
                 Target.kind() == ETarget::Unknown)
          bMemory = true;
      }
      if (bMemory)
        leave(S, Write.Value);
    }
  }
  leave(S, Leaving);
  leave(S, Exposing, /*bConstView=*/true);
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
        const unsigned Id = Target.id();
        const bool bPrivate = isPrivate(S, Id);
        const QualType Type = Places[Id].Type.isNull()
                                  ? QualType()
                                  : Places[Id].Type.getCanonicalType();
        CValue Held;
        // A whole private class or array: what is in it, and what can't be
        // told of its parts without entries.
        if (bPrivate && !Type.isNull() &&
            (Type->isRecordType() || Type->isArrayType())) {
          Held = contents(S, Id);
          Held.add(unknownTarget(CurrentSite));
        } else
          Held = load(S, Id);
        // A private place gives what was stored there, stale if it was
        // stored before a suspension; memory gives what its declaration
        // says, now.
        if (bPrivate)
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
    if (Given.Kind == EOperand::Object) {
      CValue Source;
      Source.add(placeTarget(Given.Id));
      if (copyObject(S, Destination, Source))
        break;
      CValue Value = isPrivate(S, Given.Id) ? contents(S, Given.Id)
                                            : memoryValue(Given.Id);
      store(S, Destination, Value);
      break;
    }
    store(S, Destination, valueOf(S, Given));
    break;
  }
  case EOp::Call: {
    llvm::SmallVector<CValue, 4> Arguments;
    for (const COperand &Operand : Instruction.Operands)
      Arguments.push_back(valueOf(S, Operand));
    const CValue ResultObject = valueOf(S, Instruction.Target);
    const CValue *Into = Instruction.Target ? &ResultObject : nullptr;
    if (static_cast<ECall>(Instruction.Kind) != ECall::Indirect) {
      const auto *Callee =
          dyn_cast_or_null<FunctionDecl>(Instruction.Declaration);
      // A memberwise assignment: the object gets the source's contents.
      if (isMemberwiseCopy(Callee) && Arguments.size() == 2 &&
          copyObject(S, Arguments[0], Arguments[1])) {
        if (Into)
          store(S, *Into, Arguments[0]);
        else
          setRegister(S, Instruction.Result, Arguments[0]);
        break;
      }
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
    // A trivial default constructor sets nothing; a memberwise copy or move
    // copies the contents.
    if (Constructor && Constructor->isTrivial() &&
        Constructor->isDefaultConstructor())
      break;
    if (isMemberwiseCopy(Constructor) && Arguments.size() == 1 &&
        copyObject(S, Made, Arguments[0]))
      break;
    call(S,
         Constructor ? Constructor
                     : dyn_cast_or_null<FunctionDecl>(Instruction.Declaration),
         ECallForm::Construct, Arguments, Instruction, &Made);
    break;
  }
  case EOp::Ends: {
    // The lifetimes of a set of objects end (LOWERING.md §5.11): each one's
    // destructor contract may have been applied, in any order, to what it
    // holds (where it holds only `uninit` it wasn't made on any way here:
    // nothing is destroyed or read); then every one is ended.
    llvm::SmallVector<CValue, 4> Objects;
    for (const CEnd &End : Instruction.Ends)
      Objects.push_back(valueOf(S, End.Object));
    for (unsigned iEnd = 0; iEnd < Instruction.Ends.size(); ++iEnd) {
      const CEnd &End = Instruction.Ends[iEnd];
      if (!End.Destructor)
        continue;
      bool bMade = false;
      for (const CTarget Target : Objects[iEnd].Targets) {
        if (Target.kind() != ETarget::Place || !isPrivate(S, Target.id())) {
          bMade = true;
          continue;
        }
        for (const CTarget Held : contents(S, Target.id()).Targets)
          bMade |= Held.kind() != ETarget::Uninit;
      }
      if (bMade)
        call(S, dyn_cast<FunctionDecl>(End.Destructor), ECallForm::Destroy,
             {Objects[iEnd]}, Instruction, nullptr);
    }
    for (const CValue &Object : Objects)
      end(S, Object, false);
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
    // A pointer made into a number lets its targets leave; one made from a
    // number can't be told.
    if (Kind == EPointer::ToInt)
      leave(S, Given);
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
      // Somewhere in the array the pointer is into, never the same
      // element: of an element, the element `*`; of anything else,
      // somewhere in or around the object, which then leaves (SOLVER.md §3).
      const unsigned Id = Target.id();
      const int Parent = Places[Id].Parent;
      if (Parent >= 0 && Places[Id].Place.Path.back().Kind == EStep::Element) {
        Result.add(placeTarget(stepPlace(Parent, {EStep::Element, nullptr, -1}))
                       .withMut(Target.mut()));
        continue;
      }
      if (isPrivate(S, Id))
        leavePlace(S, Id, true);
      Result.add(CTarget::make(ETarget::Place,
                               stepPlace(Id, {EStep::Any, nullptr, 1}),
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
    // A closure that leaves lets go what it captured: by reference the
    // places, by copy the values (CONTRACTS.md §1).
    if (static_cast<EClosure>(Instruction.Kind) == EClosure::Leaves)
      for (const CTarget Target : valueOf(S, Instruction.Target).Targets)
        if (Target.kind() == ETarget::Place && isPrivate(S, Target.id()))
          leave(S, contents(S, Target.id()));
    break;
  case EOp::Suspend:
    // Every value was made before the suspension; private places keep
    // their contents (nothing else can run on them).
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
        leave(S, Value);
    }
    break;
  case EOp::Decl:
    // A frame object begins: nothing refers to it yet.
    if (Instruction.Target.Kind == EOperand::Place &&
        Places[Instruction.Target.Id].bFrame &&
        Places[Instruction.Target.Id].Parent < 0) {
      S.Left.erase(Instruction.Target.Id);
      S.Exposed.erase(Instruction.Target.Id);
    }
    break;
  case EOp::Coret:
  case EOp::Throw:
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
  case EOp::Unknown: {
    // What isn't modelled: every operand leaves, the result can't be told.
    for (const COperand &Operand : Instruction.Operands)
      leave(S, valueOf(S, Operand));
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
  // Left on some path is left.
  for (const unsigned Root : From.Left)
    bChanged |= Into.Left.insert(Root).second;
  for (const unsigned Root : From.Exposed)
    if (!Into.Left.contains(Root))
      bChanged |= Into.Exposed.insert(Root).second;
  for (const unsigned Root : Into.Left)
    Into.Exposed.erase(Root);
  // An entry of only one side adds to what the other holds there.
  for (auto &[Place, Entry] : Into.Env)
    if (!From.Env.count(Place) && Entry.bWhole) {
      Entry.bWhole = false;
      bChanged = true;
    }
  for (const auto &[Place, Entry] : From.Env) {
    if (Into.Left.contains(Places[Place].Root))
      continue;
    auto [It, bNew] = Into.Env.try_emplace(Place);
    if (bNew) {
      It->second.Value = Entry.Value;
      It->second.Sources = Entry.Sources;
      It->second.bWhole = false;
      bChanged = true;
      continue;
    }
    if (It->second.bWhole && !Entry.bWhole) {
      It->second.bWhole = false;
      bChanged = true;
    }
    bChanged |= It->second.Value.join(Entry.Value);
    if (!Entry.Sources.empty()) {
      llvm::SmallVector<unsigned, 2> Merged;
      std::set_union(It->second.Sources.begin(), It->second.Sources.end(),
                     Entry.Sources.begin(), Entry.Sources.end(),
                     std::back_inserter(Merged));
      if (Merged.size() != It->second.Sources.size()) {
        It->second.Sources.assign(Merged.begin(), Merged.end());
        bChanged = true;
      }
    }
  }
  // What left is memory: its entries go.
  if (!Into.Left.empty())
    for (auto It = Into.Env.begin(); It != Into.Env.end();) {
      auto Current = It++;
      if (Into.Left.contains(Places[Current->first].Root))
        Into.Env.erase(Current);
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
  // The cap on what the joins made.
  if (bChanged) {
    llvm::SmallVector<unsigned, 8> Keys;
    for (const auto &[Place, Entry] : Into.Env)
      Keys.push_back(Place);
    for (const unsigned Place : Keys)
      if (const auto It = Into.Env.find(Place); It != Into.Env.end()) {
        CValue Value = It->second.Value;
        settle(Into, Value);
        if (const auto Again = Into.Env.find(Place); Again != Into.Env.end())
          Again->second.Value = std::move(Value);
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
  bDefault = IR.Kind == ERootKind::DefaultArgument ||
             IR.Kind == ERootKind::DefaultInitializer;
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
    // Each private place with an entry, by what it holds; of the
    // temporaries only those still alive.
    std::vector<std::pair<std::string, std::string>> Lines;
    for (const auto &[Place, Entry] : S.Env) {
      if (I.Places[Place].Place.Root == ERoot::Temporary && !bTemporaries)
        continue;
      const CValue Held = const_cast<CImpl &>(I).lookup(S, Place);
      Lines.push_back({placeText(Place), I.valueText(Held, SM)});
    }
    llvm::sort(Lines);
    for (const auto &[Place, Value] : Lines)
      Out << "  " << Place << " = " << Value << "\n";
    std::vector<std::string> Texts;
    for (const unsigned Place : S.Left)
      Texts.push_back(placeText(Place));
    llvm::sort(Texts);
    if (!Texts.empty()) {
      Out << "  left:";
      for (const std::string &Text : Texts)
        Out << " " << Text;
      Out << "\n";
    }
    Texts.clear();
    for (const unsigned Place : S.Exposed)
      Texts.push_back(placeText(Place));
    llvm::sort(Texts);
    if (!Texts.empty()) {
      Out << "  exposed:";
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
  }
}

} // namespace clang::tidy::malterlib::flow
