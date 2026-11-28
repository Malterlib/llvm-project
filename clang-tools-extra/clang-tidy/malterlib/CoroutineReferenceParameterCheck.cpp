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

/// Steps of the static proof that stay in what \p E designates by
/// containment: parentheses, conversions that keep the object.
static bool keepsObject(const Stmt *P) {
  if (isa<ParenExpr>(P))
    return true;
  const auto *Cast = dyn_cast<ImplicitCastExpr>(P);
  return Cast && (Cast->getCastKind() == CK_NoOp ||
                  Cast->getCastKind() == CK_DerivedToBase ||
                  Cast->getCastKind() == CK_UncheckedDerivedToBase);
}

/// Whether \p S, a name of \p Parameter, a pointer or a reference declared
/// `DMibStaticStorage`, is a use proven to read the referent itself or a
/// part of it by containment, by the steps of the static proof: `*_p`,
/// `_p->`, `_p[i]` of the pointer, then by-value members (not a reference
/// one), elements of its arrays and conversions that keep the object; and
/// that what is read can't lead out of containment: a value that can't
/// refer to anything, loaded, copied or given by address or reference, or a
/// pointer member itself declared so, loaded; or the pointer, the referent
/// or such a part only tested, or given to a call whose result can't lead
/// out (onlyHanded). Anything else, an alias of it, a call whose result can
/// refer, a pointer, view or iterator loaded from it, isn't.
static bool staticPartUse(const Stmt *S, const ParmVarDecl *Parameter,
                          ASTContext &Context) {
  const auto *Ref = dyn_cast_or_null<DeclRefExpr>(S);
  if (!Ref || Ref->getDecl() != Parameter)
    return false;
  const CAsIsParents AsIs(Context);
  auto Up = [&](const Expr *E) -> const Stmt * {
    const auto Parents = instantiatedParents(*E, Context);
    return Parents.empty() ? nullptr : Parents[0].get<Stmt>();
  };
  // Past what keeps the value, \p Value only tested, `p != nullptr`, or
  // given to a call whose result is only tested or discarded, or can't refer
  // to anything (a value that holds no pointer, reference or view, also a
  // future of such).
  auto OnlyTested = [&](const Expr *Value) {
    const Stmt *P = Up(Value);
    while (P && (keepsObject(P) || isa<ExprWithCleanups, CXXBindTemporaryExpr,
                                       MaterializeTemporaryExpr>(P))) {
      Value = cast<Expr>(P);
      P = Up(Value);
    }
    if (!P || isa<CompoundStmt>(P))
      return P != nullptr;
    if (const auto *Cast = dyn_cast<CastExpr>(P))
      return Cast->getCastKind() == CK_PointerToBoolean ||
             Cast->getCastKind() == CK_ToVoid;
    if (const auto *Binary = dyn_cast<BinaryOperator>(P))
      return Binary->isComparisonOp();
    if (const auto *Unary = dyn_cast<UnaryOperator>(P))
      return Unary->getOpcode() == UO_LNot;
    if (const auto *If = dyn_cast<IfStmt>(P))
      return If->getCond() == Value;
    return false;
  };
  auto OnlyHanded = [&](const Expr *Value) {
    if (OnlyTested(Value))
      return true;
    const Stmt *P = Up(Value);
    while (P && keepsObject(P)) {
      Value = cast<Expr>(P);
      P = Up(Value);
    }
    const auto *Call = dyn_cast_or_null<CallExpr>(P);
    if (!Call || !llvm::is_contained(Call->arguments(), Value))
      return false;
    if (OnlyTested(Call))
      return true;
    if (Call->isGLValue())
      return false;
    QualType Result = Call->getType();
    if (const QualType Future = futureValueType(Result); !Future.isNull())
      Result = Future;
    return Result->isVoidType() ||
           (!Result->isPointerType() && !Result->isReferenceType() &&
            !Result->isMemberPointerType() && !canReferBack(Result, Context));
  };
  const Expr *E = Ref;
  // Of the pointer, the referent through `*`, `->` or `[]`.
  if (Parameter->getType()->isPointerType()) {
    const Stmt *P = Up(E);
    while (P && keepsObject(P)) {
      E = cast<Expr>(P);
      P = Up(E);
    }
    const auto *Load = dyn_cast_or_null<ImplicitCastExpr>(P);
    if (!Load || Load->getCastKind() != CK_LValueToRValue)
      return false;
    // The pointer itself, to the referent.
    if (OnlyHanded(Load))
      return true;
    E = Load;
    P = Up(E);
    while (P && isa<ParenExpr>(P)) {
      E = cast<Expr>(P);
      P = Up(E);
    }
    if (const auto *Deref = dyn_cast_or_null<UnaryOperator>(P);
        Deref && Deref->getOpcode() == UO_Deref)
      E = Deref;
    else if (const auto *Member = dyn_cast_or_null<MemberExpr>(P);
             Member && Member->isArrow() && Member->getBase() == E) {
      const auto *Field = dyn_cast<FieldDecl>(Member->getMemberDecl());
      if (!Field || Field->getType()->isReferenceType())
        return false;
      E = Member;
    } else if (const auto *Element = dyn_cast_or_null<ArraySubscriptExpr>(P);
               Element && Element->getBase() == E)
      E = Element;
    else
      return false;
  }
  // By containment: by-value members, elements of its arrays.
  for (int Depth = 0; Depth < 32; ++Depth) {
    const Stmt *P = Up(E);
    if (!P)
      return false;
    if (keepsObject(P)) {
      E = cast<Expr>(P);
      continue;
    }
    if (const auto *Member = dyn_cast<MemberExpr>(P);
        Member && !Member->isArrow() && Member->getBase() == E) {
      const auto *Field = dyn_cast<FieldDecl>(Member->getMemberDecl());
      if (!Field || Field->getType()->isReferenceType())
        return false;
      E = Member;
      continue;
    }
    if (const auto *Decay = dyn_cast<ImplicitCastExpr>(P);
        Decay && Decay->getCastKind() == CK_ArrayToPointerDecay) {
      const auto *Element = dyn_cast_or_null<ArraySubscriptExpr>(Up(Decay));
      if (!Element || Element->getBase() != Decay)
        return false;
      E = Element;
      continue;
    }
    // What is read, and whether it can lead out.
    const QualType Type = E->getType();
    const bool Contained = !Type->isPointerType() && !Type->isReferenceType() &&
                           !canReferBack(Type, Context);
    if (const auto *Load = dyn_cast<ImplicitCastExpr>(P);
        Load && Load->getCastKind() == CK_LValueToRValue) {
      // A pointer loaded from it: of a member declared so, static; else only
      // where it is only tested (it points anywhere).
      if (Type->isPointerType()) {
        const auto *Member = dyn_cast<MemberExpr>(E->IgnoreParenImpCasts());
        return (Member && staticStorage(Member->getMemberDecl())) ||
               OnlyTested(Load);
      }
      return Contained;
    }
    if (const auto *Address = dyn_cast<UnaryOperator>(P);
        Address && Address->getOpcode() == UO_AddrOf)
      return Contained || OnlyHanded(Address);
    // The referent or a part of it, by reference.
    if (OnlyHanded(E))
      return true;
    if (const auto *Copy = dyn_cast<CXXConstructExpr>(P);
        Copy && Copy->getConstructor() &&
        Copy->getConstructor()->isCopyOrMoveConstructor())
      return Contained;
    // Bound to a temporary or given back by a `co_return`, which the promise
    // copies.
    if (isa<MaterializeTemporaryExpr, CoreturnStmt>(P))
      return Contained;
    return false;
  }
  return false;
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
  // Of a pointer or reference declared `DMibStaticStorage`, the parameter
  // stays the root: a use of it is exempt only when it is proven to read the
  // referent itself or a part of it by containment, by the steps of the
  // static proof (staticPartUse); everything else derived from it, an alias,
  // a helper, a static member function or an operator given it, is borrowed
  // data as for a parameter that isn't declared so.
  const bool PastStatic = (Pointer || Reference) && staticStorage(Parameter);
  auto IsParameter = [&](const Stmt *S) {
    return isReferenceTo(S, Parameter) &&
           !readsOnlyOwnPart(S, Parameter, Parameter->getType(), Context) &&
           !(PastStatic && staticPartUse(S, Parameter, Context));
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
  // keeper of it by value, a parameter or a local in scope (Rule K); not of
  // one declared DMibStaticStorage, whose referent being static says nothing
  // of what is derived from it: what is exempt is decided at the use alone
  // (staticPartUse).
  Roots.AskKeepers = !PastStatic;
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
    const bool PastStatic = (Pointer || Reference) && staticStorage(Parameter);
    const SourceLocation Loc = reportLocation(
        Parameter->getIdentifier() ? Parameter->getLocation()
                                   : Parameter->getBeginLoc(),
        Context.getSourceManager());
    if (Loc.isInvalid())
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
                           {Loc, ActorCallDataGone, Arguments}))
          break;
      }
      continue;
    }
    CLifetimeUse Found;
    const Stmt *Use = borrowedUse(Function, Parameter, Context, &Found);
    if (!Use)
      continue;
    auto Arguments = [&](const MalterlibDiagnostic &Diag) {
      Diag << diagnosticDecl(Function) << Parameter
           << diagnosticType(Type, Context);
    };
    auto NoteArguments = [&](const MalterlibDiagnostic &Diag) {
      Diag << Parameter;
    };
    if (Found.Use) {
      reportLifetime(*this, Found, Context,
                     {Loc, UsedAfterSuspension, Arguments, UsedHere,
                      NoteArguments});
      continue;
    }
    // What the result keeps, told in the context of the result
    // (resultUses), not of one use.
    Arguments(diag(Loc, UsedAfterSuspension));
    NoteArguments(diag(Use->getBeginLoc(), UsedHere, DiagnosticIDs::Note));
  }
}

} // namespace clang::tidy::malterlib
