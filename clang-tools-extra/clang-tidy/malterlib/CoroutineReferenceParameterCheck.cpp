//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "CoroutineReferenceParameterCheck.h"
#include "../utils/OptionsUtils.h"
#include "ActorAnnotations.h"
#include "CoroutineUtils.h"
#include "NamingUtils.h"
#include "RunsToCompletion.h"
#include "StorageModel.h"
#include "clang/AST/ASTContext.h"
#include "clang/AST/ASTLambda.h"
#include "clang/AST/DeclTemplate.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"

using namespace clang::ast_matchers;

namespace clang::tidy::malterlib {

CoroutineReferenceParameterCheck::CoroutineReferenceParameterCheck(
    StringRef Name, ClangTidyContext *Context)
    : MalterlibCheck(Name, Context),
      ViewTypes(utils::options::parseStringList(
          listOption("ViewTypes", CVocabulary::builtIn("ViewTypes")))),
      CheckPointers(boolOption("CheckPointers", true)) {}

void CoroutineReferenceParameterCheck::storeCheckOptions(
    ClangTidyOptions::OptionMap &Opts) {
  Options.store(Opts, "ViewTypes",
                utils::options::serializeStringList(ViewTypes));
  Options.store(Opts, "CheckPointers", CheckPointers);
}

void CoroutineReferenceParameterCheck::registerMatchers(MatchFinder *Finder) {
  Finder->addMatcher(functionDecl(isDefinition()).bind("function"), this);
  // Lambda call operators are reached through their expressions.
  Finder->addMatcher(lambdaExpr().bind("lambda"), this);
}

bool CoroutineReferenceParameterCheck::isViewType(
    QualType Type, const ASTContext &Context) const {
  return matchesTypeName(Type, ViewTypes, Context);
}

/// Whether \p Type points or refers to an object that coroutines may use like
/// `this`: of an actor, its internals, or a class that allows it.
static bool refersToSafeThisClass(QualType Type) {
  const QualType Pointee = Type->isReferenceType() || Type->isPointerType()
                               ? Type->getPointeeType()
                               : QualType();
  return !Pointee.isNull() &&
         isKnownSafeThisClass(Pointee->getAsCXXRecordDecl());
}

/// Whether \p Type points or refers to an object that coroutines may use like
/// `this`: of an actor, its internals, or a class that allows it.
static bool refersToSafeThisClass(QualType Type);

namespace {
/// Why the referent of a parameter declared `DMibStaticStorage` isn't deeply
/// static (deeplyStatic): the first member on the way, of which record, and
/// what about it.
struct CNotStatic {
  const NamedDecl *Member = nullptr;
  const RecordDecl *Of = nullptr;
  StringRef Why;
};
} // namespace

/// The template type arguments of \p Record, a class template
/// specialization, packs expanded.
static llvm::SmallVector<QualType, 4>
templateTypeArguments(const CXXRecordDecl *Record) {
  llvm::SmallVector<QualType, 4> Types;
  TCRecursive<void(const TemplateArgument &)> Add =
      [&](const TemplateArgument &Argument) {
        if (Argument.getKind() == TemplateArgument::Type)
          Types.push_back(Argument.getAsType());
        else if (Argument.getKind() == TemplateArgument::Pack)
          for (const TemplateArgument &Each : Argument.pack_elements())
            Add(Each);
      };
  // Its own, and those of every class template specialization it is nested
  // in, which it answers for too (round 328).
  for (const DeclContext *Context = Record; Context;
       Context = Context->getParent())
    if (const auto *Specialization =
            dyn_cast<ClassTemplateSpecializationDecl>(Context))
      for (const TemplateArgument &Argument :
           Specialization->getTemplateArgs().asArray())
        Add(Argument);
  return Types;
}

/// Whether what a parameter declared `DMibStaticStorage` refers to, of type
/// \p Type, is deeply static by its type (VERIFY-GRAMMAR F), the analog of
/// `T: 'static`: const, and every way of leaving it by containment declared
/// safe. Walked by containment, by-value members and bases, elements of
/// arrays: a pointer or reference member must be declared DMibStaticStorage,
/// and what it points to is const and walked alike (not a pointer to a
/// function, which is fine); a member of a class declared DMibIntrusiveLink
/// is fine; a pointer or reference met anywhere else (the referent itself, an
/// element, a template argument, an atomic), an owner of any kind, a view, an
/// iterator, a `mutable` member of anything but a number or an enumeration,
/// a union, or an incomplete type isn't; a class with virtual functions only
/// when each it declares gives nothing that can refer to what isn't static
/// (void, a number, a value of a deeply static type, or a pointer or
/// reference declared DMibStaticStorage on the function). Each type once.
/// None when it is; else why not (round 326).
static std::optional<CNotStatic> deeplyStatic(QualType Type,
                                              ASTContext &Context) {
  llvm::SmallPtrSet<const clang::Type *, 8> Seen;
  const CVocabulary &Vocabulary = vocabulary();
  TCRecursive<std::optional<CNotStatic>(QualType, const NamedDecl *,
                                        const RecordDecl *)>
      Walk;
  // What an annotated pointer or reference, a member or a function's
  // result, points to: const, and walked alike; a function is fine.
  auto Pointee = [&](QualType Pointer, const NamedDecl *Member,
                     const RecordDecl *In) -> std::optional<CNotStatic> {
    const QualType To = Pointer->getPointeeType();
    if (To->isFunctionType())
      return std::nullopt;
    if (!To.isConstQualified())
      return CNotStatic{Member, In, "points or refers to what isn't const"};
    return Walk(To, Member, In);
  };
  // A value returned by value is the caller's own: owners in it own their
  // data; it must only not refer elsewhere, holding by containment or as an
  // element of an owner it holds no pointer, reference, view or iterator
  // that isn't declared DMibStaticStorage (a pointer to a function and a
  // member of a class declared DMibIntrusiveLink don't count; round 326).
  llvm::SmallPtrSet<const clang::Type *, 8> SeenValues;
  TCRecursive<bool(QualType)> CantRefer = [&](QualType Of) -> bool {
    if (Of.isNull())
      return false;
    Of = Of.getCanonicalType();
    if (const ArrayType *Array = Context.getAsArrayType(Of))
      return CantRefer(Array->getElementType());
    if (const auto *Atomic = Of->getAs<AtomicType>())
      return CantRefer(Atomic->getValueType());
    if (Of->isFunctionPointerType() || Of->isMemberFunctionPointerType())
      return true;
    if (Of->isPointerType() || Of->isReferenceType() ||
        Of->isMemberPointerType())
      return false;
    if (!Of->isRecordType())
      return !Of->isDependentType() && !Of->isIncompleteType();
    if (!SeenValues.insert(Of.getUnqualifiedType().getTypePtr()).second)
      return true;
    const auto *Record = Of->getAsCXXRecordDecl();
    if (!Record || !Record->hasDefinition() || Of->isIncompleteType())
      return false;
    Record = Record->getDefinition();
    if (intrusiveLink(Record))
      return true;
    if (isDefaultViewType(Of, Context) ||
        matchesTypeName(Of, Vocabulary.ViewTypes.names(), Context) ||
        isIteratorType(Of))
      return false;
    // An owner, which owns its data: only its elements, the type arguments
    // that are element types of it (not its traits or its allocator, the
    // owner's own business); of any other class template specialization,
    // each type argument, packs expanded, however the class stores them
    // (round 327).
    const bool Owner =
        ownerKindOf(Of, Context) != EOwnerKind::None ||
        matchesTypeName(Of, Vocabulary.NodeStableContainers.names(), Context);
    // Of an owner its elements and its keys (heldTypesOf, round 328), not
    // its traits, allocator or comparison.
    llvm::SmallVector<QualType, 4> Held;
    if (Owner)
      heldTypesOf(Of, Context, Held);
    for (const QualType Argument : templateTypeArguments(Record))
      if ((!Owner ||
           llvm::is_contained(
               Held, Argument.getCanonicalType().getUnqualifiedType())) &&
          !CantRefer(Argument))
        return false;
    if (Owner)
      return true;
    for (const CXXBaseSpecifier &Base : Record->bases())
      if (!CantRefer(Base.getType()))
        return false;
    for (const FieldDecl *Field : Record->fields()) {
      const QualType FieldType = Field->getType();
      if ((FieldType->isPointerType() || FieldType->isReferenceType()) &&
          !FieldType->isFunctionPointerType() && staticStorage(Field))
        continue;
      if (!CantRefer(FieldType))
        return false;
    }
    return true;
  };
  Walk = [&](QualType Of, const NamedDecl *Member,
             const RecordDecl *In) -> std::optional<CNotStatic> {
    auto Not = [&](StringRef Why) { return CNotStatic{Member, In, Why}; };
    if (Of.isNull())
      return Not("isn't complete");
    Of = Of.getCanonicalType();
    if (const ArrayType *Array = Context.getAsArrayType(Of))
      return Walk(Array->getElementType(), Member, In);
    if (const auto *Atomic = Of->getAs<AtomicType>())
      return Atomic->getValueType()->isPointerType()
                 ? std::optional(Not("is an atomic of a pointer"))
                 : Walk(Atomic->getValueType(), Member, In);
    if (Of->isPointerType() || Of->isReferenceType() ||
        Of->isMemberPointerType())
      return Not("is a pointer or reference that isn't a member declared "
                 "DMibStaticStorage");
    if (!Of->isRecordType())
      return Of->isDependentType() || Of->isIncompleteType()
                 ? std::optional(Not("isn't complete"))
                 : std::nullopt;
    if (!Seen.insert(Of.getUnqualifiedType().getTypePtr()).second)
      return std::nullopt;
    const auto *Record = Of->getAsCXXRecordDecl();
    if (!Record || !Record->hasDefinition() || Of->isIncompleteType())
      return Not("isn't complete");
    Record = Record->getDefinition();
    if (Record->isUnion())
      return Not("is a union");
    if (intrusiveLink(Record))
      return std::nullopt;
    if (isDefaultViewType(Of, Context) ||
        matchesTypeName(Of, Vocabulary.ViewTypes.names(), Context))
      return Not("is a view");
    if (isIteratorType(Of))
      return Not("is an iterator");
    // An owner of any kind keeps its data on the heap, where other code with
    // access to the same static object that isn't const can change it.
    if (ownerKindOf(Of, Context) != EOwnerKind::None ||
        matchesTypeName(Of, Vocabulary.NodeStableContainers.names(), Context))
      return Not("is an owner, whose data other code can change");
    // Each template type argument, packs expanded and nested
    // specializations too, deeply static itself, however the class stores
    // them, as a variant or an optional keeps its value in bytes (round
    // 327).
    for (const QualType Given : templateTypeArguments(Record)) {
      if (Given->isPointerType() || Given->isReferenceType() ||
          Given->isMemberPointerType())
        return Not("is given a pointer or reference as a template argument");
      if (Walk(Given, Member, In))
        return Not("is given a template argument that isn't deeply static");
    }
    // Each virtual function it declares gives nothing that can refer to
    // what isn't static (inherited ones by its bases, walked below).
    for (const CXXMethodDecl *Method : Record->methods()) {
      if (!Method->isVirtual() || isa<CXXDestructorDecl>(Method))
        continue;
      const QualType Result = Method->getReturnType().getCanonicalType();
      if (Result->isVoidType() || Result->isArithmeticType() ||
          Result->isEnumeralType())
        continue;
      if (Result->isPointerType() || Result->isReferenceType()) {
        if (!staticStorage(Method))
          return CNotStatic{Method, Record,
                            "is virtual and gives a pointer or reference not "
                            "declared DMibStaticStorage"};
        if (std::optional<CNotStatic> Found = Pointee(Result, Method, Record))
          return Found;
        continue;
      }
      if (!CantRefer(Result))
        return CNotStatic{Method, Record,
                          "is virtual and gives a value that can refer to "
                          "what isn't static"};
    }
    // Nor what it can hand out through a parameter: EVERY parameter of a
    // virtual function, reference, pointer and const stripped, can't refer
    // by the test of a by-value result, and holds no callable (round 329).
    auto HoldsCallable = [&](QualType Type) {
      Type = Type.getCanonicalType();
      if (Type->isFunctionPointerType() || Type->isFunctionReferenceType() ||
          Type->isMemberFunctionPointerType() || Type->isFunctionType())
        return true;
      const CXXRecordDecl *Class = Type->getAsCXXRecordDecl();
      if (!Class || !Class->hasDefinition())
        return false;
      Class = Class->getDefinition();
      if (Class->isLambda())
        return true;
      llvm::SmallVector<const NamedDecl *, 2> Found;
      lookupMember(Class, Context.DeclarationNames.getCXXOperatorName(OO_Call),
                   /*NonStatic=*/false, Found);
      return !Found.empty();
    };
    for (const CXXMethodDecl *Method : Record->methods()) {
      if (!Method->isVirtual())
        continue;
      for (const ParmVarDecl *Parameter : Method->parameters()) {
        QualType Type = Parameter->getType().getCanonicalType();
        // One level, the reference or else the pointer: `int const *&`
        // stays a pointer, which can refer.
        if (Type->isReferenceType())
          Type = Type.getNonReferenceType();
        else if (Type->isPointerType() && !Type->isFunctionPointerType())
          Type = Type->getPointeeType();
        Type = Type.getUnqualifiedType();
        if (HoldsCallable(Type))
          return CNotStatic{Parameter, Record,
                            "is a parameter of a virtual function that holds "
                            "a callable"};
        if (!CantRefer(Type))
          return CNotStatic{Parameter, Record,
                            "is a parameter of a virtual function through "
                            "which it can give what can refer to what isn't "
                            "static"};
      }
    }
    for (const CXXBaseSpecifier &Base : Record->bases())
      if (std::optional<CNotStatic> Found =
              Walk(Base.getType(), Member ? Member : Record, Record))
        return Found;
    for (const FieldDecl *Field : Record->fields()) {
      const QualType FieldType = Field->getType();
      const QualType Element =
          Context.getBaseElementType(FieldType).getCanonicalType();
      // A mutable member only of a number or an enumeration.
      if (Field->isMutable() && !Element->isArithmeticType() &&
          !Element->isEnumeralType())
        return CNotStatic{Field, Record,
                          "is mutable and not a number or an enumeration"};
      if (Element->isFunctionPointerType() ||
          Element->isMemberFunctionPointerType())
        continue;
      // A pointer or reference member declared so, not an array of them.
      if ((FieldType->isPointerType() || FieldType->isReferenceType()) &&
          !FieldType->isMemberPointerType()) {
        if (!staticStorage(Field))
          return CNotStatic{Field, Record, "isn't declared DMibStaticStorage"};
        if (std::optional<CNotStatic> Found = Pointee(FieldType, Field, Record))
          return Found;
        continue;
      }
      if (std::optional<CNotStatic> Found = Walk(FieldType, Field, Record))
        return Found;
    }
    return std::nullopt;
  };
  if (!Type.isConstQualified())
    return CNotStatic{nullptr, nullptr, "isn't const"};
  return Walk(Type, nullptr, nullptr);
}

const Stmt *CoroutineReferenceParameterCheck::borrowedUse(
    const FunctionDecl *Function, const ParmVarDecl *Parameter,
    ASTContext &Context, CLifetimeUse *Found) const {
  const QualType Type = Parameter->getType();
  const bool Reference = Type->isReferenceType();
  const bool Pointer = Type->isPointerType() && !Type->isFunctionPointerType();
  if (!Reference && !(CheckPointers && Pointer) && !isViewType(Type, Context))
    return nullptr;
  // A pointer or reference to an actor, its internals or a class that allows
  // it is used like `this`, and a function doesn't go away.
  if (refersToSafeThisClass(Type) ||
      (Reference && Type->getPointeeType()->isFunctionType()))
    return nullptr;
  // A coroutine runs in its call until it first suspends, while the caller
  // still has the data.
  // Not to read only what is its own, of a view taken by value,
  // `Text.f_GetLen()`, which is in the frame.
  auto IsParameter = [&](const Stmt *S) {
    return isReferenceTo(S, Parameter) &&
           !readsOnlyOwnPart(S, Parameter, Parameter->getType(), Context);
  };
  // What a pointer or view parameter points to is the borrowed data.
  auto IsView = [&](QualType Type) { return isViewType(Type, Context); };
  BorrowRoots Roots{IsParameter, /*PointerValues=*/true, IsView};
  // A function that runs to completion is joined by its callers, which keep
  // what its parameters refer to until then: only its result can keep it
  // longer.
  Roots.Joined = isJoinedByCallers(Function);
  Roots.Decl = Parameter;
  // What it refers to where it is used, alive there when the frame holds a
  // keeper of it by value, a parameter or a local in scope (Rule K).
  Roots.AskKeepers = true;
  Roots.Found = Found;
  return firstUseAfterSuspension(Function, IsParameter, Context, &Roots);
}

void CoroutineReferenceParameterCheck::check(
    const MatchFinder::MatchResult &Result) {
  // Nothing in a translation unit with an error that stops it from compiling
  // (hasUncompilableErrors): no flow is built there, and what the errors leave
  // can't be relied on.
  if (hasUncompilableErrors(*Result.Context))
    return;
  if (Repeated.repeated(Result))
    return;
  const FunctionDecl *Function =
      Result.Nodes.getNodeAs<FunctionDecl>("function");
  if (Function && isLambdaCallOperator(Function))
    return;
  if (const auto *Lambda = Result.Nodes.getNodeAs<LambdaExpr>("lambda"))
    Function = Lambda->getCallOperator();
  if (!Function)
    return;
  // What a template is instantiated as, not the template, whose types and
  // calls its instantiations tell.
  for (const FunctionDecl *Body :
       Instantiations.bodiesOf(Function, *Result.Context)) {
    std::optional<InstantiationScope> Scope;
    if (Body != Function)
      Scope.emplace(*this, Body);
    checkFunction(Body, *Result.Context);
  }
}

/// The reports of the check that say the data a parameter refers to may be
/// gone (reportLifetime).
static constexpr llvm::StringLiteral ActorCallDataGone =
    "TCFuture coroutine %0 is a member function of actor %1 and takes %2, "
    "whose data can be gone when an actor call starts the coroutine, after "
    "the call returns; take the data by value";
static constexpr llvm::StringLiteral UsedAfterSuspension =
    "TCFuture coroutine %0 uses %1 after a suspension, but it takes it as %2, "
    "which refers to data the caller owns, which can be gone by then; use it "
    "only before the first suspension, take the data by value, or return a "
    "TCUnsafeFuture";
static constexpr llvm::StringLiteral UsedHere =
    "%0 is used here after a suspension, or in a way that keeps a reference "
    "to it";

void CoroutineReferenceParameterCheck::checkFunction(
    const FunctionDecl *Function, ASTContext &Context) {
  if (!isCoroutine(Function) || !isProtectedCoroutine(Function))
    return;
  // Each use of a parameter asks what it does to the storage again, through
  // the same names and places of the body: shared until the body is checked.
  const CStorageUsesScope SharedUses(Context);
  // Actor calls move the arguments of a member function of an actor into its
  // coroutine once, so it can't take references.
  const auto *Method = dyn_cast<CXXMethodDecl>(Function);
  const CXXRecordDecl *ActorClass =
      Method && !Method->isStatic() && !isLambdaCallOperator(Method) &&
              isActorCallClass(Method->getParent())
          ? Method->getParent()
          : nullptr;

  // The first use of \p Parameter in the body, other than in what isn't evaluated,
  // in the copies of the parameters into the frame, which every coroutine
  // makes, or to read only what is its own, `Text.f_GetLen()`. Assigning a
  // pointer, `_pValue = &m_Value`, doesn't use what it was given, and neither
  // does what reads it after it is assigned on every path.
  auto UsedIn = [&](const ParmVarDecl *Parameter) {
    const Stmt *Body = Function->getBody();
    if (const auto *Coroutine = dyn_cast_or_null<CoroutineBodyStmt>(Body))
      Body = Coroutine->getBody();
    const bool Value = !Parameter->getType()->isReferenceType();
    // Also through a cast to a reference to it, `static_cast<int
    // *&>(_pValue)`, and a local reference bound to it, `auto &pCursor =
    // _pValue`, which binding doesn't read.
    llvm::SmallPtrSet<const VarDecl *, 2> Aliases;
    auto Names = [&](const Expr *E) {
      E = E->IgnoreParenImpCasts();
      while (const auto *Cast = dyn_cast<ExplicitCastExpr>(E)) {
        if (!Cast->isGLValue())
          break;
        E = Cast->getSubExpr()->IgnoreParenImpCasts();
      }
      return dyn_cast<DeclRefExpr>(E);
    };
    auto IsParameter = [&](const Expr *E) {
      const DeclRefExpr *Ref = Names(E);
      return Ref && (Ref->getDecl() == Parameter ||
                     Aliases.contains(dyn_cast<VarDecl>(Ref->getDecl())));
    };
    {
      TCRecursive<void(const Stmt *)> FindAliases = [&](const Stmt *S) {
        if (!S)
          return;
        if (const auto *Declaration = dyn_cast<DeclStmt>(S))
          for (const Decl *D : Declaration->decls())
            if (const auto *Alias = dyn_cast<VarDecl>(D);
                Alias && Alias->hasLocalStorage() && Alias->getInit() &&
                Alias->getType()->isLValueReferenceType() &&
                !Alias->getType().getNonReferenceType().isConstQualified() &&
                IsParameter(Alias->getInit()))
              Aliases.insert(Alias);
        for (const Stmt *Child : keptChildren(S))
          FindAliases(Child);
      };
      FindAliases(Body);
    }
    // After a statement of the body that assigns it, `_pValue = &m_Value;`,
    // also as what an `if`, a `switch` or a `for` starts with, `if (_pValue =
    // mp_Items.f_FindEqual(1); _pValue)`, which every use after it is past,
    // unless a label lets a jump go back before it, it has that value: found
    // once, not for each use.
    const SourceManager &SM = Context.getSourceManager();
    SourceLocation AssignedBy;
    if (const auto *Block = dyn_cast_or_null<CompoundStmt>(Body);
        Block && Value) {
      TCRecursive<bool(const Stmt *)> HasLabel = [&](const Stmt *S) {
        return S &&
               (isa<LabelStmt>(S) || llvm::any_of(childrenOnce(S), HasLabel));
      };
      if (!HasLabel(Block))
        for (const Stmt *Statement : Block->body()) {
          if (const auto *If = dyn_cast<IfStmt>(Statement); If && If->getInit())
            Statement = If->getInit();
          else if (const auto *Switch = dyn_cast<SwitchStmt>(Statement);
                   Switch && Switch->getInit())
            Statement = Switch->getInit();
          else if (const auto *For = dyn_cast<ForStmt>(Statement);
                   For && For->getInit())
            Statement = For->getInit();
          const auto *Assign = dyn_cast<BinaryOperator>(Statement);
          if (Assign && Assign->getOpcode() == BO_Assign &&
              IsParameter(Assign->getLHS())) {
            AssignedBy = Assign->getEndLoc();
            break;
          }
        }
    }
    // A lambda that captures it by reference, `[&_pValue] { return *_pValue;
    // }`, reads it where it is called: not before the statement that assigns
    // it when each call is after it.
    auto RunsOnlyAfterAssigned = [&](const LambdaExpr *Lambda) {
      if (AssignedBy.isInvalid() ||
          llvm::none_of(Lambda->captures(), [&](const LambdaCapture &Capture) {
            return Capture.capturesVariable() &&
                   Capture.getCapturedVar() == Parameter &&
                   Capture.getCaptureKind() == LCK_ByRef;
          }))
        return false;
      const auto Consumers = closureConsumers(Lambda, Context, {});
      return !Consumers.empty() && isCalledInScope(Consumers) &&
             llvm::all_of(Consumers, [&](const ClosureConsumer &Consumer) {
               return SM.isBeforeInTranslationUnit(
                   AssignedBy, Consumer.Site->getBeginLoc());
             });
    };
    llvm::SmallVector<const Expr *, 4> Used;
    TCRecursive<void(const Stmt *)> Visit = [&](const Stmt *S) {
      if (!S || hasUnevaluatedOperands(S))
        return;
      if (AssignedBy.isValid() &&
          SM.isBeforeInTranslationUnit(AssignedBy, S->getBeginLoc()))
        return;
      if (const auto *Lambda = dyn_cast<LambdaExpr>(S);
          Lambda && RunsOnlyAfterAssigned(Lambda))
        return;
      if (const auto *Assign = dyn_cast<BinaryOperator>(S);
          Value && Assign && Assign->getOpcode() == BO_Assign &&
          IsParameter(Assign->getLHS()))
        return Visit(Assign->getRHS());
      // Binding a reference to it reads nothing.
      if (const auto *Declaration = dyn_cast<DeclStmt>(S);
          Declaration && llvm::all_of(Declaration->decls(), [&](const Decl *D) {
            return Aliases.contains(dyn_cast<VarDecl>(D));
          }))
        return;
      if (const auto *Ref = dyn_cast<DeclRefExpr>(S);
          Ref &&
          (Ref->getDecl() == Parameter ||
           Aliases.contains(dyn_cast<VarDecl>(Ref->getDecl()))) &&
          !readsOnlyOwnPart(Ref, Parameter, Parameter->getType(), Context)) {
        const Expr *Assigned =
            Value ? assignedValueAt(Parameter, Ref) : nullptr;
        if (!Assigned || Assigned == Parameter->getInit())
          Used.push_back(Ref);
      }
      for (const Stmt *Child : evaluatedChildren(S, Context))
        Visit(Child);
    };
    Visit(Body);
    return Used;
  };

  // The parameters declared DMibStaticStorage whose referent isn't deeply
  // static: judged, here and in what the check asks, as not declared so.
  llvm::SmallPtrSet<const Decl *, 2> NotDeeplyStatic;
  for (const ParmVarDecl *Parameter : Function->parameters())
    if ((Parameter->getType()->isReferenceType() ||
         Parameter->getType()->isPointerType()) &&
        staticStorage(Parameter) &&
        deeplyStatic(Parameter->getType()->getPointeeType(), Context))
      NotDeeplyStatic.insert(Parameter);
  const CStaticStorageIgnored Ignored(NotDeeplyStatic);
  for (const ParmVarDecl *Parameter : Function->parameters()) {
    // The explicit object of a member function of an actor, `this CApp
    // &_Self`, is its object, like `this`, which the actor keeps.
    if (Parameter->isExplicitObjectParameter() && ActorClass)
      continue;
    const QualType Type = Parameter->getType();
    const bool Reference = Type->isReferenceType();
    const bool Pointer = Type->isPointerType() && !Type->isFunctionPointerType();
    if (!Reference && !(CheckPointers && Pointer) && !isViewType(Type, Context))
      continue;
    // Declared to point or refer to what is null or has static storage
    // duration (DMibStaticStorage), which is never gone, as
    // malterlib-actor-phase verifies; but of a member function of an actor, a
    // reference refers to the copy an actor call makes of what it is given.
    // Of a pointer, only what it points to: what is loaded from that is
    // followed (borrowedUse).
    // Of either, only what it points or refers to itself: what is reached
    // from that by leaving containment is followed (borrowedUse).
    // Credited only when what it refers to is deeply static by its type
    // (deeplyStatic): nothing derived from it is then followed. Else the
    // annotation credits nothing here, the parameter is judged as one not
    // declared so, and a note names what prevents it.
    const bool PastStatic = (Pointer || Reference) && staticStorage(Parameter);
    std::optional<CNotStatic> NotStatic;
    if (NotDeeplyStatic.contains(Parameter))
      NotStatic = deeplyStatic(Type->getPointeeType(), Context);
    const SourceLocation Loc = reportLocation(
        Parameter->getIdentifier() ? Parameter->getLocation()
                                   : Parameter->getBeginLoc(),
        Context.getSourceManager());
    if (Loc.isInvalid())
      continue;
    // With a report of the parameter, what keeps the annotation from
    // crediting it: a note, attached to that report.
    auto NoteNotStatic = [&] {
      if (!NotStatic)
        return;
      if (NotStatic->Member && NotStatic->Of)
        diag(Loc,
             "%0 is declared DMibStaticStorage, but what it refers to isn't "
             "deeply static, so the annotation credits nothing here: %1 of "
             "%2 %3",
             DiagnosticIDs::Note)
            << Parameter << NotStatic->Member << NotStatic->Of
            << NotStatic->Why;
      else
        diag(Loc,
             "%0 is declared DMibStaticStorage, but what it refers to isn't "
             "deeply static, so the annotation credits nothing here: it %1",
             DiagnosticIDs::Note)
            << Parameter << NotStatic->Why;
    };
    if (PastStatic)
      continue;
    if (Reference && ActorClass) {
      diag(Loc, "TCFuture coroutine %0 is a member function of actor %1 and "
                "takes %2; actor calls move the arguments into the coroutine "
                "once, so take it by value")
          << diagnosticDecl(Function) << diagnosticDecl(ActorClass)
          << diagnosticType(Type, Context);
      continue;
    }
    // A pointer or view of one, which an actor call copies into the coroutine
    // that it starts later, after what it points to can be gone, unless it is
    // to an actor or what allows it, which is used like `this`.
    // Not when a parameter held by value keeps it from the call on, a keeper
    // of what it refers to (Rule K in the context of the frame without its
    // locals, which are made when the coroutine starts).
    if (ActorClass && !refersToSafeThisClass(Type) && !PastStatic) {
      // Each use, in the context where it is (useContext), until one isn't
      // alive.
      for (const Expr *Used : UsedIn(Parameter)) {
        CLifetimeUse Of;
        Of.Use = Used;
        auto Arguments = [&](const MalterlibDiagnostic &Diag) {
          Diag << diagnosticDecl(Function) << diagnosticDecl(ActorClass)
               << diagnosticType(Type, Context);
        };
        if (reportLifetime(*this, Of, Context,
                           {Loc, ActorCallDataGone, Arguments})) {
          NoteNotStatic();
          break;
        }
      }
      continue;
    }
    auto Arguments = [&](const MalterlibDiagnostic &Diag) {
      Diag << diagnosticDecl(Function) << Parameter
           << diagnosticType(Type, Context);
    };
    auto NoteArguments = [&](const MalterlibDiagnostic &Diag) {
      Diag << Parameter;
    };
    CLifetimeUse Found;
    const Stmt *Use = borrowedUse(Function, Parameter, Context, &Found);
    if (!Use)
      continue;
    if (Found.Use) {
      if (reportLifetime(
              *this, Found, Context,
              {Loc, UsedAfterSuspension, Arguments, UsedHere, NoteArguments}))
        NoteNotStatic();
      continue;
    }
    // What the result keeps, told in the context of the result
    // (resultUses), not of one use.
    Arguments(diag(Loc, UsedAfterSuspension));
    NoteArguments(diag(Use->getBeginLoc(), UsedHere, DiagnosticIDs::Note));
    NoteNotStatic();
  }
}

} // namespace clang::tidy::malterlib
