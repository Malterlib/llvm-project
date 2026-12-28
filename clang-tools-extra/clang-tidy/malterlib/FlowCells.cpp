//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "FlowCells.h"
#include "ActorAnnotations.h"
#include "CheckedAccess.h"
#include "CoroutineUtils.h"
#include "FlowLowering.h"
#include "FlowSolver.h"
#include "NamingUtils.h"
#include "TypeSummary.h"
#include "clang/AST/Attr.h"
#include "clang/AST/DeclCXX.h"
#include "clang/AST/DeclTemplate.h"
#include "clang/Basic/Builtins.h"
#include "clang/Basic/SourceManager.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/Support/MathExtras.h"
#include <climits>
#include <set>

namespace clang::tidy::malterlib::flow {

namespace {

/// Of each class of a translation unit, an answer of a question asked
/// recursively over its members: each class's once, so that a class whose
/// members repeat a class (a DAG) costs its size, never the tree's
/// (an object's class hierarchy took minutes). Kept for the
/// AST it is of (astIdentity), not by its context's address: the next
/// translation unit's context and classes can be at the addresses of this
/// one's.
class CClassMemo {
public:
  // Dropped with what the thread keeps of the AST (releaseAstFacts: clangd
  // after each build, the plugin before it generates code).
  CClassMemo() {
    addAstFactsRelease(
        +[](void *Kept) {
          auto *Memo = static_cast<CClassMemo *>(Kept);
          Memo->Of = 0;
          Memo->Answers.shrink_and_clear();
        },
        this);
  }
  int *find(const CXXRecordDecl *Class) {
    if (const uint64_t AST = astIdentity(Class->getASTContext()); Of != AST) {
      Answers.clear();
      Of = AST;
    }
    const auto It = Answers.find(Class);
    return It == Answers.end() ? nullptr : &It->second;
  }
  int &set(const CXXRecordDecl *Class, int Answer) {
    return Answers[Class] = Answer;
  }

private:
  uint64_t Of = 0;
  llvm::DenseMap<const CXXRecordDecl *, int> Answers;
};

} // namespace

void cellFields(const CXXRecordDecl *Class,
                llvm::SmallVectorImpl<const FieldDecl *> &Fields) {
  if (!Class || !Class->hasDefinition())
    return;
  Class = Class->getDefinition();
  for (const CXXBaseSpecifier &Base : Class->bases())
    if (!Base.isVirtual())
      cellFields(Base.getType()->getAsCXXRecordDecl(), Fields);
  for (const FieldDecl *Field : Class->fields())
    Fields.push_back(Field);
}

/// Every base class of \p Class at any depth, into \p Bases (with repeats).
static void allBases(const CXXRecordDecl *Class,
                     llvm::SmallVectorImpl<const CXXRecordDecl *> &Bases) {
  for (const CXXBaseSpecifier &Base : Class->bases())
    if (const auto *Of = Base.getType()->getAsCXXRecordDecl();
        Of && Of->hasDefinition()) {
      Bases.push_back(Of->getCanonicalDecl());
      allBases(Of->getDefinition(), Bases);
    }
}

bool isConstructedCellShape(QualType Type) {
  if (Type.isNull())
    return false;
  // (An array of a constant size of such objects: their element cells.)
  while (const auto *Array = dyn_cast<ConstantArrayType>(
             Type.getCanonicalType().getTypePtr()))
    Type = Array->getElementType();
  const auto *Class = Type.getCanonicalType()->getAsCXXRecordDecl();
  if (!Class || !Class->hasDefinition())
    return false;
  Class = Class->getDefinition();
  thread_local CClassMemo Memo;
  if (const int *Known = Memo.find(Class))
    return *Known;
  // A class can't hold itself by value: no cycle.
  return Memo.set(Class, [&] {
    if (Class->isUnion() || Class->getNumVBases())
      return false;
    llvm::SmallVector<const CXXRecordDecl *, 4> Bases;
    allBases(Class, Bases);
    llvm::SmallPtrSet<const CXXRecordDecl *, 4> Seen;
    for (const CXXRecordDecl *Base : Bases)
      if (!Seen.insert(Base).second ||
          !isConstructedCellShape(Class->getASTContext().getCanonicalTagType(
              Base->getDefinition())))
        return false;
    for (const FieldDecl *Field : Class->fields()) {
      if (Field->isAnonymousStructOrUnion())
        return false;
      QualType Member = Field->getType().getCanonicalType();
      while (const auto *Array = dyn_cast<ConstantArrayType>(Member))
        Member = Array->getElementType().getCanonicalType();
      if (Member->isArrayType())
        return false;
      if (Member->isReferenceType() || Member->isScalarType())
        continue;
      if (!isConstructedCellShape(Member))
        return false;
    }
    return true;
  }());
}

bool isSimpleAggregate(QualType Type) {
  if (Type.isNull())
    return false;
  const auto *Class = Type.getCanonicalType()->getAsCXXRecordDecl();
  if (!Class || !Class->hasDefinition())
    return false;
  Class = Class->getDefinition();
  thread_local CClassMemo Memo;
  if (const int *Known = Memo.find(Class))
    return *Known;
  // A class can't hold itself by value: no cycle.
  return Memo.set(Class, [&] {
    if (Class->isUnion() || Class->getNumBases() || Class->getNumVBases() ||
        !Class->isTriviallyCopyable() || Class->hasMutableFields())
      return false;
    for (const CXXConstructorDecl *Constructor : Class->ctors())
      if (Constructor->isUserProvided())
        return false;
    // A constructor or assignment template is user-provided too.
    for (const Decl *Each : Class->decls())
      if (const auto *Template = dyn_cast<FunctionTemplateDecl>(Each))
        if (const auto *Method =
                dyn_cast<CXXMethodDecl>(Template->getTemplatedDecl());
            Method && (isa<CXXConstructorDecl>(Method) ||
                       Method->getOverloadedOperator() == OO_Equal))
          return false;
    for (const CXXMethodDecl *Method : Class->methods())
      if ((Method->isCopyAssignmentOperator() ||
           Method->isMoveAssignmentOperator()) &&
          Method->isUserProvided())
        return false;
    if (const CXXDestructorDecl *Destructor = Class->getDestructor();
        Destructor && Destructor->isUserProvided())
      return false;
    for (const FieldDecl *Field : Class->fields()) {
      if (Field->isAnonymousStructOrUnion())
        return false;
      QualType Member = Field->getType().getCanonicalType();
      while (const auto *Array = dyn_cast<ConstantArrayType>(Member))
        Member = Array->getElementType().getCanonicalType();
      if (Member->isArrayType())
        return false;
      if (Member->isReferenceType() || Member->isScalarType())
        continue;
      if (!isSimpleAggregate(Member))
        return false;
    }
    return true;
  }());
}

/// The steps from an object of \p Type to its deepest cell: a member or an
/// element is one; a scalar has none below it.
static unsigned cellDepth(QualType Type) {
  const QualType Canonical = Type.getCanonicalType();
  if (Canonical->isReferenceType() || Canonical->isScalarType())
    return 0;
  if (const auto *Array = dyn_cast<ConstantArrayType>(Canonical.getTypePtr()))
    return 1 + cellDepth(Array->getElementType());
  const auto *Class = Canonical->getAsCXXRecordDecl();
  if (!Class || !Class->hasDefinition())
    return 0;
  Class = Class->getDefinition();
  thread_local CClassMemo Memo;
  if (const int *Known = Memo.find(Class))
    return *Known;
  unsigned Deepest = 0;
  llvm::SmallVector<const FieldDecl *, 8> Fields;
  cellFields(Class, Fields);
  for (const FieldDecl *Field : Fields)
    Deepest = std::max(Deepest, 1 + cellDepth(Field->getType()));
  return Memo.set(Class, Deepest);
}

/// The cells of an object of \p Type (CONTRACTS.md §1.C.1).
static unsigned cellCount(QualType Type) {
  // As the solver's leaves: a scalar or a reference's slot is one cell; an
  // array has its element's cells for each element below 8 and for the
  // any-element one; a class the sum of its members'. Saturates at INT_MAX
  // (the memo's type).
  const QualType Canonical = Type.getCanonicalType();
  if (Canonical->isReferenceType() || Canonical->isScalarType())
    return 1;
  if (const auto *Array = dyn_cast<ConstantArrayType>(Canonical.getTypePtr())) {
    const uint64_t nAll = Array->getSize().getLimitedValue();
    const uint64_t nElements = std::min<uint64_t>(nAll, 8) + (nAll > 8 ? 1 : 0);
    return static_cast<unsigned>(std::min<uint64_t>(
        nElements * cellCount(Array->getElementType()), INT_MAX));
  }
  const auto *Class = Canonical->getAsCXXRecordDecl();
  if (!Class || !Class->hasDefinition())
    return 1;
  Class = Class->getDefinition();
  thread_local CClassMemo Memo;
  if (const int *Known = Memo.find(Class))
    return static_cast<unsigned>(*Known);
  uint64_t nCells = 0;
  llvm::SmallVector<const FieldDecl *, 8> Fields;
  cellFields(Class, Fields);
  for (const FieldDecl *Field : Fields)
    nCells = std::min<uint64_t>(nCells + cellCount(Field->getType()), INT_MAX);
  return static_cast<unsigned>(Memo.set(Class, static_cast<int>(nCells)));
}

bool tooLargeForCells(QualType Type) {
  return !Type.isNull() &&
         (cellDepth(Type.getCanonicalType()) > CellDepthLimit ||
          cellCount(Type) > CellCountLimit);
}

/// Whether an object of \p Type holds a trusted handle at any depth (then
/// it is memory: a simple aggregate has no member of handle kind,
/// CONTRACTS.md §1.C.1).
static bool
holdsTrustedHandle(QualType Type, CTypeSummary *Types,
                   llvm::SmallPtrSetImpl<const CXXRecordDecl *> &Explored) {
  QualType Element = Type.getCanonicalType();
  while (const auto *Array = dyn_cast<ConstantArrayType>(Element.getTypePtr()))
    Element = Array->getElementType().getCanonicalType();
  const auto *Class = Element->getAsCXXRecordDecl();
  if (!Class || !Class->hasDefinition())
    return false;
  if (Types->isTrustedHandle(Element))
    return true;
  // Each class once: one explored holds none (a handle ends the walk), so a
  // class its members repeat (a DAG) costs its size, not the tree's.
  if (!Explored.insert(Class->getDefinition()).second)
    return false;
  llvm::SmallVector<const FieldDecl *, 8> Fields;
  cellFields(Class, Fields);
  for (const FieldDecl *Field : Fields)
    if (holdsTrustedHandle(Field->getType(), Types, Explored))
      return true;
  return false;
}
static bool holdsTrustedHandle(QualType Type, CTypeSummary *Types) {
  if (!Types)
    return false;
  llvm::SmallPtrSet<const CXXRecordDecl *, 8> Explored;
  return holdsTrustedHandle(Type, Types, Explored);
}

/// Whether \p Record itself is an actor handle.
static bool isHandleItself(const CXXRecordDecl *Record) {
  const auto *Specialization =
      dyn_cast_or_null<ClassTemplateSpecializationDecl>(Record);
  return Specialization && Specialization->getIdentifier() &&
         (Specialization->getName() == "TCActor" ||
          Specialization->getName() == "TCWeakActor" ||
          Specialization->getName() == "TCDistributedActor");
}

namespace {
struct CActorHandles {
  CClassQuestion Of;
};
} // namespace

/// Whether \p Record is an actor handle, or a class derived from one, or one
/// with a base that can't be told.
bool isActorHandle(const CXXRecordDecl *Record) {
  if (!Record || !Record->hasDefinition())
    return false;
  // (Of a template, a base that is the template itself isn't untold.)
  if (Record->isDependentContext())
    return isHandleItself(Record) ||
           !Record->forallBases(
               [](const CXXRecordDecl *Base) { return !isHandleItself(Base); });
  if (stackNearlyExhausted())
    return withStack([&] { return isActorHandle(Record); });
  return astCache<CActorHandles>(Record->getASTContext()).Of.ask(Record, [&] {
    return isHandleItself(Record) ||
           llvm::any_of(Record->bases(), [](const CXXBaseSpecifier &Each) {
             const CXXRecordDecl *Base = Each.getType()->getAsCXXRecordDecl();
             Base = Base ? Base->getDefinition() : nullptr;
             return !Base || Base->isDependentContext() || isActorHandle(Base);
           });
  });
}

std::optional<CBoundCall> boundCallOf(const CInstruction &Instruction) {
  if (Instruction.Op != EOp::Call)
    return std::nullopt;
  // What the lowering recorded of the call (the binder's own recognition,
  // by the handle the call is made on).
  if (Instruction.BoundTarget) {
    CBoundCall Bound;
    Bound.Target = Instruction.BoundTarget;
    Bound.FirstOperand = Instruction.BoundFirst;
    const auto *Callee = dyn_cast_or_null<NamedDecl>(Instruction.Declaration);
    Bound.bCopies = Callee && Callee->getIdentifier() &&
                    Callee->getName() == "f_BindByValue";
    return Bound;
  }
  const auto *Callee = dyn_cast_or_null<CXXMethodDecl>(Instruction.Declaration);
  // An actor handle by the object's type: the operator may be declared in a
  // base class of the handle.
  QualType Object = Instruction.ObjectType.isNull()
                        ? QualType()
                        : Instruction.ObjectType.getNonReferenceType();
  if (!Object.isNull() && Object->isPointerType())
    Object = Object->getPointeeType();
  const CXXRecordDecl *Handle =
      Object.isNull() ? nullptr : Object->getAsCXXRecordDecl();
  if (!Callee || Callee->isStatic() ||
      !(isActorHandle(Callee->getParent()) || isActorHandle(Handle)))
    return std::nullopt;
  CBoundCall Bound;
  if (Callee->getIdentifier() && (Callee->getName() == "f_Bind" ||
                                  Callee->getName() == "f_BindByValue")) {
    const TemplateArgumentList *Arguments =
        Callee->getTemplateSpecializationArgs();
    if (!Arguments || Arguments->size() < 1 ||
        Arguments->get(0).getKind() != TemplateArgument::Declaration)
      return std::nullopt;
    const auto *Target = dyn_cast<CXXMethodDecl>(Arguments->get(0).getAsDecl());
    if (!Target || Target->isStatic())
      return std::nullopt;
    Bound.Target = Target;
    Bound.FirstOperand = 1;
    Bound.bCopies = Callee->getName() == "f_BindByValue";
    return Bound;
  }
  const bool bCall =
      Callee->getOverloadedOperator() == OO_Call ||
      (Callee->getIdentifier() && Callee->getName() == "f_Call");
  if (!bCall || Instruction.Operands.size() < 2 ||
      Instruction.Operands[1].Kind != EOperand::Function)
    return std::nullopt;
  const auto *Target =
      dyn_cast_or_null<CXXMethodDecl>(Instruction.Operands[1].Function);
  if (!Target || Target->isStatic())
    return std::nullopt;
  Bound.Target = Target;
  Bound.FirstOperand = 2;
  return Bound;
}

bool boundArgumentRead(const CInstruction &Instruction, unsigned iOperand) {
  const std::optional<CBoundCall> Bound = boundCallOf(Instruction);
  if (!Bound || iOperand < Bound->FirstOperand)
    return false;
  const auto *Target = dyn_cast<CXXMethodDecl>(Bound->Target);
  const unsigned iParameter =
      iOperand - Bound->FirstOperand +
      (Target && Target->isExplicitObjectMemberFunction() ? 1 : 0);
  if (iParameter >= Bound->Target->getNumParams())
    return false;
  const QualType Type = Bound->Target->getParamDecl(iParameter)->getType();
  return !Type->isReferenceType() ||
         Type.getNonReferenceType().isConstQualified();
}

bool isTrustedHandleType(QualType Type, CTypeSummary *Types) {
  return Types && !Type.isNull() &&
         Type.getCanonicalType()->getAsCXXRecordDecl() &&
         Types->is(Type.getCanonicalType(), KindHandle) &&
         Types->isTrustedHandle(Type.getCanonicalType());
}

ECellKind cellKindOf(QualType Type, CTypeSummary *Types, bool *bTooDeep,
                     bool *bTooLarge) {
  if (bTooDeep)
    *bTooDeep = false;
  if (bTooLarge)
    *bTooLarge = false;
  // More cells than the cap: memory, as an object nested deeper than K (the
  // cells of one object are a product over its array levels).
  auto Sized = [&](ECellKind Kind) {
    if (cellCount(Type) <= CellCountLimit)
      return Kind;
    if (bTooLarge)
      *bTooLarge = true;
    return ECellKind::None;
  };
  if (Type.isNull())
    return ECellKind::None;
  // A reference's slot holds an address.
  if (Type->isReferenceType())
    return ECellKind::Scalar;
  const QualType Canonical = Type.getCanonicalType();
  // (An atomic pointer is a pointer slot.)
  if (Canonical->isScalarType() || !atomicPointerType(Canonical).isNull())
    return ECellKind::Scalar;
  if (Canonical->isArrayType()) {
    QualType Element = Canonical;
    while (const auto *Array = dyn_cast<ConstantArrayType>(Element))
      Element = Array->getElementType().getCanonicalType();
    if (Element->isArrayType())
      return ECellKind::None;
    if (!Element->isScalarType() &&
        !(isSimpleAggregate(Element) && !holdsTrustedHandle(Element, Types)))
      return ECellKind::None;
    // Nested deeper than K: memory, so that no place has two names.
    if (cellDepth(Canonical) > CellDepthLimit) {
      if (bTooDeep)
        *bTooDeep = true;
      return ECellKind::None;
    }
    return Sized(ECellKind::Array);
  }
  const auto *Class = Canonical->getAsCXXRecordDecl();
  if (!Class || !Class->hasDefinition())
    return ECellKind::None;
  // A trusted handle: one cell (§1.C.6). No other class with `operator*`
  // or `operator->` has a handle cell: it is a simple aggregate if it
  // qualifies, else memory (§1.C.1).
  if (isTrustedHandleType(Canonical, Types))
    return ECellKind::Handle;
  if (!isSimpleAggregate(Canonical) || holdsTrustedHandle(Canonical, Types))
    return ECellKind::None;
  if (cellDepth(Canonical) > CellDepthLimit) {
    if (bTooDeep)
      *bTooDeep = true;
    return ECellKind::None;
  }
  return Sized(ECellKind::Aggregate);
}

// THE DECLARED NAMES of the flow core, by qualified name through
// hasQualifiedName (no other match by name): each list becomes an annotation
// in stage 2 (SOLVER.md §9).

/// The members of trusted handles that step within the same owner, as `++`
/// does (§1.C.6): the container iterators' `f_Next` and `f_Prev`.
static const char *const StepsWithinOwner[] = {
    "NMib::NContainer::NPrivate::TCMapIterator::f_Next",
    "NMib::NContainer::NPrivate::TCMapIterator::f_Prev",
    "NMib::NContainer::TCMap::CIterator::f_Next",
    "NMib::NContainer::TCMap::CIterator::f_Prev",
    "NMib::NContainer::TCLinkedList::CIterator::f_Next",
    "NMib::NContainer::TCLinkedList::CIterator::f_Prev",
    "NMib::NContainer::TCLinkedList::CIteratorConst::f_Next",
    "NMib::NContainer::TCLinkedList::CIteratorConst::f_Prev"};

/// The functions declared to return twice by name, besides the attribute
/// and the builtins (C4).
static const char *const ReturnsTwice[] = {
    "setjmp", "sigsetjmp",  "_setjmp", "__sigsetjmp",
    "vfork",  "getcontext", "savectx"};

/// The destructive iterators, which own and clear their owner (§1.C.6):
/// the class, the enumeration of its flags and the flag.
static const char *const DestructiveIterator[] = {
    "NMib::NContainer::NPrivate::TCMapIterator"};
static const char *const DestructiveFlags[] = {
    "NMib::NContainer::EMapIteratorFlags"};

bool isDestructiveIterator(const CXXRecordDecl *Class) {
  const auto *Specialization =
      dyn_cast_or_null<ClassTemplateSpecializationDecl>(Class);
  if (!Specialization || !hasQualifiedName(Specialization, DestructiveIterator))
    return false;
  for (const TemplateArgument &Argument :
       Specialization->getTemplateArgs().asArray()) {
    if (Argument.getKind() != TemplateArgument::Integral)
      continue;
    const auto *Enum = Argument.getIntegralType()->getAsEnumDecl();
    if (!Enum || !hasQualifiedName(Enum, DestructiveFlags))
      continue;
    for (const EnumConstantDecl *Constant : Enum->enumerators())
      if (Constant->getIdentifier() &&
          Constant->getName() == "EMapIteratorFlags_Destructive" &&
          haveBitInCommon(Argument.getAsIntegral(), Constant->getInitVal()))
        return true;
  }
  return false;
}

bool isTrustedOperation(const FunctionDecl *Function, CTypeSummary *Types) {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Function);
  if (!Method || !Types)
    return false;
  const QualType Class =
      Method->getASTContext().getCanonicalTagType(Method->getParent());
  if (!Types->is(Class, KindHandle) || !Types->isTrustedHandle(Class))
    return false;
  if (isa<CXXDestructorDecl, CXXConversionDecl>(Method))
    return true;
  if (const auto *Constructor = dyn_cast<CXXConstructorDecl>(Method))
    return Constructor->isCopyOrMoveConstructor();
  if (Method->isCopyAssignmentOperator() || Method->isMoveAssignmentOperator())
    return true;
  switch (Method->getOverloadedOperator()) {
  case OO_PlusPlus:
  case OO_MinusMinus:
  case OO_PlusEqual:
  case OO_MinusEqual:
    return true;
  default:
    break;
  }
  if (hasQualifiedName(Method, StepsWithinOwner))
    return true;
  return Method->isConst();
}

bool hasQualifiedName(const NamedDecl *Declared,
                      llvm::ArrayRef<const char *> Names) {
  if (!Declared || !Declared->getIdentifier())
    return false;
  llvm::SmallVector<llvm::StringRef, 4> Parts{Declared->getName()};
  for (const DeclContext *Context = Declared->getDeclContext(); Context;
       Context = Context->getParent()) {
    if (const auto *Namespace = dyn_cast<NamespaceDecl>(Context)) {
      if (Namespace->isInline() || Namespace->isAnonymousNamespace())
        continue;
      Parts.push_back(Namespace->getName());
    } else if (const auto *Class = dyn_cast<RecordDecl>(Context)) {
      if (!Class->getIdentifier())
        return false;
      Parts.push_back(Class->getName());
    } else if (!isa<TranslationUnitDecl, LinkageSpecDecl, ExternCContextDecl>(
                   Context))
      return false;
  }
  std::string Qualified;
  for (auto It = Parts.rbegin(); It != Parts.rend(); ++It) {
    if (!Qualified.empty())
      Qualified += "::";
    Qualified += *It;
  }
  return llvm::is_contained(Names, llvm::StringRef(Qualified));
}

bool returnsTwice(const FunctionDecl *Function) {
  if (!Function)
    return false;
  if (Function->hasAttr<ReturnsTwiceAttr>())
    return true;
  if (Function->getBuiltinID() &&
      Function->getASTContext().BuiltinInfo.isReturnsTwice(
          Function->getBuiltinID()))
    return true;
  return hasQualifiedName(Function, ReturnsTwice);
}

int CCellPlan::objectOf(const CPlace &Place) const {
  if (Place.Root != ERoot::Local && Place.Root != ERoot::Temporary)
    return -1;
  const auto It = ByRoot.find(
      {static_cast<uint8_t>(Place.Root), Place.anchorKey(), Place.Context});
  return It == ByRoot.end() ? -1 : static_cast<int>(It->second);
}

namespace {

/// The pass over one root (CONTRACTS.md §1.C.2).
class CCellPass {
public:
  CCellPass(const CFunctionIR &IR, ASTContext &Context,
            const CContractResolver &Contracts, CTypeSummary *Types)
      : IR(IR), Context(Context), Contracts(Contracts), Types(Types) {}

  CCellPlan run();
  /// Of planCells: whether a closure's roots only read a variable it
  /// captures by reference (null: not asked).
  std::function<bool(const CXXRecordDecl *, const VarDecl *)> ClosureReads;
  /// Of planCells: the bindings that take nothing (null: none).
  std::function<bool(const CInstruction &)> Held;
  /// Of row 3: a binding ClosureReads says only reads.
  bool capturedRead(const CInstruction &Made) const;

private:
  /// Whether \p Register is used only as an argument of an actor call that
  /// its target reads (boundArgumentRead).
  bool onlyBoundArgument(unsigned Register);
  /// The registers used otherwise, once asked.
  std::optional<llvm::DenseSet<unsigned>> OtherwiseUsed;
  /// Whether \p Into is the object \p Key names or an element of it (an
  /// array of objects).
  static bool wholeOrElement(
      const CPlace &Into,
      const std::tuple<uint8_t, const void *, unsigned> &Key) {
    return llvm::all_of(Into.Path,
                        [](const CStep &Step) {
                          return Step.Kind == EStep::Element;
                        }) &&
           std::make_tuple(static_cast<uint8_t>(Into.Root), Into.anchorKey(),
                           Into.Context) == Key;
  }
  const CFunctionIR &IR;
  ASTContext &Context;
  const CContractResolver &Contracts;
  CTypeSummary *Types;
  CCellPlan Plan;
  /// Of each register, the objects it mentions (M(o), §1.C.2).
  std::vector<llvm::SmallVector<unsigned, 1>> Mentions;

  void objects();
  /// The objects \p Operand mentions.
  llvm::SmallVector<unsigned, 1> mentioned(const COperand &Operand) const;
  bool addMentions(unsigned Register, llvm::ArrayRef<unsigned> Objects);
  void propagate();
  void take(unsigned Object, llvm::StringRef Row, unsigned Block,
            unsigned Index);
  bool constDeclared(unsigned Object) const;
  void takeAll(const COperand &Operand, llvm::StringRef Row, unsigned Block,
               unsigned Index);
  void classify(unsigned Block, unsigned Index);
  /// Row 28 (CONTRACTS.md §2.5.0 after the fifth audit, U1): a cell-kind
  /// object written in one operand of an evaluation whose operands the
  /// language doesn't sequence and read or written in another operand of it
  /// (the lowering's marks, CInstruction::Unsequenced) is taken: the order
  /// the lowering picked for them is one of several. What ends when one of
  /// them throws (`unwound`) isn't read by it.
  void unsequenced();
  bool trustedHandle(unsigned Object) const;
  /// Whether \p Function belongs to \p Object's class.
  bool ofClass(const FunctionDecl *Function, unsigned Object) const;
  /// Row 8 (d): whether an instruction reachable from the instruction at
  /// \p Block, \p Index on any way mentions \p Object, the entries of `ends`
  /// and `unwound` aside.
  bool mentionedAfter(unsigned Block, unsigned Index, unsigned Object) const;
  /// Of a call or construction initializing \p Object: whether it doesn't
  /// take it (C2).
  bool initializesWithoutTaking(unsigned Object,
                                const FunctionDecl *Callee) const;
  /// Row 8 (f) and row 9: whether operand \p iOperand of the call or
  /// construct \p Made, by \p Callee made as \p Form, gives \p Object without
  /// taking it: the local lent for the call alone (CInstruction::LentOperands),
  /// read by the contract, and a result that can't refer to it.
  bool lentForTheCall(const CInstruction &Made, unsigned iOperand,
                      unsigned Object, const FunctionDecl *Callee,
                      ECallForm Form) const;
  /// Whether the whole pointer local \p Object is given by its address to a
  /// parameter declared `DMibAdvancesWithin` of the direct call \p Made, whose
  /// result can't refer to it: what the callee leaves in it is a part of what
  /// it held, so it keeps its designations and stays EXACT.
  bool advancedByTheCall(const CInstruction &Made, unsigned iOperand,
                         unsigned Object, const FunctionDecl *Callee) const;
};

} // namespace

bool lentForTheCall(const CInstruction &Made, unsigned iOperand, unsigned Place,
                    QualType Type, const FunctionDecl *Callee, ECallForm Form,
                    bool bDeclaredSlots, bool bResultUnused,
                    const CFunctionIR &IR, const CContractResolver &Contracts,
                    ASTContext &Context, CTypeSummary *Types) {
  // The lowering decided the condition (LentOperands, by keptBeyondCall): a
  // const view of the whole local, bound to a reference parameter that isn't
  // declared to keep it or to take its const away, of a callee with no body
  // here. The callee can't change the local through it, and keeps nothing
  // the caller can't see. What remains is the pass's own invariant (no
  // value has an EXACT cell as a target): the callee's contract reads the
  // argument (a const view of nothing `mutable`), and the result, of the
  // call or the object constructed, can't refer to it, by the solver's own
  // rule.
  if (!Callee || iOperand >= DiscardedResultBit || Place >= IR.Places.size() ||
      Made.Operands[iOperand].Kind != EOperand::Address ||
      Made.Operands[iOperand].Id != Place)
    return false;
  const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
  const unsigned Offset = Form == ECallForm::Call && Method &&
                                  Method->isImplicitObjectMemberFunction()
                              ? 1
                              : 0;
  // (Slots declared alike at the parameter: what the callee puts into them is
  // verified in its own body, whether it is seen here or not.)
  if (bDeclaredSlots
          ? ((Made.CastsAwayOperands >> iOperand) & 1) || iOperand < Offset ||
                keepsArgument(Callee, iOperand - Offset)
          : !((Made.LentOperands >> iOperand) & 1))
    return false;
  const CCallContract Contract =
      Contracts.contractOf(Callee, Made.Operands.size(), Form);
  if (iOperand >= Contract.Arguments.size() ||
      (!bDeclaredSlots &&
       Contract.Arguments[iOperand].Transfer != ETransfer::Read))
    return false;
  QualType ResultType = Callee->getReturnType();
  if (Form == ECallForm::Construct) {
    // The object constructed: a local, whose type the solver takes as the
    // result's (anything else isn't lent).
    const COperand &Target = Made.Target;
    const auto *Constructed =
        (Target.Kind == EOperand::Address || Target.Kind == EOperand::Place) &&
                Target.Id < IR.Places.size() &&
                IR.Places[Target.Id].Root == ERoot::Local
            ? dyn_cast_or_null<ValueDecl>(declarationNamed(IR.Places[Target.Id]))
            : nullptr;
    if (Constructed)
      ResultType = Constructed->getType();
    else if (!bDeclaredSlots)
      return false;
    // (Of an array of slots declared alike: an object whose every pointer is
    // declared to point to what is static can't hold where the array is.)
    if (bDeclaredSlots)
      return Types && Method &&
             !Types->canRefer(
                 Context.getCanonicalTagType(Method->getParent()));
  }
  if (bResultUnused &&
      (ResultType->isPointerType() || ResultType->isReferenceType()))
    return true;
  return !resultMayReferToOperand(Contracts, Contract, Callee, Form,
                                  ResultType, iOperand, {Type}, Context, Types);
}

namespace {

bool CCellPass::advancedByTheCall(const CInstruction &Made, unsigned iOperand,
                                  unsigned Object,
                                  const FunctionDecl *Callee) const {
  const unsigned Place = Plan.Objects[Object].Place;
  if (!Callee || iOperand >= DiscardedResultBit || Place >= IR.Places.size() ||
      Made.Operands[iOperand].Kind != EOperand::Address ||
      Made.Operands[iOperand].Id != Place ||
      Plan.Objects[Object].Type.isNull() ||
      !Plan.Objects[Object].Type->isPointerType())
    return false;
  const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
  const unsigned Offset =
      Method && Method->isImplicitObjectMemberFunction() ? 1 : 0;
  if (iOperand < Offset || !advancesWithinParameter(Callee, iOperand - Offset))
    return false;
  // A number (an integer, a bool, an enumeration, a floating point value)
  // is no view of the local's address: it designates nothing given to the
  // call (a result designates its arguments only by declaration; the part and
  // advance verifications follow no cast through an integer).
  if (Callee->getReturnType().getCanonicalType()->isArithmeticType() ||
      Callee->getReturnType().getCanonicalType()->isEnumeralType())
    return true;
  const CCallContract Contract =
      Contracts.contractOf(Callee, Made.Operands.size(), ECallForm::Call);
  return !resultMayReferToOperand(Contracts, Contract, Callee, ECallForm::Call,
                                  Callee->getReturnType(), iOperand,
                                  {Plan.Objects[Object].Type}, Context, Types);
}

bool CCellPass::lentForTheCall(const CInstruction &Made, unsigned iOperand,
                               unsigned Object, const FunctionDecl *Callee,
                               ECallForm Form) const {
  return flow::lentForTheCall(Made, iOperand, Plan.Objects[Object].Place,
                              Plan.Objects[Object].Type, Callee, Form,
                              /*bDeclaredSlots=*/false,
                              /*bResultUnused=*/false, IR, Contracts, Context,
                              Types);
}

void CCellPass::objects() {
  // Every frame object of a cell kind: a local, a by-value parameter, a
  // frame copy, a temporary, a decomposition, a spliced lambda's parameter
  // or local, a by-value catch parameter, an in-place closure.
  std::map<std::tuple<uint8_t, const void *, unsigned>, unsigned> Whole;
  for (unsigned Id = 0; Id < IR.Places.size(); ++Id)
    if (IR.Places[Id].Path.empty())
      Whole.try_emplace({static_cast<uint8_t>(IR.Places[Id].Root),
                         IR.Places[Id].anchorKey(), IR.Places[Id].Context},
                        Id);
  // Of the places the instructions name (a folded reference's slot is a
  // place no instruction names any more).
  llvm::DenseSet<unsigned> Named;
  auto Name = [&](const COperand &Operand) {
    if (Operand.Kind == EOperand::Place || Operand.Kind == EOperand::Address ||
        Operand.Kind == EOperand::Object)
      Named.insert(Operand.Id);
  };
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Made : Block.Instructions) {
      Name(Made.Target);
      Name(Made.Callee);
      for (const COperand &Operand : Made.Operands)
        Name(Operand);
      for (const CEnd &End : Made.Ends)
        Name(End.Object);
    }
  std::set<std::tuple<uint8_t, const void *, unsigned>> Deep, Large;
  for (unsigned Id = 0; Id < IR.Places.size(); ++Id) {
    if (!Named.contains(Id))
      continue;
    const CPlace &Place = IR.Places[Id];
    if (Place.Root != ERoot::Local && Place.Root != ERoot::Temporary)
      continue;
    const auto Key = std::make_tuple(static_cast<uint8_t>(Place.Root),
                                     Place.anchorKey(), Place.Context);
    if (Plan.ByRoot.count(Key))
      continue;
    QualType Type;
    bool bParameter = false;
    if (Place.Root == ERoot::Local) {
      const auto *Declared =
          dyn_cast_or_null<ValueDecl>(Place.anchorDecl());
      if (!Declared)
        continue;
      Type = Declared->getType();
      if (const auto *Parameter = dyn_cast<ParmVarDecl>(Declared))
        bParameter = IR.hasParameter(Parameter);
    } else
      Type = Place.Type;
    bool bTooDeep = false;
    bool bTooLarge = false;
    ECellKind Kind = cellKindOf(Type, Types, &bTooDeep, &bTooLarge);
    // (With the phase rows' lists: a frame object a
    // constructor with a body in the unit runs on is one: OPEN, so that what
    // the constructor stored into it, its summary applied at the
    // construction, is remembered as any member function's stores are;
    // whatever its class's operations and bases (isConstructedCellShape).)
    // (D2: also a closure made here and called where it is held, so that a
    // call of it translates its body's summary through what it captured.)
    bool bMadeByBody = false;
    bool bCalledClosure = false;
    if (bTooDeep && Deep.insert(Key).second)
      ++Plan.DeepObjects;
    if (Kind != ECellKind::None || (bTooLarge && Large.insert(Key).second)) {
      // The debug counts of cells per object (DebugLowering `solve`).
      const unsigned nCells =
          Kind == ECellKind::Scalar || Kind == ECellKind::Handle
              ? 1
              : cellCount(Type);
      Plan.LargeObjects += bTooLarge;
      ++Plan.CellsUpTo[llvm::PowerOf2Ceil(nCells)];
      if (nCells > Plan.MaxObjectCells) {
        Plan.MaxObjectCells = nCells;
        Plan.MaxObjectCellsAt =
            Place.Root == ERoot::Local
                ? Place.anchorDecl()->getLocation()
                : SourceLocation();
      }
    }
    if (Kind == ECellKind::None)
      continue;
    CCellObject Object;
    Object.Kind = Kind;
    Object.Type = Type;
    Object.bParameter = bParameter;
    if (bMadeByBody) {
      Object.bTaken = true;
      Object.Row = "made by a constructor with a body";
    } else if (bCalledClosure) {
      Object.bTaken = true;
      Object.Row = "a closure called where it is held";
    }
    const auto Found = Whole.find(Key);
    Object.Place = Found == Whole.end() ? ~0u : Found->second;
    Plan.ByRoot[Key] = Plan.Objects.size();
    Plan.Objects.push_back(std::move(Object));
  }
}

llvm::SmallVector<unsigned, 1>
CCellPass::mentioned(const COperand &Operand) const {
  switch (Operand.Kind) {
  case EOperand::Place:
  case EOperand::Address:
  case EOperand::Object:
    if (Operand.Id < IR.Places.size())
      if (const int Object = Plan.objectOf(IR.Places[Operand.Id]); Object >= 0)
        return {static_cast<unsigned>(Object)};
    return {};
  case EOperand::Register:
    if (Operand.Id < Mentions.size())
      return Mentions[Operand.Id];
    return {};
  case EOperand::None:
  case EOperand::Null:
  case EOperand::Number:
  case EOperand::Function:
  case EOperand::Unknown:
    return {};
  }
  return {};
}

bool CCellPass::addMentions(unsigned Register,
                            llvm::ArrayRef<unsigned> Objects) {
  if (!Register || Objects.empty())
    return false;
  if (Register >= Mentions.size())
    Mentions.resize(Register + 1);
  bool bChanged = false;
  for (const unsigned Object : Objects)
    if (!llvm::is_contained(Mentions[Register], Object)) {
      Mentions[Register].push_back(Object);
      bChanged = true;
    }
  return bChanged;
}

bool CCellPass::trustedHandle(unsigned Object) const {
  return Plan.Objects[Object].Kind == ECellKind::Handle && Types &&
         Types->isTrustedHandle(
             Plan.Objects[Object].Type.getNonReferenceType());
}

bool CCellPass::ofClass(const FunctionDecl *Function, unsigned Object) const {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Function);
  const auto *Class =
      Plan.Objects[Object].Type.getNonReferenceType()->getAsCXXRecordDecl();
  return Method && Class &&
         Method->getParent()->getCanonicalDecl() == Class->getCanonicalDecl();
}

/// Whether \p Type's class, or the class of a member at any depth (arrays
/// included), has a default member initializer, a user-provided constructor
/// or a constructor template: code of its own that runs with `this` equal to
/// the object wherever one is made (C3).
static bool runsCodeOfItsOwn(QualType Type) {
  if (Type.isNull())
    return false;
  QualType Element = Type.getNonReferenceType().getCanonicalType();
  while (const ArrayType *Array = Element->getAsArrayTypeUnsafe())
    Element = Array->getElementType().getCanonicalType();
  const auto *Class = Element->getAsCXXRecordDecl();
  if (!Class || !Class->hasDefinition())
    return false;
  Class = Class->getDefinition();
  thread_local CClassMemo Memo;
  if (const int *Known = Memo.find(Class))
    return *Known;
  return Memo.set(Class, [&] {
    for (const CXXConstructorDecl *Constructor : Class->ctors())
      if (Constructor->isUserProvided())
        return true;
    for (const Decl *Each : Class->decls())
      if (const auto *Template = dyn_cast<FunctionTemplateDecl>(Each);
          Template && isa<CXXConstructorDecl>(Template->getTemplatedDecl()))
        return true;
    for (const CXXBaseSpecifier &Base : Class->bases())
      if (runsCodeOfItsOwn(Base.getType()))
        return true;
    // A reference member's class runs its code on what it refers to, not
    // on this object.
    for (const FieldDecl *Field : Class->fields())
      if (Field->hasInClassInitializer() ||
          (!Field->getType()->isReferenceType() &&
           runsCodeOfItsOwn(Field->getType())))
        return true;
    return false;
  }());
}

bool CCellPass::initializesWithoutTaking(unsigned Object,
                                         const FunctionDecl *Callee) const {
  // (a) a trivial constructor or callee; (b) a trusted handle's own
  // constructor, or the owner's accessor the type summary lists as giving
  // its iterator (`begin`, `end`, `f_GetIterator…`), never any member.
  if (Callee && Callee->isTrivial())
    return true;
  if (trustedHandle(Object) && Callee) {
    if (isa<CXXConstructorDecl>(Callee) && ofClass(Callee, Object))
      return true;
    if (Types && Types->givesTrustedHandle(dyn_cast<CXXMethodDecl>(Callee)))
      return true;
  }
  return false;
}

bool CCellPass::mentionedAfter(unsigned Block, unsigned Index,
                               unsigned Object) const {
  auto Names = [&](const COperand &Operand) {
    return llvm::is_contained(mentioned(Operand), Object);
  };
  auto Mentions = [&](const CInstruction &Made) {
    if (Made.Op == EOp::Ends || Made.Op == EOp::Unwound)
      return false;
    return Names(Made.Target) || Names(Made.Callee) ||
           llvm::any_of(Made.Operands, Names);
  };
  const auto &After = IR.Blocks[Block].Instructions;
  for (unsigned iMade = Index + 1; iMade < After.size(); ++iMade)
    if (Mentions(After[iMade]))
      return true;
  // Every block reachable on any way, normal or exceptional (its own block
  // again through a loop).
  std::vector<bool> Seen(IR.Blocks.size());
  llvm::SmallVector<unsigned, 16> Work;
  for (const CEdge &Edge : IR.Blocks[Block].Successors)
    Work.push_back(Edge.Block);
  while (!Work.empty()) {
    const unsigned At = Work.pop_back_val();
    if (Seen[At])
      continue;
    Seen[At] = true;
    if (llvm::any_of(IR.Blocks[At].Instructions, Mentions))
      return true;
    for (const CEdge &Edge : IR.Blocks[At].Successors)
      Work.push_back(Edge.Block);
  }
  return false;
}

void CCellPass::propagate() {
  // M(o): the place registers made from what mentions o.
  for (bool bChanged = true; bChanged;) {
    bChanged = false;
    for (const CBlock &Block : IR.Blocks)
      for (const CInstruction &Made_ : Block.Instructions) {
        const CInstruction &Made = Made_;
        if (!Made.Result)
          continue;
        switch (Made.Op) {
        case EOp::Field:
        case EOp::Base:
        case EOp::Element:
        // A `deref` of a register that mentions o: the register can hold
        // o's address (a conditional move of `&P`, a recognised move), and
        // its `deref` is o's place (decided while building, SOLVER.md §9).
        case EOp::Deref:
          bChanged |= addMentions(Made.Result, mentioned(Made.Target));
          break;
        case EOp::Move:
          for (const COperand &Operand : Made.Operands)
            bChanged |= addMentions(Made.Result, mentioned(Operand));
          break;
        case EOp::Call: {
          const auto *Callee = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
          if (callNotNamed(static_cast<ECall>(Made.Kind)) || !Callee)
            break;
          // A recognised move or forward gives its argument.
          const CCallContract Contract = Contracts.contractOf(
              Callee, Made.Operands.size(), ECallForm::Call);
          if (Contract.bResolved && Contract.Result == EResult::Argument &&
              Contract.ResultArgument < Made.Operands.size())
            bChanged |= addMentions(
                Made.Result, mentioned(Made.Operands[Contract.ResultArgument]));
          // A trivial copy or move assignment gives its object (decided
          // while building, SOLVER.md §9: row 8 (c) exempts the object, so
          // the reference it returns must be judged by its uses).
          if (const auto *Assignment = dyn_cast<CXXMethodDecl>(Callee);
              Assignment && Assignment->isTrivial() &&
              (Assignment->isCopyAssignmentOperator() ||
               Assignment->isMoveAssignmentOperator()) &&
              !Made.Operands.empty())
            bChanged |= addMentions(Made.Result, mentioned(Made.Operands[0]));
          // A trusted operation whose result is a reference or pointer to
          // the handle's own class gives the handle.
          if (isTrustedOperation(Callee, Types) && !Made.Operands.empty()) {
            const QualType Result = Callee->getReturnType();
            const auto *Method = cast<CXXMethodDecl>(Callee);
            if ((Result->isReferenceType() || Result->isPointerType()) &&
                Result->getPointeeType()->getAsCXXRecordDecl() &&
                Result->getPointeeType()
                        ->getAsCXXRecordDecl()
                        ->getCanonicalDecl() ==
                    Method->getParent()->getCanonicalDecl())
              bChanged |= addMentions(Made.Result, mentioned(Made.Operands[0]));
          }
          break;
        }
        case EOp::Default: {
          // A default's result may be a temporary it made at this use (a
          // reference parameter's): every temporary of the use's context.
          llvm::SmallVector<unsigned, 1> Made;
          for (unsigned Object = 0; Object < Plan.Objects.size(); ++Object)
            if (Plan.Objects[Object].Place != ~0u) {
              const CPlace &Place = IR.Places[Plan.Objects[Object].Place];
              if (Place.Root == ERoot::Temporary &&
                  Place.Context == Made_.Context)
                Made.push_back(Object);
            }
          bChanged |= addMentions(Made_.Result, Made);
          break;
        }
        case EOp::Addr:
        case EOp::Load:
        case EOp::Store:
        case EOp::Construct:
        case EOp::Pointer:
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
        case EOp::Point:
        case EOp::Unknown:
          break;
        }
      }
  }
}

bool CCellPass::constDeclared(unsigned Object) const {
  // CONTRACTS.md §1.C.2: an object declared `const` can't be changed by
  // what it is given to (a change would be undefined): always EXACT.
  const unsigned Place = Plan.Objects[Object].Place;
  if (Place >= IR.Places.size() || IR.Places[Place].Root != ERoot::Local)
    return false;
  const auto *Variable =
      dyn_cast_or_null<VarDecl>(IR.Places[Place].anchorDecl());
  return Variable && !Variable->getType()->isReferenceType() &&
         Variable->getType().isConstQualified();
}

void CCellPass::take(unsigned Object, llvm::StringRef Row, unsigned Block,
                     unsigned Index) {
  if (constDeclared(Object))
    return;
  CCellObject &Taken = Plan.Objects[Object];
  if (Taken.bTaken) {
    Taken.bAlsoByInstruction = true;
    return;
  }
  Taken.bTaken = true;
  Taken.Row = Row.str();
  Taken.Block = Block;
  Taken.Index = Index;
  Taken.bAtInstruction = true;
}

void CCellPass::takeAll(const COperand &Operand, llvm::StringRef Row,
                        unsigned Block, unsigned Index) {
  for (const unsigned Object : mentioned(Operand))
    take(Object, Row, Block, Index);
}

bool CCellPass::onlyBoundArgument(unsigned Register) {
  if (!OtherwiseUsed) {
    OtherwiseUsed.emplace();
    auto Use = [&](const COperand &Operand) {
      if (Operand.Kind == EOperand::Register)
        OtherwiseUsed->insert(Operand.Id);
    };
    for (const CBlock &Each : IR.Blocks)
      for (const CInstruction &Made : Each.Instructions) {
        Use(Made.Target);
        Use(Made.Callee);
        for (unsigned iOperand = 0; iOperand < Made.Operands.size(); ++iOperand)
          if (!boundArgumentRead(Made, iOperand))
            Use(Made.Operands[iOperand]);
        for (const CEnd &End : Made.Ends)
          Use(End.Object);
      }
  }
  return Register && !OtherwiseUsed->contains(Register);
}

bool CCellPass::capturedRead(const CInstruction &Made) const {
  if (!ClosureReads || static_cast<EStore>(Made.Kind) != EStore::Bind ||
      Made.Operands.size() != 1 ||
      Made.Operands[0].Kind != EOperand::Address ||
      Made.Operands[0].Id >= IR.Places.size() ||
      Made.Target.Kind != EOperand::Place || Made.Target.Id >= IR.Places.size())
    return false;
  const CPlace &Bound = IR.Places[Made.Operands[0].Id];
  const CPlace &Into = IR.Places[Made.Target.Id];
  const auto *Variable = dyn_cast_or_null<VarDecl>(
      Bound.Root == ERoot::Local && Bound.Path.empty() ? Bound.anchorDecl()
                                                       : nullptr);
  const auto *Member =
      !Into.Path.empty() && Into.Path.back().Kind == EStep::Field
          ? dyn_cast_or_null<FieldDecl>(Into.Path.back().Declaration)
          : nullptr;
  const auto *Closure =
      Member ? dyn_cast<CXXRecordDecl>(Member->getParent()) : nullptr;
  if (!Variable || !Closure || !Closure->isLambda() ||
      !Member->getType()->isReferenceType())
    return false;
  llvm::DenseMap<const ValueDecl *, FieldDecl *> Fields;
  FieldDecl *ThisField = nullptr;
  Closure->getCaptureFields(Fields, ThisField);
  if (Fields.lookup(Variable) != Member || !ClosureReads(Closure, Variable))
    return false;
  // (Stored into once, its initialization: what the closure reads when it
  // runs, later too, is what the maker gave it; a later store would be
  // missed by an EXACT cell's value at the binding.)
  unsigned nStores = 0;
  for (const CBlock &Each : IR.Blocks)
    for (const CInstruction &Other : Each.Instructions)
      if (Other.Op == EOp::Store && Other.Target.Kind == EOperand::Place &&
          Other.Target.Id < IR.Places.size() &&
          IR.Places[Other.Target.Id].Root == ERoot::Local &&
          IR.Places[Other.Target.Id].Path.empty() &&
          IR.Places[Other.Target.Id].anchorKey() == Bound.anchorKey() &&
          IR.Places[Other.Target.Id].Context == Bound.Context)
        ++nStores;
  return nStores <= 1;
}

void CCellPass::classify(unsigned Block, unsigned Index) {
  // THE TABLE (CONTRACTS.md §1.C.2): one case of each instruction kind,
  // within it each operand position; no default.
  const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
  switch (Made.Op) {
  case EOp::Load:
    // Row 1: what is loaded from.
  case EOp::Field:
  case EOp::Base:
  case EOp::Element:
    // Row 4: the base propagates (M(o)); a member pointer is a value.
  case EOp::Deref:
    // Row 5: an address value mentions o only after a taking position.
  case EOp::Move:
    // Row 7: a conditional move propagates.
  case EOp::Suspend:
    // Row 14.
  case EOp::Coret:
  case EOp::Throw:
    // Rows 16 and 17: nothing of their own (the exception object is made
    // by rows 2 and 9).
  case EOp::InitDone:
  case EOp::Decl:
  case EOp::Unwound:
  case EOp::EndLife:
  case EOp::Param:
  case EOp::CatchParam:
  case EOp::FormFn:
  case EOp::Point:
    // Rows 18 to 23 and 20b.
    return;
  case EOp::Addr:
    // Row 6. (Not of a glvalue a recognised move or forward gives, bound to
    // an actor call's argument its target reads, `Actor(&C::f, fg_Move(v))`:
    // the argument is `v` itself, read as `v` given is; of a scalar, which a
    // move leaves as it was.)
    for (const unsigned Object : mentioned(Made.Target))
      if (Made.Target.Kind != EOperand::Register ||
          Plan.Objects[Object].Kind != ECellKind::Scalar ||
          !onlyBoundArgument(Made.Result))
        take(Object, "6 addr", Block, Index);
    return;
  case EOp::Store:
    // Rows 2 and 3: the destination doesn't take; the value stored does.
    // (Row 3 of a variable bound into a closure's by-reference capture of it
    // whose roots only read it (ClosureReads, the phase rows): a
    // read, as a reference to const is; the closure's root sees the
    // variable through its seed.)
    if (capturedRead(Made) || (Held && Held(Made)))
      return;
    if (!Made.Operands.empty())
      takeAll(Made.Operands[0],
              static_cast<EStore>(Made.Kind) == EStore::Bind ? "3 store bind"
                                                             : "2 store value",
              Block, Index);
    return;
  case EOp::Call: {
    // Row 8.
    const auto *Callee = callNotNamed(static_cast<ECall>(Made.Kind))
                             ? nullptr
                             : dyn_cast_or_null<FunctionDecl>(Made.Declaration);
    if (returnsTwice(Callee)) {
      for (unsigned Object = 0; Object < Plan.Objects.size(); ++Object)
        take(Object, "8 returns_twice (C4)", Block, Index);
      return;
    }
    const CCallContract Contract =
        Callee ? Contracts.contractOf(Callee, Made.Operands.size(),
                                      ECallForm::Call)
               : CCallContract();
    const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
    const bool bTrivialAssignment = Method && Method->isTrivial() &&
                                    (Method->isCopyAssignmentOperator() ||
                                     Method->isMoveAssignmentOperator());
    // An actor call the binder models: its arguments are the member
    // function's (CONTRACTS.md §2.0.4), judged as a direct call of it
    // (boundArgumentRead).
    for (unsigned iOperand = 0; iOperand < Made.Operands.size(); ++iOperand)
      for (const unsigned Object : mentioned(Made.Operands[iOperand])) {
        // (a) a recognised move or forward propagates.
        if (Contract.bResolved && Contract.Result == EResult::Argument &&
            Contract.ResultArgument == iOperand)
          continue;
        // (b) the object of a trusted operation of a trusted handle, and
        // the other side of a trusted const member (`==`, `!=`): a trusted
        // handle of its class by reference to const, read (CONTRACTS.md
        // §1.C.6).
        if (iOperand == 0 && trustedHandle(Object) &&
            isTrustedOperation(Callee, Types) && ofClass(Callee, Object))
          continue;
        if (iOperand > 0 && Method && Method->isConst() &&
            iOperand - 1 < Method->getNumParams() && trustedHandle(Object) &&
            isTrustedOperation(Callee, Types) && ofClass(Callee, Object)) {
          const QualType Parameter =
              Method->getParamDecl(iOperand - 1)->getType();
          if (Parameter->isLValueReferenceType() &&
              Parameter->getPointeeType().isConstQualified() &&
              Parameter->getPointeeType()->getAsCXXRecordDecl() &&
              Parameter->getPointeeType()
                      ->getAsCXXRecordDecl()
                      ->getCanonicalDecl() ==
                  Method->getParent()->getCanonicalDecl())
            continue;
        }
        // (e) an argument of an actor call the binder models, bound to a
        // parameter by value or a reference to const: read, as a direct
        // call of the member function reads it.
        if (boundArgumentRead(Made, iOperand))
          continue;
        // (c) a cell copy: a trivial assignment, a trusted handle's own.
        if (bTrivialAssignment ||
            (Method &&
             (Method->isCopyAssignmentOperator() ||
              Method->isMoveAssignmentOperator()) &&
             trustedHandle(Object) && isTrustedOperation(Callee, Types)))
          continue;
        // (d) an argument (not the promise) of a `co_return`'s own promise
        // call, marked by the lowering, when nothing reachable from it
        // mentions the object again: decided on the IR.
        if (Made.bCoreturn && iOperand > 0) {
          ++Plan.CoreturnArguments;
          if (!mentionedAfter(Block, Index, Object)) {
            ++Plan.CoreturnExempt;
            continue;
          }
        }
        // A resume registration's closure, given to the resume function
        // (§1.C.5): only the splices read and write it.
        if (Plan.Objects[Object].Place != ~0u &&
            llvm::is_contained(IR.RegistrationClosures,
                               Plan.Objects[Object].Place))
          continue;
        // (f) a local lent for the call alone, by reference to const to a
        // callee that doesn't keep it (keptBeyondCall).
        if (lentForTheCall(Made, iOperand, Object, Callee, ECallForm::Call))
          continue;
        // (g) a pointer local given to a parameter declared
        // DMibAdvancesWithin: what is left in it is a part of what it held.
        if (advancedByTheCall(Made, iOperand, Object, Callee))
          continue;
        take(Object, "8 call argument", Block, Index);
      }
    // The object the result initializes (C2).
    for (const unsigned Object : mentioned(Made.Target))
      if (!initializesWithoutTaking(Object, Callee))
        take(Object, "8 call result object (C2)", Block, Index);
    return;
  }
  case EOp::Construct: {
    // Row 9.
    const auto *Constructor =
        dyn_cast_or_null<CXXConstructorDecl>(Made.Declaration);
    for (const unsigned Object : mentioned(Made.Target))
      if (!initializesWithoutTaking(Object, Constructor))
        take(Object, "9 construct object (C2)", Block, Index);
    const bool bCopy =
        Constructor && Constructor->isCopyOrMoveConstructor() &&
        (Constructor->isTrivial() || isTrustedOperation(Constructor, Types));
    for (unsigned iOperand = 0; iOperand < Made.Operands.size(); ++iOperand)
      for (const unsigned Object : mentioned(Made.Operands[iOperand]))
        if (!bCopy && !lentForTheCall(Made, iOperand, Object, Constructor,
                                      ECallForm::Construct))
          take(Object, "9 construct argument", Block, Index);
    return;
  }
  case EOp::Pointer:
    // Row 10.
    for (const COperand &Operand : Made.Operands)
      takeAll(Operand, "10 ptr", Block, Index);
    takeAll(Made.Target, "10 ptr", Block, Index);
    return;
  case EOp::PtrAdd:
    // Row 11.
    for (const COperand &Operand : Made.Operands)
      takeAll(Operand, "11 ptradd", Block, Index);
    return;
  case EOp::Compute:
    // Row 12: a comparison or a truth test carries no targets.
    switch (static_cast<ECompute>(Made.Kind)) {
    case ECompute::Equal:
    case ECompute::NotEqual:
    case ECompute::Truth:
    case ECompute::Not:
      return;
    case ECompute::Other:
      for (const COperand &Operand : Made.Operands)
        takeAll(Operand, "12 compute", Block, Index);
      return;
    }
    return;
  case EOp::MkClosure:
    // Row 13: what a closure is given is stored into its fields (rows 2
    // and 3); the plain by-reference fields of a closure called in place get
    // nothing (LOWERING.md §6).
    for (const COperand &Operand : Made.Operands)
      takeAll(Operand, "13 mkclosure", Block, Index);
    return;
  case EOp::Ret:
    // Row 15: in the root's own context (a spliced lambda's return is a
    // move, row 7).
    for (const COperand &Operand : Made.Operands)
      takeAll(Operand, "15 ret", Block, Index);
    return;
  case EOp::RampRet:
    // Row 16.
    for (const COperand &Operand : Made.Operands)
      takeAll(Operand, "16 rampret", Block, Index);
    return;
  case EOp::Ends:
    // Row 20: a destructor that isn't trivial nor a trusted handle's runs
    // with the object's address.
    for (const CEnd &End : Made.Ends) {
      const auto *Destructor =
          dyn_cast_or_null<CXXDestructorDecl>(End.Destructor);
      if (!Destructor || Destructor->isTrivial())
        continue;
      for (const unsigned Object : mentioned(End.Object))
        if (!(trustedHandle(Object) && ofClass(Destructor, Object)))
          take(Object, "20 ends (a destructor)", Block, Index);
    }
    return;
  case EOp::Default:
    // Row 25: the object a default initializes, as row 8's; the object a
    // default member initializer is given.
    for (const unsigned Object : mentioned(Made.Target))
      take(Object, "25 default result object", Block, Index);
    for (const COperand &Operand : Made.Operands)
      takeAll(Operand, "25 default object", Block, Index);
    return;
  case EOp::Unknown:
    // Row 24.
    for (const COperand &Operand : Made.Operands)
      takeAll(Operand, "24 unknown", Block, Index);
    takeAll(Made.Target, "24 unknown", Block, Index);
    return;
  }
}

void CCellPass::unsequenced() {
  struct CAccess {
    unsigned Block, Index;
    bool bWrite;
  };
  llvm::DenseMap<unsigned, llvm::SmallVector<CAccess, 4>> Accesses;
  // The closures made with operands in no order: each makes a member of the
  // closure, which none of the others can name, so that no order shows in it.
  llvm::DenseMap<const Stmt *, llvm::SmallVector<unsigned, 1>> Closures;
  if (!IR.CaptureGroups.empty())
    for (const CBlock &Block : IR.Blocks)
      for (const CInstruction &Made : Block.Instructions)
        if (Made.Op == EOp::MkClosure)
          llvm::append_range(Closures[Made.Source], mentioned(Made.Target));
  auto OwnMember = [&](unsigned Object, unsigned Group) {
    const auto Of = IR.CaptureGroups.find(Group);
    if (Of == IR.CaptureGroups.end())
      return false;
    const auto Closure = Closures.find(Of->second);
    return Closure != Closures.end() &&
           llvm::is_contained(Closure->second, Object);
  };
  for (unsigned Block = 0; Block < IR.Blocks.size(); ++Block)
    for (unsigned Index = 0; Index < IR.Blocks[Block].Instructions.size();
         ++Index) {
      const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
      if (Made.Unsequenced.empty() || Made.Op == EOp::Unwound)
        continue;
      const bool bWrites = Made.Op == EOp::Store || Made.Op == EOp::Construct;
      llvm::SmallVector<unsigned, 4> Written;
      for (const unsigned Object : mentioned(Made.Target)) {
        if (llvm::all_of(Made.Unsequenced, [&](const auto &Mark) {
              return OwnMember(Object, Mark.first);
            }))
          continue;
        Accesses[Object].push_back({Block, Index, bWrites});
        Written.push_back(Object);
      }
      for (const COperand &Operand : Made.Operands)
        for (const unsigned Object : mentioned(Operand))
          if (!llvm::is_contained(Written, Object))
            Accesses[Object].push_back({Block, Index, false});
    }
  for (const auto &Used : Accesses) {
    const unsigned Object = Used.first;
    const llvm::ArrayRef<CAccess> Each = Used.second;
    if (llvm::none_of(Each, [](const CAccess &Of) { return Of.bWrite; }))
      continue;
    // Of each group, an operand it is used in, and whether it is in others.
    llvm::SmallDenseMap<unsigned, std::pair<unsigned, bool>, 4> Operands;
    for (const CAccess &Of : Each)
      for (const auto &[Group, Operand] :
           IR.Blocks[Of.Block].Instructions[Of.Index].Unsequenced)
        if (const auto [It, bNew] = Operands.try_emplace(Group, Operand, false);
            !bNew)
          It->second.second |= It->second.first != Operand;
    const CAccess *const Open = llvm::find_if(Each, [&](const CAccess &Of) {
      return Of.bWrite &&
             llvm::any_of(
                 IR.Blocks[Of.Block].Instructions[Of.Index].Unsequenced,
                 [&](const auto &Mark) {
                   return Operands.lookup(Mark.first).second &&
                          !OwnMember(Object, Mark.first);
                 });
    });
    if (Open != Each.end())
      take(Object, "28 unsequenced operands", Open->Block, Open->Index);
  }
}

CCellPlan CCellPass::run() {
  objects();
  if (Plan.Objects.empty())
    return std::move(Plan);
  for (unsigned Object = 0; Object < Plan.Objects.size(); ++Object)
    Plan.Objects[Object].bConst = constDeclared(Object);
  Mentions.resize(IR.RegisterSources.size() + 1);
  propagate();
  // Row 27 (C3): every object of a class that runs code of its own, made
  // here, by the caller or by a callee; a trusted handle's constructors are
  // trusted.
  for (unsigned Object = 0; Object < Plan.Objects.size(); ++Object) {
    const CCellObject &Each = Plan.Objects[Object];
    if (Each.Kind == ECellKind::Scalar || trustedHandle(Object) ||
        !runsCodeOfItsOwn(Each.Type) || constDeclared(Object))
      continue;
    Plan.Objects[Object].bTaken = true;
    Plan.Objects[Object].Row = "27 a class that runs code of its own (C3)";
  }
  for (unsigned Block = 0; Block < IR.Blocks.size(); ++Block)
    for (unsigned Index = 0; Index < IR.Blocks[Block].Instructions.size();
         ++Index)
      classify(Block, Index);
  unsequenced();
  for (unsigned Register = 0; Register < Mentions.size(); ++Register)
    if (!Mentions[Register].empty())
      Plan.Mentioning.insert(Register);
  return std::move(Plan);
}

} // namespace

CCellPlan planCells(
    const CFunctionIR &IR, ASTContext &Context,
    const CContractResolver &Contracts, CTypeSummary *Types,
    std::function<bool(const CXXRecordDecl *, const VarDecl *)> ClosureReads,
    std::function<bool(const CInstruction &)> Held) {
  CCellPass Pass(IR, Context, Contracts, Types);
  Pass.ClosureReads = std::move(ClosureReads);
  Pass.Held = std::move(Held);
  return Pass.run();
}

void dumpCells(const CCellPlan &Plan, const CFunctionIR &IR,
               llvm::raw_ostream &Out, const SourceManager &SM) {
  for (const CCellObject &Object : Plan.Objects) {
    if (Object.Place == ~0u)
      continue;
    Out << "  " << placeText(IR, Object.Place)
        << (Object.bTaken ? " OPEN" : " EXACT");
    if (Object.bTaken) {
      Out << " by " << Object.Row;
      if (Object.bAtInstruction) {
        const CInstruction &Made =
            IR.Blocks[Object.Block].Instructions[Object.Index];
        Out << ": " << opName(Made.Op);
        if (Made.Anchor.isValid()) {
          const PresumedLoc Presumed =
              SM.getPresumedLoc(SM.getExpansionLoc(Made.Anchor));
          if (Presumed.isValid())
            Out << " @" << Presumed.getLine() << ":" << Presumed.getColumn();
        }
      }
    }
    Out << "\n";
  }
}

} // namespace clang::tidy::malterlib::flow
