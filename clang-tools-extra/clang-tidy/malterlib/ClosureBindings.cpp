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
#include "NamingUtils.h"
#include "OncePerTypeVisitor.h"
#include "clang/AST/ParentMapContext.h"
#include "clang/AST/StmtCXX.h"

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

namespace {
/// Of each closure class, whether it runs in place (closureInPlace).
struct CClosuresInPlace {
  llvm::DenseMap<const CXXRecordDecl *, bool> Of;
};
} // namespace

bool closureInPlace(const CXXRecordDecl *Closure, ASTContext &Context) {
  if (!Closure || !Closure->isLambda())
    return false;
  auto [It, bNew] =
      astCache<CClosuresInPlace>(Context).Of.try_emplace(Closure, false);
  if (bNew) {
    // (A coroutine's frame outlives the call that starts it, but one awaited
    // to completion where it is called leaves nothing: a part of the body it
    // is written in, as a closure called there is.)
    const LambdaExpr *Made = lambdaOfClosure(Closure, Context);
    const bool bInPlace =
        calledOnlyInPlace(Made, Context) || awaitedWhereCalled(Made, Context);
    astCache<CClosuresInPlace>(Context).Of[Closure] = bInPlace;
    return bInPlace;
  }
  return It->second;
}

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
  /// The non-const reference parameters of closures a variable is given to.
  llvm::DenseMap<const VarDecl *, llvm::SmallVector<const ParmVarDecl *, 1>>
      Lent;
};

struct CBindingsOfBodies {
  llvm::DenseMap<const Stmt *, std::unique_ptr<CBodyBindings>> Of;
  llvm::DenseMap<const CXXRecordDecl *, const Stmt *> BodyOf;
};
} // namespace

/// The body the closure \p Closure is made in that is no closure's: of the
/// function, through the closures and blocks between; of a default member
/// initializer, the initializer.
static const Stmt *bodyAround(const CXXRecordDecl *Closure) {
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
  if (const auto *Function = dyn_cast_or_null<FunctionDecl>(Around))
    return Function->getBody();
  if (const auto *Field =
          dyn_cast_or_null<FieldDecl>(Outermost->getLambdaContextDecl()))
    return Field->getInClassInitializer();
  if (const auto *Variable =
          dyn_cast_or_null<VarDecl>(Outermost->getLambdaContextDecl()))
    return Variable->getInit();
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
  const CXXRecordDecl *Class =
      Value ? Value->getType()->getAsCXXRecordDecl() : nullptr;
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
  for (const FunctionDecl *Each : snapshotOf(Generic->specializations())) {
    if (!Each->getBody() || Each->getNumParams() != nArguments)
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

/// Records what \p Each, a call, runs.
static void recordCall(const CallExpr *Each, const LambdaExpr *Within,
                       CBodyBindings &Into) {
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
    return;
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
    const CXXRecordDecl *Closure = closureClassOf(Each->getArg(k));
    if (!Closure)
      continue;
    const CXXMethodDecl *Operator =
        operatorOf(Closure, Each->getNumArgs() - k - 1);
    if (givesCallableResult(Callee, k - Offset, Operator)) {
      Into.Calls[Closure].push_back({Each, Arguments(k + 1), true, Within});
      Lend(Operator, k + 1);
    } else if (k - Offset < Callee->getNumParams() &&
               (runsInPlaceParameter(Callee, k - Offset) ||
                runsToCompletionParameter(Callee, k - Offset) ||
                runsBeforeCompletionParameter(Callee, k - Offset)))
      Into.Calls[Closure].push_back(
          {Each, {}, false, Within, !runsInPlaceParameter(Callee, k - Offset)});
  }
}

static const CBodyBindings &bindingsOf(const Stmt *Body, ASTContext &Context) {
  auto &All = astCache<CBindingsOfBodies>(Context).Of;
  if (const auto Found = All.find(Body); Found != All.end())
    return *Found->second;
  auto Bindings = std::make_unique<CBodyBindings>();
  llvm::SmallVector<std::pair<const Stmt *, const LambdaExpr *>, 32> Work{
      {Body, nullptr}};
  llvm::SmallPtrSet<const Stmt *, 32> Seen;
  while (!Work.empty()) {
    const auto [Each, Within] = Work.pop_back_val();
    if (!Each || !Seen.insert(Each).second)
      continue;
    if (const auto *Call = dyn_cast<CallExpr>(Each)) {
      if (const auto *Assign = dyn_cast<CXXOperatorCallExpr>(Call);
          Assign && Assign->getOperator() == OO_Equal &&
          Assign->getNumArgs() == 2)
        if (const VarDecl *Into = variableNamed(Assign->getArg(0)))
          Bindings->Assigned[Into].push_back(
              {Assign->getArg(1), Assign, Within});
      recordCall(Call, Within, *Bindings);
    } else if (const auto *Assign = dyn_cast<BinaryOperator>(Each);
               Assign && Assign->getOpcode() == BO_Assign)
      if (const VarDecl *Into = variableNamed(Assign->getLHS()))
        Bindings->Assigned[Into].push_back({Assign->getRHS(), Assign, Within});
    pushEvaluated(Each, Within, Work);
  }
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
  return Body ? &bindingsOf(Body, Context) : nullptr;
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
  while (const auto *Block = dyn_cast_or_null<BlockDecl>(Around))
    Around = Block->getDeclContext();
  if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Around);
      Method && Method->getParent()->isLambda())
    return bindingsAround(Method->getParent(), Context);
  const auto *Function = dyn_cast_or_null<FunctionDecl>(Around);
  const Stmt *Body = Function ? Function->getBody() : nullptr;
  return Body ? &bindingsOf(Body, Context) : nullptr;
}

/// The assignments of \p Variable: by its name, and through the reference
/// parameters of the closures it is lent to.
static void assignedTo(const VarDecl *Variable, const CBodyBindings &Bindings,
                       llvm::SmallVectorImpl<CAssigned> &Out,
                       llvm::SmallPtrSetImpl<const VarDecl *> &Seen) {
  if (!Seen.insert(Variable).second)
    return;
  if (const auto Found = Bindings.Assigned.find(Variable);
      Found != Bindings.Assigned.end())
    Out.append(Found->second.begin(), Found->second.end());
  if (const auto Found = Bindings.Lent.find(Variable);
      Found != Bindings.Lent.end())
    for (const ParmVarDecl *Parameter : Found->second)
      assignedTo(Parameter, Bindings, Out, Seen);
}

/// Whether \p Assigned is written in the body of a closure other than the one
/// \p Owner is the call operator of.
static bool ofAnotherBody(const CAssigned &Assigned, const Decl *Owner) {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Owner);
  return Assigned.Within &&
         !(Method && Assigned.Within->getLambdaClass() == Method->getParent());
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
  std::vector<unsigned> Sizes;
  /// Of the positions that are in one, the groups of unsequenced operands
  /// (CInstruction::Unsequenced).
  llvm::DenseMap<std::pair<unsigned, unsigned>,
                 llvm::SmallVector<std::pair<unsigned, unsigned>, 2>>
      Unsequenced;
};

namespace {
struct COrdersOfBodies {
  llvm::DenseMap<const FunctionDecl *, std::unique_ptr<CBodyOrder>> Of;
};
} // namespace

/// The order of the body of \p Function, or null when it isn't lowered.
static const CBodyOrder *orderOf(const FunctionDecl *Function,
                                 ASTContext &Context) {
  if (!Function || !Function->doesThisDeclarationHaveABody())
    return nullptr;
  auto &All = astCache<COrdersOfBodies>(Context).Of;
  if (const auto Found = All.find(Function); Found != All.end())
    return Found->second.get();
  CRoot Root;
  Root.Function = Function;
  if (isLambdaFunction(Function)) {
    Root.Kind = ERootKind::Lambda;
    Root.Lambda =
        lambdaOfClosure(cast<CXXMethodDecl>(Function)->getParent(), Context);
  }
  CLoweringStats Unused;
  const std::unique_ptr<CFunctionIR> IR = lowerRoot(Root, Context, Unused);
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
  return (astCache<COrdersOfBodies>(Context).Of[Function] = std::move(Order))
      .get();
}

/// The closures \p At is written in the bodies of, innermost first, up to the
/// body of \p Function. False when the parents can't tell.
static bool closuresAround(const Stmt *At, const FunctionDecl *Function,
                           ASTContext &Context,
                           llvm::SmallVectorImpl<const LambdaExpr *> &Out) {
  TraversalKindScope AsIs(Context, TK_AsIs);
  DynTypedNode Node = DynTypedNode::create(*At);
  const Stmt *Below = nullptr;
  while (true) {
    if (const Stmt *Here = Node.get<Stmt>()) {
      if (Here == Function->getBody())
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
      if (Operator == Function)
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

/// The calls written in the body of \p Function itself that run the body of
/// \p Lambda, through the closures that call it. False when they can't all be
/// told, or it runs later than the call.
static bool sitesOf(const LambdaExpr *Lambda, const FunctionDecl *Function,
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
    if (!Call.Within ? !isLambdaFunction(Function)
                     : isLambdaFunction(Function) &&
                           Call.Within->getLambdaClass() ==
                               cast<CXXMethodDecl>(Function)->getParent())
      Out.push_back(Call.Site);
    else if (!Call.Within ||
             !sitesOf(Call.Within, Function, Context, Out, Seen))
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
/// What each assignment of a variable does in the order of its function's body:
/// one of the body itself replaces what was held; a closure's is made where the
/// closure runs, or isn't.
struct CHeldEvents {
  struct CEvent {
    CBodyOrder::CPosition At;
    unsigned iAssigned = 0;
    bool bReplaces = false;
  };
  /// By position.
  llvm::SmallVector<CEvent, 8> Events;
  /// Of each block with some, the first and the one after the last.
  llvm::DenseMap<unsigned, std::pair<unsigned, unsigned>> OfBlock;
  /// Those whose place can't be told, which reach every read.
  llvm::BitVector Untold;
  /// By the calls that run them.
  llvm::DenseMap<const Stmt *, llvm::SmallVector<unsigned, 1>> MadeBy;
  /// Those to a closure's own copy (copyHolder), which are no events of the
  /// variable, by that closure.
  llvm::DenseMap<const LambdaExpr *, llvm::SmallVector<unsigned, 2>> ToCopyOf;

  llvm::ArrayRef<CEvent> in(unsigned Block) const {
    const auto Found = OfBlock.find(Block);
    if (Found == OfBlock.end())
      return {};
    return llvm::ArrayRef<CEvent>(Events).slice(
        Found->second.first, Found->second.second - Found->second.first);
  }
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

/// The events of \p Variable, a local of \p Function with the order \p Order,
/// by its assignments \p Assigned (assignedTo), the first \p nNamed of them by
/// its own name, worked out once for each variable: both are kept for the unit
/// too.
static const CHeldEvents &eventsOf(const VarDecl *Variable,
                                   llvm::ArrayRef<CAssigned> Assigned,
                                   unsigned nNamed,
                                   const FunctionDecl *Function,
                                   const CBodyOrder &Order,
                                   ASTContext &Context) {
  const auto &Known = astCache<CEventsOfVariables>(Context).Of;
  if (const auto Found = Known.find(Variable); Found != Known.end())
    return *Found->second;
  auto Made = std::make_unique<CHeldEvents>();
  Made->Untold.resize(Assigned.size());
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
        !sitesOf(Assigned[i].Within, Function, Context, Sites, Seen)) {
      Made->Untold.set(i);
      continue;
    }
    for (const Stmt *Site : Sites) {
      const llvm::ArrayRef<CBodyOrder::CPosition> Positions =
          convertedAt(Site, Order, Context);
      if (Positions.empty())
        Made->Untold.set(i);
      Made->MadeBy[Site].push_back(i);
      for (const CBodyOrder::CPosition &Each : Positions)
        Made->Events.push_back({Each, i, false});
    }
  }
  llvm::sort(Made->Events,
             [](const CHeldEvents::CEvent &A, const CHeldEvents::CEvent &B) {
               return std::tie(A.At.Block, A.At.Index, A.iAssigned) <
                      std::tie(B.At.Block, B.At.Index, B.iAssigned);
             });
  for (unsigned i = 0; i < Made->Events.size(); ++i)
    Made->OfBlock.try_emplace(Made->Events[i].At.Block, i, i)
        .first->second.second = i + 1;
  return *(astCache<CEventsOfVariables>(Context).Of[Variable] =
               std::move(Made));
}

void heldValues(const VarDecl *Variable, const Stmt *At, ASTContext &Context,
                llvm::SmallVectorImpl<const Expr *> &Out, const Decl *NotOf) {
  if (!Variable || !Variable->hasLocalStorage())
    return;
  const auto *Function =
      dyn_cast_or_null<FunctionDecl>(Variable->getDeclContext());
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
  llvm::SmallVector<CAssigned, 4> Assigned;
  // (The first of them by the variable's own name.)
  unsigned nNamed = 0;
  if (Bindings) {
    llvm::SmallPtrSet<const VarDecl *, 4> Seen;
    assignedTo(Variable, *Bindings, Assigned, Seen);
    if (const auto Found = Bindings->Assigned.find(Variable);
        Found != Bindings->Assigned.end())
      nNamed = Found->second.size();
  }
  auto Every = [&] {
    if (Init)
      Out.push_back(Init);
    for (const CAssigned &Each : Assigned)
      if (!NotOf || ofAnotherBody(Each, NotOf))
        Out.push_back(Each.Value);
  };
  // (An init capture keeps what an earlier call of the closure left in it.)
  if (Assigned.empty() || !At || !Function || Variable->isInitCapture())
    return Every();
  const CBodyOrder *Order = orderOf(Function, Context);
  if (!Order)
    return Every();

  // Where the variable is read, in the function's own body: \p At, or for one
  // in a closure where the closure runs; where a closure around takes a copy of
  // it, that is what is read.
  llvm::SmallVector<const LambdaExpr *, 4> Around;
  if (!closuresAround(At, Function, Context, Around))
    return Every();
  auto Captures = [&](const LambdaExpr *Lambda, bool bCopy) {
    return llvm::any_of(Lambda->captures(), [&](const LambdaCapture &Each) {
      return Each.capturesVariable() && Each.getCapturedVar() == Variable &&
             (Each.getCaptureKind() == LCK_ByCopy) == bCopy;
    });
  };
  if (const auto *Lambda = dyn_cast<LambdaExpr>(At);
      Lambda && !Captures(Lambda, /*bCopy=*/true))
    Around.insert(Around.begin(), Lambda);
  // (And with it all that is assigned to the copies it is read from, in any run:
  // a closure keeps its copy.)
  llvm::SmallPtrSet<const LambdaExpr *, 2> Copies;
  for (const LambdaExpr *Each : Around)
    if (Captures(Each, /*bCopy=*/true))
      Copies.insert(Each);
  for (unsigned i = Around.size(); i-- > 0;)
    if (Captures(Around[i], /*bCopy=*/true)) {
      At = Around[i];
      Around.erase(Around.begin(), Around.begin() + i + 1);
      break;
    }
  llvm::SmallVector<const Stmt *, 4> Reads;
  if (Around.empty())
    Reads.push_back(At);
  else {
    llvm::SmallPtrSet<const CXXRecordDecl *, 4> Seen;
    if (!sitesOf(Around.front(), Function, Context, Reads, Seen))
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

  const CHeldEvents &Events =
      eventsOf(Variable, Assigned, nNamed, Function, *Order, Context);
  llvm::BitVector Reaches = Events.Untold;
  // (Through a parameter it is lent to it isn't told which copy: by all.)
  for (const LambdaExpr *Each : Copies) {
    if (const auto Found = Events.ToCopyOf.find(Each);
        Found != Events.ToCopyOf.end())
      for (const unsigned iAssigned : Found->second)
        Reaches.set(iAssigned);
    Reaches.set(nNamed, Assigned.size());
  }
  // (Made and read in what one call runs: in either order.)
  for (const Stmt *Each : Reads)
    if (const auto Found = Events.MadeBy.find(Each);
        Found != Events.MadeBy.end())
      for (const unsigned iAssigned : Found->second)
        Reaches.set(iAssigned);
  // Back from there to what replaces it, or to the entry.
  bool bEntry = false;
  auto Within = [&](unsigned Block, unsigned Limit) {
    const llvm::ArrayRef<CHeldEvents::CEvent> In = Events.in(Block);
    const auto *End = llvm::partition_point(
        In, [&](const CHeldEvents::CEvent &Each) {
          return Each.At.Index < Limit;
        });
    for (const CHeldEvents::CEvent &Each :
         llvm::reverse(llvm::make_range(In.begin(), End))) {
      Reaches.set(Each.iAssigned);
      if (Each.bReplaces)
        return true;
    }
    return false;
  };
  llvm::SmallVector<unsigned, 16> Work;
  llvm::BitVector Searched(Order->Before.size());
  llvm::BitVector Passed(Order->Before.size());
  llvm::SmallVector<unsigned, 4> Thrown;
  auto Before = [&](unsigned Block) {
    if (Block == 0)
      bEntry = true;
    for (const auto &[Predecessor, bException] : Order->Before[Block]) {
      // (Thrown anywhere in the block.)
      if (bException)
        for (const CHeldEvents::CEvent &Each : Events.in(Predecessor))
          Reaches.set(Each.iAssigned);
      if (bException && !Passed.test(Predecessor)) {
        // (Also before its first assignment.)
        Passed.set(Predecessor);
        Thrown.push_back(Predecessor);
      }
      if (!Searched.test(Predecessor))
        Work.push_back(Predecessor);
    }
  };
  for (const CBodyOrder::CPosition &Each : From)
    if (!Within(Each.Block, Each.Index) && !Passed.test(Each.Block)) {
      Passed.set(Each.Block);
      Before(Each.Block);
    }
  while (!Work.empty() || !Thrown.empty()) {
    if (!Thrown.empty()) {
      Before(Thrown.pop_back_val());
      continue;
    }
    const unsigned Block = Work.pop_back_val();
    if (Searched.test(Block))
      continue;
    Searched.set(Block);
    if (!Within(Block, Order->Sizes[Block]) && !Passed.test(Block)) {
      Passed.set(Block);
      Before(Block);
    }
  }
  if (Init && bEntry)
    Out.push_back(Init);
  for (const unsigned i : Reaches.set_bits())
    if (!NotOf || ofAnotherBody(Assigned[i], NotOf))
      Out.push_back(Assigned[i].Value);
}

void valuesAssignedIn(const VarDecl *Variable, const FunctionDecl *Function,
                      ASTContext &Context,
                      llvm::SmallVectorImpl<const Expr *> &Out) {
  const CBodyBindings *Bindings = bindingsOfVariable(Variable, Context);
  if (!Bindings || !Function->getBody())
    return;
  llvm::SmallVector<CAssigned, 4> Assigned;
  llvm::SmallPtrSet<const VarDecl *, 4> Seen;
  assignedTo(Variable, *Bindings, Assigned, Seen);
  for (const CAssigned &Each : Assigned)
    Out.push_back(Each.Value);
}

bool assignedInAnotherBody(const VarDecl *Variable, const Decl *Owner,
                           ASTContext &Context) {
  if (!Variable->hasLocalStorage() ||
      dyn_cast<Decl>(Variable->getDeclContext()) != Owner ||
      Variable->getType()->isReferenceType())
    return false;
  const CBodyBindings *Bindings = bindingsOfVariable(Variable, Context);
  if (!Bindings)
    return false;
  llvm::SmallVector<CAssigned, 4> Assigned;
  llvm::SmallPtrSet<const VarDecl *, 4> Seen;
  assignedTo(Variable, *Bindings, Assigned, Seen);
  // (Not to the copy a closure has of it.)
  const auto Found = Bindings->Assigned.find(Variable);
  const unsigned nNamed =
      Found == Bindings->Assigned.end() ? 0 : Found->second.size();
  for (unsigned i = 0; i < Assigned.size(); ++i)
    if (ofAnotherBody(Assigned[i], Owner) &&
        (i >= nNamed || !copyHolder(Assigned[i].Within, Variable, Context)))
      return true;
  return false;
}

void returnedValues(const FunctionDecl *Function,
                    llvm::SmallVectorImpl<const Expr *> &Out) {
  llvm::SmallVector<const Stmt *, 32> Work;
  if (Function && Function->getBody())
    Work.push_back(Function->getBody());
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

/// Whether every value a closure's returns give is one the bindings tell
/// (EClosureGives::Bound): a walk that proves it, and says no to what it
/// doesn't know.
struct CToldValues {
  ASTContext &Context;
  llvm::DenseSet<
      std::pair<llvm::PointerIntPair<const Expr *, 1, bool>, const CallExpr *>>
      Asked = {};

  /// Whether nothing in \p Value names a local of a body: what it gives can't
  /// come from one.
  static bool namesNoLocal(const Expr *Value) {
    llvm::SmallVector<const Stmt *, 16> Work{Value};
    llvm::SmallPtrSet<const Stmt *, 16> Seen;
    while (!Work.empty()) {
      const Stmt *Each = Work.pop_back_val();
      if (!Each || !Seen.insert(Each).second)
        continue;
      if (isa<LambdaExpr, BlockExpr, StmtExpr, OpaqueValueExpr>(Each))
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
  bool value(const Expr *Value, bool bPlace, const CClosureCall *Through) {
    if (!Value)
      return false;
    if (!Asked.insert({{Value, bPlace}, Through ? Through->Site : nullptr})
             .second)
      return true;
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
        Value = Stepped;
        continue;
      }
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
      return value(Either->getTrueExpr(), bPlace, Through) &&
             value(Either->getFalseExpr(), bPlace, Through);
    if (const auto *Call = dyn_cast<CallExpr>(Value))
      return call(Call);
    const auto *Name = dyn_cast<DeclRefExpr>(Value);
    const auto *Variable = Name ? dyn_cast<VarDecl>(Name->getDecl()) : nullptr;
    if (!Variable)
      return false;
    if (Variable->getType()->isArrayType())
      bPlace = true;
    const bool bReference = Variable->getType()->isReferenceType();
    if (bPlace && !bReference)
      return true;
    if (!Variable->getType()->isPointerType() && !bReference)
      return !canReferBack(Variable->getType(), Context);
    llvm::SmallVector<const Expr *, 4> Values;
    if (const auto *Parameter = dyn_cast<ParmVarDecl>(Variable)) {
      const auto *Of =
          dyn_cast_or_null<CXXMethodDecl>(Parameter->getDeclContext());
      // (Of a function, what its caller gave: judged by its declaration.)
      if (!Of || !Of->getParent()->isLambda() ||
          !closureInPlace(Of->getParent(), Context))
        return true;
      if (Through && Through->Site) {
        const Expr *Given = argumentOf(*Through, Parameter);
        return Given && value(Given, bReference && bPlace, nullptr);
      }
      for (const CClosureCall &Call : closureCalls(Of->getParent(), Context))
        if (!argumentOf(Call, Parameter))
          return false;
    }
    heldValues(Variable, Value, Context, Values);
    return !Values.empty() && llvm::all_of(Values, [&](const Expr *Each) {
      return value(Each, bReference && bPlace, nullptr);
    });
  }

  bool call(const CallExpr *Call) {
    CClosureCall Inner;
    if (const CXXMethodDecl *Operator = resultOfClosure(Call, Context, Inner))
      return returned(Operator, &Inner);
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
      if (!namesNoLocal(Call->getArg(k)) &&
          !givesNothingBack(Callee, k + (bObject ? 1 : 0)))
        return false;
    }
    return true;
  }

  bool returned(const CXXMethodDecl *Operator, const CClosureCall *Through) {
    const QualType Type = Operator->getReturnType();
    const bool bView = Type->isReferenceType() || Type->isPointerType();
    if (!bView && !canReferBack(Type, Context))
      return true;
    llvm::SmallVector<const Expr *, 2> Returned;
    returnedValues(Operator, Returned);
    return llvm::all_of(Returned, [&](const Expr *Each) {
      return bView ? value(Each, Type->isReferenceType(), Through)
                   : object(Each);
    });
  }
};
} // namespace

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
  const DeclContext *Around = Variable->getParentFunctionOrMethod();
  const auto *Function = dyn_cast_or_null<FunctionDecl>(Around);
  if (!Function || !Function->getBody())
    return false;
  TraversalKindScope AsIs(Context, TK_AsIs);
  llvm::SmallVector<std::pair<const Stmt *, const LambdaExpr *>, 32> Work{
      {Function->getBody(), nullptr}};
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
          astCache<CGivesOfClosures>(Context).Of.try_emplace(
              Operator, EClosureGives::Any);
      !bNew)
    return Found->second;
  EClosureGives Gives = EClosureGives::Any;
  if (CToldValues{Context}.returned(Operator, nullptr))
    Gives = EClosureGives::Bound;
  else {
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
  astCache<CGivesOfClosures>(Context).Of[Operator] = Gives;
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
/// What one query of designatedVariables asked already: of a value, as a place
/// or as what it holds, in which call.
struct CDesignationsAsked
    : llvm::DenseSet<std::pair<llvm::PointerIntPair<const Expr *, 1, bool>,
                               const CallExpr *>> {
  /// The variables that were found as places, and the pointer parameters that
  /// were found for what they point to.
  llvm::SmallPtrSet<const VarDecl *, 4> Places;
  llvm::SmallPtrSet<const VarDecl *, 4> PointedTo;
  /// Whether what a function gives by declaration of its object or an argument
  /// was gone through.
  bool bPart = false;
};
} // namespace

static void designatedVariables(const Expr *Value, bool bPlace,
                                ASTContext &Context,
                                llvm::SmallVectorImpl<const VarDecl *> &Out,
                                const CClosureCall *Through,
                                CDesignationsAsked &Asked, bool &bUntold) {
  if (!Value ||
      !Asked.insert({{Value, bPlace}, Through ? Through->Site : nullptr})
           .second)
    return;
  auto Add = [&](const VarDecl *Variable) {
    if (!llvm::is_contained(Out, Variable))
      Out.push_back(Variable);
  };
  // What it designates isn't told by the names in it.
  auto Untold = [&] { bUntold = true; };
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
    designatedVariables(Either->getTrueExpr(), bPlace, Context, Out, Through,
                        Asked, bUntold);
    designatedVariables(Either->getFalseExpr(), bPlace, Context, Out, Through,
                        Asked, bUntold);
    return;
  }
  if (const auto *Comma = dyn_cast<BinaryOperator>(Value)) {
    if (Comma->getOpcode() == BO_Comma)
      return designatedVariables(Comma->getRHS(), bPlace, Context, Out, Through,
                                 Asked, bUntold);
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
      if (returnsPartOfObject(Callee)) {
        const Expr *Object = Named ? Named->getImplicitObjectArgument()
                             : bObjectFirst && Call->getNumArgs() > 0
                                 ? Call->getArg(0)
                                 : nullptr;
        if (Object) {
          bDeclared = true;
          designatedVariables(Object, !Object->getType()->isPointerType(),
                              Context, Out, Through, Asked, bUntold);
        }
      }
      for (unsigned i = 0; i < Callee->getNumParams(); ++i) {
        const unsigned iArgument = i + (bObjectFirst ? 1 : 0);
        if (iArgument >= Call->getNumArgs() ||
            !resultRefersToParameter(Callee, i))
          continue;
        const QualType Type = Callee->getParamDecl(i)->getType();
        bDeclared = true;
        if (Type->isReferenceType() || Type->isPointerType())
          designatedVariables(Call->getArg(iArgument), Type->isReferenceType(),
                              Context, Out, Through, Asked, bUntold);
        else
          Untold();
      }
      if (bDeclared) {
        Asked.bPart = true;
        return;
      }
    }
    if (!Operator || (!Operator->getReturnType()->isReferenceType() &&
                      !Operator->getReturnType()->isPointerType()))
      return Untold();
    llvm::SmallVector<const Expr *, 2> Returned;
    returnedValues(Operator, Returned);
    for (const Expr *Each : Returned)
      designatedVariables(Each, Operator->getReturnType()->isReferenceType(),
                          Context, Out, &Inner, Asked, bUntold);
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
    Asked.Places.insert(Variable);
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
      Asked.PointedTo.insert(Variable);
    return Add(Variable);
  }
  if (Parameter && Through && Through->Site) {
    // (Of the call asked about, what that gives.)
    if (const Expr *Given = argumentOf(*Through, Parameter))
      return designatedVariables(Given, bReference && bPlace, Context, Out,
                                 nullptr, Asked, bUntold);
    return Untold();
  }
  llvm::SmallVector<const Expr *, 4> Values;
  // (A variable that isn't a local of a function holds what anyone stored.)
  heldValues(Variable, Value, Context, Values);
  if (Values.empty())
    Untold();
  for (const Expr *Each : Values)
    designatedVariables(Each, bReference && bPlace, Context, Out, nullptr,
                        Asked, bUntold);
}

void designatedVariables(const Expr *Value, bool bPlace, ASTContext &Context,
                         llvm::SmallVectorImpl<const VarDecl *> &Out,
                         bool *pUntold,
                         llvm::SmallPtrSetImpl<const VarDecl *> *pPointedTo,
                         bool *pPart) {
  CDesignationsAsked Asked;
  bool bUntold = false;
  designatedVariables(Value, bPlace, Context, Out, nullptr, Asked, bUntold);
  if (pUntold)
    *pUntold = bUntold;
  if (pPart)
    *pPart = Asked.bPart;
  if (pPointedTo)
    for (const VarDecl *Each : Asked.PointedTo)
      if (!Asked.Places.contains(Each))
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
    while (At) {
      const auto *Method = dyn_cast<CXXMethodDecl>(At);
      if (isa<FunctionDecl>(At) && !(Method && Method->getParent()->isLambda()))
        return At;
      At = At->getParent();
    }
    return nullptr;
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
  const auto *At = dyn_cast_or_null<FunctionDecl>(Owner);
  if (!At || dyn_cast<DeclContext>(At) == Declared)
    return false;
  for (const DeclContext *Each = dyn_cast<DeclContext>(At); Each;) {
    if (Each == Declared)
      return true;
    if (const auto *Block = dyn_cast<BlockDecl>(Each)) {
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
