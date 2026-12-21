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
  /// Whether the body has a label: control can come from anywhere.
  bool bLabels = false;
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

/// \p Each and what is evaluated in it, for a walk: the children, a closure's
/// captures and bodies, a block's body.
static void pushEvaluated(const Stmt *Each,
                          llvm::SmallVectorImpl<const Stmt *> &Work) {
  if (const auto *Lambda = dyn_cast<LambdaExpr>(Each)) {
    for (const Expr *Init : Lambda->capture_inits())
      Work.push_back(Init);
    bodiesOf(Lambda, Work);
    return;
  }
  for (const Stmt *Child : childrenOnce(Each))
    Work.push_back(Child);
  if (const auto *Block = dyn_cast<BlockExpr>(Each))
    Work.push_back(Block->getBody());
}

const Expr *withoutKeeping(const Expr *Value) {
  for (int Depth = 0; Value && Depth < 24; ++Depth) {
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

/// Records what \p Each, a call, runs.
static void recordCall(const CallExpr *Each, CBodyBindings &Into) {
  auto Arguments = [&](unsigned First) {
    return llvm::SmallVector<const Expr *, 4>(
        Each->getArgs() + First, Each->getArgs() + Each->getNumArgs());
  };
  const FunctionDecl *Callee = Each->getDirectCallee();
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
  if (Method && Method->getOverloadedOperator() == OO_Call &&
      Method->getParent()->isLambda()) {
    const unsigned First = isa<CXXMemberCallExpr>(Each) ? 0 : 1;
    if (Each->getNumArgs() < First)
      return;
    Into.Calls[Method->getParent()].push_back({Each, Arguments(First), true});
    // What is lent to a reference parameter can be written through it.
    for (unsigned k = First; k < Each->getNumArgs(); ++k) {
      const unsigned i =
          k - First + (Method->isExplicitObjectMemberFunction() ? 1 : 0);
      if (i >= Method->getNumParams())
        break;
      const ParmVarDecl *Parameter = Method->getParamDecl(i);
      const QualType Type = Parameter->getType();
      if (Type->isReferenceType() &&
          !Type.getNonReferenceType().isConstQualified())
        if (const VarDecl *Lent = variableNamed(Each->getArg(k)))
          Into.Lent[Lent].push_back(Parameter);
    }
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
    if (givesCallableResult(Callee, k - Offset, Operator))
      Into.Calls[Closure].push_back({Each, Arguments(k + 1), true});
    else if (k - Offset < Callee->getNumParams() &&
             (runsInPlaceParameter(Callee, k - Offset) ||
              runsToCompletionParameter(Callee, k - Offset) ||
              runsBeforeCompletionParameter(Callee, k - Offset)))
      Into.Calls[Closure].push_back({Each, {}, false});
  }
}

static const CBodyBindings &bindingsOf(const Stmt *Body, ASTContext &Context) {
  auto &All = astCache<CBindingsOfBodies>(Context).Of;
  if (const auto Found = All.find(Body); Found != All.end())
    return *Found->second;
  auto Bindings = std::make_unique<CBodyBindings>();
  llvm::SmallVector<const Stmt *, 32> Work{Body};
  llvm::SmallPtrSet<const Stmt *, 32> Seen;
  while (!Work.empty()) {
    const Stmt *Each = Work.pop_back_val();
    if (!Each || !Seen.insert(Each).second)
      continue;
    if (isa<LabelStmt>(Each))
      Bindings->bLabels = true;
    if (const auto *Call = dyn_cast<CallExpr>(Each)) {
      if (const auto *Assign = dyn_cast<CXXOperatorCallExpr>(Call);
          Assign && Assign->getOperator() == OO_Equal &&
          Assign->getNumArgs() == 2)
        if (const VarDecl *Into = variableNamed(Assign->getArg(0)))
          Bindings->Assigned[Into].push_back({Assign->getArg(1), Assign});
      recordCall(Call, *Bindings);
    } else if (const auto *Assign = dyn_cast<BinaryOperator>(Each);
               Assign && Assign->getOpcode() == BO_Assign)
      if (const VarDecl *Into = variableNamed(Assign->getLHS()))
        Bindings->Assigned[Into].push_back({Assign->getRHS(), Assign});
    pushEvaluated(Each, Work);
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

void heldValues(const VarDecl *Variable, const Stmt *At, ASTContext &Context,
                llvm::SmallVectorImpl<const Expr *> &Out) {
  if (!Variable || !Variable->hasLocalStorage())
    return;
  if (const auto *Parameter = dyn_cast<ParmVarDecl>(Variable)) {
    const auto *Operator =
        dyn_cast_or_null<CXXMethodDecl>(Parameter->getDeclContext());
    if (Operator && Operator->getParent()->isLambda())
      for (const CClosureCall &Call :
           closureCalls(Operator->getParent(), Context))
        if (const Expr *Given = argumentOf(Call, Parameter))
          Out.push_back(Given);
  }
  const Expr *Init = isa<ParmVarDecl>(Variable) ? nullptr : Variable->getInit();
  const CBodyBindings *Bindings = Variable->getType()->isReferenceType()
                                      ? nullptr
                                      : bindingsOfVariable(Variable, Context);
  llvm::SmallVector<CAssigned, 4> Assigned;
  if (Bindings) {
    llvm::SmallPtrSet<const VarDecl *, 4> Seen;
    assignedTo(Variable, *Bindings, Assigned, Seen);
  }
  if (Assigned.empty()) {
    if (Init)
      Out.push_back(Init);
    return;
  }
  // The statements \p At is in, inside the scope of the variable, and whether
  // what is written after it can run before it (a loop, a closure that is
  // called later).
  const SourceManager &SM = Context.getSourceManager();
  TraversalKindScope AsIs(Context, TK_AsIs);
  llvm::SmallPtrSet<const Stmt *, 16> Around;
  bool bLater = !At || Bindings->bLabels;
  for (const Stmt *Each = At; Each;) {
    if (isa<LambdaExpr, BlockExpr, WhileStmt, DoStmt, ForStmt, CXXForRangeStmt>(
            Each))
      bLater = true;
    if (isa<CompoundStmt>(Each))
      Around.insert(Each);
    const auto Parents = parentsOf(Context, *Each);
    if (Parents.size() != 1) {
      bLater = true;
      break;
    }
    if (const auto *Declared = Parents[0].get<Decl>()) {
      // (The initializer of a variable of the body; a call operator's body.)
      if (isa<FunctionDecl>(Declared))
        bLater = true;
      const auto Above = parentsOf(Context, *Declared);
      Each = Above.size() == 1 ? Above[0].get<Stmt>() : nullptr;
      continue;
    }
    Each = Parents[0].get<Stmt>();
  }
  // The assignment every way to \p At passes last: a statement of a block
  // around it, before it.
  const Expr *Last = nullptr;
  if (At && !Bindings->bLabels)
    for (const CAssigned &Each : Assigned) {
      if (!SM.isBeforeInTranslationUnit(Each.At->getBeginLoc(),
                                        At->getBeginLoc()))
        continue;
      const Stmt *Above = Each.At;
      for (int Depth = 0; Depth < 4; ++Depth) {
        const auto Parents = parentsOf(Context, *Above);
        Above = Parents.size() == 1 ? Parents[0].get<Stmt>() : nullptr;
        if (!isa_and_nonnull<ExprWithCleanups>(Above))
          break;
      }
      if (isa_and_nonnull<CompoundStmt>(Above) && Around.contains(Above) &&
          (!Last || SM.isBeforeInTranslationUnit(Last->getBeginLoc(),
                                                 Each.At->getBeginLoc())))
        Last = Each.At;
    }
  if (Init && !Last)
    Out.push_back(Init);
  for (const CAssigned &Each : Assigned) {
    if (Last && Each.At != Last &&
        SM.isBeforeInTranslationUnit(Each.At->getBeginLoc(),
                                     Last->getBeginLoc()))
      continue;
    if (!bLater && !SM.isBeforeInTranslationUnit(Each.At->getBeginLoc(),
                                                 At->getBeginLoc()))
      continue;
    Out.push_back(Each.Value);
  }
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
    const unsigned First = isa<CXXMemberCallExpr>(Call) ? 0 : 1;
    if (Call->getNumArgs() < First)
      return nullptr;
    Through = {Call,
               llvm::SmallVector<const Expr *, 4>(Call->getArgs() + First,
                                                  Call->getArgs() +
                                                      Call->getNumArgs()),
               true};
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
               true};
    return Operator;
  }
  return nullptr;
}

void designatedVariables(const Expr *Value, bool bPlace, ASTContext &Context,
                         llvm::SmallVectorImpl<const VarDecl *> &Out,
                         const CClosureCall *Through, unsigned Depth) {
  if (!Value || Depth > 8)
    return;
  auto Add = [&](const VarDecl *Variable) {
    if (!llvm::is_contained(Out, Variable))
      Out.push_back(Variable);
  };
  for (int Steps = 0; Steps < 24; ++Steps) {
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
            return;
          Value = Address->getSubExpr();
          continue;
        }
        bPlace = false;
        continue;
      }
      return;
    }
    // A part held by value of the object it is named on.
    if (const auto *Member = dyn_cast<MemberExpr>(Value)) {
      if (!bPlace || !isa<FieldDecl>(Member->getMemberDecl()) ||
          Member->getMemberDecl()->getType()->isReferenceType())
        return;
      bPlace = !Member->isArrow();
      Value = Member->getBase();
      continue;
    }
    if (const auto *Subscript = dyn_cast<ArraySubscriptExpr>(Value)) {
      if (!bPlace)
        return;
      const Expr *Array = Subscript->getBase()->IgnoreParenImpCasts();
      bPlace = Array->getType()->isArrayType();
      Value = Array;
      continue;
    }
    break;
  }
  if (const auto *Either = dyn_cast<AbstractConditionalOperator>(Value)) {
    designatedVariables(Either->getTrueExpr(), bPlace, Context, Out, Through,
                        Depth + 1);
    designatedVariables(Either->getFalseExpr(), bPlace, Context, Out, Through,
                        Depth + 1);
    return;
  }
  if (const auto *Call = dyn_cast<CallExpr>(Value)) {
    CClosureCall Inner;
    const CXXMethodDecl *Operator = resultOfClosure(Call, Context, Inner);
    if (!Operator || (!Operator->getReturnType()->isReferenceType() &&
                      !Operator->getReturnType()->isPointerType()))
      return;
    llvm::SmallVector<const Expr *, 2> Returned;
    returnedValues(Operator, Returned);
    for (const Expr *Each : Returned)
      designatedVariables(Each, Operator->getReturnType()->isReferenceType(),
                          Context, Out, &Inner, Depth + 1);
    return;
  }
  const auto *Name = dyn_cast<DeclRefExpr>(Value);
  const auto *Variable = Name ? dyn_cast<VarDecl>(Name->getDecl()) : nullptr;
  if (!Variable)
    return;
  // An array decays to its own address.
  if (Variable->getType()->isArrayType())
    bPlace = true;
  const bool bReference = Variable->getType()->isReferenceType();
  const bool bPointer = Variable->getType()->isPointerType();
  if (bPlace && !bReference)
    return Add(Variable);
  if (!bPlace && !bPointer && !bReference)
    return;
  // What a reference is bound to, what a pointer holds.
  const auto *Parameter = dyn_cast<ParmVarDecl>(Variable);
  const auto *Of =
      Parameter ? dyn_cast_or_null<CXXMethodDecl>(Parameter->getDeclContext())
                : nullptr;
  if (Parameter && !(Of && Of->getParent()->isLambda() &&
                     closureInPlace(Of->getParent(), Context)))
    return Add(Variable);
  if (Parameter && Through && Through->Site) {
    // (Of the call asked about, what that gives.)
    if (const Expr *Given = argumentOf(*Through, Parameter))
      designatedVariables(Given, bReference && bPlace, Context, Out, nullptr,
                          Depth + 1);
    return;
  }
  llvm::SmallVector<const Expr *, 4> Values;
  heldValues(Variable, Value, Context, Values);
  for (const Expr *Each : Values)
    designatedVariables(Each, bReference && bPlace, Context, Out, nullptr,
                        Depth + 1);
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
