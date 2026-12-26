//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "ClosureBindings.h"
#include "ASTSnapshot.h"
#include "ActorAnnotations.h"
#include "AnnotationVerifier.h"
#include "CoroutineUtils.h"
#include "FlowLowering.h"
#include "FlowRules.h"
#include "ListEffects.h"
#include "LocalEntries.h"
#include "LocalHolder.h"
#include "NamingUtils.h"
#include "OncePerTypeVisitor.h"
#include "StorageModel.h"
#include "clang/AST/ParentMapContext.h"
#include "clang/AST/StmtCXX.h"
#include "llvm/ADT/SetVector.h"
#include "llvm/Support/SaveAndRestore.h"
#include <deque>

namespace clang::tidy::malterlib::flow {

const LambdaExpr *lambdaOfClosure(const CXXRecordDecl *Closure,
                                  ASTContext &Context) {
  const LambdaExpr *Lambda =
      lambdaOfCallOperator(Closure->getLambdaCallOperator(), Context);
  // (Of a closure written in an instantiated template, that is the
  // pattern's lambda expression: the one of this class is in the body of the
  // function the class is declared in.)
  if (Lambda && Lambda->getLambdaClass() != Closure) {
    Lambda = nullptr;
    if (const auto *Around =
            dyn_cast_or_null<FunctionDecl>(Closure->getDeclContext());
        Around && Around->getBody()) {
      struct CFind : TCVisitOnce<CFind> {
        const CXXRecordDecl *Closure;
        const LambdaExpr *Found = nullptr;
        bool shouldVisitImplicitCode() const { return true; }
        bool VisitLambdaExpr(LambdaExpr *E) {
          if (E->getLambdaClass() == Closure)
            Found = E;
          return !Found;
        }
      } Find;
      Find.Closure = Closure;
      Find.TraverseStmt(const_cast<Stmt *>(Around->getBody()));
      Lambda = Find.Found;
    }
  }
  // (Where that can't tell it, a lambda in a constructor's initializer: the
  // expression the class is the parent map's parent of.)
  if (!Lambda) {
    TraversalKindScope AsIs(Context, TK_AsIs);
    for (const DynTypedNode &Parent :
         parentsOf(Context, DynTypedNode::create(*Closure)))
      if ((Lambda = Parent.get<LambdaExpr>()))
        break;
  }
  return Lambda;
}

static thread_local EClosuresAsked s_ClosuresAsked = EClosuresAsked::Lowered;
/// Whether what is being answered rests on a closure being lowered where it
/// runs: else it is what is answered of the bodies as they are written too.
static thread_local bool s_bRestsOnLowering = false;
static thread_local unsigned s_nDecisions = 0;
static thread_local unsigned s_nDeciding = 0;
EClosuresAsked closuresAsked() { return s_ClosuresAsked; }
unsigned closuresDecision() { return s_nDecisions; }
CClosuresAsWritten::CClosuresAsWritten(EClosuresAsked Asked)
    : Before(s_ClosuresAsked) {
  s_ClosuresAsked = Asked;
  // (Not within another round, whose answers are in use.)
  if (Asked == EClosuresAsked::Deciding && s_nDeciding++ == 0)
    ++s_nDecisions;
}
CClosuresAsWritten::~CClosuresAsWritten() {
  if (s_ClosuresAsked == EClosuresAsked::Deciding)
    --s_nDeciding;
  s_ClosuresAsked = Before;
}

namespace {
/// Of each closure class, whether it runs in place (closureInPlace).
struct CClosuresInPlace {
  llvm::DenseMap<const CXXRecordDecl *, bool> Of;
  /// Those being asked, outermost first, and of each the outermost one whose
  /// open question an answer below it rests on.
  llvm::SmallVector<std::pair<const CXXRecordDecl *, unsigned>, 4> Open;
  /// Answered no while a question they rest on was open.
  llvm::SmallVector<const CXXRecordDecl *, 4> Unsettled;
};
} // namespace


namespace {
/// A value assigned to a variable, and the assignment.
struct CAssigned {
  const Expr *Value = nullptr;
  const Expr *At = nullptr;
  /// The closure in whose body it is written, or null.
  const LambdaExpr *Within = nullptr;
};

/// What the closures of one function are bound to: one walk of its body, with
/// the bodies of the closures written in it, of a generic one the bodies its
/// calls instantiate.
struct CBodyBindings {
  llvm::DenseMap<const CXXRecordDecl *, llvm::SmallVector<CClosureCall, 2>>
      Calls;
  llvm::DenseMap<const VarDecl *, llvm::SmallVector<CAssigned, 2>> Assigned;
  /// The variables compared with something.
  llvm::DenseSet<const VarDecl *> Compared;
  /// The non-const reference parameters of closures a variable is given to.
  llvm::DenseMap<const VarDecl *, llvm::SmallVector<const ParmVarDecl *, 1>>
      Lent;
  /// The closures made in it, once each, and those a use of whose object isn't
  /// one that only names, copies, captures, gives on or calls it.
  llvm::SmallVector<const LambdaExpr *, 4> Made;
  llvm::DenseSet<const CXXRecordDecl *> UsedOtherwise;
  /// Of each closure a closure's body gives back, the closures in whose bodies
  /// an object of it is named or that capture one.
  llvm::DenseMap<const CXXRecordDecl *,
                 llvm::SmallVector<const LambdaExpr *, 2>>
      NamedIn;
  llvm::DenseSet<const CXXRecordDecl *> GivenBack;
  /// The expressions that only hand a closure on to a call that runs it.
  llvm::SmallPtrSet<const Stmt *, 8> HandedOn;
  /// The closures an object of which is made of another one of them.
  llvm::DenseSet<const CXXRecordDecl *> Copied;
  /// Of each variable of a class with a call operator that isn't a closure's,
  /// the closures it is made of (null: of anything else), and its calls; and
  /// the names of any that are in such a call or only refer to it.
  llvm::DenseMap<const VarDecl *, llvm::SmallVector<const Expr *, 1>> MadeOf;
  llvm::DenseMap<
      const VarDecl *,
      llvm::SmallVector<
          std::pair<const CXXOperatorCallExpr *, const LambdaExpr *>, 1>>
      ErasedCalls;
  llvm::SmallPtrSet<const Stmt *, 8> OnlyCalled;
  /// The variables that a block names: it leaves, with what it calls.
  llvm::DenseSet<const ValueDecl *> InBlock;
  llvm::SmallVector<std::pair<const DeclRefExpr *, const VarDecl *>, 8>
      ErasedNames;
  /// The calls that run a closure held so, with its class.
  llvm::DenseMap<const CallExpr *, const CXXRecordDecl *> ErasedAt;
  /// How much is written in the body itself (null) and in each closure's.
  llvm::DenseMap<const LambdaExpr *, unsigned> Size;
  /// The closures whose body is lowered at each call (splicedWhereCalled),
  /// once decided.
  bool bSplicedDecided = false;
  llvm::DenseSet<const CXXRecordDecl *> Spliced;
};

struct CBindingsOfBodies {
  llvm::DenseMap<const Stmt *, std::unique_ptr<CBodyBindings>> Of;
  llvm::DenseMap<const CXXRecordDecl *, const Stmt *> BodyOf;
};
} // namespace

/// Whether the closure \p Outermost is a lambda's that no expression of the
/// tree makes: of a type a use instantiated, whose context can be the function
/// of that use. The closures in it are its own.
static bool inTypeOnly(const CXXRecordDecl *Outermost) {
  return Outermost->getLambdaCallOperator() &&
         !lambdaOfClosure(Outermost, Outermost->getASTContext());
}

/// The body the closure \p Closure is made in that is no closure's: of the
/// function or the Objective-C method, through the closures and blocks between;
/// of a default member initializer, the initializer. With \p bWithin of what is
/// in the body of \p Closure, which is its own when it is a lambda's in a type.
static const Stmt *bodyAround(const CXXRecordDecl *Closure,
                              bool bWithin = false) {
  const DeclContext *Around = Closure->getDeclContext();
  const CXXRecordDecl *Outermost = Closure;
  const BlockDecl *OutermostBlock = nullptr;
  while (Around) {
    if (const auto *Block = dyn_cast<BlockDecl>(Around)) {
      OutermostBlock = Block;
      Around = Block->getDeclContext();
      continue;
    }
    const auto *Method = dyn_cast<CXXMethodDecl>(Around);
    if (!Method || !Method->getParent()->isLambda())
      break;
    Outermost = Method->getParent();
    OutermostBlock = nullptr;
    Around = Outermost->getDeclContext();
  }
  if ((bWithin || Outermost != Closure) && inTypeOnly(Outermost))
    return Outermost->getLambdaCallOperator()->getBody();
  if (isa_and_nonnull<FunctionDecl, ObjCMethodDecl>(Around))
    return cast<Decl>(Around)->getBody();
  // (Of a block that is in neither.)
  if (OutermostBlock)
    return OutermostBlock->getBody();
  if (const auto *Field =
          dyn_cast_or_null<FieldDecl>(Outermost->getLambdaContextDecl()))
    return Field->getInClassInitializer();
  if (const auto *Variable =
          dyn_cast_or_null<VarDecl>(Outermost->getLambdaContextDecl()))
    return Variable->getInit();
  // (Of a lambda in a type, `decltype([] {...})`, no body: for the closures in
  // it its own.)
  const CXXMethodDecl *Operator = bWithin || Outermost != Closure
                                      ? Outermost->getLambdaCallOperator()
                                      : nullptr;
  return Operator ? Operator->getBody() : nullptr;
}

/// The function whose body bodyAround gives, or null for an initializer, an
/// Objective-C method or a block.
static const FunctionDecl *functionAround(const CXXRecordDecl *Closure,
                                          bool bWithin = false) {
  const DeclContext *Around = Closure->getDeclContext();
  const CXXRecordDecl *Outermost = Closure;
  while (Around) {
    if (const auto *Block = dyn_cast<BlockDecl>(Around)) {
      Around = Block->getDeclContext();
      continue;
    }
    const auto *Method = dyn_cast<CXXMethodDecl>(Around);
    if (!Method || !Method->getParent()->isLambda())
      break;
    Outermost = Method->getParent();
    Around = Outermost->getDeclContext();
  }
  if ((bWithin || Outermost != Closure) && inTypeOnly(Outermost))
    return Outermost->getLambdaCallOperator();
  if (const auto *Function = dyn_cast_or_null<FunctionDecl>(Around))
    return Function;
  // (Of a lambda in a type: bodyAround.)
  return (bWithin || Outermost != Closure) &&
                 !isa_and_nonnull<FieldDecl, VarDecl>(
                     Outermost->getLambdaContextDecl())
             ? Outermost->getLambdaCallOperator()
             : nullptr;
}

/// The Objective-C method, or the block that is in no function, whose body
/// bodyAround gives of \p Closure; null of a function and of an initializer.
static const Decl *methodOrBlockAround(const CXXRecordDecl *Closure) {
  if (functionAround(Closure))
    return nullptr;
  const Stmt *Body = bodyAround(Closure);
  for (const DeclContext *Around = Closure->getDeclContext(); Body && Around;
       Around = Around->getParent())
    if (isa<ObjCMethodDecl, BlockDecl>(Around) &&
        cast<Decl>(Around)->getBody() == Body)
      return cast<Decl>(Around);
  return nullptr;
}

/// The bodies of the closure \p Lambda that run: its call operator's, of a
/// generic one those of the specializations, the pattern's when there is none.
static void bodiesOf(const LambdaExpr *Lambda,
                     llvm::SmallVectorImpl<const Stmt *> &Out) {
  bool bInstantiated = false;
  if (const FunctionTemplateDecl *Generic = Lambda->getDependentCallOperator())
    for (const FunctionDecl *Each : snapshotOf(Generic->specializations()))
      if (Each->getBody()) {
        bInstantiated = true;
        Out.push_back(Each->getBody());
      }
  if (!bInstantiated)
    Out.push_back(Lambda->getBody());
}

/// What is evaluated in \p Each, written in the body of the closure \p Within,
/// for a walk: the children, a closure's captures and bodies, a block's body.
static void pushEvaluated(
    const Stmt *Each, const LambdaExpr *Within,
    llvm::SmallVectorImpl<std::pair<const Stmt *, const LambdaExpr *>> &Work) {
  if (const auto *Lambda = dyn_cast<LambdaExpr>(Each)) {
    for (const Expr *Init : Lambda->capture_inits())
      Work.push_back({Init, Within});
    llvm::SmallVector<const Stmt *, 2> Bodies;
    bodiesOf(Lambda, Bodies);
    for (const Stmt *Body : Bodies)
      Work.push_back({Body, Lambda});
    return;
  }
  for (const Stmt *Child : childrenOnce(Each))
    Work.push_back({Child, Within});
  if (const auto *Block = dyn_cast<BlockExpr>(Each))
    Work.push_back({Block->getBody(), Within});
}

bool writtenIn(const Stmt *Each, const Stmt *Body, const ASTContext &Context) {
  const SourceManager &SM = Context.getSourceManager();
  return Each && Body &&
         !SM.isBeforeInTranslationUnit(Each->getBeginLoc(),
                                       Body->getBeginLoc()) &&
         !SM.isBeforeInTranslationUnit(Body->getEndLoc(), Each->getBeginLoc());
}

const Expr *withoutKeeping(const Expr *Value) {
  while (Value) {
    const Expr *Below = Value->IgnoreParenImpCasts();
    if (const auto *Temporary = dyn_cast<MaterializeTemporaryExpr>(Below))
      Below = Temporary->getSubExpr();
    else if (const auto *Bind = dyn_cast<CXXBindTemporaryExpr>(Below))
      Below = Bind->getSubExpr();
    else if (const auto *Cleanups = dyn_cast<ExprWithCleanups>(Below))
      Below = Cleanups->getSubExpr();
    else if (const auto *Cast = dyn_cast<ExplicitCastExpr>(Below);
             Cast && Cast->getCastKind() != CK_PointerToIntegral &&
             Cast->getCastKind() != CK_IntegralToPointer)
      Below = Cast->getSubExpr();
    else if (const auto *Copy = dyn_cast<CXXConstructExpr>(Below);
             Copy && Copy->getNumArgs() == 1 &&
             Copy->getConstructor()->isCopyOrMoveConstructor())
      Below = Copy->getArg(0);
    else if (const auto *Call = dyn_cast<CallExpr>(Below);
             Call && Call->getNumArgs() == 1 && Call->getDirectCallee() &&
             isListedMoveOrForward(Call->getDirectCallee()))
      Below = Call->getArg(0);
    if (Below == Value)
      break;
    Value = Below;
  }
  return Value;
}

/// The closure class of the object \p Value is, or null.
static const CXXRecordDecl *closureClassOf(const Expr *Value) {
  Value = Value ? withoutKeeping(Value) : nullptr;
  const CXXRecordDecl *Class = Value && !Value->getType().isNull()
                                   ? Value->getType()->getAsCXXRecordDecl()
                                   : nullptr;
  return Class && Class->isLambda() ? Class : nullptr;
}

/// The variable \p Name names, through parentheses only.
static const VarDecl *variableNamed(const Expr *Name) {
  const auto *Named =
      Name ? dyn_cast<DeclRefExpr>(Name->IgnoreParens()) : nullptr;
  return Named ? dyn_cast<VarDecl>(Named->getDecl()) : nullptr;
}

/// Whether \p Callee hands on the arguments after the callable at
/// \p iParameter to it and gives back what it does (`std::invoke`): its result
/// is the call operator's, not the callable.
static bool givesCallableResult(const FunctionDecl *Callee, unsigned iParameter,
                                const CXXMethodDecl *Operator) {
  if (!Callee || !Operator || !listedInPlaceCallee(Callee, iParameter) ||
      givesCallableBack(Callee, iParameter))
    return false;
  const ASTContext &Context = Callee->getASTContext();
  return Context.hasSameUnqualifiedType(
      Callee->getReturnType().getNonReferenceType(),
      Operator->getReturnType().getNonReferenceType());
}

bool givesCallableBack(const FunctionDecl *Callee, unsigned iParameter) {
  if (!Callee || iParameter >= Callee->getNumParams() ||
      !listedInPlaceCallee(Callee, iParameter))
    return false;
  const QualType Result = Callee->getReturnType();
  return !Result->isVoidType() &&
         Callee->getASTContext().hasSameUnqualifiedType(
             Result.getNonReferenceType(),
             Callee->getParamDecl(iParameter)->getType().getNonReferenceType());
}

/// The call operator of the closure \p Closure that a call giving it
/// \p nArguments runs, for one that isn't generic or has one instantiation
/// that takes them; null when it can't be told.
static const CXXMethodDecl *operatorOf(const CXXRecordDecl *Closure,
                                       unsigned nArguments) {
  const CXXMethodDecl *Written = Closure->getLambdaCallOperator();
  const FunctionTemplateDecl *Generic =
      Written ? Written->getDescribedFunctionTemplate() : nullptr;
  if (!Generic)
    return Written;
  const CXXMethodDecl *Found = nullptr;
  // (What takes the object only is as one that isn't generic, whatever the call
  // gives beside the closure.)
  if (Generic->getTemplatedDecl()->getNumParams() == 1 &&
      cast<CXXMethodDecl>(Generic->getTemplatedDecl())
          ->isExplicitObjectMemberFunction())
    nArguments = 0;
  for (const FunctionDecl *Each : snapshotOf(Generic->specializations())) {
    if (!Each->getBody() ||
        Each->getNumParams() !=
            nArguments +
                (cast<CXXMethodDecl>(Each)->isExplicitObjectMemberFunction()
                     ? 1
                     : 0))
      continue;
    if (Found)
      return nullptr;
    Found = cast<CXXMethodDecl>(Each);
  }
  return Found;
}

/// How many arguments of \p Call, which calls the call operator \p Operator,
/// are the closure: one, but called by its name, `l.operator()(...)`, only for
/// an explicit object parameter.
static unsigned objectArguments(const CallExpr *Call,
                                const CXXMethodDecl *Operator) {
  return isa<CXXOperatorCallExpr>(Call) ||
         (!isa<CXXMemberCallExpr>(Call) &&
          Operator->isExplicitObjectMemberFunction());
}

/// Whether \p Type is, or refers to, a class with a call operator, its own or a
/// base's, that isn't a closure's.
static bool functionObject(QualType Type) {
  const CXXRecordDecl *Class = Type.getNonReferenceType()->getAsCXXRecordDecl();
  if (!Class || Class->isLambda() || !Class->hasDefinition())
    return false;
  auto Callable = [](const CXXRecordDecl *Each) {
    return llvm::any_of(Each->methods(), [](const CXXMethodDecl *Method) {
      return Method->getOverloadedOperator() == OO_Call;
    });
  };
  bool bCallable = Callable(Class);
  if (!bCallable)
    Class->forallBases([&](const CXXRecordDecl *Base) {
      bCallable = Callable(Base);
      return !bCallable;
    });
  return bCallable;
}

/// Whether the object \p Made makes of its one argument holds that and nothing
/// else does: its class is one of the closed list of the configuration
/// (SynchronousFunctionTypes), of qualified names, as another class of the same
/// name isn't it; or its constructor declares that the object keeps the
/// argument (DMibKeepsArgument). What any other class with a call operator does
/// with a closure isn't told (R180 (a)).
static bool holdsWhatItIsGiven(const CXXConstructExpr *Made) {
  if (Made->getNumArgs() != 1 || Made->getType().isNull() ||
      !functionObject(Made->getType()))
    return false;
  const CXXConstructorDecl *Constructor = Made->getConstructor();
  if (Constructor->isCopyOrMoveConstructor() || keepsArgument(Constructor, 0))
    return true;
  llvm::SmallVector<StringRef, 8> Qualified;
  for (const StringRef Each : vocabulary().SynchronousFunctionTypes.names())
    if (Each.contains("::"))
      Qualified.push_back(Each);
  return matchesTypeName(Made->getType(), Qualified,
                         Constructor->getASTContext());
}

/// The closure object a call is given as \p Argument: itself, its address, or
/// in the temporary function object the call converts it to, where each one on
/// the way holds what it is given; null of anything else. Adds to \p Between
/// the expressions that only hand it on so.
static const Expr *closureGiven(const Expr *Argument,
                                llvm::SmallPtrSetImpl<const Stmt *> &Between) {
  llvm::SmallVector<const Stmt *, 4> Passed;
  while (Argument) {
    if (const CXXRecordDecl *Class =
            Argument->isTypeDependent() || Argument->getType().isNull()
                ? nullptr
                : Argument->getType()->getAsCXXRecordDecl();
        Class && Class->isLambda()) {
      Between.insert(Passed.begin(), Passed.end());
      return Argument;
    }
    Passed.push_back(Argument);
    if (const auto *Cast = dyn_cast<CastExpr>(Argument))
      Argument = Cast->getSubExpr();
    else if (const auto *Paren = dyn_cast<ParenExpr>(Argument))
      Argument = Paren->getSubExpr();
    else if (const auto *Cleanups = dyn_cast<ExprWithCleanups>(Argument))
      Argument = Cleanups->getSubExpr();
    else if (const auto *Temporary =
                 dyn_cast<MaterializeTemporaryExpr>(Argument))
      Argument = Temporary->getSubExpr();
    else if (const auto *Bind = dyn_cast<CXXBindTemporaryExpr>(Argument))
      Argument = Bind->getSubExpr();
    else if (const auto *Address = dyn_cast<UnaryOperator>(Argument);
             Address && Address->getOpcode() == UO_AddrOf)
      Argument = Address->getSubExpr();
    else if (const auto *Made = dyn_cast<CXXConstructExpr>(Argument);
             Made && holdsWhatItIsGiven(Made))
      Argument = Made->getArg(0);
    else
      return nullptr;
  }
  return nullptr;
}

/// Records what \p Each, a call, runs.
/// Whether \p Callee calls what it is given for its parameter \p iParameter
/// with the arguments after it, as they are, and gives what that gives. Not
/// `std::apply`, which gives it the elements of the one after it (3.3.3a): what
/// they are isn't told.
static bool handsOn(const FunctionDecl *Callee, unsigned iParameter,
                    const CXXMethodDecl *Operator) {
  return givesCallableResult(Callee, iParameter, Operator) &&
         !(Callee->isInStdNamespace() && Callee->getIdentifier() &&
           Callee->getName() == "apply");
}

static void recordCall(const CallExpr *Each, const LambdaExpr *Within,
                       CBodyBindings &Into, ASTContext &Context) {
  auto Arguments = [&](unsigned First) {
    return llvm::SmallVector<const Expr *, 4>(
        Each->getArgs() + First, Each->getArgs() + Each->getNumArgs());
  };
  // What is lent to a reference parameter can be written through it.
  auto Lend = [&](const CXXMethodDecl *Operator, unsigned First) {
    for (unsigned k = First; k < Each->getNumArgs(); ++k) {
      const unsigned i =
          k - First + (Operator->isExplicitObjectMemberFunction() ? 1 : 0);
      if (i >= Operator->getNumParams())
        break;
      const ParmVarDecl *Parameter = Operator->getParamDecl(i);
      const QualType Type = Parameter->getType();
      if (Type->isReferenceType() &&
          !Type.getNonReferenceType().isConstQualified())
        if (const VarDecl *Lent = variableNamed(Each->getArg(k)))
          Into.Lent[Lent].push_back(Parameter);
    }
  };
  const FunctionDecl *Callee = Each->getDirectCallee();
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
  if (Method && Method->getOverloadedOperator() == OO_Call &&
      Method->getParent()->isLambda()) {
    const unsigned First = objectArguments(Each, Method);
    if (Each->getNumArgs() < First)
      return;
    Into.Calls[Method->getParent()].push_back(
        {Each, Arguments(First), true, Within});
    Lend(Method, First);
    const unsigned Skipped = Method->isExplicitObjectMemberFunction() ? 1 : 0;
    for (unsigned i = Skipped; i < Method->getNumParams(); ++i)
      if (const ParmVarDecl *Parameter = Method->getParamDecl(i);
          functionObject(Parameter->getType())) {
        const unsigned k = i - Skipped + First;
        Into.MadeOf[Parameter].push_back(
            k < Each->getNumArgs()
                ? closureGiven(Each->getArg(k), Into.HandedOn)
                : nullptr);
      }
    return;
  }
  if (const auto *Called = dyn_cast<CXXOperatorCallExpr>(Each);
      Called && Method && Called->getOperator() == OO_Call)
    if (const Expr *Object = Called->getArg(0)->IgnoreParenImpCasts();
        const VarDecl *Held = variableNamed(Object)) {
      Into.ErasedCalls[Held].push_back({Called, Within});
      Into.OnlyCalled.insert(Object);
    }
  // (A generic closure's call in a pattern names no call operator: the
  // instantiated bodies are what is walked.)
  if (!Callee)
    return;
  const unsigned Offset = isa<CXXOperatorCallExpr>(Each) && Method &&
                                  Method->isImplicitObjectMemberFunction()
                              ? 1
                              : 0;
  for (unsigned k = Offset; k < Each->getNumArgs(); ++k) {
    // Given to a parameter that runs it, or that the result refers to, which
    // ends with the expression: it runs before that.
    const bool bParameter = k - Offset < Callee->getNumParams();
    const bool bRuns =
        bParameter && (runsInPlaceParameter(Callee, k - Offset) ||
                       runsToCompletionParameter(Callee, k - Offset) ||
                       runsBeforeCompletionParameter(Callee, k - Offset));
    if (bRuns || (bParameter && !isListedMoveOrForward(Callee) &&
                  resultRefersToParameter(Callee, k - Offset) &&
                  temporaryResultConsumedInPlace(Each, Context)))
      if (const Expr *Object = closureGiven(Each->getArg(k), Into.HandedOn);
          Object && !handsOn(Callee, k - Offset,
                             operatorOf(Object->getType()->getAsCXXRecordDecl(),
                                        Each->getNumArgs() - k - 1))) {
        Into.HandedOn.insert(Each);
        Into.Calls[Object->getType()->getAsCXXRecordDecl()].push_back(
            {Each,
             {},
             false,
             Within,
             !bRuns || !runsInPlaceParameter(Callee, k - Offset),
             static_cast<int>(k),
             Object});
        continue;
      }
    const CXXRecordDecl *Closure = closureClassOf(Each->getArg(k));
    if (!Closure)
      continue;
    const CXXMethodDecl *Operator =
        operatorOf(Closure, Each->getNumArgs() - k - 1);
    if (handsOn(Callee, k - Offset, Operator)) {
      Into.Calls[Closure].push_back(
          {Each, Arguments(k + 1), true, Within, false, static_cast<int>(k)});
      Lend(Operator, k + 1);
    }
  }
}

/// The closure class of the object \p Value is itself, unconverted, or null.
static const CXXRecordDecl *closureObject(const Stmt *Value) {
  const auto *E = dyn_cast_or_null<Expr>(Value);
  const CXXRecordDecl *Class =
      E && !E->getType().isNull() && !E->isTypeDependent()
          ? E->getType()->getAsCXXRecordDecl()
          : nullptr;
  return Class && Class->isLambda() ? Class : nullptr;
}

/// Whether \p Parent, which has the closure object \p Object as a child, only
/// names, keeps, copies, captures or gives it on, or calls it: every call that
/// runs it is then one the bindings record.
static bool onlyNamesClosure(const Stmt *Parent, const Expr *Object,
                             const CBodyBindings &Bindings) {
  const CXXRecordDecl *Closure = closureObject(Object);
  // (Recorded: a run at that call.)
  if (Bindings.HandedOn.contains(Parent) && !isa<CallExpr>(Parent))
    return true;
  if (isa<DeclStmt, LambdaExpr, ReturnStmt>(Parent) || !isa<Expr>(Parent))
    return true;
  if (isa<ParenExpr, ImplicitCastExpr, MaterializeTemporaryExpr,
          CXXBindTemporaryExpr, ExprWithCleanups, ConditionalOperator>(Parent))
    return closureObject(Parent) == Closure;
  if (const auto *Cast = dyn_cast<ExplicitCastExpr>(Parent))
    return Cast->getType()->isVoidType() || closureObject(Cast) == Closure;
  if (const auto *Comma = dyn_cast<BinaryOperator>(Parent))
    return Comma->getOpcode() == BO_Comma;
  if (const auto *Copy = dyn_cast<CXXConstructExpr>(Parent))
    return Copy->getConstructor()->getParent() == Closure &&
           Copy->getConstructor()->isCopyOrMoveConstructor();
  if (const auto *Member = dyn_cast<MemberExpr>(Parent)) {
    const auto *Method = dyn_cast<CXXMethodDecl>(Member->getMemberDecl());
    return Method && Method->getOverloadedOperator() == OO_Call;
  }
  if (const auto *Call = dyn_cast<CallExpr>(Parent)) {
    const FunctionDecl *Callee = Call->getDirectCallee();
    const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
    if (Method && Method->getParent()->isLambda())
      return Method->getOverloadedOperator() == OO_Call;
    if (Callee && Call->getNumArgs() == 1 && isListedMoveOrForward(Callee))
      return true;
    // Given to a parameter that runs it (recordCall).
    const unsigned Offset = isa<CXXOperatorCallExpr>(Call) && Method &&
                                    Method->isImplicitObjectMemberFunction()
                                ? 1
                                : 0;
    for (unsigned k = Offset; Callee && k < Call->getNumArgs(); ++k)
      if (Call->getArg(k) == Object)
        return Bindings.HandedOn.contains(Call) ||
               (k - Offset < Callee->getNumParams() &&
                (runsInPlaceParameter(Callee, k - Offset) ||
                 runsToCompletionParameter(Callee, k - Offset) ||
                 runsBeforeCompletionParameter(Callee, k - Offset)));
    return false;
  }
  return false;
}

/// Records the runs of the closures that are held by a function object, a local
/// or a parameter of a closure, that is only ever called, with what the closure
/// is given as it is; every other closure held so is used otherwise.
static void recordErased(CBodyBindings &Into) {
  llvm::DenseSet<const VarDecl *> Otherwise;
  for (const auto &[Name, Held] : Into.ErasedNames)
    if (!Into.OnlyCalled.contains(Name) || Into.InBlock.contains(Held))
      Otherwise.insert(Held);
  auto SameSignature = [](const CXXOperatorCallExpr *Call,
                          const CXXMethodDecl *Runs) {
    const auto *Named = dyn_cast<CXXMethodDecl>(Call->getDirectCallee());
    const unsigned Skipped =
        Runs && Runs->isExplicitObjectMemberFunction() ? 1 : 0;
    if (!Named || !Runs || !Named->isImplicitObjectMemberFunction() ||
        Named->getNumParams() + Skipped != Runs->getNumParams() ||
        Call->getNumArgs() != Named->getNumParams() + 1)
      return false;
    const ASTContext &Context = Runs->getASTContext();
    for (unsigned i = 0; i < Named->getNumParams(); ++i)
      if (!Context.hasSameType(Named->getParamDecl(i)->getType(),
                               Runs->getParamDecl(i + Skipped)->getType()))
        return false;
    return Named->getReturnType()->isVoidType() ||
           Context.hasSameType(Named->getReturnType(), Runs->getReturnType());
  };
  // In the order they are declared in, not that of their addresses, and until
  // nothing changes: that one isn't told makes its closure used otherwise, and
  // with that the parameters of the closure not told, whichever is asked first.
  llvm::SmallVector<const VarDecl *, 8> Order;
  for (const auto &[Held, Made] : Into.MadeOf)
    Order.push_back(Held);
  if (Order.empty())
    return;
  declaredFirst(Order, Order.front()->getASTContext());
  llvm::SmallVector<std::pair<const VarDecl *, const Expr *>, 4> Holders;
  for (bool bChanged = true; bChanged;) {
    bChanged = false;
    Holders.clear();
    for (const VarDecl *Held : Order) {
      const llvm::SmallVector<const Expr *, 1> &Made =
          Into.MadeOf.find(Held)->second;
      const auto *Parameter = dyn_cast<ParmVarDecl>(Held);
      bool bTold =
          Made.size() == 1 && Made.front() && !Otherwise.contains(Held);
      if (const auto *Of =
              Parameter ? dyn_cast<CXXMethodDecl>(Parameter->getDeclContext())
                        : nullptr;
          bTold && Of) {
        const auto Calls = Into.Calls.find(Of->getParent());
        bTold = Calls != Into.Calls.end() && Calls->second.size() == 1 &&
                !Into.UsedOtherwise.contains(Of->getParent());
      }
      const auto Calls = Into.ErasedCalls.find(Held);
      if (bTold && Calls != Into.ErasedCalls.end()) {
        const CXXRecordDecl *Closure =
            Made.front()->getType()->getAsCXXRecordDecl();
        bTold = llvm::all_of(Calls->second, [&](const auto &Call) {
          return SameSignature(
              Call.first, operatorOf(Closure, Call.first->getNumArgs() - 1));
        });
      }
      if (bTold)
        Holders.push_back({Held, Made.front()});
      else
        for (const Expr *Object : Made)
          if (Object)
            bChanged |= Into.UsedOtherwise
                            .insert(Object->getType()->getAsCXXRecordDecl())
                            .second;
    }
  }
  for (const auto &[Held, Object] : Holders) {
    const CXXRecordDecl *Closure = Object->getType()->getAsCXXRecordDecl();
    const auto Calls = Into.ErasedCalls.find(Held);
    if (Calls == Into.ErasedCalls.end())
      continue;
    for (const auto &[Call, Within] : Calls->second) {
      Into.ErasedAt[Call] = Closure;
      Into.Calls[Closure].push_back(
          {Call,
           llvm::SmallVector<const Expr *, 4>(
               Call->getArgs() + 1, Call->getArgs() + Call->getNumArgs()),
           true, Within, false, 0, Object, /*bErased=*/true});
    }
  }
}

static const CBodyBindings &bindingsOf(const Stmt *Body,
                                       const FunctionDecl *Function,
                                       ASTContext &Context) {
  auto &All = astCache<CBindingsOfBodies>(Context).Of;
  if (const auto Found = All.find(Body); Found != All.end())
    return *Found->second;
  auto Bindings = std::make_unique<CBodyBindings>();
  llvm::SmallVector<std::pair<const Stmt *, const LambdaExpr *>, 32> Work{
      {Body, nullptr}};
  // (Of a constructor, its initializers.)
  if (const auto *Constructor = dyn_cast_or_null<CXXConstructorDecl>(Function))
    for (const CXXCtorInitializer *Initializer : Constructor->inits())
      if (Initializer->isWritten())
        Work.push_back({Initializer->getInit(), nullptr});
  llvm::SmallPtrSet<const Stmt *, 32> Seen;
  while (!Work.empty()) {
    const auto [Each, Within] = Work.pop_back_val();
    if (!Each || !Seen.insert(Each).second)
      continue;
    ++Bindings->Size[Within];
    if (const auto *Lambda = dyn_cast<LambdaExpr>(Each)) {
      Bindings->Made.push_back(Lambda);
      // (Captured by reference: another name of it.)
      for (const Expr *Init : Lambda->capture_inits())
        if (isa_and_nonnull<DeclRefExpr>(Init))
          Bindings->OnlyCalled.insert(Init);
    }
    if (const auto *Declared = dyn_cast<DeclStmt>(Each))
      for (const Decl *One : Declared->decls())
        if (const auto *Held = dyn_cast<VarDecl>(One);
            Held && Held->hasLocalStorage() && Held->getInit() &&
            !Held->getType()->isDependentType() &&
            functionObject(Held->getType()))
          Bindings->MadeOf[Held].push_back(
              closureGiven(Held->getInit(), Bindings->HandedOn));
    if (const auto *Name = dyn_cast<DeclRefExpr>(Each))
      if (const auto *Held = dyn_cast<VarDecl>(Name->getDecl());
          Held && functionObject(Held->getType()))
        Bindings->ErasedNames.push_back({Name, Held});
    if (const auto *Call = dyn_cast<CallExpr>(Each))
      recordCall(Call, Within, *Bindings, Context);
    // (Its address compared: no use of the closure.)
    if (const auto *Compared = dyn_cast<BinaryOperator>(Each);
        Compared && Compared->isComparisonOp())
      for (const Expr *Side : {Compared->getLHS(), Compared->getRHS()})
        if (const auto *Address =
                dyn_cast<UnaryOperator>(Side->IgnoreParenImpCasts());
            Address && Address->getOpcode() == UO_AddrOf)
          Bindings->HandedOn.insert(Address);
    for (const Stmt *Child : childrenOnce(Each))
      if (const CXXRecordDecl *Closure = closureObject(Child)) {
        if (!onlyNamesClosure(Each, cast<Expr>(Child), *Bindings) ||
            (isa<ReturnStmt>(Each) && !Within))
          Bindings->UsedOtherwise.insert(Closure);
        if (isa<ReturnStmt>(Each))
          Bindings->GivenBack.insert(Closure);
        const auto *Capturing = dyn_cast<LambdaExpr>(Each);
        if (Capturing ||
            (isa<CXXConstructExpr>(Each) && closureObject(Each) == Closure))
          Bindings->Copied.insert(Closure);
        for (const LambdaExpr *In : {Within, Capturing})
          if (In && !llvm::is_contained(Bindings->NamedIn[Closure], In))
            Bindings->NamedIn[Closure].push_back(In);
      }
    if (const auto *Call = dyn_cast<CallExpr>(Each)) {
      if (const auto *Assign = dyn_cast<CXXOperatorCallExpr>(Call);
          Assign && Assign->getOperator() == OO_Equal &&
          Assign->getNumArgs() == 2)
        if (const VarDecl *Into = variableNamed(Assign->getArg(0)))
          Bindings->Assigned[Into].push_back(
              {Assign->getArg(1), Assign, Within});
    } else if (const auto *Assign = dyn_cast<BinaryOperator>(Each);
               Assign && Assign->getOpcode() == BO_Assign)
      if (const VarDecl *Into = variableNamed(Assign->getLHS()))
        Bindings->Assigned[Into].push_back({Assign->getRHS(), Assign, Within});
    if (const auto *Block = dyn_cast<BlockExpr>(Each))
      for (const BlockDecl::Capture &Capture :
           Block->getBlockDecl()->captures())
        Bindings->InBlock.insert(Capture.getVariable());
    if (const auto *Compare = dyn_cast<BinaryOperator>(Each);
        Compare && Compare->isComparisonOp())
      for (const Expr *Side : {Compare->getLHS(), Compare->getRHS()})
        if (const VarDecl *Variable =
                variableNamed(Side->IgnoreParenImpCasts()))
          Bindings->Compared.insert(Variable);
    pushEvaluated(Each, Within, Work);
  }
  recordErased(*Bindings);
  return *(astCache<CBindingsOfBodies>(Context).Of[Body] = std::move(Bindings));
}

/// The bindings of the body the closure \p Closure is made in, or null.
static const CBodyBindings *bindingsAround(const CXXRecordDecl *Closure,
                                           ASTContext &Context) {
  auto &Bodies = astCache<CBindingsOfBodies>(Context).BodyOf;
  const auto [It, bNew] = Bodies.try_emplace(Closure, nullptr);
  if (bNew)
    It->second = bodyAround(Closure);
  const Stmt *Body = It->second;
  return Body ? &bindingsOf(Body, functionAround(Closure), Context) : nullptr;
}

/// Whether \p Closure is given back by the body of a closure in place, and only
/// named, copied, captured, given back or called wherever that goes, in bodies
/// that are in place themselves: it follows the result (3.2.4).
static bool givenBackInPlace(const CXXRecordDecl *Closure,
                             ASTContext &Context) {
  const CBodyBindings *Bindings = bindingsAround(Closure, Context);
  if (!Bindings || !Bindings->GivenBack.contains(Closure) ||
      Bindings->UsedOtherwise.contains(Closure) ||
      Closure->isDependentContext())
    return false;
  const CXXMethodDecl *Operator = Closure->getLambdaCallOperator();
  if (Operator && isa_and_nonnull<CoroutineBodyStmt>(Operator->getBody()))
    return false;
  const auto Found = Bindings->NamedIn.find(Closure);
  return Found != Bindings->NamedIn.end() &&
         llvm::all_of(Found->second, [&](const LambdaExpr *In) {
           return closureInPlace(In->getLambdaClass(), Context);
         });
}

/// Whether \p Closure is held by a function object that is a local or a
/// parameter of a closure in place, which is only ever called (recordErased),
/// and used in no other way.
static bool heldInPlace(const CXXRecordDecl *Closure, ASTContext &Context) {
  const CBodyBindings *Bindings = bindingsAround(Closure, Context);
  if (!Bindings || Closure->isDependentContext() ||
      Bindings->UsedOtherwise.contains(Closure))
    return false;
  const auto Calls = Bindings->Calls.find(Closure);
  return Calls != Bindings->Calls.end() &&
         llvm::all_of(Calls->second, [&](const CClosureCall &Call) {
           return Call.bErased &&
                  (!Call.Within ||
                   closureInPlace(Call.Within->getLambdaClass(), Context));
         });
}

// (One copied to another closure variable, or into a closure that captures it,
// is made after it in a scope that ends no later; closures can't be assigned.
// What gives it to anything else, or back, isn't told.)
bool copiesEndFirst(const CXXRecordDecl *Closure, ASTContext &Context) {
  llvm::SmallVector<const CXXRecordDecl *, 4> Work{Closure};
  llvm::SmallPtrSet<const CXXRecordDecl *, 4> Seen;
  while (!Work.empty()) {
    const CXXRecordDecl *Each = Work.pop_back_val();
    if (!Each || !Seen.insert(Each).second)
      continue;
    const CBodyBindings *Bindings = bindingsAround(Each, Context);
    if (!Bindings || Bindings->UsedOtherwise.contains(Each) ||
        Bindings->GivenBack.contains(Each))
      return false;
    if (const auto Named = Bindings->NamedIn.find(Each);
        Named != Bindings->NamedIn.end())
      for (const LambdaExpr *In : Named->second)
        Work.push_back(In->getLambdaClass());
  }
  return true;
}

static thread_local unsigned s_nClosuresOpen = 0;
bool closuresOpen() { return s_nClosuresOpen != 0; }

bool closureInPlace(const CXXRecordDecl *Closure, ASTContext &Context) {
  if (!Closure || !Closure->isLambda())
    return false;
  CClosuresInPlace &Known = bodyCache<CClosuresInPlace>(Context);
  if (const auto Found = Known.Of.find(Closure); Found != Known.Of.end())
    return Found->second;
  // (Asked of itself: no, on which nothing that says no may be remembered to
  // rest before it is answered. A yes holds whatever the answer is.)
  for (unsigned i = 0; i < Known.Open.size(); ++i)
    if (Known.Open[i].first == Closure) {
      for (unsigned k = i; k < Known.Open.size(); ++k)
        Known.Open[k].second = std::min(Known.Open[k].second, i);
      return false;
    }
  const unsigned Own = Known.Open.size();
  const size_t nUnsettled = Known.Unsettled.size();
  Known.Open.push_back({Closure, Own});
  llvm::SaveAndRestore Opened(s_nClosuresOpen, s_nClosuresOpen + 1);
  // (A coroutine's frame outlives the call that starts it, but one awaited
  // to completion where it is called leaves nothing: a part of the body it
  // is written in, as a closure called there is.)
  const LambdaExpr *Made = lambdaOfClosure(Closure, Context);
  const bool bInPlace =
      calledOnlyInPlace(Made, Context) || awaitedWhereCalled(Made, Context) ||
      givenBackInPlace(Closure, Context) || heldInPlace(Closure, Context);
  const unsigned RestsOn = Known.Open.pop_back_val().second;
  if (bInPlace) {
    Known.Of[Closure] = true;
  } else if (RestsOn < Own) {
    Known.Unsettled.push_back(Closure);
    return false;
  } else {
    Known.Of[Closure] = false;
  }
  // (What rests on this one: with a no, as it was assumed, it holds; with a
  // yes it is asked again.)
  if (RestsOn == Own) {
    if (!bInPlace)
      for (size_t i = nUnsettled; i < Known.Unsettled.size(); ++i)
        Known.Of[Known.Unsettled[i]] = false;
    Known.Unsettled.truncate(nUnsettled);
  }
  return bInPlace;
}

llvm::ArrayRef<CClosureCall> closureCalls(const CXXRecordDecl *Closure,
                                          ASTContext &Context) {
  const CBodyBindings *Bindings = Closure && Closure->isLambda()
                                      ? bindingsAround(Closure, Context)
                                      : nullptr;
  if (!Bindings)
    return {};
  const auto Found = Bindings->Calls.find(Closure);
  return Found == Bindings->Calls.end() ? llvm::ArrayRef<CClosureCall>()
                                        : Found->second;
}

/// Whether the call operator of \p Lambda, its result or a parameter carries an
/// annotation: its body is then verified by its declaration, as a function's.
static bool annotatedOperator(const LambdaExpr *Lambda) {
  auto Annotated = [](const Decl *Declared) {
    return llvm::any_of(Declared->specific_attrs<AnnotateAttr>(),
                        [](const AnnotateAttr *Annotation) {
                          return Annotation->getAnnotation().starts_with(
                              "malterlib-");
                        });
  };
  const CXXMethodDecl *Pattern = Lambda->getCallOperator();
  return !Pattern || Annotated(Pattern) ||
         llvm::any_of(Pattern->parameters(), Annotated);
}

llvm::SmallVector<const CXXMethodDecl *, 1>
operatorsRun(const LambdaExpr *Lambda, llvm::ArrayRef<CClosureCall> Calls) {
  const CXXRecordDecl *Closure = Lambda->getLambdaClass();
  llvm::SmallVector<const CXXMethodDecl *, 1> Runs;
  auto Add = [&](const CXXMethodDecl *Operator) {
    if (!llvm::is_contained(Runs, Operator))
      Runs.push_back(Operator);
  };
  for (const CClosureCall &Call : Calls) {
    if (const auto *Named =
            dyn_cast_or_null<CXXMethodDecl>(Call.Site->getDirectCallee());
        Named && Named->getParent() == Closure)
      Add(Named);
    else if (Call.bArgumentsTold)
      Add(operatorOf(Closure, Call.Arguments.size()));
    // (Of a generic one any that is instantiated.)
    else if (const FunctionTemplateDecl *Generic =
                 Lambda->getDependentCallOperator()) {
      for (const FunctionDecl *Each : snapshotOf(Generic->specializations()))
        if (Each->getBody())
          Add(cast<CXXMethodDecl>(Each));
    } else
      Add(Closure->getLambdaCallOperator());
  }
  return Runs;
}

EAnswer boundaryAnswer(EBoundary Boundary, EWay Way) {
  // (No default: another boundary or way is answered here or doesn't compile.)
  switch (Boundary) {
  case EBoundary::Parameter:
    switch (Way) {
    case EWay::Direct:
    case EWay::HandedOn:
    case EWay::FunctionObject:
      return EAnswer::Followed;
    case EWay::Runner:
    case EWay::RunnerGivesResult:
      return EAnswer::Declared;
    }
    break;
  case EBoundary::Result:
    switch (Way) {
    case EWay::Direct:
    case EWay::HandedOn:
    case EWay::RunnerGivesResult:
    case EWay::FunctionObject:
      return EAnswer::Followed;
    case EWay::Runner:
      return EAnswer::Declared;
    }
    break;
  case EBoundary::Completion:
    switch (Way) {
    case EWay::Direct:
    case EWay::HandedOn:
    case EWay::Runner:
    case EWay::RunnerGivesResult:
    case EWay::FunctionObject:
      return EAnswer::Declared;
    }
    break;
  case EBoundary::CaptureByName:
  case EBoundary::CaptureCopy:
    switch (Way) {
    case EWay::Direct:
    case EWay::HandedOn:
    case EWay::Runner:
    case EWay::RunnerGivesResult:
    case EWay::FunctionObject:
      return EAnswer::Followed;
    }
    break;
  case EBoundary::CaptureInObject:
    switch (Way) {
    case EWay::Direct:
    case EWay::HandedOn:
    case EWay::Runner:
    case EWay::RunnerGivesResult:
      return EAnswer::Followed;
    case EWay::FunctionObject:
      return EAnswer::Declared;
    }
    break;
  }
  return EAnswer::Declared;
}

EWay wayOf(const CClosureCall &Call) {
  if (Call.bErased)
    return EWay::FunctionObject;
  if (Call.iGiven < 0)
    return EWay::Direct;
  if (Call.bArgumentsTold)
    return EWay::HandedOn;
  return givesResult(Call) ? EWay::RunnerGivesResult : EWay::Runner;
}

bool givesResult(const CClosureCall &Call) {
  const FunctionDecl *Callee = Call.Site->getDirectCallee();
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
  const int Offset = isa<CXXOperatorCallExpr>(Call.Site) && Method &&
                             Method->isImplicitObjectMemberFunction()
                         ? 1
                         : 0;
  return Callee && Call.iGiven >= Offset &&
         returnsGivenResultParameter(Callee, Call.iGiven - Offset);
}

namespace {
/// Whether a parameter that is a changeable owner is used in any way that isn't
/// known to only read it or what it owns.
struct COwnerChanged : TCVisitOnce<COwnerChanged> {
  ASTContext &Context;
  const ParmVarDecl *Parameter;
  bool bChanged = false;
  COwnerChanged(ASTContext &Context, const ParmVarDecl *Parameter)
      : Context(Context), Parameter(Parameter) {}
  bool shouldVisitImplicitCode() const { return true; }
  bool onlyRead(const DeclRefExpr *E) const {
    const Expr *Below = E;
    for (int Depth = 0; Depth < 16; ++Depth) {
      const auto Parents = parentsOf(Context, *Below);
      const Expr *Above = Parents.empty() ? nullptr : Parents[0].get<Expr>();
      if (!Above)
        return false;
      if (const auto *Lambda = dyn_cast<LambdaExpr>(Above))
        return llvm::is_contained(Lambda->capture_inits(), Below);
      if (isa<ImplicitCastExpr>(Above) &&
          (Above->getType().isConstQualified() ||
           (Above->getType()->isPointerType() &&
            Above->getType()->getPointeeType().isConstQualified())))
        return true;
      if (const auto *Call = dyn_cast<CXXOperatorCallExpr>(Above))
        return Call->getArg(0) == Below &&
               (Call->getOperator() == OO_Arrow ||
                (Call->getOperator() == OO_Star && Call->getNumArgs() == 1));
      if (const auto *Member = dyn_cast<MemberExpr>(Above)) {
        const auto *Method = dyn_cast<CXXMethodDecl>(Member->getMemberDecl());
        return Method && Method->isConst();
      }
      const auto *Unary = dyn_cast<UnaryOperator>(Above);
      if (Unary && Unary->getOpcode() == UO_LNot)
        return true;
      if (!isa<ParenExpr, ImplicitCastExpr>(Above) &&
          !(Unary && Unary->getOpcode() == UO_Deref))
        return false;
      Below = Above;
    }
    return false;
  }
  bool VisitDeclRefExpr(DeclRefExpr *E) {
    if (E->getDecl() == Parameter && !onlyRead(E))
      bChanged = true;
    return !bChanged;
  }
};

/// Decides which closures of one body are lowered where they run
/// (splicedWhereCalled): the greatest set in which every run is a recorded
/// call written in the body that makes the closure or in a closure of the set;
/// no closure runs itself; each body has a graph, and the root it is lowered
/// into is lowered; and what is lowered in all stays within the budget.
struct CDecideSpliced {
  CBodyBindings &Bindings;
  const FunctionDecl *Function;
  ASTContext &Context;
  /// The calls each body evaluates; without an entry, it has no graph.
  llvm::DenseMap<const FunctionDecl *, llvm::DenseSet<const CallExpr *>>
      Evaluated;
  llvm::DenseMap<const CXXRecordDecl *,
                 llvm::SmallVector<const CXXMethodDecl *, 1>>
      Runs;

  /// (Of an initializer, not of a function, null and that; of an Objective-C
  /// method or a block, that and its body.)
  const Stmt *Initializer;
  const Decl *MethodOrBlock;

  CDecideSpliced(CBodyBindings &Bindings, const FunctionDecl *Function,
                 const Stmt *Initializer, const Decl *MethodOrBlock,
                 ASTContext &Context)
      : Bindings(Bindings), Function(Function), Context(Context),
        Initializer(Initializer), MethodOrBlock(MethodOrBlock) {}

  /// (One called where it is written is part of the body around it.)
  bool part(const LambdaExpr *Lambda) const {
    return Bindings.Spliced.contains(Lambda->getLambdaClass()) ||
           inlinedOperator(Lambda, Context);
  }
  static bool writtenIn(const CXXRecordDecl *Closure,
                        const LambdaExpr *Lambda) {
    const auto *Operator = dyn_cast<CXXMethodDecl>(Closure->getDeclContext());
    return Operator && Operator->getParent() == Lambda->getLambdaClass();
  }
  bool drop(const CXXRecordDecl *Closure) {
    return Bindings.Spliced.erase(Closure);
  }

  /// Whether every boundary of the closure \p Lambda that its body has as a
  /// function's own, run by \p Operators, is judged when the body is lowered
  /// where it runs. What isn't followed there is judged by the declarations of
  /// the closure's own root, which it then keeps.
  bool boundariesJudged(const LambdaExpr *Lambda,
                        llvm::ArrayRef<const CXXMethodDecl *> Operators,
                        llvm::ArrayRef<CClosureCall> Calls) const {
    auto Declared = [&](EBoundary Boundary) {
      return llvm::any_of(Calls, [&](const CClosureCall &Call) {
        return boundaryAnswer(Boundary, wayOf(Call)) == EAnswer::Declared;
      });
    };
    for (const CXXMethodDecl *Operator : Operators)
      if (const auto *Coroutine =
              dyn_cast<CoroutineBodyStmt>(Operator->getBody())) {
        if (!Declared(EBoundary::Completion))
          continue;
        llvm::SmallVector<const Stmt *, 32> Work{Coroutine->getBody()};
        while (!Work.empty()) {
          const Stmt *Each = Work.pop_back_val();
          if (!Each || isa<LambdaExpr, BlockExpr>(Each))
            continue;
          if (const auto *Return = dyn_cast<CoreturnStmt>(Each);
              Return && Return->getOperand() &&
              !Return->getOperand()->getType()->isVoidType() &&
              !cantRefer(Return->getOperand()->getType(), Context))
            return false;
          for (const Stmt *Child : childrenOnce(Each))
            Work.push_back(Child);
        }
      } else if (const QualType Gives = Operator->getReturnType();
                 Declared(EBoundary::Result) && !Gives->isVoidType() &&
                 !cantRefer(Gives, Context))
        return false;
    for (const LambdaCapture &Each : Lambda->captures())
      if (Declared(captured(Lambda, Each, Calls)) ||
          freshKeyCopied(Each, Calls))
        return false;
    return true;
  }

  /// Whether \p Each copies the fresh key of an entry into what runs after a
  /// suspension: its authority is the variable's, and no copy's.
  static bool freshKeyCopied(const LambdaCapture &Each,
                             llvm::ArrayRef<CClosureCall> Calls) {
    const auto *Variable = Each.capturesVariable()
                               ? dyn_cast<VarDecl>(Each.getCapturedVar())
                               : nullptr;
    return Variable && Each.getCaptureKind() == LCK_ByCopy &&
           Variable->getInit() &&
           llvm::any_of(Calls,
                        [](const CClosureCall &Call) { return Call.bLater; }) &&
           keyOfEntries(Variable->getInit());
  }

  /// What the capture \p Each of \p Lambda is.
  EBoundary captured(const LambdaExpr *Lambda, const LambdaCapture &Each,
                     llvm::ArrayRef<CClosureCall> Calls) const {
    if (Each.capturesThis() && Each.getCaptureKind() == LCK_ByRef)
      return EBoundary::CaptureByName;
    if (Each.capturesThis() && Each.getCaptureKind() == LCK_This)
      return EBoundary::CaptureByName;
    if (!Each.capturesVariable())
      return EBoundary::CaptureInObject;
    const auto *Variable = dyn_cast<VarDecl>(Each.getCapturedVar());
    const bool bByName = Each.getCaptureKind() == LCK_ByRef &&
                         !(Variable && Variable->isInitCapture());
    if (bByName || (Variable && Variable->isInitCapture() &&
                    Variable->getType()->isReferenceType())) {
      // (Made in a run of another closure and run outside that one's body.)
      const auto *Maker =
          dyn_cast<CXXMethodDecl>(Lambda->getLambdaClass()->getDeclContext());
      if (!Maker || !Maker->getParent()->isLambda())
        return EBoundary::CaptureByName;
      const bool bInMaker = llvm::all_of(Calls, [&](const CClosureCall &Call) {
        const DeclContext *At =
            Call.Within ? Call.Within->getLambdaClass() : nullptr;
        for (; At; At = At->getParent())
          if (At == Maker || At == Maker->getParent())
            return true;
        return false;
      });
      return bInMaker ? EBoundary::CaptureByName : EBoundary::CaptureInObject;
    }
    const QualType Type =
        Variable ? Variable->getType().getNonReferenceType() : QualType();
    return Type.isNull() || Type->isArrayType() || Type->isMemberPointerType()
               ? EBoundary::CaptureInObject
               : EBoundary::CaptureCopy;
  }

  /// Whether \p Declared is declared to lose its entries only in a phase.
  static bool phaseEntries(const Decl *Declared) {
    return llvm::any_of(Declared->specific_attrs<AnnotateAttr>(),
                        [](const AnnotateAttr *Annotation) {
                          return Annotation->getAnnotation() ==
                                 AnnotationActorEntries;
                        });
  }

  /// Whether \p Made is what a call gives that is given a collection declared
  /// to lose its entries only in a phase.
  static bool keyOfEntries(const Expr *Made) {
    llvm::SmallVector<const Stmt *, 8> Work{Made};
    while (!Work.empty()) {
      const Stmt *Each = Work.pop_back_val();
      if (!Each || isa<LambdaExpr>(Each))
        continue;
      if (const auto *Call = dyn_cast<CallExpr>(Each))
        for (const Expr *Given : Call->arguments())
          if (const auto *Member =
                  dyn_cast<MemberExpr>(Given->IgnoreParenImpCasts());
              Member && phaseEntries(Member->getMemberDecl()))
            return true;
      for (const Stmt *Child : childrenOnce(Each))
        Work.push_back(Child);
    }
    return false;
  }

  void candidates() {
    for (const LambdaExpr *Lambda : Bindings.Made) {
      const CXXRecordDecl *Closure = Lambda->getLambdaClass();
      const auto Calls = Bindings.Calls.find(Closure);
      if (Closure->isDependentContext() || inPlaceOperator(Lambda, Context) ||
          annotatedOperator(Lambda) || Calls == Bindings.Calls.end() ||
          Bindings.UsedOtherwise.contains(Closure) ||
          !closureInPlace(Closure, Context))
        continue;
      auto &Operators = Runs[Closure] = operatorsRun(Lambda, Calls->second);
      if (!Operators.empty() &&
          llvm::all_of(Operators,
                       [&](const CXXMethodDecl *Operator) {
                         return Operator &&
                                Operator->doesThisDeclarationHaveABody() &&
                                (!isa<CoroutineBodyStmt>(Operator->getBody()) ||
                                 awaitedWhereCalled(Lambda, Context));
                       }) &&
          boundariesJudged(Lambda, Operators, Calls->second))
        Bindings.Spliced.insert(Closure);
    }
  }

  void graphs() {
    auto Add = [&](const FunctionDecl *Of) {
      llvm::DenseSet<const CallExpr *> Calls;
      if (Evaluated.contains(Of) ||
          !evaluatedCalls(Of, Of ? nullptr : Initializer, Context, Calls,
                          Of ? nullptr : MethodOrBlock))
        return;
      Evaluated[Of] = std::move(Calls);
    };
    Add(Function);
    for (const LambdaExpr *Lambda : Bindings.Made) {
      const CXXRecordDecl *Closure = Lambda->getLambdaClass();
      if (const auto Found = Runs.find(Closure); Found != Runs.end()) {
        for (const CXXMethodDecl *Operator : Found->second)
          if (Operator && Operator->getBody())
            Add(Operator);
      } else if (const CXXMethodDecl *Operator =
                     inlinedOperator(Lambda, Context))
        Add(Operator);
      else if (const CXXMethodDecl *Operator = Closure->getLambdaCallOperator();
               Operator && Operator->getBody() &&
               !Operator->isDependentContext())
        Add(Operator);
      if (Bindings.Spliced.contains(Closure) &&
          !llvm::all_of(Runs.find(Closure)->second,
                        [&](const CXXMethodDecl *Operator) {
                          return Evaluated.contains(Operator);
                        }))
        drop(Closure);
    }
  }

  /// One pass of what takes a closure out of the set; false when none does.
  /// (The bodies are lowered for the last alone, with what the others leave.)
  bool narrow() { return calledOutside() || overBudget() || refused(); }

  /// Takes out what is called in a body that isn't lowered into the one that
  /// makes it. (One whose every call is in code no way through the graphs
  /// evaluates runs nowhere: nothing of it is judged, as of that code itself.)
  bool calledOutside() {
    bool bChanged = false;
    for (const LambdaExpr *Lambda : Bindings.Made) {
      const CXXRecordDecl *Closure = Lambda->getLambdaClass();
      if (Bindings.Spliced.contains(Closure) &&
          llvm::any_of(Bindings.Calls.find(Closure)->second,
                       [&](const CClosureCall &Call) {
                         return Call.Within && !part(Call.Within) &&
                                !writtenIn(Closure, Call.Within);
                       }))
        bChanged |= drop(Closure);
    }
    return bChanged;
  }

  using CCalledIn = llvm::DenseMap<const LambdaExpr *,
                                   llvm::SmallVector<const LambdaExpr *, 4>>;

  /// Takes out what calls itself, and of each root that lowering would add more
  /// to than the budget what adds most, until it doesn't: on the graph of the
  /// calls alone, saturating. No body is lowered for it, and what is taken out
  /// doubles from round to round: as many rounds as the logarithm of the number
  /// of closures, and as the calls are deep. What is lowered into a root is so
  /// what is written there and at most the budget, 16 times what is written in
  /// all, taken as 250 to 2,500 expressions and statements.
  bool overBudget() {
    unsigned nWritten = 0;
    for (const auto &[Within, nSize] : Bindings.Size)
      nWritten += nSize;
    const unsigned nMost = std::clamp(nWritten, 250u, 2500u) * 16;
    bool bAny = false;
    for (unsigned nTake = 1;; nTake *= 2) {
      while (calledOutside())
        bAny = true;
      if (!lighten(nMost, nTake))
        return bAny;
      bAny = true;
    }
  }

  /// One round of overBudget: takes at most \p nTake closures out of each root.
  bool lighten(unsigned nMost, unsigned nTake) {
    CCalledIn CalledIn;
    for (const LambdaExpr *Lambda : Bindings.Made)
      if (const auto Calls = Bindings.Calls.find(Lambda->getLambdaClass());
          Calls != Bindings.Calls.end() && part(Lambda))
        for (const CClosureCall &Call : Calls->second)
          CalledIn[Call.Within].push_back(Lambda);
    // (What each closure adds where it is called: its own and what is called in
    // it, once all of that is known.)
    llvm::DenseMap<const CXXRecordDecl *, unsigned> Weight;
    auto AddedTo = [&](const LambdaExpr *Within) -> std::optional<unsigned> {
      unsigned nAdded = 0;
      if (const auto Found = CalledIn.find(Within); Found != CalledIn.end())
        for (const LambdaExpr *Called : Found->second) {
          const auto Known = Weight.find(Called->getLambdaClass());
          if (Known == Weight.end())
            return std::nullopt;
          nAdded = std::min(nAdded + Known->second, nMost + 1);
        }
      return nAdded;
    };
    for (bool bMore = true; bMore;) {
      bMore = false;
      for (const LambdaExpr *Lambda : Bindings.Made)
        if (part(Lambda) && !Weight.contains(Lambda->getLambdaClass()))
          if (const std::optional<unsigned> nAdded = AddedTo(Lambda)) {
            Weight[Lambda->getLambdaClass()] =
                std::min(*nAdded + Bindings.Size.lookup(Lambda), nMost + 1);
            bMore = true;
          }
    }
    bool bChanged = false;
    for (const LambdaExpr *Lambda : Bindings.Made)
      if (const CXXRecordDecl *Closure = Lambda->getLambdaClass();
          Bindings.Spliced.contains(Closure) && !Weight.contains(Closure))
        bChanged |= drop(Closure);
    if (bChanged)
      return true;
    bChanged = lightenRoot(nullptr, CalledIn, Weight, nMost, nTake);
    for (const LambdaExpr *Lambda : Bindings.Made)
      if (!part(Lambda))
        bChanged |= lightenRoot(Lambda, CalledIn, Weight, nMost, nTake);
    return bChanged;
  }

  bool
  lightenRoot(const LambdaExpr *Root, const CCalledIn &CalledIn,
              const llvm::DenseMap<const CXXRecordDecl *, unsigned> &Weight,
              unsigned nMost, unsigned nTake) {
    const auto Found = CalledIn.find(Root);
    if (Found == CalledIn.end())
      return false;
    uint64_t nAdded = 0;
    llvm::MapVector<const CXXRecordDecl *, uint64_t> Adds;
    for (const LambdaExpr *Called : Found->second) {
      const CXXRecordDecl *Closure = Called->getLambdaClass();
      const unsigned nWeight = Weight.lookup(Closure);
      nAdded += nWeight;
      if (Bindings.Spliced.contains(Closure))
        Adds[Closure] += nWeight;
    }
    auto Most = Adds.takeVector();
    llvm::stable_sort(
        Most, [](const auto &A, const auto &B) { return A.second > B.second; });
    bool bChanged = false;
    for (const auto &[Closure, nWeight] : Most) {
      if (nAdded <= nMost || nTake-- == 0)
        break;
      nAdded -= nWeight;
      bChanged |= drop(Closure);
    }
    return bChanged;
  }

  /// Takes the closures out whose root isn't lowered, asked with the set as it
  /// is.
  bool refused() {
    if (Bindings.Spliced.empty())
      return false;
    const CClosuresAsWritten Deciding(EClosuresAsked::Deciding);
    CRoot Root;
    Root.Function = Function;
    // (One in an instantiated type has no lambda expression in the tree: a
    // function's root.)
    if (isLambdaFunction(Function)) {
      Root.Lambda =
          lambdaOfClosure(cast<CXXMethodDecl>(Function)->getParent(), Context);
      if (Root.Lambda)
        Root.Kind = ERootKind::Lambda;
    }
    if (const auto *Method = dyn_cast_or_null<ObjCMethodDecl>(MethodOrBlock)) {
      Root.Kind = ERootKind::ObjCMethod;
      Root.Method = Method;
    } else if (const auto *Block = dyn_cast_or_null<BlockDecl>(MethodOrBlock)) {
      Root.Kind = ERootKind::Block;
      Root.Block = writtenBlock(Block, Context);
    }
    // (An initializer is lowered into each constructor that runs it.)
    if (!Evaluated.contains(Function) ||
        ((Function || MethodOrBlock) && refusalOf(Root, Context).Reason)) {
      Bindings.Spliced.clear();
      return true;
    }
    // (Those made in the body of a closure that is a root of its own.)
    bool bChanged = false;
    for (const LambdaExpr *Lambda : Bindings.Made) {
      const CXXMethodDecl *Operator =
          Lambda->getLambdaClass()->getLambdaCallOperator();
      if (part(Lambda) || !Operator || Operator->isDependentContext())
        continue;
      auto Within = [&](const LambdaExpr *Each) {
        return Bindings.Spliced.contains(Each->getLambdaClass()) &&
               writtenIn(Each->getLambdaClass(), Lambda);
      };
      if (llvm::none_of(Bindings.Made, Within))
        continue;
      CRoot Own;
      Own.Kind = ERootKind::Lambda;
      Own.Function = Operator;
      Own.Lambda = Lambda;
      if (Evaluated.contains(Operator) && !refusalOf(Own, Context).Reason)
        continue;
      for (const LambdaExpr *Each : Bindings.Made)
        if (Within(Each))
          bChanged |= drop(Each->getLambdaClass());
    }
    return bChanged;
  }
};
} // namespace

static void decideSpliced(CBodyBindings &Bindings, const FunctionDecl *Function,
                          const Stmt *Initializer, const Decl *MethodOrBlock,
                          ASTContext &Context) {
  Bindings.bSplicedDecided = true;
  const auto *Value = dyn_cast_or_null<Expr>(Initializer);
  if (Function ? Function->isDependentContext()
               : (MethodOrBlock
                      ? cast<DeclContext>(MethodOrBlock)->isDependentContext()
                      : !Value || Value->isInstantiationDependent() ||
                            Value->containsErrors()) ||
                     llvm::any_of(Bindings.Made, [](const LambdaExpr *Each) {
                       return Each->getLambdaClass()->isDependentContext();
                     }))
    return;
  CDecideSpliced Decide(Bindings, Function, Initializer, MethodOrBlock,
                        Context);
  Decide.candidates();
  if (Bindings.Spliced.empty())
    return;
  Decide.graphs();
  while (Decide.narrow())
    ;
}

namespace {
/// What is outermost around each closure lowered where it runs: a function, or
/// the class or namespace whose member or variable is initialized with it.
struct CAroundLowered {
  llvm::DenseSet<const Decl *> Of;
};
} // namespace

/// The outermost function or Objective-C method around \p Context, or a block
/// that is in neither; or where it is declared.
static const Decl *outermostAround(const DeclContext *At) {
  const Decl *Outermost = nullptr;
  for (; At; At = At->getParent()) {
    if (isa<FunctionDecl, ObjCMethodDecl, BlockDecl>(At))
      Outermost = cast<Decl>(At);
    else if (!Outermost &&
             !(isa<CXXRecordDecl>(At) && cast<CXXRecordDecl>(At)->isLambda()))
      return cast<Decl>(At)->getCanonicalDecl();
  }
  return Outermost ? Outermost->getCanonicalDecl() : nullptr;
}

bool withLoweredClosure(const Decl *Root, const ASTContext &Context) {
  const auto &Around = astCache<CAroundLowered>(Context).Of;
  if (!Root || Around.empty())
    return !Around.empty();
  const auto *Own = dyn_cast<DeclContext>(Root);
  if (Around.contains(outermostAround(Own ? Own : Root->getDeclContext())))
    return true;
  // (A constructor runs the default member initializers of its class.)
  const auto *Constructor = dyn_cast<CXXConstructorDecl>(Root);
  return Constructor &&
         Around.contains(Constructor->getParent()->getCanonicalDecl());
}

bool splicedWhereCalled(const CXXRecordDecl *Closure, ASTContext &Context) {
  if (!Closure || !Closure->isLambda() || closuresAsWritten())
    return false;
  auto *Bindings =
      const_cast<CBodyBindings *>(bindingsAround(Closure, Context));
  if (!Bindings)
    return false;
  if (!Bindings->bSplicedDecided) {
    const FunctionDecl *Function = functionAround(Closure);
    // (Asked of the bodies as they are written: no answer that is remembered
    // of the lowered ones can rest on what isn't decided yet.)
    {
      const CClosuresAsWritten AsWritten;
      decideSpliced(*Bindings, Function,
                    Function ? nullptr : bodyAround(Closure),
                    methodOrBlockAround(Closure), Context);
    }
    for (const CXXRecordDecl *Each : Bindings->Spliced)
      astCache<CAroundLowered>(Context).Of.insert(
          outermostAround(Each->getDeclContext()));
  }
  const bool bLowered = Bindings->Spliced.contains(Closure);
  s_bRestsOnLowering |= bLowered;
  return bLowered;
}

/// What \p Ask answers, remembered as \p t_CFacts::Of[Key] together with
/// whether it rests on what is lowered: what doesn't is one answer for both
/// ways a body is asked.
template <typename t_CFacts, typename t_CKey, typename FAsk>
static const typename t_CFacts::CAnswer &
rememberedForBoth(const t_CKey &Key, ASTContext &Context, FAsk &&Ask) {
  auto &Known = bodyCache<t_CFacts>(Context).Of;
  if (const auto Found = Known.find(Key); Found != Known.end()) {
    s_bRestsOnLowering |= Found->second->bRestsOnLowering;
    return *Found->second;
  }
  if (closuresAsWritten()) {
    const auto &Lowered =
        bodyCache<t_CFacts>(Context, EClosuresAsked::Lowered).Of;
    if (const auto Found = Lowered.find(Key);
        Found != Lowered.end() && !Found->second->bRestsOnLowering)
      return *Found->second;
  }
  auto Answer = std::make_unique<typename t_CFacts::CAnswer>();
  const bool bBefore = std::exchange(s_bRestsOnLowering, false);
  Ask(*Answer);
  Answer->bRestsOnLowering = s_bRestsOnLowering;
  s_bRestsOnLowering |= bBefore;
  return *(bodyCache<t_CFacts>(Context).Of[Key] = std::move(Answer));
}

bool changedInCopies(const CXXRecordDecl *Closure, const VarDecl *Variable,
                     ASTContext &Context) {
  const CBodyBindings *Bindings = bindingsAround(Closure, Context);
  const LambdaExpr *Lambda = lambdaOfClosure(Closure, Context);
  if (!Bindings || !Lambda || !Bindings->Copied.contains(Closure) ||
      llvm::none_of(Lambda->captures(), [&](const LambdaCapture &Capture) {
        return Capture.capturesVariable() &&
               Capture.getCapturedVar() == Variable &&
               Capture.getCaptureKind() == LCK_ByCopy;
      }))
    return false;
  const auto Assigned = Bindings->Assigned.find(Variable);
  return Assigned != Bindings->Assigned.end() &&
         llvm::any_of(Assigned->second, [&](const CAssigned &Each) {
           return Each.Within == Lambda;
         });
}

bool keepsCapturedValues(const CXXRecordDecl *Closure, ASTContext &Context) {
  if (holdsItsReferences(Closure, Context))
    return false;
  const CXXMethodDecl *Operator = Closure->getLambdaCallOperator();
  if (Operator && (Operator->isConst() || Operator->isStatic()))
    return true;
  const CBodyBindings *Bindings = bindingsAround(Closure, Context);
  if (!Bindings)
    return false;
  const LambdaExpr *Lambda = lambdaOfClosure(Closure, Context);
  return Lambda &&
         llvm::all_of(Lambda->captures(), [&](const LambdaCapture &Capture) {
           const auto *Variable =
               Capture.capturesVariable()
                   ? dyn_cast<VarDecl>(Capture.getCapturedVar())
                   : nullptr;
           return !Variable || Variable->getType()->isScalarType() ||
                  !changedInCopies(Closure, Variable, Context);
         });
}

bool holdsItsReferences(const CXXRecordDecl *Closure, ASTContext &Context) {
  const auto *Maker =
      dyn_cast_or_null<CXXMethodDecl>(Closure->getDeclContext());
  if (!Maker || !Maker->getParent()->isLambda() ||
      !splicedWhereCalled(Closure, Context))
    return false;
  // (A lambda in a type is the body its closures are called in.)
  if (functionAround(Closure) == Maker)
    return false;
  // (Within a closure that is itself written in the maker's body, however deep,
  // the maker's run is still going on.)
  auto InMaker = [&](const LambdaExpr *Within) {
    for (const Decl *Each = Within ? cast<Decl>(Within->getLambdaClass())
                                   : nullptr;
         Each;) {
      if (const auto *Class = dyn_cast<CXXRecordDecl>(Each);
          Class && Class == Maker->getParent())
        return true;
      Each = dyn_cast_or_null<Decl>(Each->getDeclContext());
    }
    return false;
  };
  return llvm::any_of(
      closureCalls(Closure, Context),
      [&](const CClosureCall &Call) { return !InMaker(Call.Within); });
}

static const CBodyBindings *bindingsOfVariable(const VarDecl *Variable,
                                               ASTContext &Context);

llvm::SmallVector<const CClosureCall *, 1>
closuresGivenTo(const CallExpr *Call, ASTContext &Context) {
  llvm::SmallVector<const CClosureCall *, 1> Given;
  llvm::SmallPtrSet<const Stmt *, 4> Unused;
  if (const auto *Called = dyn_cast<CXXOperatorCallExpr>(Call);
      Called && Called->getOperator() == OO_Call)
    if (const VarDecl *Held =
            variableNamed(Called->getArg(0)->IgnoreParenImpCasts()))
      if (const CBodyBindings *Bindings = bindingsOfVariable(Held, Context))
        if (const CXXRecordDecl *Closure = Bindings->ErasedAt.lookup(Call))
          for (const CClosureCall &Each : Bindings->Calls.find(Closure)->second)
            if (Each.Site == Call) {
              Given.push_back(&Each);
              return Given;
            }
  for (unsigned k = 0; k < Call->getNumArgs(); ++k) {
    const Expr *Object = closureGiven(Call->getArg(k), Unused);
    if (!Object)
      continue;
    for (const CClosureCall &Each :
         closureCalls(Object->getType()->getAsCXXRecordDecl(), Context))
      if (Each.Site == Call && Each.iGiven == static_cast<int>(k)) {
        Given.push_back(&Each);
        break;
      }
  }
  return Given;
}

const Expr *argumentOf(const CClosureCall &Call, const ParmVarDecl *Parameter) {
  const auto *Operator =
      dyn_cast_or_null<CXXMethodDecl>(Parameter->getDeclContext());
  if (!Operator || !Call.bArgumentsTold)
    return nullptr;
  unsigned Index = Parameter->getFunctionScopeIndex();
  if (Operator->isExplicitObjectMemberFunction()) {
    if (Index == 0)
      return nullptr;
    --Index;
  }
  // (Of a generic closure, a call of another instantiation gives another
  // parameter.)
  if (const auto *Called =
          dyn_cast_or_null<CXXMethodDecl>(Call.Site->getDirectCallee());
      Called && Called->getParent() == Operator->getParent() &&
      Called->getCanonicalDecl() != Operator->getCanonicalDecl())
    return nullptr;
  return Index < Call.Arguments.size() ? Call.Arguments[Index] : nullptr;
}

/// The bindings of the body \p Variable is declared in, or null.
static const CBodyBindings *bindingsOfVariable(const VarDecl *Variable,
                                               ASTContext &Context) {
  const DeclContext *Around = Variable->getParentFunctionOrMethod();
  const BlockDecl *OutermostBlock = nullptr;
  while (const auto *Block = dyn_cast_or_null<BlockDecl>(Around)) {
    OutermostBlock = Block;
    Around = Block->getDeclContext();
  }
  if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Around);
      Method && Method->getParent()->isLambda()) {
    const Stmt *Body = bodyAround(Method->getParent(), /*bWithin=*/true);
    return Body ? &bindingsOf(Body,
                              functionAround(Method->getParent(),
                                             /*bWithin=*/true),
                              Context)
                : nullptr;
  }
  // (Of a variable of a block that is in no function.)
  if (!isa_and_nonnull<FunctionDecl, ObjCMethodDecl>(Around))
    Around = OutermostBlock;
  const Stmt *Body = Around ? cast<Decl>(Around)->getBody() : nullptr;
  return Body ? &bindingsOf(Body, dyn_cast<FunctionDecl>(Around), Context)
              : nullptr;
}

/// Whether each name of the parameter \p Given reads its value: nothing changes
/// it, by its name or another one, its address, or what it is given to.
static bool onlyItsValueRead(const ParmVarDecl *Given, ASTContext &Context) {
  TraversalKindScope AsIs(Context, TK_AsIs);
  return eachName(Given, Context, [&](const DeclRefExpr *Name) {
    const Expr *At = Name;
    while (true) {
      const auto Above = parentsOf(Context, *At);
      At = Above.size() == 1 ? Above[0].get<Expr>() : nullptr;
      const auto *Cast = dyn_cast_or_null<ImplicitCastExpr>(At);
      if (Cast && Cast->getCastKind() == CK_LValueToRValue)
        return true;
      // (What is returned is named as one that ends, then read.)
      if (!isa_and_nonnull<ParenExpr>(At) &&
          !(Cast && Cast->getCastKind() == CK_NoOp))
        return false;
    }
  });
}

/// Of the assignments in \p Out from \p nFirst on, made through \p Parameter,
/// which \p Variable is lent to: a value that is another parameter of the same
/// closure, which that only reads, is what the calls that lend \p Variable give
/// for that one. As it is written where that isn't told of each such call, or
/// where these are many: then it is much the same.
static void valuesOfCalls(const VarDecl *Variable, const ParmVarDecl *Parameter,
                          const CBodyBindings &Bindings, ASTContext &Context,
                          size_t nFirst,
                          llvm::SmallVectorImpl<CAssigned> &Out) {
  const auto *Operator = dyn_cast<CXXMethodDecl>(Parameter->getDeclContext());
  const auto Calls = Operator ? Bindings.Calls.find(Operator->getParent())
                              : Bindings.Calls.end();
  if (Calls == Bindings.Calls.end())
    return;
  llvm::SmallVector<CAssigned, 4> Made;
  for (const CAssigned &Each : llvm::ArrayRef(Out).drop_front(nFirst)) {
    const auto *Given = dyn_cast_or_null<ParmVarDecl>(
        variableNamed(Each.Value->IgnoreParenImpCasts()));
    llvm::SmallVector<const Expr *, 2> Values;
    bool bTold = Given && Given->getDeclContext() == Operator &&
                 Given->getType()->isPointerType() &&
                 onlyItsValueRead(Given, Context);
    for (const CClosureCall &Call : Calls->second) {
      if (!bTold)
        break;
      const Expr *Lent = argumentOf(Call, Parameter);
      const VarDecl *To = Lent ? variableNamed(Lent) : nullptr;
      if (To && To != Variable)
        continue;
      const Expr *Value = To ? argumentOf(Call, Given) : nullptr;
      bTold = Value != nullptr;
      if (Value)
        Values.push_back(Value);
    }
    if (!bTold || Values.empty() || Values.size() > 4) {
      Made.push_back(Each);
      continue;
    }
    for (const Expr *Value : Values) {
      Made.push_back(Each);
      Made.back().Value = Value;
    }
  }
  Out.truncate(nFirst);
  Out.append(Made.begin(), Made.end());
}

/// The assignments of \p Variable: by its name, and through the reference
/// parameters of the closures it is lent to. False where one of these is lent
/// to itself again.
static bool assignedTo(const VarDecl *Variable, const CBodyBindings &Bindings,
                       llvm::SmallVectorImpl<CAssigned> &Out,
                       llvm::SmallPtrSetImpl<const VarDecl *> &Seen,
                       bool bByCall, ASTContext &Context) {
  if (!Seen.insert(Variable).second)
    return false;
  if (const auto Found = Bindings.Assigned.find(Variable);
      Found != Bindings.Assigned.end())
    Out.append(Found->second.begin(), Found->second.end());
  const auto Found = Bindings.Lent.find(Variable);
  if (Found == Bindings.Lent.end())
    return true;
  bool bOnce = true;
  llvm::SmallPtrSet<const ParmVarDecl *, 4> Lent;
  for (const ParmVarDecl *Parameter : Found->second) {
    if (!Lent.insert(Parameter).second)
      continue;
    const size_t nBefore = Out.size();
    bOnce &= assignedTo(Parameter, Bindings, Out, Seen, bByCall, Context);
    if (bByCall)
      valuesOfCalls(Variable, Parameter, Bindings, Context, nBefore, Out);
  }
  return bOnce;
}

/// All of them, each value as the calls that lend \p Variable give it. (Of a
/// closure that can run itself, as they are written: which run gives what isn't
/// told.)
static void assignedTo(const VarDecl *Variable, const CBodyBindings &Bindings,
                       ASTContext &Context,
                       llvm::SmallVectorImpl<CAssigned> &Out) {
  llvm::SmallPtrSet<const VarDecl *, 4> Seen;
  if (assignedTo(Variable, Bindings, Out, Seen, /*bByCall=*/true, Context))
    return;
  Out.clear();
  Seen.clear();
  assignedTo(Variable, Bindings, Out, Seen, /*bByCall=*/false, Context);
}

/// Whether \p Assigned is written in the body of a closure other than the one
/// \p Owner is the call operator of.
static bool ofAnotherBody(const CAssigned &Assigned, const Decl *Owner) {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Owner);
  // (One lowered where it is called is part of the body that calls it.)
  return Assigned.Within &&
         !(Method &&
           Assigned.Within->getLambdaClass() == Method->getParent()) &&
         !splicedWhereCalled(
             Assigned.Within->getLambdaClass(),
             Assigned.Within->getLambdaClass()->getASTContext());
}

/// Whether \p Lambda captures \p Variable by copy.
static bool capturesCopyOf(const LambdaExpr *Lambda, const VarDecl *Variable) {
  return llvm::any_of(Lambda->captures(), [&](const LambdaCapture &Each) {
    return Each.capturesVariable() && Each.getCapturedVar() == Variable &&
           Each.getCaptureKind() == LCK_ByCopy;
  });
}

/// The closure whose own copy of \p Variable its name is in the body of
/// \p Within: the innermost around that captures it by copy. Null: the variable
/// itself. (Only a `mutable` closure can assign its copy, which is const in any
/// other: every assignment by the name is to one of the two.)
static const LambdaExpr *copyHolder(const LambdaExpr *Within,
                                    const VarDecl *Variable,
                                    ASTContext &Context) {
  while (Within && !capturesCopyOf(Within, Variable)) {
    const DeclContext *Around = Within->getLambdaClass()->getDeclContext();
    while (const auto *Block = dyn_cast_or_null<BlockDecl>(Around))
      Around = Block->getDeclContext();
    const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Around);
    Within = Method && Method->getParent()->isLambda()
                 ? lambdaOfClosure(Method->getParent(), Context)
                 : nullptr;
  }
  return Within;
}

/// Through which blocks of a graph every way to each goes, and where ways meet:
/// what a variable holds changes only where it is assigned and where ways from
/// different assignments meet. From one block put before all, of the number of
/// blocks, which goes on to the first and to one of each part that isn't
/// reached from there: so every block has an answer.
class CWaysOfBlocks {
public:
  explicit CWaysOfBlocks(
      llvm::ArrayRef<llvm::SmallVector<std::pair<unsigned, bool>, 2>> Before,
      llvm::ArrayRef<llvm::SmallVector<unsigned, 2>> After);

  /// The number of each in an order in which a block comes after all that every
  /// way to it goes through, and what is below one (what every way to goes
  /// through it) directly after it; and in which it comes after each block
  /// before it, but by a way back.
  std::vector<unsigned> NumberOf;
  std::vector<unsigned> Blocks;
  /// By that number, that of the last that is below it, or its own.
  std::vector<unsigned> Last;
  /// By that number, the numbers of those where ways that go through it meet
  /// ways that don't.
  std::vector<llvm::SmallVector<unsigned, 2>> Meets;
};

/// Where the statements of one body are evaluated in its IR (FlowLowering.h):
/// the control flow is the engine's, of every construct it lowers.
struct CBodyOrder {
  struct CPosition {
    unsigned Block = 0;
    unsigned Index = 0;
  };
  llvm::DenseMap<const Stmt *, llvm::SmallVector<CPosition, 1>> Of;
  /// Of each block those it is reached from, and whether by an exception.
  std::vector<llvm::SmallVector<std::pair<unsigned, bool>, 2>> Before;
  /// Of each block those it goes on to.
  std::vector<llvm::SmallVector<unsigned, 2>> After;
  /// Of those that an exception leaves, where to.
  llvm::DenseMap<unsigned, llvm::SmallVector<unsigned, 1>> Thrown;
  std::vector<unsigned> Sizes;
  /// Its ways, once asked for.
  mutable std::unique_ptr<const CWaysOfBlocks> Ways;
  const CWaysOfBlocks &ways() const {
    if (!Ways)
      Ways = std::make_unique<CWaysOfBlocks>(Before, After);
    return *Ways;
  }
  /// Of the positions that are in one, the groups of unsequenced operands
  /// (CInstruction::Unsequenced).
  llvm::DenseMap<std::pair<unsigned, unsigned>,
                 llvm::SmallVector<std::pair<unsigned, unsigned>, 2>>
      Unsequenced;
};

namespace {
struct COrdersOfBodies {
  llvm::DenseMap<const Decl *, std::unique_ptr<CBodyOrder>> Of;
};
} // namespace

CWaysOfBlocks::CWaysOfBlocks(
    llvm::ArrayRef<llvm::SmallVector<std::pair<unsigned, bool>, 2>> Before,
    llvm::ArrayRef<llvm::SmallVector<unsigned, 2>> After) {
  const unsigned nBlocks = After.size();
  const unsigned None = ~0u;
  // Each after all that it goes on to, turned round.
  std::vector<unsigned> InOrder;
  std::vector<unsigned> Starts;
  llvm::BitVector Seen(nBlocks);
  llvm::SmallVector<std::pair<unsigned, unsigned>, 32> Path;
  for (unsigned Start = 0; Start < nBlocks; ++Start) {
    if (Seen.test(Start))
      continue;
    Seen.set(Start);
    Starts.push_back(Start);
    Path.push_back({Start, 0});
    while (!Path.empty()) {
      auto &[Block, iNext] = Path.back();
      if (iNext == After[Block].size()) {
        InOrder.push_back(Block);
        Path.pop_back();
        continue;
      }
      const unsigned Next = After[Block][iNext++];
      if (!Seen.test(Next)) {
        Seen.set(Next);
        Path.push_back({Next, 0});
      }
    }
  }
  InOrder.push_back(nBlocks);
  std::reverse(InOrder.begin(), InOrder.end());
  std::vector<unsigned> Place(nBlocks + 1);
  for (unsigned i = 0; i < InOrder.size(); ++i)
    Place[InOrder[i]] = i;
  llvm::BitVector IsStart(nBlocks + 1);
  for (const unsigned Start : Starts)
    IsStart.set(Start);

  // The last block that all ways to each go through (Cooper, Harvey, Kennedy).
  std::vector<unsigned> Above(nBlocks + 1, None);
  Above[nBlocks] = nBlocks;
  auto Common = [&](unsigned A, unsigned B) {
    while (A != B) {
      while (Place[A] > Place[B])
        A = Above[A];
      while (Place[B] > Place[A])
        B = Above[B];
    }
    return A;
  };
  for (bool bMore = true; bMore;) {
    bMore = false;
    for (const unsigned Block : llvm::drop_begin(InOrder)) {
      unsigned Now = IsStart.test(Block) ? nBlocks : None;
      for (const auto &[Predecessor, bException] : Before[Block])
        if (Above[Predecessor] != None)
          Now = Now == None ? Predecessor : Common(Now, Predecessor);
      if (Above[Block] != Now) {
        Above[Block] = Now;
        bMore = true;
      }
    }
  }

  // (Those below each in the order found, so that all below one that leads to
  // another comes before that.)
  std::vector<llvm::SmallVector<unsigned, 2>> Below(nBlocks + 1);
  for (const unsigned Block : llvm::drop_begin(InOrder))
    Below[Above[Block]].push_back(Block);
  NumberOf.resize(nBlocks + 1);
  Blocks.resize(nBlocks + 1);
  Last.resize(nBlocks + 1);
  unsigned nNumbers = 0;
  Path.push_back({nBlocks, 0});
  NumberOf[nBlocks] = nNumbers++;
  while (!Path.empty()) {
    auto &[Block, iNext] = Path.back();
    if (iNext == Below[Block].size()) {
      Last[NumberOf[Block]] = nNumbers - 1;
      Path.pop_back();
      continue;
    }
    const unsigned Next = Below[Block][iNext++];
    NumberOf[Next] = nNumbers++;
    Path.push_back({Next, 0});
  }
  for (unsigned Block = 0; Block <= nBlocks; ++Block)
    Blocks[NumberOf[Block]] = Block;

  // (Up from each block before one where ways meet; one that has it already has
  // given it to all above it.)
  Meets.resize(nBlocks + 1);
  for (const unsigned Block : llvm::drop_begin(InOrder)) {
    if (Before[Block].size() + IsStart.test(Block) < 2)
      continue;
    const unsigned Number = NumberOf[Block];
    for (const auto &[Predecessor, bException] : Before[Block])
      for (unsigned At = Predecessor; At != Above[Block]; At = Above[At]) {
        auto &Of = Meets[NumberOf[At]];
        if (!Of.empty() && Of.back() == Number)
          break;
        Of.push_back(Number);
      }
  }
}

/// The body that is being solved, and how it was asked (CBodySolved).
static thread_local const CFunctionIR *s_pSolved = nullptr;
static thread_local EClosuresAsked s_SolvedAsked = EClosuresAsked::Lowered;

CBodySolved::CBodySolved(const CFunctionIR &IR)
    : Before(s_pSolved), BeforeAsked(s_SolvedAsked) {
  s_pSolved = &IR;
  s_SolvedAsked = closuresAsked();
}
CBodySolved::~CBodySolved() {
  s_pSolved = Before;
  s_SolvedAsked = BeforeAsked;
}

/// The closure whose call operator \p Owner is, or that the block \p Owner is
/// written in; null when there is none.
static const CXXRecordDecl *closureOf(const Decl *Owner) {
  while (const auto *Block = dyn_cast_or_null<BlockDecl>(Owner))
    Owner = cast<Decl>(Block->getDeclContext());
  const auto *Function = dyn_cast_or_null<FunctionDecl>(Owner);
  return isLambdaFunction(Function) ? cast<CXXMethodDecl>(Function)->getParent()
                                    : nullptr;
}

/// The order of the body of \p Owner, a function, an Objective-C method or a
/// block, or null when it isn't lowered.
static const CBodyOrder *orderOf(const Decl *Owner, ASTContext &Context) {
  const auto *Function = dyn_cast_or_null<FunctionDecl>(Owner);
  if (!Owner || (Function ? !Function->doesThisDeclarationHaveABody()
                          : !Owner->getBody()))
    return nullptr;
  auto &All = bodyCache<COrdersOfBodies>(Context).Of;
  if (const auto Found = All.find(Owner); Found != All.end())
    return Found->second.get();
  CRoot Root;
  Root.Function = Function;
  if (const auto *Method = dyn_cast<ObjCMethodDecl>(Owner)) {
    Root.Kind = ERootKind::ObjCMethod;
    Root.Method = Method;
  } else if (const auto *Block = dyn_cast<BlockDecl>(Owner)) {
    Root.Kind = ERootKind::Block;
    Root.Block = writtenBlock(Block, Context);
    if (!Root.Block)
      return nullptr;
  } else if (isLambdaFunction(Function)) {
    Root.Lambda =
        lambdaOfClosure(cast<CXXMethodDecl>(Function)->getParent(), Context);
    if (Root.Lambda)
      Root.Kind = ERootKind::Lambda;
  }
  CLoweringStats Unused;
  // (Asked while the body is solved, in the way it is solved: of its own IR.)
  const bool bSolved = s_pSolved && s_pSolved->Owner == Owner &&
                       s_SolvedAsked == closuresAsked();
  const std::unique_ptr<CFunctionIR> Lowered =
      bSolved ? nullptr : lowerRoot(Root, Context, Unused);
  const CFunctionIR *IR = bSolved ? s_pSolved : Lowered.get();
  std::unique_ptr<CBodyOrder> Order;
  if (IR) {
    Order = std::make_unique<CBodyOrder>();
    Order->Before.resize(IR->Blocks.size());
    Order->After.resize(IR->Blocks.size());
    for (unsigned Block = 0; Block < IR->Blocks.size(); ++Block) {
      const CBlock &Made = IR->Blocks[Block];
      Order->Sizes.push_back(Made.Instructions.size());
      for (const CEdge &Edge : Made.Successors)
        if (Edge.Block < IR->Blocks.size()) {
          Order->Before[Edge.Block].push_back(
              {Block, Edge.Kind == EEdge::Exception});
          Order->After[Block].push_back(Edge.Block);
          if (Edge.Kind == EEdge::Exception)
            Order->Thrown[Block].push_back(Edge.Block);
        }
      // (Where something ends is no evaluation of the expression it ends at.)
      for (unsigned Index = 0; Index < Made.Instructions.size(); ++Index)
        if (const CInstruction &Each = Made.Instructions[Index];
            Each.Source && Each.Op != EOp::Ends && Each.Op != EOp::Unwound &&
            Each.Op != EOp::EndLife) {
          Order->Of[Each.Source].push_back({Block, Index});
          if (!Each.Unsequenced.empty())
            Order->Unsequenced[{Block, Index}].assign(Each.Unsequenced.begin(),
                                                      Each.Unsequenced.end());
        }
    }
  }
  return (bodyCache<COrdersOfBodies>(Context).Of[Owner] = std::move(Order))
      .get();
}

/// The closures \p At is written in the bodies of, innermost first, up to the
/// body of \p Owner. False when the parents can't tell.
static bool closuresAround(const Stmt *At, const Decl *Owner,
                           ASTContext &Context,
                           llvm::SmallVectorImpl<const LambdaExpr *> &Out) {
  TraversalKindScope AsIs(Context, TK_AsIs);
  DynTypedNode Node = DynTypedNode::create(*At);
  const Stmt *Below = nullptr;
  while (true) {
    if (const Stmt *Here = Node.get<Stmt>()) {
      if (Here == Owner->getBody())
        return true;
      // (Out of a closure's body; out of a capture's initializer is still the
      // maker.)
      if (const auto *Lambda = dyn_cast<LambdaExpr>(Here);
          Lambda && Below &&
          !llvm::is_contained(Lambda->capture_inits(), Below))
        Out.push_back(Lambda);
      Below = Here;
    } else if (const auto *Operator = Node.get<CXXMethodDecl>();
               Operator && Operator->getParent()->isLambda()) {
      if (Operator == Owner)
        return true;
      const LambdaExpr *Lambda =
          lambdaOfClosure(Operator->getParent(), Context);
      if (!Lambda)
        return false;
      Out.push_back(Lambda);
      Node = DynTypedNode::create(*static_cast<const Stmt *>(Lambda));
      Below = Lambda;
    }
    const auto Parents = parentsOf(Context, Node);
    // (A closure's body is its lambda expression's and its call operator's.)
    const auto *OfLambda =
        llvm::find_if(Parents, [&](const DynTypedNode &Parent) {
          const auto *Lambda = Parent.get<LambdaExpr>();
          return Lambda && Lambda->getBody() == Below;
        });
    if (OfLambda == Parents.end() && Parents.size() != 1)
      return false;
    Node = OfLambda != Parents.end() ? *OfLambda : Parents[0];
  }
}

/// The calls written in the body of \p Owner itself that run the body of
/// \p Lambda, through the closures that call it. False when they can't all be
/// told, or it runs later than the call.
static bool sitesOf(const LambdaExpr *Lambda, const Decl *Owner,
                    ASTContext &Context,
                    llvm::SmallVectorImpl<const Stmt *> &Out,
                    llvm::SmallPtrSetImpl<const CXXRecordDecl *> &Seen) {
  const CXXRecordDecl *Closure = Lambda->getLambdaClass();
  if (!Seen.insert(Closure).second)
    return true;
  const llvm::ArrayRef<CClosureCall> Calls = closureCalls(Closure, Context);
  if (Calls.empty())
    return false;
  for (const CClosureCall &Call : Calls) {
    if (Call.bLater)
      return false;
    if ((Call.Within ? Call.Within->getLambdaClass() : nullptr) ==
        closureOf(Owner))
      Out.push_back(Call.Site);
    else if (!Call.Within || !sitesOf(Call.Within, Owner, Context, Out, Seen))
      return false;
  }
  return true;
}

/// Where in the body of \p Function itself what is written in the closures
/// \p Around, innermost first, runs: the calls that run the innermost, when each
/// of them runs in place, so that there are no others. False when it can't be
/// told.
static bool runsAt(llvm::ArrayRef<const LambdaExpr *> Around,
                   const FunctionDecl *Function, ASTContext &Context,
                   llvm::SmallVectorImpl<const Stmt *> &Out) {
  llvm::SmallPtrSet<const CXXRecordDecl *, 4> Seen;
  return llvm::all_of(Around,
                      [&](const LambdaExpr *Each) {
                        return closureInPlace(Each->getLambdaClass(), Context);
                      }) &&
         sitesOf(Around.front(), Function, Context, Out, Seen) && !Out.empty();
}

/// Where \p Each, written in the body itself, is evaluated: the closest
/// expression that is an instruction, or the declaration it initializes.
static llvm::ArrayRef<CBodyOrder::CPosition>
positionsOf(const Stmt *Each, const CBodyOrder &Order, ASTContext &Context) {
  while (Each) {
    if (const auto Found = Order.Of.find(Each); Found != Order.Of.end())
      return Found->second;
    if (!isa<Expr, DeclStmt, ReturnStmt, CoreturnStmt>(Each))
      return {};
    const auto Parents = parentsOf(Context, *Each);
    if (Parents.size() != 1)
      return {};
    Each = Parents[0].get<Stmt>();
    if (!Each)
      if (const auto *Variable = Parents[0].get<VarDecl>())
        if (const auto Outer = parentsOf(Context, *Variable);
            Outer.size() == 1)
          Each = Outer[0].get<Stmt>();
  }
  return {};
}

/// From where the change \p Each makes, written in the body itself, can have run:
/// where that is evaluated (positionsOf). A call that is none itself, of a
/// closure whose body is in the IR in its place, has run before what is around
/// it is: from the first of what is written in it. False when it can't be told.
static bool changedFrom(const Stmt *Each, const CBodyOrder &Order,
                        ASTContext &Context,
                        llvm::SmallVectorImpl<CBodyOrder::CPosition> &Out) {
  for (const Stmt *At = Each; At;) {
    if (Order.Of.contains(At))
      break;
    if (isa<CallExpr>(At)) {
      llvm::SmallVector<const Stmt *, 16> Work{At};
      while (!Work.empty()) {
        const Stmt *In = Work.pop_back_val();
        if (!In)
          continue;
        if (const auto Found = Order.Of.find(In); Found != Order.Of.end())
          Out.append(Found->second.begin(), Found->second.end());
        // (A closure's captures, not its body.)
        if (const auto *Lambda = dyn_cast<LambdaExpr>(In))
          Work.append(Lambda->capture_init_begin(), Lambda->capture_init_end());
        else
          for (const Stmt *Child : childrenOnce(In))
            Work.push_back(Child);
      }
      return !Out.empty();
    }
    const auto Parents = parentsOf(Context, *At);
    At = Parents.size() == 1 ? Parents[0].get<Expr>() : nullptr;
  }
  const llvm::ArrayRef<CBodyOrder::CPosition> Positions =
      positionsOf(Each, Order, Context);
  Out.append(Positions.begin(), Positions.end());
  return !Out.empty();
}

/// Calls \p fEach with each compound assignment around \p Each, written in the
/// body itself, and whether it is on its right side.
static void
compoundAround(const Stmt *Each, ASTContext &Context,
               llvm::function_ref<void(const CompoundAssignOperator *, bool)>
                   fEach) {
  while (isa_and_nonnull<Expr>(Each)) {
    const auto Parents = parentsOf(Context, *Each);
    const Stmt *Parent =
        Parents.size() == 1 ? Parents[0].get<Stmt>() : nullptr;
    if (const auto *Assign = dyn_cast_or_null<CompoundAssignOperator>(Parent))
      fEach(Assign, Assign->getRHS() == Each);
    Each = Parent;
  }
}

CChangedBefore::CChangedBefore(const VarDecl *Variable,
                               const FunctionDecl *Function,
                               llvm::ArrayRef<const Stmt *> Changes,
                               ASTContext &Context)
    : Variable(Variable), Function(Function), Context(Context),
      Order(orderOf(Function, Context)) {
  bAnytime = !Order;
  if (bAnytime)
    return;
  TraversalKindScope AsIs(Context, TK_AsIs);
  Reached.resize(Order->Sizes.size());
  llvm::SmallVector<unsigned, 16> Work;
  llvm::DenseSet<const Stmt *> Added;
  for (const Stmt *Each : Changes) {
    llvm::SmallVector<const LambdaExpr *, 4> Around;
    if (!closuresAround(Each, Function, Context, Around)) {
      bAnytime = true;
      return;
    }
    // (In a closure: where that runs; when it isn't told, from where the
    // outermost is made on.)
    llvm::SmallVector<const Stmt *, 4> Places;
    if (Around.empty())
      Places.push_back(Each);
    else {
      Closures.insert(Around.back());
      llvm::SmallVector<CBodyOrder::CPosition, 4> Told;
      if (!runsAt(Around, Function, Context, Places) ||
          !llvm::all_of(Places, [&](const Stmt *Place) {
            Told.clear();
            return changedFrom(Place, *Order, Context, Told);
          }))
        Places.assign(1, Around.back());
    }
    for (const Stmt *Place : Places) {
      if (!Added.insert(Place).second)
        continue;
      llvm::SmallVector<CBodyOrder::CPosition, 4> Positions;
      if (!changedFrom(Place, *Order, Context, Positions)) {
        bAnytime = true;
        return;
      }
      for (const CBodyOrder::CPosition &At : Positions) {
        const auto [It, bNew] = First.try_emplace(At.Block, At.Index);
        It->second = std::min(It->second, At.Index);
        if (bNew)
          Work.push_back(At.Block);
        for (const auto &[Group, Operand] : Order->Unsequenced.lookup({At.Block, At.Index}))
          if (auto &Operands = Groups[Group];
              !llvm::is_contained(Operands, Operand))
            Operands.push_back(Operand);
      }
      // (R199: the lowering still runs a compound assignment's left side first
      // where a side has a closure or a conditional. This goes when it doesn't.)
      compoundAround(Place, Context,
                     [&](const CompoundAssignOperator *Assign, bool bRight) {
                       if (bRight)
                         RightOf.insert(Assign);
                     });
    }
  }
  while (!Work.empty())
    for (const unsigned Next : Order->After[Work.pop_back_val()])
      if (!Reached.test(Next)) {
        Reached.set(Next);
        Work.push_back(Next);
      }
}

bool CChangedBefore::before(const Stmt *Use) const {
  llvm::SmallVector<const LambdaExpr *, 4> Around;
  if (bAnytime || !Use || !closuresAround(Use, Function, Context, Around))
    return true;
  llvm::SmallVector<const Stmt *, 4> Uses;
  if (Around.empty()) {
    // (A closure that changes its own copy: before its next run.)
    if (const auto *Lambda = dyn_cast<LambdaExpr>(Use);
        Lambda && Closures.contains(Lambda))
      return true;
    Uses.push_back(Use);
  } else {
    const LambdaExpr *Outermost = Around.back();
    if (Closures.contains(Outermost))
      return true;
    const auto *Captured =
        llvm::find_if(Outermost->captures(), [&](const LambdaCapture &Each) {
          return Each.capturesVariable() && Each.getCapturedVar() == Variable;
        });
    if (Captured == Outermost->capture_end())
      return true;
    if (Captured->getCaptureKind() == LCK_ByCopy)
      Uses.push_back(Outermost);
    // (Also where the outermost runs: one in it that has a copy took it there.)
    else if (!runsAt(Around, Function, Context, Uses) ||
             !runsAt(Outermost, Function, Context, Uses))
      return true;
  }
  TraversalKindScope AsIs(Context, TK_AsIs);
  return llvm::any_of(Uses, [&](const Stmt *Each) {
    const llvm::ArrayRef<CBodyOrder::CPosition> Positions =
        positionsOf(Each, *Order, Context);
    if (Positions.empty())
      return true;
    for (const CBodyOrder::CPosition &At : Positions) {
      if (Reached.test(At.Block))
        return true;
      if (const auto Found = First.find(At.Block);
          Found != First.end() && Found->second < At.Index)
        return true;
      for (const auto &[Group, Operand] : Order->Unsequenced.lookup({At.Block, At.Index}))
        if (const auto Found = Groups.find(Group);
            Found != Groups.end() &&
            llvm::any_of(Found->second,
                         [&, Operand = Operand](unsigned Other) {
                           return Other != Operand;
                         }))
          return true;
    }
    bool bRightFirst = false;
    compoundAround(Each, Context,
                   [&](const CompoundAssignOperator *Assign, bool bRight) {
                     bRightFirst |= !bRight && RightOf.contains(Assign);
                   });
    return bRightFirst;
  });
}

namespace {
/// Each list of values once: most reads of a variable give one of a few.
struct CHeldLists {
  llvm::DenseMap<size_t, llvm::SmallVector<std::unique_ptr<const Expr *[]>, 1>>
      Of;
  llvm::DenseMap<const void *, size_t> SizeOf;
};
} // namespace

static llvm::ArrayRef<const Expr *>
listOnce(llvm::ArrayRef<const Expr *> Values, const ASTContext &Context) {
  if (Values.empty())
    return {};
  CHeldLists &Lists = astCache<CHeldLists>(Context);
  auto &Same = Lists.Of[llvm::hash_combine_range(Values)];
  for (const auto &Each : Same)
    if (const llvm::ArrayRef<const Expr *> List(
            Each.get(), Lists.SizeOf.lookup(Each.get()));
        List == Values)
      return List;
  auto Made = std::make_unique<const Expr *[]>(Values.size());
  llvm::copy(Values, Made.get());
  Lists.SizeOf[Made.get()] = Values.size();
  Same.push_back(std::move(Made));
  return {Same.back().get(), Values.size()};
}

namespace {
/// What each assignment of a variable does in the order of its function's body:
/// one of the body itself replaces what was held; a closure's is made where the
/// closure runs, or isn't.
struct CHeldEvents {
  struct CEvent {
    CBodyOrder::CPosition At;
    unsigned iAssigned = 0;
    bool bReplaces = false;
  };
  /// By the number of the block (CWaysOfBlocks::NumberOf), and the place in it.
  llvm::SmallVector<CEvent, 8> Events;
  /// Those whose place can't be told, which reach every read.
  llvm::SmallVector<uint64_t, 2> Untold;
  /// By the calls that run them.
  llvm::DenseMap<const Stmt *, llvm::SmallVector<unsigned, 1>> MadeBy;
  /// Those to a closure's own copy (copyHolder), which are no events of the
  /// variable, by that closure.
  llvm::DenseMap<const LambdaExpr *, llvm::SmallVector<unsigned, 2>> ToCopyOf;
  /// Whether a closure that one of them is in is lowered where it runs.
  bool bInLowered = false;

  /// A block that something of the variable is decided in: where it is
  /// assigned, where ways from different assignments meet, the first of the
  /// function, and the one before all.
  struct CDecided {
    unsigned Number = 0;
    /// The one of these that every way to it goes through last, by its index.
    unsigned Above = 0;
    /// Its events.
    unsigned iFirst = 0;
    unsigned iEnd = 0;
    bool bMeets = false;
    bool bReplaced = false;
  };
  /// By the number.
  std::vector<CDecided> Decided;
  /// What reaches the entry of each and what leaves it, nWords words for each:
  /// a bit for each assignment, and one for what the variable was made with.
  std::vector<uint64_t> Entering;
  std::vector<uint64_t> Leaving;
  unsigned nWords = 0;

  /// Bits, as in Entering.
  using CReaching = llvm::SmallVector<uint64_t, 2>;
  static void set(CReaching &Of, unsigned i) {
    Of[i / 64] |= uint64_t(1) << (i % 64);
  }
  /// The list of the values of what reaches a read (listOnce), of each that was
  /// asked for: most reads have one of a few, however long it is.
  mutable llvm::DenseMap<
      size_t,
      llvm::SmallVector<std::pair<CReaching, llvm::ArrayRef<const Expr *>>, 1>>
      Lists;

  /// Gives \p Reach what reaches from the end of the events \p In, of one
  /// block, back to what replaces it there; false when nothing does.
  static bool backThrough(llvm::ArrayRef<CEvent> In,
                          llvm::function_ref<void(unsigned)> Reach);
  /// The last of Decided that every way to the block of \p Number goes through,
  /// or that.
  unsigned decidedBefore(unsigned Number, const CWaysOfBlocks &Ways) const;
  llvm::ArrayRef<CEvent> events(const CDecided &Of) const {
    return llvm::ArrayRef<CEvent>(Events).slice(Of.iFirst, Of.iEnd - Of.iFirst);
  }
  void solve(unsigned nAssigned, const CBodyOrder &Order);
  /// Adds to \p Reaches what reaches \p At.
  void reaching(const CBodyOrder::CPosition &At, const CBodyOrder &Order,
                CReaching &Reaches) const;
};

/// The assignments of a variable (assignedTo), the first nNamed of them by its
/// own name.
struct CAssignments {
  llvm::SmallVector<CAssigned, 4> Of;
  unsigned nNamed = 0;
};

struct CAssignmentsOfVariables {
  llvm::DenseMap<const VarDecl *, std::unique_ptr<const CAssignments>> Of;
};

struct CEventsOfVariables {
  llvm::DenseMap<const VarDecl *, std::unique_ptr<const CHeldEvents>> Of;
};
} // namespace

/// Where \p Each is evaluated in \p Order: itself, or what it is converted by; of
/// nothing else around it (positionsOf).
static llvm::ArrayRef<CBodyOrder::CPosition>
convertedAt(const Stmt *Each, const CBodyOrder &Order, ASTContext &Context) {
  TraversalKindScope AsIs(Context, TK_AsIs);
  while (Each) {
    if (const auto Found = Order.Of.find(Each); Found != Order.Of.end())
      return Found->second;
    const auto Parents = parentsOf(Context, *Each);
    Each = Parents.size() == 1 ? Parents[0].get<Stmt>() : nullptr;
    if (!isa_and_nonnull<ImplicitCastExpr, ParenExpr>(Each))
      break;
  }
  return {};
}

/// The events of \p Variable, a local of \p Owner with the order \p Order,
/// by its assignments \p Assigned (assignedTo), the first \p nNamed of them by
/// its own name, worked out once for each variable: both are kept for the unit
/// too.
static const CHeldEvents &eventsOf(const VarDecl *Variable,
                                   llvm::ArrayRef<CAssigned> Assigned,
                                   unsigned nNamed, const Decl *Owner,
                                   const CBodyOrder &Order,
                                   ASTContext &Context) {
  const auto &Known = bodyCache<CEventsOfVariables>(Context).Of;
  if (const auto Found = Known.find(Variable); Found != Known.end()) {
    s_bRestsOnLowering |= Found->second->bInLowered;
    return *Found->second;
  }
  auto Made = std::make_unique<CHeldEvents>();
  // (Assigned in a closure that is lowered, where that is: the order of what is
  // around it is the same with and without its body.)
  for (const CAssigned &Each : Assigned)
    if (Each.Within)
      Made->bInLowered |=
          splicedWhereCalled(Each.Within->getLambdaClass(), Context);
  Made->nWords = Assigned.size() / 64 + 1;
  Made->Untold.assign(Made->nWords, 0);
  llvm::SmallDenseMap<const LambdaExpr *, const LambdaExpr *, 4> HolderOf;
  for (unsigned i = 0; i < Assigned.size(); ++i) {
    if (const LambdaExpr *Within = i < nNamed ? Assigned[i].Within : nullptr) {
      const auto [It, bNew] = HolderOf.try_emplace(Within, nullptr);
      if (bNew)
        It->second = copyHolder(Within, Variable, Context);
      if (It->second) {
        Made->ToCopyOf[It->second].push_back(i);
        continue;
      }
    }
    if (const auto Own = Order.Of.find(Assigned[i].At); Own != Order.Of.end()) {
      for (const CBodyOrder::CPosition &Each : Own->second)
        Made->Events.push_back({Each, i, true});
      continue;
    }
    llvm::SmallVector<const Stmt *, 4> Sites;
    llvm::SmallPtrSet<const CXXRecordDecl *, 4> Seen;
    if (!Assigned[i].Within ||
        !sitesOf(Assigned[i].Within, Owner, Context, Sites, Seen)) {
      CHeldEvents::set(Made->Untold, i);
      continue;
    }
    for (const Stmt *Site : Sites) {
      const llvm::ArrayRef<CBodyOrder::CPosition> Positions =
          convertedAt(Site, Order, Context);
      if (Positions.empty())
        CHeldEvents::set(Made->Untold, i);
      Made->MadeBy[Site].push_back(i);
      for (const CBodyOrder::CPosition &Each : Positions)
        Made->Events.push_back({Each, i, false});
    }
  }
  const std::vector<unsigned> &Numbers = Order.ways().NumberOf;
  llvm::sort(Made->Events,
             [&](const CHeldEvents::CEvent &A, const CHeldEvents::CEvent &B) {
               return std::tie(Numbers[A.At.Block], A.At.Index, A.iAssigned) <
                      std::tie(Numbers[B.At.Block], B.At.Index, B.iAssigned);
             });
  Made->solve(Assigned.size(), Order);
  return *(bodyCache<CEventsOfVariables>(Context).Of[Variable] =
               std::move(Made));
}

static const CAssignments &assignmentsOf(const VarDecl *Variable,
                                         const CBodyBindings &Bindings,
                                         ASTContext &Context) {
  auto &Known = astCache<CAssignmentsOfVariables>(Context).Of;
  if (const auto Found = Known.find(Variable); Found != Known.end())
    return *Found->second;
  auto Made = std::make_unique<CAssignments>();
  assignedTo(Variable, Bindings, Context, Made->Of);
  if (const auto Found = Bindings.Assigned.find(Variable);
      Found != Bindings.Assigned.end())
    Made->nNamed = Found->second.size();
  return *(astCache<CAssignmentsOfVariables>(Context).Of[Variable] =
               std::move(Made));
}

bool CHeldEvents::backThrough(llvm::ArrayRef<CEvent> In,
                              llvm::function_ref<void(unsigned)> Reach) {
  std::optional<unsigned> Replaced;
  for (const CEvent &Each : llvm::reverse(In)) {
    // (What one assignment gives by several calls is all at its place.)
    if (Replaced && *Replaced != Each.At.Index)
      break;
    Reach(Each.iAssigned);
    if (Each.bReplaces)
      Replaced = Each.At.Index;
  }
  return Replaced.has_value();
}

unsigned CHeldEvents::decidedBefore(unsigned Number,
                                    const CWaysOfBlocks &Ways) const {
  const auto After = llvm::partition_point(
      Decided, [&](const CDecided &Each) { return Each.Number <= Number; });
  unsigned i = After - Decided.begin() - 1;
  while (Ways.Last[Decided[i].Number] < Number)
    i = Decided[i].Above;
  return i;
}

/// What a variable holds at the entry of a block is what it holds at the end of
/// the last block that all ways there go through and that decides something of
/// it: so only those are solved, forwards, till nothing is added.
void CHeldEvents::solve(unsigned nAssigned, const CBodyOrder &Order) {
  const CWaysOfBlocks &Ways = Order.ways();
  const unsigned nNumbers = Ways.NumberOf.size();
  // Where it is assigned, and where ways meet of which one goes through such a
  // block or through where such ways meet. (Of a block that is left by an
  // exception, thrown anywhere in it, what is held after that isn't what is
  // held at its end.)
  llvm::BitVector Decides(nNumbers);
  llvm::BitVector Meets(nNumbers);
  llvm::SmallVector<unsigned, 16> Work;
  auto Add = [&](unsigned Number, bool bMeets) {
    if (bMeets)
      Meets.set(Number);
    if (Decides.test(Number))
      return;
    Decides.set(Number);
    Work.push_back(Number);
  };
  Decides.set(0);
  Add(Ways.NumberOf[0], true);
  for (unsigned i = 0; i < Events.size(); ++i) {
    const unsigned Block = Events[i].At.Block;
    if (i && Events[i - 1].At.Block == Block)
      continue;
    Add(Ways.NumberOf[Block], false);
    for (const unsigned Next : Order.Thrown.lookup(Block))
      Add(Ways.NumberOf[Next], true);
  }
  while (!Work.empty())
    for (const unsigned Meet : Ways.Meets[Work.pop_back_val()])
      Add(Meet, true);

  Decided.reserve(Decides.count());
  unsigned iEvent = 0;
  for (const unsigned Number : Decides.set_bits()) {
    CDecided Each;
    Each.Number = Number;
    Each.bMeets = Meets.test(Number);
    if (!Decided.empty()) {
      Each.Above = Decided.size() - 1;
      while (Ways.Last[Decided[Each.Above].Number] < Number)
        Each.Above = Decided[Each.Above].Above;
    }
    Each.iFirst = iEvent;
    while (iEvent < Events.size() &&
           Ways.NumberOf[Events[iEvent].At.Block] == Number)
      ++iEvent;
    Each.iEnd = iEvent;
    Decided.push_back(Each);
  }

  Entering.assign(Decided.size() * nWords, 0);
  Leaving.assign(Decided.size() * nWords, 0);
  const auto Set = [&](std::vector<uint64_t> &Of, unsigned iOf, unsigned i) {
    Of[iOf * nWords + i / 64] |= uint64_t(1) << (i % 64);
  };
  // Of each where ways meet, from From[iFrom] on, what decides before each
  // block before it, and whether an exception leaves that very block.
  llvm::SmallVector<std::pair<unsigned, bool>, 16> From;
  llvm::SmallVector<unsigned, 16> FromOf(Decided.size() + 1);
  for (unsigned i = 0; i < Decided.size(); ++i) {
    FromOf[i] = From.size();
    const unsigned Block = Ways.Blocks[Decided[i].Number];
    if (Block == 0)
      Set(Entering, i, nAssigned);
    if (Decided[i].bMeets)
      for (const auto &[Predecessor, bException] : Order.Before[Block]) {
        const unsigned Number = Ways.NumberOf[Predecessor];
        const unsigned iBefore = decidedBefore(Number, Ways);
        const std::pair<unsigned, bool> Each{
            iBefore, bException && Decided[iBefore].Number == Number};
        if (From.size() == FromOf[i] || From.back() != Each)
          From.push_back(Each);
      }
    Decided[i].bReplaced =
        backThrough(events(Decided[i]),
                    [&](unsigned iAssigned) { Set(Leaving, i, iAssigned); });
  }
  FromOf[Decided.size()] = From.size();
  bool bMore = false;
  const auto Join = [&](std::vector<uint64_t> &Into, unsigned iInto,
                        const std::vector<uint64_t> &Of, unsigned iOf) {
    for (unsigned iWord = 0; iWord < nWords; ++iWord) {
      uint64_t &At = Into[iInto * nWords + iWord];
      const uint64_t With = At | Of[iOf * nWords + iWord];
      bMore |= With != At;
      At = With;
    }
  };
  do {
    bMore = false;
    for (unsigned i = 1; i < Decided.size(); ++i) {
      if (!Decided[i].bMeets)
        Join(Entering, i, Leaving, Decided[i].Above);
      for (unsigned iFrom = FromOf[i]; iFrom < FromOf[i + 1]; ++iFrom) {
        const auto &[iBefore, bThrown] = From[iFrom];
        Join(Entering, i, Leaving, iBefore);
        if (!bThrown)
          continue;
        // (Thrown before the first of them, or after any.)
        Join(Entering, i, Entering, iBefore);
        for (const CEvent &Each : events(Decided[iBefore]))
          Set(Entering, i, Each.iAssigned);
      }
      if (!Decided[i].bReplaced)
        Join(Leaving, i, Entering, i);
    }
  } while (bMore);
}

void CHeldEvents::reaching(const CBodyOrder::CPosition &At,
                           const CBodyOrder &Order, CReaching &Reaches) const {
  const CWaysOfBlocks &Ways = Order.ways();
  const unsigned Number = Ways.NumberOf[At.Block];
  const unsigned i = decidedBefore(Number, Ways);
  const bool bHere = Decided[i].Number == Number;
  if (bHere) {
    const llvm::ArrayRef<CEvent> In = events(Decided[i]);
    if (backThrough(In.take_front(
                        llvm::partition_point(In,
                                              [&](const CEvent &Each) {
                                                return Each.At.Index < At.Index;
                                              }) -
                        In.begin()),
                    [&](unsigned iAssigned) { set(Reaches, iAssigned); }))
      return;
  }
  const std::vector<uint64_t> &Held = bHere ? Entering : Leaving;
  for (unsigned iWord = 0; iWord < nWords; ++iWord)
    Reaches[iWord] |= Held[size_t(i) * nWords + iWord];
}

/// Where \p Variable is read for what is read at \p At: there, but for a name
/// in a block that has a copy of it where the outermost such block is made.
static const Stmt *copiedIntoBlockAt(const VarDecl *Variable, const Stmt *At,
                                     ASTContext &Context) {
  if (!At || !Context.getLangOpts().Blocks)
    return At;
  const auto *Body = dyn_cast<Decl>(Variable->getDeclContext());
  const Stmt *Read = At;
  TraversalKindScope AsIs(Context, TK_AsIs);
  DynTypedNode Node = DynTypedNode::create(*At);
  for (int Depth = 0; Depth < 1024; ++Depth) {
    if (const auto *Block = Node.get<BlockExpr>())
      if (blockHasCopy(Block->getBlockDecl(), Variable))
        Read = Block;
    const auto Parents = parentsOf(Context, Node);
    if (Parents.empty() || Parents[0].get<Decl>() == Body)
      break;
    Node = Parents[0];
  }
  return Read;
}

static llvm::ArrayRef<const Expr *> searchHeldValues(const VarDecl *Variable,
                                                     const Stmt *At,
                                                     ASTContext &Context,
                                                     const Decl *NotOf) {
  llvm::SmallVector<const Expr *, 4> Out;
  const Decl *Owner = isa_and_nonnull<FunctionDecl, ObjCMethodDecl, BlockDecl>(
                          Variable->getDeclContext())
                          ? cast<Decl>(Variable->getDeclContext())
                          : nullptr;
  const auto *Function = dyn_cast_or_null<FunctionDecl>(Owner);
  if (isa<ParmVarDecl>(Variable) && Function && !NotOf &&
      isLambdaFunction(Function))
    for (const CClosureCall &Call :
         closureCalls(cast<CXXMethodDecl>(Function)->getParent(), Context))
      if (const Expr *Given = argumentOf(Call, cast<ParmVarDecl>(Variable)))
        Out.push_back(Given);
  const Expr *Init =
      isa<ParmVarDecl>(Variable) || NotOf ? nullptr : Variable->getInit();
  const CBodyBindings *Bindings = Variable->getType()->isReferenceType()
                                      ? nullptr
                                      : bindingsOfVariable(Variable, Context);
  const CAssignments *Assignments =
      Bindings ? &assignmentsOf(Variable, *Bindings, Context) : nullptr;
  const llvm::ArrayRef<CAssigned> Assigned =
      Assignments ? llvm::ArrayRef<CAssigned>(Assignments->Of)
                  : llvm::ArrayRef<CAssigned>();
  // (The first of them by the variable's own name.)
  const unsigned nNamed = Assignments ? Assignments->nNamed : 0;
  auto Every = [&] {
    if (Init)
      Out.push_back(Init);
    for (const CAssigned &Each : Assigned)
      if (!NotOf || ofAnotherBody(Each, NotOf))
        Out.push_back(Each.Value);
    return listOnce(Out, Context);
  };
  // (An init capture keeps what an earlier call of the closure left in it.)
  if (Assigned.empty() || !At || !Owner || Variable->isInitCapture())
    return Every();
  const CBodyOrder *Order = orderOf(Owner, Context);
  if (!Order)
    return Every();
  At = copiedIntoBlockAt(Variable, At, Context);

  // Where the variable is read, in the function's own body: \p At, or for one
  // in a closure where the closure runs; where a closure around takes a copy of
  // it, that is what is read.
  llvm::SmallVector<const LambdaExpr *, 4> Around;
  if (!closuresAround(At, Owner, Context, Around))
    return Every();
  auto Captures = [&](const LambdaExpr *Lambda, bool bCopy) {
    return llvm::any_of(Lambda->captures(), [&](const LambdaCapture &Each) {
      return Each.capturesVariable() && Each.getCapturedVar() == Variable &&
             (Each.getCaptureKind() == LCK_ByCopy) == bCopy;
    });
  };
  // (Read in a closure that is lowered, where that is, as in eventsOf.)
  for (const LambdaExpr *Each : Around)
    splicedWhereCalled(Each->getLambdaClass(), Context);
  const CHeldEvents &Events =
      eventsOf(Variable, Assigned, nNamed, Owner, *Order, Context);
  if (const auto *Lambda = dyn_cast<LambdaExpr>(At);
      Lambda && !Captures(Lambda, /*bCopy=*/true))
    Around.insert(Around.begin(), Lambda);
  // (And with it all that is assigned to the copies it is read from, in any run:
  // a closure that can be changed keeps its copy.)
  llvm::SmallVector<const LambdaExpr *, 2> Copies;
  for (unsigned i = Around.size(); i-- > 0;)
    if (Captures(Around[i], /*bCopy=*/true)) {
      for (unsigned k = 0; k <= i; ++k) {
        const CXXMethodDecl *Operator =
            Around[k]->getLambdaClass()->getLambdaCallOperator();
        if (Captures(Around[k], /*bCopy=*/true) &&
            !(Operator && (Operator->isConst() || Operator->isStatic())))
          Copies.push_back(Around[k]);
      }
      At = Around[i];
      Around.erase(Around.begin(), Around.begin() + i + 1);
      break;
    }
  llvm::SmallVector<const Stmt *, 4> Reads;
  if (Around.empty())
    Reads.push_back(At);
  else {
    llvm::SmallPtrSet<const CXXRecordDecl *, 4> Seen;
    if (!sitesOf(Around.front(), Owner, Context, Reads, Seen))
      return Every();
  }
  llvm::SmallVector<CBodyOrder::CPosition, 4> From;
  for (const Stmt *Each : Reads) {
    const llvm::ArrayRef<CBodyOrder::CPosition> Positions =
        convertedAt(Each, *Order, Context);
    if (Positions.empty())
      return Every();
    From.append(Positions.begin(), Positions.end());
  }

  CHeldEvents::CReaching Reaches = Events.Untold;
  // (Through a parameter it is lent to it isn't told which copy: by all.)
  for (const LambdaExpr *Each : Copies) {
    if (const auto Found = Events.ToCopyOf.find(Each);
        Found != Events.ToCopyOf.end())
      for (const unsigned iAssigned : Found->second)
        CHeldEvents::set(Reaches, iAssigned);
    for (unsigned i = nNamed; i < Assigned.size(); ++i)
      CHeldEvents::set(Reaches, i);
  }
  // (Made and read in what one call runs: in either order.)
  for (const Stmt *Each : Reads)
    if (const auto Found = Events.MadeBy.find(Each);
        Found != Events.MadeBy.end())
      for (const unsigned iAssigned : Found->second)
        CHeldEvents::set(Reaches, iAssigned);
  for (const CBodyOrder::CPosition &Each : From)
    Events.reaching(Each, *Order, Reaches);
  auto *Lists =
      NotOf ? nullptr : &Events.Lists[llvm::hash_combine_range(Reaches)];
  if (Lists)
    for (const auto &[Of, List] : *Lists)
      if (Of == Reaches)
        return List;
  if (Init &&
      (Reaches[Assigned.size() / 64] >> (Assigned.size() % 64) & 1) != 0)
    Out.push_back(Init);
  for (unsigned iWord = 0; iWord < Reaches.size(); ++iWord)
    for (uint64_t Bits = Reaches[iWord]; Bits; Bits &= Bits - 1) {
      const unsigned i = iWord * 64 + llvm::countr_zero(Bits);
      if (i < Assigned.size() && (!NotOf || ofAnotherBody(Assigned[i], NotOf)))
        Out.push_back(Assigned[i].Value);
    }
  const llvm::ArrayRef<const Expr *> List = listOnce(Out, Context);
  if (Lists)
    Lists->push_back({Reaches, List});
  return List;
}

namespace {
/// What heldValues gave, by the variable, the place and the body left out.
struct CHeldValues {
  struct CAnswer {
    /// Of CHeldLists.
    llvm::ArrayRef<const Expr *> Values;
    bool bRestsOnLowering = false;
  };
  llvm::DenseMap<
      std::pair<const VarDecl *, std::pair<const Stmt *, const Decl *>>,
      std::unique_ptr<CAnswer>>
      Of;
};
} // namespace

llvm::ArrayRef<const Expr *> valuesHeld(const VarDecl *Variable, const Stmt *At,
                                        ASTContext &Context,
                                        const Decl *NotOf) {
  if (!Variable || !Variable->hasLocalStorage())
    return {};
  const CBodyBindings *Bindings = bindingsOfVariable(Variable, Context);
  if (!Bindings)
    return searchHeldValues(Variable, At, Context, NotOf);
  const std::pair<const VarDecl *, std::pair<const Stmt *, const Decl *>> Key{
      Variable, {At, NotOf}};
  const auto &Held = rememberedForBoth<CHeldValues>(
      Key, Context, [&](CHeldValues::CAnswer &Answer) {
        Answer.Values = searchHeldValues(Variable, At, Context, NotOf);
      });
  return Held.Values;
}

void heldValues(const VarDecl *Variable, const Stmt *At, ASTContext &Context,
                llvm::SmallVectorImpl<const Expr *> &Out, const Decl *NotOf) {
  llvm::append_range(Out, valuesHeld(Variable, At, Context, NotOf));
}

void valuesAssignedIn(const VarDecl *Variable, const FunctionDecl *Function,
                      ASTContext &Context,
                      llvm::SmallVectorImpl<const Expr *> &Out) {
  const CBodyBindings *Bindings = bindingsOfVariable(Variable, Context);
  if (!Bindings || !Function->getBody())
    return;
  for (const CAssigned &Each : assignmentsOf(Variable, *Bindings, Context).Of)
    Out.push_back(Each.Value);
}

namespace {
/// Whether each variable asked for is assigned in another body than its own.
struct CAssignedElsewhere {
  struct CAnswer {
    bool bAny = false;
    bool bRestsOnLowering = false;
  };
  llvm::DenseMap<const VarDecl *, std::unique_ptr<CAnswer>> Of;
};
} // namespace

bool assignedInAnotherBody(const VarDecl *Variable, const Decl *Owner,
                           ASTContext &Context) {
  if (!Variable->hasLocalStorage() ||
      dyn_cast<Decl>(Variable->getDeclContext()) != Owner ||
      Variable->getType()->isReferenceType())
    return false;
  const CBodyBindings *Bindings = bindingsOfVariable(Variable, Context);
  if (!Bindings)
    return false;
  // (Once for the variable: the owner is the one it is of.)
  return rememberedForBoth<CAssignedElsewhere>(
             Variable, Context,
             [&](CAssignedElsewhere::CAnswer &Answer) {
               const CAssignments &Assigned =
                   assignmentsOf(Variable, *Bindings, Context);
               // (Not to the copy a closure has of it.)
               for (unsigned i = 0; i < Assigned.Of.size(); ++i)
                 Answer.bAny =
                     Answer.bAny ||
                     (ofAnotherBody(Assigned.Of[i], Owner) &&
                      (i >= Assigned.nNamed ||
                       !copyHolder(Assigned.Of[i].Within, Variable, Context)));
             })
      .bAny;
}

void returnedValues(const FunctionDecl *Function,
                    llvm::SmallVectorImpl<const Expr *> &Out) {
  returnedValues(Function ? Function->getBody() : nullptr, Out);
}

const BlockExpr *blockCalledBy(const CallExpr *Call) {
  return Call ? dyn_cast<BlockExpr>(Call->getCallee()->IgnoreParenImpCasts())
              : nullptr;
}

void returnedValues(const Stmt *Body,
                    llvm::SmallVectorImpl<const Expr *> &Out) {
  llvm::SmallVector<const Stmt *, 32> Work;
  if (Body)
    Work.push_back(Body);
  while (!Work.empty()) {
    const Stmt *Each = Work.pop_back_val();
    if (!Each || isa<LambdaExpr, BlockExpr>(Each))
      continue;
    if (const auto *Return = dyn_cast<ReturnStmt>(Each);
        Return && Return->getRetValue())
      Out.push_back(Return->getRetValue());
    for (const Stmt *Child : childrenOnce(Each))
      Work.push_back(Child);
  }
}

namespace {
struct CGivesOfClosures {
  llvm::DenseMap<const CXXMethodDecl *, EClosureGives> Of;
};

/// A change of a variable by its name: written in the closure \p Within, or by
/// the closure \p Through, whose parameter \p To refers to it.
struct CChange {
  const VarDecl *Variable;
  const LambdaExpr *Within;
  const CXXRecordDecl *Through = nullptr;
  const VarDecl *To = nullptr;
};

/// The variables of a body that are changed in a closure that isn't lowered
/// where it runs: the lowered body around it doesn't tell of that change
/// (R268).
struct CChangedNotLowered {
  llvm::DenseSet<const Decl *> Read;
  /// Each with the closure whose own copy of it is changed (copyHolder), or
  /// null: the variable itself.
  llvm::DenseSet<std::pair<const VarDecl *, const LambdaExpr *>> Of;
};

/// The pointers of the bodies read that are changed by more than their name
/// (CToldValues::everyChangeTold).
struct CPointersChanged {
  llvm::DenseMap<const Decl *, llvm::SmallVector<CChange, 4>> Changes;
  llvm::DenseSet<const Decl *> Read;
  llvm::DenseSet<const VarDecl *> Untold;
  /// Those that are stepped by a number.
  llvm::DenseSet<const VarDecl *> Stepped;
};

/// Whether every value a closure's returns give is one the bindings tell
/// (EClosureGives::Bound): a walk that proves it, and says no to what it
/// doesn't know.
struct CToldValues {
  ASTContext &Context;
  llvm::DenseSet<
      std::pair<llvm::PointerIntPair<const Expr *, 1, bool>, const CallExpr *>>
      Asked = {};
  /// Whether a pointer stepped by a number is told as what it was: else only
  /// one into an array is, as the solve doesn't follow a step off another
  /// object.
  bool bStepsTold = true;
  /// What was asked of a stepped pointer.
  llvm::DenseSet<
      std::pair<llvm::PointerIntPair<const Expr *, 1, bool>, const CallExpr *>>
      AskedStepped = {};

  /// Whether a change made in a closure is told only where the closure is
  /// lowered: asked of what the lowered body around it is to have judged.
  bool bLoweredOnly = false;

  /// Whether nothing in \p Value names a local of a body: what it gives can't
  /// come from one.
  static bool namesNoLocal(const Expr *Value) {
    llvm::SmallVector<const Stmt *, 16> Work{Value};
    llvm::SmallPtrSet<const Stmt *, 16> Seen;
    while (!Work.empty()) {
      const Stmt *Each = Work.pop_back_val();
      if (!Each || !Seen.insert(Each).second)
        continue;
      // (A temporary has no name.)
      if (isa<LambdaExpr, BlockExpr, StmtExpr, OpaqueValueExpr,
              MaterializeTemporaryExpr>(Each))
        return false;
      if (const auto *Name = dyn_cast<DeclRefExpr>(Each)) {
        const auto *Variable = dyn_cast<VarDecl>(Name->getDecl());
        if (isa<BindingDecl>(Name->getDecl()) ||
            (Variable && Variable->hasLocalStorage()))
          return false;
      }
      for (const Stmt *Child : childrenOnce(Each))
        Work.push_back(Child);
    }
    return true;
  }

  /// The object of class type \p Value makes: every pointer, reference and
  /// object it is made of.
  bool object(const Expr *Value) {
    if (!canReferBack(Value->getType(), Context) || namesNoLocal(Value))
      return true;
    Value = withoutKeeping(Value);
    const auto *List = dyn_cast<InitListExpr>(Value);
    const CXXRecordDecl *Class = Value->getType()->getAsCXXRecordDecl();
    if (!List || !Class || Class->isUnion() || Class->getNumBases())
      return false;
    if (const InitListExpr *Semantic = List->getSemanticForm())
      List = Semantic;
    unsigned i = 0;
    for (const FieldDecl *Field : Class->fields()) {
      if (Field->isUnnamedBitField())
        continue;
      if (i >= List->getNumInits())
        return true;
      const Expr *Init = List->getInit(i++);
      const QualType Type = Field->getType();
      if (Type->isReferenceType() || Type->isPointerType()
              ? !value(Init, Type->isReferenceType(), nullptr)
              : !object(Init))
        return false;
    }
    return true;
  }

  /// What the pointer \p Value holds, or with \p bPlace the object it names:
  /// a variable named whole, or a part of one held by value; through the
  /// variables, parameters and calls of closures in place between.
  /// Of a pointer that is stepped after that, \p bStepped.
  bool value(const Expr *Value, bool bPlace, const CClosureCall *Through,
             bool bStepped = false) {
    if (!Value)
      return false;
    if (!(bStepped ? AskedStepped : Asked)
             .insert({{Value, bPlace}, Through ? Through->Site : nullptr})
             .second)
      return true;
    bool bArray = false;
    while (true) {
      Value = withoutKeeping(Value);
      if (namesNoLocal(Value))
        return true;
      if (const auto *Unary = dyn_cast<UnaryOperator>(Value)) {
        if (Unary->getOpcode() == UO_AddrOf) {
          bPlace = true;
          Value = Unary->getSubExpr();
          continue;
        }
        if (Unary->isIncrementDecrementOp()) {
          bStepped |= !bStepsTold;
          Value = Unary->getSubExpr();
          continue;
        }
        if (Unary->getOpcode() != UO_Deref || !bPlace)
          return false;
        bPlace = false;
        Value = Unary->getSubExpr();
        continue;
      }
      if (const Expr *Stepped = steppedPointer(Value); Stepped && !bPlace) {
        bStepped |= !bStepsTold;
        Value = Stepped;
        continue;
      }
      bArray |= Value->getType()->isArrayType();
      if (const auto *Member = dyn_cast<MemberExpr>(Value)) {
        if (!bPlace || !isa<FieldDecl>(Member->getMemberDecl()) ||
            Member->getMemberDecl()->getType()->isReferenceType())
          return false;
        bPlace = !Member->isArrow();
        Value = Member->getBase();
        continue;
      }
      if (const auto *Subscript = dyn_cast<ArraySubscriptExpr>(Value)) {
        const Expr *Array = Subscript->getBase()->IgnoreParenImpCasts();
        if (!bPlace)
          return false;
        bPlace = Array->getType()->isArrayType();
        bStepped |= !bStepsTold && !bPlace;
        Value = Array;
        continue;
      }
      if (const auto *Comma = dyn_cast<BinaryOperator>(Value);
          Comma && Comma->getOpcode() == BO_Comma) {
        Value = Comma->getRHS();
        continue;
      }
      break;
    }
    if (const auto *Either = dyn_cast<AbstractConditionalOperator>(Value))
      return value(Either->getTrueExpr(), bPlace, Through, bStepped) &&
             value(Either->getFalseExpr(), bPlace, Through, bStepped);
    if (const auto *Call = dyn_cast<CallExpr>(Value))
      return call(Call, bStepped);
    const auto *Name = dyn_cast<DeclRefExpr>(Value);
    const auto *Variable = Name ? dyn_cast<VarDecl>(Name->getDecl()) : nullptr;
    if (!Variable)
      return false;
    if (Variable->getType()->isArrayType())
      bPlace = true;
    const bool bReference = Variable->getType()->isReferenceType();
    if (bPlace && !bReference)
      return !bStepped || bArray || Variable->getType()->isArrayType();
    if (!Variable->getType()->isPointerType() && !bReference)
      return !canReferBack(Variable->getType(), Context);
    llvm::SmallVector<const Expr *, 4> Values;
    if (const auto *Parameter = dyn_cast<ParmVarDecl>(Variable)) {
      const auto *Of =
          dyn_cast_or_null<CXXMethodDecl>(Parameter->getDeclContext());
      // (Of a function, what its caller gave: judged by its declaration.)
      if (!Of || !Of->getParent()->isLambda() ||
          !closureInPlace(Of->getParent(), Context))
        return !bStepped;
      if (Through && Through->Site) {
        const Expr *Given = argumentOf(*Through, Parameter);
        return Given && value(Given, bReference && bPlace, nullptr, bStepped);
      }
      for (const CClosureCall &Call : closureCalls(Of->getParent(), Context))
        if (!argumentOf(Call, Parameter))
          return false;
    }
    if (!bReference && !everyChangeTold(Name, Variable))
      return false;
    bStepped |= !bReference && !bStepsTold &&
                bodyCache<CPointersChanged>(Context).Stepped.contains(Variable);
    heldValues(Variable, Value, Context, Values);
    return !Values.empty() && llvm::all_of(Values, [&](const Expr *Each) {
      return value(Each, bReference && bPlace, nullptr, bStepped);
    });
  }

  bool call(const CallExpr *Call, bool bStepped) {
    CClosureCall Inner;
    if (const CXXMethodDecl *Operator = resultOfClosure(Call, Context, Inner))
      return returned(Operator, &Inner, bStepped);
    // (What a function is given and can't give back is no source.)
    const FunctionDecl *Callee = Call->getDirectCallee();
    if (!Callee || isa<CXXOperatorCallExpr>(Call))
      return false;
    if (const auto *Member = dyn_cast<CXXMemberCallExpr>(Call);
        Member && !namesNoLocal(Member->getImplicitObjectArgument()))
      return false;
    for (unsigned k = 0; k < Call->getNumArgs(); ++k) {
      const bool bObject =
          isa<CXXMemberCallExpr>(Call) &&
          cast<CXXMethodDecl>(Callee)->isImplicitObjectMemberFunction();
      const Expr *Given = Call->getArg(k);
      if (namesNoLocal(Given))
        continue;
      if (!givesNothingBack(Callee, k + (bObject ? 1 : 0)))
        return false;
      // (What an object holds isn't the object: it can come back.)
      if (Given->getType()->isRecordType() &&
          canReferBack(Given->getType(), Context) &&
          !declaresResultSources(Callee))
        return false;
    }
    return true;
  }

  /// Whether each use of the pointer \p Variable, which is read at \p Name,
  /// reads it or is a change that heldValues tells: an assignment to its name, a
  /// step, a closure's parameter that refers to it. Another name of it, its
  /// address, or a call that can change it is none.
  bool everyChangeTold(const DeclRefExpr *Name, const VarDecl *Variable) {
    // (The body around the closures: a function's, an Objective-C method's or a
    // block's.)
    const auto *Body =
        dyn_cast_or_null<Decl>(Variable->getParentFunctionOrMethod());
    while (isLambdaFunction(dyn_cast_or_null<FunctionDecl>(Body))) {
      const auto *Around = dyn_cast_or_null<Decl>(
          cast<CXXMethodDecl>(Body)->getParent()->getParentFunctionOrMethod());
      if (!Around)
        break;
      Body = Around;
    }
    // (A block changes the variable it shares when it runs.)
    if (!Body || !Body->getBody() || Variable->hasAttr<BlocksAttr>())
      return false;
    CPointersChanged &Known = bodyCache<CPointersChanged>(Context);
    if (Known.Read.insert(Body).second)
      untoldChanges(Body, Known);
    if (Known.Untold.contains(Variable))
      return false;
    if (!bLoweredOnly)
      return true;
    CChangedNotLowered &NotLowered = astCache<CChangedNotLowered>(Context);
    if (NotLowered.Read.insert(Body).second)
      changedNotLowered(Known.Changes.lookup(Body), NotLowered);
    // (Of the variable itself, and of each copy that it is read through here.)
    llvm::SmallVector<const LambdaExpr *, 4> Around;
    const auto *Own = cast<Decl>(Variable->getDeclContext());
    if (!Own->getBody() || !closuresAround(Name, Own, Context, Around))
      return llvm::none_of(NotLowered.Of, [&](const auto &Each) {
        return Each.first == Variable;
      });
    return !NotLowered.Of.contains({Variable, nullptr}) &&
           llvm::none_of(Around, [&](const LambdaExpr *Each) {
             return NotLowered.Of.contains({Variable, Each});
           });
  }

  /// Whether the body of \p Lambda is lowered where it runs, by what is
  /// decided, whichever way the bodies are asked now; no while it isn't
  /// decided.
  bool lowered(const LambdaExpr *Lambda) {
    if (inlinedOperator(Lambda, Context))
      return true;
    const CXXRecordDecl *Closure = Lambda->getLambdaClass();
    const CBodyBindings *Bindings = bindingsAround(Closure, Context);
    return Bindings && Bindings->bSplicedDecided &&
           Bindings->Spliced.contains(Closure);
  }

  void changedNotLowered(llvm::ArrayRef<CChange> Changes,
                         CChangedNotLowered &Into) {
    llvm::DenseMap<const LambdaExpr *, bool> Known;
    auto Lowered = [&](const LambdaExpr *Lambda) {
      const auto [It, bNew] = Known.try_emplace(Lambda, false);
      return bNew ? It->second = lowered(Lambda) : It->second;
    };
    // (Each closure from the one the change is in out to the body that the
    // variable is of.)
    auto InLowered = [&](const CChange &Change) {
      for (const LambdaExpr *Within = Change.Within; Within;) {
        const CXXRecordDecl *Closure = Within->getLambdaClass();
        const auto *Of =
            dyn_cast<CXXMethodDecl>(Change.Variable->getDeclContext());
        if (Of && Of->getParent() == Closure)
          return true;
        if (!Lowered(Within))
          return false;
        const auto *Around = dyn_cast<CXXMethodDecl>(Closure->getDeclContext());
        Within = Around && Around->getParent()->isLambda()
                     ? lambdaOfClosure(Around->getParent(), Context)
                     : nullptr;
      }
      return true;
    };
    // (A closure's own copy is another variable than the one around.)
    using CChanged = std::pair<const VarDecl *, const LambdaExpr *>;
    llvm::DenseMap<const VarDecl *, llvm::SmallVector<CChanged, 2>> GivenTo;
    llvm::SmallVector<CChanged, 8> Work;
    for (const CChange &Each : Changes) {
      const LambdaExpr *Through =
          Each.Through ? lambdaOfClosure(Each.Through, Context) : nullptr;
      const CChanged Changed{Each.Variable,
                             copyHolder(Each.Within, Each.Variable, Context)};
      if (!InLowered(Each) || (Each.Through && !(Through && Lowered(Through))))
        Work.push_back(Changed);
      if (Each.To)
        GivenTo[Each.To].push_back(Changed);
    }
    while (!Work.empty()) {
      const CChanged Each = Work.pop_back_val();
      if (Into.Of.insert(Each).second)
        llvm::append_range(Work, GivenTo.lookup(Each.first));
    }
  }

  /// Adds the variables that \p Call gives to a changeable reference parameter
  /// of the closure operator \p Method.
  static void givenChangeably(const CallExpr *Call, const CXXMethodDecl *Method,
                              const LambdaExpr *Within,
                              llvm::SmallVectorImpl<CChange> &Changes) {
    const unsigned Offset = isa<CXXOperatorCallExpr>(Call) &&
                                    !Method->isExplicitObjectMemberFunction()
                                ? 1
                                : 0;
    for (const ParmVarDecl *Each : Method->parameters()) {
      const unsigned k = Each->getFunctionScopeIndex() + Offset;
      if (k >= Call->getNumArgs())
        break;
      if (const VarDecl *Given = variableNamed(Call->getArg(k));
          Given && Each->getType()->isReferenceType() &&
          !Each->getType()->getPointeeType().isConstQualified())
        Changes.push_back({Given, Within, Method->getParent(), Each});
    }
  }

  void untoldChanges(const Decl *Body, CPointersChanged &Into) {
    // (Each name, and whether what stands around it only reads or tells it.)
    llvm::SmallPtrSet<const Stmt *, 32> Told;
    llvm::SmallVector<std::pair<const Stmt *, const LambdaExpr *>, 32> Work{
        {Body->getBody(), nullptr}};
    llvm::SmallPtrSet<const Stmt *, 32> Seen;
    llvm::SmallVector<const DeclRefExpr *, 16> Names;
    llvm::SmallVector<CChange, 4> Changes;
    while (!Work.empty()) {
      const auto [Each, Within] = Work.pop_back_val();
      if (!Each || !Seen.insert(Each).second)
        continue;
      pushEvaluated(Each, Within, Work);
      if (const auto *Cast = dyn_cast<CastExpr>(Each);
          Cast && (Cast->getCastKind() == CK_LValueToRValue ||
                   Cast->getCastKind() == CK_ToVoid))
        Told.insert(Cast->getSubExpr()->IgnoreParens());
      else if (const auto *Assign = dyn_cast<BinaryOperator>(Each);
               Assign && Assign->isAssignmentOp()) {
        Told.insert(Assign->getLHS()->IgnoreParens());
        if (const VarDecl *Changed = variableNamed(Assign->getLHS()))
          Changes.push_back({Changed, Within});
        if (const VarDecl *Stepped = variableNamed(Assign->getLHS());
            Stepped && Assign->isCompoundAssignmentOp())
          Into.Stepped.insert(Stepped);
      } else if (const auto *Step = dyn_cast<UnaryOperator>(Each);
                 Step && Step->isIncrementDecrementOp()) {
        Told.insert(Step->getSubExpr()->IgnoreParens());
        if (const VarDecl *Stepped = variableNamed(Step->getSubExpr())) {
          Into.Stepped.insert(Stepped);
          Changes.push_back({Stepped, Within});
        }
      } else if (const auto *Lambda = dyn_cast<LambdaExpr>(Each)) {
        for (const auto &[Capture, Init] :
             llvm::zip(Lambda->captures(), Lambda->capture_inits())) {
          const auto *Captured =
              Capture.capturesVariable()
                  ? dyn_cast<VarDecl>(Capture.getCapturedVar())
                  : nullptr;
          if (Init && !(Captured && Captured->isInitCapture() &&
                        Captured->getType()->isReferenceType()))
            Told.insert(Init->IgnoreParenImpCasts());
        }
      } else if (const auto *Call = dyn_cast<CallExpr>(Each)) {
        CClosureCall Through;
        const auto *Method =
            dyn_cast_or_null<CXXMethodDecl>(Call->getDirectCallee());
        if (Method && Method->getParent()->isLambda() &&
            closureInPlace(Method->getParent(), Context)) {
          for (const Expr *Given : Call->arguments())
            Told.insert(Given->IgnoreParens());
          givenChangeably(Call, Method, Within, Changes);
        }
      }
      if (const auto *Name = dyn_cast<DeclRefExpr>(Each))
        Names.push_back(Name);
    }
    for (const DeclRefExpr *Name : Names)
      if (const auto *Variable = dyn_cast<VarDecl>(Name->getDecl());
          Variable && Variable->getType()->isPointerType() &&
          !Told.contains(Name) && !Name->getType().isConstQualified())
        Into.Untold.insert(Variable);
    Into.Changes[Body] = std::move(Changes);
  }

  bool returned(const CXXMethodDecl *Operator, const CClosureCall *Through,
                bool bStepped = false) {
    const QualType Type = Operator->getReturnType();
    const bool bView = Type->isReferenceType() || Type->isPointerType();
    if (!bView && !canReferBack(Type, Context))
      return true;
    llvm::SmallVector<const Expr *, 2> Returned;
    returnedValues(Operator, Returned);
    return llvm::all_of(Returned, [&](const Expr *Each) {
      return bView ? value(Each, Type->isReferenceType(), Through, bStepped)
                   : object(Each);
    });
  }
};
} // namespace

bool toldByBindings(const Expr *Value, ASTContext &Context) {
  if (!Value || Value->getType().isNull())
    return false;
  CToldValues Told{Context};
  Told.bStepsTold = false;
  Told.bLoweredOnly = true;
  if (Value->isGLValue() && !Value->getType()->isPointerType())
    return Told.value(Value, true, nullptr);
  return Value->getType()->isPointerType() ? Told.value(Value, false, nullptr)
                                           : Told.object(Value);
}

/// Whether \p Name, a name of an object, only reads it or a part of it where it
/// stands: loads a member, calls a const member function, or gives it as const.
static bool onlyReads(const DeclRefExpr *Name, ASTContext &Context) {
  const Expr *Object = Name;
  while (true) {
    if (Object->getType().isConstQualified())
      return true;
    const auto Parents = parentsOf(Context, *Object);
    if (Parents.size() != 1)
      return false;
    const auto *Parent = Parents[0].get<Stmt>();
    if (!Parent)
      return false;
    if (const auto *Lambda = dyn_cast<LambdaExpr>(Parent)) {
      // (A capture; by a reference of its own it is another name.)
      for (const auto &[Capture, Init] :
           llvm::zip(Lambda->captures(), Lambda->capture_inits()))
        if (Init == Object && Capture.capturesVariable())
          if (const auto *Variable =
                  dyn_cast<VarDecl>(Capture.getCapturedVar());
              !Variable || (Variable->isInitCapture() &&
                            Variable->getType()->isReferenceType()))
            return false;
      return true;
    }
    if (const auto *Cast = dyn_cast<ImplicitCastExpr>(Parent);
        Cast && Cast->getCastKind() == CK_LValueToRValue)
      return true;
    if (const auto *Cast = dyn_cast<ExplicitCastExpr>(Parent);
        Cast && Cast->getType()->isVoidType())
      return true;
    if (const auto *Member = dyn_cast<MemberExpr>(Parent)) {
      if (const auto *Method = dyn_cast<CXXMethodDecl>(Member->getMemberDecl()))
        return Method->isConst() || Method->isStatic();
      if (!isa<FieldDecl>(Member->getMemberDecl()) ||
          Member->getMemberDecl()->getType()->isReferenceType())
        return isa<FieldDecl>(Member->getMemberDecl());
    } else if (!isa<ImplicitCastExpr, ParenExpr>(Parent))
      return false;
    Object = cast<Expr>(Parent);
  }
}

/// Whether what \p Variable, an object of a class, holds is what the body it is
/// declared in put there: no closure's body does more than read it, and that
/// body gives no closure another way to it (a reference or its address, an
/// argument of a closure that can change it).
static bool changedInItsBodyOnly(const VarDecl *Variable, ASTContext &Context) {
  const auto *Around =
      dyn_cast_or_null<Decl>(Variable->getParentFunctionOrMethod());
  if (!Around || !Around->getBody())
    return false;
  TraversalKindScope AsIs(Context, TK_AsIs);
  llvm::SmallVector<std::pair<const Stmt *, const LambdaExpr *>, 32> Work{
      {Around->getBody(), nullptr}};
  llvm::SmallPtrSet<const Stmt *, 32> Seen;
  while (!Work.empty()) {
    const auto [Each, Within] = Work.pop_back_val();
    if (!Each || !Seen.insert(Each).second)
      continue;
    pushEvaluated(Each, Within, Work);
    const auto *Name = dyn_cast<DeclRefExpr>(Each);
    if (!Name || Name->getDecl() != Variable || onlyReads(Name, Context))
      continue;
    // (The closure's own member is its own body's: the maker's doesn't see it.)
    if (Within || Variable->isInitCapture())
      return false;
    // A store to it or to a member, or a member function called on it, in the
    // body itself.
    const Expr *Object = Name;
    while (true) {
      const auto Parents = parentsOf(Context, *Object);
      const auto *Parent =
          Parents.size() == 1 ? Parents[0].get<Expr>() : nullptr;
      if (!Parent)
        return false;
      if (const auto *Assign = dyn_cast<BinaryOperator>(Parent);
          Assign && Assign->isAssignmentOp() && Assign->getLHS() == Object)
        break;
      if (const auto *Operator = dyn_cast<CXXOperatorCallExpr>(Parent);
          Operator && Operator->isAssignmentOp() &&
          Operator->getArg(0) == Object)
        break;
      if (const auto *Member = dyn_cast<MemberExpr>(Parent)) {
        if (isa<CXXMethodDecl>(Member->getMemberDecl()))
          break;
      } else if (!isa<ImplicitCastExpr, ParenExpr>(Parent))
        return false;
      Object = Parent;
    }
  }
  return true;
}

/// Whether \p Value reads a member of the class itself of an object a closure
/// \p Operator is of captured (`K.m_p`), which what the object holds tells.
static bool readsCapturedObject(const Expr *Value,
                                const CXXMethodDecl *Operator,
                                ASTContext &Context) {
  const auto *Member = dyn_cast<MemberExpr>(withoutKeeping(Value));
  const auto *Field =
      Member ? dyn_cast<FieldDecl>(Member->getMemberDecl()) : nullptr;
  const auto *Name =
      Field && !Member->isArrow()
          ? dyn_cast<DeclRefExpr>(Member->getBase()->IgnoreParens())
          : nullptr;
  const auto *Variable = Name ? dyn_cast<VarDecl>(Name->getDecl()) : nullptr;
  return Variable && Variable->hasLocalStorage() &&
         (Variable->isInitCapture() ||
          dyn_cast<Decl>(Variable->getDeclContext()) != Operator) &&
         // (A reference is another name, but a function's parameter.)
         (!Variable->getType()->isReferenceType() ||
          (isa<ParmVarDecl>(Variable) &&
           !isLambdaFunction(
               dyn_cast<FunctionDecl>(Variable->getDeclContext())))) &&
         Variable->getType().getNonReferenceType()->getAsCXXRecordDecl() ==
             Field->getParent() &&
         changedInItsBodyOnly(Variable, Context);
}

EClosureGives closureGives(const CXXMethodDecl *Operator, ASTContext &Context) {
  // (Asked again below itself, by one that calls itself: can't be told.)
  if (const auto [Found, bNew] =
          bodyCache<CGivesOfClosures>(Context).Of.try_emplace(
              Operator, EClosureGives::Any);
      !bNew)
    return Found->second;
  EClosureGives Gives = EClosureGives::Any;
  if (CToldValues{Context}.returned(Operator, nullptr)) {
    // (What a temporary holds, one that a reference extends too, has no name
    // that the bindings could tell.)
    const QualType Type = Operator->getReturnType();
    bool bUntold = false;
    if (Type->isReferenceType() || Type->isPointerType()) {
      llvm::SmallVector<const Expr *, 2> Returned;
      returnedValues(Operator, Returned);
      for (const Expr *Each : Returned) {
        llvm::SmallVector<const VarDecl *, 2> Named;
        bool bEach = false;
        designatedVariables(Each, Type->isReferenceType(), Context, Named,
                            &bEach);
        bUntold |= bEach;
      }
    }
    if (!bUntold)
      Gives = EClosureGives::Bound;
  } else {
    llvm::SmallVector<const Expr *, 2> Returned;
    returnedValues(Operator, Returned);
    const auto Holds = [&](const Expr *Each) {
      CClosureCall Inner;
      const auto *Call = dyn_cast<CallExpr>(withoutKeeping(Each));
      const CXXMethodDecl *Called =
          Call ? resultOfClosure(Call, Context, Inner) : nullptr;
      return Called ? closureGives(Called, Context) == EClosureGives::Held
                    : readsCapturedObject(Each, Operator, Context);
    };
    if (llvm::all_of(Returned, Holds))
      Gives = EClosureGives::Held;
  }
  bodyCache<CGivesOfClosures>(Context).Of[Operator] = Gives;
  return Gives;
}

const CXXMethodDecl *resultOfClosure(const CallExpr *Call, ASTContext &Context,
                                     CClosureCall &Through) {
  const FunctionDecl *Callee = Call ? Call->getDirectCallee() : nullptr;
  if (!Callee)
    return nullptr;
  if (const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
      Method && Method->getParent()->isLambda()) {
    if (Method->getOverloadedOperator() != OO_Call ||
        !closureInPlace(Method->getParent(), Context))
      return nullptr;
    const unsigned First = objectArguments(Call, Method);
    if (Call->getNumArgs() < First)
      return nullptr;
    Through = {Call,
               llvm::SmallVector<const Expr *, 4>(Call->getArgs() + First,
                                                  Call->getArgs() +
                                                      Call->getNumArgs()),
               true, nullptr};
    return Method;
  }
  for (unsigned k = 0; k < Call->getNumArgs() && k < Callee->getNumParams();
       ++k) {
    if (!listedInPlaceCallee(Callee, k))
      continue;
    const CXXRecordDecl *Closure = closureClassOf(Call->getArg(k));
    const CXXMethodDecl *Operator =
        Closure ? operatorOf(Closure, Call->getNumArgs() - k - 1) : nullptr;
    if (!givesCallableResult(Callee, k, Operator) ||
        !closureInPlace(Closure, Context))
      continue;
    Through = {Call,
               llvm::SmallVector<const Expr *, 4>(Call->getArgs() + k + 1,
                                                  Call->getArgs() +
                                                      Call->getNumArgs()),
               true, nullptr};
    return Operator;
  }
  return nullptr;
}

const Expr *steppedPointer(const Expr *Value) {
  const auto *Sum = dyn_cast<BinaryOperator>(Value);
  if (!Sum || !Sum->isAdditiveOp() || !Sum->getType()->isPointerType())
    return nullptr;
  return Sum->getLHS()->getType()->isPointerType() ? Sum->getLHS()
                                                   : Sum->getRHS();
}

namespace {
/// What designatedVariables gave: of a value, as a place or as what it holds,
/// in which call.
struct CDesignations {
  /// A value, or a list of them that is kept (valuesHeld), as a place or not,
  /// and the call it is asked through.
  using CKey =
      std::pair<llvm::PointerIntPair<const void *, 1, bool>, const CallExpr *>;
  /// (All of it only grows: what several give together is the union of each,
  /// CDesignationSearch::join.)
  struct CAnswer {
    llvm::SmallSetVector<const VarDecl *, 8> Variables;
    /// Those of them that were found as places, and the pointer parameters that
    /// were found for what they point to.
    llvm::SmallSetVector<const VarDecl *, 8> Places;
    llvm::SmallSetVector<const VarDecl *, 8> PointedTo;
    bool bUntold = false;
    /// Whether what a function gives by declaration of its object or an argument
    /// was gone through.
    bool bPart = false;
    bool bRestsOnLowering = false;
  };
  llvm::DenseMap<CKey, std::shared_ptr<const CAnswer>> Of;
};

/// One question of designatedVariables: through the values it goes on to, each
/// once. Pointers assigned to each other in a circle designate the same
/// variables: they are answered together, where the first of them asked is left
/// (Tarjan's components), so that a web of them is walked once, not for each.
struct CDesignationSearch {
  ASTContext &Context;
  /// Those being asked, and of the innermost the outermost one it leads to.
  llvm::SmallVector<CDesignations::CKey, 8> Stack;
  llvm::DenseMap<CDesignations::CKey, unsigned> Open;
  unsigned nLowest = ~0u;

  explicit CDesignationSearch(ASTContext &Context) : Context(Context) {}
  const CDesignations::CAnswer *known(const CDesignations::CKey &Key) const {
    const auto &Own = bodyCache<CDesignations>(Context).Of;
    if (const auto Found = Own.find(Key); Found != Own.end())
      return Found->second.get();
    if (!closuresAsWritten())
      return nullptr;
    const auto &Lowered =
        bodyCache<CDesignations>(Context, EClosuresAsked::Lowered).Of;
    const auto Found = Lowered.find(Key);
    return Found != Lowered.end() && !Found->second->bRestsOnLowering
               ? Found->second.get()
               : nullptr;
  }
  static void join(const CDesignations::CAnswer &Answer,
                   CDesignations::CAnswer &Into) {
    Into.Variables.insert_range(Answer.Variables);
    Into.Places.insert_range(Answer.Places);
    Into.PointedTo.insert_range(Answer.PointedTo);
    Into.bUntold |= Answer.bUntold;
    Into.bPart |= Answer.bPart;
  }
  /// Adds to \p Into what \p Value designates.
  void follow(const Expr *Value, bool bPlace, CDesignations::CAnswer &Into);

  /// Something that what is looked at designates what it does: a value, or each
  /// of the list \p Values.
  struct CNext {
    const Expr *Value = nullptr;
    llvm::ArrayRef<const Expr *> Values;
    bool bPlace = false;
    const CClosureCall *Through = nullptr;

    CDesignations::CKey key() const {
      const void *What =
          Values.empty() ? static_cast<const void *>(Value) : Values.data();
      return {{What, bPlace}, Through ? Through->Site : nullptr};
    }
  };
  /// Of what is being looked at: in the order they are found in.
  using CFollowed = llvm::SmallVector<CNext, 2>;
  /// The calls they are asked through.
  std::deque<CClosureCall> Calls;

private:
  /// One of Stack that isn't answered yet.
  struct CAsked {
    unsigned Own;
    unsigned nOuter;
    bool bOuter;
    std::shared_ptr<CDesignations::CAnswer> Answer;
    CFollowed Followed;
    unsigned iNext = 0;
    CDesignations::CAnswer *Into;
  };
  llvm::SmallVector<CAsked, 8> Asked;
  void ask(const CNext &Of, CDesignations::CAnswer &Into);
  void answered();
};
} // namespace

/// Adds to \p Into what \p Value designates by itself, and to \p Followed what
/// decides the rest: that comes after it.
static void designatedVariables(const Expr *Value, bool bPlace,
                                ASTContext &Context,
                                const CClosureCall *Through,
                                std::deque<CClosureCall> &Calls,
                                CDesignationSearch::CFollowed &Followed,
                                CDesignations::CAnswer &Into) {
  auto Follow = [&](const Expr *Each, bool bEachPlace,
                    const CClosureCall *EachThrough) {
    if (Each)
      Followed.push_back({Each, {}, bEachPlace, EachThrough});
  };
  auto Add = [&](const VarDecl *Variable) { Into.Variables.insert(Variable); };
  // What it designates isn't told by the names in it.
  auto Untold = [&] { Into.bUntold = true; };
  while (true) {
    Value = withoutKeeping(Value);
    if (const auto *Unary = dyn_cast<UnaryOperator>(Value)) {
      if (Unary->getOpcode() == UO_AddrOf) {
        bPlace = true;
        Value = Unary->getSubExpr();
        continue;
      }
      if (Unary->getOpcode() == UO_Deref) {
        Value = withoutKeeping(Unary->getSubExpr());
        // (A pointer read out of what it points to designates something else,
        // but for `*&p`.)
        if (!bPlace) {
          const auto *Address = dyn_cast<UnaryOperator>(Value);
          if (!Address || Address->getOpcode() != UO_AddrOf)
            return Untold();
          Value = Address->getSubExpr();
          continue;
        }
        bPlace = false;
        continue;
      }
      // (A pointer stepped: into the same object.)
      if (Unary->isIncrementDecrementOp()) {
        Value = Unary->getSubExpr();
        continue;
      }
      return Untold();
    }
    if (const Expr *Stepped = steppedPointer(Value); Stepped && !bPlace) {
      Value = Stepped;
      continue;
    }
    // A part held by value of the object it is named on.
    if (const auto *Member = dyn_cast<MemberExpr>(Value)) {
      if (!bPlace || !isa<FieldDecl>(Member->getMemberDecl()) ||
          Member->getMemberDecl()->getType()->isReferenceType())
        return Untold();
      bPlace = !Member->isArrow();
      Value = Member->getBase();
      continue;
    }
    if (const auto *Subscript = dyn_cast<ArraySubscriptExpr>(Value)) {
      if (!bPlace)
        return Untold();
      const Expr *Array = Subscript->getBase()->IgnoreParenImpCasts();
      bPlace = Array->getType()->isArrayType();
      Value = Array;
      continue;
    }
    break;
  }
  if (const auto *Either = dyn_cast<AbstractConditionalOperator>(Value)) {
    Follow(Either->getTrueExpr(), bPlace, Through);
    Follow(Either->getFalseExpr(), bPlace, Through);
    return;
  }
  if (const auto *Comma = dyn_cast<BinaryOperator>(Value)) {
    if (Comma->getOpcode() == BO_Comma)
      return Follow(Comma->getRHS(), bPlace, Through);
    return Untold();
  }
  if (const auto *Call = dyn_cast<CallExpr>(Value)) {
    CClosureCall Inner;
    const CXXMethodDecl *Operator = resultOfClosure(Call, Context, Inner);
    // What a function gives by its declaration is a part of its object or of an
    // argument (an element of a list, `v.f_Insert()`): it ends with that. (Not
    // what is only reachable from it, nor what a pointer read out of the part
    // points to.)
    const FunctionDecl *Callee = Operator ? nullptr : Call->getDirectCallee();
    if (Callee && (bPlace ? Callee->getReturnType()->isReferenceType()
                          : Callee->getReturnType()->isPointerType())) {
      const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
      const auto *Named = dyn_cast<CXXMemberCallExpr>(Call);
      const bool bObjectFirst = !Named && isa<CXXOperatorCallExpr>(Call) &&
                                Method &&
                                Method->isImplicitObjectMemberFunction();
      bool bDeclared = false;
      if (canReturnPartOfObject(Callee)) {
        const Expr *Object = Named ? Named->getImplicitObjectArgument()
                             : bObjectFirst && Call->getNumArgs() > 0
                                 ? Call->getArg(0)
                                 : nullptr;
        if (Object) {
          bDeclared = true;
          Follow(Object, !Object->getType()->isPointerType(), Through);
        }
      }
      for (unsigned i = 0; i < Callee->getNumParams(); ++i) {
        const unsigned iArgument = i + (bObjectFirst ? 1 : 0);
        if (iArgument >= Call->getNumArgs() ||
            (!resultRefersToParameter(Callee, i) &&
             !returnsPartOrStaticOfParameter(Callee, i)))
          continue;
        const QualType Type = Callee->getParamDecl(i)->getType();
        bDeclared = true;
        if (Type->isReferenceType() || Type->isPointerType())
          Follow(Call->getArg(iArgument), Type->isReferenceType(), Through);
        else
          Untold();
      }
      if (bDeclared) {
        Into.bPart = true;
        return;
      }
    }
    // (A block that is called where it is written: what its body returns.)
    if (const BlockExpr *Block = blockCalledBy(Call)) {
      const QualType Result = Block->getFunctionType()->getReturnType();
      llvm::SmallVector<const Expr *, 2> Returned;
      if (Result->isReferenceType() || Result->isPointerType())
        returnedValues(Block->getBody(), Returned);
      for (const Expr *Each : Returned)
        Follow(Each, Result->isReferenceType(), nullptr);
      if (Returned.empty())
        Untold();
      return;
    }
    if (!Operator || (!Operator->getReturnType()->isReferenceType() &&
                      !Operator->getReturnType()->isPointerType()))
      return Untold();
    llvm::SmallVector<const Expr *, 2> Returned;
    returnedValues(Operator, Returned);
    Calls.push_back(std::move(Inner));
    for (const Expr *Each : Returned)
      Follow(Each, Operator->getReturnType()->isReferenceType(), &Calls.back());
    if (Returned.empty())
      Untold();
    return;
  }
  const auto *Name = dyn_cast<DeclRefExpr>(Value);
  const auto *Variable = Name ? dyn_cast<VarDecl>(Name->getDecl()) : nullptr;
  // (No variable of a function: nothing, the object of a member function, a
  // literal, a function.)
  if (isa<CXXNullPtrLiteralExpr, GNUNullExpr, CXXThisExpr, StringLiteral>(
          Value) ||
      (Name && isa<FunctionDecl>(Name->getDecl())))
    return;
  if (!Variable)
    return Untold();
  // An array decays to its own address.
  if (Variable->getType()->isArrayType())
    bPlace = true;
  const bool bReference = Variable->getType()->isReferenceType();
  const bool bPointer = Variable->getType()->isPointerType();
  if (bPlace && !bReference) {
    Into.Places.insert(Variable);
    return Add(Variable);
  }
  if (!bPlace && !bPointer && !bReference)
    return Untold();
  // What a reference is bound to, what a pointer holds.
  const auto *Parameter = dyn_cast<ParmVarDecl>(Variable);
  const auto *Of =
      Parameter ? dyn_cast_or_null<CXXMethodDecl>(Parameter->getDeclContext())
                : nullptr;
  if (Parameter && !(Of && Of->getParent()->isLambda() &&
                     closureInPlace(Of->getParent(), Context))) {
    if (bPointer || (bReference && !bPlace))
      Into.PointedTo.insert(Variable);
    return Add(Variable);
  }
  if (Parameter && Through && Through->Site) {
    // (Of the call asked about, what that gives.)
    if (const Expr *Given = argumentOf(*Through, Parameter))
      return Follow(Given, bReference && bPlace, nullptr);
    return Untold();
  }
  // (A variable that isn't a local of a function holds what anyone stored.)
  const llvm::ArrayRef<const Expr *> Values =
      valuesHeld(Variable, Value, Context);
  if (Values.empty())
    Untold();
  else if (Values.size() == 1)
    Follow(Values.front(), bReference && bPlace, nullptr);
  else
    Followed.push_back({nullptr, Values, bReference && bPlace, nullptr});
}

/// What \p Of designates: known, being asked already (one of the values that
/// lead to each other, which all have one answer), or to be asked now.
void CDesignationSearch::ask(const CNext &Of, CDesignations::CAnswer &Into) {
  const CDesignations::CKey Key = Of.key();
  if (const CDesignations::CAnswer *Known = known(Key)) {
    s_bRestsOnLowering |= Known->bRestsOnLowering;
    return join(*Known, Into);
  }
  if (const auto Found = Open.find(Key); Found != Open.end()) {
    nLowest = std::min(nLowest, Found->second);
    return;
  }
  const unsigned Own = Stack.size();
  Stack.push_back(Key);
  Open[Key] = Own;
  CAsked Now{Own,
             std::exchange(nLowest, Own),
             std::exchange(s_bRestsOnLowering, false),
             std::make_shared<CDesignations::CAnswer>(),
             {},
             0,
             &Into};
  if (Of.Values.empty())
    designatedVariables(Of.Value, Of.bPlace, Context, Of.Through, Calls,
                        Now.Followed, *Now.Answer);
  else
    for (const Expr *Each : Of.Values)
      Now.Followed.push_back({Each, {}, Of.bPlace, nullptr});
  Asked.push_back(std::move(Now));
}

/// All that the last one asked leads to is answered, or being asked before it.
void CDesignationSearch::answered() {
  const CAsked Now = Asked.pop_back_val();
  Now.Answer->bRestsOnLowering = s_bRestsOnLowering;
  s_bRestsOnLowering |= Now.bOuter;
  join(*Now.Answer, *Now.Into);
  if (nLowest < Now.Own) {
    nLowest = std::min(nLowest, Now.nOuter);
    return;
  }
  auto &Known = bodyCache<CDesignations>(Context).Of;
  for (unsigned i = Now.Own; i < Stack.size(); ++i) {
    Known[Stack[i]] = Now.Answer;
    Open.erase(Stack[i]);
  }
  Stack.truncate(Now.Own);
  nLowest = Now.nOuter;
}

/// (With a list of what is asked: values that lead to each other can be as many
/// as there are assignments, one after the other.)
void CDesignationSearch::follow(const Expr *Value, bool bPlace,
                                CDesignations::CAnswer &Into) {
  if (!Value)
    return;
  ask({Value, {}, bPlace, nullptr}, Into);
  while (!Asked.empty()) {
    CAsked &Last = Asked.back();
    if (Last.iNext == Last.Followed.size()) {
      answered();
      continue;
    }
    const CNext Next = Last.Followed[Last.iNext++];
    ask(Next, *Last.Answer);
  }
}

void designatedVariables(const Expr *Value, bool bPlace, ASTContext &Context,
                         llvm::SmallVectorImpl<const VarDecl *> &Out,
                         bool *pUntold,
                         llvm::SmallPtrSetImpl<const VarDecl *> *pPointedTo,
                         bool *pPart) {
  CDesignationSearch Search(Context);
  CDesignations::CAnswer Answer;
  Search.follow(Value, bPlace, Answer);
  const llvm::SmallPtrSet<const VarDecl *, 4> Before(Out.begin(), Out.end());
  for (const VarDecl *Each : Answer.Variables)
    if (!Before.contains(Each))
      Out.push_back(Each);
  if (pUntold)
    *pUntold = Answer.bUntold;
  if (pPart)
    *pPart = Answer.bPart;
  if (pPointedTo)
    for (const VarDecl *Each : Answer.PointedTo)
      if (!Answer.Places.contains(Each))
        pPointedTo->insert(Each);
}

void viewsMadeIn(const Expr *Value, llvm::SmallVectorImpl<CView> &Out) {
  if (!Value)
    return;
  Value = withoutKeeping(Value);
  auto Held = [&](const Expr *Given, QualType Into) {
    if (Into->isReferenceType())
      Out.push_back({Given, true});
    else if (Into->isPointerType())
      Out.push_back({Given, false});
    else if (Into->isRecordType())
      viewsMadeIn(Given, Out);
  };
  auto Aggregate = [&](llvm::ArrayRef<const Expr *> Initializers) {
    const CXXRecordDecl *Class = Value->getType()->getAsCXXRecordDecl();
    if (!Class || !Class->hasDefinition() || Class->isUnion())
      return;
    unsigned i = 0;
    for (const CXXBaseSpecifier &Base : Class->bases())
      if (i < Initializers.size())
        Held(Initializers[i++], Base.getType());
    for (const FieldDecl *Field : Class->fields()) {
      if (Field->isUnnamedBitField())
        continue;
      if (i >= Initializers.size())
        break;
      Held(Initializers[i++], Field->getType());
    }
  };
  if (const auto *List = dyn_cast<InitListExpr>(Value)) {
    if (const InitListExpr *Semantic = List->getSemanticForm())
      List = Semantic;
    Aggregate(llvm::SmallVector<const Expr *, 4>(List->inits().begin(),
                                                 List->inits().end()));
  } else if (const auto *Paren = dyn_cast<CXXParenListInitExpr>(Value))
    Aggregate(llvm::SmallVector<const Expr *, 4>(Paren->getInitExprs().begin(),
                                                 Paren->getInitExprs().end()));
  else if (const auto *Construct = dyn_cast<CXXConstructExpr>(Value)) {
    const CXXConstructorDecl *Constructor = Construct->getConstructor();
    for (unsigned k = 0;
         k < Construct->getNumArgs() && k < Constructor->getNumParams(); ++k)
      if (keepsArgument(Constructor, k))
        Held(Construct->getArg(k), Constructor->getParamDecl(k)->getType());
  }
}

bool blockHasCopy(const BlockDecl *Block, const VarDecl *Variable) {
  if (!Block || !Variable || Variable->getType()->isReferenceType() ||
      llvm::none_of(Block->captures(), [&](const BlockDecl::Capture &Each) {
        return Each.getVariable() == Variable && !Each.isByRef();
      }))
    return false;
  // (The innermost closure that captured it says what is copied: its own copy,
  // or the reference that it has. A block between has what it would have.)
  for (const DeclContext *Around = Block->getDeclContext();
       Around && Around != Variable->getDeclContext();
       Around = Around->getParent()) {
    const auto *Closure = dyn_cast<CXXRecordDecl>(Around);
    if (!Closure || !Closure->isLambda())
      continue;
    for (const LambdaCapture &Each : Closure->captures())
      if (Each.capturesVariable() && Each.getCapturedVar() == Variable)
        return Each.getCaptureKind() != LCK_ByRef;
  }
  return true;
}

const VarDecl *
objectReadFrom(const Expr *Value,
               llvm::SmallVectorImpl<const FieldDecl *> &Members) {
  Members.clear();
  const Expr *At = Value ? withoutKeeping(Value) : nullptr;
  while (const auto *Member = dyn_cast_or_null<MemberExpr>(At)) {
    const auto *Field = dyn_cast<FieldDecl>(Member->getMemberDecl());
    if (!Field || Member->isArrow())
      return nullptr;
    Members.push_back(Field);
    At = withoutKeeping(Member->getBase());
  }
  const auto *Name = dyn_cast_or_null<DeclRefExpr>(At);
  const auto *Object = Name ? dyn_cast<VarDecl>(Name->getDecl()) : nullptr;
  if (Members.empty() || !Object || !Object->hasLocalStorage() ||
      !Object->getType()->isRecordType())
    return nullptr;
  std::reverse(Members.begin(), Members.end());
  return Object;
}

namespace {
/// Of the locals of class type, the values that are assigned to a member of
/// one, or that it is given to keep, after it is made, each with the type it is
/// given for: by any name of it in the function.
struct CGivenToObjects {
  using CGiven = llvm::SmallVector<std::pair<const Expr *, QualType>, 2>;
  llvm::DenseMap<const VarDecl *, CGiven> Of;
};
} // namespace

static const CGivenToObjects::CGiven &givenToObject(const VarDecl *Object,
                                                    ASTContext &Context) {
  auto &Known = astCache<CGivenToObjects>(Context).Of;
  if (const auto Found = Known.find(Object); Found != Known.end())
    return Found->second;
  CGivenToObjects::CGiven Out;
  eachName(Object, Context, [&](const DeclRefExpr *Name) {
    const Expr *Part = Name;
    while (true) {
      const auto Parents = parentsOf(Context, *Part);
      const auto *Parent =
          Parents.size() == 1 ? Parents[0].get<Expr>() : nullptr;
      if (!Parent)
        return true;
      if (const auto *Assign = dyn_cast<BinaryOperator>(Parent)) {
        if (Assign->getOpcode() == BO_Assign && Assign->getLHS() == Part)
          Out.push_back({Assign->getRHS(), Part->getType()});
        return true;
      }
      if (const auto *Operator = dyn_cast<CXXOperatorCallExpr>(Parent)) {
        if (Operator->getOperator() == OO_Equal &&
            Operator->getNumArgs() == 2 && Operator->getArg(0) == Part)
          Out.push_back({Operator->getArg(1), Part->getType()});
        return true;
      }
      const auto *Member = dyn_cast<MemberExpr>(Parent);
      const auto *Method =
          Member ? dyn_cast<CXXMethodDecl>(Member->getMemberDecl()) : nullptr;
      if (Method) {
        const auto Calls = parentsOf(Context, *Member);
        const auto *Call =
            Calls.size() == 1 ? Calls[0].get<CXXMemberCallExpr>() : nullptr;
        for (unsigned i = 0;
             Call && i < Call->getNumArgs() && i < Method->getNumParams(); ++i)
          if (keepsArgument(Method, i))
            Out.push_back(
                {Call->getArg(i), Method->getParamDecl(i)->getType()});
        return true;
      }
      if (Member ? Member->isArrow() : !isa<ParenExpr, CastExpr>(Parent))
        return true;
      Part = Parent;
    }
  });
  return Known.try_emplace(Object, std::move(Out)).first->second;
}

void viewsHeldBy(const VarDecl *Object, const Stmt *At, ASTContext &Context,
                 llvm::SmallVectorImpl<CView> &Out) {
  TraversalKindScope AsIs(Context, TK_AsIs);
  llvm::SmallVector<const VarDecl *, 2> Work{Object};
  llvm::SmallPtrSet<const VarDecl *, 4> Seen{Object};
  auto Given = [&](const Expr *Value, QualType Into) {
    if (Into->isReferenceType() || Into->isPointerType()) {
      Out.push_back({Value, Into->isReferenceType()});
      return;
    }
    if (!Into->isRecordType())
      return;
    const Expr *From = withoutKeeping(Value);
    if (const auto *Copy = dyn_cast<CXXConstructExpr>(From);
        Copy && Copy->getConstructor()->isCopyOrMoveConstructor() &&
        Copy->getNumArgs() > 0)
      From = withoutKeeping(Copy->getArg(0));
    const auto *Name = dyn_cast<DeclRefExpr>(From);
    const auto *Other = Name ? dyn_cast<VarDecl>(Name->getDecl()) : nullptr;
    if (!Other)
      viewsMadeIn(From, Out);
    else if (Other->hasLocalStorage() && Other->getType()->isRecordType() &&
             Seen.insert(Other).second)
      Work.push_back(Other);
  };
  while (!Work.empty()) {
    const VarDecl *Of = Work.pop_back_val();
    for (const Expr *Each :
         valuesHeld(Of, Of == Object ? At : nullptr, Context))
      Given(Each, Of->getType());
    for (const auto &[Value, Into] : givenToObject(Of, Context))
      Given(Value, Into);
  }
}

namespace {
/// Of the bodies of closures, the parameters that can come back.
struct CClosuresGiveBack {
  llvm::DenseMap<const CXXMethodDecl *, llvm::SmallPtrSet<const ParmVarDecl *, 4>>
      Of;
};

/// Where what one variable of a closure's body holds can get to: each variable
/// that is named beside it where it can be put into that. What takes nothing is
/// told, by the types and the forms; anything else takes it.
struct CReached : TCVisitOnce<CReached> {
  ASTContext &Context;
  llvm::SmallPtrSet<const VarDecl *, 8> Has;
  /// Whether it can be in what isn't a variable of a function: the object,
  /// something static, what isn't told.
  bool bOutside = false;
  /// Whether the body reads something as another type: a pointer as a number, a
  /// member of a union, other bytes. Nothing is told of it then.
  bool bRetyped = false;
  bool bMore = false;
  explicit CReached(ASTContext &Context) : Context(Context) {}
  bool shouldVisitImplicitCode() const { return true; }
  // (The pattern of a generic closure or of a member template isn't code that
  // runs: its specializations are, each with its types. One without any can do
  // anything with what it names.)
  bool TraverseLambdaExpr(LambdaExpr *E) {
    for (Expr *Init : E->capture_inits())
      if (Init && !TraverseStmt(Init))
        return false;
    // (`[q = _p]` declares a variable.)
    for (const LambdaCapture &Each : E->captures())
      if (E->isInitCapture(&Each))
        if (auto *Variable = dyn_cast<VarDecl>(Each.getCapturedVar()))
          VisitVarDecl(Variable);
    if (const FunctionTemplateDecl *Generic = E->getDependentCallOperator()) {
      bool bMade = false;
      for (const FunctionDecl *Each : snapshotOf(Generic->specializations()))
        if (Stmt *Body = Each->getBody()) {
          bMade = true;
          if (!TraverseStmt(Body))
            return false;
        }
      if (!bMade && has(E)) {
        bOutside = true;
        give(E);
      }
      return true;
    }
    const CXXMethodDecl *Operator = E->getCallOperator();
    return !Operator || !Operator->getBody() || TraverseStmt(Operator->getBody());
  }
  bool TraverseFunctionTemplateDecl(FunctionTemplateDecl *Template) {
    for (const FunctionDecl *Each : snapshotOf(Template->specializations()))
      if (Stmt *Body = Each->getBody())
        if (!TraverseStmt(Body))
          return false;
    return true;
  }
  bool TraverseClassTemplateDecl(ClassTemplateDecl *) { return true; }

  static const VarDecl *variableOf(const Expr *E) {
    const auto *Name = dyn_cast<DeclRefExpr>(E);
    if (!Name)
      return nullptr;
    if (const auto *Binding = dyn_cast<BindingDecl>(Name->getDecl()))
      return dyn_cast_or_null<VarDecl>(Binding->getDecomposedDecl());
    return dyn_cast<VarDecl>(Name->getDecl());
  }
  /// Whether a value of \p Type is all its own: a number, a string. Of no type,
  /// or one that isn't told yet, it isn't known: no.
  bool independent(QualType Type) const {
    if (Type.isNull())
      return false;
    Type = Type.getNonReferenceType();
    return !Type->isDependentType() && !Type->isPlaceholderType() &&
           !Type->isPointerType() && !Type->isVoidType() &&
           isIndependentType(Type, Context);
  }
  /// The parameter that operand \p iOperand of \p Call, or of a construction, is
  /// given for, with the function it is of; null for the object and what isn't
  /// told.
  static std::pair<const FunctionDecl *, unsigned>
  parameterOf(const Expr *Made, unsigned iArgument) {
    const FunctionDecl *Callee = nullptr;
    unsigned Offset = 0;
    if (const auto *Construct = dyn_cast<CXXConstructExpr>(Made))
      Callee = Construct->getConstructor();
    else if (const auto *Call = dyn_cast<CallExpr>(Made)) {
      Callee = Call->getDirectCallee();
      const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
      Offset = isa<CXXOperatorCallExpr>(Call) && Method &&
                       Method->isImplicitObjectMemberFunction()
                   ? 1
                   : 0;
    }
    if (!Callee || iArgument < Offset ||
        iArgument - Offset >= Callee->getNumParams())
      return {nullptr, 0};
    return {Callee, iArgument - Offset};
  }
  static llvm::ArrayRef<const Expr *> argumentsOf(const Expr *Made) {
    if (const auto *Construct = dyn_cast<CXXConstructExpr>(Made))
      return {Construct->getArgs(), Construct->getNumArgs()};
    const auto *Call = cast<CallExpr>(Made);
    return {Call->getArgs(), Call->getNumArgs()};
  }
  /// Whether \p E is the pointer or the reference itself, or a part of what it
  /// leads to; not the address of, or a reference to, a variable that has it.
  static bool itself(const Expr *E) {
    if (E->getType().isNull() || E->isInstantiationDependent())
      return false;
    bool bPlace = E->isGLValue();
    for (int Depth = 0; Depth < 64; ++Depth) {
      E = withoutKeeping(E);
      if (const auto *Unary = dyn_cast<UnaryOperator>(E)) {
        if (Unary->getOpcode() == UO_AddrOf)
          bPlace = true;
        else
          return Unary->getOpcode() == UO_Deref || !bPlace;
        E = Unary->getSubExpr();
        continue;
      }
      if (const auto *Member = dyn_cast<MemberExpr>(E); Member && bPlace) {
        if (Member->isArrow() ||
            Member->getMemberDecl()->getType()->isReferenceType())
          return true;
        E = Member->getBase();
        continue;
      }
      if (const auto *Element = dyn_cast<ArraySubscriptExpr>(E);
          Element && bPlace) {
        if (!Element->getBase()->IgnoreParenImpCasts()->getType()->isArrayType())
          return true;
        E = Element->getBase();
        continue;
      }
      break;
    }
    if (!bPlace)
      return E->getType()->isPointerType();
    const VarDecl *Variable = variableOf(E);
    return Variable && Variable->getType()->isReferenceType();
  }
  /// Whether what argument \p iArgument of \p Made has is told to stay with the
  /// caller by the declaration of the parameter it is given for: one that isn't
  /// given back (DMibNotGivenBack), and a pointer or a reference to const, which
  /// keeps nothing of the argument itself (4.3.4; its body is held to that). What
  /// that leads to can be copied: only where it can't hold a pointer in turn.
  bool harmless(const Expr *Made, unsigned iArgument) const {
    const auto [Callee, iParameter] = parameterOf(Made, iArgument);
    if (!Callee)
      return false;
    if (notGivenBackParameter(Callee, iParameter))
      return true;
    const QualType Type = Callee->getParamDecl(iParameter)->getType();
    if ((!Type->isPointerType() && !Type->isReferenceType()) ||
        !Type->getPointeeType().isConstQualified() ||
        keepsArgument(Callee, iParameter))
      return false;
    const Expr *Given = argumentsOf(Made)[iArgument];
    // (Of a pointer to void what is given.)
    QualType Leads = Type->getPointeeType();
    if (Leads->isVoidType())
      Leads = Given->IgnoreParenImpCasts()->getType()->getPointeeType();
    return !Leads.isNull() && independent(Leads) && itself(Given);
  }
  bool wideNumber(QualType Type) const {
    if (Type.isNull())
      return false;
    Type = Type.getNonReferenceType();
    return !Type->isDependentType() && Type->isIntegralOrEnumerationType() &&
           Context.getTypeSize(Type) >= Context.getTypeSize(Context.VoidPtrTy);
  }
  /// The numbers that a function made of it.
  llvm::SmallPtrSet<const VarDecl *, 4> Numbers;
  /// Whether \p E names a number that a function made of it.
  bool hasNumber(const Stmt *E) const {
    llvm::SmallVector<const Stmt *, 16> Open{E};
    while (!Open.empty()) {
      const Stmt *At = Open.pop_back_val();
      if (!At)
        continue;
      if (const auto *Value = dyn_cast<Expr>(At)) {
        if (const VarDecl *Variable = variableOf(Value);
            Variable && Numbers.contains(Variable))
          return true;
        if (const auto *Call = dyn_cast<CallExpr>(Value);
            Call && wideNumber(Call->getType()) &&
            llvm::any_of(Call->arguments(),
                         [&](const Expr *Each) { return has(Each); }))
          return true;
      }
      for (const Stmt *Child : childrenOnce(At))
        Open.push_back(Child);
    }
    return false;
  }
  /// Whether \p E names what has it, but for what is only read through it to a
  /// value of its own.
  bool has(const Stmt *E) const {
    llvm::SmallVector<const Stmt *, 16> Open{E};
    while (!Open.empty()) {
      const Stmt *At = Open.pop_back_val();
      if (!At)
        continue;
      if (const auto *Value = dyn_cast<Expr>(At)) {
        if (!Value->getType().isNull() && Value->isPRValue() &&
            independent(Value->getType()))
          continue;
        if (const VarDecl *Variable = variableOf(Value);
            Variable && Has.contains(Variable))
          return true;
      }
      // (What a call gives of an argument: not of one that isn't given back.
      // Of a number that it was made one.)
      if (const auto *Call = dyn_cast<CallExpr>(At)) {
        Open.push_back(Call->getCallee());
        for (unsigned i = 0; i < Call->getNumArgs(); ++i) {
          const auto [Callee, iParameter] = parameterOf(Call, i);
          if (Callee && notGivenBackParameter(Callee, iParameter))
            continue;
          if (wideNumber(Call->getArg(i)->getType()) &&
              hasNumber(Call->getArg(i)))
            return true;
          Open.push_back(Call->getArg(i));
        }
        continue;
      }
      if (const auto *Lambda = dyn_cast<LambdaExpr>(At)) {
        for (const LambdaCapture &Each : Lambda->captures())
          if (Each.capturesVariable() &&
              Has.contains(dyn_cast<VarDecl>(Each.getCapturedVar())))
            return true;
        for (const Expr *Init : Lambda->capture_inits())
          Open.push_back(Init);
        continue;
      }
      for (const Stmt *Child : childrenOnce(At))
        Open.push_back(Child);
    }
    return false;
  }
  /// \p Variable has it now, and what it refers or points to with it.
  void add(const VarDecl *Variable) {
    if (!Has.insert(Variable).second)
      return;
    bMore = true;
    // (Only where one can be stored through it.)
    const QualType Type = Variable->getType();
    const QualType Into = Type->isReferenceType() || Type->isPointerType()
                              ? Type->getPointeeType()
                              : Type;
    if (!isa<ParmVarDecl>(Variable) && Variable->getInit() && !independent(Into))
      give(Variable->getInit(), /*bOnlyNamed=*/true);
  }
  /// \p Into can be given it: every variable named there. With \p bOnlyNamed
  /// nothing else.
  void give(const Stmt *Into, bool bOnlyNamed = false) {
    llvm::SmallVector<const Stmt *, 16> Open{Into};
    bool bNamed = false;
    while (!Open.empty()) {
      const Stmt *At = Open.pop_back_val();
      if (!At)
        continue;
      // (Of a closure what it captures.)
      if (const auto *Lambda = dyn_cast<LambdaExpr>(At)) {
        for (const LambdaCapture &Each : Lambda->captures()) {
          const auto *Variable =
              Each.capturesVariable()
                  ? dyn_cast<VarDecl>(Each.getCapturedVar())
                  : nullptr;
          if (!Variable)
            bOutside = true;
          else if (!independent(Variable->getType()))
            add(Variable);
          bNamed = true;
        }
        for (const Expr *Init : Lambda->capture_inits())
          Open.push_back(Init);
        continue;
      }
      if (const auto *Value = dyn_cast<Expr>(At))
        if (const VarDecl *Variable = variableOf(Value)) {
          bNamed = true;
          if (!Variable->hasLocalStorage())
            bOutside = true;
          else if (!independent(Variable->getType()))
            add(Variable);
          continue;
        }
      if (isa<CXXThisExpr>(At))
        bOutside = bNamed = true;
      for (const Stmt *Child : childrenOnce(At))
        Open.push_back(Child);
    }
    if (!bNamed && !bOnlyNamed)
      bOutside = true;
  }
  /// Whether an object that is made by \p Init has it: of a constructor by what
  /// its parameters declare.
  bool madeOf(const Expr *Init) const {
    const auto *Construct = dyn_cast<CXXConstructExpr>(withoutKeeping(Init));
    if (!Construct || Construct->getConstructor()->isCopyOrMoveConstructor())
      return true;
    for (unsigned i = 0; i < Construct->getNumArgs(); ++i)
      if (has(Construct->getArg(i)) && !harmless(Construct, i))
        return true;
    return false;
  }
  bool VisitVarDecl(VarDecl *Variable) {
    if (Variable->getInit() && wideNumber(Variable->getType()) &&
        hasNumber(Variable->getInit()))
      bMore |= Numbers.insert(Variable).second;
    if (!Has.contains(Variable) && Variable->getInit() &&
        !independent(Variable->getType()) && has(Variable->getInit()) &&
        madeOf(Variable->getInit())) {
      if (!Variable->hasLocalStorage())
        bOutside = true;
      add(Variable);
    }
    return true;
  }
  bool VisitCastExpr(CastExpr *E) {
    bRetyped |= E->getCastKind() == CK_PointerToIntegral ||
                E->getCastKind() == CK_IntegralToPointer ||
                E->getCastKind() == CK_LValueBitCast ||
                E->getCastKind() == CK_LValueToRValueBitCast;
    // (The address of what holds a pointer, or of what isn't told, `void *`, as
    // one of something else, or of something else as one of that.)
    if (E->getCastKind() == CK_BitCast && isa<ExplicitCastExpr>(E)) {
      auto Holds = [&](QualType Pointer) {
        const QualType To = Pointer->getPointeeType();
        return !To.isNull() && !To->isFunctionType() && !independent(To);
      };
      bRetyped |= Holds(E->getSubExpr()->getType()) || Holds(E->getType());
    }
    return true;
  }
  bool VisitMemberExpr(MemberExpr *E) {
    const auto *Field = dyn_cast<FieldDecl>(E->getMemberDecl());
    bRetyped |= Field && Field->getParent()->isUnion();
    return true;
  }
  bool VisitBinaryOperator(BinaryOperator *E) {
    if (E->isAssignmentOp() && wideNumber(E->getLHS()->getType()) &&
        hasNumber(E->getRHS()))
      if (const VarDecl *Variable = variableOf(E->getLHS()->IgnoreParens()))
        bMore |= Numbers.insert(Variable).second;
    if (E->isAssignmentOp() && !independent(E->getLHS()->getType()) &&
        has(E->getRHS()))
      give(E->getLHS());
    // (What it is pointed at has what is stored through it.)
    else if (E->isAssignmentOp() && E->getLHS()->getType()->isPointerType() &&
             has(E->getLHS()))
      give(E->getRHS(), /*bOnlyNamed=*/true);
    return true;
  }
  /// What a call or a construction can put it into, by what the parameters it is
  /// given for declare: nothing, or every other operand that can have it, the
  /// object, and what the function keeps it in.
  void call(const Expr *Made, const Expr *Object) {
    const llvm::ArrayRef<const Expr *> Arguments = argumentsOf(Made);
    auto Give = [&](const Expr *From) {
      bOutside = true;
      if (Object && Object != From)
        give(Object, /*bOnlyNamed=*/true);
      for (unsigned k = 0; k < Arguments.size(); ++k) {
        if (Arguments[k] == From)
          continue;
        const auto [Callee, iParameter] = parameterOf(Made, k);
        const QualType Type =
            Callee ? Callee->getParamDecl(iParameter)->getType()
                   : Arguments[k]->getType();
        const QualType Into = Type->isReferenceType() || Type->isPointerType()
                                  ? Type->getPointeeType()
                                  : Type;
        if (!independent(Into))
          give(Arguments[k], /*bOnlyNamed=*/true);
      }
    };
    if (Object && has(Object))
      Give(Object);
    for (unsigned i = 0; i < Arguments.size(); ++i)
      if (has(Arguments[i]) && !harmless(Made, i))
        Give(Arguments[i]);
  }
  bool VisitCallExpr(CallExpr *E) {
    const auto *Member = dyn_cast<CXXMemberCallExpr>(E);
    call(E, Member ? Member->getImplicitObjectArgument()
                   : (E->getDirectCallee() ? nullptr : E->getCallee()));
    return true;
  }
  bool VisitCXXConstructExpr(CXXConstructExpr *E) {
    call(E, nullptr);
    return true;
  }
  bool VisitCXXNewExpr(CXXNewExpr *E) {
    if (E->getInitializer() && has(E->getInitializer())) {
      if (E->getNumPlacementArgs() == 0)
        bOutside = true;
      for (const Expr *Each : E->placement_arguments())
        give(Each);
    }
    return true;
  }
  // What has no list of its own here: what is named in it has it, and it can be
  // anywhere.
  bool VisitStmt(Stmt *S) {
    if (isa<AsmStmt, AtomicExpr, CXXThrowExpr, StmtExpr, BlockExpr, VAArgExpr>(S) &&
        has(S)) {
      bOutside = true;
      give(S);
    }
    return true;
  }
};
} // namespace

bool closureMayGiveBack(const CXXMethodDecl *Operator, unsigned iParameter,
                        const Decl *Owner, ASTContext &Context) {
  if (!Operator || !Operator->getParent()->isLambda() || !Operator->getBody() ||
      isa<CoroutineBodyStmt>(Operator->getBody()) ||
      iParameter >= Operator->getNumParams() ||
      !closureInPlace(Operator->getParent(), Context))
    return true;
  // (Only the body of one that is written in this function is a part of it.)
  auto Outermost = [](const DeclContext *At) -> const DeclContext * {
    const DeclContext *Block = nullptr;
    while (At) {
      const auto *Method = dyn_cast<CXXMethodDecl>(At);
      if (isa<FunctionDecl, ObjCMethodDecl>(At) &&
          !(Method && Method->getParent()->isLambda()))
        return At;
      // (One that is in no function.)
      if (isa<BlockDecl>(At))
        Block = At;
      At = At->getParent();
    }
    return Block;
  };
  const auto *Around = dyn_cast_or_null<DeclContext>(Owner);
  const DeclContext *Function = Outermost(Operator->getDeclContext());
  if (!Around || !Function || Outermost(Around) != Function)
    return true;
  auto &Known = astCache<CClosuresGiveBack>(Context).Of;
  if (!Known.contains(Operator)) {
    TraversalKindScope AsIs(Context, TK_AsIs);
    llvm::SmallVector<const Expr *, 4> Returned;
    returnedValues(Operator, Returned);
    llvm::SmallPtrSet<const ParmVarDecl *, 4> Back;
    for (const ParmVarDecl *Parameter : Operator->parameters()) {
      CReached Reached(Context);
      Reached.Has.insert(Parameter);
      do {
        Reached.bMore = false;
        Reached.TraverseStmt(Operator->getBody());
      } while (Reached.bMore);
      // (In what isn't a variable: what is returned that isn't only of others.)
      if (Reached.bRetyped || llvm::any_of(Returned, [&](const Expr *Each) {
            if (Reached.has(Each))
              return true;
            const Expr *Value = withoutKeeping(Each);
            if (!Reached.bOutside ||
                isa<CXXNullPtrLiteralExpr, GNUNullExpr, StringLiteral>(Value) ||
                Value->isNullPointerConstant(
                    Context, Expr::NPC_ValueDependentIsNotNull))
              return false;
            CReached Other(Context);
            Other.give(Each);
            return Other.bOutside;
          }) ||
          Returned.empty())
        Back.insert(Parameter);
    }
    astCache<CClosuresGiveBack>(Context).Of[Operator] = std::move(Back);
  }
  return astCache<CClosuresGiveBack>(Context).Of[Operator].contains(
      Operator->getParamDecl(iParameter));
}

bool runsWithinFunctionOf(const Decl *Owner, const VarDecl *Variable,
                          ASTContext &Context) {
  const DeclContext *Declared = Variable->getDeclContext();
  const bool bOfBlock = isa_and_nonnull<BlockDecl>(Owner);
  if (!bOfBlock && !isa_and_nonnull<FunctionDecl>(Owner))
    return false;
  const auto *At = cast<DeclContext>(Owner);
  if (At == Declared)
    return false;
  for (const DeclContext *Each = At; Each;) {
    if (Each == Declared)
      return true;
    if (const auto *Block = dyn_cast<BlockDecl>(Each)) {
      // (Of a block's own body, each on the way has to run in place.)
      if (bOfBlock && !blockStays(Block, Context))
        return false;
      Each = Block->getDeclContext();
      continue;
    }
    const auto *Method = dyn_cast<CXXMethodDecl>(Each);
    if (!Method || !Method->getParent()->isLambda() ||
        !closureInPlace(Method->getParent(), Context))
      return false;
    Each = Method->getParent()->getDeclContext();
  }
  return false;
}

} // namespace clang::tidy::malterlib::flow
