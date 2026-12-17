//===--- AnnotationVerifier.cpp - clang-tidy ------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// The closed list of VERIFY-GRAMMAR.md A, one body at a time, and the body
// facts and declaration helpers of lists B, C and E that the new engine and
// the crediting checks still ask. Each function of the verification answers
// one question of the list and returns "accepted" only on a line of it; every
// other path reports.
//
//===----------------------------------------------------------------------===//

#include "AnnotationVerifier.h"
#include "ASTSnapshot.h"
#include "ActorAnnotations.h"
#include "CheckedAccess.h"
#include "CoroutineUtils.h"
#include "MalterlibOptions.h"
#include "NamingUtils.h"
#include "StorageModel.h"
#include "ValueFlow.h"
#include "clang/AST/CXXInheritance.h"
#include "clang/AST/ExprCXX.h"
#include "clang/AST/StmtCXX.h"
#include "clang/Basic/Builtins.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/ScopeExit.h"
#include "llvm/Support/SaveAndRestore.h"
#include <memory>

namespace clang::tidy::malterlib {

using CNode = DynTypedNode;

const CXXRecordDecl *madeClassOf(const FieldDecl *Field) {
  const RecordDecl *Record = Field->getParent();
  while (Record->isAnonymousStructOrUnion())
    if (const auto *Outer = dyn_cast<RecordDecl>(Record->getParent()))
      Record = Outer;
    else
      break;
  const auto *Class = dyn_cast<CXXRecordDecl>(Record);
  return Class ? Class->getCanonicalDecl() : nullptr;
}

/// The names of the callees an unresolved call can call, of a template.
static llvm::SmallVector<const FunctionDecl *, 4>
candidatesOf(const Expr *Callee) {
  llvm::SmallVector<const FunctionDecl *, 4> Candidates;
  if (const auto *Overloads =
          dyn_cast_or_null<OverloadExpr>(Callee ? Callee->IgnoreParenImpCasts()
                                                : nullptr))
    for (const NamedDecl *Each : Overloads->decls())
      if (const FunctionDecl *Function =
              Each->getUnderlyingDecl()->getAsFunction())
        Candidates.push_back(Function);
  return Candidates;
}

/// Whether \p Function is a move or a forward of the MoveFunctions or
/// ForwardFunctions options: a free function of the standard library or of
/// Malterlib's namespace, NMib, of a name they list.
bool isListedMoveOrForward(const FunctionDecl *Function) {
  if (isa<CXXMethodDecl>(Function) || !Function->getIdentifier() ||
      !isMoveOrForwardFunction(identifierTextOf(Function)))
    return false;
  if (Function->isInStdNamespace())
    return true;
  for (const DeclContext *Context = Function->getDeclContext(); Context;
       Context = Context->getParent())
    if (const auto *Namespace = dyn_cast<NamespaceDecl>(Context);
        Namespace && Namespace->getIdentifier() &&
        Namespace->getName() == "NMib")
      return true;
  return false;
}

bool isRecognisedMoveOrForward(const CallExpr *Call) {
  if (!Call || Call->getNumArgs() != 1 || isa<CXXOperatorCallExpr>(Call) ||
      isa<CXXMemberCallExpr>(Call))
    return false;
  if (const FunctionDecl *Callee = Call->getDirectCallee()) {
    switch (Callee->getBuiltinID()) {
    case Builtin::BImove:
    case Builtin::BIforward:
    case Builtin::BImove_if_noexcept:
    case Builtin::BIforward_like:
    case Builtin::BIas_const:
      return true;
    default:
      break;
    }
    return isListedMoveOrForward(Callee);
  }
  // Of a template, by the names it can call.
  const auto Candidates = candidatesOf(Call->getCallee());
  return !Candidates.empty() && llvm::all_of(Candidates, isListedMoveOrForward);
}

/// Whether \p Call takes the address of its argument as clang knows it,
/// `std::addressof` and `__builtin_addressof`.

/// Whether \p Cast, written, only adds const or converts to a base.
static bool keepsOrAddsConst(const ExplicitCastExpr *Cast,
                             const ASTContext &Context) {
  switch (Cast->getCastKind()) {
  case CK_DerivedToBase:
  case CK_UncheckedDerivedToBase:
    return true;
  case CK_NoOp: {
    // Not to an rvalue reference, which only a recognised move may give.
    if (Cast->getType()->isRValueReferenceType() ||
        (Cast->isXValue() && !Cast->getType()->isReferenceType()))
      return false;
    auto Referent = [](QualType Type) {
      return Type->isPointerType() ? Type->getPointeeType()
                                   : Type.getNonReferenceType();
    };
    const QualType To = Referent(Cast->getType());
    const QualType From = Referent(Cast->getSubExpr()->getType());
    return Context.hasSameUnqualifiedType(To, From) &&
           To.isAtLeastAsQualifiedAs(From, Context);
  }
  default:
    return false;
  }
}

//===----------------------------------------------------------------------===//
// One body, as written
//===----------------------------------------------------------------------===//

namespace {

/// The nodes of one body as written (CBody::add), each with the one parent it
/// has in it: a function's member initializers and body, also of the lambdas
/// it makes, or the initializer of a member or a variable. The parent of the
/// initializer of a variable is the variable.
class CBody {
public:
  CBody(const Decl *Root, ASTContext &Context);

  CNode parentOf(const Stmt *S) const {
    const auto It = Parents.find(S);
    return It == Parents.end() ? CNode() : It->second;
  }
  llvm::ArrayRef<const DeclRefExpr *> refs(const ValueDecl *D) const {
    const auto It = Refs.find(D);
    return It == Refs.end() ? llvm::ArrayRef<const DeclRefExpr *>()
                            : llvm::ArrayRef<const DeclRefExpr *>(It->second);
  }
  /// The statement a variable is declared in.
  const Stmt *declaredIn(const VarDecl *Variable) const {
    return DeclaredIn.lookup(Variable);
  }
  /// The capture of the lambda whose initializer \p Init is.
  const LambdaCapture *captureOf(const Expr *Init) const {
    return Captures.lookup(Init);
  }
  /// The innermost function \p S is in: a lambda's call operator, or the
  /// root's function.
  const FunctionDecl *functionOf(const Stmt *S) const;
  /// The closures whose body \p S is in, innermost first, up to the root:
  /// lambdas and Objective-C blocks, each a LambdaExpr or a BlockExpr. A block
  /// is a closure that leaves, never called in place (round 337).
  llvm::SmallVector<const Expr *, 2> closuresAround(const Stmt *S) const;
  /// The closures around \p S inside the scope of \p Local: the walk outward
  /// stops at the closure whose body declares it (round 334).
  llvm::SmallVector<const Expr *, 2> closuresAround(const Stmt *S,
                                                    const VarDecl *Local) const;
  /// The lambdas of closuresAround.
  llvm::SmallVector<const LambdaExpr *, 2> lambdasAround(const Stmt *S) const {
    llvm::SmallVector<const LambdaExpr *, 2> Lambdas;
    for (const Expr *Closure : closuresAround(S))
      if (const auto *Lambda = dyn_cast<LambdaExpr>(Closure))
        Lambdas.push_back(Lambda);
    return Lambdas;
  }
  /// The outermost closure that leaves around \p Ref, a use of a variable
  /// declared outside it: the one that captures it (round 337).
  const Expr *leavingCapture(const DeclRefExpr *Ref) const;
  /// Whether \p Lambda is called where it is made.
  bool calledInPlace(const LambdaExpr *Lambda) const;
  /// Whether \p S isn't evaluated: in `sizeof`, `noexcept`, a `typeid` of
  /// what isn't polymorphic, or a requires expression.
  bool unevaluated(const Stmt *S) const;
  /// The first place in the body that makes \p Local untracked (\p
  /// isTrackedLocal), and whether anything assigns or steps it.
  const Stmt *untracking(const VarDecl *Local) const;
  bool assigned(const VarDecl *Local) const;

  const Decl *Root;
  ASTContext &Context;

private:
  void add(const Stmt *S, CNode Parent);
  /// The size expressions of the variable-length arrays in \p Type,
  /// wherever they are in it (behind a pointer, a reference, `__typeof__`,
  /// an array, a function's parameters or result), each a child of \p S:
  /// evaluated code (round 341).
  void addTypeSizes(QualType Type, const Stmt *S, int Depth = 0);
  /// The (type, statement) pairs addTypeSizes has seen (round 361).
  llvm::DenseSet<std::pair<const void *, const Stmt *>> SizedTypes;
  void addVariable(const VarDecl *Variable, const Stmt *In);
  void localFacts(const VarDecl *Local) const;

  llvm::DenseMap<const Stmt *, CNode> Parents;
  llvm::DenseMap<const ValueDecl *, llvm::SmallVector<const DeclRefExpr *, 4>>
      Refs;
  llvm::DenseMap<const VarDecl *, const Stmt *> DeclaredIn;
  llvm::DenseMap<const Expr *, const LambdaCapture *> Captures;
  struct CLocalFacts {
    const Stmt *Untracking = nullptr;
    bool Assigned = false;
  };
  mutable llvm::DenseMap<const VarDecl *, CLocalFacts> Facts;
};

// The bodies of the translation unit, each made once (bodyOf), until the
// traversal reaches another outermost function definition
// (releaseFunctionFacts) or the translation unit is done (releaseAstFacts):
// what is asked of a body after that is made again, the same.
struct CBodies {
  uint64_t AST = 0;
  llvm::DenseMap<const Decl *, std::unique_ptr<CBody>> Of;
  CBodies() {
    addAstFactsRelease(
        +[](void *Kept) {
          auto *Bodies = static_cast<CBodies *>(Kept);
          Bodies->AST = 0;
          Bodies->Of = decltype(Bodies->Of)();
        },
        this);
    addFunctionFactsRelease(
        +[](void *Kept) {
          auto *Bodies = static_cast<CBodies *>(Kept);
          Bodies->Of = decltype(Bodies->Of)();
        },
        this);
  }
};
thread_local CBodies s_Bodies;

} // namespace

static const CBody &bodyOf(const Decl *Root, ASTContext &Context) {
  CBodies &Bodies = s_Bodies;
  if (const uint64_t AST = astIdentity(Context); Bodies.AST != AST) {
    Bodies.AST = AST;
    Bodies.Of = decltype(Bodies.Of)();
  }
  std::unique_ptr<CBody> &Body = Bodies.Of[Root];
  if (!Body)
    Body = std::make_unique<CBody>(Root, Context);
  return *Body;
}

CBody::CBody(const Decl *Root, ASTContext &Context)
    : Root(Root), Context(Context) {
  const CNode Top = CNode::create(*Root);
  if (const auto *Function = dyn_cast<FunctionDecl>(Root)) {
    if (const auto *Constructor = dyn_cast<CXXConstructorDecl>(Function))
      for (const CXXCtorInitializer *Initializer : Constructor->inits())
        if (Initializer->isWritten() && Initializer->getInit())
          add(Initializer->getInit(), CNode::create(*Initializer));
    add(Function->getBody(), Top);
  } else if (const auto *Method = dyn_cast<ObjCMethodDecl>(Root))
    // An Objective-C method, a body like a function's (round 341).
    add(Method->getBody(), Top);
  else if (const auto *Field = dyn_cast<FieldDecl>(Root))
    add(Field->getInClassInitializer(), Top);
  else if (const auto *Parameter = dyn_cast<ParmVarDecl>(Root))
    add(Parameter->hasUninstantiatedDefaultArg() ? nullptr
                                                 : Parameter->getDefaultArg(),
        Top);
  else if (const auto *Variable = dyn_cast<VarDecl>(Root))
    add(Variable->getInit(), Top);
}

void CBody::addVariable(const VarDecl *Variable, const Stmt *In) {
  DeclaredIn[Variable] = In;
  if (Variable->getInit())
    add(Variable->getInit(), CNode::create(*Variable));
}

void CBody::addTypeSizes(QualType Type, const Stmt *S, int Depth) {
  // Each type once for each statement (round 361): a function type names
  // its parameter and result types, a DAG of types; by what it has seen,
  // not by a depth.
  if (Type.isNull() || !S || !Type->isVariablyModifiedType() ||
      !SizedTypes.insert({Type.getAsOpaquePtr(), S}).second)
    return;
  (void)Depth;
  const CNode Self = CNode::create(*S);
  const clang::Type *Of = Type.getTypePtr();
  if (const auto *Variable = dyn_cast<VariableArrayType>(Of)) {
    add(Variable->getSizeExpr(), Self);
    return addTypeSizes(Variable->getElementType(), S, Depth + 1);
  }
  if (const auto *Array = dyn_cast<ArrayType>(Of))
    return addTypeSizes(Array->getElementType(), S, Depth + 1);
  if (const auto *Pointer = dyn_cast<PointerType>(Of))
    return addTypeSizes(Pointer->getPointeeType(), S, Depth + 1);
  if (const auto *Reference = dyn_cast<ReferenceType>(Of))
    return addTypeSizes(Reference->getPointeeType(), S, Depth + 1);
  if (const auto *Function = dyn_cast<FunctionProtoType>(Of)) {
    addTypeSizes(Function->getReturnType(), S, Depth + 1);
    for (const QualType Parameter : Function->getParamTypes())
      addTypeSizes(Parameter, S, Depth + 1);
    return;
  }
  if (const auto *TypeOf = dyn_cast<TypeOfExprType>(Of)) {
    add(TypeOf->getUnderlyingExpr(), Self);
    return;
  }
  // Sugar (`__typeof__(T)`, a typedef, parentheses, an elaborated name).
  const QualType Desugared = Type.getSingleStepDesugaredType(Context);
  if (Desugared != Type)
    addTypeSizes(Desugared, S, Depth + 1);
}

/// Whether \p Given is \p Written as it is, past what binds a temporary to
/// a parameter and the conversions that keep the value (round 350): no other
/// code is in it.
static bool givenAsWritten(const Expr *Given, const Expr *Written) {
  for (int Step = 0; Given && Step < 16; ++Step) {
    if (Given->IgnoreParens() == Written->IgnoreParens())
      return true;
    Given = Given->IgnoreParens();
    if (const auto *Temporary = dyn_cast<MaterializeTemporaryExpr>(Given))
      Given = Temporary->getSubExpr();
    else if (const auto *Bind = dyn_cast<CXXBindTemporaryExpr>(Given))
      Given = Bind->getSubExpr();
    else if (const auto *Cast = dyn_cast<ImplicitCastExpr>(Given);
             Cast && (Cast->getCastKind() == CK_NoOp ||
                      Cast->getCastKind() == CK_LValueToRValue))
      Given = Cast->getSubExpr();
    else
      return false;
  }
  return false;
}

/// Of \p Return, the initialization of the value it returns as the
/// promise's `return_value` is given it, which the written operand is part
/// of, also braces' semantic form or the constructor they call; the operand
/// where there is no such call (round 350).
static const Expr *returnedInitialization(const CoreturnStmt *Return) {
  const Expr *Operand = Return->getOperand();
  const Expr *Promise = Return->getPromiseCall();
  if (!Operand || !Promise)
    return Operand;
  if (const auto *Cleanups = dyn_cast<ExprWithCleanups>(Promise))
    Promise = Cleanups->getSubExpr();
  const auto *Call = dyn_cast<CXXMemberCallExpr>(Promise->IgnoreParens());
  if (!Call || Call->getNumArgs() != 1 ||
      givenAsWritten(Call->getArg(0), Operand))
    return Operand;
  return Call->getArg(0);
}

/// Of \p Await, its operand as given to the promise's `await_transform`, the
/// conversion into the parameter, which the written operand is part of; the
/// operand where there is no such call (round 350).
static const Expr *transformedOperand(const CoawaitExpr *Await) {
  const Expr *Operand = Await->getOperand();
  for (const Expr *At = Await->getCommonExpr(); At;) {
    At = At->IgnoreParens();
    if (const auto *Temporary = dyn_cast<MaterializeTemporaryExpr>(At))
      At = Temporary->getSubExpr();
    else if (const auto *Bind = dyn_cast<CXXBindTemporaryExpr>(At))
      At = Bind->getSubExpr();
    else if (const auto *Cast = dyn_cast<ImplicitCastExpr>(At))
      At = Cast->getSubExpr();
    else if (const auto *Opaque = dyn_cast<OpaqueValueExpr>(At))
      At = Opaque->getSourceExpr();
    else if (const auto *Operator = dyn_cast<CXXOperatorCallExpr>(At);
             Operator && Operator->getOperator() == OO_Coawait &&
             Operator->getNumArgs() >= 1)
      At = Operator->getArg(0);
    else if (const auto *Member = dyn_cast<CXXMemberCallExpr>(At)) {
      const CXXMethodDecl *Method = Member->getMethodDecl();
      if (Method && Method->getIdentifier() &&
          Method->getName() == "await_transform" && Member->getNumArgs() == 1)
        return givenAsWritten(Member->getArg(0), Operand) ? Operand
                                                          : Member->getArg(0);
      if (Method && isa<CXXConversionDecl>(Method))
        At = Member->getImplicitObjectArgument();
      else
        break;
    } else
      break;
  }
  return Operand;
}

void CBody::add(const Stmt *S, CNode Parent) {
  if (!S || !Parents.try_emplace(S, Parent).second)
    return;
  if (const auto *Ref = dyn_cast<DeclRefExpr>(S))
    Refs[Ref->getDecl()].push_back(Ref);
  const CNode Self = CNode::create(*S);
  auto Child = [&](const Stmt *Each) {
    // What an opaque value stands for, where it is used first.
    if (const auto *Opaque = dyn_cast_or_null<OpaqueValueExpr>(Each);
        Opaque && Opaque->getSourceExpr())
      add(Opaque->getSourceExpr(), Self);
    add(Each, Self);
  };
  // User-written code in its semantic form, each once, and none of what no
  // user wrote (round 350): the body of a coroutine, not the promise's
  // machinery; of a `co_return` the initialization of the returned value in
  // the promise's `return_value` call (braces, a conversion, a constructor
  // call), of which the written operand is part, or the syntactic braces;
  // of a `co_await` the conversion of its operand into `await_transform`'s
  // parameter, not the awaiter's ready, suspend and resume calls; the
  // syntactic form of a pseudo-object, the semantic form of a rewritten
  // operator.
  if (const auto *Coroutine = dyn_cast<CoroutineBodyStmt>(S))
    return Child(Coroutine->getBody());
  if (const auto *Await = dyn_cast<CoawaitExpr>(S))
    return Child(transformedOperand(Await));
  if (const auto *Suspend = dyn_cast<CoroutineSuspendExpr>(S))
    return Child(Suspend->getOperand());
  if (const auto *Dependent = dyn_cast<DependentCoawaitExpr>(S))
    return Child(Dependent->getOperand());
  if (const auto *Return = dyn_cast<CoreturnStmt>(S))
    return Child(returnedInitialization(Return));
  if (const auto *Pseudo = dyn_cast<PseudoObjectExpr>(S))
    return Child(Pseudo->getSyntacticForm());
  if (const auto *Rewritten = dyn_cast<CXXRewrittenBinaryOperator>(S))
    return Child(Rewritten->getSemanticForm());
  // Every child of every statement (round 340): of a declaration also
  // what isn't a variable's initializer, the size expression of a
  // variable-length array of a local or a typedef, evaluated code.
  if (const auto *Declaration = dyn_cast<DeclStmt>(S)) {
    for (const Decl *Each : Declaration->decls())
      if (const auto *Variable = dyn_cast<VarDecl>(Each)) {
        addTypeSizes(Variable->getType(), S);
        addVariable(Variable, S);
      } else if (const auto *Alias = dyn_cast<TypedefNameDecl>(Each))
        addTypeSizes(Alias->getUnderlyingType(), S);
    for (const Stmt *Each : Declaration->children())
      Child(Each);
    return;
  }
  // The type operand of `sizeof` and the type of an explicit cast or a
  // compound literal, wherever a variable-length array is in it.
  if (const auto *Trait = dyn_cast<UnaryExprOrTypeTraitExpr>(S);
      Trait && Trait->isArgumentType())
    addTypeSizes(Trait->getArgumentType(), S);
  if (const auto *Cast = dyn_cast<ExplicitCastExpr>(S))
    addTypeSizes(Cast->getTypeAsWritten(), S);
  if (const auto *Literal = dyn_cast<CompoundLiteralExpr>(S))
    addTypeSizes(Literal->getType(), S);
  // An Objective-C block: its body, a closure that leaves (round 337).
  if (const auto *Block = dyn_cast<BlockExpr>(S))
    return Child(Block->getBody());
  if (const auto *Lambda = dyn_cast<LambdaExpr>(S)) {
    auto Capture = Lambda->capture_begin();
    for (const Expr *Init : Lambda->capture_inits()) {
      if (Init && Capture != Lambda->capture_end())
        Captures[Init] = &*Capture;
      if (Capture != Lambda->capture_end())
        ++Capture;
    }
    for (const LambdaCapture &Each : Lambda->captures())
      if (Each.capturesVariable())
        if (const auto *Variable = dyn_cast<VarDecl>(Each.getCapturedVar());
            Variable && Variable->isInitCapture())
          DeclaredIn[Variable] = S;
  }
  // Not the branch an `if constexpr` discards.
  if (const auto *If = dyn_cast<IfStmt>(S); If && If->isConstexpr())
    if (const std::optional<const Stmt *> Kept =
            If->getNondiscardedCase(Context)) {
      Child(If->getInit());
      Child(If->getConditionVariableDeclStmt());
      Child(If->getCond());
      Child(*Kept);
      return;
    }
  for (const Stmt *Each : S->children())
    Child(Each);
}

/// The statement above \p S in \p Body, past a variable to what declares it.
static const Stmt *aboveIn(const CBody &Body, const Stmt *S) {
  const CNode Parent = Body.parentOf(S);
  if (const auto *Variable = Parent.get<VarDecl>())
    return Body.declaredIn(Variable);
  return Parent.get<Stmt>();
}

llvm::SmallVector<const Expr *, 2> CBody::closuresAround(const Stmt *S) const {
  llvm::SmallVector<const Expr *, 2> Closures;
  const Stmt *From = S;
  for (int Depth = 0; From && Depth < 1024; ++Depth) {
    const Stmt *Up = aboveIn(*this, From);
    if (const auto *Lambda = dyn_cast_or_null<LambdaExpr>(Up);
        Lambda && Lambda->getBody() == From)
      Closures.push_back(Lambda);
    if (const auto *Block = dyn_cast_or_null<BlockExpr>(Up);
        Block && Block->getBody() == From)
      Closures.push_back(Block);
    From = Up;
  }
  return Closures;
}

llvm::SmallVector<const Expr *, 2>
CBody::closuresAround(const Stmt *S, const VarDecl *Local) const {
  llvm::SmallVector<const Expr *, 2> Closures = closuresAround(S);
  for (size_t i = 0; i < Closures.size(); ++i) {
    const DeclContext *Declares =
        isa<LambdaExpr>(Closures[i])
            ? static_cast<const DeclContext *>(
                  cast<LambdaExpr>(Closures[i])->getCallOperator())
            : cast<BlockExpr>(Closures[i])->getBlockDecl();
    if (Local && !Local->isInitCapture() &&
        Local->getDeclContext() == Declares) {
      Closures.resize(i);
      break;
    }
  }
  return Closures;
}

const Expr *CBody::leavingCapture(const DeclRefExpr *Ref) const {
  const auto *Variable = dyn_cast<VarDecl>(Ref->getDecl());
  if (!Variable || !Ref->refersToEnclosingVariableOrCapture())
    return nullptr;
  const Expr *Outermost = nullptr;
  for (const Expr *Closure : closuresAround(Ref, Variable))
    if (const auto *Lambda = dyn_cast<LambdaExpr>(Closure);
        !Lambda || !calledInPlace(Lambda))
      Outermost = Closure;
  return Outermost;
}

const FunctionDecl *CBody::functionOf(const Stmt *S) const {
  // A block's return is the block's, of no function (round 337).
  const llvm::SmallVector<const Expr *, 2> Closures = closuresAround(S);
  if (!Closures.empty()) {
    const auto *Lambda = dyn_cast<LambdaExpr>(Closures.front());
    return Lambda ? Lambda->getCallOperator() : nullptr;
  }
  return dyn_cast<FunctionDecl>(Root);
}

bool CBody::calledInPlace(const LambdaExpr *Lambda) const {
  // Not a coroutine lambda, which can outlive the call that starts it, nor a
  // generic one, whose body is another instantiation: both are closures that
  // leave (VERIFY-GRAMMAR, limits).
  if (Lambda->isGenericLambda() ||
      isa_and_nonnull<CoroutineBodyStmt>(Lambda->getCallOperator()->getBody()))
    return false;
  const Stmt *Closure = Lambda;
  for (int Depth = 0; Depth < 8; ++Depth) {
    const Stmt *Up = parentOf(Closure).get<Stmt>();
    if (!Up)
      return false;
    if (isa<ParenExpr, ImplicitCastExpr, MaterializeTemporaryExpr,
            CXXBindTemporaryExpr>(Up)) {
      Closure = Up;
      continue;
    }
    if (const auto *Operator = dyn_cast<CXXOperatorCallExpr>(Up))
      return Operator->getOperator() == OO_Call &&
             Operator->getNumArgs() >= 1 && Operator->getArg(0) == Closure;
    if (const auto *Call = dyn_cast<CallExpr>(Up))
      return Call->getCallee() == Closure;
    if (const auto *Member = dyn_cast<MemberExpr>(Up)) {
      const auto *Method = dyn_cast<CXXMethodDecl>(Member->getMemberDecl());
      const auto *Call = parentOf(Member).get<CXXMemberCallExpr>();
      return Method && Method->getOverloadedOperator() == OO_Call && Call &&
             Call->getCallee() == Member;
    }
    return false;
  }
  return false;
}

bool CBody::unevaluated(const Stmt *S) const {
  const Stmt *At = S;
  for (int Depth = 0; At && Depth < 256; ++Depth) {
    // Not the size expression of a variable-length array a `sizeof` names,
    // `sizeof(char[n])`, which is evaluated (round 340).
    if (const auto *Trait = dyn_cast<UnaryExprOrTypeTraitExpr>(At);
        Trait &&
        (Trait->isArgumentType()
             ? Trait->getArgumentType()->isVariablyModifiedType()
             : Trait->getArgumentExpr()->getType()->isVariablyModifiedType()))
      return false;
    if (isa<UnaryExprOrTypeTraitExpr, CXXNoexceptExpr, RequiresExpr>(At))
      return At != S;
    if (const auto *Typeid = dyn_cast<CXXTypeidExpr>(At);
        Typeid && At != S && !Typeid->isPotentiallyEvaluated())
      return true;
    At = aboveIn(*this, At);
  }
  return false;
}

/// Whether \p E, the operand of what names a variable, gives on what it
/// designates: parentheses and conversions that keep it.
static bool keepsDesignating(const Stmt *Up) {
  if (isa<ParenExpr>(Up))
    return true;
  if (const auto *Conditional = dyn_cast<AbstractConditionalOperator>(Up))
    return Conditional->isGLValue();
  if (const auto *Comma = dyn_cast<BinaryOperator>(Up))
    return Comma->isCommaOp();
  if (const auto *Cast = dyn_cast<CastExpr>(Up))
    return Cast->isGLValue() && (Cast->getCastKind() == CK_NoOp ||
                                 Cast->getCastKind() == CK_DerivedToBase ||
                                 Cast->getCastKind() ==
                                     CK_UncheckedDerivedToBase);
  return false;
}

/// Whether calling \p Method on a local changes nothing of it: const, or
/// `*` or `->`, which read.
static bool changesNothing(const CXXMethodDecl *Method) {
  if (Method->isConst())
    return true;
  if (Method->isExplicitObjectMemberFunction() && Method->getNumParams() >= 1) {
    const QualType Object = Method->getParamDecl(0)->getType();
    if (!Object->isReferenceType() ||
        Object.getNonReferenceType().isConstQualified())
      return true;
  }
  return Method->getOverloadedOperator() == OO_Star ||
         Method->getOverloadedOperator() == OO_Arrow;
}

static bool discards(const Stmt *S, const Stmt *Child);

void CBody::localFacts(const VarDecl *Local) const {
  CLocalFacts &Fact = Facts[Local];
  // One that extends a temporary is a local of the temporary's type (round
  // 337).
  const bool Reference =
      Local->getType()->isReferenceType() && !isExtendingReference(Local);
  const bool ClassLocal =
      !Reference && Local->getType().getNonReferenceType()->isRecordType();
  auto Earliest = [&](const Stmt *&Into, const Stmt *At) {
    if (!Into || Context.getSourceManager().isBeforeInTranslationUnit(
                     At->getBeginLoc(), Into->getBeginLoc()))
      Into = At;
  };
  auto Untrack = [&](const Stmt *At) {
    Earliest(Fact.Untracking, At);
  };
  for (const DeclRefExpr *Ref : refs(Local)) {
    // Captured by a block by reference, `__block`: as by a lambda that
    // leaves (round 337).
    if (Local->hasAttr<BlocksAttr>())
      if (const Expr *Capture = leavingCapture(Ref);
          Capture && isa<BlockExpr>(Capture)) {
        Untrack(Capture);
        continue;
      }
    const Expr *Named = Ref;
    const Stmt *Up = aboveIn(*this, Named);
    for (int Depth = 0; Up && Depth < 16; ++Depth) {
      if (keepsDesignating(Up)) {
        Named = cast<Expr>(Up);
        Up = aboveIn(*this, Up);
        continue;
      }
      if (const auto *Call = dyn_cast<CallExpr>(Up);
          Call && isRecognisedMoveOrForward(Call)) {
        Named = Call;
        Up = aboveIn(*this, Up);
        continue;
      }
      break;
    }
    // Captured by reference in a lambda that isn't called in place.
    if (const LambdaCapture *Capture = captureOf(Named);
        Capture && isa_and_nonnull<LambdaExpr>(Up)) {
      // A by-reference init capture is a local reference bound to it, called
      // in place or not (round 339).
      if (const auto *Init = Capture->capturesVariable()
                                 ? dyn_cast<VarDecl>(Capture->getCapturedVar())
                                 : nullptr;
          Init && Init->isInitCapture()) {
        if (!Reference && Init->getType()->isReferenceType() &&
            !Init->getType().getNonReferenceType().isConstQualified())
          Untrack(Named);
        continue;
      }
      if (Capture->getCaptureKind() == LCK_ByRef &&
          !calledInPlace(cast<LambdaExpr>(Up)))
        Untrack(Up);
      continue;
    }
    const CNode Parent = parentOf(Named);
    if (const auto *Variable = Parent.get<VarDecl>()) {
      // An init capture by reference, also called in place, names it; a
      // local reference bound to it is its other name (round 349).
      if (!Reference && Variable->getType()->isReferenceType() &&
          !Variable->getType().getNonReferenceType().isConstQualified()) {
        if (!Variable->isInitCapture() && Variable->hasLocalStorage() &&
            !isa<ParmVarDecl>(Variable) && Variable->getInit() &&
            Variable->getInit()->IgnoreParenImpCasts() ==
                Named->IgnoreParenImpCasts()) {
          Earliest(Fact.Untracking, Named);
        } else
          Untrack(Named);
      }
      continue;
    }
    if (!Up || Reference)
      continue;
    // Assigned or stepped: inside a lambda, called in place or not, it is
    // untracked (round 323, VERIFY-GRAMMAR tracked locals); elsewhere the
    // flow follows it.
    const bool InLambda = !closuresAround(Ref, Local).empty();
    auto Assign = [&](const Stmt *At) {
      if (InLambda)
        Untrack(At);
      else
        Fact.Assigned = true;
    };
    // Of a local of class type, an iterator or a handle, a closed list of
    // reads keeps it tracked (round 329): `*It`, `It->`, a const member
    // function, a comparison, copying it (another local, a by-value or
    // reference-to-const argument, its return), and a step, after which its
    // value proves nothing; any other use, a member function that isn't
    // const by any syntax, a data member named for anything but a load,
    // `.*`, `->*`, its address, a non-const reference, untracks it.
    if (ClassLocal) {
      auto IsStep = [](OverloadedOperatorKind Kind) {
        return Kind == OO_PlusPlus || Kind == OO_MinusMinus ||
               Kind == OO_PlusEqual || Kind == OO_MinusEqual;
      };
      auto IsComparison = [](OverloadedOperatorKind Kind) {
        return Kind == OO_EqualEqual || Kind == OO_ExclaimEqual ||
               Kind == OO_Less || Kind == OO_Greater || Kind == OO_LessEqual ||
               Kind == OO_GreaterEqual || Kind == OO_Spaceship;
      };
      auto ByValueOrConst = [](const ParmVarDecl *Parameter) {
        return Parameter &&
               (!Parameter->getType()->isReferenceType() ||
                Parameter->getType().getNonReferenceType().isConstQualified());
      };
      if (const auto *Member = dyn_cast<MemberExpr>(Up);
          Member && Member->getBase()->IgnoreParenImpCasts() ==
                        Named->IgnoreParenImpCasts()) {
        if (const auto *Method =
                dyn_cast<CXXMethodDecl>(Member->getMemberDecl())) {
          if (Method->isStatic() || changesNothing(Method))
            continue;
          if (IsStep(Method->getOverloadedOperator()))
            Assign(Member);
          else
            Untrack(Member);
          continue;
        }
        const Stmt *Above = aboveIn(*this, Member);
        while (isa_and_nonnull<ParenExpr>(Above))
          Above = aboveIn(*this, Above);
        if (const auto *Load = dyn_cast_or_null<ImplicitCastExpr>(Above);
            !Load || Load->getCastKind() != CK_LValueToRValue)
          Untrack(Member);
        continue;
      }
      if (const auto *Call = dyn_cast<CallExpr>(Up)) {
        const FunctionDecl *Callee = Call->getDirectCallee();
        if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
            Method && !Method->isStatic() &&
            receiverOf(Call, Callee).Object == Named) {
          if (changesNothing(Method) ||
              IsComparison(Method->getOverloadedOperator()))
            continue;
          if (IsStep(Method->getOverloadedOperator()))
            Assign(Call);
          else
            Untrack(Call);
          continue;
        }
        if (const auto *Operator = dyn_cast<CXXOperatorCallExpr>(Call);
            Operator && IsComparison(Operator->getOperator()))
          continue;
        if (!ByValueOrConst(Callee ? parameterOfArgument(Call, Callee, Named)
                                   : nullptr))
          Untrack(Call);
        continue;
      }
      if (const auto *Construct = dyn_cast<CXXConstructExpr>(Up)) {
        const CXXConstructorDecl *Constructor = Construct->getConstructor();
        bool Read = false;
        if (Constructor && Constructor->isCopyConstructor())
          Read = true;
        // The implicit move of a returned local, which ends with it.
        if (Constructor && Constructor->isMoveConstructor()) {
          const Stmt *Above = parentOf(Construct).get<Stmt>();
          while (isa_and_nonnull<ExprWithCleanups, CXXBindTemporaryExpr,
                                 ImplicitCastExpr, ParenExpr>(Above))
            Above = parentOf(Above).get<Stmt>();
          Read = isa_and_nonnull<ReturnStmt>(Above);
        }
        for (unsigned i = 0;
             !Read && Constructor && i < Construct->getNumArgs() &&
             i < Constructor->getNumParams();
             ++i)
          if (Construct->getArg(i) == Named &&
              ByValueOrConst(Constructor->getParamDecl(i)))
            Read = true;
        if (!Read)
          Untrack(Construct);
        continue;
      }
      Untrack(Up);
      continue;
    }
    // Of any other local, a pointer too, a closed list of uses keeps it
    // tracked (round 332): a load; an assignment, a compound assignment or a
    // step of the whole local, which the flow follows; a comparison; a
    // discarded or unevaluated use; binding to a reference to const (a
    // by-value or reference-to-const parameter, a return by value or by
    // reference to const). Any other appearance of its name, an inline-asm
    // operand, its address, a non-const reference, untracks it.
    if (const auto *Load = dyn_cast<ImplicitCastExpr>(Up);
        Load && Load->getCastKind() == CK_LValueToRValue)
      continue;
    if (unevaluated(Named) || discards(Up, Named))
      continue;
    if (const auto *Unary = dyn_cast<UnaryOperator>(Up)) {
      if (Unary->isIncrementDecrementOp())
        Assign(Unary);
      else
        Untrack(Unary);
      continue;
    }
    if (const auto *Binary = dyn_cast<BinaryOperator>(Up)) {
      if (Binary->isAssignmentOp() && Binary->getLHS() == Named)
        Assign(Binary);
      else if (!Binary->isComparisonOp() &&
               !(Binary->isCommaOp() && Binary->getLHS() == Named))
        Untrack(Binary);
      continue;
    }
    if (const auto *Call = dyn_cast<CallExpr>(Up)) {
      if (isBuiltinAddressOf(Call) || isAddressOfCall(Call)) {
        Untrack(Call);
        continue;
      }
      const FunctionDecl *Callee = Call->getDirectCallee();
      // Assigned or stepped by an operator of its class, `It = ...`,
      // `++It`; any other member function is told by what is followed.
      if (const auto *Operator = dyn_cast<CXXOperatorCallExpr>(Call);
          Operator && Operator->getNumArgs() >= 1 &&
          Operator->getArg(0) == Named &&
          (Operator->isAssignmentOp() || Operator->getOperator() == OO_PlusPlus ||
           Operator->getOperator() == OO_MinusMinus)) {
        Assign(Operator);
        continue;
      }
      if (receiverOf(Call, Callee).Object == Named)
        continue;
      const ParmVarDecl *Parameter =
          Callee ? parameterOfArgument(Call, Callee, Named) : nullptr;
      if (!Parameter ||
          (Parameter->getType()->isReferenceType() &&
           !Parameter->getType().getNonReferenceType().isConstQualified()))
        Untrack(Call);
      continue;
    }
    if (const auto *Construct = dyn_cast<CXXConstructExpr>(Up)) {
      // The copy or the implicit move of a returned local, `return It;`,
      // which ends with it, is its value (round 325).
      if (Construct->getConstructor()->isCopyOrMoveConstructor() &&
          Construct->getNumArgs() >= 1 && Construct->getArg(0) == Named) {
        const Stmt *Above = parentOf(Construct).get<Stmt>();
        while (isa_and_nonnull<ExprWithCleanups, CXXBindTemporaryExpr,
                               ImplicitCastExpr, ParenExpr>(Above))
          Above = parentOf(Above).get<Stmt>();
        if (isa_and_nonnull<ReturnStmt>(Above))
          continue;
      }
      for (unsigned i = 0; i < Construct->getNumArgs(); ++i)
        if (Construct->getArg(i) == Named &&
            (i >= Construct->getConstructor()->getNumParams() ||
             (Construct->getConstructor()
                  ->getParamDecl(i)
                  ->getType()
                  ->isReferenceType() &&
              !Construct->getConstructor()
                   ->getParamDecl(i)
                   ->getType()
                   .getNonReferenceType()
                   .isConstQualified())))
          Untrack(Construct);
      continue;
    }
    if (const auto *Return = dyn_cast<ReturnStmt>(Up)) {
      const FunctionDecl *Function = functionOf(Return);
      if (Function && Function->getReturnType()->isReferenceType() &&
          !Function->getReturnType().getNonReferenceType().isConstQualified())
        Untrack(Return);
      continue;
    }
    if (isa<InitListExpr, CXXParenListInitExpr>(Up)) {
      if (Named->isGLValue() && !Named->getType().isConstQualified())
        Untrack(Up);
      continue;
    }
    // What a `co_return` gives the promise, which ends with it.
    if (isa<CoreturnStmt>(Up))
      continue;
    Untrack(Up);
  }
}

const Stmt *CBody::untracking(const VarDecl *Local) const {
  if (!Facts.count(Local))
    localFacts(Local);
  return Facts[Local].Untracking;
}

bool CBody::assigned(const VarDecl *Local) const {
  if (!Facts.count(Local))
    localFacts(Local);
  return Facts[Local].Assigned;
}

/// The root of the body \p Local is in: its function, not a lambda's call
/// operator, which is read with what makes it.
static bool operatorOfLambdaInType(const CXXMethodDecl *Method,
                                   ASTContext &Context);

static const Decl *rootOfContext(const DeclContext *Context, ASTContext &Ast);

static const Decl *rootOf(const VarDecl *Local) {
  return rootOfContext(Local->getDeclContext(), Local->getASTContext());
}

static const Decl *rootOfContext(const DeclContext *Context, ASTContext &Ast) {
  for (int Depth = 0; Context && Depth < 64; ++Depth) {
    // An Objective-C method, a root like a function (round 341).
    if (const auto *Method = dyn_cast<ObjCMethodDecl>(Context))
      return Method;
    const auto *Function = dyn_cast<FunctionDecl>(Context);
    const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Function);
    // Also the call operator of a lambda written in a type, a root of its
    // own (lambdaInType, round 342).
    if (Function && !(Method && Method->getParent()->isLambda() &&
                      !Method->isFunctionTemplateSpecialization() &&
                      !operatorOfLambdaInType(Method, Ast)))
      return Function;
    Context = Context->getParent();
  }
  return nullptr;
}

bool isTrackedLocal(const VarDecl *Local) {
  if (!Local || !Local->hasLocalStorage())
    return false;
  const Decl *Root = rootOf(Local);
  if (!Root)
    return false;
  return !bodyOf(Root, Local->getASTContext()).untracking(Local);
}

//===----------------------------------------------------------------------===//
// Object paths
//===----------------------------------------------------------------------===//

namespace {
/// An object path (VERIFY-GRAMMAR, limits): from `this`, each step a
/// by-value member, a pointer or owner member dereferenced, or a base.
struct CPath {
  enum EStep : unsigned { Member, Deref, Base };
  bool Valid = false;
  llvm::SmallVector<std::pair<const Decl *, unsigned>, 4> Steps;

  /// Of `this` itself, or a base of it.
  bool isThis() const {
    return Valid && llvm::all_of(Steps, [](const auto &Step) {
             return Step.second == Base;
           });
  }
  void addBase(const CXXRecordDecl *Class, bool Virtual) {
    // A virtual base is one subobject, whatever the way to it.
    if (Virtual)
      while (!Steps.empty() && Steps.back().second == Base)
        Steps.pop_back();
    Steps.push_back({Class->getCanonicalDecl(), Base});
  }
  void addCast(const CastExpr *Cast) {
    for (const CXXBaseSpecifier *Specifier : Cast->path())
      if (const CXXRecordDecl *Class =
              Specifier->getType()->getAsCXXRecordDecl())
        addBase(Class, Specifier->isVirtual());
  }
};
} // namespace

static CPath pointerPath(const Expr *E, const CBody &Body, int Depth = 0);

namespace {
/// What is being initialized where a node is (initializingAt): of a member
/// initializer or a default member initializer, the member; of a base or a
/// delegating initializer, only that it is one.
struct CInitializing {
  bool Any = false;
  const FieldDecl *Member = nullptr;
};
} // namespace

/// What is being initialized of the object of \p Body at \p At: inside a
/// constructor's member, base or delegating initializer, or a default
/// member initializer (round 342).
static CInitializing initializingAt(const CBody &Body, const Stmt *At) {
  CInitializing Result;
  for (int Depth = 0; At && Depth < 256; ++Depth) {
    const CNode Parent = Body.parentOf(At);
    if (const auto *Initializer = Parent.get<CXXCtorInitializer>()) {
      Result.Any = true;
      Result.Member = Initializer->isAnyMemberInitializer()
                          ? Initializer->getAnyMember()
                          : nullptr;
      return Result;
    }
    if (const auto *Field = Parent.get<FieldDecl>()) {
      Result.Any = true;
      Result.Member = Field;
      return Result;
    }
    if (const auto *Variable = Parent.get<VarDecl>())
      At = Body.declaredIn(Variable);
    else
      At = Parent.get<Stmt>();
  }
  return Result;
}

/// The one allowed exception while an object is being initialized (round
/// 342): in a member initializer or a default member initializer of a
/// constructor that doesn't delegate, a non-static data member \p Field of
/// that same class (not of a base, not inside an anonymous struct or a
/// sub-object), named directly on `this` (\p NamedOnThis), declared strictly
/// before the member being initialized.
static bool allowedWhileInitializing(const CBody &Body, const CInitializing &In,
                                     const FieldDecl *Field, bool NamedOnThis) {
  if (!In.Member || !Field || !NamedOnThis)
    return false;
  if (const auto *Constructor = dyn_cast<CXXConstructorDecl>(Body.Root);
      Constructor && Constructor->isDelegatingConstructor())
    return false;
  const RecordDecl *Class = In.Member->getParent();
  if (!Class || Class->isAnonymousStructOrUnion() ||
      Field->getParent() != Class)
    return false;
  return Field->getFieldIndex() < In.Member->getFieldIndex();
}

/// Whether \p Use is before what it is reached through has its value
/// (round 342, an allow-list): reached through a variable inside its own
/// initializer, or through the object being initialized while it is, but
/// the allowed member (allowedWhileInitializing).
static bool beforeItsValueUse(const CBody &Body, const Expr *Use) {
  if (!Use)
    return false;
  // The member closest to the root, and how many members by containment
  // lead from it to the use (a member of a sub-object is past one), since
  // the last step through a pointer.
  const Expr *E = Use;
  const MemberExpr *First = nullptr;
  int Contained = 0;
  for (int Depth = 0; E && Depth < 64; ++Depth) {
    E = E->IgnoreParenImpCasts();
    if (const auto *Member = dyn_cast<MemberExpr>(E)) {
      First = Member;
      ++Contained;
      E = Member->getBase();
      // Through a pointer that isn't `this`: what is before is in the
      // pointee, another object.
      if (Member->isArrow() &&
          !isa<CXXThisExpr>(Member->getBase()->IgnoreParenImpCasts()))
        Contained = 0;
    } else if (const auto *Unary = dyn_cast<UnaryOperator>(E);
               Unary && (Unary->getOpcode() == UO_Deref ||
                         Unary->getOpcode() == UO_AddrOf)) {
      First = nullptr;
      E = Unary->getSubExpr();
    } else if (const auto *Element = dyn_cast<ArraySubscriptExpr>(E)) {
      if (Element->getBase()->IgnoreParenImpCasts()->getType()->isPointerType())
        Contained = 0;
      First = nullptr;
      E = Element->getBase();
    } else if (const auto *Operator = dyn_cast<CXXOperatorCallExpr>(E);
               Operator && Operator->getNumArgs() >= 1 &&
               (Operator->getOperator() == OO_Star ||
                Operator->getOperator() == OO_Arrow ||
                Operator->getOperator() == OO_Subscript)) {
      Contained = 0;
      First = nullptr;
      E = Operator->getArg(0);
    } else
      break;
  }
  if (!E)
    return false;
  // A variable in its own initializer, also what is reached through it,
  // `CPair X{X.m_pB}`, `(&Y)->m_pB`.
  if (const auto *Ref = dyn_cast<DeclRefExpr>(E)) {
    const auto *Variable = dyn_cast<VarDecl>(Ref->getDecl());
    if (!Variable)
      return false;
    for (const Stmt *At = Use; At;) {
      const CNode Parent = Body.parentOf(At);
      if (const auto *Declared = Parent.get<VarDecl>()) {
        if (Declared == Variable)
          return true;
        At = Body.declaredIn(Declared);
      } else
        At = Parent.get<Stmt>();
    }
    return false;
  }
  if (!isa<CXXThisExpr>(E))
    return false;
  const CInitializing In = initializingAt(Body, Use);
  if (!In.Any)
    return false;
  const auto *Field =
      First ? dyn_cast<FieldDecl>(First->getMemberDecl()) : nullptr;
  // The member itself, not a member of it by containment (a sub-object's).
  const bool NamedOnThis =
      First && First->isArrow() && Contained <= 1 &&
      isa<CXXThisExpr>(First->getBase()->IgnoreParenImpCasts());
  return !allowedWhileInitializing(Body, In, Field, NamedOnThis);
}

/// The path of the object \p E designates, invalid when it isn't one: also
/// one whose first step is a member before its value where it is formed, in
/// a member initializer or a default member initializer (round 340), which
/// no proof line can use.
/// The path the local \p Local stands for, the ONE routine of which locals
/// name an object path, of verification and credit alike (localNamesThis,
/// round 354): its glvalue (\p Loaded false) of a local reference made once
/// from a path, also a by-reference init capture (round 339); the value it
/// holds (\p Loaded) of a local pointer made once from a path, also one that
/// extends a pointer temporary (round 337), never assigned, stepped, indexed
/// into a new value or untracked (a stepped local names nothing, round 353).
/// None of anything else.
static CPath objectPath(const Expr *E, const CBody &Body, int Depth = 0);
/// What \p Local is made from, by the conditions of localPath, null where
/// it names nothing.
static const Expr *localSource(const VarDecl *Local, bool Loaded,
                               const CBody &Body) {
  if (!Local || !Local->getInit() || isa<ParmVarDecl>(Local))
    return nullptr;
  if (!Loaded)
    return (Local->hasLocalStorage() || Local->isInitCapture()) &&
                   Local->getType()->isReferenceType()
               ? Local->getInit()
               : nullptr;
  if (!Local->hasLocalStorage() || Local->isInitCapture() ||
      !(Local->getType()->isPointerType() ||
        (isExtendingReference(Local) &&
         Local->getType().getNonReferenceType()->isPointerType())) ||
      Body.assigned(Local) || Body.untracking(Local))
    return nullptr;
  const Expr *Init = ignoreParenNoOp(Local->getInit());
  if (const auto *Temporary = dyn_cast<MaterializeTemporaryExpr>(Init))
    Init = Temporary->getSubExpr();
  return Init;
}

static CPath localPath(const VarDecl *Local, bool Loaded, const CBody &Body,
                       int Depth) {
  const Expr *Source = localSource(Local, Loaded, Body);
  if (!Source)
    return {};
  return Loaded ? pointerPath(Source, Body, Depth + 1)
                : objectPath(Source, Body, Depth + 1);
}

const Expr *localNamedSource(const VarDecl *Local) {
  const Decl *Root = Local ? rootOf(Local) : nullptr;
  if (!Root)
    return nullptr;
  const bool Pointer =
      Local->getType().getNonReferenceType()->isPointerType() &&
      (!Local->getType()->isReferenceType() || isExtendingReference(Local));
  return localSource(Local, Pointer, bodyOf(Root, Local->getASTContext()));
}

bool localNamesThis(const VarDecl *Local) {
  const Decl *Root = Local ? rootOf(Local) : nullptr;
  if (!Root)
    return false;
  const CBody &Body = bodyOf(Root, Local->getASTContext());
  const bool Pointer =
      Local->getType().getNonReferenceType()->isPointerType() &&
      (!Local->getType()->isReferenceType() || isExtendingReference(Local));
  return localPath(Local, Pointer, Body, 0).isThis();
}

static CPath objectPath(const Expr *E, const CBody &Body, int Depth) {
  if (!E || Depth > 32)
    return {};
  E = E->IgnoreParens();
  if (const auto *Cast = dyn_cast<CastExpr>(E)) {
    switch (Cast->getCastKind()) {
    case CK_NoOp:
      if (isa<ExplicitCastExpr>(Cast) &&
          !keepsOrAddsConst(cast<ExplicitCastExpr>(Cast), Body.Context))
        return {};
      return objectPath(Cast->getSubExpr(), Body, Depth + 1);
    case CK_DerivedToBase:
    case CK_UncheckedDerivedToBase: {
      CPath Path = objectPath(Cast->getSubExpr(), Body, Depth + 1);
      Path.addCast(Cast);
      return Path;
    }
    default:
      return {};
    }
  }
  if (const auto *Unary = dyn_cast<UnaryOperator>(E);
      Unary && Unary->getOpcode() == UO_Deref)
    return pointerPath(Unary->getSubExpr(), Body, Depth + 1);
  // An owner member dereferenced, `*mp_pInternal`.
  if (const auto *Star = dyn_cast<CXXOperatorCallExpr>(E);
      Star && Star->getOperator() == OO_Star && Star->getNumArgs() == 1)
    return pointerPath(Star, Body, Depth + 1);
  if (const auto *Member = dyn_cast<MemberExpr>(E)) {
    const auto *Field = dyn_cast<FieldDecl>(Member->getMemberDecl());
    if (!Field || Field->getType()->isReferenceType())
      return {};
    CPath Path = Member->isArrow()
                     ? pointerPath(Member->getBase(), Body, Depth + 1)
                     : objectPath(Member->getBase(), Body, Depth + 1);
    if (Path.isThis() && beforeItsValueUse(Body, Member))
      return {};
    // A member of a sub-object of the object while it is initialized, past
    // the one allowed member (round 342).
    if (!Path.isThis() && Path.Valid && !Path.Steps.empty() &&
        Path.Steps.back().second == CPath::Member &&
        initializingAt(Body, Member).Any)
      return {};
    if (!Field->isAnonymousStructOrUnion())
      Path.Steps.push_back({Field->getCanonicalDecl(), CPath::Member});
    return Path;
  }
  if (const auto *Ref = dyn_cast<DeclRefExpr>(E)) {
    // What the name stands for first (standsFor, round 330): a lambda's own
    // copy is on no path.
    if (standsFor(Ref, Body.Context) != Ref->getDecl())
      return {};
    if (const auto *Binding = dyn_cast<BindingDecl>(Ref->getDecl()))
      return objectPath(Binding->getBinding(), Body, Depth + 1);
    // A local reference made once from a path (localPath).
    if (const auto *Local = dyn_cast<VarDecl>(Ref->getDecl()))
      return localPath(Local, /*Loaded=*/false, Body, Depth);
  }
  return {};
}

/// The path of what the member \p Member of a class of OwnerTypes or a
/// pointer, dereferenced, designates: `mp_pInternal->`, `*mp_pInternal`.
static CPath dereferencedPath(const Expr *Member, const CBody &Body,
                              int Depth) {
  // Also of a const operator, past the conversion to const of its object
  // (round 334).
  const auto *Named = dyn_cast<MemberExpr>(ignoreParenNoOp(Member));
  const auto *Field =
      Named ? dyn_cast<FieldDecl>(Named->getMemberDecl()) : nullptr;
  if (!Field || Field->getType()->isReferenceType())
    return {};
  if (!Field->getType()->isPointerType()) {
    const EOwnerKind Kind = ownerKindOf(Field->getType(), Body.Context);
    if (Kind != EOwnerKind::Shared && Kind != EOwnerKind::Unique)
      return {};
  }
  CPath Path = Named->isArrow()
                   ? pointerPath(Named->getBase(), Body, Depth + 1)
                   : objectPath(Named->getBase(), Body, Depth + 1);
  // Not of a member before its value (round 340).
  if (Path.isThis() && beforeItsValueUse(Body, Named))
    return {};
  Path.Steps.push_back({Field->getCanonicalDecl(), CPath::Deref});
  return Path;
}

/// The path of what the pointer value \p E points to.
static CPath pointerPath(const Expr *E, const CBody &Body, int Depth) {
  if (!E || Depth > 32)
    return {};
  E = E->IgnoreParens();
  if (isa<CXXThisExpr>(E)) {
    // In a lambda that captures `*this`, also in one nested in it, `this` is
    // the copy, never the body's object (round 326).
    if (llvm::any_of(Body.lambdasAround(E), [](const LambdaExpr *Lambda) {
          return llvm::any_of(Lambda->captures(),
                              [](const LambdaCapture &Capture) {
                                return Capture.capturesThis() &&
                                       Capture.getCaptureKind() == LCK_StarThis;
                              });
        }))
      return {};
    CPath Path;
    Path.Valid = true;
    return Path;
  }
  if (const auto *Cast = dyn_cast<CastExpr>(E)) {
    switch (Cast->getCastKind()) {
    case CK_NoOp:
      if (isa<ExplicitCastExpr>(Cast) &&
          !keepsOrAddsConst(cast<ExplicitCastExpr>(Cast), Body.Context))
        return {};
      return pointerPath(Cast->getSubExpr(), Body, Depth + 1);
    case CK_DerivedToBase:
    case CK_UncheckedDerivedToBase: {
      CPath Path = pointerPath(Cast->getSubExpr(), Body, Depth + 1);
      Path.addCast(Cast);
      return Path;
    }
    case CK_LValueToRValue: {
      const Expr *Loaded = Cast->getSubExpr()->IgnoreParens();
      if (isa<MemberExpr>(Loaded))
        return dereferencedPath(Loaded, Body, Depth);
      // A local pointer made once from a path and never assigned
      // (localPath).
      const auto *Ref = dyn_cast<DeclRefExpr>(Loaded);
      const auto *Local = Ref ? dyn_cast<VarDecl>(Ref->getDecl()) : nullptr;
      if (Local && standsFor(Ref, Body.Context) == Local)
        return localPath(Local, /*Loaded=*/true, Body, Depth);
      return {};
    }
    default:
      return {};
    }
  }
  if (const auto *Unary = dyn_cast<UnaryOperator>(E);
      Unary && Unary->getOpcode() == UO_AddrOf)
    return objectPath(Unary->getSubExpr(), Body, Depth + 1);
  if (const auto *Operator = dyn_cast<CXXOperatorCallExpr>(E);
      Operator && Operator->getNumArgs() == 1 &&
      (Operator->getOperator() == OO_Arrow ||
       Operator->getOperator() == OO_Star))
    return dereferencedPath(Operator->getArg(0), Body, Depth);
  return {};
}

/// The path of the object a member access or call \p Object (of `->` when
/// \p Arrow) is on.
static CPath receiverPath(const Expr *Object, bool Arrow, const CBody &Body) {
  return Arrow ? pointerPath(Object, Body) : objectPath(Object, Body);
}

bool beforeItsValue(const Expr *Use, ASTContext &Context) {
  if (!Use)
    return false;
  // The root of the body it is written in, as of a local (rootOf,
  // onObjectPath): a default member initializer's own, also where a
  // constructor's implicit initializer shares its nodes, and a variable's.
  const DeclContext *In = nullptr;
  llvm::SmallVector<DynTypedNode, 2> Nodes{DynTypedNode::create(*Use)};
  for (int Depth = 0; !Nodes.empty() && !In && Depth < 256; ++Depth) {
    const DynTypedNodeList Parents = Context.getParents(Nodes.front());
    if (Parents.empty())
      break;
    for (const DynTypedNode &Parent : Parents) {
      if (const auto *Field = Parent.get<FieldDecl>())
        return beforeItsValueUse(bodyOf(Field, Context), Use);
      if (const auto *Variable = Parent.get<VarDecl>();
          Variable && !Variable->hasLocalStorage() &&
          !isa<ParmVarDecl>(Variable))
        return beforeItsValueUse(bodyOf(Variable, Context), Use);
    }
    // Up the code it is written in, a statement before a declaration (the
    // closure class of a lambda isn't where its captures are initialized).
    DynTypedNode Up = Parents[0];
    for (const DynTypedNode &Parent : Parents)
      if (Parent.get<Stmt>()) {
        Up = Parent;
        break;
      }
    if (const auto *Function = Up.get<FunctionDecl>())
      In = Function;
    else if (const auto *Method = Up.get<ObjCMethodDecl>())
      In = Method;
    else if (const auto *Capture = Up.get<VarDecl>();
             Capture && Capture->isInitCapture())
      ; // On to the lambda whose capture it initializes.
    else if (const auto *Declared = Up.get<Decl>())
      In = Declared->getDeclContext();
    Nodes.assign(1, Up);
  }
  const Decl *Root = In ? rootOfContext(In, Context) : nullptr;
  return Root && beforeItsValueUse(bodyOf(Root, Context), Use);
}

bool onObjectPath(const Expr *Object, bool Arrow, ASTContext &Context) {
  if (!Object)
    return false;
  // The root of the body it is in, as of a local (rootOf).
  const DeclContext *In = nullptr;
  llvm::SmallVector<DynTypedNode, 2> Nodes{DynTypedNode::create(*Object)};
  for (int Depth = 0; !Nodes.empty() && !In && Depth < 256; ++Depth) {
    const DynTypedNodeList Parents = Context.getParents(Nodes.front());
    if (Parents.empty())
      break;
    if (const auto *Function = Parents[0].get<FunctionDecl>())
      In = Function;
    else if (const auto *Method = Parents[0].get<ObjCMethodDecl>())
      In = Method;
    else if (const auto *Declared = Parents[0].get<Decl>())
      In = Declared->getDeclContext();
    Nodes.assign(1, Parents[0]);
  }
  const Decl *Root = In ? rootOfContext(In, Context) : nullptr;
  if (!Root)
    return false;
  const CPath Path = receiverPath(Object, Arrow, bodyOf(Root, Context));
  // Every step on the path TO the annotated declaration by the one test of
  // a creditable step (creditableMemberStep, rounds 336, 360, 361), of
  // every kind: a by-value member, and a pointer or owner member that is
  // dereferenced; none through a `mutable` member or a member of a union.
  // The annotated declaration itself, not on it, may be mutable (round 349).
  return Path.Valid && llvm::all_of(Path.Steps, [](const auto &Step) {
           const auto *Field = dyn_cast<FieldDecl>(Step.first);
           return (Step.second != CPath::Member &&
                   Step.second != CPath::Deref) ||
                  !Field || creditableMemberStep(Field);
         });
}

//===----------------------------------------------------------------------===//
// What reaches a use of a tracked local
//===----------------------------------------------------------------------===//

namespace {
struct CReaching {
  bool Told = false;
  /// What a parameter is given can reach.
  bool Given = false;
  /// The values; of a step, the location stepped (Stored).
  llvm::SmallVector<std::pair<const Expr *, bool>, 4> Values;
};
} // namespace

static CReaching reachingAt(const VarDecl *Local, const Stmt *At,
                            const CBody &Body) {
  CReaching Result;
  // In a lambda called in place, by reference: where it is called.
  for (const Expr *Closure : Body.closuresAround(At, Local)) {
    const auto *Lambda = dyn_cast<LambdaExpr>(Closure);
    if (!Lambda || !Body.calledInPlace(Lambda))
      return Result;
    At = aboveIn(Body, Lambda);
    while (At && !isa<CallExpr>(At))
      At = aboveIn(Body, At);
    if (!At)
      return Result;
  }
  CSlot Slot;
  Slot.Variable = Local;
  const CSlotValues Held = localSlotValues(Slot, At, Body.Context);
  if (!Held.Told)
    return Result;
  Result.Told = true;
  for (const CSlotValue &Each : Held.Values) {
    switch (Each.Kind) {
    case CSlotValue::EKind::Value:
      if (!Each.Value)
        return CReaching();
      Result.Values.push_back({Each.Value, false});
      break;
    case CSlotValue::EKind::Stored:
      if (!Each.Value)
        return CReaching();
      Result.Values.push_back({Each.Value, true});
      break;
    case CSlotValue::EKind::Given:
      Result.Given = true;
      break;
    case CSlotValue::EKind::Address:
      return CReaching();
    }
  }
  return Result;
}

/// Whether \p Type is that of a slot: a pointer, an iterator or a handle, a
/// class with `*` or `->` (A5, rounds 331, 334).
static bool isSlotType(QualType Type, const ASTContext &Context) {
  if (Type.isNull())
    return false;
  if (Type->isPointerType() || isIteratorType(Type))
    return true;
  const CXXRecordDecl *Class = Type->getAsCXXRecordDecl();
  if (!Class || !Class->hasDefinition())
    return false;
  for (const OverloadedOperatorKind Kind : {OO_Star, OO_Arrow}) {
    llvm::SmallVector<const NamedDecl *, 4> Found;
    lookupMember(Class->getDefinition(),
                 Context.DeclarationNames.getCXXOperatorName(Kind),
                 /*NonStatic=*/false, Found);
    if (!Found.empty())
      return true;
  }
  return false;
}

bool isExtendingReference(const VarDecl *Local) {
  if (!Local || !Local->getType()->isReferenceType() || !Local->getInit())
    return false;
  const auto *Temporary =
      dyn_cast<MaterializeTemporaryExpr>(ignoreParenNoOp(Local->getInit()));
  return Temporary && Temporary->getExtendingDecl() == Local;
}

CTrackedValues trackedValuesAt(const VarDecl *Local, const Stmt *At) {
  CTrackedValues Result;
  const Decl *Root = Local ? rootOf(Local) : nullptr;
  if (!Root || !At)
    return Result;
  const CBody &Body = bodyOf(Root, Local->getASTContext());
  // A local reference to a slot, by its own referent type: followed to the
  // local whose name, or that of another such reference, is its
  // initializer, and judged by its values at the use; bound to a
  // conditional, a comma or a cast, nothing; else by its initializer.
  // One that extends the lifetime of a temporary is a local of the
  // temporary's type made with its value, on exactly that path (round 337).
  if (Local->getType()->isReferenceType() && !isExtendingReference(Local)) {
    const Expr *Init = Local->getInit();
    if (!Init || isa<ParmVarDecl>(Local))
      return Result;
    // A slot by its referent type, of a reference too (round 331): a
    // pointer, an iterator or a handle, a class with `*` or `->` (A5); a
    // reference to plain data is followed like any reference.
    // Also a by-reference init capture, a local reference like any other
    // (round 339).
    auto IsSlot = [](const VarDecl *Variable) {
      return Variable &&
             (Variable->hasLocalStorage() || Variable->isInitCapture()) &&
             isSlotType(Variable->getType().getNonReferenceType(),
                        Variable->getASTContext());
    };
    const Expr *Bare = ignoreParenNoOp(Init);
    // By its own referent type alone (round 334): a reference to plain
    // data is judged by its initializer where it is made.
    if (!IsSlot(Local)) {
      Result.Kind = CTrackedValues::EKind::NotSlot;
      return Result;
    }
    // A reference to a slot bound to the bare name of a local slot: that
    // local's values at the use.
    if (const auto *Bound = dyn_cast<DeclRefExpr>(Bare);
        Bound && IsSlot(dyn_cast<VarDecl>(Bound->getDecl()))) {
      const auto *Slot = cast<VarDecl>(Bound->getDecl());
      if (Slot == Local)
        return Result;
      CTrackedValues Of = trackedValuesAt(Slot, At);
      if (Of.Kind == CTrackedValues::EKind::NotSlot)
        Of.Kind = CTrackedValues::EKind::Nothing;
      if (!Of.Of)
        Of.Of = Slot;
      if (!Of.OfUse)
        Of.OfUse = Bound;
      return Of;
    }
    // Bound to a conditional, a comma or a cast, which can choose a local
    // slot whose value at the use can't be told from here, nothing; to
    // anything else, a member or what a call gives, by its initializer.
    Result.Kind = isa<AbstractConditionalOperator, ExplicitCastExpr>(Bare) ||
                          (isa<BinaryOperator>(Bare) &&
                           cast<BinaryOperator>(Bare)->isCommaOp())
                      ? CTrackedValues::EKind::Nothing
                      : CTrackedValues::EKind::NotSlot;
    return Result;
  }
  Result.Kind = CTrackedValues::EKind::Nothing;
  if (!isTrackedLocal(Local))
    return Result;
  Result.Of = Local;
  // Of class type, an iterator or a handle, which the flow doesn't tell: by
  // its one initializer when nothing changes it.
  if (Local->getType().getNonReferenceType()->isRecordType()) {
    if (Body.assigned(Local) || !Local->getInit())
      return Result;
    Result.Kind = CTrackedValues::EKind::Values;
    const Expr *Init = Local->getInit();
    if (const auto *Temporary =
            dyn_cast<MaterializeTemporaryExpr>(ignoreParenNoOp(Init));
        Temporary && Temporary->getExtendingDecl() == Local)
      Init = Temporary->getSubExpr();
    Result.Values.push_back({Init, false});
    return Result;
  }
  const CReaching Reaching = reachingAt(Local, At, Body);
  if (!Reaching.Told)
    return Result;
  Result.Kind = CTrackedValues::EKind::Values;
  Result.Given = Reaching.Given;
  Result.Values = Reaching.Values;
  // Of one that extends a temporary, its initializer is the temporary's
  // value (round 337).
  for (auto &[Value, Stored] : Result.Values)
    if (const auto *Temporary =
            dyn_cast_or_null<MaterializeTemporaryExpr>(ignoreParenNoOp(Value));
        !Stored && Temporary && Temporary->getExtendingDecl() == Local)
      Value = Temporary->getSubExpr();
  return Result;
}

//===----------------------------------------------------------------------===//
// A. DMibSetInConstructor
//===----------------------------------------------------------------------===//

/// Whether \p Field is verified as `DMibSetInConstructor`: as a const
/// member would be, so not `mutable` nor a reference.
static bool isFixedField(const FieldDecl *Field) {
  return Field && !Field->isMutable() && !Field->getType()->isReferenceType() &&
         setInConstructorOfDeclaration(Field);
}

/// Whether \p Field is a member that is const itself, which the credit
/// treats as never changing.
static bool isConstField(const FieldDecl *Field) {
  return Field && !Field->isMutable() && !Field->getType()->isReferenceType() &&
         Field->getType().isConstQualified();
}

/// Whether \p Callee, a free function given a non-const reference as \p
/// Parameter by \p Call, has a const twin (A4): an overload declared before
/// the call, in the same scope (through the same using-declaration when the
/// call found it so), callable with the arguments written, that takes that
/// parameter by reference to const and is otherwise the same.
static bool freeConstTwin(const CallExpr *Call, const FunctionDecl *Callee,
                          const ParmVarDecl *Parameter,
                          const ASTContext &Context) {
  if (isa<CXXMethodDecl>(Callee))
    return false;
  const FunctionTemplateDecl *Template = Callee->getPrimaryTemplate();
  const FunctionDecl *Pattern =
      Template ? Template->getTemplatedDecl() : Callee;
  const unsigned Index = Parameter->getFunctionScopeIndex();
  if (Index >= Pattern->getNumParams())
    return false;
  const QualType Taken = Pattern->getParamDecl(Index)->getType();
  if (!Taken->isLValueReferenceType() ||
      Taken.getNonReferenceType().isConstQualified())
    return false;
  const unsigned Written = llvm::count_if(
      Call->arguments(),
      [](const Expr *Argument) { return !isa<CXXDefaultArgExpr>(Argument); });
  const auto *Named =
      dyn_cast<DeclRefExpr>(Call->getCallee()->IgnoreParenImpCasts());
  const auto *Shadow =
      Named ? dyn_cast<UsingShadowDecl>(Named->getFoundDecl()) : nullptr;
  const SourceManager &SM = Context.getSourceManager();
  for (const NamedDecl *Found :
       snapshotOf(Pattern->getDeclContext()->getRedeclContext()->lookup(
           Pattern->getDeclName()))) {
    const FunctionDecl *Candidate = nullptr;
    if (const auto *Other = dyn_cast<FunctionTemplateDecl>(Found)) {
      if (Template)
        Candidate = Other->getTemplatedDecl();
    } else if (!Template)
      Candidate = dyn_cast<FunctionDecl>(Found);
    if (!Candidate || Candidate == Pattern || Candidate->isDeleted() ||
        Candidate->getNumParams() != Pattern->getNumParams() ||
        Candidate->getMinRequiredArguments() > Written ||
        (Candidate->getTrailingRequiresClause() &&
         !Pattern->getTrailingRequiresClause()) ||
        !SM.isBeforeInTranslationUnit(Candidate->getLocation(),
                                      Call->getBeginLoc()))
      continue;
    if (Shadow) {
      const BaseUsingDecl *Using = Shadow->getIntroducer();
      if (!Using || llvm::none_of(Using->shadows(),
                                  [&](const UsingShadowDecl *Each) {
                                    const NamedDecl *Target =
                                        Each->getTargetDecl();
                                    return Target == Found ||
                                           Target == Candidate;
                                  }))
        continue;
    }
    bool Same = true;
    for (unsigned i = 0; Same && i < Candidate->getNumParams(); ++i) {
      const QualType Theirs = Candidate->getParamDecl(i)->getType();
      const QualType Ours = Pattern->getParamDecl(i)->getType();
      Same = i == Index
                 ? Theirs->isLValueReferenceType() &&
                       Context.hasSameType(
                           Theirs.getNonReferenceType(),
                           Ours.getNonReferenceType().withConst())
                 : Context.hasSameType(Theirs, Ours);
    }
    if (Same)
      return true;
  }
  return false;
}

namespace {
/// Whether \p Loop, the loop variable of a range-for, stands for an element
/// (round 336): its initializer, past the one look-through
/// (ignoreParenNoOp), is a glvalue of the element with no temporary
/// materialized; with \p Loaded, held by value, the value loaded from such
/// a glvalue. A converted element, or an `operator*` that returns by value,
/// gives a per-iteration temporary: a local, not a part and not an entry.
/// The one helper of every list that judges a range-for.
static bool boundToElement(const VarDecl *Loop, bool Loaded) {
  const Expr *Init = Loop ? Loop->getInit() : nullptr;
  if (!Init)
    return false;
  Init = ignoreParenNoOp(Init);
  if (Loaded) {
    if (const auto *Load = dyn_cast<ImplicitCastExpr>(Init);
        Load && Load->getCastKind() == CK_LValueToRValue)
      Init = ignoreParenNoOp(Load->getSubExpr());
    else if (const auto *Copy = dyn_cast<CXXConstructExpr>(Init);
             Copy && Copy->getNumArgs() == 1 && Copy->getConstructor() &&
             Copy->getConstructor()->isCopyOrMoveConstructor())
      Init = ignoreParenNoOp(Copy->getArg(0));
    else
      return false;
  }
  return Init->isGLValue() && !isa<MaterializeTemporaryExpr>(Init);
}

} // namespace

/// Whether \p Child, in \p S, discards its value: a closed list of statement
/// positions (round 330), an expression statement in a compound statement
/// or as the body or else of an if, a while, a do, a for, a range-for, a
/// switch, a case or a label, and a for's init and increment; any other
/// parent, an inline-asm operand included, isn't a discard.
static bool discards(const Stmt *S, const Stmt *Child) {
  if (!S || !Child)
    return false;
  if (isa<CompoundStmt>(S))
    return true;
  if (const auto *If = dyn_cast<IfStmt>(S))
    return Child == If->getThen() || Child == If->getElse();
  if (const auto *While = dyn_cast<WhileStmt>(S))
    return Child == While->getBody();
  if (const auto *Do = dyn_cast<DoStmt>(S))
    return Child == Do->getBody();
  if (const auto *For = dyn_cast<ForStmt>(S))
    return Child == For->getBody() || Child == For->getInit() ||
           Child == For->getInc();
  // Also the hidden iterator's step, a discarded value (round 340).
  if (const auto *Range = dyn_cast<CXXForRangeStmt>(S))
    return Child == Range->getBody() || Child == Range->getInc();
  if (const auto *Switch = dyn_cast<SwitchStmt>(S))
    return Child == Switch->getBody();
  if (const auto *Case = dyn_cast<SwitchCase>(S))
    return Child == Case->getSubStmt();
  if (const auto *Label = dyn_cast<LabelStmt>(S))
    return Child == Label->getSubStmt();
  return false;
}

/// A member function called on it (A3).
static bool holdsCallable(QualType Type, const ASTContext &Context);
static const CXXMethodDecl *fixedTwinOf(const CallExpr *Call,
                                        const CXXMethodDecl *Method,
                                        const Expr *Receiver,
                                        const ASTContext &Context);

/// The const twin of \p Method called by \p Call on \p Receiver (A3):
/// constTwinOf, or the one const overload that isn't volatile callable with
/// the arguments written, on what isn't volatile; none where a deleted const
/// overload that isn't volatile would be chosen instead of a volatile twin.
static const CXXMethodDecl *fixedTwinOf(const CallExpr *Call,
                                        const CXXMethodDecl *Method,
                                        const Expr *Receiver,
                                        const ASTContext &Context) {
  const CXXMethodDecl *Twin = constTwinOf(Method, Context, Receiver);
  // Also one that is the same but const, beside a const volatile one, which
  // a call on what is const doesn't choose: the one const overload that isn't
  // volatile callable with the arguments written, on what isn't volatile.
  const QualType Object =
      Receiver ? (Receiver->getType()->isPointerType()
                      ? Receiver->getType()->getPointeeType()
                      : Receiver->getType())
               : QualType();
  if (!Twin && !Method->getPrimaryTemplate() && !Object.isNull() &&
      !Object.isVolatileQualified()) {
    const unsigned Written = llvm::count_if(
        Call->arguments(),
        [](const Expr *Argument) { return !isa<CXXDefaultArgExpr>(Argument); }) -
        (isa<CXXOperatorCallExpr>(Call) ? 1 : 0);
    const CXXMethodDecl *Only = nullptr;
    unsigned Viable = 0;
    for (const NamedDecl *Each :
         snapshotOf(Method->getParent()->lookup(Method->getDeclName()))) {
      const auto *Other = dyn_cast<CXXMethodDecl>(Each->getUnderlyingDecl());
      if (!Other || Other == Method || !Other->isConst() ||
          Other->isVolatile() || Other->isStatic() ||
          Other->getMinRequiredArguments() > Written ||
          Other->getNumParams() < Written)
        continue;
      ++Viable;
      Only = Other;
    }
    if (Viable == 1 && !Only->isDeleted() &&
        Only->getRefQualifier() == Method->getRefQualifier() &&
        !Only->getTrailingRequiresClause() &&
        Only->getNumParams() == Method->getNumParams() &&
        llvm::all_of(llvm::zip(Only->parameters(), Method->parameters()),
                     [&](const auto &Pair) {
                       return Context.hasSameType(std::get<0>(Pair)->getType(),
                                                  std::get<1>(Pair)->getType());
                     }))
      Twin = Only;
  }
  if (!Twin)
    return nullptr;
  // Not callable where a deleted const overload that isn't volatile would be
  // chosen instead.
  if (Twin->isVolatile())
    for (const NamedDecl *Each :
         snapshotOf(Method->getParent()->lookup(Method->getDeclName())))
      if (const auto *Other = dyn_cast<CXXMethodDecl>(Each->getUnderlyingDecl());
          Other && Other->isDeleted() && Other->isConst() &&
          !Other->isVolatile() &&
          Other->getNumParams() == Method->getNumParams() &&
          llvm::all_of(llvm::zip(Other->parameters(), Method->parameters()),
                       [&](const auto &Pair) {
                         return Context.hasSameType(
                             std::get<0>(Pair)->getType(),
                             std::get<1>(Pair)->getType());
                       }))
        return nullptr;
  return Twin;
}

uint32_t fixedConstTwins(const Expr *Call, ASTContext &Context) {
  const auto *Function = dyn_cast_or_null<CallExpr>(Call);
  const FunctionDecl *Callee =
      Function ? Function->getDirectCallee() : nullptr;
  if (!Callee)
    return 0;
  if (const auto *Method = dyn_cast<CXXMethodDecl>(Callee)) {
    const Expr *Receiver = receiverOf(Function, Method).Object;
    return Receiver && !Method->isStatic() &&
                   fixedTwinOf(Function, Method, Receiver, Context)
               ? 1u
               : 0u;
  }
  uint32_t Mask = 0;
  for (const Expr *Argument : Function->arguments()) {
    const ParmVarDecl *Bound = parameterOfArgument(Function, Callee, Argument);
    if (!Bound || Bound->getFunctionScopeIndex() >= 32 ||
        !Bound->getType()->isLValueReferenceType())
      continue;
    if (freeConstTwin(Function, Callee, Bound, Context))
      Mask |= 1u << Bound->getFunctionScopeIndex();
  }
  return Mask;
}

bool isVerifiedFixedField(const FieldDecl *Field) {
  return isFixedField(Field);
}

bool isVerifiedConstField(const FieldDecl *Field) {
  return isConstField(Field);
}

//===----------------------------------------------------------------------===//
// Holder operations (A7, the report restored after the audit of the
// differential; brought back from before round 325, cb05c0d90314, and
// trimmed): the credit of a DMibSetInConstructor member stays on a fixed
// path and doesn't rely on this report.
//===----------------------------------------------------------------------===//

namespace {
/// What a memberwise operation does to an object: the target of a copy or
/// move assignment, or the source of a move construction or move
/// assignment.
enum class EMemberwise {
  CopyTarget,
  MoveTarget,
  MoveConstructSource,
  MoveAssignSource
};

/// The special member function an operation of a kind selects on a class:
/// declared and not deleted, or one clang declares implicitly when it is
/// needed (Implicit); of a move, the copy when there is no move (Copy).
struct CSelected {
  const CXXMethodDecl *Method = nullptr;
  bool Implicit = false;
  bool Copy = false;
  bool Found = false;
};
} // namespace

static bool isMoveKind(EMemberwise Kind) {
  return Kind != EMemberwise::CopyTarget;
}

static bool isTargetKind(EMemberwise Kind) {
  return Kind == EMemberwise::CopyTarget || Kind == EMemberwise::MoveTarget;
}

/// The operation \p Kind selects on an object of \p Class (an rvalue for a
/// move, so a move when there is one, else the copy).
static CSelected selectedOperation(const CXXRecordDecl *Class,
                                   EMemberwise Kind) {
  CSelected Result;
  if (!Class || !Class->hasDefinition())
    return Result;
  Class = Class->getDefinition();
  const bool Construct = Kind == EMemberwise::MoveConstructSource;
  // Of a copy, the one an rvalue or a const source binds to (a parameter
  // by value or a reference to const) before one taking a reference to
  // non-const.
  auto Declared = [&](bool Move) -> const CXXMethodDecl * {
    const CXXMethodDecl *Other = nullptr;
    auto Consider = [&](const CXXMethodDecl *Method) -> bool {
      if (Method->isDeleted())
        return false;
      const QualType Parameter =
          Method->getParamDecl(Method->isExplicitObjectMemberFunction() ? 1 : 0)
              ->getType();
      if (Move || !Parameter->isReferenceType() ||
          Parameter.getNonReferenceType().isConstQualified())
        return true;
      if (!Other)
        Other = Method;
      return false;
    };
    if (Construct) {
      for (const CXXConstructorDecl *Constructor : snapshotOf(Class->ctors()))
        if ((Move ? Constructor->isMoveConstructor()
                  : Constructor->isCopyConstructor()) &&
            Consider(Constructor))
          return Constructor;
      return Other;
    }
    for (const CXXMethodDecl *Method : snapshotOf(Class->methods()))
      if ((Move ? Method->isMoveAssignmentOperator()
                : Method->isCopyAssignmentOperator()) &&
          Consider(Method))
        return Method;
    return Other;
  };
  auto NeedsImplicit = [&](bool Move) {
    if (Construct)
      return Move ? Class->needsImplicitMoveConstructor()
                  : Class->needsImplicitCopyConstructor();
    return Move ? Class->needsImplicitMoveAssignment()
                : Class->needsImplicitCopyAssignment();
  };
  if (isMoveKind(Kind)) {
    if ((Result.Method = Declared(true)) || NeedsImplicit(true)) {
      Result.Implicit = !Result.Method;
      Result.Found = true;
      return Result;
    }
  }
  Result.Method = Declared(false);
  Result.Implicit = !Result.Method && NeedsImplicit(false);
  Result.Found = Result.Method || Result.Implicit;
  Result.Copy = isMoveKind(Kind);
  return Result;
}

/// Whether \p Method, the operation a call resolved to, is defaulted,
/// wherever it is defaulted (also out of line), or implicit.
static bool defaultedOperation(const FunctionDecl *Method) {
  if (!Method)
    return false;
  if (const FunctionDecl *Definition = Method->getDefinition())
    return Definition->isDefaulted();
  return !Method->isUserProvided();
}

static bool defaultedSelection(const CSelected &Selected) {
  return Selected.Found &&
         (Selected.Implicit || defaultedOperation(Selected.Method));
}

/// The kind the members of an object get when \p Selected runs on it as
/// \p Kind: a move that falls back to the copy copies them.
static EMemberwise memberKind(EMemberwise Kind, const CSelected &Selected) {
  if (!Selected.Copy)
    return Kind;
  return isTargetKind(Kind) ? EMemberwise::CopyTarget : Kind;
}

static bool sourceChanged(QualType Type, EMemberwise Kind,
                          const ASTContext &Context);

namespace {
/// Of each (class, kind), the members memberwiseChanged gives, and of each
/// (type, kind), what sourceChanged answers (round 361): a class that
/// holds another several times, at each of many levels, is a DAG of types,
/// told once per type, not once per path. By-value containment has no
/// cycles, so nothing is cut off and nothing cut off is kept.
struct CMemberwiseFacts {
  std::map<std::pair<const CXXRecordDecl *, int>,
           llvm::SmallVector<const FieldDecl *, 2>>
      Changed;
  std::map<std::pair<const void *, int>, bool> Source;
};
} // namespace

/// Of an object of \p Class on which the DEFAULTED operation \p Kind runs,
/// memberwise, the members declared DMibSetInConstructor it changes, at any
/// depth through members and bases whose own operation of that kind is
/// defaulted too (a user-written one is judged in its own body; a move that
/// copies doesn't change the source).
static void memberwiseChanged(const CXXRecordDecl *Class, EMemberwise Kind,
                              const ASTContext &Context,
                              llvm::SmallVectorImpl<const FieldDecl *> &Out) {
  if (!Class || !Class->hasDefinition())
    return;
  Class = Class->getDefinition();
  auto &Changed = astCache<CMemberwiseFacts>(Context).Changed;
  const std::pair<const CXXRecordDecl *, int> Key{Class,
                                                  static_cast<int>(Kind)};
  if (const auto It = Changed.find(Key); It != Changed.end()) {
    Out.append(It->second.begin(), It->second.end());
    return;
  }
  Changed[Key];
  llvm::SmallVector<const FieldDecl *, 2> Found;
  auto Into = [&](QualType Type) {
    Type = Context.getBaseElementType(Type);
    if (Type.isConstQualified() && !isTargetKind(Kind))
      return;
    const CXXRecordDecl *Inner = Type->getAsCXXRecordDecl();
    if (!Inner)
      return;
    const CSelected Selected = selectedOperation(Inner, Kind);
    if (!defaultedSelection(Selected) || (Selected.Copy && !isTargetKind(Kind)))
      return;
    memberwiseChanged(Inner, memberKind(Kind, Selected), Context, Found);
  };
  for (const CXXBaseSpecifier &Base : Class->bases())
    Into(Base.getType());
  for (const FieldDecl *Field : snapshotOf(Class->fields())) {
    if (Field->getType()->isReferenceType())
      continue;
    if (isFixedField(Field) &&
        (isTargetKind(Kind) || sourceChanged(Field->getType(), Kind, Context)))
      Found.push_back(Field);
    Into(Field->getType());
  }
  llvm::SmallPtrSet<const FieldDecl *, 8> Seen;
  llvm::SmallVector<const FieldDecl *, 2> Unique;
  for (const FieldDecl *Field : Found)
    if (Seen.insert(Field).second)
      Unique.push_back(Field);
  astCache<CMemberwiseFacts>(Context).Changed[Key] = Unique;
  Out.append(Unique.begin(), Unique.end());
}

/// Whether an object of \p Type, the source of the move \p Kind, is changed
/// by it: not one trivially copyable, nor one the move copies (a const one,
/// one with no move); one whose move is written for it is (it moves out of
/// it); a defaulted one when it changes a member or a base.
static bool sourceChangedOf(QualType Type, EMemberwise Kind,
                            const ASTContext &Context) {
  if (Type.isConstQualified())
    return false;
  // An owner (OwnerTypes) moved from gives what it owns away, whatever its
  // declaration in a translation unit shows of its layout.
  if (Type->isRecordType()) {
    const CVocabulary &Vocabulary = vocabulary();
    for (const CNameList *Owners :
         {&Vocabulary.SharedOwnerTypes, &Vocabulary.WeakOwnerTypes,
          &Vocabulary.UniqueOwnerTypes, &Vocabulary.BufferOwnerTypes,
          &Vocabulary.SharedBufferOwnerTypes})
      if (matchesTypeName(Type, Owners->names(), Context))
        return true;
  }
  if (Type.isTriviallyCopyableType(Context))
    return false;
  const CXXRecordDecl *Class = Type->getAsCXXRecordDecl();
  if (!Class || !Class->hasDefinition())
    return false;
  const CSelected Selected = selectedOperation(Class, Kind);
  if (!Selected.Found || Selected.Copy)
    return false;
  if (!defaultedSelection(Selected))
    return true;
  Class = Class->getDefinition();
  for (const CXXBaseSpecifier &Base : Class->bases())
    if (sourceChanged(Base.getType(), Kind, Context))
      return true;
  for (const FieldDecl *Field : snapshotOf(Class->fields()))
    if (!Field->getType()->isReferenceType() &&
        sourceChanged(Field->getType(), Kind, Context))
      return true;
  return false;
}

static bool sourceChanged(QualType Type, EMemberwise Kind,
                          const ASTContext &Context) {
  Type = Context.getBaseElementType(Type);
  auto &Source = astCache<CMemberwiseFacts>(Context).Source;
  const std::pair<const void *, int> Key{Type.getAsOpaquePtr(),
                                         static_cast<int>(Kind)};
  if (const auto It = Source.find(Key); It != Source.end())
    return It->second;
  Source[Key] = false;
  const bool Changed = sourceChangedOf(Type, Kind, Context);
  astCache<CMemberwiseFacts>(Context).Source[Key] = Changed;
  return Changed;
}

/// Whether \p Class has a `swap` of its own that a `std::ranges::swap` of
/// two of its objects finds and calls (declared in its namespace or a
/// friend of it, not deleted): then that function is what runs, judged in
/// its own body.
static bool ownSwap(const CXXRecordDecl *Class) {
  if (!Class || !Class->hasDefinition())
    return false;
  Class = Class->getDefinition();
  auto Takes = [&](const FunctionDecl *Function) {
    if (!Function || !Function->getIdentifier() ||
        Function->getName() != "swap" || Function->getNumParams() != 2)
      return false;
    for (const ParmVarDecl *Parameter : Function->parameters()) {
      const QualType Type = Parameter->getType();
      if (!Type->isLValueReferenceType())
        return false;
      const CXXRecordDecl *Of =
          Type.getNonReferenceType()->getAsCXXRecordDecl();
      if (!Of || Of->getCanonicalDecl() != Class->getCanonicalDecl())
        return false;
    }
    return true;
  };
  auto Usable = [&](const NamedDecl *Each) {
    const auto *Function = dyn_cast<FunctionDecl>(Each->getUnderlyingDecl());
    if (const auto *Template =
            dyn_cast<FunctionTemplateDecl>(Each->getUnderlyingDecl()))
      Function = Template->getTemplatedDecl();
    return Takes(Function) && !Function->isDeleted();
  };
  for (const FriendDecl *Friend : snapshotOf(Class->friends()))
    if (const NamedDecl *Named = Friend->getFriendDecl();
        Named && Usable(Named))
      return true;
  const DeclContext *Namespace = Class->getDeclContext()->getRedeclContext();
  if (!Namespace->isNamespace() && !Namespace->isTranslationUnit())
    return false;
  const IdentifierInfo &Swap = Class->getASTContext().Idents.get("swap");
  for (const NamedDecl *Each : snapshotOf(Namespace->lookup(&Swap)))
    if (Usable(Each))
      return true;
  return false;
}

namespace {
/// An operation on an object as a whole that changes what it holds.
struct CHolderOperation {
  const Expr *At = nullptr;
  /// The objects it changes, each with the kinds it does to it.
  llvm::SmallVector<std::pair<const Expr *, llvm::SmallVector<EMemberwise, 2>>,
                    2>
      Changed;
  /// Of a swap or an exchange, which selects the operations on the class:
  /// they count where they are defaulted.
  bool Helper = false;
};
} // namespace

/// The holder operation \p S is (A7): a defaulted copy or move assignment
/// (its target, and of a move its source), a defaulted move construction
/// (its source), or a swap or an exchange through the helpers recognised by
/// name (SwapFunctions, ExchangeFunctions), not one written for the class,
/// which move-construct from and move-assign what they are given.
static std::optional<CHolderOperation> holderOperation(const Stmt *S) {
  CHolderOperation Operation;
  if (const auto *Construct = dyn_cast<CXXConstructExpr>(S)) {
    const CXXConstructorDecl *Constructor = Construct->getConstructor();
    if (!Constructor || !Constructor->isMoveConstructor() ||
        Construct->getNumArgs() < 1 || !defaultedOperation(Constructor))
      return std::nullopt;
    Operation.At = Construct;
    Operation.Changed.push_back(
        {Construct->getArg(0), {EMemberwise::MoveConstructSource}});
    return Operation;
  }
  const auto *Call = dyn_cast<CallExpr>(S);
  if (!Call)
    return std::nullopt;
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Call->getDirectCallee());
  if (Method &&
      (Method->isCopyAssignmentOperator() ||
       Method->isMoveAssignmentOperator()) &&
      defaultedOperation(Method)) {
    const CReceiver Receiver = receiverOf(Call, Method);
    if (!Receiver.Object)
      return std::nullopt;
    const bool Move = Method->isMoveAssignmentOperator();
    Operation.At = Call;
    Operation.Changed.push_back(
        {Receiver.Object,
         {Move ? EMemberwise::MoveTarget : EMemberwise::CopyTarget}});
    if (Move && Call->getNumArgs() >= 1)
      Operation.Changed.push_back({Call->getArg(Call->getNumArgs() - 1),
                                   {EMemberwise::MoveAssignSource}});
    return Operation;
  }
  // A swap or an exchange through the recognised helpers, not one written
  // for the class.
  const llvm::SmallVector<const Expr *, 2> Replaced = replacedObjects(Call);
  if (Replaced.empty())
    return std::nullopt;
  Operation.At = Call;
  Operation.Helper = true;
  const llvm::SmallVector<EMemberwise, 2> Both{EMemberwise::MoveConstructSource,
                                               EMemberwise::MoveTarget};
  for (const Expr *Object : Replaced)
    Operation.Changed.push_back({Object, Both});
  return Operation;
}

llvm::SmallVector<const Expr *, 2> replacedObjects(const Stmt *S) {
  llvm::SmallVector<const Expr *, 2> Replaced;
  const auto *Call = dyn_cast_or_null<CallExpr>(S);
  if (!Call)
    return Replaced;
  const FunctionDecl *Callee = Call->getDirectCallee();
  const bool RangesSwap =
      isa<CXXOperatorCallExpr>(Call) && Call->getNumArgs() == 3 &&
      cast<CXXOperatorCallExpr>(Call)->getOperator() == OO_Call && [&] {
        const auto *Object =
            dyn_cast<DeclRefExpr>(Call->getArg(0)->IgnoreParenImpCasts());
        return Object && Object->getDecl()->getIdentifier() &&
               Object->getDecl()->getName() == "swap";
      }();
  if (!Callee || (isa<CXXMethodDecl>(Callee) && !RangesSwap))
    return Replaced;
  const StringRef Name =
      Callee->getIdentifier() ? identifierTextOf(Callee) : StringRef();
  const bool Swap =
      RangesSwap || (Call->getNumArgs() == 2 && isSwapFunction(Name));
  const bool Exchange = Call->getNumArgs() == 2 && isExchangeFunction(Name);
  if (!Swap && !Exchange)
    return Replaced;
  if (!RangesSwap && !Callee->isInStdNamespace() &&
      !Callee->isTemplateInstantiation() && Name != "fg_Swap" &&
      Name != "fg_Exchange")
    return Replaced;
  const unsigned First = RangesSwap ? 1 : 0;
  // `std::ranges::swap` calls the class's own swap when it has one.
  if (RangesSwap) {
    QualType Type = Call->getArg(First)->getType().getNonReferenceType();
    if (ownSwap(Type->getBaseElementTypeUnsafe()->getAsCXXRecordDecl()))
      return Replaced;
  }
  Replaced.push_back(Call->getArg(First));
  if (Swap)
    Replaced.push_back(Call->getArg(First + 1));
  return Replaced;
}

//===----------------------------------------------------------------------===//
// Declaration helpers the new engine's rows and the credit ask (the proofs of
// lists B and E that used them too were removed)
//===----------------------------------------------------------------------===//

static bool holdsCallable(QualType Type, const ASTContext &Context);

bool ownerAccessorGivesElement(const CallExpr *Call,
                               const CXXMethodDecl *Method, QualType Owner,
                               const ParmVarDecl *Receiver,
                               const ASTContext &Context,
                               llvm::ArrayRef<llvm::StringRef> NodeStable,
                               bool CheckArguments) {
  if (!Call || !Method)
    return false;
  Owner = Owner.getNonReferenceType();
  if (Owner->isPointerType())
    Owner = Owner->getPointeeType();
  if (!isDeclaredOwnerType(Owner, Context, NodeStable) ||
      Method->isVariadic() ||
      (Method->isVirtual() && !Method->hasAttr<FinalAttr>() &&
       !Method->getParent()->hasAttr<FinalAttr>()))
    return false;
  const QualType Result = Method->getReturnType();
  if (!isEntryOfOwnerType(Result, Owner, Context))
    return false;
  if (!CheckArguments)
    return true;
  const QualType Referent = Result->isPointerType()
                                ? Result->getPointeeType()
                                : Result.getNonReferenceType();
  const Expr *Object = nullptr;
  llvm::SmallVector<const Expr *, 4> Arguments;
  bindCallArguments(Call, Method, Object, Arguments);
  for (unsigned i = 0; i < Arguments.size() && i < Method->getNumParams();
       ++i) {
    const ParmVarDecl *Parameter = Method->getParamDecl(i);
    if (Parameter == Receiver || !Arguments[i])
      continue;
    if (argumentCanGiveBack(Parameter->getType(), Arguments[i], Referent,
                            Context))
      return false;
  }
  return true;
}

bool holdsCallableAnywhere(QualType Of, const ASTContext &Context) {
  // Each type once (round 361): an any-search, a type seen again holds
  // nothing the first visit didn't find; a type DAG is walked in time
  // linear in its types, not its paths.
  llvm::SmallPtrSet<const clang::Type *, 16> Seen;
  TCRecursive<bool(QualType, int)> HoldsCallable = [&](QualType Type,
                                                       int Depth) -> bool {
    Type = Type.getCanonicalType();
    if (Depth > 16)
      return true;
    if (!Seen.insert(Type.getTypePtr()).second)
      return false;
    if (const ArrayType *Array = Context.getAsArrayType(Type))
      return HoldsCallable(Array->getElementType(), Depth + 1);
    if (Type->isFunctionPointerType() || Type->isFunctionReferenceType() ||
        Type->isMemberFunctionPointerType() || Type->isFunctionType())
      return true;
    const CXXRecordDecl *Class = Type->getAsCXXRecordDecl();
    if (!Class || !Class->hasDefinition())
      return false;
    Class = Class->getDefinition();
    if (Class->isLambda() || holdsCallable(Type, Context))
      return true;
    bool ArgumentsTold = true;
    for (const QualType Argument : templateTypeArguments(Class, &ArgumentsTold))
      if (HoldsCallable(Argument, Depth + 1))
        return true;
    if (!ArgumentsTold)
      return true;
    for (const CXXBaseSpecifier &Base : Class->bases())
      if (HoldsCallable(Base.getType(), Depth + 1))
        return true;
    for (const FieldDecl *Field : snapshotOf(Class->fields()))
      if (HoldsCallable(Field->getType(), Depth + 1))
        return true;
    return false;
  };
  return HoldsCallable(Of, 0);
}

//===----------------------------------------------------------------------===//
// What the new engine asks of the holder operations and the roots (the
// verification of the members that never change, list A, was removed)
//===----------------------------------------------------------------------===//

llvm::SmallVector<std::pair<const Expr *, llvm::SmallVector<const FieldDecl *, 4>>,
                  2>
holderChangedMembers(const Stmt *S, const ASTContext &Context) {
  llvm::SmallVector<
      std::pair<const Expr *, llvm::SmallVector<const FieldDecl *, 4>>, 2>
      Result;
  const std::optional<CHolderOperation> Operation =
      S ? holderOperation(S) : std::nullopt;
  if (!Operation)
    return Result;
  // As CVerifier::holder judges it; where the object is and who acts on it
  // are the rule's.
  for (const auto &[Object, Kinds] : Operation->Changed) {
    if (!Object || Object->isInstantiationDependent())
      continue;
    QualType Type = Object->getType().getNonReferenceType();
    if (Type->isPointerType())
      Type = Type->getPointeeType();
    const CXXRecordDecl *Class =
        Type->getBaseElementTypeUnsafe()->getAsCXXRecordDecl();
    if (!Class)
      continue;
    llvm::SmallVector<const FieldDecl *, 4> Fields;
    for (const EMemberwise Kind : Kinds) {
      if (Operation->Helper) {
        const CSelected Selected = selectedOperation(Class, Kind);
        if (!defaultedSelection(Selected) ||
            (Selected.Copy && !isTargetKind(Kind)))
          continue;
        memberwiseChanged(Class, memberKind(Kind, Selected), Context, Fields);
        continue;
      }
      memberwiseChanged(Class, Kind, Context, Fields);
    }
    llvm::SmallVector<const FieldDecl *, 4> Unique;
    for (const FieldDecl *Field : Fields)
      if (!llvm::is_contained(Unique, Field))
        Unique.push_back(Field);
    if (!Unique.empty())
      Result.push_back({Object, std::move(Unique)});
  }
  return Result;
}

/// Whether the loop variable \p Loop of a range-for over an annotated
/// collection holds by value the type an entry of \p Of is stored as: a
/// pointer to its element type, or of the intrusive form the element (B,
/// round 326); not a proxy or anything else by value.
bool storedByValue(const VarDecl *Loop, const FieldDecl *Of,
                   const ASTContext &Context) {
  // Loaded from the element itself (boundToElement, round 336).
  if (!Loop || !Of || Loop->getType()->isReferenceType() ||
      !boundToElement(Loop, /*Loaded=*/true))
    return false;
  const QualType Type = Loop->getType().getCanonicalType();
  return isElementTypeOf(Type, Of->getType(), Context) ||
         (Type->isPointerType() &&
          isElementTypeOf(Type->getPointeeType(), Of->getType(), Context));
}

bool lambdaInType(const LambdaExpr *Lambda, ASTContext &Context) {
  if (!Lambda)
    return false;
  DynTypedNode Node = DynTypedNode::create(*Lambda);
  for (int Depth = 0; Depth < 256; ++Depth) {
    const auto Parents = Context.getParents(Node);
    if (Parents.empty())
      return false;
    Node = Parents[0];
    if (Node.get<TypeLoc>() || Node.get<QualType>())
      return true;
    if (Node.get<Decl>())
      return false;
  }
  return false;
}

/// Whether the call operator \p Method is of a lambda written in a type
/// (lambdaInType), found through the parents of its body.
static bool operatorOfLambdaInType(const CXXMethodDecl *Method,
                                   ASTContext &Context) {
  const Stmt *Body = Method ? Method->getBody() : nullptr;
  if (!Body)
    return false;
  for (const DynTypedNode &Parent : Context.getParents(*Body))
    if (const auto *Lambda = Parent.get<LambdaExpr>();
        Lambda && Lambda->getLambdaClass() == Method->getParent())
      return lambdaInType(Lambda, Context);
  // The closure class, whose parent is the lambda expression where the body
  // is the method's (a lambda at namespace or class scope).
  for (const DynTypedNode &Parent : Context.getParents(*Method->getParent()))
    if (const auto *Lambda = Parent.get<LambdaExpr>())
      return lambdaInType(Lambda, Context);
  return lambdaInType(lambdaOfCallOperator(Method, Context), Context);
}

bool isVerifiedRoot(const Decl *Root, const ASTContext &Context) {
  if (!Root || Root->isImplicit() || Root->isInvalidDecl())
    return false;
  if (Context.getSourceManager().isInSystemHeader(Root->getLocation()))
    return false;
  if (const auto *Function = dyn_cast<FunctionDecl>(Root)) {
    const auto *Method = dyn_cast<CXXMethodDecl>(Function);
    // A lambda's call operator is read with the function that makes it, but
    // the instantiated call operator of a generic lambda, whose body that
    // function holds only as a pattern, is a body of its own.
    // Also the call operator of a lambda written in a type, which no body
    // walk reaches (lambdaInType, round 342).
    if (!Function->doesThisDeclarationHaveABody() || Function->isDefaulted() ||
        Function->isDeleted() ||
        (Method && Method->getParent()->isLambda() &&
         !Method->isFunctionTemplateSpecialization() &&
         !operatorOfLambdaInType(Method, const_cast<ASTContext &>(Context))))
      return false;
  } else if (const auto *Method = dyn_cast<ObjCMethodDecl>(Root)) {
    // An Objective-C method definition, a root like a function's (round
    // 341).
    if (!Method->hasBody())
      return false;
  } else if (const auto *Field = dyn_cast<FieldDecl>(Root)) {
    if (!Field->getInClassInitializer())
      return false;
  } else if (const auto *Parameter = dyn_cast<ParmVarDecl>(Root)) {
    if (!Parameter->hasDefaultArg() || Parameter->hasUninstantiatedDefaultArg())
      return false;
  } else if (const auto *Variable = dyn_cast<VarDecl>(Root)) {
    if (!Variable->getInit() || Variable->getParentFunctionOrMethod())
      return false;
  } else
    return false;
  // Not an uninstantiated pattern: what clang instantiated is read instead,
  // each instantiation as its own body.
  if (isExternInstantiation(Root) || Root->isTemplated())
    return false;
  return true;
}

//===----------------------------------------------------------------------===//
// C. DMibKeepsGivenFunction: the declaration helpers the new engine's rows of
// it ask (the verification of the body, list C, was removed)
//===----------------------------------------------------------------------===//

/// Whether a parameter of type \p Type can hold a callable: of a template
/// parameter type, a function pointer or reference, or a class with a call
/// operator found by member lookup, also inherited or a template.
static bool holdsCallable(QualType Type, const ASTContext &Context) {
  Type = Type.getNonReferenceType();
  if (isa<TemplateTypeParmType>(Type.getCanonicalType()))
    return true;
  if (Type->isFunctionPointerType() || Type->isFunctionType())
    return true;
  // A class with a call operator, by member lookup with its bases: the
  // instantiated class when there is one (round 330); only of a class not
  // instantiated its template and partial specializations, where a base
  // that depends on its parameters is followed to that base's template, and
  // one that can't be (a template parameter, an alias, a dependent nested
  // name) counts as possibly callable.
  // Each record and template once (round 361): an any-search over the
  // dependent bases and partial specializations, which branch at every
  // level; a depth cap alone made it exponential, and its cut-off gave "no
  // call". Past a depth no real code reaches it is possibly callable.
  TCRecursive<bool(const CXXRecordDecl *, int)> HasCall;
  TCRecursive<bool(const ClassTemplateDecl *, int)> TemplateHasCall;
  llvm::SmallPtrSet<const CXXRecordDecl *, 16> SeenRecords;
  llvm::SmallPtrSet<const ClassTemplateDecl *, 16> SeenTemplates;
  HasCall = [&](const CXXRecordDecl *Record, int Depth) -> bool {
    if (!Record || !Record->hasDefinition())
      return false;
    if (Depth > 64)
      return true;
    Record = Record->getDefinition();
    if (!SeenRecords.insert(Record).second)
      return false;
    if (Record->isLambda())
      return true;
    llvm::SmallVector<const NamedDecl *, 4> Found;
    lookupMember(Record, Context.DeclarationNames.getCXXOperatorName(OO_Call),
                 /*NonStatic=*/false, Found);
    if (!Found.empty())
      return true;
    for (const CXXBaseSpecifier &Base : Record->bases()) {
      if (!Base.getType()->isDependentType())
        continue;
      const auto *Written = Base.getType()->getAs<TemplateSpecializationType>();
      const auto *Template =
          Written ? dyn_cast_or_null<ClassTemplateDecl>(
                        Written->getTemplateName().getAsTemplateDecl())
                  : nullptr;
      if (!Template || TemplateHasCall(Template, Depth + 1))
        return true;
    }
    return false;
  };
  TemplateHasCall = [&](const ClassTemplateDecl *Template, int Depth) -> bool {
    if (!SeenTemplates.insert(Template->getCanonicalDecl()).second)
      return false;
    if (HasCall(Template->getTemplatedDecl(), Depth))
      return true;
    llvm::SmallVector<ClassTemplatePartialSpecializationDecl *, 4> Partials;
    const_cast<ClassTemplateDecl *>(Template)->getPartialSpecializations(
        Partials);
    return llvm::any_of(Partials, [&](const CXXRecordDecl *Partial) {
      return HasCall(Partial, Depth);
    });
  };
  const CXXRecordDecl *Record = Type->getAsCXXRecordDecl();
  if (Record && Record->hasDefinition())
    return HasCall(Record, 0);
  const ClassTemplateDecl *Template = nullptr;
  if (const auto *Specialization =
          dyn_cast_or_null<ClassTemplateSpecializationDecl>(Record))
    Template = Specialization->getSpecializedTemplate();
  else if (!Record)
    if (const auto *Written = Type->getAs<TemplateSpecializationType>())
      Template = dyn_cast_or_null<ClassTemplateDecl>(
          Written->getTemplateName().getAsTemplateDecl());
  return Template ? TemplateHasCall(Template, 0) : HasCall(Record, 0);
}

/// The parameter of the pattern \p Parameter, of \p Function, is made from,
/// or itself.
static const ParmVarDecl *writtenParameter(const FunctionDecl *Function,
                                           const ParmVarDecl *Parameter) {
  if (isTemplateInstantiation(Function->getTemplateSpecializationKind()))
    if (const ParmVarDecl *Patterned =
            patternParameterOf(Function, Parameter->getFunctionScopeIndex()))
      return Patterned;
  return Parameter;
}

/// Whether the parameter \p Parameter of \p Function is told whether it can
/// hold a callable where \p Function is: not a parameter of a type that
/// depends on a template parameter other than one of a template parameter
/// type itself, which is told on each instantiation.
static bool callableTold(const ParmVarDecl *Parameter) {
  const QualType Type = Parameter->getType().getNonReferenceType();
  return !Type->isDependentType() ||
         isa<TemplateTypeParmType>(Type.getCanonicalType());
}

/// Whether \p Parameter of \p Function, of the class form, is of the
/// keeper's own class, reference and const stripped, on the instantiation
/// (round 335): a copy or move constructor or assignment, or a forwarding
/// constructor template chosen for a keeper argument, copies a keeper and
/// is never one of the kept parameters.
/// Whatever the exact types (round 349): the argument's own class declared
/// DMibKeepsGivenFunction, or derived from such a class (a derived keeper,
/// another specialization of the keeper template), is a keeper copied too.
static bool ownClassParameter(const FunctionDecl *Function,
                              const ParmVarDecl *Parameter) {
  const CXXRecordDecl *Own = nonMemberOperatorClass(Function);
  if (const auto *Method = dyn_cast<CXXMethodDecl>(Function); !Own && Method)
    Own = Method->getParent();
  const CXXRecordDecl *Of =
      Parameter->getType().getNonReferenceType()->getAsCXXRecordDecl();
  if (!Own || !Of)
    return false;
  if (Of->getCanonicalDecl() == Own->getCanonicalDecl() ||
      keepsGivenFunction(Of))
    return true;
  const CXXRecordDecl *Definition = Of->getDefinition();
  return Definition && Definition->hasDefinition() &&
         !Definition->forallBases([](const CXXRecordDecl *Base) {
           return !keepsGivenFunction(Base);
         });
}

/// Whether what the walk of a kept parameter \p Parameter starts from is a
/// keeper (round 353): the class of the kept parameter itself, before any
/// copy, slicing or conversion, is, or derives from, a class declared
/// DMibKeepsGivenFunction. Decided once, at the origin.
static bool keeperOrigin(const ParmVarDecl *Parameter) {
  const CXXRecordDecl *Of =
      Parameter
          ? Parameter->getType().getNonReferenceType()->getAsCXXRecordDecl()
          : nullptr;
  if (!Of)
    return false;
  if (keepsGivenFunction(Of))
    return true;
  const CXXRecordDecl *Definition = Of->getDefinition();
  return Definition && Definition->hasDefinition() &&
         !Definition->forallBases([](const CXXRecordDecl *Base) {
           return !keepsGivenFunction(Base);
         });
}

/// Whether parameter \p Index of \p Function is kept by its own declaration,
/// the function or the parameter form, not the class form (round 353).
static bool keptByOwnDeclaration(const FunctionDecl *Function, unsigned Index);

/// Whether \p Construct copies a keeper as a copy constructor does, besides
/// a copy or move constructor (round 336): a constructor of a class declared
/// DMibKeepsGivenFunction with exactly one parameter, as written (no pack),
/// of the class's own type, given exactly that one argument; every other
/// constructor is judged by the C1 constructor branch. Given what started
/// from a keeper (\p Keeper, keeperOrigin), any such constructor is looked
/// through, but one whose parameter is kept by its own declaration, which
/// vouches (round 353).
static bool keeperCopyConstructor(const CXXConstructorDecl *Constructor,
                                  unsigned nArguments, bool Keeper) {
  // Whether the class form covers THE CODE THAT RUNS (round 356): an
  // inherited constructor is its base's, an explicit specialization has
  // only its own annotation (keepsGivenFunctionByClass), never the class the
  // constructor is written for.
  if (!Constructor || nArguments != 1 ||
      Constructor->getNumParams() != 1 ||
      !keepsGivenFunctionByClass(Constructor))
    return false;
  const FunctionDecl *Written = Constructor;
  if (const FunctionTemplateDecl *Template = Constructor->getPrimaryTemplate())
    Written = Template->getTemplatedDecl();
  if (Written->getNumParams() != 1 ||
      Written->getParamDecl(0)->isParameterPack())
    return false;
  if (keptByOwnDeclaration(Constructor, 0))
    return false;
  return ownClassParameter(Constructor, Constructor->getParamDecl(0)) || Keeper;
}

/// Whether \p Parameter of \p Function is its object operand, never a kept
/// parameter however declared (round 333): the first parameter of a
/// non-member operator, an explicit object parameter.
static bool objectOperand(const FunctionDecl *Function,
                          const ParmVarDecl *Parameter) {
  const auto *Method = dyn_cast<CXXMethodDecl>(Function);
  // The first operand of a non-member binary operator whatever its type, a
  // class, a function pointer, a scalar (round 356).
  const bool BinaryOperator = !Method && Function->isOverloadedOperator() &&
                              Function->getNumParams() == 2;
  return Parameter->getFunctionScopeIndex() == 0 &&
         (BinaryOperator || nonMemberOperatorClass(Function) ||
          (Method && Method->isExplicitObjectMemberFunction()));
}

/// The parameters of \p Function that can hold a callable (holdsCallable),
/// decided where their types are told: of an instantiation on its own types
/// (round 324), one written of a template parameter type always; one made
/// of a parameter pack never.
static llvm::SmallVector<unsigned, 2>
callableParameters(const FunctionDecl *Function) {
  llvm::SmallVector<unsigned, 2> Found;
  for (const ParmVarDecl *Parameter : Function->parameters()) {
    if (objectOperand(Function, Parameter))
      continue;
    const ParmVarDecl *Written = writtenParameter(Function, Parameter);
    if (!Written || Written->isParameterPack() || !callableTold(Parameter))
      continue;
    if (isa<TemplateTypeParmType>(
            Written->getType().getNonReferenceType().getCanonicalType()) ||
        holdsCallable(Parameter->getType(), Function->getASTContext()))
      Found.push_back(Parameter->getFunctionScopeIndex());
  }
  return Found;
}

/// What \p Function is declared from: of an instantiation, its pattern.
static const FunctionDecl *declaredFrom(const FunctionDecl *Function) {
  for (int Depth = 0; Function && Depth < 8; ++Depth) {
    const FunctionDecl *Pattern = Function->getTemplateInstantiationPattern();
    if (!Pattern || Pattern == Function)
      break;
    Function = Pattern;
  }
  return Function;
}

/// Of keptFunctionParameters, what the function's own declaration states:
/// the parameter or the function form; \p Stated whether either is written
/// (then no class form applies).
static llvm::SmallVector<const ParmVarDecl *, 1>
keptDeclaredParameters(const FunctionDecl *Function, bool &Stated) {
  llvm::SmallVector<const ParmVarDecl *, 1> Kept;
  Stated = false;
  // Of the code that runs, the base's constructor of an inheriting one
  // (functionThatRuns, round 347), whose parameters are at the same places.
  Function = functionThatRuns(Function);
  if (!Function)
    return Kept;
  // On a parameter: that one, never the object operand (objectOperand).
  for (const ParmVarDecl *Parameter : Function->parameters())
    if (!objectOperand(Function, Parameter) &&
        keepsGivenFunctionParameter(Function,
                                    Parameter->getFunctionScopeIndex()))
      Kept.push_back(Parameter);
  if (!Kept.empty()) {
    Stated = true;
    return Kept;
  }
  if (keepsGivenFunctionItself(Function)) {
    // On the function: the one parameter that can hold a callable, decided
    // on the function itself, of an instantiation on its own types
    // (callableParameters).
    Stated = true;
    const llvm::SmallVector<unsigned, 2> Callable =
        callableParameters(Function);
    if (Callable.size() == 1)
      Kept.push_back(Function->getParamDecl(Callable.front()));
  }
  return Kept;
}

static bool keptByOwnDeclaration(const FunctionDecl *Function, unsigned Index) {
  bool Stated = false;
  return Function &&
         llvm::any_of(keptDeclaredParameters(Function, Stated),
                      [&](const ParmVarDecl *Parameter) {
                        return Parameter->getFunctionScopeIndex() == Index;
                      });
}

llvm::SmallVector<const ParmVarDecl *, 1>
keptFunctionParameters(const FunctionDecl *Function) {
  // Of the code that runs, the base's constructor of an inheriting one
  // (functionThatRuns, round 347), whose parameters are at the same places.
  Function = functionThatRuns(Function);
  if (!Function)
    return {};
  bool Stated = false;
  llvm::SmallVector<const ParmVarDecl *, 1> Kept =
      keptDeclaredParameters(Function, Stated);
  if (Stated)
    return Kept;
  // A constructor or an operator of a class declared so: each parameter that
  // can hold a callable, by the one routine of the function form
  // (callableParameters, round 331): one made of a parameter pack never.
  // Never the object operand (callableParameters, rounds 332, 333), nor a
  // parameter of the keeper's own class (ownClassParameter, round 335).
  // Only where the class form covers the function (round 339): one that
  // merely has an annotated parameter, also its object operand, never.
  if (keepsGivenFunctionByClass(Function))
    for (const unsigned Index : callableParameters(Function))
      if (!ownClassParameter(Function, Function->getParamDecl(Index)))
        Kept.push_back(Function->getParamDecl(Index));
  return Kept;
}

const ParmVarDecl *keptObjectOperand(const FunctionDecl *Function) {
  if (!Function || Function->getNumParams() == 0)
    return nullptr;
  const ParmVarDecl *First = Function->getParamDecl(0);
  return objectOperand(Function, First) &&
                 keepsGivenFunctionParameter(Function, 0)
             ? First
             : nullptr;
}

bool keepsGivenFunctionAt(const FunctionDecl *Function, unsigned iParameter) {
  return llvm::any_of(keptFunctionParameters(Function),
                      [&](const ParmVarDecl *Parameter) {
                        return Parameter->getFunctionScopeIndex() == iParameter;
                      });
}

std::optional<unsigned>
misplacedKeepsGivenFunction(const FunctionDecl *Function) {
  if (!Function || isLambdaFunction(Function))
    return std::nullopt;
  // Decided where it is told: a declaration with a parameter whose type isn't
  // told there (callableTold) on each instantiation of it, an instantiation
  // only of such a declaration.
  const FunctionDecl *Written = declaredFrom(Function);
  // Also a non-member operator whose first parameter's type is dependent:
  // whether that is the object operand is told on the instantiation (round
  // 339).
  const bool Undecided =
      llvm::any_of(Written->parameters(),
                   [](const ParmVarDecl *Parameter) {
                     return !callableTold(Parameter);
                   }) ||
      (Written->isOverloadedOperator() && !isa<CXXMethodDecl>(Written) &&
       Written->getNumParams() >= 1 &&
       Written->getParamDecl(0)->getType()->isDependentType());
  if (Written == Function ? Undecided : !Undecided)
    return std::nullopt;
  // Written on the declaration itself; of an instantiation on the first
  // declaration of what it is made from, also when the template has a
  // separate definition, or is an out-of-line member of a class template,
  // whose copy of it is inherited (round 331).
  const FunctionDecl *Annotated =
      Written == Function ? Written : Written->getFirstDecl();
  if (!llvm::any_of(snapshotOf(Annotated->specific_attrs<AnnotateAttr>()),
                    [](const AnnotateAttr *Attribute) {
                      return Attribute->getAnnotation() ==
                                 AnnotationKeepsGivenFunction &&
                             !Attribute->isInherited();
                    }))
    return std::nullopt;
  // Stated on a parameter too, which says which one.
  for (const ParmVarDecl *Parameter : Function->parameters())
    if (keepsGivenFunctionParameter(Function, Parameter->getFunctionScopeIndex()))
      return std::nullopt;
  const unsigned Count = callableParameters(Function).size();
  if (Count == 1)
    return std::nullopt;
  return Count;
}

bool keepsGivenFunctionVerified(const FunctionDecl *Function,
                                const ASTContext &Context) {
  if (!keepsGivenFunction(Function) || !isVerifiedRoot(Function, Context))
    return false;
  // A constructor or an operator the class annotation covers is trusted,
  // by the credit side's own test; one explicitly specialized is covered
  // only by its own annotation and verified (round 328).
  return !keepsGivenFunctionByClass(Function);
}

/// Whether \p Callee vouches by its declaration for what started from a
/// keeper or not (\p Keeper, keeperOrigin) given to its parameter \p Index:
/// the ONE test of every C1 path (round 354), a direct call, a constructor,
/// `operator =`, other operators and an actor call. A parameter kept by the
/// callee's own declaration (the function or the parameter form) vouches
/// whatever it is given; only then the class form (\p ClassForm), never for
/// a keeper. An actor call (C1(e)) only by its target's own declaration.
static bool vouchesForOrigin(const FunctionDecl *Callee, unsigned Index,
                             bool Keeper, bool ClassForm) {
  if (!Callee)
    return false;
  if (keptByOwnDeclaration(Callee, Index))
    return keepsGivenFunction(Callee);
  if (!ClassForm || Keeper)
    return false;
  return keepsGivenFunction(Callee) && keepsGivenFunctionAt(Callee, Index);
}

bool keeperOriginOf(const ParmVarDecl *Parameter) {
  return keeperOrigin(Parameter);
}

bool keeperVouches(const FunctionDecl *Callee, unsigned Index, bool Keeper,
                   bool ClassForm) {
  return vouchesForOrigin(Callee, Index, Keeper, ClassForm);
}

bool keeperCopyLookedThrough(const CXXConstructorDecl *Constructor,
                             unsigned nArguments, bool Keeper) {
  return Constructor && !keptByOwnDeclaration(Constructor, 0) &&
         (Constructor->isCopyOrMoveConstructor() ||
          keeperCopyConstructor(Constructor, nArguments, Keeper));
}

bool keeperObjectOperand(const FunctionDecl *Function,
                         const ParmVarDecl *Parameter) {
  return Function && Parameter && objectOperand(Function, Parameter);
}

} // namespace clang::tidy::malterlib
