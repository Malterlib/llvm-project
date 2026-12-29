//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "ActorDispatchThisCheck.h"
#include "CheckedAccess.h"
#include "../utils/OptionsUtils.h"
#include "ActorAnnotations.h"
#include "CoroutineUtils.h"
#include "NamingUtils.h"
#include "Summaries.h"
#include "ValueFlow.h"
#include "clang/AST/ASTLambda.h"
#include "clang/AST/ExprCXX.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"
#include "llvm/ADT/ScopeExit.h"
#include "llvm/ADT/SmallPtrSet.h"
#include <functional>

using namespace clang::ast_matchers;

namespace clang::tidy::malterlib {

namespace {
/// Matches a function of ConstructionFunctions (isConstructionFunction).
AST_MATCHER(FunctionDecl, isConstructionFunctionDecl) {
  return isConstructionFunction(&Node);
}
} // namespace

// The types that `X / Lambda` runs the lambda on another actor than the
// current one for: `g_Dispatch(Actor)`, `g_ConcurrentDispatch`, and actors
// whose results run lambdas.
// Also the subscriptions whose cleanup runs on an actor, `g_ActorSubscription(
// Actor) / Lambda`, or on a blocking actor, `g_BlockingActorSubscription /
// Lambda`, and the functors whose calls run on an actor, `g_ActorFunctor(
// Actor) / Lambda`, also weak ones, `g_ActorFunctorWeak(Actor) / Lambda`.

ActorDispatchThisCheck::ActorDispatchThisCheck(StringRef Name,
                                               ClangTidyContext *Context)
    : MalterlibCheck(Name, Context),
      OtherActorDispatchers(utils::options::parseStringList(
          listOption("OtherActorDispatchers", ""))) {}

void ActorDispatchThisCheck::storeCheckOptions(
    ClangTidyOptions::OptionMap &Opts) {
  Options.store(Opts, "OtherActorDispatchers",
                utils::options::serializeStringList(OtherActorDispatchers));
}

void ActorDispatchThisCheck::registerMatchers(MatchFinder *Finder) {
  registerFunctionBoundary(Finder);
  // Each kind of node by itself, which the finder tries only on nodes of that
  // kind, not on every expression.
  Finder->addMatcher(cxxOperatorCallExpr(hasOverloadedOperatorName("/"),
                                         unless(isInUnevaluatedContext()))
                         .bind("divide"),
                     this);
  // Also called by name, `Dispatcher.operator/(Lambda)`.
  Finder->addMatcher(
      callExpr(isMemberCallExpr(), callee(cxxMethodDecl(hasOverloadedOperatorName("/"))),
                        unless(isInUnevaluatedContext()))
          .bind("divide"),
      this);
  Finder->addMatcher(
      binaryOperator(hasOperatorName("/"), unless(isInUnevaluatedContext()))
          .bind("divide"),
      this);
  Finder->addMatcher(
      callExpr(callee(functionDecl(hasIdentifierName({
                   "fg_RegisterTimer", "fg_RegisterExactTimer",
                   "fg_OneshotTimer", "fg_OneshotTimerAbortable"}))),
               unless(isInUnevaluatedContext()))
          .bind("timer"),
      this);
  // `fg_Dispatch(Actor, Lambda)` and `fg_CallSafeDispatchedOn(Actor, Lambda)`
  // run it on the actor, and `fg_ConcurrentDispatch(Lambda)` on a concurrent
  // one, and so does a functor `fg_ActorFunctor(Actor, Lambda)` makes, also
  // a weak one, `fg_ActorFunctorWeak`, when it is called.
  Finder->addMatcher(callExpr(callee(functionDecl(hasIdentifierName({
                                  "fg_Dispatch", "fg_CallSafeDispatchedOn",
                                  "fg_ConcurrentDispatch", "fg_ActorFunctor",
                                  "fg_ActorFunctorWeak"}))),
                              unless(isInUnevaluatedContext()))
                         .bind("dispatch"),
                     this);
  // Also a functor made directly, `TCActorFunctor<...>(Actor, Lambda)`, like
  // one `fg_ActorFunctor` makes, also a weak one.
  Finder->addMatcher(
      cxxConstructExpr(
          hasDeclaration(cxxConstructorDecl(ofClass(cxxRecordDecl(
              hasIdentifierName({"TCActorFunctor", "TCActorFunctorWeak"}))))),
          argumentCountAtLeast(2), unless(isInUnevaluatedContext()))
          .bind("functor"),
      this);
  // Also through an unchanged local pointer to one of them, `auto fDispatch =
  // &fg_ConcurrentDispatch<...>; fDispatch(fCallback)`, also dereferenced,
  // `(*fDispatch)(fCallback)`.
  const auto LocalPointer = declRefExpr(to(varDecl(hasLocalStorage())));
  Finder->addMatcher(
      callExpr(
          callee(expr(ignoringParenImpCasts(anyOf(
              LocalPointer, unaryOperator(hasOperatorName("*"),
                                          hasUnaryOperand(ignoringParenImpCasts(
                                              LocalPointer))))))),
          unless(isInUnevaluatedContext()))
          .bind("dispatch"),
      this);
  // `Actor.f_Bind<&CActor::f_DispatchWithReturn<...>>(Lambda)`, also of
  // `f_Dispatch`, runs it on the actor too.
  Finder->addMatcher(
      callExpr(isMemberCallExpr(), callee(cxxMethodDecl(hasIdentifierName({"f_Bind",
                                                        "f_BindByValue"}))),
                        unless(isInUnevaluatedContext()))
          .bind("bind"),
      this);
  // `Actor(&CActor::f_DispatchWithReturn<...>, Lambda)`, also of
  // `f_Dispatch`, an actor call of a function that runs what it is given,
  // runs it on the actor too.
  Finder->addMatcher(cxxOperatorCallExpr(hasOverloadedOperatorName("()"),
                                         unless(isInUnevaluatedContext()))
                         .bind("actorCall"),
                     this);
  // Also called by its name, `Actor.operator()(...)`, or through
  // `std::invoke(Actor, ...)`.
  Finder->addMatcher(
      callExpr(isMemberCallExpr(), callee(cxxMethodDecl(hasOverloadedOperatorName("()"))),
                        unless(isInUnevaluatedContext()))
          .bind("actorCall"),
      this);
  Finder->addMatcher(callExpr(callee(functionDecl(hasIdentifierName({
                                  "::std::invoke", "::std::invoke_r"}))),
                              unless(isInUnevaluatedContext()))
                         .bind("actorCall"),
                     this);
  // A free or static member function given the object of an actor,
  // `fs_Stop(this)`, which runs on that actor.
  Finder->addMatcher(
      callExpr(callee(functionDecl(hasAnyParameter(parmVarDecl(hasType(
                   qualType(anyOf(pointerType(), referenceType()))))))),
               unless(isInUnevaluatedContext()))
          .bind("given"),
      this);
  // Also through an unchanged local pointer to one, `auto fStop = &fs_Stop;
  // fStop(this)`.
  const auto LocalFunction = declRefExpr(to(varDecl(hasLocalStorage())));
  Finder->addMatcher(
      callExpr(callee(expr(ignoringParenImpCasts(
                   anyOf(LocalFunction,
                         unaryOperator(hasOperatorName("*"),
                                       hasUnaryOperand(ignoringParenImpCasts(
                                           LocalFunction))))))),
               unless(isInUnevaluatedContext()))
          .bind("given"),
      this);
  // A helper of an actor constructed with the object of an actor,
  // `CInternal(this)`, or through `fg_Construct(this)`, which constructs it
  // as what it converts to, `mp_pInternal(fg_Construct(this))`.
  Finder->addMatcher(
      cxxConstructExpr(hasDeclaration(cxxConstructorDecl(hasAnyParameter(
                           parmVarDecl(hasType(qualType(
                               anyOf(pointerType(), referenceType()))))))),
                       unless(isInUnevaluatedContext()))
          .bind("helperConstruct"),
      this);
  // Also through another construction function of ConstructionFunctions,
  // `std::make_unique<CInternal>(this)` or `Helpers.emplace_back(this)`,
  // verified at its call, as the construction inside is its own.
  Finder->addMatcher(
      callExpr(callee(functionDecl(isConstructionFunctionDecl())),
               unless(isInUnevaluatedContext()))
          .bind("construct"),
      this);
}

/// Whether \p Record is a helper of an actor, which derives from
/// `CActorInternal` or `CAllowUnsafeThis`, but isn't an actor itself.
static bool isActorHelper(const CXXRecordDecl *Record) {
  return Record && Record->hasDefinition() && isKnownSafeThisClass(Record) &&
         !isActorCallClass(Record);
}

/// Whether \p Type points or refers to the object of an actor, or of a
/// helper of one.
static bool pointsToActorObject(QualType Type) {
  if (!Type->isPointerType() && !Type->isReferenceType())
    return false;
  return isActorClass(Type->getPointeeType()->getAsCXXRecordDecl());
}

/// Whether \p Argument is what the function it is in was given, a parameter,
/// also forwarded, cast or a member of it, like the
/// `fg_Forward<tfp_CParams>(p_Params)...` of `fg_ConstructObject`: its
/// callers give it, where it is checked.
static bool isGivenOn(const Expr *Argument) {
  const Expr *E = Argument;
  for (int Depth = 0; E && Depth < 16; ++Depth) {
    E = E->IgnoreParenImpCasts();
    if (const auto *Cast = dyn_cast<ExplicitCastExpr>(E)) {
      E = Cast->getSubExpr();
      continue;
    }
    if (const auto *Call = dyn_cast<CallExpr>(E);
        Call && Call->getNumArgs() >= 1 &&
        returnsItsParameter(Call->getDirectCallee())) {
      E = Call->getArg(0);
      continue;
    }
    if (const auto *Member = dyn_cast<MemberExpr>(E)) {
      E = Member->getBase();
      continue;
    }
    if (const auto *Unary = dyn_cast<UnaryOperator>(E);
        Unary && (Unary->getOpcode() == UO_Deref ||
                  Unary->getOpcode() == UO_AddrOf)) {
      E = Unary->getSubExpr();
      continue;
    }
    const auto *Ref = dyn_cast<DeclRefExpr>(E);
    return Ref && isa<ParmVarDecl>(Ref->getDecl());
  }
  return false;
}

void ActorDispatchThisCheck::reportHelperConstruction(
    const CXXRecordDecl *Helper, llvm::ArrayRef<const Expr *> Arguments,
    const SourceManager &SM, ASTContext &Context) {
  for (const Expr *Given : Arguments) {
    // A pointer to the object, or the object itself, also what a default
    // argument is, `CHelper(CApp *_pApp = g_pOther)`, reported where it is
    // used.
    const auto *Default = dyn_cast_or_null<CXXDefaultArgExpr>(Given);
    const Expr *Argument = Default ? Default->getExpr() : Given;
    const QualType Type = Argument ? Argument->getType() : QualType();
    if (!Argument ||
        !(Type->isPointerType()
              ? isActorClass(Type->getPointeeType()->getAsCXXRecordDecl())
              : Argument->isGLValue() &&
                    isActorClass(Type->getAsCXXRecordDecl())) ||
        nullPointerConstantOf(Argument, Context,
                              Expr::NPC_ValueDependentIsNotNull) ||
        refersToCurrentActorObject(Argument, &Context) ||
        isOwnActorObject(Argument, &Context))
      continue;
    const SourceLocation Loc =
        Default ? reportLocationIn(Default->getUsedLocation(),
                                   Default->getUsedLocation(), SM)
                : reportLocationIn(Argument->getBeginLoc(),
                                   Argument->getEndLoc(), SM);
    if (Loc.isValid() && matchRuns())
      diag(Loc, "%0 is constructed with the object of an actor, which it "
                "uses like 'this' on the actor it runs on, but this may be of "
                "another actor; give it the object of the current actor, like "
                "'this'")
          << Helper;
  }
}

/// The parameter or capture of an actor object that \p Decl points or
/// refers to, like a `CActor *_pThis` parameter, or null.
static const ValueDecl *
actorObjectRootOf(const ValueDecl *Decl,
                  llvm::SmallVectorImpl<const ValueDecl *> *Others = nullptr);

/// The actor class that \p Type points or refers to.
static const CXXRecordDecl *pointedActorClass(QualType Type);

static bool isActorOf(const Expr *Actor, const ValueDecl *Variable,
                      const Stmt *At);

static bool noneReported(const LambdaExpr *Lambda);
static bool noneReported(llvm::ArrayRef<const LambdaExpr *> Lambdas);

bool ActorDispatchThisCheck::isDispatcherType(QualType Type) const {
  if (llvm::is_contained(OtherActorDispatchers, recordName(Type)))
    return true;
  // Also a class derived from one, like `TCActorInterface` of `TCActor`.
  const CXXRecordDecl *Record = Type.getNonReferenceType()->getAsCXXRecordDecl();
  if (!Record || !Record->hasDefinition())
    return false;
  // Each base looked into once, also one that several bases share, which
  // `forallBases` looks into once per path to it.
  llvm::SmallVector<const CXXRecordDecl *, 8> Worklist{Record};
  llvm::SmallPtrSet<const CXXRecordDecl *, 16> Visited{Record};
  while (!Worklist.empty()) {
    const CXXRecordDecl *Current = Worklist.pop_back_val();
    if (!Current->hasDefinition())
      continue;
    for (const CXXBaseSpecifier &Base : Current->getDefinition()->bases()) {
      const CXXRecordDecl *BaseRecord = Base.getType()->getAsCXXRecordDecl();
      if (!BaseRecord || !Visited.insert(BaseRecord).second)
        continue;
      if (BaseRecord->getIdentifier() &&
          llvm::is_contained(OtherActorDispatchers, identifierTextOf(BaseRecord)))
        return true;
      Worklist.push_back(BaseRecord);
    }
  }
  return false;
}

/// Whether \p Function is one of the functions of `CActor` that run the
/// function they are given, `f_DispatchWithReturn` and `f_Dispatch`.
static bool isDispatchFunction(const ValueDecl *Function) {
  return Function && Function->getIdentifier() &&
         (identifierTextOf(Function) == "f_DispatchWithReturn" ||
          identifierTextOf(Function) == "f_Dispatch");
}

/// Whether \p Bind, a call of `f_Bind` or `f_BindByValue`, binds
/// `CActor::f_DispatchWithReturn` or `CActor::f_Dispatch`, which run the
/// function they are given.
static bool bindsDispatch(CMemberCall Bind) {
  const CXXMethodDecl *Method = Bind->getMethodDecl();
  const TemplateArgumentList *Arguments =
      Method ? Method->getTemplateSpecializationArgs() : nullptr;
  if (!Arguments || Arguments->size() < 1)
    return false;
  const TemplateArgument &Bound = Arguments->get(0);
  const ValueDecl *Function = Bound.getKind() == TemplateArgument::Declaration
                                  ? Bound.getAsDecl()
                                  : nullptr;
  return isDispatchFunction(Function);
}

/// The context of the translation unit the roots are told in, which a
/// constant condition is evaluated in.
static thread_local const ASTContext *s_RootContext = nullptr;

/// The lambdas that \p E can be by the source order of the assignments to a
/// local function object, also made into a function object, like
/// `TCFunction<int ()>{[this] { ... }}`, which runs it where it is run. Each
/// local and value in \p Followed has what it can be added once, also one
/// assigned itself, `fCallback = fCallback`, or a local made from another on
/// either side of a conditional, `bChoose ? fOther : fOther`.
static void
dispatchedLambdasBySource(const Expr *E,
                          llvm::SmallVectorImpl<const LambdaExpr *> &Lambdas,
                          llvm::SmallPtrSetImpl<const void *> &Followed,
                          int Depth = 0) {
  if (stackNearlyExhausted())
    return withStack(
        [&] { dispatchedLambdasBySource(E, Lambdas, Followed, Depth); });
  for (; E && Depth < 64; ++Depth) {
    if (const LambdaExpr *Lambda = asLambda(E)) {
      if (!llvm::is_contained(Lambdas, Lambda))
        Lambdas.push_back(Lambda);
      return;
    }
    E = skipWrappers(E)->IgnoreParenImpCasts();
    // Either value of a conditional, `bChoose ? TCFunction<int ()>{[this]
    // {...}} : ...`, also of closures, `bChoose ? fFirst : fSecond`, or the one
    // a constant condition chooses.
    if (const auto *Conditional = dyn_cast<AbstractConditionalOperator>(E)) {
      const llvm::SmallVector<const Expr *, 2> Arms =
          keptArms(Conditional, s_RootContext);
      for (const Expr *Arm : llvm::drop_end(Arms))
        dispatchedLambdasBySource(Arm, Lambdas, Followed, Depth + 1);
      E = Arms.back();
      continue;
    }
    const StringRef Name = recordName(E->getType());
    if (!Name.starts_with("TCFunction") && Name != "function")
      return;
    // A wrapper moved, `fg_Move(fCallback)`, or held in a local,
    // `TCFunction<int ()> fCallback{[this] { ... }}`.
    if (const auto *Move = dyn_cast<CallExpr>(E);
        Move && Move->getNumArgs() == 1 && (isMoveFunction(calleeName(Move)))) {
      E = Move->getArg(0);
      continue;
    }
    // What it was last assigned, `fCallback = [this] { ... }`, or else its
    // initializer, or, when an assignment on some paths only can be the last,
    // each of what it is initialized and assigned with.
    if (const auto *Ref = dyn_cast<DeclRefExpr>(E)) {
      const auto *Local = dyn_cast<VarDecl>(Ref->getDecl());
      if (!Local || !Local->hasLocalStorage() || isa<ParmVarDecl>(Local))
        return;
      if (const Expr *Value = assignedValueAt(Local, Ref)) {
        if (!Followed.insert(Value).second)
          return;
        E = Value;
        continue;
      }
      const auto *Function =
          dyn_cast_or_null<FunctionDecl>(Local->getParentFunctionOrMethod());
      if (!Function || !Function->getBody() || !Followed.insert(Local).second)
        return;
      if (Local->getInit())
        dispatchedLambdasBySource(Local->getInit(), Lambdas, Followed,
                                  Depth + 1);
      // Only an assignment that can run before it is given, before it or in a
      // loop around both, not after it, which can't change the copy given.
      const SourceManager &SM = Local->getASTContext().getSourceManager();
      const SourceRange At = Ref->getSourceRange();
      TCRecursive<void(const Stmt *, bool)> Visit = [&](const Stmt *S,
                                                          bool InLoop) {
        if (!S)
          return;
        if (isa<ForStmt, WhileStmt, DoStmt, CXXForRangeStmt>(S) &&
            S->getSourceRange().fullyContains(At))
          InLoop = true;
        const Expr *Target = nullptr;
        const Expr *Value = nullptr;
        if (const auto *Assign = dyn_cast<BinaryOperator>(S);
            Assign && Assign->getOpcode() == BO_Assign) {
          Target = Assign->getLHS();
          Value = Assign->getRHS();
        } else if (const auto *Call = dyn_cast<CXXOperatorCallExpr>(S);
                   Call && Call->getOperator() == OO_Equal &&
                   Call->getNumArgs() == 2) {
          Target = Call->getArg(0);
          Value = Call->getArg(1);
        }
        if (const auto *Assigned =
                Target ? dyn_cast<DeclRefExpr>(Target->IgnoreParenImpCasts())
                       : nullptr;
            Assigned && Assigned->getDecl() == Local &&
            (InLoop ||
             SM.isBeforeInTranslationUnit(S->getBeginLoc(), At.getBegin())))
          dispatchedLambdasBySource(Value, Lambdas, Followed, Depth + 1);
        // Only what can run (keptChildren), not `if (false) fWork = ...`.
        for (const Stmt *Child : keptChildren(S, Local->getASTContext()))
          Visit(Child, InLoop);
      };
      Visit(Function->getBody(), false);
      return;
    }
    if (const auto *Cast = dyn_cast<CXXFunctionalCastExpr>(E))
      E = Cast->getSubExpr();
    else if (const auto *List = dyn_cast<InitListExpr>(E);
             List && List->getNumInits() == 1)
      E = List->getInit(0);
    else if (const auto *Construct = dyn_cast<CXXConstructExpr>(E);
             Construct && Construct->getNumArgs() == 1)
      E = Construct->getArg(0);
    else
      return;
  }
}

/// The lambdas that \p E can be, also made into a function object, like
/// `TCFunction<int ()>{[this] { ... }}`, which runs it where it is run: of a
/// conditional, each value that runs (keptArms); of a local function object
/// of SynchronousFunctionTypes, what each definition that reaches where it is
/// named gives it (wrapperFlow), also through a local reference to it, not
/// one cleared, `fRead.f_Clear()`, and of one whose definitions aren't told,
/// each value the body gives it, not what a closure that refers to it gives
/// it. Each name is followed once.
/// Marks, in what dispatchedLambdas followed, a function object whose type
/// isn't one of SynchronousFunctionTypes.
static const char gc_UntoldFunctionType = 0;

static void dispatchedLambdas(const Expr *E,
                              llvm::SmallVectorImpl<const LambdaExpr *> &Lambdas,
                              llvm::SmallPtrSetImpl<const void *> &Followed,
                              int Depth = 0) {
  if (stackNearlyExhausted())
    return withStack([&] { dispatchedLambdas(E, Lambdas, Followed, Depth); });
  ASTContext *Context = const_cast<ASTContext *>(s_RootContext);
  for (; E && Context && Depth < 64; ++Depth) {
    if (const LambdaExpr *Lambda = asLambda(E)) {
      if (!llvm::is_contained(Lambdas, Lambda))
        Lambdas.push_back(Lambda);
      return;
    }
    E = skipWrappers(E)->IgnoreParenImpCasts();
    if (const auto *Conditional = dyn_cast<AbstractConditionalOperator>(E)) {
      for (const Expr *Arm : keptArms(Conditional, Context))
        dispatchedLambdas(Arm, Lambdas, Followed, Depth + 1);
      return;
    }
    // A function object whose type the options don't tell as one of
    // SynchronousFunctionTypes is left to the source-order walk.
    if (!isSynchronousFunctionType(E->getType(), *Context)) {
      Followed.insert(&gc_UntoldFunctionType);
      return;
    }
    // A function object moved, `fg_Move(fCallback)`.
    if (const CallExpr *Move = asCallTo(E, vocabulary().MoveFunctions.names());
        Move && Move->getNumArgs() == 1) {
      E = Move->getArg(0);
      continue;
    }
    if (const auto *Local =
            dyn_cast_or_null<VarDecl>(namedDecl(E, *Context))) {
      const auto *Function =
          dyn_cast_or_null<FunctionDecl>(Local->getParentFunctionOrMethod());
      if (!Function || !Function->getBody() || isa<ParmVarDecl>(Local) ||
          !Local->hasLocalStorage() || !Followed.insert(E).second)
        return;
      CFlowCache &Cache = sharedFlowCache();
      const Stmt *Body = Function->getBody();
      if (const VarDecl *Wrapper =
              Cache.aliasedWrapper(Function, Body, Local, *Context))
        Local = Wrapper;
      const CWrapperFlow &Flow =
          Cache.wrapperFlow(Function, Body, Local, *Context);
      if (!Flow.bTold) {
        for (const Expr *Value : Flow.Given)
          dispatchedLambdas(Value, Lambdas, Followed, Depth + 1);
        return;
      }
      const auto Reaching = Flow.Reaching.find(E);
      for (unsigned iDefinition = 0; iDefinition < Flow.Definitions.size();
           ++iDefinition)
        if ((Reaching == Flow.Reaching.end() ||
             Reaching->second.test(iDefinition)) &&
            Flow.Definitions[iDefinition].Value)
          dispatchedLambdas(Flow.Definitions[iDefinition].Value, Lambdas,
                            Followed, Depth + 1);
      return;
    }
    if (const auto *Cast = dyn_cast<CXXFunctionalCastExpr>(E))
      E = Cast->getSubExpr();
    else if (const auto *List = dyn_cast<InitListExpr>(E);
             List && List->getNumInits() == 1)
      E = List->getInit(0);
    else if (const auto *Construct = dyn_cast<CXXConstructExpr>(E);
             Construct && Construct->getNumArgs() == 1)
      E = Construct->getArg(0);
    else
      return;
  }
}

/// The lambdas that \p E can be.
static llvm::SmallVector<const LambdaExpr *, 2> dispatchedLambdas(const Expr *E) {
  if (stackNearlyExhausted())
    return withStack([&] { return dispatchedLambdas(E); });
  llvm::SmallVector<const LambdaExpr *, 2> Lambdas;
  llvm::SmallPtrSet<const void *, 4> Followed;
  dispatchedLambdas(E, Lambdas, Followed);
  // Only those the source order finds too: the flow also finds one assigned
  // on a way where the dispatch's actor is the actor of what it captures,
  // `DispatchActor = fg_Move(_Actor);` beside `fToDispatch = [pActor] {...}`
  // of `pActor = fg_GetInternalActor(_Actor)`, which the actor of a handle
  // can't pair with per way.
  llvm::SmallVector<const LambdaExpr *, 2> BySource;
  llvm::SmallPtrSet<const void *, 4> SourceFollowed;
  dispatchedLambdasBySource(E, BySource, SourceFollowed);
  if (Followed.contains(&gc_UntoldFunctionType))
    return BySource;
  llvm::erase_if(Lambdas, [&](const LambdaExpr *Lambda) {
    return !llvm::is_contained(BySource, Lambda);
  });
  return Lambdas;
}

bool ActorDispatchThisCheck::matchRuns() {
  if (!MatchRuns) {
    MatchRuns = true;
    for (const auto &[Id, Node] : Match->Nodes.getMap())
      if (const Stmt *S = Node.get<Stmt>();
          S && !runsWhereItIs(S, *Match->Context))
        MatchRuns = false;
  }
  return *MatchRuns;
}

void ActorDispatchThisCheck::check(const MatchFinder::MatchResult &Result) {
  // Nothing in a translation unit with an error that stops it from compiling
  // (hasUncompilableErrors): no flow is built there, and what the errors leave
  // can't be relied on.
  if (hasUncompilableErrors(*Result.Context))
    return;
  if (Repeated.repeated(Result))
    return;
  // Only while this match is checked, not past it into the next
  // translation unit, whose context it isn't.
  s_RootContext = Result.Context;
  const llvm::scope_exit ClearRootContext([] { s_RootContext = nullptr; });
  // Not a call given what can't be the object of an actor, like those an
  // await makes, `await_transform(...)`, which most calls are: told before
  // the parents, which deeply nested awaits have many of.
  if (const auto *Call = Result.Nodes.getNodeAs<CallExpr>("given")) {
    const FunctionDecl *Callee = functionCalledBy(Call);
    if (!Callee ||
        llvm::none_of(Callee->parameters(), [&](const ParmVarDecl *Parameter) {
          return takesActorObject(Parameter);
        }))
      return;
  }
  // What a template is instantiated as, not the template, whose types and
  // calls its instantiations tell. What can't run isn't reported
  // (matchRuns).
  for (const auto &[Id, Node] : Result.Nodes.getMap())
    if (Node.get<Stmt>() && isInTemplatePattern(Node, *Result.Context))
      return;
  Match = &Result;
  MatchRuns.reset();
  const llvm::scope_exit ClearMatch([&] { Match = nullptr; });
  if (const auto *Call = Result.Nodes.getNodeAs<CallExpr>("given")) {
    reportGivenActorObjects(Call, *Result.SourceManager, *Result.Context);
    return;
  }
  if (const auto *Construct =
          Result.Nodes.getNodeAs<CXXConstructExpr>("helperConstruct")) {
    const CXXConstructorDecl *Constructor = Construct->getConstructor();
    if (!isActorHelper(Constructor->getParent()) ||
        Constructor->isCopyOrMoveConstructor() ||
        Result.SourceManager->isInSystemHeader(Constructor->getLocation()))
      return;
    llvm::SmallVector<const Expr *, 4> Arguments;
    for (unsigned iArgument = 0; iArgument < Construct->getNumArgs() &&
                                 iArgument < Constructor->getNumParams();
         ++iArgument)
      if (pointsToActorObject(
              Constructor->getParamDecl(iArgument)->getType()) &&
          !isGivenOn(Construct->getArg(iArgument)))
        Arguments.push_back(Construct->getArg(iArgument));
    reportHelperConstruction(Constructor->getParent(), Arguments,
                             *Result.SourceManager, *Result.Context);
    return;
  }
  if (const auto *Call = Result.Nodes.getNodeAs<CallExpr>("construct")) {
    const std::optional<CConstruction> Construction =
        constructionOf(Call, *Result.Context);
    // Not one inside another's construction (`TCConstruct` giving on what
    // `fg_Construct` was given), verified where that is called.
    if (!Construction || !isActorHelper(Construction->Class) ||
        Construction->Offset > Call->getNumArgs() ||
        inConstructMachinery(Call, *Result.Context))
      return;
    const CXXRecordDecl *Helper = Construction->Class;
    llvm::SmallVector<const Expr *, 4> Arguments(
        llvm::drop_begin(Call->arguments(), Construction->Offset));
    reportHelperConstruction(Helper, Arguments, *Result.SourceManager,
                             *Result.Context);
    return;
  }
  if (const auto *Call = Result.Nodes.getNodeAs<CallExpr>("actorCall")) {
    // The actor and the arguments after it: the object of a call of the
    // operator by its name, `Actor.operator()(...)`, else the first.
    const CMemberCall ByName = memberCallOf(Call);
    const Expr *Actor =
        ByName ? ByName->getImplicitObjectArgument()
               : (Call->getNumArgs() >= 1 ? Call->getArg(0) : nullptr);
    const unsigned First = ByName ? 0 : 1;
    if (!Actor || Call->getNumArgs() < First + 2 ||
        !isDispatcherType(Actor->getType()))
      return;
    // Also kept in an unchanged local, `auto fDispatch =
    // &CActor::f_DispatchWithReturn<int>; Actor(fDispatch, ...)`.
    const auto *Address = dyn_cast<UnaryOperator>(
        skipWrappers(
            unchangedLocalValue(Call->getArg(First)->IgnoreParenImpCasts()))
            ->IgnoreParenImpCasts());
    const auto *Named =
        Address && Address->getOpcode() == UO_AddrOf
            ? dyn_cast<DeclRefExpr>(Address->getSubExpr()->IgnoreParens())
            : nullptr;
    if (!Named || !isDispatchFunction(Named->getDecl()))
      return;
    llvm::SmallVector<const LambdaExpr *, 2> Lambdas;
    for (unsigned iArgument = First + 1; iArgument < Call->getNumArgs();
         ++iArgument)
      llvm::append_range(Lambdas, dispatchedLambdas(Call->getArg(iArgument)));
    if (Call->getNumArgs() <= First + 2 && noneReported(Lambdas))
      return;
    const bool Own = isOwnActor(Actor, *Result.Context);
    if (!Own)
      for (unsigned iArgument = First + 2; iArgument < Call->getNumArgs();
           ++iArgument)
        reportGivenObject(Call->getArg(iArgument), *Result.SourceManager,
                          *Result.Context);
    for (const LambdaExpr *Lambda : Lambdas)
      if (Own)
        reportOnOwnActor(Lambda, Actor, *Result.SourceManager);
      else
        reportCapturedThis(Lambda, Actor, *Result.SourceManager,
                           *Result.Context);
    return;
  }
  if (const CMemberCall Bind = memberCallOf(Result.Nodes.getNodeAs<CallExpr>("bind"))) {
    if (!bindsDispatch(Bind) || Bind->getNumArgs() < 1)
      return;
    for (const LambdaExpr *Lambda : dispatchedLambdas(Bind->getArg(0))) {
      if (noneReported(Lambda))
        continue;
      if (isOwnActor(Bind->getImplicitObjectArgument(), *Result.Context))
        reportOnOwnActor(Lambda, Bind->getImplicitObjectArgument(),
                         *Result.SourceManager);
      else
        reportCapturedThis(Lambda, Bind->getImplicitObjectArgument(),
                           *Result.SourceManager, *Result.Context);
    }
    return;
  }
  if (const auto *Functor =
          Result.Nodes.getNodeAs<CXXConstructExpr>("functor")) {
    const Expr *Actor = Functor->getArg(0);
    const llvm::SmallVector<const LambdaExpr *, 2> Lambdas =
        dispatchedLambdas(Functor->getArg(1));
    if (noneReported(Lambdas))
      return;
    if (isOwnActor(Actor, *Result.Context)) {
      for (const LambdaExpr *Own : Lambdas)
        reportOnOwnActor(Own, Actor, *Result.SourceManager);
      return;
    }
    for (const LambdaExpr *Lambda : Lambdas)
      reportCapturedThis(Lambda, Actor, *Result.SourceManager, *Result.Context);
    return;
  }
  if (const auto *Dispatch = Result.Nodes.getNodeAs<CallExpr>("dispatch")) {
    // The function called, also through an unchanged local pointer to it,
    // and copies of that, `auto fCopy = fDispatch;`.
    StringRef Name = calleeName(Dispatch);
    if (!Dispatch->getDirectCallee()) {
      const FunctionDecl *Function = functionCalledBy(Dispatch);
      Name = Function && Function->getIdentifier() ? identifierTextOf(Function) : "";
      if (Name != "fg_Dispatch" && Name != "fg_CallSafeDispatchedOn" &&
          Name != "fg_ConcurrentDispatch")
        return;
    }
    llvm::SmallVector<const LambdaExpr *, 2> Lambdas;
    const Expr *Actor = nullptr;
    // What is given to the function after it, which it is called with on
    // the other actor.
    unsigned iGiven = 0;
    if (Name == "fg_ConcurrentDispatch") {
      if (Dispatch->getNumArgs() >= 1)
        Lambdas = dispatchedLambdas(Dispatch->getArg(0));
      iGiven = 1;
    } else if (Dispatch->getNumArgs() >= 2) {
      // Of a functor, what follows is the subscription it keeps, not what
      // the lambda is given.
      const bool Functor =
          Name == "fg_ActorFunctor" || Name == "fg_ActorFunctorWeak";
      Lambdas = dispatchedLambdas(Dispatch->getArg(1));
      if ((Functor || Dispatch->getNumArgs() == 2) && noneReported(Lambdas))
        return;
      if (isOwnActor(Dispatch->getArg(0), *Result.Context)) {
        for (const LambdaExpr *Own : Lambdas)
          reportOnOwnActor(Own, Dispatch->getArg(0), *Result.SourceManager);
        if (Functor)
          return;
        // What is given to it, which can be the object of another actor,
        // `fg_Dispatch(fg_ThisActor(this), fRead, pOther)`, also as either of
        // a conditional, `bChoose ? pOther : this`, but not the object of the
        // actor it runs on, `fg_Dispatch(fg_ThisActor(pOwn), fRead, pOwn)`.
        for (unsigned iArgument = 2; iArgument < Dispatch->getNumArgs();
             ++iArgument) {
          llvm::SmallVector<const ValueDecl *, 2> Roots;
          // Where it names each itself.
          llvm::DenseMap<const ValueDecl *, const DeclRefExpr *> Named;
          TCRecursive<void(const Expr *, int)> Collect = [&](const Expr *E,
                                                               int Depth) {
            if (!E || Depth > 16)
              return;
            E = E->IgnoreParenImpCasts();
            if (const auto *Conditional =
                    dyn_cast<AbstractConditionalOperator>(E)) {
              for (const Expr *Arm : keptArms(Conditional))
                Collect(Arm, Depth + 1);
              return;
            }
            if (const auto *Comma = dyn_cast<BinaryOperator>(E);
                Comma && Comma->getOpcode() == BO_Comma)
              return Collect(Comma->getRHS(), Depth + 1);
            if (const auto *Cast = dyn_cast<ExplicitCastExpr>(E))
              return Collect(Cast->getSubExpr(), Depth + 1);
            if (const auto *Ref = dyn_cast<DeclRefExpr>(E)) {
              Named.try_emplace(Ref->getDecl(), Ref);
              if (const ValueDecl *First =
                      actorObjectRootOf(Ref->getDecl(), &Roots))
                Roots.push_back(First);
            }
          };
          Collect(Dispatch->getArg(iArgument), 0);
          const auto *Other = llvm::find_if(Roots, [&](const ValueDecl *Root) {
            return !isActorOf(Dispatch->getArg(0), Root,
                              Named.lookup(Root) ? static_cast<const Stmt *>(
                                                       Named.lookup(Root))
                                                 : Dispatch);
          });
          if (Other == Roots.end())
            continue;
          const ValueDecl *Root = *Other;
          const SourceLocation Loc = reportLocationIn(
              Dispatch->getArg(iArgument)->getBeginLoc(),
              Dispatch->getArg(iArgument)->getEndLoc(), *Result.SourceManager);
          if (Loc.isValid() && matchRuns())
            diag(Loc, "the object of actor %0 is given to a function that runs "
                      "on another actor, where using it races with its own "
                      "actor; give copies of what it needs instead")
                << pointedActorClass(Root->getType());
        }
        return;
      }
      Actor = Dispatch->getArg(0);
      iGiven = Functor ? Dispatch->getNumArgs() : 2;
    }
    for (unsigned iArgument = iGiven;
         iGiven && iArgument < Dispatch->getNumArgs(); ++iArgument)
      reportGivenObject(Dispatch->getArg(iArgument), *Result.SourceManager,
                        *Result.Context, Actor);
    for (const LambdaExpr *Lambda : Lambdas)
      reportCapturedThis(Lambda, Actor, *Result.SourceManager,
                         *Result.Context);
    return;
  }
  // A timer callback, `fg_RegisterTimer(Period, Lambda, Actor)`, runs on the
  // actor it is given, or the current one.
  if (const auto *Timer = Result.Nodes.getNodeAs<CallExpr>("timer")) {
    if (Timer->getNumArgs() < 2)
      return;
    for (const LambdaExpr *Lambda : dispatchedLambdas(Timer->getArg(1))) {
      if (noneReported(Lambda))
        continue;
      // On the own actor, given or the current one when it is empty, it can't
      // use the object of another actor it captures.
      if (Timer->getNumArgs() < 3 || isEmptyActor(Timer->getArg(2)) ||
          isOwnActor(Timer->getArg(2), *Result.Context))
        reportOnOwnActor(Lambda,
                         Timer->getNumArgs() >= 3 ? Timer->getArg(2) : nullptr,
                         *Result.SourceManager);
      else
        reportCapturedThis(Lambda, Timer->getArg(2), *Result.SourceManager,
                           *Result.Context);
    }
    return;
  }
  const auto *Divide = Result.Nodes.getNodeAs<Expr>("divide");
  const Expr *Left = nullptr;
  const Expr *Right = nullptr;
  if (const auto *Operator = dyn_cast<CXXOperatorCallExpr>(Divide)) {
    if (Operator->getNumArgs() != 2)
      return;
    Left = Operator->getArg(0);
    Right = Operator->getArg(1);
  } else if (const CMemberCall Named = memberCallOf(Divide)) {
    if (Named->getNumArgs() != 1)
      return;
    Left = Named->getImplicitObjectArgument();
    Right = Named->getArg(0);
  } else if (const auto *Binary = dyn_cast<BinaryOperator>(Divide)) {
    Left = Binary->getLHS();
    Right = Binary->getRHS();
  } else
    return;
  const llvm::SmallVector<const LambdaExpr *, 2> Lambdas =
      dispatchedLambdas(Right);
  if (Lambdas.empty())
    return;

  // `g_Dispatch(Actor) / Lambda` runs on `Actor`, and `Actor / Lambda` too,
  // also through a local that keeps the dispatcher.
  Left = skipWrappers(unchangedLocalValue(Left));
  // `self / Lambda` and `g_Dispatch / Lambda` run on the current actor, where
  // the object of another actor it captures can't be used, also `self` of
  // another object, `pOther->self / Lambda`, which dispatches to the current
  // actor too, and `_pThis->self` in a static function, which runs on the
  // actor of `_pThis`.
  if (const StringRef Current = recordName(Left->getType());
      Current == "CThisActor" || Current == "CDispatchHelper") {
    for (const LambdaExpr *Lambda : Lambdas)
      reportOnOwnActor(Lambda, nullptr, *Result.SourceManager);
    return;
  }
  if (!isDispatcherType(Left->getType()))
    return;
  const Expr *Actor = Left;
  // Past the subscription given to a functor helper, `g_ActorFunctor(Actor)(
  // fg_Move(Subscription))`, to the actor it was given, or else to the helper
  // given none, `g_ActorFunctor(fg_Move(Subscription))`, which makes it run on
  // the current actor.
  const Expr *Given = Left;
  for (int Depth = 0; Depth < 4; ++Depth) {
    const auto *Call = dyn_cast<CXXOperatorCallExpr>(Given);
    if (!Call || Call->getOperator() != OO_Call || Call->getNumArgs() != 2 ||
        isDispatcherType(Call->getArg(1)->getType()))
      break;
    Given = skipWrappers(Call->getArg(0));
  }
  if (recordName(Given->getType()) == "TCActorFunctorHelper") {
    for (const LambdaExpr *Lambda : Lambdas)
      reportOnOwnActor(Lambda, nullptr, *Result.SourceManager);
    return;
  }
  if (const auto *Call = dyn_cast<CXXOperatorCallExpr>(Given);
      Call && Call->getOperator() == OO_Call && Call->getNumArgs() == 2)
    Actor = Call->getArg(1);
  else if (const auto *Call = dyn_cast<CallExpr>(Left);
           Call && !isa<CXXOperatorCallExpr>(Call) && Call->getNumArgs() == 1 &&
           recordName(Call->getType()).starts_with("CDispatchHelper"))
    Actor = Call->getArg(0);
  // `Actor.f_Dispatch() / Lambda` dispatches to the actor it is called on.
  else if (const CMemberCall Call = memberCallOf(Left);
           Call && Call->getNumArgs() == 0 &&
           recordName(Call->getType()).starts_with("CDispatchHelper"))
    Actor = Call->getImplicitObjectArgument();
  if (noneReported(Lambdas))
    return;
  const bool Own = isOwnActor(Actor, *Result.Context);
  for (const LambdaExpr *Lambda : Lambdas)
    if (Own)
      reportOnOwnActor(Lambda, Actor, *Result.SourceManager);
    else
      reportCapturedThis(Lambda, Actor, *Result.SourceManager, *Result.Context);
}

/// Whether \p E designates, or points to, the storage of the object itself,
/// like `m_Value`, `&m_Values[0]` or an entry of a collection member,
/// `m_Map[Key]`, also what can't be told apart from them, but not what a
/// pointer or reference member points to, like the value of `mp_pInternal`,
/// which can be of another actor, nor a value a member function made from it
/// (objectRelation).
static bool isIntoObject(const Expr *E, ASTContext *Context) {
  if (!E)
    return false;
  const CObjectRelation Of = objectRelation(
      E, [](const Expr *Object) { return isa<CXXThisExpr>(Object); }, Context);
  return Of.Kind != EObjectRelation::Unrelated && !Of.bThroughPointer &&
         !isCopyStorage(Of);
}

/// What the pointer \p Variable that \p Lambda copies can be when it is
/// captured: what it is pointed at on every path before the lambda, or else
/// what it is made from, and what it is pointed at after that on some paths,
/// like `if (bUse) pValue = &m_Value;`.
static llvm::SmallVector<const Expr *, 4>
capturedValues(const LambdaCapture &Capture, const VarDecl *Variable,
               const LambdaExpr *Lambda, ASTContext &Context) {
  llvm::SmallVector<const Expr *, 4> Values;
  // A copy of a pointer through a reference to it, `[pAlias]` with `int
  // *&pAlias = pValue`, is a copy of the pointer.
  if (Capture.getCaptureKind() == LCK_ByCopy)
    for (int Depth = 0; Depth < 4 && Variable->getType()->isReferenceType() &&
                        Variable->getInit();
         ++Depth) {
      const auto *Init =
          dyn_cast<DeclRefExpr>(Variable->getInit()->IgnoreParenImpCasts());
      const auto *Aliased = Init ? dyn_cast<VarDecl>(Init->getDecl()) : nullptr;
      if (!Aliased || !Aliased->hasLocalStorage())
        break;
      Variable = Aliased;
    }
  if (Variable->getType()->isReferenceType()) {
    Values.push_back(Variable->getInit());
    return Values;
  }
  // A pointer captured by reference is what it is pointed at when the lambda
  // runs: what it is made from, or any assignment.
  const bool ByReference = Capture.getCaptureKind() != LCK_ByCopy;
  const Expr *Assigned =
      ByReference ? nullptr
                  : assignedOnEveryPathBefore(Lambda, Variable, Context);
  Values.push_back(Assigned ? Assigned : Variable->getInit());
  const auto *Function =
      dyn_cast_or_null<FunctionDecl>(Variable->getParentFunctionOrMethod());
  if (!Function || !Function->getBody())
    return Values;
  const SourceManager &SM = Context.getSourceManager();
  const SourceLocation From =
      Assigned ? Assigned->getEndLoc() : Variable->getLocation();
  // Also through local references to it, `int *&pAlias = pValue`, also when
  // bound to either of a conditional, `int *&pAlias = bChoose ? pValue :
  // pOther`, and to those, `int *&pOther = pAlias`, each declared after what
  // it refers to.
  llvm::SmallPtrSet<const VarDecl *, 4> Aliases{Variable};
  TCRecursive<void(const Stmt *)> CollectAliases = [&](const Stmt *S) {
    if (!S)
      return;
    if (const auto *Declaration = dyn_cast<DeclStmt>(S))
      for (const Decl *D : Declaration->decls())
        if (const auto *Alias = dyn_cast<VarDecl>(D);
            Alias && Alias->getType()->isReferenceType() && Alias->getInit())
          for (const DeclRefExpr *Init : assignedVariables(Alias->getInit()))
            if (isa<VarDecl>(Init->getDecl()) &&
                Aliases.contains(cast<VarDecl>(Init->getDecl())))
              Aliases.insert(Alias);
    for (const Stmt *Child : keptChildren(S))
      CollectAliases(Child);
  };
  CollectAliases(Function->getBody());
  auto IsVariable = [&](const Expr *E) {
    const auto *Ref = dyn_cast<DeclRefExpr>(E->IgnoreParenImpCasts());
    const auto *Target = Ref ? dyn_cast<VarDecl>(Ref->getDecl()) : nullptr;
    return Target && Aliases.contains(Target);
  };
  auto Between = [&](const Expr *Change) {
    return ByReference ||
           (SM.isBeforeInTranslationUnit(From, Change->getBeginLoc()) &&
            SM.isBeforeInTranslationUnit(Change->getEndLoc(),
                                         Lambda->getBeginLoc()));
  };
  // What a local pointer given by reference holds where it is given,
  // `fg_Swap(pValue, pOther)`, which is what the other gets.
  auto HeldValue = [](const Expr *Argument) {
    const auto *Ref = dyn_cast<DeclRefExpr>(Argument->IgnoreParenImpCasts());
    const auto *Local = Ref ? dyn_cast<VarDecl>(Ref->getDecl()) : nullptr;
    if (!Local || !Local->hasLocalStorage() || isa<ParmVarDecl>(Local) ||
        !Local->getType()->isPointerType() || !Argument->isGLValue())
      return Argument;
    const Expr *Value = assignedValueAt(Local, Ref);
    return Value ? Value : Argument;
  };
  // Of a change that can run where it is (runsWhereItIs), not one in a
  // branch a constant condition skips, `if (c_bUseActorConfig) pConfig =
  // &m_Config;`.
  auto Add = [&](const Stmt *Change, const Expr *Value) {
    if (runsWhereItIs(Change, Context))
      Values.push_back(Value);
  };
  TCRecursive<void(const Stmt *)> Collect = [&](const Stmt *S) {
    if (!S)
      return;
    if (const auto *Assign = dyn_cast<BinaryOperator>(S);
        Assign && Assign->getOpcode() == BO_Assign &&
        IsVariable(Assign->getLHS()) && Between(Assign))
      Add(Assign, Assign->getRHS());
    // Exchanged, `fg_Exchange(pValue, &m_Value)`, or swapped, `fg_Swap(pValue,
    // pOther)`, which gives it what the other has.
    if (const auto *Call = dyn_cast<CallExpr>(S);
        Call && Call->getNumArgs() == 2 &&
        (isExchangeFunction(calleeName(Call))) && IsVariable(Call->getArg(0)) &&
        Between(Call))
      Add(Call, HeldValue(Call->getArg(1)));
    // Pointed by a function whose body can be seen at what it is given,
    // `fg_Set(pValue, m_Value)` of `o_pValue = &_Value;`, also a local
    // lambda, whose call operator gets the lambda first.
    if (const auto *Call = dyn_cast<CallExpr>(S); Call && Between(Call)) {
      const FunctionDecl *Callee =
          Call->getDirectCallee() ? Call->getDirectCallee()->getDefinition()
                                  : nullptr;
      const unsigned Offset = argumentShift(Call, Callee);
      if (Callee && Callee->getBody())
        for (const CSetParameter &Set : setParameters(Callee))
          if (Set.Target + Offset < Call->getNumArgs() &&
              Set.Source + Offset < Call->getNumArgs() &&
              setTargetArgument(Call, Set, Offset) &&
              IsVariable(setTargetArgument(Call, Set, Offset))) {
            const Expr *Given = Call->getArg(Set.Source + Offset);
            Add(Call, Set.Addressed ? Given : HeldValue(Given));
          }
    }
    if (const auto *Call = dyn_cast<CallExpr>(S); Call && Between(Call))
      if (const auto [Left, Right] = swappedArguments(Call); Left) {
        if (IsVariable(Left))
          Add(Call, HeldValue(Right));
        if (IsVariable(Right))
          Add(Call, HeldValue(Left));
      }
    for (const Stmt *Child : keptChildren(S))
      Collect(Child);
  };
  Collect(Function->getBody());
  return Values;
}

/// The class of the actor whose object a value of \p Type points or refers
/// to, if it does, also through a reference to a pointer, `CApp *const &`.
static const CXXRecordDecl *pointedActorClass(QualType Type) {
  if (Type->isReferenceType() && Type.getNonReferenceType()->isPointerType())
    Type = Type.getNonReferenceType();
  if (!Type->isPointerType() && !Type->isReferenceType())
    return nullptr;
  const CXXRecordDecl *Record = Type->getPointeeType()->getAsCXXRecordDecl();
  return Record && isActorClass(Record) ? Record : nullptr;
}

/// Whether \p Actor is the actor of the object that \p Variable points or
/// refers to where it is read at \p At: each object the handle is of
/// (handleObjects), `fg_ThisActor(_pActor)` or `_pActor->self`, also through
/// a local handle, is \p Variable or an alias of it, and \p Variable holds the
/// same where the handle reads it and at \p At, in either order
/// (localSlotUnchangedBetween), `fg_Dispatch(fg_ThisActor(_pActor), fRead,
/// _pActor)`; a reference, which can't be bound to another, always does.
static bool isActorOf(const Expr *Actor, const ValueDecl *Variable,
                      const Stmt *At) {
  ASTContext &Context = const_cast<ASTContext &>(Variable->getASTContext());
  const std::optional<llvm::SmallVector<const Expr *, 2>> Objects =
      handleObjects(Actor, Context);
  if (!Objects)
    return false;
  const auto *Local = dyn_cast<VarDecl>(Variable);
  auto Unchanged = [&](const Stmt *Read) {
    if (!Local || (Local->getType()->isReferenceType() &&
                   !Local->getType().getNonReferenceType()->isPointerType()))
      return true;
    CSlot Slot;
    Slot.Variable = Local;
    return At && (localSlotUnchangedBetween(Slot, Read, At, Context) ||
                  localSlotUnchangedBetween(Slot, At, Read, Context));
  };
  // Each object is where what Variable points or refers to lives, the one
  // object a parameter is given (storageRootsOf), and Variable holds the same
  // where the handle reads it.
  const bool Of = llvm::all_of(*Objects, [&](const Expr *Object) {
    const CStorageRoots Roots =
        Object->getType()->isPointerType()
            ? pointeeRootsOf(Object, Context)
            : storageRootsOf(Object, Context);
    return !Roots.Roots.empty() &&
           llvm::all_of(Roots.Roots,
                        [&](const CStorageRoot &Root) {
                          return Root.Variable == Variable && !Root.bPart;
                        }) &&
           Unchanged(Object);
  });
  return Of;
}

/// Whether \p Root can be the storage of the object of the actor a member
/// function runs on: the object, what it holds by value, what owners it holds
/// own (OwnerTypes), or what can't be told, but what a pointer or reference
/// member points or refers to.
static bool isOfOwnObject(const CStorageRoot &Root) {
  switch (Root.Kind) {
  case ERootKind::Actor:
    return !Root.Variable;
  case ERootKind::Owned:
    return Root.Outer == ERootKind::Actor && !Root.Variable;
  // Not what a raw pointer or a reference the object holds refers to, which
  // is apart from it (targetToldByOwnClass).
  case ERootKind::Unknown:
    return !Root.Member;
  case ERootKind::Static:
  case ERootKind::ThreadLocal:
  case ERootKind::UnsafeThis:
  case ERootKind::Object:
  case ERootKind::Frame:
  case ERootKind::Temporary:
  case ERootKind::Parameter:
    return false;
  }
  return true;
}

/// What \p Lambda initializes the copy \p Capture keeps with.
static const Expr *capturedInit(const LambdaExpr *Lambda,
                                const LambdaCapture &Capture) {
  for (const LambdaCapture &Each : Lambda->captures())
    if (Each.capturesVariable() && Capture.capturesVariable() &&
        Each.getCapturedVar() == Capture.getCapturedVar())
      return captureInitOf(Lambda, Each);
  return nullptr;
}

/// Where what the record \p Captured, which \p Lambda copies, carries into
/// its body points, of each member the body reads: a record holds what is put
/// in each of its members, so of each name of the copy in the body, the
/// pointer or reference member loaded from it, past the records it holds by
/// value, `Copy.m_pValue`, whose pointee the body uses (storageUsesOf), points
/// where that member was given (storageRootsOf). A pointer only compared or
/// tested uses nothing; a record of only values carries nothing.
static CStorageRoots carriedRoots(const LambdaExpr *Lambda,
                                  const LambdaCapture &Capture,
                                  ASTContext &Context) {
  CStorageRoots Carried;
  const auto *Captured = capturedVariableOf(Capture);
  if (!Captured || Capture.getCaptureKind() != LCK_ByCopy)
    return Carried;
  const QualType Type = Captured->getType().getNonReferenceType();
  if (!Type->isRecordType() || !holdsBorrowed(Type, Context))
    return Carried;
  for (const CXXMethodDecl *Operator : runningOperators(Lambda)) {
    const Stmt *Body = Operator->getBody();
    if (!Body)
      continue;
    for (const DeclRefExpr *Name :
         sharedFlowCache().namesIn(Operator, Body, Captured, Context)) {
      // The member it is read through, past parentheses and conversions to a
      // base, and the members of records it holds by value.
      const Expr *Part = Name;
      const MemberExpr *Loaded = nullptr;
      llvm::SmallVector<const FieldDecl *, 2> Path;
      for (int Depth = 0; Depth < 64 && !Loaded; ++Depth) {
        const auto Parents = instantiatedParents(*Part, Context);
        const Expr *Up = Parents.empty() ? nullptr : Parents[0].get<Expr>();
        if (const auto *Cast = dyn_cast_or_null<ImplicitCastExpr>(Up);
            (Cast && (Cast->getCastKind() == CK_NoOp ||
                      Cast->getCastKind() == CK_UncheckedDerivedToBase ||
                      Cast->getCastKind() == CK_DerivedToBase)) ||
            isa_and_nonnull<ParenExpr>(Up)) {
          Part = Up;
          continue;
        }
        const auto *Member = dyn_cast_or_null<MemberExpr>(Up);
        const auto *Field =
            Member ? dyn_cast<FieldDecl>(Member->getMemberDecl()) : nullptr;
        if (!Field || Member->isArrow() || Member->getBase() != Part)
          break;
        Path.push_back(Field);
        if (Field->getType()->isPointerType() ||
            Field->getType()->isReferenceType())
          Loaded = Member;
        else if (Field->getType()->isRecordType())
          Part = Member;
        else
          break;
      }
      if (!Loaded)
        continue;
      // What a pointer member points to, what a reference member refers to.
      const unsigned Level =
          cast<FieldDecl>(Loaded->getMemberDecl())->getType()->isPointerType()
              ? 1
              : 0;
      if (storageUsesOf(Loaded, Level, Context).none())
        continue;
      // What the member held where the record was copied, by the values that
      // reach the capture (localSlotValues): a member replaced before the
      // capture carries the last value.
      CSlot Slot;
      Slot.Variable = Captured;
      Slot.Path.assign(Path.begin(), Path.end());
      const Expr *Copied = capturedInit(Lambda, Capture);
      const CSlotValues Values =
          Copied ? localSlotValues(Slot, Copied, Context) : CSlotValues{{}, false};
      const bool Told =
          Values.Told && !Values.Values.empty() &&
          llvm::all_of(Values.Values, [](const CSlotValue &Value) {
            return Value.Kind == CSlotValue::EKind::Value && Value.Value;
          });
      CStorageRoots Roots;
      if (Told)
        for (const CSlotValue &Value : Values.Values)
          llvm::append_range(Roots.Roots,
                             (Level ? pointeeRootsOf(Value.Value, Context)
                                    : storageRootsOf(Value.Value, Context))
                                 .Roots);
      if (!Told)
        Roots = storageRootsOf(Loaded, Context, Level);
      for (const CStorageRoot &Root : Roots.Roots)
        if (!llvm::is_contained(Carried.Roots, Root))
          Carried.Roots.push_back(Root);
    }
  }
  return Carried;
}

bool ActorDispatchThisCheck::reportCapturedThisOfActor(
    const LambdaExpr *Lambda, const SourceManager &SM, ASTContext &Context) {
  const CXXRecordDecl *Record = enclosingThisClass(Lambda);
  if (!Record || !isActorClass(Record))
    return false;

  for (const LambdaCapture &Capture : Lambda->captures()) {
    bool CapturesThis =
        Capture.capturesThis() && Capture.getCaptureKind() != LCK_StarThis;
    // `[pThis = this]`, or `[pThis]` with `auto *pThis = this`.
    if (!CapturesThis && Capture.capturesVariable()) {
      if (const auto *Variable =
              dyn_cast<VarDecl>(Capture.getCapturedVar());
          Variable)
        CapturesThis = isCapturedAliasOfThis(Variable, /*OwnObject=*/true);
    }
    // A pointer or reference into the object, `[pValue = &m_Value]` or
    // `[&Value = m_Value]`, also through a local, `auto &Value = m_Value`.
    // Also a binding of what refers into it, `auto &[Value] = m_State;`.
    if (!CapturesThis && Capture.capturesVariable() &&
        Capture.getCaptureKind() == LCK_ByRef)
      if (const auto *Binding = dyn_cast<BindingDecl>(Capture.getCapturedVar()))
        if (const auto *Decomposition =
                dyn_cast_or_null<VarDecl>(Binding->getDecomposedDecl());
            Decomposition && Decomposition->getType()->isReferenceType() &&
            isIntoObject(Decomposition->getInit(), &Context))
          CapturesThis = true;
    if (!CapturesThis && Capture.capturesVariable())
      if (const auto *Variable = dyn_cast<VarDecl>(Capture.getCapturedVar());
          Variable && Variable->hasLocalStorage() &&
          (Variable->getType()->isPointerType() ||
           Variable->getType()->isReferenceType() ||
           Capture.getCaptureKind() == LCK_ByRef) &&
          !(Capture.getCaptureKind() == LCK_ByCopy &&
            !Variable->isInitCapture() &&
            !Variable->getType().getNonReferenceType()->isPointerType())) {
        // A local pointer copied into the lambda points where it points where
        // it is captured, by what reaches there; an init capture is what it
        // is made with; one captured by reference where it is pointed at
        // anywhere (capturedValues).
        const Expr *Copied = Capture.getCaptureKind() == LCK_ByCopy &&
                                     !Variable->isInitCapture()
                                 ? capturedInit(Lambda, Capture)
                                 : nullptr;
        const bool Into =
            Copied ? llvm::any_of(pointeeRootsOf(Copied, Context).Roots,
                                  isOfOwnObject)
                   : llvm::any_of(
                         capturedValues(Capture, Variable, Lambda, Context),
                         [&](const Expr *Value) {
                           return isIntoObject(Value, &Context);
                         });
        CapturesThis = Into;
      }
    // A record copied into the lambda, `[Copy]` of `CHolder Copy{&m_Value}`,
    // whose body uses what a member of it points to in the object
    // (carriedRoots).
    if (!CapturesThis)
      CapturesThis = llvm::any_of(
          carriedRoots(Lambda, Capture, Context).Roots,
          [](const CStorageRoot &Root) {
            return Root.Kind == ERootKind::Actor && !Root.Variable;
          });
    if (!CapturesThis)
      continue;
    const SourceLocation Loc = reportLocationIn(
        Capture.isImplicit() ? Lambda->getCaptureDefaultLoc()
                             : Capture.getLocation(),
        Lambda->getEndLoc(), SM);
    if (Loc.isValid() && matchRuns())
      diag(Loc, "a lambda that captures 'this' of actor %0 runs on another "
                "actor, where using the object races with its own actor; "
                "capture copies of what it needs instead")
          << Record;
    return true;
  }
  return false;
}

/// The variable that points or refers to the object of an actor that \p
/// Value is of: itself, like `_pThis`, or what it is made from, like
/// `&_pThis->m_Value`, also through unchanged local pointers and references,
/// like `auto *pAlias = _pActor`, which is `_pActor`. Not a static member,
/// which isn't of the object, nor `this`.
/// The variable that points or refers to the object of an actor that
/// \p Value is in, or null. With \p Others, the roots of the other values it
/// can be, like of the other value of a conditional, are added there.
static const ValueDecl *
actorObjectRoot(const Expr *Value, bool Addressed,
                llvm::SmallVectorImpl<const ValueDecl *> *Others = nullptr);

/// The root of a declaration (actorObjectRootOf), with the other roots it
/// can have.
struct CRootOf {
  const ValueDecl *Root = nullptr;
  llvm::SmallVector<const ValueDecl *, 2> Others;
  bool operator==(const CRootOf &Other) const {
    return Root == Other.Root && Others == Other.Others;
  }
};

static CRootOf actorObjectRootOfUncached(const ValueDecl *const &Decl);
/// The root of \p Decl, with the other roots it can have added to \p Others
/// (actorObjectRootOf).
static const ValueDecl *
actorObjectRootOfWith(const ValueDecl *Decl,
                      llvm::SmallVectorImpl<const ValueDecl *> *Others);

/// Adds to \p To each of \p From it doesn't have, so that the roots of a
/// chain of conditionals, `p1 = b ? p0 : p0`, are each there once, rather
/// than a number that doubles with each link.
static void addRoots(llvm::SmallVectorImpl<const ValueDecl *> &To,
                     llvm::ArrayRef<const ValueDecl *> From) {
  for (const ValueDecl *Root : From)
    if (!llvm::is_contained(To, Root))
      To.push_back(Root);
}

/// Each declaration told once, also one met again through another value of
/// it, `b ? p0 : p0`; one made of itself is taken to have none while it is
/// told, and one whose recursion doesn't settle to be its own root, which
/// reports it.
static const ValueDecl *
actorObjectRootOf(const ValueDecl *Decl,
                  llvm::SmallVectorImpl<const ValueDecl *> *Others) {
  struct CMemo {
    TCSummaries<const ValueDecl *, CRootOf> RootsOf{
        &actorObjectRootOfUncached,
        [](const ValueDecl *const &) { return CRootOf(); },
        [](const ValueDecl *const &Decl) {
          return CRootOf{pointedActorClass(Decl->getType()) ? Decl : nullptr,
                         {}};
        }};
  };
  const CRootOf &Of = astCache<CMemo>(Decl->getASTContext()).RootsOf.get(Decl);
  if (Others)
    addRoots(*Others, Of.Others);
  return Of.Root;
}

static CRootOf actorObjectRootOfUncached(const ValueDecl *const &Decl) {
  llvm::SmallVector<const ValueDecl *, 2> Added;
  CRootOf Of;
  Of.Root = actorObjectRootOfWith(Decl, &Added);
  addRoots(Of.Others, Added);
  return Of;
}

static const ValueDecl *
actorObjectRootOfWith(const ValueDecl *Decl,
                      llvm::SmallVectorImpl<const ValueDecl *> *Others) {
  const auto *Local = dyn_cast<VarDecl>(Decl);
  // An unchanged local made from another one, which the actor is told by.
  const bool Followed =
      Local && Local->getInit() &&
      (Local->isInitCapture() ||
       (Local->hasLocalStorage() && !isa<ParmVarDecl>(Local) &&
        (Local->getType()->isPointerType() ||
         Local->getType()->isReferenceType()) &&
        (Local->getType()->isReferenceType() || !isChangedVariable(Local))));
  // A copy that isn't a pointer or a reference, like `[Name = m_Name]`, is
  // a value of its own.
  if (Local && Local->isInitCapture() && !Local->getType()->isPointerType() &&
      !Local->getType()->isReferenceType())
    return nullptr;
  // What a reference is bound to is what it refers to; a pointer is what its
  // value is the address of.
  if (Followed)
    if (const ValueDecl *Root = actorObjectRoot(
            Local->getInit(), Local->getType()->isReferenceType(), Others))
      return Root;
  // An init capture is what it is made from, not the value of a pointer
  // member, like `[pInternal = mp_pInternal]`, which can be of another actor,
  // and otherwise, like a local, what its type points to, `[pActor =
  // fg_GetActor()]`.
  // Nor the address of a local held by value, `[pCopy = &Copy]` of `auto
  // Copy = *this`, an object of the coroutine's own.
  if (Local && Local->isInitCapture()) {
    const Expr *Init = skipWrappers(Local->getInit())->IgnoreParenImpCasts();
    if (const auto *Address = dyn_cast<UnaryOperator>(Init);
        Address && Address->getOpcode() == UO_AddrOf)
      if (const auto *Ref = dyn_cast<DeclRefExpr>(
              Address->getSubExpr()->IgnoreParenImpCasts()))
        if (const auto *Held = dyn_cast<VarDecl>(Ref->getDecl());
            Held && Held->hasLocalStorage() && !isa<ParmVarDecl>(Held) &&
            !Held->getType()->isReferenceType() &&
            !Held->getType()->isPointerType())
          return nullptr;
    return !isa<MemberExpr>(Init) && pointedActorClass(Decl->getType())
               ? Decl
               : nullptr;
  }
  // A local pointer assigned in its function, `pValue = &_pActor->m_Value`,
  // can be what any assignment makes it.
  if (Local && Local->hasLocalStorage() && !isa<ParmVarDecl>(Local) &&
      Local->getType()->isPointerType())
    if (const auto *Function =
            dyn_cast_or_null<FunctionDecl>(Local->getParentFunctionOrMethod());
        Function && Function->getBody()) {
      // Of each assignment, not only the first: what is assigned last in the
      // code is taken to be what it is, and the others are \p Others, also
      // what it is made with, which it has until it is assigned, also when a
      // copy is made of it before, `[pValue]` before `pValue = nullptr`.
      llvm::SmallVector<const ValueDecl *, 2> Roots;
      if (const ValueDecl *Root = Local->getInit()
                                      ? actorObjectRoot(Local->getInit(), false)
                                      : nullptr)
        Roots.push_back(Root);
      TCRecursive<void(const Stmt *)> Visit = [&](const Stmt *S) {
        if (!S)
          return;
        if (const auto *Assign = dyn_cast<BinaryOperator>(S);
            Assign && Assign->getOpcode() == BO_Assign)
          if (const auto *Target = dyn_cast<DeclRefExpr>(
                  Assign->getLHS()->IgnoreParenImpCasts());
              Target && Target->getDecl() == Local)
            if (const ValueDecl *Root =
                    actorObjectRoot(Assign->getRHS(), false);
                Root && !llvm::is_contained(Roots, Root))
              Roots.push_back(Root);
        for (const Stmt *Child : keptChildren(S))
          Visit(Child);
      };
      Visit(Function->getBody());
      if (!Roots.empty()) {
        if (Others)
          addRoots(*Others, llvm::ArrayRef(Roots).drop_back());
        return Roots.back();
      }
    }
  return pointedActorClass(Decl->getType()) ? Decl : nullptr;
}

static const ValueDecl *
actorObjectRoot(const Expr *Value, bool Addressed,
                llvm::SmallVectorImpl<const ValueDecl *> *Others) {
  if (stackNearlyExhausted())
    return withStack([&] { return actorObjectRoot(Value, Addressed, Others); });
  // Through as many copies as the code can have, `int *p1 = p0;`, each
  // declaration once (actorObjectRootOf).
  while (Value) {
    Value = skipWrappers(Value)->IgnoreParenImpCasts();
    if (const auto *Unary = dyn_cast<UnaryOperator>(Value);
        Unary && (Unary->getOpcode() == UO_AddrOf ||
                  Unary->getOpcode() == UO_Deref)) {
      // The address of what it is applied to; what a pointer points to is
      // an object it is the address of.
      Addressed = Unary->getOpcode() == UO_AddrOf;
      Value = Unary->getSubExpr();
      continue;
    }
    // A member, of which only the address or what a reference binds to is in
    // the object: the value of a member, like `[pStore = Internal.m_pStore]`,
    // is a copy, but the elements of a member array are in it.
    if (const auto *Member = dyn_cast<MemberExpr>(Value)) {
      if (!isa<FieldDecl>(Member->getMemberDecl()) ||
          (!Addressed && !Member->getType()->isArrayType()))
        return nullptr;
      Value = Member->getBase();
      // What `->` is applied to is a pointer, whose value is the address.
      Addressed = !Member->isArrow();
      continue;
    }
    if (const auto *Subscript = dyn_cast<ArraySubscriptExpr>(Value)) {
      if (!Addressed)
        return nullptr;
      Value = Subscript->getBase();
      continue;
    }
    if (const auto *Cast = dyn_cast<ExplicitCastExpr>(Value)) {
      Value = Cast->getSubExpr();
      continue;
    }
    // Either value of a conditional, `bChoose ? _pActor : nullptr`, or the
    // last of a comma; of a constant condition, the one it chooses
    // (keptArms).
    if (const auto *Conditional = dyn_cast<AbstractConditionalOperator>(Value)) {
      const llvm::SmallVector<const Expr *, 2> Arms =
          keptArms(Conditional, s_RootContext);
      for (const Expr *Arm : llvm::drop_end(Arms))
        if (const ValueDecl *Root = actorObjectRoot(Arm, Addressed, Others)) {
          if (!Others)
            return Root;
          addRoots(*Others, Root);
        }
      Value = Arms.back();
      continue;
    }
    // Moved within an array, like `_pActor->m_Values + 1`.
    if (const auto *Offset = dyn_cast<BinaryOperator>(Value);
        Offset && Offset->isAdditiveOp() && Offset->getType()->isPointerType()) {
      Value = Offset->getLHS()->getType()->isPointerType() ? Offset->getLHS()
                                                           : Offset->getRHS();
      continue;
    }
    if (const auto *Comma = dyn_cast<BinaryOperator>(Value);
        Comma && Comma->getOpcode() == BO_Comma) {
      Value = Comma->getRHS();
      continue;
    }
    // A variable that points or refers to the object, which is what is
    // pointed to, or a local made from one.
    if (const auto *Ref = dyn_cast<DeclRefExpr>(Value))
      return actorObjectRootOf(Ref->getDecl(), Others);
    return nullptr;
  }
  return nullptr;
}

void ActorDispatchThisCheck::reportCapturedThis(const LambdaExpr *Lambda,
                                                const Expr *Actor,
                                                const SourceManager &SM,
                                                ASTContext &Context) {
  if (reportCapturedThisOfActor(Lambda, SM, Context))
    return;
  reportCapturedActorObjects(Lambda, Actor, SM, /*OnOwnActor=*/false);
}

void ActorDispatchThisCheck::reportGivenObject(const Expr *Argument,
                                               const SourceManager &SM,
                                               ASTContext &Context,
                                               const Expr *Actor) {
  // A pointer to the object of the own actor, `this`, or into it,
  // `&m_Value`, which the function uses on the other actor; a value is
  // copied, but a record carries what each of its members was given,
  // `CHolder{&m_Value}`, which the function can use (storageRootsOf).
  const QualType Type = Argument->getType().getNonReferenceType();
  const bool Pointer =
      Argument->IgnoreParenImpCasts()->getType()->isPointerType();
  const bool Carries =
      !Pointer && isValueRecordType(Type, Context) &&
      holdsBorrowed(Type, Context) &&
      llvm::any_of(storageRootsOf(Argument, Context, 1).Roots,
                   [](const CStorageRoot &Root) {
                     return Root.Kind == ERootKind::Actor && !Root.Variable;
                   });
  if (!Carries && !Pointer)
    return;
  // Also a local pointer, by what it was last assigned, `auto *pThis =
  // this`, which giving it on by reference doesn't change.
  const Expr *Given = Argument;
  if (const auto *Ref = dyn_cast<DeclRefExpr>(Argument->IgnoreParenImpCasts()))
    if (const auto *Local = dyn_cast<VarDecl>(Ref->getDecl());
        Local && Local->hasLocalStorage() && !isa<ParmVarDecl>(Local) &&
        Local->getType()->isPointerType())
      if (const Expr *Value = assignedValueAt(Local, Ref))
        Given = Value;
  auto Report = [&](const CXXRecordDecl *Record) {
    const SourceLocation Loc =
        reportLocationIn(Argument->getBeginLoc(), Argument->getEndLoc(), SM);
    if (Loc.isValid() && matchRuns())
      diag(Loc, "the object of actor %0 is given to a function that runs on "
                "another actor, where using it races with its own actor; give "
                "copies of what it needs instead")
          << Record;
  };
  // Also a parameter given the object of the current actor, `_pThis` of a
  // static function, also one given on, which can change it, of the class it
  // points to.
  if (!Carries &&
      !(refersToOwnObject(Given, &Context) || isIntoObject(Given, &Context))) {
    const auto *Ref = dyn_cast<DeclRefExpr>(Given->IgnoreParenImpCasts());
    const auto *Parameter =
        Ref ? dyn_cast<ParmVarDecl>(Ref->getDecl()) : nullptr;
    // Not the object of the actor it runs on, `fg_Dispatch(fg_ThisActor(
    // _pActor), fRead, _pActor)`, whichever the current one is.
    if (Parameter && Actor &&
        isActorOf(Actor, Parameter, Ref))
      return;
    if (const CXXRecordDecl *Pointed = pointedActorClass(Given->getType());
        Pointed && ((Parameter && takesActorObject(Parameter)) ||
                    refersToCurrentActorObject(Given, &Context)))
      Report(Pointed);
    return;
  }
  // The class of the member function it is in, also through a lambda in it,
  // whose object it is, also through an alias, `auto *pThis = this`.
  const CXXRecordDecl *Record = nullptr;
  DynTypedNode Node = DynTypedNode::create(*Argument);
  for (int Depth = 0; Depth < 256 && !Record; ++Depth) {
    const auto Parents = instantiatedParents(Node, Context);
    if (Parents.empty())
      break;
    if (const auto *Method = Parents[0].get<CXXMethodDecl>();
        Method && !Method->isStatic() && !isLambdaCallOperator(Method))
      Record = Method->getParent();
    Node = Parents[0];
  }
  if (Record && isActorClass(Record))
    Report(Record);
}

void ActorDispatchThisCheck::reportGivenActorObjects(const CallExpr *Call,
                                                     const SourceManager &SM,
                                                     ASTContext &Context) {
  // Not one of a system header, like `std::addressof(*this)`, which isn't
  // given the object to use it.
  const FunctionDecl *Callee = functionCalledBy(Call);
  if (!Callee ||
      Context.getSourceManager().isInSystemHeader(Callee->getLocation()))
    return;
  // Nor a call in the framework's own construction, which gives on what
  // `fg_Construct` was given, verified where that is called.
  if (inConstructMachinery(Call, Context))
    return;
  // Nor one that only gives back what it is given, like `fg_Forward` and
  // `fg_Move`: what is done with the result matters, which is checked where
  // it is used.
  if (returnsItsParameter(Callee))
    return;
  // The object of a call operator, `fCallback(this)`, also of a static one,
  // `CReadValue{}(this)`, is the first argument, which an explicit object
  // parameter, `this auto &Self`, is given (argumentShift).
  const unsigned Offset = argumentShift(Call, Callee);
  for (unsigned iParameter = 0; iParameter < Callee->getNumParams() &&
                                iParameter + Offset < Call->getNumArgs();
       ++iParameter) {
    if (!takesActorObject(Callee->getParamDecl(iParameter)))
      continue;
    // Nor one that only constructs or destroys with the object, like
    // `fg_DeleteObject` and `fg_ConstructObject`, which manage it, not when
    // the call runs an override, whose body isn't that one, `_Interface.
    // f_Use(_pOther)` of a virtual one.
    if (const CMemberCall Member = memberCallOf(Call);
        !(Member && callsOverride(Member)) &&
        onlyConstructsOrDestroys(Callee, iParameter))
      continue;
    // The object of the actor the call runs on, `this`, or a parameter given
    // it in turn, `_pThis`, also through unchanged local aliases, or what the
    // object owns, its internals, `&*mp_pInternal`, or none.
    // Also a default argument, `fg_Read()` of `fg_Read(CApp *_pApp =
    // g_pOther)`, which is what it is made of, reported at the call.
    const Expr *Argument = Call->getArg(iParameter + Offset);
    const auto *Default = dyn_cast<CXXDefaultArgExpr>(Argument);
    if (Default)
      Argument = Default->getExpr();
    if (nullPointerConstantOf(Argument, Context,
                              Expr::NPC_ValueDependentIsNotNull) ||
        refersToCurrentActorObject(Argument, &Context) ||
        isOwnActorObject(Argument, &Context))
      continue;
    const SourceLocation Loc =
        Default ? reportLocationIn(Call->getBeginLoc(), Call->getEndLoc(), SM)
                : reportLocationIn(Argument->getBeginLoc(),
                                   Argument->getEndLoc(), SM);
    if (Loc.isValid() && matchRuns())
      diag(Loc, "%0 is given the object of an actor, which it uses like "
                "'this' on the actor the call runs on, but this may be of "
                "another actor; give it the object of the current actor, like "
                "'this', or call it on the actor of the object")
          << diagnosticDecl(Callee);
  }
}

void ActorDispatchThisCheck::reportOnOwnActor(const LambdaExpr *Lambda,
                                              const Expr *Actor,
                                              const SourceManager &SM) {
  // In a member function of an actor, the own actor is the one of `this`,
  // which isn't the actor of the object of another one it captures, and so
  // is it in a free or static function given the object of an actor, the
  // one of that object.
  const CXXRecordDecl *Record = enclosingThisClass(Lambda);
  const FunctionDecl *Function = enclosingFunction(Lambda);
  while (Function && isLambdaCallOperator(Function))
    Function = dyn_cast_or_null<FunctionDecl>(
        cast<CXXMethodDecl>(Function)->getParent()->getDeclContext());
  if ((Record && isActorClass(Record)) ||
      (Function && llvm::any_of(Function->parameters(), takesActorObject)))
    reportCapturedActorObjects(Lambda, Actor, SM, /*OnOwnActor=*/true);
}

/// The variables that point or refer to the object of an actor that what
/// \p Lambda keeps of the variable \p Capture names points or refers to, or
/// into; none of what refers to `this`.
static llvm::SmallVector<const ValueDecl *, 2>
capturedActorRoots(const LambdaExpr *Lambda, const LambdaCapture &Capture) {
  llvm::SmallVector<const ValueDecl *, 2> Roots;
  const ValueDecl *Captured = Capture.getCapturedVar();
  // A copy that isn't a pointer, like `[Value]` of `int &Value =
  // _pActor->m_Value`, is a value of its own, but one of a reference to a
  // pointer, `CApp *const &_pActor`, is the pointer, and a record carries what
  // each member the body uses was given, `[Copy]` of `CHolder
  // Copy{&_pActor->m_Value}` (carriedRoots).
  const auto *Variable = dyn_cast<VarDecl>(Captured);
  if (Capture.getCaptureKind() == LCK_ByCopy && Variable &&
      !Variable->getType().getNonReferenceType()->isPointerType()) {
    for (const CStorageRoot &Root :
         carriedRoots(Lambda, Capture, Variable->getASTContext()).Roots)
      if (Root.Variable && pointedActorClass(Root.Variable->getType()) &&
          !llvm::is_contained(Roots, Root.Variable))
        Roots.push_back(Root.Variable);
    return Roots;
  }
  // What refers to `this`, which the check of `this` tells.
  if (Variable && isCapturedAliasOfThis(Variable, /*OwnObject=*/true))
    return Roots;
  // Of each value it can be, like either of `bChoose ? _pA : _pB`.
  if (const ValueDecl *First = actorObjectRootOf(Captured, &Roots))
    Roots.push_back(First);
  return Roots;
}

/// Whether nothing \p Lambda captures can be reported, whichever actor it runs
/// on, which costs much more to tell (isOwnActor): in no member function of an
/// actor, whose `this` can be captured (reportCapturedThisOfActor), it captures
/// nothing of the object of one (reportCapturedActorObjects).
static bool noneReported(const LambdaExpr *Lambda) {
  if (Lambda->capture_size() == 0)
    return true;
  const CXXRecordDecl *Record = enclosingThisClass(Lambda);
  return !(Record && isActorClass(Record)) &&
         llvm::all_of(Lambda->captures(), [&](const LambdaCapture &Capture) {
           return !Capture.capturesVariable() ||
                  capturedActorRoots(Lambda, Capture).empty();
         });
}

static bool noneReported(llvm::ArrayRef<const LambdaExpr *> Lambdas) {
  return llvm::all_of(
      Lambdas, [](const LambdaExpr *Lambda) { return noneReported(Lambda); });
}

void ActorDispatchThisCheck::reportCapturedActorObjects(const LambdaExpr *Lambda,
                                                        const Expr *Actor,
                                                        const SourceManager &SM,
                                                        bool OnOwnActor) {
  // A pointer or reference to the object of an actor, like the parameter
  // `CActor *_pThis` of a static function, or into it, like `[pValue =
  // &_pThis->m_Value]`, used from another actor than its own.
  for (const LambdaCapture &Capture : Lambda->captures()) {
    if (!Capture.capturesVariable())
      continue;
    const ValueDecl *Captured = Capture.getCapturedVar();
    const llvm::SmallVector<const ValueDecl *, 2> Roots =
        capturedActorRoots(Lambda, Capture);
    // A parameter given the object of the current actor, `_pThis` of a
    // static function, is of the actor it runs on.
    const auto *Other = llvm::find_if(Roots, [&](const ValueDecl *Root) {
      return !(Actor && isActorOf(Actor, Root, Lambda)) &&
             !(OnOwnActor && isActorObjectParameter(Root));
    });
    if (Other == Roots.end())
      continue;
    const ValueDecl *Root = *Other;
    const SourceLocation Loc = reportLocationIn(
        Capture.isImplicit() ? Lambda->getCaptureDefaultLoc()
                             : Capture.getLocation(),
        Lambda->getEndLoc(), SM);
    if (Loc.isValid() && matchRuns())
      diag(Loc, "a lambda that captures %0, which points or refers to the "
                "object of actor %1, runs on another actor, where using the "
                "object races with its own actor; capture copies of what it "
                "needs instead")
          << Captured << pointedActorClass(Root->getType());
    return;
  }
}

} // namespace clang::tidy::malterlib
