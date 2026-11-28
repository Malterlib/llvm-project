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

/// Whether what a parameter declared `DMibStaticStorage` refers to, of type
/// \p Type, is deeply static by its type (VERIFY-GRAMMAR F), the analog of
/// `T: 'static`: const, and every way of leaving it by containment declared
/// safe. Walked by containment, by-value members and bases, elements of
/// arrays, and the element types of owners of the buffer kinds (a shared
/// buffer copies before it changes, so it is const through a const one) and
/// of NodeStableContainers: a pointer or reference member must be declared
/// DMibStaticStorage, and what it points to is walked alike (not a pointer to
/// a function); a member of a class declared DMibIntrusiveLink is fine; a
/// view, an iterator, another owner kind, a `mutable` member that is or holds
/// a pointer, reference, view or owner, a union, or an incomplete type isn't.
/// Each type once. None when it is; else why not.
static std::optional<CNotStatic> deeplyStatic(QualType Type,
                                              ASTContext &Context) {
  llvm::SmallPtrSet<const clang::Type *, 8> Seen;
  const CVocabulary &Vocabulary = vocabulary();
  TCRecursive<std::optional<CNotStatic>(QualType, const NamedDecl *,
                                        const RecordDecl *)>
      Walk = [&](QualType Of, const NamedDecl *Member,
                 const RecordDecl *In) -> std::optional<CNotStatic> {
    auto Not = [&](StringRef Why) { return CNotStatic{Member, In, Why}; };
    if (Of.isNull())
      return Not("isn't complete");
    Of = Of.getCanonicalType();
    if (const ArrayType *Array = Context.getAsArrayType(Of))
      return Walk(Array->getElementType(), Member, In);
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
    // An owner: of the buffer kinds and NodeStableContainers its element
    // types, the type arguments of what it is a specialization of; any
    // other kind doesn't make what it owns const through a const one.
    switch (ownerKindOf(Of, Context)) {
    case EOwnerKind::None:
      break;
    case EOwnerKind::Buffer:
    case EOwnerKind::SharedBuffer: {
      if (const auto *Specialization =
              dyn_cast<ClassTemplateSpecializationDecl>(Record))
        for (const TemplateArgument &Argument :
             Specialization->getTemplateArgs().asArray())
          if (Argument.getKind() == TemplateArgument::Type)
            if (std::optional<CNotStatic> Found =
                    Walk(Argument.getAsType(), Member, In))
              return Found;
      return std::nullopt;
    }
    case EOwnerKind::Shared:
    case EOwnerKind::Weak:
    case EOwnerKind::Unique:
      return Not("is an owner that doesn't keep what it owns const");
    }
    if (matchesTypeName(Of, Vocabulary.NodeStableContainers.names(), Context)) {
      if (const auto *Specialization =
              dyn_cast<ClassTemplateSpecializationDecl>(Record))
        for (const TemplateArgument &Argument :
             Specialization->getTemplateArgs().asArray())
          if (Argument.getKind() == TemplateArgument::Type)
            if (std::optional<CNotStatic> Found =
                    Walk(Argument.getAsType(), Member, In))
              return Found;
      return std::nullopt;
    }
    for (const CXXBaseSpecifier &Base : Record->bases())
      if (std::optional<CNotStatic> Found =
              Walk(Base.getType(), Member ? Member : Record, Record))
        return Found;
    for (const FieldDecl *Field : Record->fields()) {
      const QualType FieldType = Field->getType();
      const QualType Element = Context.getBaseElementType(FieldType);
      if (Element->isFunctionPointerType() ||
          Element->isMemberFunctionPointerType())
        continue;
      if (Element->isPointerType() || Element->isReferenceType() ||
          Element->isMemberPointerType()) {
        if (Field->isMutable())
          return CNotStatic{Field, Record,
                            "is mutable and can refer to anything"};
        if (!staticStorage(Field))
          return CNotStatic{Field, Record, "isn't declared DMibStaticStorage"};
        const QualType Pointee = Element->getPointeeType();
        if (!Pointee.isConstQualified() && !Pointee->isFunctionType())
          return CNotStatic{Field, Record,
                            "points or refers to what isn't const"};
        if (Pointee->isFunctionType())
          continue;
        if (std::optional<CNotStatic> Found = Walk(Pointee, Field, Record))
          return Found;
        continue;
      }
      if (std::optional<CNotStatic> Found = Walk(FieldType, Field, Record))
        return Found->Member == Field && Field->isMutable()
                   ? CNotStatic{Field, Record,
                                "is mutable and can refer to anything"}
                   : *Found;
      if (Field->isMutable() && Element->isRecordType() &&
          (ownerKindOf(Element, Context) != EOwnerKind::None ||
           holdsBorrowed(Element, Context)))
        return CNotStatic{Field, Record,
                          "is mutable and can refer to anything"};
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
