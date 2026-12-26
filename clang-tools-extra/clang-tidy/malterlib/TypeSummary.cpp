//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "TypeSummary.h"
#include "ASTSnapshot.h"
#include "ActorAnnotations.h"
#include "CoroutineUtils.h"
#include "MalterlibOptions.h"
#include "StorageModel.h"
#include "clang/AST/DeclTemplate.h"
#include "clang/AST/Type.h"
#include <functional>

namespace clang::tidy::malterlib::flow {

// What each predicate does on a cycle of types, which takes the answer of
// its group's fixpoint (CONTRACTS.md §3):
//
// - plain data: the greatest fixpoint, plain unless something in the group
//   or reached from it isn't. Sound: what is never reached can't point
//   anywhere; a type that only holds itself through owners and members
//   holds no pointer.
// - holds a callable: the least fixpoint, a callable only where one is
//   reached. Sound: every callable of the closure is reached.
// - can refer: the least fixpoint, refers only where a pointer, reference,
//   view or iterator is reached. Sound likewise: a cycle adds no new leaf.
// - deeply static: the greatest fixpoint, static unless something reached
//   isn't (a cycle through annotated pointers is fine, as §3.8 says). Sound:
//   what isn't static is a leaf the walk reaches.
//
// Refused types (§3.1) are leaves in the refusing direction of each.

namespace {

/// What a predicate's walk makes of one type: a leaf with its answer, or
/// its answer from the types it leads to, and why a leaf refuses.
struct CStep {
  bool bLeaf = false;
  bool bValue = false;
  std::string Why;
  llvm::SmallVector<QualType, 4> Next;
};

/// One predicate over the graph of types, solved by strongly connected
/// groups (Tarjan): least (or) or greatest (and).
class CFixpoint {
public:
  CFixpoint(bool bLeast, std::function<CStep(QualType)> Step)
      : bLeast(bLeast), StepOf(std::move(Step)) {}

  bool answer(QualType Type, std::string *Why) {
    const clang::Type *Key = keyOf(Type);
    if (!Memo.count(Key))
      visit(Type);
    if (Why)
      *Why = Whys.lookup(Key);
    return Memo.lookup(Key);
  }

  static const clang::Type *keyOf(QualType Type) {
    return Type.getCanonicalType().getUnqualifiedType().getTypePtr();
  }

private:
  struct CNode {
    unsigned Index = 0;
    unsigned Low = 0;
    bool bOnStack = false;
    /// The answer from its own step and the groups it reaches that are done.
    bool bValue = false;
    std::string Why;
  };

  void visit(QualType Type) {
    const clang::Type *Key = keyOf(Type);
    CNode &Made = Nodes[Key];
    Made.Index = Made.Low = Counter++;
    Made.bOnStack = true;
    Stack.push_back(Key);
    CStep Step = StepOf(Type);
    bool bValue = Step.bLeaf ? Step.bValue : !bLeast;
    std::string Why = Step.Why;
    if (!Step.bLeaf)
      for (const QualType Next : Step.Next) {
        if (Next.isNull())
          continue;
        const clang::Type *NextKey = keyOf(Next);
        if (const auto It = Memo.find(NextKey); It != Memo.end()) {
          if (It->second == bLeast) {
            bValue = bLeast;
            if (Why.empty())
              Why = Whys.lookup(NextKey);
          }
          continue;
        }
        const auto Found = Nodes.find(NextKey);
        if (Found == Nodes.end()) {
          visit(Next);
          CNode &Self = Nodes[Key];
          CNode &Other = Nodes[NextKey];
          if (const auto Done = Memo.find(NextKey); Done != Memo.end()) {
            if (Done->second == bLeast) {
              bValue = bLeast;
              if (Why.empty())
                Why = Whys.lookup(NextKey);
            }
          } else
            Self.Low = std::min(Self.Low, Other.Low);
          continue;
        }
        if (Found->second.bOnStack) {
          CNode &Self = Nodes[Key];
          Self.Low = std::min(Self.Low, Found->second.Index);
        }
      }
    CNode &Self = Nodes[Key];
    Self.bValue = bValue;
    Self.Why = Why;
    if (Self.Low != Self.Index)
      return;
    // The group is done: one answer for all of it.
    unsigned First = Stack.size();
    while (Stack[--First] != Key) {
    }
    bool bGroup = !bLeast;
    std::string GroupWhy;
    for (unsigned i = First; i < Stack.size(); ++i) {
      const CNode &Member = Nodes[Stack[i]];
      if (Member.bValue == bLeast) {
        bGroup = bLeast;
        if (GroupWhy.empty())
          GroupWhy = Member.Why;
      }
    }
    for (unsigned i = First; i < Stack.size(); ++i) {
      Nodes[Stack[i]].bOnStack = false;
      Memo[Stack[i]] = bGroup;
      if (bGroup == bLeast)
        Whys[Stack[i]] = GroupWhy;
    }
    Stack.resize(First);
  }

  const bool bLeast;
  std::function<CStep(QualType)> StepOf;
  llvm::DenseMap<const clang::Type *, bool> Memo;
  llvm::DenseMap<const clang::Type *, std::string> Whys;
  llvm::DenseMap<const clang::Type *, CNode> Nodes;
  llvm::SmallVector<const clang::Type *, 16> Stack;
  unsigned Counter = 0;
};

CStep leaf(bool bValue, std::string Why = {}) {
  CStep Step;
  Step.bLeaf = true;
  Step.bValue = bValue;
  Step.Why = std::move(Why);
  return Step;
}

} // namespace

class CTypeSummary::CImpl {
public:
  CImpl(ASTContext &Context, llvm::ArrayRef<std::string> FutureTypes)
      : Context(Context), FutureNames(FutureTypes.begin(), FutureTypes.end()),
        Plain(false, [this](QualType Type) { return plainStep(Type); }),
        Callable(true, [this](QualType Type) { return callableStep(Type); }),
        Refer(true, [this](QualType Type) { return referStep(Type); }),
        Static(false, [this](QualType Type) { return staticStep(Type); }) {
    for (const std::string &Name : FutureNames)
      FutureRefs.push_back(Name);
  }

  ASTContext &Context;
  std::vector<std::string> FutureNames;
  std::vector<llvm::StringRef> FutureRefs;
  llvm::DenseMap<const clang::Type *, std::unique_ptr<CTypeRecord>> Records;
  llvm::DenseMap<const clang::Type *, std::unique_ptr<llvm::DenseSet<const clang::Type *>>>
      Closures;
  llvm::DenseMap<const CXXRecordDecl *, std::unique_ptr<CHolderOperations>>
      Operations;
  CFixpoint Plain;
  CFixpoint Callable;
  CFixpoint Refer;
  CFixpoint Static;

  CTypeRecord &record(QualType Type);
  void kinds(CTypeRecord &Record);
  const CXXRecordDecl *classOf(QualType Type) const;
  bool hasMember(const CXXRecordDecl *Class, OverloadedOperatorKind Operator,
                 bool bUnary) const;
  bool isCoroutineClass(const CXXRecordDecl *Class, QualType Type);
  /// The `std` namespace of the translation unit, found once (a lookup in
  /// any of its redeclarations finds what all of them declare).
  const DeclContext *StdNamespace = nullptr;
  bool bStdFound = false;
  /// Whether \p Class holds its value itself (CONTRACTS.md §1.C.6): member
  /// lookup finds at least one `operator*` or `operator->`, and every
  /// overload found is declared `DMibReturnsPart()`.
  bool isValueHolder(const CXXRecordDecl *Class) const;
  /// The value holders found, which are counted.
  mutable llvm::DenseSet<const CXXRecordDecl *> ValueHolders;
  /// The trusted handles of the translation unit, by their canonical types,
  /// collected once (§1.C.6).
  llvm::DenseSet<const clang::Type *> Trusted;
  /// Of each trusted handle, the element types of the owners that give it.
  llvm::DenseMap<const clang::Type *, llvm::SmallVector<QualType, 1>>
      TrustedElements;
  bool bTrustedCollected = false;
  /// The classes that were asked what they give (trustOf), and the iterators a
  /// precompiled header was asked of.
  llvm::DenseSet<const CXXRecordDecl *> TrustedOf;
  llvm::DenseSet<const CXXRecordDecl *> AskedOfHeader;
  void collectTrusted();
  /// Trusts what \p Class gives when it is an owner.
  void trustOf(const CXXRecordDecl *Class);
  /// \p Type as the maps have it when it is a trusted handle, else null.
  const clang::Type *trusted(QualType Type);

  CStep plainStep(QualType Type);
  CStep callableStep(QualType Type);
  CStep referStep(QualType Type);
  CStep staticStep(QualType Type);

  const llvm::DenseSet<const clang::Type *> &closure(QualType Type);
  bool canHold(QualType Holder, QualType Held,
               llvm::DenseSet<const clang::Type *> &Visited);
  /// The answers of canHold from the start, by the two types' keys: it
  /// depends on nothing else.
  llvm::DenseMap<std::pair<const clang::Type *, const clang::Type *>, bool>
      Holds;
  COperation operation(const CXXRecordDecl *Class, bool bMove,
                       bool bAssignment);
};

// Records and kinds.

/// The names of the aliases a collection declares what it holds by, and its
/// key by (the options' ElementTypeAliases and KeyTypeAliases: the standard
/// library's spellings and Malterlib's, CONTRACTS.md §3.3).
static llvm::ArrayRef<StringRef> elementAliases() {
  return vocabulary().ElementTypeAliases.names();
}
static llvm::ArrayRef<StringRef> keyAliases() {
  return vocabulary().KeyTypeAliases.names();
}

static QualType canonical(QualType Type) {
  return Type.isNull() ? Type : Type.getCanonicalType().getUnqualifiedType();
}

CTypeRecord &CTypeSummary::CImpl::record(QualType Type) {
  const clang::Type *Key = CFixpoint::keyOf(Type);
  auto &Slot = Records[Key];
  if (!Slot) {
    Slot = std::make_unique<CTypeRecord>();
    Slot->Type = canonical(Type);
  }
  // By its pointer: kinds() could add a record and move the map's slots.
  CTypeRecord *Record = Slot.get();
  if (!Record->bKindsDone) {
    Record->bKindsDone = true;
    kinds(*Record);
  }
  return *Record;
}

const CXXRecordDecl *CTypeSummary::CImpl::classOf(QualType Type) const {
  const auto *Class = Type.isNull() ? nullptr : Type->getAsCXXRecordDecl();
  if (!Class || !Class->hasDefinition())
    return nullptr;
  return Class->getDefinition();
}

bool CTypeSummary::CImpl::hasMember(const CXXRecordDecl *Class,
                                    OverloadedOperatorKind Operator,
                                    bool bUnary) const {
  llvm::SmallVector<const NamedDecl *, 2> Found;
  lookupMember(Class, Context.DeclarationNames.getCXXOperatorName(Operator),
               /*NonStatic=*/false, Found);
  for (const NamedDecl *Each : Found) {
    const NamedDecl *Named = Each->getUnderlyingDecl();
    if (const auto *Template = dyn_cast<FunctionTemplateDecl>(Named))
      Named = Template->getTemplatedDecl();
    const auto *Method = dyn_cast<CXXMethodDecl>(Named);
    if (!Method)
      continue;
    // A unary operator is a member without parameters besides the object.
    if (!bUnary || Method->getNumParams() == 0 ||
        Method->isExplicitObjectMemberFunction())
      return true;
  }
  return false;
}

bool CTypeSummary::CImpl::isValueHolder(const CXXRecordDecl *Class) const {
  // Every overload of `operator*` and `operator->` member lookup finds
  // (bases and using-declarations included, templates by their pattern) is
  // declared `DMibReturnsPart()`, the object form. Until list E verifies
  // them PLACE class on this core, the annotation's presence is taken.
  bool bAny = false;
  for (const OverloadedOperatorKind Operator : {OO_Star, OO_Arrow}) {
    llvm::SmallVector<const NamedDecl *, 2> Found;
    lookupMember(Class, Context.DeclarationNames.getCXXOperatorName(Operator),
                 /*NonStatic=*/false, Found);
    for (const NamedDecl *Each : Found) {
      const NamedDecl *Named = Each->getUnderlyingDecl();
      if (const auto *Template = dyn_cast<FunctionTemplateDecl>(Named))
        Named = Template->getTemplatedDecl();
      const auto *Method = dyn_cast<CXXMethodDecl>(Named);
      if (!Method)
        continue;
      // `operator*` as a unary operator only.
      if (Operator == OO_Star && Method->getNumParams() != 0 &&
          !Method->isExplicitObjectMemberFunction())
        continue;
      bAny = true;
      const std::optional<StringRef> Name = returnsPartName(Method);
      if (!Name || !Name->empty())
        return false;
    }
  }
  if (bAny)
    ValueHolders.insert(Class->getCanonicalDecl());
  return bAny;
}

/// Whether \p Method is named as an owner's iterator accessor: `begin`,
/// `end`, `f_GetIterator…`.
static bool isIteratorAccessorName(const CXXMethodDecl *Method) {
  const IdentifierInfo *Name = Method->getIdentifier();
  return Name && (Name->getName() == "begin" || Name->getName() == "end" ||
                  Name->getName().starts_with("f_GetIterator"));
}

void eachIteratorGiven(const CXXRecordDecl *Class,
                       llvm::function_ref<void(QualType)> Each) {
  if (!Class->isThisDeclarationADefinition() || Class->isDependentContext())
    return;
  // (Not of a class that a function declares.)
  for (const DeclContext *In = Class->getDeclContext(); In;
       In = In->getParent())
    if (In->isFunctionOrMethod())
      return;
  for (const CXXMethodDecl *Method : Class->methods()) {
    if (!isIteratorAccessorName(Method))
      continue;
    const QualType Result =
        Method->getReturnType().getNonReferenceType().getCanonicalType();
    const auto *Iterator = Result->getAsCXXRecordDecl();
    if (Iterator && !isDestructiveIterator(Iterator))
      Each(Result.getUnqualifiedType());
  }
}

void CTypeSummary::CImpl::trustOf(const CXXRecordDecl *Class) {
  if (!TrustedOf.insert(Class).second)
    return;
  // The accessors first: whether the class is an owner (a match of its
  // name) is asked only of one that has such an accessor.
  llvm::SmallVector<const clang::Type *, 4> Results;
  eachIteratorGiven(
      Class, [&](QualType Given) { Results.push_back(Given.getTypePtr()); });
  if (Results.empty())
    return;
  const QualType Type = Context.getCanonicalTagType(Class);
  if (!isOwnerOfAnyKind(Type, Context) && !isDeclaredOwnerType(Type, Context))
    return;
  Trusted.insert(Results.begin(), Results.end());
  llvm::SmallVector<QualType, 2> Elements;
  elementTypesOf(Type, Context, Elements, nullptr, elementAliases(),
                 keyAliases());
  for (const clang::Type *Result : Results) {
    auto &Into = TrustedElements[Result];
    for (const QualType Element : Elements)
      if (!Element.isNull() && !llvm::is_contained(Into, canonical(Element)))
        Into.push_back(canonical(Element));
  }
}

const clang::Type *CTypeSummary::CImpl::trusted(QualType Type) {
  const clang::Type *Asked =
      Type.getCanonicalType().getUnqualifiedType().getTypePtr();
  if (!bTrustedCollected)
    collectTrusted();
  // Of the classes of a precompiled header, which tells them by the iterator
  // (madeHere), when first asked of it.
  if (const CXXRecordDecl *Iterator = Asked->getAsCXXRecordDecl();
      Iterator && AskedOfHeader.insert(Iterator->getCanonicalDecl()).second)
    eachHeaderClassGiving(Context, Iterator,
                          [&](const CXXRecordDecl *Class) { trustOf(Class); });
  return Trusted.contains(Asked) ? Asked : nullptr;
}

void CTypeSummary::CImpl::collectTrusted() {
  // The result types of a declared owner's own `begin`, `end` and
  // `f_GetIterator…` member functions, but the destructive iterators: over
  // the classes of the translation unit and their specializations, or, of a
  // compile with a precompiled header that tells its own (trusted), those
  // that the compile makes.
  bTrustedCollected = true;
  if (const auto Made = madeHere(Context)) {
    for (const CXXRecordDecl *Class : classesOf(Context))
      trustOf(Class);
    // (Of a class of the header, an accessor whose result only its body
    // tells, which the compile instantiates.)
    for (const Decl *Each : *Made)
      if (const auto *Method = dyn_cast<CXXMethodDecl>(Each);
          Method && isIteratorAccessorName(Method))
        trustOf(Method->getParent());
    return;
  }
  noteWholeUnitWalk(Context, "trusted iterators");
  llvm::SmallVector<const DeclContext *, 64> Work{
      Context.getTranslationUnitDecl()};
  llvm::DenseSet<const CXXRecordDecl *> Seen;
  auto Visit = [&](const CXXRecordDecl *Class) {
    if (!Class || !Class->isThisDeclarationADefinition() ||
        Class->isDependentContext() || !Seen.insert(Class).second)
      return false;
    trustOf(Class);
    return true;
  };
  while (!Work.empty()) {
    const DeclContext *At = Work.pop_back_val();
    for (const Decl *Each : At->decls()) {
      if (isa<NamespaceDecl, LinkageSpecDecl, ExportDecl>(Each))
        Work.push_back(cast<DeclContext>(Each));
      else if (const auto *Template = dyn_cast<ClassTemplateDecl>(Each)) {
        for (const ClassTemplateSpecializationDecl *Specialization :
             snapshotOf(Template->specializations()))
          if (Visit(Specialization))
            Work.push_back(Specialization);
      } else if (const auto *Class = dyn_cast<CXXRecordDecl>(Each)) {
        if (Visit(Class))
          Work.push_back(Class);
      }
    }
  }
}

bool CTypeSummary::CImpl::isCoroutineClass(const CXXRecordDecl *Class,
                                           QualType Type) {
  if (matchesTypeName(Type, FutureRefs, Context))
    return true;
  // One that declares or inherits `promise_type`.
  llvm::SmallVector<const NamedDecl *, 1> Found;
  lookupMember(Class, &Context.Idents.get("promise_type"), /*NonStatic=*/false,
               Found);
  if (llvm::any_of(Found, [](const NamedDecl *Each) {
        return isa<TypeDecl>(Each->getUnderlyingDecl());
      }))
    return true;
  // One std::coroutine_traits is specialized for, also partially, by its
  // class or its class template.
  const auto *Template = Class->getDescribedClassTemplate();
  const CXXRecordDecl *Pattern = Class;
  if (const auto *Specialization =
          dyn_cast<ClassTemplateSpecializationDecl>(Class)) {
    Template = Specialization->getSpecializedTemplate();
    Pattern = Template->getTemplatedDecl();
  }
  if (!bStdFound) {
    bStdFound = true;
    for (const NamedDecl *Each :
         snapshotOf(Context.getTranslationUnitDecl()->lookup(
             &Context.Idents.get("std"))))
      if (const auto *Namespace = dyn_cast<NamespaceDecl>(Each);
          Namespace && Namespace->isStdNamespace())
        StdNamespace = Namespace;
  }
  const DeclContext *Std = StdNamespace;
  if (!Std)
    return false;
  for (const NamedDecl *Each :
       snapshotOf(Std->lookup(&Context.Idents.get("coroutine_traits")))) {
    const auto *Traits = dyn_cast<ClassTemplateDecl>(Each);
    if (!Traits)
      continue;
    auto Matches = [&](const TemplateArgumentList &Arguments) {
      if (Arguments.size() == 0 ||
          Arguments[0].getKind() != TemplateArgument::Type)
        return false;
      const QualType Result = Arguments[0].getAsType();
      if (Result->isDependentType()) {
        if (const auto *Named =
                Result->getAs<TemplateSpecializationType>())
          return Template && Named->getTemplateName().getAsTemplateDecl() ==
                                 Template;
        return false;
      }
      const CXXRecordDecl *Of = classOf(Result);
      return Of && (Of == Class || Of == Pattern);
    };
    for (const ClassTemplateSpecializationDecl *Specialization :
         snapshotOf(Traits->specializations()))
      if (Specialization->getSpecializationKind() ==
              TSK_ExplicitSpecialization &&
          Matches(Specialization->getTemplateArgs()))
        return true;
    llvm::SmallVector<ClassTemplatePartialSpecializationDecl *, 4> Partials;
    const_cast<ClassTemplateDecl *>(Traits)->getPartialSpecializations(
        Partials);
    for (const ClassTemplatePartialSpecializationDecl *Partial : Partials)
      if (Matches(Partial->getTemplateArgs()))
        return true;
  }
  return false;
}

void CTypeSummary::CImpl::kinds(CTypeRecord &Record) {
  const QualType Type = Record.Type;
  if (Type.isNull()) {
    Record.Refused = "no type";
    return;
  }
  if (Type->isDependentType()) {
    Record.Refused = "a dependent type";
    return;
  }
  if (Type->isReferenceType()) {
    Record.Kinds |= KindReference;
    if (Type->getPointeeType()->isFunctionType())
      Record.Kinds |= KindFunctionPointer | KindCallable;
    return;
  }
  if (Type->isFunctionPointerType() || Type->isMemberFunctionPointerType()) {
    Record.Kinds |= KindFunctionPointer | KindCallable;
    return;
  }
  if (Type->isPointerType() || Type->isMemberDataPointerType()) {
    Record.Kinds |= KindPointer;
    return;
  }
  if (Type->isBlockPointerType()) {
    Record.Refused = "a block pointer";
    return;
  }
  if (Type->isObjCObjectPointerType() || Type->isObjCObjectType()) {
    Record.Refused = "an Objective-C type";
    return;
  }
  // A function type (a template argument: a type-erased function's
  // signature, `TCFunction<void ()>`) is a callable, which holds nothing
  // that refers and is never gone, like a function pointer.
  if (Type->isFunctionType()) {
    Record.Kinds |= KindFunctionPointer | KindCallable;
    return;
  }
  // `void` (a template argument: `TCFuture<void>`) holds nothing, like a
  // scalar.
  if (Type->isVoidType() || Type->isArithmeticType() ||
      Type->isEnumeralType() || Type->isNullPtrType() ||
      ((Type->isVectorType() || Type->isComplexType()) &&
       isPlainValueType(Type, Context))) {
    Record.Kinds |= KindScalar;
    return;
  }
  if (const ArrayType *Array = Context.getAsArrayType(Type)) {
    Record.Kinds |= KindArray | KindOwner | KindStableOwner;
    Record.Contained.push_back(
        CFixpoint::keyOf(Array->getElementType()));
    return;
  }
  if (const auto *Atomic = Type->getAs<AtomicType>()) {
    Record.Contained.push_back(CFixpoint::keyOf(Atomic->getValueType()));
    return;
  }
  if (!Type->isRecordType()) {
    Record.Refused = std::string("a kind of type outside the closed lists (") +
                     Type->getTypeClassName() + ")";
    return;
  }
  Record.Kinds |= KindClass;
  const CXXRecordDecl *Class = classOf(Type);
  if (!Class || Type->isIncompleteType()) {
    // The kinds known by name are known without the definition: an owner
    // (its element and key types from its template arguments), a view
    // (T5); anything else incomplete is refused.
    const bool bOwner =
        isOwnerOfAnyKind(Type, Context) || isDeclaredOwnerType(Type, Context);
    const bool bView =
        isDefaultViewType(Type, Context) ||
        matchesTypeName(Type, vocabulary().ViewTypes.names(), Context);
    if (!bOwner && !bView) {
      Record.Refused = "an incomplete class";
      return;
    }
    if (bView)
      Record.Kinds |= KindView;
    if (bOwner) {
      Record.Kinds |= KindOwner;
      if (isDeclaredOwnerType(Type, Context))
        Record.Kinds |= KindStableOwner;
      llvm::SmallVector<QualType, 4> Held;
      heldTypesOf(Type, Context, Held, elementAliases(), keyAliases());
      // Without the definition, what it is a specialization for.
      if (Held.empty())
        if (const auto *Specialization =
                dyn_cast_or_null<ClassTemplateSpecializationDecl>(
                    Type->getAsCXXRecordDecl()))
          for (const TemplateArgument &Argument :
               Specialization->getTemplateArgs().asArray())
            if (Argument.getKind() == TemplateArgument::Type)
              Held.push_back(Argument.getAsType());
      if (Held.empty()) {
        Record.Refused = "an incomplete class";
        return;
      }
      for (const QualType Each : Held)
        Record.Contained.push_back(CFixpoint::keyOf(Each));
    }
    return;
  }
  if (Class->isUnion())
    Record.Kinds |= KindUnion;
  if (Class->isPolymorphic())
    Record.Kinds |= KindPolymorphic;
  bool bTold = true;
  const llvm::SmallVector<QualType, 4> Arguments =
      templateTypeArguments(Class, &bTold);
  if (!bTold) {
    Record.Refused = "a template template argument, or a class in a lambda";
    return;
  }
  if (Class->isLambda())
    Record.Kinds |= KindClosure | KindCallable;
  if (isDefaultViewType(Type, Context) ||
      matchesTypeName(Type, vocabulary().ViewTypes.names(), Context))
    Record.Kinds |= KindView;
  const bool bOwner =
      isOwnerOfAnyKind(Type, Context) || isDeclaredOwnerType(Type, Context);
  if (bOwner)
    Record.Kinds |= KindOwner;
  if (isDeclaredOwnerType(Type, Context))
    Record.Kinds |= KindStableOwner;
  // A handle: an `operator*` or `operator->`; but a class that holds its
  // value itself, declared so (§1.C.6: every overload `DMibReturnsPart()`),
  // which its members and template type arguments describe.
  if (!bOwner &&
      (hasMember(Class, OO_Star, true) || hasMember(Class, OO_Arrow, false)) &&
      !isValueHolder(Class))
    Record.Kinds |= KindHandle;
  if (hasMember(Class, OO_Call, false))
    Record.Kinds |= KindCallable;
  for (const NamedDecl *Each : Class->getVisibleConversionFunctions()) {
    // A conversion function template converts to any function pointer
    // (T2).
    if (isa<FunctionTemplateDecl>(Each->getUnderlyingDecl())) {
      Record.Kinds |= KindCallable;
      continue;
    }
    const auto *Conversion =
        dyn_cast<CXXConversionDecl>(Each->getUnderlyingDecl());
    if (!Conversion)
      continue;
    const QualType To = Conversion->getConversionType();
    if (To->isFunctionPointerType() || To->isFunctionReferenceType() ||
        To->isMemberFunctionPointerType())
      Record.Kinds |= KindCallable;
    else if (const CXXRecordDecl *ToClass = classOf(To.getNonReferenceType()))
      if (ToClass->isLambda() || hasMember(ToClass, OO_Call, false))
        Record.Kinds |= KindCallable;
  }
  if (isCoroutineClass(Class, Type))
    Record.Kinds |= KindCoroutine;
  // What it holds: of an owner its element and key types; of any other
  // class its bases, its by-value members and its template type arguments.
  if (bOwner) {
    llvm::SmallVector<QualType, 4> Held;
    heldTypesOf(Type, Context, Held, elementAliases(), keyAliases());
    for (const QualType Each : Held)
      Record.Contained.push_back(CFixpoint::keyOf(Each));
    return;
  }
  for (const CXXBaseSpecifier &Base : Class->bases())
    Record.Contained.push_back(CFixpoint::keyOf(Base.getType()));
  for (const FieldDecl *Field : Class->fields())
    Record.Contained.push_back(CFixpoint::keyOf(Field->getType()));
  for (const QualType Argument : Arguments)
    Record.Contained.push_back(CFixpoint::keyOf(Argument));
}

// The predicates' steps.

/// Each type of \p Keys as a type.
static llvm::SmallVector<QualType, 4>
typesOf(llvm::ArrayRef<const clang::Type *> Keys) {
  llvm::SmallVector<QualType, 4> Types;
  for (const clang::Type *Key : Keys)
    Types.push_back(QualType(Key, 0));
  return Types;
}

CStep CTypeSummary::CImpl::plainStep(QualType Type) {
  // §3.5: arithmetic, enum, bool, nullptr_t; arrays of plain data; an owner
  // whose element and key types are all plain; a class that isn't
  // polymorphic, has no call operator and no conversion to what isn't
  // plain, whose bases, members and template type arguments are plain.
  const CTypeRecord &Record = record(Type);
  if (!Record.Refused.empty())
    return leaf(false, Record.Refused);
  const uint32_t Kinds = Record.Kinds;
  if (Kinds & KindScalar)
    return leaf(true);
  if (Kinds & (KindPointer | KindFunctionPointer | KindReference))
    return leaf(false, "a pointer or reference");
  if (Kinds & (KindView | KindHandle))
    return leaf(false, "a view or an iterator");
  CStep Step;
  Step.Next = typesOf(Record.Contained);
  if (!(Kinds & KindClass))
    return Step;
  if (Kinds & (KindClosure | KindCallable))
    return leaf(false, "a callable");
  if (Kinds & (KindPolymorphic | KindUnion))
    return leaf(false, "polymorphic or a union");
  const CXXRecordDecl *Class = classOf(Record.Type);
  if (malterlib::intrusiveLink(Class))
    return leaf(false, "a link");
  if ((Kinds & KindOwner) && Record.Contained.empty())
    return leaf(false, "an owner of what can't be told");
  // No pointer of any kind: an owning, shared or weak pointer isn't plain,
  // whatever it points to.
  if (Kinds & KindOwner)
    switch (ownerKindOf(Record.Type, Context)) {
    case EOwnerKind::Shared:
    case EOwnerKind::Weak:
    case EOwnerKind::Unique:
      return leaf(false, "an owning or shared pointer");
    case EOwnerKind::None:
    case EOwnerKind::Buffer:
    case EOwnerKind::SharedBuffer:
      break;
    }
  if (!(Kinds & KindOwner))
    for (const NamedDecl *Each : Class->getVisibleConversionFunctions()) {
      const auto *Conversion =
          dyn_cast<CXXConversionDecl>(Each->getUnderlyingDecl());
      if (!Conversion)
        return leaf(false, "a conversion function template");
      const QualType To = Conversion->getConversionType();
      if (To->isReferenceType() || To->isAnyPointerType())
        return leaf(false, "a conversion to a pointer or reference");
      Step.Next.push_back(To);
    }
  return Step;
}

CStep CTypeSummary::CImpl::callableStep(QualType Type) {
  // §3.4: a callable anywhere in the containment closure.
  const CTypeRecord &Record = record(Type);
  if (!Record.Refused.empty())
    return leaf(true, Record.Refused);
  if (Record.Kinds & KindCallable)
    return leaf(true, "a callable");
  if (Record.Kinds & (KindScalar | KindPointer | KindReference))
    return leaf(false);
  CStep Step;
  Step.Next = typesOf(Record.Contained);
  return Step;
}

CStep CTypeSummary::CImpl::referStep(QualType Type) {
  // §3.4, the can't-refer walk of a by-value result (list F): a pointer,
  // reference, view or iterator that isn't a member declared
  // DMibStaticStorage, held by containment or as an owner's element or key;
  // not a function pointer, nor a by-value member or base of a class
  // declared DMibIntrusiveLink; a static pointer member points to const and
  // its pointee is walked; a conversion function template refuses.
  const CTypeRecord &Record = record(Type);
  if (!Record.Refused.empty())
    return leaf(true, Record.Refused);
  const uint32_t Kinds = Record.Kinds;
  if (Kinds & (KindScalar | KindFunctionPointer))
    return leaf(false);
  if (Kinds & (KindPointer | KindReference))
    return leaf(true, "a pointer or reference");
  if (Kinds & (KindView | KindHandle))
    return leaf(true, "a view or an iterator");
  CStep Step;
  // Only an owner that owns alone owns its data; a shared or weak pointer,
  // a shared buffer refers to what others hold too (T1).
  if (Kinds & KindOwner)
    switch (ownerKindOf(Record.Type, Context)) {
    case EOwnerKind::Shared:
    case EOwnerKind::Weak:
    case EOwnerKind::SharedBuffer:
      return leaf(true, "a shared or weak pointer");
    case EOwnerKind::None:
    case EOwnerKind::Buffer:
    case EOwnerKind::Unique:
      break;
    }
  if (!(Kinds & KindClass) || (Kinds & KindOwner)) {
    Step.Next = typesOf(Record.Contained);
    return Step;
  }
  const CXXRecordDecl *Class = classOf(Record.Type);
  for (const NamedDecl *Each : Class->getVisibleConversionFunctions())
    if (isa<FunctionTemplateDecl>(Each->getUnderlyingDecl()))
      return leaf(true, "a conversion function template");
  for (const CXXBaseSpecifier &Base : Class->bases()) {
    const CXXRecordDecl *BaseClass = classOf(Base.getType());
    if (BaseClass && malterlib::intrusiveLink(BaseClass))
      continue;
    Step.Next.push_back(Base.getType());
  }
  for (const FieldDecl *Field : Class->fields()) {
    const QualType FieldType = Field->getType();
    if (staticStorageArray(Field)) {
      const QualType To =
          Context.getBaseElementType(FieldType)->getPointeeType();
      if (!To.isConstQualified())
        return leaf(true, "a member declared DMibStaticStorage that points "
                          "to what isn't const");
      Step.Next.push_back(To);
      continue;
    }
    if ((FieldType->isPointerType() || FieldType->isReferenceType()) &&
        !FieldType->isFunctionPointerType() &&
        !FieldType->isFunctionReferenceType() &&
        staticStorageOfDeclaration(Field)) {
      if (!FieldType->getPointeeType().isConstQualified())
        return leaf(true, "a member declared DMibStaticStorage that points "
                          "to what isn't const");
      Step.Next.push_back(FieldType->getPointeeType());
      continue;
    }
    if (const CXXRecordDecl *FieldClass = classOf(FieldType);
        FieldClass && malterlib::intrusiveLink(FieldClass))
      continue;
    Step.Next.push_back(FieldType);
  }
  bool bTold = true;
  for (const QualType Argument : templateTypeArguments(Class, &bTold))
    Step.Next.push_back(Argument);
  return Step;
}

CStep CTypeSummary::CImpl::staticStep(QualType Type) {
  // §3.8, the type part (the referent's own const is the query's): every
  // way of leaving it by containment declared safe.
  const CTypeRecord &Record = record(Type);
  if (!Record.Refused.empty())
    return leaf(false, Record.Refused);
  const uint32_t Kinds = Record.Kinds;
  if (Kinds & (KindScalar | KindFunctionPointer))
    return leaf(true);
  if (Kinds & (KindPointer | KindReference))
    return leaf(false, "a pointer or reference not declared DMibStaticStorage");
  if (const auto *Atomic = Record.Type->getAs<AtomicType>())
    if (Atomic->getValueType()->isPointerType())
      return leaf(false, "an atomic of a pointer");
  CStep Step;
  if (!(Kinds & KindClass)) {
    Step.Next = typesOf(Record.Contained);
    return Step;
  }
  if (Kinds & (KindOwner | KindView | KindHandle))
    return leaf(false, "an owner, a view or an iterator");
  if (Kinds & KindUnion)
    return leaf(false, "a union");
  const CXXRecordDecl *Class = classOf(Record.Type);
  const std::string ClassName = Class->getQualifiedNameAsString();
  for (const CXXBaseSpecifier &Base : Class->bases()) {
    const CXXRecordDecl *BaseClass = classOf(Base.getType());
    if (BaseClass && malterlib::intrusiveLink(BaseClass))
      continue;
    Step.Next.push_back(Base.getType());
  }
  for (const FieldDecl *Field : Class->fields()) {
    const QualType FieldType = Field->getType();
    const std::string Member = ClassName + "::" + Field->getNameAsString();
    if (Field->isMutable() && !FieldType->isArithmeticType() &&
        !FieldType->isEnumeralType())
      return leaf(false, Member + ": a mutable member");
    if (staticStorageArray(Field)) {
      const QualType To =
          Context.getBaseElementType(FieldType)->getPointeeType();
      if (!To.isConstQualified())
        return leaf(false, Member + ": DMibStaticStorage to what isn't const");
      Step.Next.push_back(To);
      continue;
    }
    if (FieldType->isPointerType() || FieldType->isReferenceType() ||
        FieldType->isMemberPointerType()) {
      if (FieldType->isFunctionPointerType() ||
          FieldType->isFunctionReferenceType() ||
          FieldType->isMemberFunctionPointerType())
        continue;
      if (!staticStorageOfDeclaration(Field))
        return leaf(false, Member +
                               ": a pointer or reference member not declared "
                               "DMibStaticStorage");
      if (!FieldType->getPointeeType().isConstQualified())
        return leaf(false, Member + ": DMibStaticStorage to what isn't const");
      Step.Next.push_back(FieldType->getPointeeType());
      continue;
    }
    if (const CXXRecordDecl *FieldClass = classOf(FieldType);
        FieldClass && malterlib::intrusiveLink(FieldClass))
      continue;
    Step.Next.push_back(FieldType);
  }
  bool bTold = true;
  for (const QualType Argument : templateTypeArguments(Class, &bTold))
    Step.Next.push_back(Argument);
  // Its virtual functions, also those of the link bases and members whose
  // data is exempt: what each gives can't carry what isn't static, none is
  // C variadic, and none of its parameters can refer or hold a callable.
  llvm::SmallVector<const CXXMethodDecl *, 8> Virtuals;
  for (const CXXMethodDecl *Method : Class->methods())
    if (Method->isVirtual())
      Virtuals.push_back(Method);
  llvm::SmallVector<const CXXRecordDecl *, 4> Links;
  for (const CXXBaseSpecifier &Base : Class->bases())
    if (const CXXRecordDecl *BaseClass = classOf(Base.getType());
        BaseClass && malterlib::intrusiveLink(BaseClass))
      Links.push_back(BaseClass);
  for (const FieldDecl *Field : Class->fields())
    if (const CXXRecordDecl *FieldClass = classOf(Field->getType());
        FieldClass && malterlib::intrusiveLink(FieldClass))
      Links.push_back(FieldClass);
  for (unsigned iLink = 0; iLink < Links.size(); ++iLink) {
    for (const CXXMethodDecl *Method : Links[iLink]->methods())
      if (Method->isVirtual())
        Virtuals.push_back(Method);
    for (const CXXBaseSpecifier &Base : Links[iLink]->bases())
      if (const CXXRecordDecl *BaseClass = classOf(Base.getType()))
        Links.push_back(BaseClass);
  }
  for (const CXXMethodDecl *Method : Virtuals) {
    if (Method->isVariadic())
      return leaf(false, Method->getQualifiedNameAsString() +
                             ": a virtual function that is C variadic");
    const std::string Function = Method->getQualifiedNameAsString();
    const QualType Result = Method->getReturnType();
    const bool bResult =
        Result->isVoidType() || Result->isArithmeticType() ||
        Result->isEnumeralType() ||
        ((Result->isPointerType() || Result->isReferenceType()) &&
         (Result->getPointeeType()->isFunctionType() ||
          staticStorageOfDeclaration(Method))) ||
        Result->isFunctionPointerType() ||
        (!Result->isPointerType() && !Result->isReferenceType() &&
         !Refer.answer(Result, nullptr));
    if (!bResult)
      return leaf(false, Function + ": a virtual function whose result can "
                                    "refer to what isn't static");
    for (const ParmVarDecl *Parameter : Method->parameters()) {
      QualType Given = Parameter->getType().getNonReferenceType();
      while (Given->isPointerType())
        Given = Given->getPointeeType();
      Given = Given.getUnqualifiedType();
      if (Refer.answer(Given, nullptr) || Callable.answer(Given, nullptr))
        return leaf(false, Function + ": a virtual function with a parameter "
                                      "that can refer or hold a callable");
    }
  }
  return Step;
}

// Containment, holding, relations.

const llvm::DenseSet<const clang::Type *> &
CTypeSummary::CImpl::closure(QualType Type) {
  const clang::Type *Key = CFixpoint::keyOf(Type);
  auto &Slot = Closures[Key];
  if (Slot)
    return *Slot;
  Slot = std::make_unique<llvm::DenseSet<const clang::Type *>>();
  llvm::SmallVector<const clang::Type *, 16> Work;
  for (const clang::Type *Each : record(Type).Contained)
    Work.push_back(Each);
  llvm::DenseSet<const clang::Type *> Found;
  while (!Work.empty()) {
    const clang::Type *At = Work.pop_back_val();
    if (!Found.insert(At).second)
      continue;
    for (const clang::Type *Each : record(QualType(At, 0)).Contained)
      Work.push_back(Each);
  }
  *Closures[Key] = std::move(Found);
  return *Closures[Key];
}

bool CTypeSummary::CImpl::canHold(QualType Holder, QualType Held,
                                  llvm::DenseSet<const clang::Type *> &Visited) {
  const clang::Type *HolderKey = CFixpoint::keyOf(Holder);
  const clang::Type *HeldKey = CFixpoint::keyOf(Held);
  if (HolderKey == HeldKey)
    return true;
  if (!Visited.insert(HolderKey).second)
    return false;
  llvm::SmallVector<const clang::Type *, 16> Types{HolderKey};
  for (const clang::Type *Each : closure(Holder))
    Types.push_back(Each);
  for (const clang::Type *Each : Types) {
    if (Each == HeldKey)
      return true;
    const CTypeRecord &Record = record(QualType(Each, 0));
    if (!Record.Refused.empty() || (Record.Kinds & (KindView | KindHandle)))
      return true;
    if (!(Record.Kinds & (KindPointer | KindReference)))
      continue;
    const QualType Pointee = Record.Type->getPointeeType();
    if (Pointee.isNull() || Pointee->isVoidType() ||
        Pointee->isCharType() || Pointee->isIncompleteType())
      return true;
    // A polymorphic class that isn't final can be of a derived class that
    // holds anything (T4).
    if (const CXXRecordDecl *Pointed = classOf(Pointee);
        Pointed && Pointed->isPolymorphic() && !Pointed->hasAttr<FinalAttr>())
      return true;
    const CXXRecordDecl *PointeeClass = classOf(Pointee);
    const CXXRecordDecl *HeldClass = classOf(Held);
    if (PointeeClass && HeldClass &&
        (PointeeClass == HeldClass || PointeeClass->isDerivedFrom(HeldClass) ||
         HeldClass->isDerivedFrom(PointeeClass)))
      return true;
    if (canHold(Pointee, Held, Visited))
      return true;
  }
  return false;
}

// Operations.

COperation CTypeSummary::CImpl::operation(const CXXRecordDecl *Class,
                                          bool bMove, bool bAssignment) {
  COperation Result;
  for (const CXXMethodDecl *Method : Class->methods()) {
    const auto *Constructor = dyn_cast<CXXConstructorDecl>(Method);
    const bool bIs =
        bAssignment ? (bMove ? Method->isMoveAssignmentOperator()
                             : Method->isCopyAssignmentOperator())
                    : (Constructor && (bMove ? Constructor->isMoveConstructor()
                                             : Constructor->isCopyConstructor()));
    if (!bIs)
      continue;
    Result.Declaration = Method;
    if (Method->isDeleted())
      Result.Kind = EOperationKind::Deleted;
    else if (Method->isImplicit())
      Result.Kind = EOperationKind::Implicit;
    else if (Method->isDefaulted() || Method->isExplicitlyDefaulted())
      Result.Kind = EOperationKind::Defaulted;
    else if (Method->isDefined())
      Result.Kind = EOperationKind::Written;
    else
      Result.Kind = EOperationKind::Undefined;
    break;
  }
  if (!Result.Declaration) {
    const bool bNeeded =
        bAssignment ? (bMove ? Class->needsImplicitMoveAssignment()
                             : Class->needsImplicitCopyAssignment())
                    : (bMove ? Class->needsImplicitMoveConstructor()
                             : Class->needsImplicitCopyConstructor());
    if (!bNeeded) {
      // A move that doesn't exist copies; a copy that doesn't exist is
      // deleted.
      if (bMove) {
        Result = operation(Class, false, bAssignment);
        if (Result.Effect != EOperationEffect::Deleted)
          Result.Effect = EOperationEffect::Stops;
        Result.Kind = EOperationKind::NotDeclared;
        return Result;
      }
      Result.Kind = EOperationKind::Deleted;
      Result.Effect = EOperationEffect::Deleted;
      return Result;
    }
    Result.Kind = EOperationKind::NotDeclared;
  }
  switch (Result.Kind) {
  case EOperationKind::Deleted:
    Result.Effect = EOperationEffect::Deleted;
    return Result;
  case EOperationKind::Written:
  case EOperationKind::Undefined:
    Result.Effect = EOperationEffect::Opaque;
    return Result;
  case EOperationKind::NotDeclared:
  case EOperationKind::Implicit:
  case EOperationKind::Defaulted:
    break;
  }
  if (Class->isTriviallyCopyable()) {
    Result.Effect = EOperationEffect::Trivial;
    return Result;
  }
  // Memberwise, unless a subobject's operation stops it: a move that copies
  // (a const member, a member without a move), a written one, a deleted one.
  Result.Effect = EOperationEffect::Memberwise;
  auto Subobject = [&](QualType Type) {
    if (bMove && Type.isConstQualified() && !Type->isReferenceType())
      return EOperationEffect::Stops;
    const ArrayType *Array = Context.getAsArrayType(Type);
    while (Array) {
      Type = Array->getElementType();
      Array = Context.getAsArrayType(Type);
    }
    const CXXRecordDecl *Sub = classOf(Type);
    if (!Sub)
      return EOperationEffect::Trivial;
    // An owner of OwnerTypes is always moved from.
    if (bMove && ownerKindOf(Type, Context) != EOwnerKind::None)
      return EOperationEffect::Memberwise;
    const COperation Of = operation(Sub, bMove, bAssignment);
    return Of.Effect;
  };
  for (const CXXBaseSpecifier &Base : Class->bases())
    switch (Subobject(Base.getType())) {
    case EOperationEffect::Trivial:
    case EOperationEffect::Memberwise:
      break;
    case EOperationEffect::Stops:
    case EOperationEffect::Opaque:
    case EOperationEffect::Deleted:
      Result.Effect = EOperationEffect::Stops;
    }
  for (const FieldDecl *Field : Class->fields())
    switch (Subobject(Field->getType())) {
    case EOperationEffect::Trivial:
    case EOperationEffect::Memberwise:
      break;
    case EOperationEffect::Stops:
    case EOperationEffect::Opaque:
    case EOperationEffect::Deleted:
      Result.Effect = EOperationEffect::Stops;
    }
  return Result;
}

// The summary.

CTypeSummary::CTypeSummary(ASTContext &Context,
                           llvm::ArrayRef<std::string> FutureTypes)
    : Impl(std::make_unique<CImpl>(Context, FutureTypes)) {}

CTypeSummary::~CTypeSummary() = default;

const CTypeRecord &CTypeSummary::of(QualType Type) {
  return Impl->record(Type);
}

bool CTypeSummary::plainData(QualType Type) {
  return Impl->Plain.answer(Type.getNonReferenceType(), nullptr) &&
         !Type->isReferenceType();
}

bool CTypeSummary::holdsCallable(QualType Type) {
  return Impl->Callable.answer(Type, nullptr);
}

bool CTypeSummary::canRefer(QualType Type) {
  return Impl->Refer.answer(Type, nullptr);
}

bool CTypeSummary::canHold(QualType Holder, QualType Held) {
  const QualType From = Holder.getNonReferenceType();
  const QualType To = Held.getNonReferenceType();
  const auto [It, bNew] = Impl->Holds.try_emplace(
      {CFixpoint::keyOf(From), CFixpoint::keyOf(To)}, false);
  if (!bNew)
    return It->second;
  llvm::DenseSet<const clang::Type *> Visited;
  const bool bHolds = Impl->canHold(From, To, Visited);
  Impl->Holds[{CFixpoint::keyOf(From), CFixpoint::keyOf(To)}] = bHolds;
  return bHolds;
}

bool CTypeSummary::relatedTo(QualType Type, QualType Entry) {
  if (CFixpoint::keyOf(Type) == CFixpoint::keyOf(Entry))
    return true;
  const CXXRecordDecl *Of = Impl->classOf(Type);
  const CXXRecordDecl *To = Impl->classOf(Entry);
  return Of && To && (Of->isDerivedFrom(To) || To->isDerivedFrom(Of));
}

bool CTypeSummary::canGiveBack(QualType Argument, QualType Entry) {
  // §3.4: the argument's own type, or anything it holds by containment,
  // owners' elements and keys at any depth included, is related to the
  // entry or a pointer to such; or it isn't plain data.
  const QualType Own = Argument.getNonReferenceType();
  llvm::SmallVector<QualType, 8> Types{Own};
  for (const clang::Type *Each : Impl->closure(Own))
    Types.push_back(QualType(Each, 0));
  for (const QualType Each : Types) {
    if (relatedTo(Each, Entry))
      return true;
    if (Each->isPointerType() && relatedTo(Each->getPointeeType(), Entry))
      return true;
  }
  return !plainData(Own);
}

bool CTypeSummary::deeplyStatic(QualType Referent, std::string *Why) {
  if (!Referent.isConstQualified()) {
    if (Why)
      *Why = "the referent isn't const";
    return false;
  }
  std::string Reason;
  const bool bStatic = Impl->Static.answer(Referent, &Reason);
  if (Why)
    *Why = bStatic ? std::string() : Reason;
  return bStatic;
}

std::string CTypeSummary::whyNotPlain(QualType Type) {
  std::string Why;
  Impl->Plain.answer(Type.getNonReferenceType(), &Why);
  return Type->isReferenceType() ? std::string("a reference") : Why;
}

std::string CTypeSummary::whyCallable(QualType Type) {
  std::string Why;
  Impl->Callable.answer(Type, &Why);
  return Why;
}

std::string CTypeSummary::whyRefers(QualType Type) {
  std::string Why;
  Impl->Refer.answer(Type, &Why);
  return Why;
}

const llvm::DenseSet<const clang::Type *> &CTypeSummary::containmentOf(QualType Type) {
  return Impl->closure(Type);
}

bool CTypeSummary::isTrustedHandle(QualType Type) {
  if (Type.isNull())
    return false;
  return Impl->trusted(Type) != nullptr;
}

void CTypeSummary::trustedHandleElements(
    QualType Type, llvm::SmallVectorImpl<QualType> &Elements) {
  if (Type.isNull())
    return;
  const auto Found = Impl->TrustedElements.find(Impl->trusted(Type));
  if (Found != Impl->TrustedElements.end())
    Elements.append(Found->second.begin(), Found->second.end());
}

bool CTypeSummary::givesTrustedHandle(const CXXMethodDecl *Method) {
  if (!Method || !isIteratorAccessorName(Method))
    return false;
  const QualType Owner = Impl->Context.getCanonicalTagType(Method->getParent());
  if (!isOwnerOfAnyKind(Owner, Impl->Context) &&
      !isDeclaredOwnerType(Owner, Impl->Context))
    return false;
  return isTrustedHandle(Method->getReturnType().getNonReferenceType());
}

unsigned CTypeSummary::valueHolderClasses() const {
  return Impl->ValueHolders.size();
}

bool CTypeSummary::isIteratorOf(QualType Type, QualType Owner) {
  const CXXRecordDecl *OwnerClass = Impl->classOf(Owner.getNonReferenceType());
  if (!OwnerClass)
    return false;
  const clang::Type *Key = CFixpoint::keyOf(Type);
  for (const char *Name : {"begin", "end", "cbegin", "cend", "f_GetIterator"}) {
    llvm::SmallVector<const NamedDecl *, 2> Found;
    lookupMember(OwnerClass, &Impl->Context.Idents.get(Name),
                 /*NonStatic=*/true, Found);
    for (const NamedDecl *Each : Found)
      if (const auto *Function =
              dyn_cast<FunctionDecl>(Each->getUnderlyingDecl()))
        if (CFixpoint::keyOf(Function->getReturnType()) == Key)
          return true;
  }
  // A class it declares that can be dereferenced.
  const CXXRecordDecl *Class = Impl->classOf(Type);
  if (!Class)
    return false;
  for (const DeclContext *At = Class->getDeclContext(); At;
       At = At->getParent())
    if (const auto *Enclosing = dyn_cast<CXXRecordDecl>(At)) {
      if (Enclosing->getCanonicalDecl() == OwnerClass->getCanonicalDecl())
        return is(Type, KindHandle);
      if (const auto *Pattern = OwnerClass->getTemplateInstantiationPattern();
          Pattern && Enclosing->getCanonicalDecl() == Pattern->getCanonicalDecl())
        return is(Type, KindHandle);
    }
  return false;
}

EAccessor CTypeSummary::accessorOf(const CXXMethodDecl *Method,
                                   QualType Owner) {
  // §3.6: iterating decided first, by name; then the accessor of an entry:
  // the result a pointer or reference to an element (or a key) type or an
  // iterator of the owner, const or with a const twin, not C variadic, not
  // virtual unless final, and no argument that can give anything back.
  if (!Method || !is(Owner, KindOwner))
    return EAccessor::None;
  if (const IdentifierInfo *Name = Method->getIdentifier()) {
    const StringRef Text = Name->getName();
    if (Text == "begin" || Text == "end" || Text == "cbegin" ||
        Text == "cend" || Text == "rbegin" || Text == "rend" ||
        Text == "crbegin" || Text == "crend" ||
        Text.starts_with("f_GetIterator") ||
        Text.starts_with("f_GetReverseIterator"))
      return EAccessor::Iterating;
  }
  if (Method->isVariadic())
    return EAccessor::None;
  if (Method->isVirtual() && !Method->hasAttr<FinalAttr>() &&
      !Method->getParent()->hasAttr<FinalAttr>())
    return EAccessor::None;
  if (!Method->isConst() && !hasConstTwin(Method, Impl->Context))
    return EAccessor::None;
  llvm::SmallVector<QualType, 4> Elements;
  elementTypesOf(Owner.getNonReferenceType(), Impl->Context, Elements,
                 nullptr, elementAliases(), keyAliases());
  llvm::SmallVector<QualType, 4> Held;
  heldTypesOf(Owner.getNonReferenceType(), Impl->Context, Held,
              elementAliases(), keyAliases());
  for (const ParmVarDecl *Parameter : Method->parameters())
    for (const QualType Element : Elements)
      if (canGiveBack(Parameter->getType(), Element))
        return EAccessor::None;
  const QualType Result = Method->getReturnType();
  if (Result->isPointerType() || Result->isReferenceType()) {
    const clang::Type *Given = CFixpoint::keyOf(Result->getPointeeType());
    for (const QualType Element : Elements)
      if (CFixpoint::keyOf(Element) == Given)
        return EAccessor::Element;
    for (const QualType Key : Held)
      if (CFixpoint::keyOf(Key) == Given)
        return EAccessor::Key;
  }
  if (isIteratorOf(Result.getNonReferenceType(), Owner))
    return EAccessor::Element;
  return EAccessor::None;
}

bool CTypeSummary::notReplaceable(const CXXRecordDecl *Class) {
  // §3.7, by what clang computed for the class: every copy assignment, move
  // assignment and move constructor deleted or not there (one not declared
  // yet counts as usable), and no copy constructor that can change its
  // source.
  if (!Class || !Class->hasDefinition())
    return false;
  Class = Class->getDefinition();
  if (Class->needsImplicitCopyAssignment() ||
      Class->needsImplicitMoveAssignment() ||
      Class->needsImplicitMoveConstructor())
    return false;
  if (Class->needsImplicitCopyConstructor() &&
      !Class->implicitCopyConstructorHasConstParam())
    return false;
  for (const CXXMethodDecl *Method : Class->methods()) {
    const auto *Constructor = dyn_cast<CXXConstructorDecl>(Method);
    unsigned Qualifiers = 0;
    const bool bReplaces =
        Method->isCopyAssignmentOperator() ||
        Method->isMoveAssignmentOperator() ||
        (Constructor && Constructor->isMoveConstructor()) ||
        (Constructor && Constructor->isCopyConstructor(Qualifiers) &&
         !(Qualifiers & Qualifiers::Const));
    if (bReplaces && !Method->isDeleted())
      return false;
    // Another assignment (`operator=(int *)`): one whose body is visible is
    // judged in that body; one without can't be, so it replaces (T3).
    if (!bReplaces && Method->getOverloadedOperator() == OO_Equal &&
        !Method->isDeleted() && !Method->isDefined())
      return false;
  }
  for (const Decl *Member : Class->decls()) {
    // A constructor template that can take the class's own object, an
    // assignment template: judged in a visible body; without one, it
    // replaces.
    if (const auto *Template = dyn_cast<FunctionTemplateDecl>(Member)) {
      const FunctionDecl *Function = Template->getTemplatedDecl();
      if (Function->isDeleted() || Function->isDefined())
        continue;
      if (Function->getOverloadedOperator() == OO_Equal)
        return false;
      if (isa<CXXConstructorDecl>(Function) && Function->getNumParams() > 0 &&
          Function->getMinRequiredArguments() <= 1) {
        const QualType First = Function->getParamDecl(0)->getType();
        if (First->isReferenceType() &&
            First->getPointeeType()->isTemplateTypeParmType() &&
            !First->getPointeeType().isConstQualified())
          return false;
      }
      continue;
    }
    // `using Base::operator=`: the base's assignments, judged as the base's
    // (an implicit or defaulted one, or one without a visible body,
    // replaces).
    const auto *Using = dyn_cast<UsingDecl>(Member);
    if (!Using ||
        Using->getNameInfo().getName().getCXXOverloadedOperator() != OO_Equal)
      continue;
    bool bShadows = false;
    for (const UsingShadowDecl *Shadow : Using->shadows()) {
      bShadows = true;
      const auto *Method =
          dyn_cast<CXXMethodDecl>(Shadow->getTargetDecl()->getAsFunction());
      if (!Method || Method->isDeleted())
        continue;
      if (Method->isImplicit() || Method->isDefaulted() || !Method->isDefined())
        return false;
    }
    if (!bShadows)
      if (const auto *Base = Using->getQualifier().getAsRecordDecl())
        if (const auto *BaseClass = dyn_cast<CXXRecordDecl>(Base);
            BaseClass && BaseClass->hasDefinition() &&
            (BaseClass->getDefinition()->needsImplicitCopyAssignment() ||
             BaseClass->getDefinition()->needsImplicitMoveAssignment()))
          return false;
  }
  return true;
}

bool CTypeSummary::notReplaceableDownTo(const CXXRecordDecl *Derived,
                                        const CXXRecordDecl *Base) {
  if (!Derived || !Base || !Derived->hasDefinition())
    return false;
  Derived = Derived->getDefinition();
  if (!notReplaceable(Derived))
    return false;
  if (Derived->getCanonicalDecl() == Base->getCanonicalDecl())
    return true;
  // Every base it is reached through.
  bool bReached = false;
  for (const CXXBaseSpecifier &Specifier : Derived->bases()) {
    const CXXRecordDecl *Next = Impl->classOf(Specifier.getType());
    if (!Next ||
        (Next->getCanonicalDecl() != Base->getCanonicalDecl() &&
         !Next->isDerivedFrom(Base)))
      continue;
    bReached = true;
    if (!notReplaceableDownTo(Next, Base))
      return false;
  }
  return bReached;
}

bool CTypeSummary::intrusiveLink(const CXXRecordDecl *Class) {
  return Class && malterlib::intrusiveLink(Class);
}

bool CTypeSummary::intrusiveCollection(const CXXRecordDecl *Class) {
  return Class && malterlib::intrusiveCollection(Class);
}

const CHolderOperations &
CTypeSummary::operationsOf(const CXXRecordDecl *Class) {
  auto &Slot = Impl->Operations[Class];
  if (!Slot) {
    Slot = std::make_unique<CHolderOperations>();
    if (Class && Class->hasDefinition()) {
      const CXXRecordDecl *Defined = Class->getDefinition();
      Slot->CopyConstructor = Impl->operation(Defined, false, false);
      Slot->MoveConstructor = Impl->operation(Defined, true, false);
      Slot->CopyAssignment = Impl->operation(Defined, false, true);
      Slot->MoveAssignment = Impl->operation(Defined, true, true);
    }
  }
  return *Slot;
}

CCopiesOfEntries CTypeSummary::copiesOfEntries(const CXXRecordDecl *Collection,
                                               QualType Element) {
  CCopiesOfEntries Result;
  if (!Collection || !Collection->hasDefinition())
    return Result;
  Collection = Collection->getDefinition();
  // (2) It holds the element, or a related class, by value in its own
  // fields and bases.
  auto HoldsElement = [&](QualType Type) {
    if (relatedTo(Type, Element))
      return true;
    for (const clang::Type *Each : containmentOf(Type))
      if (relatedTo(QualType(Each, 0), Element))
        return true;
    return false;
  };
  for (const CXXBaseSpecifier &Base : Collection->bases())
    Result.bHoldsByValue |= HoldsElement(Base.getType());
  for (const FieldDecl *Field : Collection->fields())
    Result.bHoldsByValue |= HoldsElement(Field->getType());
  // (1) The keys: template type arguments by value at the top level that
  // are the element or related, unless the template as written declares
  // an element alias (value_type, mapped_type, element_type, Malterlib's
  // CData, CValue, CChar: ElementTypeAliases) a pointer to the parameter the
  // argument is given for.
  const auto *Specialization =
      dyn_cast<ClassTemplateSpecializationDecl>(Collection);
  if (!Specialization)
    return Result;
  const CXXRecordDecl *Pattern =
      Specialization->getSpecializedTemplate()->getTemplatedDecl();
  if (auto *Partial = Specialization->getSpecializedTemplateOrPartial()
                          .dyn_cast<ClassTemplatePartialSpecializationDecl *>())
    Pattern = Partial;
  llvm::SmallVector<unsigned, 2> Exempt;
  llvm::SmallVector<const clang::Type *, 2> Aliases;
  for (const Decl *Member : Pattern->decls()) {
    const auto *Alias = dyn_cast<TypedefNameDecl>(Member);
    if (!Alias || !Alias->getIdentifier())
      continue;
    const StringRef Name = Alias->getName();
    if (!llvm::is_contained(elementAliases(), Name))
      continue;
    const QualType Written = Alias->getUnderlyingType();
    if (const auto *Pointer = Written->getAs<PointerType>())
      if (const auto *Parameter =
              Pointer->getPointeeType()->getAs<TemplateTypeParmType>())
        Exempt.push_back(Parameter->getIndex());
    if (Name == "value_type")
      Aliases.push_back(Written.getCanonicalType().getTypePtr());
  }
  // Aliases that disagree across bases make no valid pointer form.
  for (const CXXBaseSpecifier &Base : Collection->bases())
    if (const CXXRecordDecl *BaseClass = Impl->classOf(Base.getType()))
      for (const Decl *Member : BaseClass->decls())
        if (const auto *Alias = dyn_cast<TypedefNameDecl>(Member);
            Alias && Alias->getIdentifier() &&
            Alias->getName() == "value_type" && !Aliases.empty() &&
            Alias->getUnderlyingType().getCanonicalType().getTypePtr() !=
                Aliases.front() &&
            !Alias->getUnderlyingType()->isDependentType())
          Result.bValid = false;
  const TemplateArgumentList &Arguments = Specialization->getTemplateArgs();
  for (unsigned iArgument = 0; iArgument < Arguments.size(); ++iArgument) {
    const TemplateArgument &Argument = Arguments[iArgument];
    if (Argument.getKind() != TemplateArgument::Type)
      continue;
    const QualType Given = Argument.getAsType();
    if (Given->isPointerType() || Given->isReferenceType() ||
        !relatedTo(Given, Element))
      continue;
    if (llvm::is_contained(Exempt, iArgument))
      continue;
    Result.Keys.push_back(Given);
  }
  return Result;
}

bool CTypeSummary::hasConstSlotMember(const CXXRecordDecl *Collection,
                                      QualType Element) {
  if (!Collection || !Collection->hasDefinition())
    return false;
  const clang::Type *Entry = CFixpoint::keyOf(Element);
  llvm::SmallVector<const CXXRecordDecl *, 4> Work{Collection->getDefinition()};
  llvm::DenseSet<const CXXRecordDecl *> Seen;
  while (!Work.empty()) {
    const CXXRecordDecl *Class = Work.pop_back_val();
    if (!Class || !Seen.insert(Class).second)
      continue;
    for (const CXXMethodDecl *Method : Class->methods()) {
      if (!Method->isConst())
        continue;
      const QualType Result = Method->getReturnType();
      if (!Result->isLValueReferenceType() && !Result->isPointerType())
        continue;
      // A slot that can be changed: `T *&`, `T **`.
      const QualType Slot = Result->getPointeeType();
      if (!Slot.isConstQualified() && Slot->isPointerType() &&
          CFixpoint::keyOf(Slot->getPointeeType()) == Entry)
        return true;
    }
    for (const CXXBaseSpecifier &Base : Class->bases())
      Work.push_back(Impl->classOf(Base.getType()));
  }
  return false;
}

llvm::StringRef operationKindName(EOperationKind Kind) {
  switch (Kind) {
  case EOperationKind::NotDeclared:
    return "not-declared";
  case EOperationKind::Deleted:
    return "deleted";
  case EOperationKind::Implicit:
    return "implicit";
  case EOperationKind::Defaulted:
    return "defaulted";
  case EOperationKind::Written:
    return "written";
  case EOperationKind::Undefined:
    return "undefined";
  }
  return "?";
}

llvm::StringRef operationEffectName(EOperationEffect Effect) {
  switch (Effect) {
  case EOperationEffect::Trivial:
    return "trivial";
  case EOperationEffect::Memberwise:
    return "memberwise";
  case EOperationEffect::Stops:
    return "stops";
  case EOperationEffect::Opaque:
    return "opaque";
  case EOperationEffect::Deleted:
    return "deleted";
  }
  return "?";
}

void CTypeSummary::dump(QualType Type, llvm::raw_ostream &Out) {
  const CTypeRecord &Record = of(Type);
  Out << "  kinds:";
  static constexpr std::pair<ETypeKind, const char *> Names[] = {
      {KindScalar, "scalar"},       {KindPointer, "pointer"},
      {KindFunctionPointer, "function-pointer"},
      {KindReference, "reference"}, {KindArray, "array"},
      {KindClass, "class"},         {KindUnion, "union"},
      {KindHandle, "handle"},       {KindView, "view"},
      {KindOwner, "owner"},         {KindStableOwner, "stable-owner"},
      {KindClosure, "closure"},     {KindCallable, "callable"},
      {KindCoroutine, "coroutine"}, {KindPolymorphic, "polymorphic"}};
  for (const auto &[Kind, Name] : Names)
    if (Record.Kinds & Kind)
      Out << " " << Name;
  Out << "\n";
  if (!Record.Refused.empty())
    Out << "  refused: " << Record.Refused << "\n";
  std::vector<std::string> Held;
  for (const clang::Type *Each : containmentOf(Type))
    Held.push_back(QualType(Each, 0).getAsString());
  llvm::sort(Held);
  Out << "  holds:";
  for (const std::string &Each : Held)
    Out << " " << Each << ";";
  Out << "\n";
  auto YesNo = [](bool b) { return b ? "yes" : "no"; };
  Out << "  plain-data: " << YesNo(plainData(Type)) << "\n";
  Out << "  holds-callable: " << YesNo(holdsCallable(Type)) << "\n";
  Out << "  can-refer: " << YesNo(canRefer(Type)) << "\n";
  std::string Why;
  const bool bStatic =
      deeplyStatic(Type.getNonReferenceType().withConst(), &Why);
  Out << "  deeply-static: " << YesNo(bStatic);
  if (!bStatic)
    Out << " (" << Why << ")";
  Out << "\n";
  if (const CXXRecordDecl *Class = Impl->classOf(Type)) {
    Out << "  not-replaceable: " << YesNo(notReplaceable(Class)) << "\n";
    const CHolderOperations &Operations = operationsOf(Class);
    auto Print = [&](const char *Name, const COperation &Operation) {
      Out << " " << Name << " " << operationKindName(Operation.Kind) << "/"
          << operationEffectName(Operation.Effect) << ";";
    };
    Out << "  operations:";
    Print("copy-constructor", Operations.CopyConstructor);
    Print("move-constructor", Operations.MoveConstructor);
    Print("copy-assignment", Operations.CopyAssignment);
    Print("move-assignment", Operations.MoveAssignment);
    Out << "\n";
  }
}

} // namespace clang::tidy::malterlib::flow
