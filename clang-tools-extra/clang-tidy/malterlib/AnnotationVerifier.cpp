//===--- AnnotationVerifier.cpp - clang-tidy ------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// The closed list of VERIFY-GRAMMAR.md, A to C, one body at a time. Each
// function below answers one question of the list and returns "accepted"
// only on a line of it; every other path reports.
//
//===----------------------------------------------------------------------===//

#include "AnnotationVerifier.h"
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

/// Whether \p Type, a pointer, points to const.
static bool pointeeConst(QualType Type) {
  return Type->isPointerType() && Type->getPointeeType().isConstQualified();
}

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
  /// The range-for whose range or loop variable \p Variable is.
  const CXXForRangeStmt *rangeForOf(const VarDecl *Variable) const {
    return RangeFors.lookup(Variable);
  }
  /// Whether \p Inner is \p Outer or within it.
  bool within(const Stmt *Inner, const Stmt *Outer) const;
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
  /// What untracks \p Local but binding a local reference to it (rounds
  /// 349, 351): what the reference names is told by the designation, not
  /// here.
  const Stmt *untrackingButReferences(const VarDecl *Local) const;
  bool assigned(const VarDecl *Local) const;

  const Decl *Root;
  ASTContext &Context;
  /// The nodes in the order they are written.
  llvm::SmallVector<const Stmt *, 64> Order;
  /// The variables declared in it.
  llvm::SmallVector<const VarDecl *, 8> Variables;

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
  llvm::DenseMap<const VarDecl *, const CXXForRangeStmt *> RangeFors;
  struct CLocalFacts {
    const Stmt *Untracking = nullptr;
    const Stmt *UntrackingOther = nullptr;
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
  Variables.push_back(Variable);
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

/// Of \p Await, the call of the promise's `await_transform` it makes, or
/// null (round 352).
static const CallExpr *awaitTransformCall(const CoawaitExpr *Await) {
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
        return Member;
      if (Method && isa<CXXConversionDecl>(Method))
        At = Member->getImplicitObjectArgument();
      else
        break;
    } else
      break;
  }
  return nullptr;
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
  Order.push_back(S);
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
  if (const auto *Range = dyn_cast<CXXForRangeStmt>(S)) {
    if (const VarDecl *Variable = Range->getLoopVariable())
      RangeFors[Variable] = Range;
    if (const auto *RangeStatement =
            dyn_cast_or_null<DeclStmt>(Range->getRangeStmt()))
      if (RangeStatement->isSingleDecl())
        if (const auto *Variable =
                dyn_cast<VarDecl>(RangeStatement->getSingleDecl()))
          RangeFors[Variable] = Range;
  }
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

bool CBody::within(const Stmt *Inner, const Stmt *Outer) const {
  const Stmt *At = Inner;
  for (int Depth = 0; At && Depth < 256; ++Depth) {
    if (At == Outer)
      return true;
    const CNode Parent = parentOf(At);
    if (const auto *Variable = Parent.get<VarDecl>())
      At = declaredIn(Variable);
    else
      At = Parent.get<Stmt>();
  }
  return false;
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
    Earliest(Fact.UntrackingOther, At);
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

const Stmt *CBody::untrackingButReferences(const VarDecl *Local) const {
  if (!Facts.count(Local))
    localFacts(Local);
  return Facts[Local].UntrackingOther;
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

  bool operator==(const CPath &Other) const {
    return Valid && Other.Valid && Steps == Other.Steps;
  }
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

/// \p Path, of an object of \p From, followed to its member \p Of, through
/// the bases to the class that declares it; of the path a use \p At in
/// \p Body stands for (a function annotated with Of), none when Of is before
/// its value there, as any path (round 340).
static CPath memberPath(CPath Path, const CXXRecordDecl *From,
                        const FieldDecl *Of, const Stmt *At = nullptr,
                        const CBody *Body = nullptr) {
  if (!Path.Valid || !From || !Of)
    return {};
  if (At && Body && Path.isThis())
    if (const CInitializing In = initializingAt(*Body, At);
        In.Any && !allowedWhileInitializing(*Body, In, Of, true))
      return {};
  const auto *Owner = dyn_cast<CXXRecordDecl>(Of->getParent());
  if (!Owner)
    return {};
  if (From->getCanonicalDecl() != Owner->getCanonicalDecl()) {
    CXXBasePaths Bases(/*FindAmbiguities=*/true, /*RecordPaths=*/true,
                       /*DetectVirtual=*/true);
    if (!From->hasDefinition() || !From->isDerivedFrom(Owner, Bases) ||
        Bases.isAmbiguous(
            From->getASTContext().getCanonicalTagType(Owner)))
      return {};
    for (const CXXBasePathElement &Element : Bases.front())
      if (const CXXRecordDecl *Class =
              Element.Base->getType()->getAsCXXRecordDecl())
        Path.addBase(Class, Element.Base->isVirtual());
  }
  Path.Steps.push_back({Of->getCanonicalDecl(), CPath::Member});
  return Path;
}

/// The path of the object of the body of \p Function, a member function.
static CPath thisPath() {
  CPath Path;
  Path.Valid = true;
  return Path;
}

/// The object a member expression \p Use (or a name of a structured binding
/// of a member) is on.
static CPath objectOfUse(const Expr *Use, const CBody &Body) {
  const Expr *Named = Use->IgnoreParens();
  if (const auto *Ref = dyn_cast<DeclRefExpr>(Named))
    if (const auto *Binding = dyn_cast<BindingDecl>(Ref->getDecl()))
      Named = Binding->getBinding() ? Binding->getBinding()->IgnoreImplicit()
                                    : nullptr;
  const auto *Member = dyn_cast_or_null<MemberExpr>(Named);
  if (!Member)
    return {};
  return receiverPath(Member->getBase(), Member->isArrow(), Body);
}

//===----------------------------------------------------------------------===//
// Where a statement runs
//===----------------------------------------------------------------------===//

namespace {
struct CWhere {
  /// The class whose object it makes or ends there: of a constructor or the
  /// destructor, also in a lambda called in place there that isn't a
  /// coroutine, or a default member initializer.
  const CXXRecordDecl *Makes = nullptr;
  const NamedDecl *Where = nullptr;
  unsigned WhereKind = 0;
};
} // namespace

static CWhere whereIn(const CBody &Body, const Stmt *S) {
  CWhere Result;
  bool Leaves = false;
  for (const Expr *Closure : Body.closuresAround(S)) {
    Result.WhereKind = 1;
    const auto *Lambda = dyn_cast<LambdaExpr>(Closure);
    if (!Lambda) {
      Leaves = true;
      continue;
    }
    const CXXMethodDecl *Operator = Lambda->getCallOperator();
    if (!Body.calledInPlace(Lambda) ||
        isa_and_nonnull<CoroutineBodyStmt>(Operator->getBody()) ||
        llvm::any_of(Lambda->captures(), [](const LambdaCapture &Capture) {
          return Capture.capturesThis() &&
                 Capture.getCaptureKind() == LCK_StarThis;
        }))
      Leaves = true;
  }
  if (const auto *Method = dyn_cast<ObjCMethodDecl>(Body.Root))
    Result.Where = Method;
  else if (const auto *Function = dyn_cast<FunctionDecl>(Body.Root)) {
    Result.Where = diagnosticDecl(Function);
    if (!Leaves && isa<CXXConstructorDecl, CXXDestructorDecl>(Function))
      Result.Makes =
          cast<CXXMethodDecl>(Function)->getParent()->getCanonicalDecl();
  } else if (const auto *Field = dyn_cast<FieldDecl>(Body.Root)) {
    Result.Where = Field;
    Result.WhereKind = 2;
    if (!Leaves)
      Result.Makes = madeClassOf(Field);
  } else if (const auto *Variable = dyn_cast<VarDecl>(Body.Root)) {
    Result.Where = Variable;
    Result.WhereKind = 2;
  }
  return Result;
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

/// The explicit cast that takes const away from what \p Member, a const
/// member, designates, or a part of it (decided after the audit of the
/// differential, as before this work): `const_cast`, or a C-style or
/// functional cast that removes const, to a reference or a pointer, of it,
/// a by-value member of it that isn't `mutable` or a reference, an element
/// of it, or its address. Null for any other use.
static const ExplicitCastExpr *castAway(const MemberExpr *Member,
                                        const CBody &Body) {
  const Expr *Child = Member;
  for (int Depth = 0; Depth < 64; ++Depth) {
    const Stmt *Parent = Body.parentOf(Child).get<Stmt>();
    if (!Parent)
      return nullptr;
    if (const auto *Cast = dyn_cast<ExplicitCastExpr>(Parent)) {
      if (!isa<CXXConstCastExpr, CStyleCastExpr, CXXFunctionalCastExpr>(Cast))
        return nullptr;
      const QualType To = Cast->getTypeAsWritten();
      const bool Pointer = To->isPointerType();
      if (!Pointer && !To->isReferenceType())
        return nullptr;
      const QualType Target =
          Pointer ? To->getPointeeType() : To.getNonReferenceType();
      const QualType From =
          Pointer ? Child->getType()->getPointeeType() : Child->getType();
      return !From.isNull() && From.isConstQualified() &&
                     !Target.isConstQualified()
                 ? Cast
                 : nullptr;
    }
    if (const auto *Implicit = dyn_cast<ImplicitCastExpr>(Parent)) {
      switch (Implicit->getCastKind()) {
      case CK_NoOp:
      case CK_ArrayToPointerDecay:
      case CK_DerivedToBase:
      case CK_UncheckedDerivedToBase:
        break;
      default:
        return nullptr;
      }
    } else if (const auto *Outer = dyn_cast<MemberExpr>(Parent)) {
      const auto *Field = dyn_cast<FieldDecl>(Outer->getMemberDecl());
      if (Outer->getBase() != Child || Outer->isArrow() || !Field ||
          Field->isMutable() || Field->getType()->isReferenceType())
        return nullptr;
    } else if (const auto *Element = dyn_cast<ArraySubscriptExpr>(Parent)) {
      if (Element->getBase() != Child)
        return nullptr;
    } else if (const auto *Unary = dyn_cast<UnaryOperator>(Parent)) {
      if (Unary->getOpcode() != UO_AddrOf)
        return nullptr;
    } else if (!isa<ParenExpr>(Parent))
      return nullptr;
    Child = cast<Expr>(Parent);
  }
  return nullptr;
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
       Pattern->getDeclContext()->getRedeclContext()->lookup(
           Pattern->getDeclName())) {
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
/// What a followed expression is (A): what designates the member or a part
/// of it, a pointer into it, a handle into it, or a local that holds one of
/// those, named.
enum class EView { Object, Pointer, Handle, PointerLocal, HandleLocal };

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

/// The uses of one member declared `DMibSetInConstructor` (VERIFY-GRAMMAR
/// A): each function returns where the use is a change, null where it is a
/// line of the list.
class CFixedUses {
public:
  /// \p Constructing: in a constructor or the destructor of M's class acting
  /// on `this` (rounds 348, 349, RULES section 2) the same analysis runs as
  /// anywhere else; only the verdict differs by the nature of what is found
  /// (changed): that M is changed there (a write, a non-const call, a move
  /// out, also through a view that stays in its locals) is dropped, what the
  /// change gives followed on as a view; that a non-const view of M leaves
  /// (stored in a member or a global, returned, captured by a closure that
  /// leaves, given to a callee that keeps it) is reported.
  CFixedUses(const CBody &Body, bool Constructing = false)
      : Body(Body), Context(Body.Context), Constructing(Constructing) {}

  /// Of the cast that takes const away from a const member (decided after
  /// the audit of the differential, as before this work): what the cast
  /// gives is followed as a non-const view, but not into a call it is an
  /// argument of.
  bool CastAway = false;

  const Stmt *object(const Expr *E, int Depth);
  const Stmt *pointer(const Expr *E, int Depth);
  const Stmt *handle(const Expr *E, int Depth);
  const Stmt *field(const MemberExpr *Member, const FieldDecl *Field,
                    int Depth);
  const Stmt *named(const Expr *E, EView View, int Depth);

private:
  const Stmt *initialized(const VarDecl *Variable, const Expr *E, EView View,
                          int Depth);
  const Stmt *stored(const VarDecl *Local, const Expr *Origin, EView View,
                     int Depth);
  const Stmt *method(const CallExpr *Call, const CXXMethodDecl *Method,
                     const Expr *Receiver, int Depth);
  const Stmt *result(const Expr *Call, int Depth);
  const Stmt *accessor(const Expr *Call, int Depth);
  const Stmt *argument(const Expr *Call, const Expr *Argument, EView View,
                       int Depth);
  const Stmt *handleOperator(const CallExpr *Call, const Expr *Handle,
                             int Depth);
  const Stmt *changed(const Stmt *At, const Expr *Gives, int Depth);
  bool reaches(const VarDecl *Local, const Expr *Origin, const Stmt *At);
  static bool changeWhileConstructing(const Expr *Call,
                                      const FunctionDecl *Callee,
                                      const ParmVarDecl *Bound, bool Object,
                                      bool ActorCall);

  const CBody &Body;
  ASTContext &Context;
  /// Cleared for what a call that isn't on the allow-list
  /// (changeWhileConstructing) is given: judged as outside a constructor.
  bool Constructing;
  llvm::DenseSet<std::pair<const VarDecl *, const Expr *>> Followed;
};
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

/// The statement expression whose value \p E is, as its last statement, past
/// labels and attributes, or null.
static const Expr *statementValue(const CBody &Body, const Expr *E) {
  const Stmt *Last = E;
  for (int Depth = 0; Depth < 16; ++Depth) {
    const Stmt *Up = aboveIn(Body, Last);
    if (isa_and_nonnull<LabelStmt, AttributedStmt>(Up)) {
      Last = Up;
      continue;
    }
    const auto *Compound = dyn_cast_or_null<CompoundStmt>(Up);
    if (!Compound || Compound->body_empty() || Compound->body_back() != Last)
      return nullptr;
    return dyn_cast_or_null<StmtExpr>(aboveIn(Body, Compound));
  }
  return nullptr;
}

/// Whether \p E is an arm of \p Conditional that a constant condition never
/// chooses.
static bool neverChosen(const AbstractConditionalOperator *Conditional,
                        const Expr *E, const CBody &Body) {
  const Expr *Chosen = chosenValue(Conditional, &Body.Context);
  return Chosen && E != Conditional->getCond() && !Body.within(E, Chosen) &&
         !Body.within(Chosen, E);
}

const Stmt *CFixedUses::object(const Expr *E, int Depth) {
  if (Depth > 64)
    return E;
  // M as an xvalue, through a recognised move or a cast to an rvalue
  // reference, wherever it is and whatever it is given to: moving out of it
  // is a change (round 332).
  if (E->isXValue() && !Body.unevaluated(E) && !Constructing)
    return E;
  if (E->getType().isConstQualified() && !E->getType()->isReferenceType())
    return nullptr;
  const CNode Parent = Body.parentOf(E);
  if (const auto *Variable = Parent.get<VarDecl>())
    return initialized(Variable, E, EView::Object, Depth);
  // A reference member or parameter bound to it: only to const.
  if (const auto *Initializer = Parent.get<CXXCtorInitializer>()) {
    const FieldDecl *Member = Initializer->getAnyMember();
    return Member && Member->getType()->isReferenceType() &&
                   Member->getType().getNonReferenceType().isConstQualified()
               ? nullptr
               : E;
  }
  if (const auto *Field = Parent.get<FieldDecl>())
    return Field->getType()->isReferenceType() &&
                   Field->getType().getNonReferenceType().isConstQualified()
               ? nullptr
               : E;
  const Stmt *P = Parent.get<Stmt>();
  if (!P)
    return E;
  if (const auto *Up = dyn_cast<Expr>(P); Up && Up->isInstantiationDependent())
    return nullptr;
  if (const Expr *Value = statementValue(Body, E))
    return object(Value, Depth + 1);
  if (Body.unevaluated(E) || discards(P, E))
    return nullptr;
  if (isa<ParenExpr, ConstantExpr, ExprWithCleanups, CXXBindTemporaryExpr,
          GenericSelectionExpr, ChooseExpr, SubstNonTypeTemplateParmExpr>(P))
    return object(cast<Expr>(P), Depth + 1);
  if (const auto *Cast = dyn_cast<ImplicitCastExpr>(P)) {
    switch (Cast->getCastKind()) {
    case CK_NoOp:
    case CK_DerivedToBase:
    case CK_UncheckedDerivedToBase:
      return object(Cast, Depth + 1);
    case CK_LValueToRValue:
    case CK_ToVoid:
      return nullptr;
    case CK_ArrayToPointerDecay:
      return pointer(Cast, Depth + 1);
    default:
      return Cast;
    }
  }
  if (const auto *Cast = dyn_cast<ExplicitCastExpr>(P)) {
    const QualType To = Cast->getTypeAsWritten();
    if (To->isVoidType())
      return nullptr;
    if (To->isReferenceType())
      return To.getNonReferenceType().isConstQualified()
                 ? nullptr
                 : object(Cast, Depth + 1);
    return Cast;
  }
  if (const auto *Unary = dyn_cast<UnaryOperator>(P)) {
    switch (Unary->getOpcode()) {
    case UO_AddrOf:
      return pointer(Unary, Depth + 1);
    case UO_Real:
    case UO_Imag:
    case UO_Extension:
      return object(Unary, Depth + 1);
    default:
      // A step, of a prefix one what it gives, M itself.
      return changed(Unary, Unary->isGLValue() ? Unary : nullptr, Depth);
    }
  }
  if (const auto *Binary = dyn_cast<BinaryOperator>(P)) {
    if (Binary->getOpcode() == BO_Comma)
      return Binary->getLHS() == E ? nullptr : object(Binary, Depth + 1);
    // Assigned, giving M itself.
    if (Binary->isAssignmentOp() && Binary->getLHS() == E)
      return changed(Binary, Binary->isGLValue() ? Binary : nullptr, Depth);
    if (Binary->isPtrMemOp() && Binary->getLHS() == E) {
      if (Binary->getType()->isSpecificPlaceholderType(
              BuiltinType::BoundMember)) {
        const auto *Pointer =
            Binary->getRHS()->getType()->getAs<MemberPointerType>();
        const auto *Function =
            Pointer ? Pointer->getPointeeType()->getAs<FunctionProtoType>()
                    : nullptr;
        if (Function && Function->getMethodQuals().hasConst())
          return nullptr;
        // What the call made through it gives, followed on as a view as of
        // a member call (method), `(M.*pmGet)()` (round 353).
        const Expr *Call = Binary;
        for (CNode Up = Body.parentOf(Call);
             Up.get<Stmt>() && isa<ParenExpr>(Up.get<Stmt>());
             Up = Body.parentOf(Call))
          Call = cast<Expr>(Up.get<Stmt>());
        const auto *Made = dyn_cast_or_null<CXXMemberCallExpr>(
            Body.parentOf(Call).get<Stmt>());
        // A call that can't be found isn't dropped: reported; through a
        // pointer to member the callee isn't known directly, off the
        // allow-list (changeWhileConstructing, round 355): a view that
        // leaves, in a constructor too.
        if (!Made || Made->getCallee()->IgnoreParens() != Binary ||
            (Constructing &&
             !changeWhileConstructing(Made, Made->getDirectCallee(), nullptr,
                                      /*Object=*/true, /*ActorCall=*/false)))
          return Binary;
        return changed(Binary, Made, Depth);
      }
      return object(Binary, Depth + 1);
    }
    return Binary;
  }
  if (const auto *Conditional = dyn_cast<AbstractConditionalOperator>(P)) {
    if (Conditional->getCond() == E || neverChosen(Conditional, E, Body))
      return nullptr;
    return Conditional->isGLValue() ? object(Conditional, Depth + 1)
                                    : Conditional;
  }
  if (const auto *Member = dyn_cast<MemberExpr>(P)) {
    if (Member->getBase() != E)
      return Member;
    if (const auto *Field = dyn_cast<FieldDecl>(Member->getMemberDecl()))
      return field(Member, Field, Depth);
    if (isa<VarDecl>(Member->getMemberDecl()))
      return nullptr;
    const auto *Method = dyn_cast<CXXMethodDecl>(Member->getMemberDecl());
    const Stmt *Above = Member;
    while (isa_and_nonnull<ParenExpr>(Body.parentOf(Above).get<Stmt>()))
      Above = Body.parentOf(Above).get<Stmt>();
    const auto *Call = Body.parentOf(Above).get<CXXMemberCallExpr>();
    if (!Method || !Call || Call->getCallee() != Above)
      return Member;
    return method(Call, Method, E, Depth);
  }
  if (const auto *Call = dyn_cast<CallExpr>(P)) {
    const auto *Method =
        dyn_cast_or_null<CXXMethodDecl>(Call->getDirectCallee());
    if (Method && receiverOf(Call, Method).Object == E)
      return method(Call, Method, E, Depth);
    if (isRecognisedMoveOrForward(Call))
      return object(Call, Depth + 1);
    if (isBuiltinAddressOf(Call))
      return pointer(Call, Depth + 1);
    return argument(Call, E, EView::Object, Depth);
  }
  if (isa<CXXConstructExpr>(P))
    return argument(cast<Expr>(P), E, EView::Object, Depth);
  if (const auto *List = dyn_cast<InitListExpr>(P)) {
    // A braced initializer of one value is that value.
    if (List->getNumInits() == 1 &&
        (List->isGLValue() || (!List->getType()->isRecordType() &&
                               !List->getType()->isArrayType())))
      return object(List, Depth + 1);
    return List;
  }
  if (const auto *Return = dyn_cast<ReturnStmt>(P)) {
    const FunctionDecl *Function = Body.functionOf(Return);
    const QualType Type = Function ? Function->getReturnType() : QualType();
    return !Type.isNull() && Type->isReferenceType() &&
                   Type.getNonReferenceType().isConstQualified()
               ? nullptr
               : Return;
  }
  if (const auto *Return = dyn_cast<CoreturnStmt>(P)) {
    // As what the promise is given it by declares.
    const auto *Promise = dyn_cast_or_null<CallExpr>(Return->getPromiseCall());
    const FunctionDecl *Callee = Promise ? Promise->getDirectCallee() : nullptr;
    const QualType Type = Callee && Callee->getNumParams() >= 1
                              ? Callee->getParamDecl(0)->getType()
                              : QualType();
    return !Type.isNull() && (!Type->isReferenceType() ||
                              Type.getNonReferenceType().isConstQualified())
               ? nullptr
               : Return;
  }
  if (const auto *Lambda = dyn_cast<LambdaExpr>(P)) {
    // An init capture by reference, `[&r = m_Value]`, of a lambda called in
    // place, holds a view; any other capture of it, a closure that leaves.
    const LambdaCapture *Capture = Body.captureOf(E);
    const auto *Variable =
        Capture && Capture->capturesVariable()
            ? dyn_cast<VarDecl>(Capture->getCapturedVar())
            : nullptr;
    if (Variable && Variable->isInitCapture() && Body.calledInPlace(Lambda))
      return initialized(Variable, E, EView::Object, Depth);
    return Lambda;
  }
  if (const auto *Loop = dyn_cast<ArrayInitLoopExpr>(P)) {
    // An element-wise copy of an array, `auto [a, b] = M`, a capture by
    // copy (round 354): the copy of one element, judged by the element
    // class's copy constructor as the copy of a single member is: given to
    // a reference that isn't const, a change; what it gives is another
    // object.
    const Expr *Element = Loop->getSubExpr();
    for (int Level = 0; Element && Level < 16; ++Level) {
      Element = Element->IgnoreImplicit();
      if (const auto *Inner = dyn_cast<ArrayInitLoopExpr>(Element))
        Element = Inner->getSubExpr();
      else
        break;
    }
    const auto *Construct = dyn_cast_or_null<CXXConstructExpr>(Element);
    const CXXConstructorDecl *Constructor =
        Construct ? Construct->getConstructor() : nullptr;
    if (!Constructor)
      return nullptr;
    if (Constructor->getNumParams() == 0)
      return Loop;
    const QualType Parameter = Constructor->getParamDecl(0)->getType();
    return Parameter->isReferenceType() &&
                   !Parameter.getNonReferenceType().isConstQualified()
               ? changed(Loop, nullptr, Depth)
               : nullptr;
  }
  if (isa<CXXNoexceptExpr, UnaryExprOrTypeTraitExpr>(P))
    return nullptr;
  return P;
}

/// The step into a field \p Field of M or a view of it, ONE function for
/// `.` and `->` (round 357): the base's own class decides, for `->` the
/// pointee's. A `mutable` or reference member isn't a part of it. A data
/// member of a DECLARED OWNER that is a part of it, named on M's path, is
/// reported where it is named: the owner's internals aren't followed,
/// whatever is then done with them (round 359, replacing the following of
/// rounds 356 and 357). Any other member is a part of it.
const Stmt *CFixedUses::field(const MemberExpr *Member, const FieldDecl *Field,
                              int Depth) {
  if (Field->isMutable() || Field->getType()->isReferenceType())
    return nullptr;
  QualType Class = Member->getBase()->getType().getNonReferenceType();
  if (Member->isArrow() && Class->isPointerType())
    Class = Class->getPointeeType();
  if (isDeclaredOwnerType(Class, Context))
    return Member;
  return object(Member, Depth + 1);
}

const Stmt *CFixedUses::pointer(const Expr *E, int Depth) {
  if (Depth > 64)
    return E;
  if (pointeeConst(E->getType()))
    return nullptr;
  const CNode Parent = Body.parentOf(E);
  if (const auto *Variable = Parent.get<VarDecl>())
    return initialized(Variable, E, EView::Pointer, Depth);
  const Stmt *P = Parent.get<Stmt>();
  if (!P)
    return E;
  if (const auto *Up = dyn_cast<Expr>(P); Up && Up->isInstantiationDependent())
    return nullptr;
  if (const Expr *Value = statementValue(Body, E))
    return pointer(Value, Depth + 1);
  if (Body.unevaluated(E) || discards(P, E))
    return nullptr;
  if (isa<ParenExpr, ConstantExpr, ExprWithCleanups, CXXBindTemporaryExpr,
          MaterializeTemporaryExpr>(P))
    return pointer(cast<Expr>(P), Depth + 1);
  if (const auto *Cast = dyn_cast<ImplicitCastExpr>(P)) {
    switch (Cast->getCastKind()) {
    case CK_NoOp:
    case CK_BitCast:
    case CK_DerivedToBase:
    case CK_UncheckedDerivedToBase:
    case CK_BaseToDerived:
      return pointer(Cast, Depth + 1);
    // What a conversion function gives, the pointer itself, `int *p = h;`.
    case CK_UserDefinedConversion:
      return Cast->getType()->isPointerType() ? pointer(Cast, Depth + 1) : Cast;
    case CK_PointerToBoolean:
    case CK_ToVoid:
      return nullptr;
    default:
      return Cast;
    }
  }
  if (const auto *Cast = dyn_cast<ExplicitCastExpr>(P)) {
    const QualType To = Cast->getTypeAsWritten();
    if (To->isVoidType() || To->isBooleanType())
      return nullptr;
    if (To->isPointerType())
      return pointer(Cast, Depth + 1);
    return Cast;
  }
  if (const auto *Unary = dyn_cast<UnaryOperator>(P)) {
    switch (Unary->getOpcode()) {
    case UO_Deref:
      return object(Unary, Depth + 1);
    case UO_LNot:
      return nullptr;
    case UO_Plus:
      return pointer(Unary, Depth + 1);
    default:
      return Unary;
    }
  }
  if (const auto *Binary = dyn_cast<BinaryOperator>(P)) {
    if (Binary->isComparisonOp() || Binary->isLogicalOp())
      return nullptr;
    if (Binary->getOpcode() == BO_Comma)
      return Binary->getLHS() == E ? nullptr : pointer(Binary, Depth + 1);
    if (Binary->isAdditiveOp())
      return Binary->getType()->isPointerType() ? pointer(Binary, Depth + 1)
                                                : nullptr;
    // Stored in a tracked local, `p = &m_Value`.
    if (Binary->getOpcode() == BO_Assign && Binary->getRHS() == E) {
      const auto *Target =
          dyn_cast<DeclRefExpr>(Binary->getLHS()->IgnoreParens());
      const auto *Local =
          Target ? dyn_cast<VarDecl>(Target->getDecl()) : nullptr;
      // Also through a local reference bound to a local, `auto &rpLocal =
      // pLocal; rpLocal = &m_Value;`, a view that stays in its locals (round
      // 348).
      if (Local && Local->hasLocalStorage() &&
          Local->getType()->isReferenceType() && Local->getInit())
        if (const auto *Bound =
                dyn_cast<DeclRefExpr>(Local->getInit()->IgnoreParenImpCasts()))
          if (const auto *Referent = dyn_cast<VarDecl>(Bound->getDecl());
              Referent && Referent->hasLocalStorage() &&
              !Referent->getType()->isReferenceType())
            return stored(Referent, E, EView::Pointer, Depth);
      if (Local && Local->hasLocalStorage() &&
          !Local->getType()->isReferenceType()) {
        if (const Stmt *Found = stored(Local, E, EView::Pointer, Depth))
          return Found;
        // What the assignment designates, the local holding it.
        return named(Binary, EView::PointerLocal, Depth + 1);
      }
    }
    return Binary;
  }
  if (const auto *Conditional = dyn_cast<AbstractConditionalOperator>(P))
    return Conditional->getCond() == E || neverChosen(Conditional, E, Body)
               ? nullptr
               : pointer(Conditional, Depth + 1);
  if (const auto *Element = dyn_cast<ArraySubscriptExpr>(P))
    return Element->getBase() == E ? object(Element, Depth + 1) : Element;
  if (const auto *Member = dyn_cast<MemberExpr>(P)) {
    if (Member->getBase() != E || !Member->isArrow())
      return Member;
    if (const auto *Field = dyn_cast<FieldDecl>(Member->getMemberDecl()))
      return field(Member, Field, Depth);
    if (isa<VarDecl>(Member->getMemberDecl()))
      return nullptr;
    const auto *Method = dyn_cast<CXXMethodDecl>(Member->getMemberDecl());
    const auto *Call = Body.parentOf(Member).get<CXXMemberCallExpr>();
    if (!Method || !Call || Call->getCallee() != Member)
      return Member;
    return method(Call, Method, E, Depth);
  }
  if (const auto *Call = dyn_cast<CallExpr>(P)) {
    if (isRecognisedMoveOrForward(Call))
      return pointer(Call, Depth + 1);
    return argument(Call, E, EView::Pointer, Depth);
  }
  if (isa<CXXConstructExpr>(P))
    return argument(cast<Expr>(P), E, EView::Pointer, Depth);
  if (const auto *Lambda = dyn_cast<LambdaExpr>(P)) {
    const LambdaCapture *Capture = Body.captureOf(E);
    const auto *Variable =
        Capture && Capture->capturesVariable()
            ? dyn_cast<VarDecl>(Capture->getCapturedVar())
            : nullptr;
    if (Variable && Variable->isInitCapture() && Body.calledInPlace(Lambda))
      return initialized(Variable, E, EView::Pointer, Depth);
    // A copy of a local holding it, followed where it is used in the lambda.
    if (Variable && !Variable->isInitCapture() && Body.calledInPlace(Lambda))
      return nullptr;
    return Lambda;
  }
  return P;
}

const Stmt *CFixedUses::handle(const Expr *E, int Depth) {
  if (Depth > 64)
    return E;
  const CNode Parent = Body.parentOf(E);
  if (const auto *Variable = Parent.get<VarDecl>())
    return initialized(Variable, E, EView::Handle, Depth);
  const Stmt *P = Parent.get<Stmt>();
  if (!P)
    return E;
  if (const auto *Up = dyn_cast<Expr>(P); Up && Up->isInstantiationDependent())
    return nullptr;
  if (const Expr *Value = statementValue(Body, E))
    return handle(Value, Depth + 1);
  if (Body.unevaluated(E) || discards(P, E))
    return nullptr;
  if (isa<ParenExpr, ConstantExpr, ExprWithCleanups, CXXBindTemporaryExpr,
          MaterializeTemporaryExpr>(P))
    return handle(cast<Expr>(P), Depth + 1);
  if (const auto *Cast = dyn_cast<ImplicitCastExpr>(P);
      Cast && Cast->getCastKind() == CK_NoOp)
    return handle(Cast, Depth + 1);
  // A copy of it, which is at the same place.
  if (const auto *Construct = dyn_cast<CXXConstructExpr>(P);
      Construct && Construct->getNumArgs() >= 1 &&
      Construct->getArg(0) == E && Construct->getConstructor() &&
      Construct->getConstructor()->isCopyOrMoveConstructor())
    return handle(Construct, Depth + 1);
  // Made with `new`, the object it points to (round 349).
  if (const auto *New = dyn_cast<CXXNewExpr>(P);
      New && New->getConstructExpr() == E)
    return pointer(New, Depth + 1);
  return named(E, EView::HandleLocal, Depth);
}

/// The operators and member functions of a handle (A5) called on \p Handle
/// by \p Call: `*` and `->` give what it is a handle into; stepping and
/// comparing it read; any other changes. A const member function is judged
/// by what it GIVES, not by its own constness (decided after the audit of
/// the differential, an allow-list since round 360): it reads only when its
/// result can't refer back into the data; a pointer or a reference (a
/// conversion function `operator T *() const` like Malterlib's vector
/// iterator's, any accessor) is followed as a view, a class by value as
/// another handle (`CIterator::f_GetIterator() const`).
const Stmt *CFixedUses::handleOperator(const CallExpr *Call,
                                       const Expr *Handle, int Depth) {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Call->getDirectCallee());
  const auto *Operator = dyn_cast<CXXOperatorCallExpr>(Call);
  const bool Receiver =
      Method && receiverOf(Call, Method).Object == Handle;
  if (Operator) {
    switch (Operator->getOperator()) {
    case OO_Star:
      if (!Receiver && Method)
        break;
      return result(Call, Depth);
    case OO_Arrow:
      return Receiver ? pointer(Call, Depth + 1) : Call;
    case OO_Subscript:
      // `h[i]`, which is `*(h + i)`, as `*`.
      if (!Receiver && Method)
        break;
      return result(Call, Depth);
    case OO_PlusPlus:
    case OO_MinusMinus:
    case OO_PlusEqual:
    case OO_MinusEqual:
      // Stepped, still a handle into it: the one stepped, or of a postfix
      // step a copy.
      if (Call->isGLValue())
        return named(Call, EView::HandleLocal, Depth + 1);
      return Call->getType()->isRecordType() ? handle(Call, Depth + 1)
                                             : nullptr;
    case OO_EqualEqual:
    case OO_ExclaimEqual:
    case OO_Less:
    case OO_LessEqual:
    case OO_Greater:
    case OO_GreaterEqual:
    case OO_Spaceship:
      return nullptr;
    case OO_Plus:
    case OO_Minus:
      // A new handle at another place, still into it.
      return Call->getType()->isRecordType() ? handle(Call, Depth + 1)
                                             : nullptr;
    case OO_Equal:
      // Assigned, a member function of it like any other; copied into what
      // it is assigned to.
      if (Operator->getNumArgs() == 2 && Operator->getArg(0) == Handle)
        return Method && Method->isConst() ? nullptr
                                           : changed(Call, Call, Depth);
      if (Operator->getNumArgs() == 2) {
        const auto *Target =
            dyn_cast<DeclRefExpr>(Operator->getArg(0)->IgnoreParenImpCasts());
        const auto *Local =
            Target ? dyn_cast<VarDecl>(Target->getDecl()) : nullptr;
        if (Local && Local->hasLocalStorage() &&
            !Local->getType()->isReferenceType())
          return stored(Local, Operator, EView::Handle, Depth);
      }
      return Call;
    default:
      break;
    }
  }
  if (Receiver) {
    if (Method->isStatic())
      return nullptr;
    if (!Method->isConst())
      return changed(Call, Call, Depth);
    // An ALLOW-LIST (round 360): a read only when what it gives can't
    // refer back into the data (a number, a boolean, plain data by the
    // can't-refer walk); anything else is followed as what it is, another
    // handle by value too, `CIterator::f_GetIterator() const`.
    if (Call->isGLValue())
      return object(Call, Depth + 1);
    if (Call->getType()->isPointerType())
      return pointer(Call, Depth + 1);
    if (!canReferBack(Call->getType(), Context))
      return nullptr;
    if (Call->getType()->isRecordType())
      return handle(Call, Depth + 1);
    return Call;
  }
  return Call;
}

/// Whether, in a constructor, a non-const view of M given to \p Call is only a
/// change made while constructing (round 355): the ONE allow-list, of
/// argument(), method() and the pointer-to-member call alike. The callee is
/// known directly (\p Callee, not through a function pointer, a reference
/// to function, a pointer to member or any callee that can't be told); what
/// is given is bound to a declared parameter (\p Bound, or the object, \p
/// Object), not an extra argument of a variadic function; that parameter
/// isn't declared kept; the callee's declared result isn't a future or
/// another coroutine type; and it isn't an actor call. Anything else is a
/// view that leaves.
bool CFixedUses::changeWhileConstructing(const Expr *Call,
                                         const FunctionDecl *Callee,
                                         const ParmVarDecl *Bound, bool Object,
                                         bool ActorCall) {
  if (!Call || !Callee || ActorCall || (!Bound && !Object))
    return false;
  if (const auto *Function = dyn_cast<CallExpr>(Call)) {
    if (Function->getDirectCallee() != Callee)
      return false;
  } else if (const auto *Construct = dyn_cast<CXXConstructExpr>(Call)) {
    if (Construct->getConstructor() != Callee)
      return false;
  } else
    return false;
  if (Bound && keepsArgument(Callee, Bound->getFunctionScopeIndex()))
    return false;
  if (Object) {
    const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
    if (!Method ||
        (Method->isExplicitObjectMemberFunction() && keepsArgument(Method, 0)))
      return false;
  }
  return !coroutineResult(Callee);
}

/// A change of M at \p At (a write, a non-const call, a move out): reported;
/// while it is made dropped, what it gives, \p Gives, followed on as a view
/// of it (round 349).
const Stmt *CFixedUses::changed(const Stmt *At, const Expr *Gives, int Depth) {
  if (!Constructing)
    return At;
  return Gives ? result(Gives, Depth) : nullptr;
}

const Stmt *CFixedUses::named(const Expr *E, EView View, int Depth) {
  if (Depth > 64)
    return E;
  const CNode Parent = Body.parentOf(E);
  const Stmt *P = Parent.get<Stmt>();
  if (!P)
    return E;
  if (const auto *Up = dyn_cast<Expr>(P); Up && Up->isInstantiationDependent())
    return nullptr;
  if (const Expr *Value = statementValue(Body, E))
    return named(Value, View, Depth + 1);
  if (Body.unevaluated(E) || discards(P, E))
    return nullptr;
  if (isa<ParenExpr, ExprWithCleanups, ConstantExpr>(P))
    return named(cast<Expr>(P), View, Depth + 1);
  if (const auto *Cast = dyn_cast<ImplicitCastExpr>(P)) {
    if (Cast->getCastKind() == CK_LValueToRValue && View == EView::PointerLocal)
      return pointer(Cast, Depth + 1);
    if (Cast->getCastKind() == CK_NoOp)
      return named(Cast, View, Depth + 1);
    return Cast;
  }
  if (View == EView::PointerLocal) {
    // Pointed elsewhere, it reads; stepped, it is still the local, and of a
    // postfix step the value it held.
    if (const auto *Binary = dyn_cast<BinaryOperator>(P);
        Binary && Binary->isAssignmentOp() && Binary->getLHS() == E)
      return Binary->getOpcode() == BO_Assign
                 ? nullptr
                 : named(Binary, View, Depth + 1);
    if (const auto *Unary = dyn_cast<UnaryOperator>(P);
        Unary && Unary->isIncrementDecrementOp())
      return Unary->isPrefix() ? named(Unary, View, Depth + 1)
                               : pointer(Unary, Depth + 1);
  }
  if (View == EView::HandleLocal) {
    if (const auto *Call = dyn_cast<CallExpr>(P))
      if (const auto *Method =
              dyn_cast_or_null<CXXMethodDecl>(Call->getDirectCallee());
          (Method && receiverOf(Call, Method).Object == E) ||
          isa<CXXOperatorCallExpr>(Call))
        return handleOperator(Call, E, Depth);
    if (const auto *Member = dyn_cast<MemberExpr>(P);
        Member && Member->getBase() == E) {
      const auto *Method = dyn_cast<CXXMethodDecl>(Member->getMemberDecl());
      const auto *Call = Body.parentOf(Member).get<CXXMemberCallExpr>();
      if (Method && Call && Call->getCallee() == Member)
        return handleOperator(Call, E, Depth);
      return Member;
    }
    if (const auto *Construct = dyn_cast<CXXConstructExpr>(P);
        Construct && Construct->getNumArgs() >= 1 &&
        Construct->getArg(0) == E && Construct->getConstructor() &&
        Construct->getConstructor()->isCopyOrMoveConstructor())
      return handle(Construct, Depth + 1);
    if (isa<MaterializeTemporaryExpr, CXXBindTemporaryExpr>(P))
      return named(cast<Expr>(P), View, Depth + 1);
  }
  if (const auto *Call = dyn_cast<CallExpr>(P);
      Call && isRecognisedMoveOrForward(Call))
    return named(Call, View, Depth + 1);
  // Copied by value into a lambda called in place, its uses there the
  // local's own. An INIT CAPTURE is a local declared with its initializer
  // (round 354): by copy a new local holding a copy of the view, followed
  // as `auto J = It;` is; by reference a local reference.
  if (const auto *Lambda = dyn_cast<LambdaExpr>(P)) {
    const LambdaCapture *Capture = Body.captureOf(E);
    const auto *Variable = Capture && Capture->capturesVariable()
                               ? dyn_cast<VarDecl>(Capture->getCapturedVar())
                               : nullptr;
    if (Variable && Variable->isInitCapture())
      return Body.calledInPlace(Lambda)
                 ? initialized(Variable, E,
                               View == EView::HandleLocal    ? EView::Handle
                               : View == EView::PointerLocal ? EView::Pointer
                                                             : View,
                               Depth)
                 : Lambda;
    return Capture && Capture->getCaptureKind() == LCK_ByCopy &&
                   Body.calledInPlace(Lambda)
               ? nullptr
               : Lambda;
  }
  return P;
}

const Stmt *CFixedUses::initialized(const VarDecl *Variable, const Expr *E,
                                    EView View, int Depth) {
  // A default argument, judged once where it is written, as the argument it
  // will be (rounds 334, 335), before the views divide: the object bound to
  // a reference that isn't const, a pointer to what isn't const, a handle
  // by value, which can write through it; else made const or copied.
  if (const auto *Parameter = dyn_cast<ParmVarDecl>(Variable)) {
    const QualType Type = Parameter->getType();
    switch (View) {
    case EView::Object:
      return Type->isReferenceType() &&
                     !Type.getNonReferenceType().isConstQualified()
                 ? E
                 : nullptr;
    case EView::Pointer:
    case EView::PointerLocal:
      return pointeeConst(Type) ? nullptr : E;
    case EView::Handle:
    case EView::HandleLocal:
      return E;
    }
  }
  // A range-for has no rule of its own (A6, round 340): its range is a
  // local reference to it, its hidden iterator an iterator of it, and its
  // loop variable a local made from the current element, each judged by the
  // rules of the same declarations written by hand.
  // Kept beyond the function, in what has static storage duration.
  if (!Variable->hasLocalStorage() && !Variable->isInitCapture())
    return E;
  const QualType Type = Variable->getType();
  if (const auto *Decomposition = dyn_cast<DecompositionDecl>(Variable)) {
    if (!Type->isReferenceType() || View != EView::Object)
      return E;
    // Each name a part of it, a member that isn't mutable or a reference.
    for (const BindingDecl *Binding : Decomposition->bindings()) {
      const auto *Member = dyn_cast_or_null<MemberExpr>(
          Binding->getBinding() ? Binding->getBinding()->IgnoreImplicit()
                                : nullptr);
      const auto *Field =
          Member ? dyn_cast<FieldDecl>(Member->getMemberDecl()) : nullptr;
      if (!Field)
        return E;
      if (Field->isMutable() || Field->getType()->isReferenceType())
        continue;
      for (const DeclRefExpr *Ref : Body.refs(Binding))
        if (const Stmt *Found = object(Ref, Depth + 1))
          return Found;
    }
    return nullptr;
  }
  switch (View) {
  case EView::Object:
    if (!Type->isReferenceType())
      return E;
    return Type.getNonReferenceType().isConstQualified()
               ? nullptr
               : stored(Variable, E, EView::Object, Depth);
  case EView::Pointer:
    if (!Type->isPointerType())
      return E;
    return pointeeConst(Type) ? nullptr
                              : stored(Variable, E, EView::Pointer, Depth);
  case EView::Handle:
    if (Type->isReferenceType() || !Type->isRecordType())
      return E;
    return stored(Variable, E, EView::Handle, Depth);
  default:
    return E;
  }
}

bool CFixedUses::reaches(const VarDecl *Local, const Expr *Origin,
                         const Stmt *At) {
  if (!Origin)
    return true;
  const CReaching Reaching = reachingAt(Local, At, Body);
  if (!Reaching.Told)
    return true;
  return llvm::any_of(Reaching.Values, [&](const auto &Value) {
    return Value.second || Body.within(Origin, Value.first);
  });
}

/// A view stored in a local (A5): each use of the local that the view can
/// reach is a use of the view; of a local that isn't tracked, the place that
/// makes it so is an escape.
const Stmt *CFixedUses::stored(const VarDecl *Local, const Expr *Origin,
                               EView View, int Depth) {
  if (!Followed.insert({Local, Origin}).second)
    return nullptr;
  if (Local->isInitCapture() &&
      !isa_and_nonnull<LambdaExpr>(Body.declaredIn(Local)))
    return Origin;
  // Also through the local references that stand for it, its other names,
  // whose uses are followed alike (rounds 348-351): by the shared
  // designation of their initializers (designatedSlots), whatever `const`
  // the reference or the slot carries; what the view can change is told by
  // the pointee's constness where it is used.
  llvm::SmallVector<const VarDecl *, 2> Names{Local};
  for (const VarDecl *Variable : Body.Variables) {
    if (Variable == Local || !Variable->getType()->isReferenceType() ||
        !Variable->hasLocalStorage() || isa<ParmVarDecl>(Variable) ||
        Variable->isInitCapture() || !Variable->getInit() ||
        isExtendingReference(Variable))
      continue;
    bool Told = true;
    const llvm::SmallVector<CSlot, 2> Slots =
        designatedSlots(Variable->getInit(), Context, &Told);
    if (Told && Slots.size() == 1 && Slots.front().Variable == Local &&
        Slots.front().Path.empty() && !Slots.front().Element &&
        Slots.front().Place == EPlace::Variable)
      Names.push_back(Variable);
  }
  if (const Stmt *Escape = Body.untrackingButReferences(Local))
    return Escape;
  for (const VarDecl *Name : Names) {
    for (const DeclRefExpr *Ref : Body.refs(Name)) {
      // A copy in a closure that leaves is told where it is captured; a
      // block has no capture written, it leaves with it (round 337).
      if (const Expr *Capture = Body.leavingCapture(Ref)) {
        if (isa<BlockExpr>(Capture))
          return Capture;
        continue;
      }
      // The name another one is bound to, which is that name (round 349).
      if (llvm::any_of(llvm::drop_begin(Names), [&](const VarDecl *Alias) {
            return Alias != Name &&
                   Alias->getInit()->IgnoreParenImpCasts() == Ref;
          }))
        continue;
      // Of the other name, every use: what it holds isn't followed.
      if (Name == Local && View != EView::Object &&
          !reaches(Local, Origin, Ref))
        continue;
      const Stmt *Found =
          View == EView::Object
              ? object(Ref, Depth + 1)
              : named(Ref,
                      View == EView::Pointer ? EView::PointerLocal
                                             : EView::HandleLocal,
                      Depth + 1);
      if (Found)
        return Found;
    }
  }
  return nullptr;
}

/// Whether \p Call is given a callable (A3, A4) by the one "holds a callable
/// anywhere" test (holdsCallableAnywhere, round 344): a closure, a function
/// pointer or reference, a pointer to member function, a class with a call
/// operator, or any of those wrapped; of any argument but \p Except, the
/// object or the owner it is called with.
static bool givenCallable(const Expr *Call, const Expr *Except,
                          const ASTContext &Context) {
  llvm::ArrayRef<const Expr *> Arguments;
  if (const auto *Function = dyn_cast<CallExpr>(Call))
    Arguments = llvm::ArrayRef(Function->getArgs(), Function->getNumArgs());
  else if (const auto *Construct = dyn_cast<CXXConstructExpr>(Call))
    Arguments = llvm::ArrayRef(Construct->getArgs(), Construct->getNumArgs());
  return llvm::any_of(Arguments, [&](const Expr *Argument) {
    return (!Except ||
            Argument->IgnoreParenImpCasts() != Except->IgnoreParenImpCasts()) &&
           // By its own type too, before any conversion (argumentOwnType,
           // round 354).
           (holdsCallableAnywhere(Argument->getType(), Context) ||
            llvm::any_of(argumentOwnTypes(Argument), [&](QualType Own) {
              return holdsCallableAnywhere(Own, Context);
            }));
  });
}

/// A member function called on it (A3).
static bool holdsCallable(QualType Type, const ASTContext &Context);
static const CXXMethodDecl *fixedTwinOf(const CallExpr *Call,
                                        const CXXMethodDecl *Method,
                                        const Expr *Receiver,
                                        const ASTContext &Context);

const Stmt *CFixedUses::method(const CallExpr *Call,
                               const CXXMethodDecl *Method,
                               const Expr *Receiver, int Depth) {
  if (Method->isStatic())
    return nullptr;
  // Off the allow-list, judged as outside a constructor (round 355).
  llvm::SaveAndRestore<bool> Judged(
      Constructing, Constructing && changeWhileConstructing(
                                        Call, Method, nullptr, /*Object=*/true,
                                        /*ActorCall=*/false));
  if (isa<CXXDestructorDecl>(Method))
    return changed(Call, nullptr, Depth);
  const bool Rvalue = Receiver && !Receiver->getType()->isPointerType() &&
                      !Receiver->isLValue();
  if (Method->getRefQualifier() == RQ_RValue && Rvalue)
    return changed(Call, Call, Depth);
  if (Method->isExplicitObjectMemberFunction()) {
    const QualType Self = Method->getParamDecl(0)->getType();
    if (!Self->isReferenceType() ||
        Self.getNonReferenceType().isConstQualified())
      return nullptr;
    // The object is a use like any argument (rounds 350-352): given to an
    // explicit object parameter declared to keep it, or of a coroutine, it
    // leaves, also of an operator, anywhere, before the const twin
    // allowance.
    if (keepsArgument(Method, 0) || coroutineResult(Method))
      return Call;
  } else if (Method->isConst())
    return nullptr;
  // A coroutine called on it keeps its object, a view that leaves, which
  // runs after the call returns (round 352).
  else if (coroutineResult(Method))
    return Call;
  // Not a call given a callable, which the non-const overload may hand
  // non-const elements (round 342): a change; by the one "holds a callable
  // anywhere" test (holdsCallableAnywhere, round 344), a pointer to member
  // function and a wrapped one too.
  if (givenCallable(Call, Receiver, Context))
    return changed(Call, Call, Depth);
  if (!fixedTwinOf(Call, Method, Receiver, Context))
    return changed(Call, Call, Depth);
  // Only on M or a part of it whose class is a declared owner, by no class
  // name (round 339): on any other class the non-const overload may do
  // something else, like a copy-on-write detach, so there a non-const call
  // is a change whatever twins exist (round 324). The handles an owner's
  // accessor gives are judged where they are followed (handleOperator). Of
  // the object's own type, before a conversion to the base the member
  // function was inherited from (round 332).
  const Expr *Own = Receiver ? objectBeforeBase(Receiver) : nullptr;
  const QualType OwnType =
      Own ? (Own->getType()->isPointerType() ? Own->getType()->getPointeeType()
                                             : Own->getType())
          : QualType();
  if (OwnType.isNull() ||
      !isDeclaredOwnerType(OwnType.getNonReferenceType(), Context))
    return changed(Call, Call, Depth);
  return accessor(Call, Depth);
}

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
         Method->getParent()->lookup(Method->getDeclName())) {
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
    for (const NamedDecl *Each : Method->getParent()->lookup(Method->getDeclName()))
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

/// What a non-const call with a const twin gives (A3, A4), allowed only as
/// an ACCESSOR (decided after the audit of the differential): a reference
/// or a pointer is a view, a class by value a handle, followed; one that
/// gives no view (void, a value) is a change, twin or not.
const Stmt *CFixedUses::accessor(const Expr *Call, int Depth) {
  if (!Call->isGLValue() && !Call->getType()->isPointerType() &&
      !Call->getType()->isRecordType())
    return changed(Call, Call, Depth);
  return result(Call, Depth);
}

/// What a non-const call with a const twin gives (A3, A4): a reference or
/// a pointer is a view, a class by value a handle, anything else nothing.
const Stmt *CFixedUses::result(const Expr *Call, int Depth) {
  const QualType Type = Call->getType();
  if (Call->isGLValue())
    return Type.isConstQualified() ? nullptr : object(Call, Depth + 1);
  if (Type->isPointerType())
    return pointer(Call, Depth + 1);
  if (Type->isRecordType())
    return handle(Call, Depth + 1);
  return nullptr;
}

/// Given as an argument (A2, A4): by value, or as a reference or pointer
/// to const, made const; a non-const reference only to a free function
/// with a const twin.
const Stmt *CFixedUses::argument(const Expr *Call, const Expr *Argument,
                                 EView View, int Depth) {
  if (CastAway)
    return nullptr;
  QualType Parameter;
  const FunctionDecl *Callee = nullptr;
  const ParmVarDecl *Bound = nullptr;
  bool ActorCall = false;
  if (const auto *Construct = dyn_cast<CXXConstructExpr>(Call)) {
    Callee = Construct->getConstructor();
    for (unsigned i = 0; Callee && i < Construct->getNumArgs(); ++i)
      if (Construct->getArg(i) == Argument && i < Callee->getNumParams())
        Bound = Callee->getParamDecl(i);
  } else if (const auto *Function = dyn_cast<CallExpr>(Call)) {
    llvm::SmallVector<const Expr *, 4> Arguments;
    if (const FunctionDecl *Target =
            bindActorCallArguments(Function, Arguments)) {
      // The function the actor call runs, which may keep it (round 349).
      Callee = Target;
      ActorCall = true;
      for (unsigned i = 0; i < Arguments.size(); ++i)
        if (Arguments[i] == Argument)
          Bound = Target->getParamDecl(i);
    } else if ((Callee = Function->getDirectCallee()))
      Bound = parameterOfArgument(Function, Callee, Argument);
    else if (const auto *Prototype = Function->getCallee()
                                         ->getType()
                                         ->getPointeeOrArrayElementType()
                                         ->getAs<FunctionProtoType>()) {
      for (unsigned i = 0; i < Function->getNumArgs(); ++i)
        if (Function->getArg(i) == Argument && i < Prototype->getNumParams())
          Parameter = Prototype->getParamType(i);
    }
  }
  if (Bound)
    Parameter = Bound->getType();
  // Off the allow-list, judged as outside a constructor (round 355).
  llvm::SaveAndRestore<bool> Judged(
      Constructing,
      Constructing && changeWhileConstructing(Call, Callee, Bound,
                                              /*Object=*/false, ActorCall));
  // Given to a callee that keeps it as a view that isn't const, it leaves
  // (rounds 348-351), anywhere, before the const twin allowance; made const
  // or copied there, it doesn't.
  // A callee that runs after the call returns keeps what it is given too
  // (round 352): an actor call, whatever its target's parameter says, and
  // one whose declared result is a future or another coroutine type
  // (coroutineResult), whether or not the result is kept.
  if (Callee && Bound &&
      (ActorCall || coroutineResult(Callee) ||
       keepsArgument(Callee, Bound->getFunctionScopeIndex())) &&
      (View == EView::Object
           ? Parameter->isReferenceType() &&
                 !Parameter.getNonReferenceType().isConstQualified()
       : View == EView::Pointer || View == EView::PointerLocal
           ? !pointeeConst(Parameter.getNonReferenceType())
           : true))
    return Call;
  // What a call it is changed by gives, a view of it, except a copy or a
  // move of it, or what is assigned from it, which is another object.
  const auto *Special = dyn_cast_or_null<CXXMethodDecl>(Callee);
  const Expr *Gives = Special && (isa<CXXConstructorDecl>(Special)
                                      ? cast<CXXConstructorDecl>(Special)
                                            ->isCopyOrMoveConstructor()
                                      : Special->isCopyAssignmentOperator() ||
                                            Special->isMoveAssignmentOperator())
                          ? nullptr
                          : Call;
  if (Parameter.isNull())
    return changed(Call, Gives, Depth);
  switch (View) {
  case EView::Object:
    if (!Parameter->isReferenceType())
      return nullptr;
    if (Parameter.getNonReferenceType().isConstQualified())
      return nullptr;
    // A4 only of a declared owner (round 324), never of a call given a
    // callable, which the non-const overload may hand non-const elements
    // (round 344), as of a member call (A3).
    if (!isDeclaredOwnerType(Parameter.getNonReferenceType(), Context) ||
        givenCallable(Call, Argument, Context))
      return changed(Call, Gives, Depth);
    if (const auto *Function = dyn_cast<CallExpr>(Call);
        Function && Callee && Bound && Parameter->isLValueReferenceType() &&
        !isa<CXXOperatorCallExpr>(Function) &&
        freeConstTwin(Function, Callee, Bound, Context))
      return accessor(Function, Depth);
    if (const auto *Operator = dyn_cast<CXXOperatorCallExpr>(Call);
        Operator && Callee && Bound && !isa<CXXMethodDecl>(Callee) &&
        freeConstTwin(Operator, Callee, Bound, Context))
      return accessor(Operator, Depth);
    return changed(Call, Gives, Depth);
  case EView::Pointer:
    return pointeeConst(Parameter.getNonReferenceType())
               ? nullptr
               : changed(Call, Gives, Depth);
  default:
    return changed(Call, Gives, Depth);
  }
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
      for (const CXXConstructorDecl *Constructor : Class->ctors())
        if ((Move ? Constructor->isMoveConstructor()
                  : Constructor->isCopyConstructor()) &&
            Consider(Constructor))
          return Constructor;
      return Other;
    }
    for (const CXXMethodDecl *Method : Class->methods())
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
  for (const FieldDecl *Field : Class->fields()) {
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
  for (const FieldDecl *Field : Class->fields())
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

/// Whether \p Object is the function's own (A7): a local object, a by-value
/// parameter, a temporary, a local reference bound to one of them, and
/// their by-containment parts.
static bool functionsOwn(const Expr *Object, int Depth = 0) {
  for (; Object && Depth < 32; ++Depth) {
    Object = Object->IgnoreParens();
    if (Object->isPRValue() || isa<MaterializeTemporaryExpr>(Object))
      return true;
    if (const auto *Cast = dyn_cast<CastExpr>(Object);
        Cast && (Cast->getCastKind() == CK_NoOp ||
                 Cast->getCastKind() == CK_DerivedToBase ||
                 Cast->getCastKind() == CK_UncheckedDerivedToBase)) {
      Object = Cast->getSubExpr();
      continue;
    }
    if (const auto *Call = dyn_cast<CallExpr>(Object);
        Call && isRecognisedMoveOrForward(Call)) {
      Object = Call->getArg(0);
      continue;
    }
    if (const auto *Member = dyn_cast<MemberExpr>(Object);
        Member && !Member->isArrow() &&
        isa<FieldDecl>(Member->getMemberDecl()) &&
        !Member->getMemberDecl()->getType()->isReferenceType()) {
      Object = Member->getBase();
      continue;
    }
    if (const auto *Element = dyn_cast<ArraySubscriptExpr>(Object)) {
      const auto *Decay = dyn_cast<ImplicitCastExpr>(Element->getBase());
      if (!Decay || Decay->getCastKind() != CK_ArrayToPointerDecay)
        return false;
      Object = Decay->getSubExpr();
      continue;
    }
    const auto *Ref = dyn_cast<DeclRefExpr>(Object);
    if (!Ref)
      return false;
    if (const auto *Binding = dyn_cast<BindingDecl>(Ref->getDecl())) {
      const auto *Decomposed =
          dyn_cast_or_null<VarDecl>(Binding->getDecomposedDecl());
      const VarDecl *Holding = Binding->getHoldingVar();
      return Decomposed && Decomposed->hasLocalStorage() &&
             !Decomposed->getType()->isReferenceType() &&
             !(Holding && Holding->getType()->isReferenceType()) &&
             !Binding->getType()->isReferenceType();
    }
    const auto *Local = dyn_cast<VarDecl>(Ref->getDecl());
    if (!Local || !Local->hasLocalStorage())
      return false;
    if (!Local->getType()->isReferenceType())
      return true;
    // A local reference bound to the function's own object (not a
    // parameter, not one bound to itself), `auto &rLocal = Local;`.
    const Expr *Init = Local->getInit();
    if (isa<ParmVarDecl>(Local) || !Init)
      return false;
    if (const auto *Named = dyn_cast<DeclRefExpr>(Init->IgnoreParenImpCasts());
        Named && Named->getDecl() == Local)
      return false;
    Object = Init;
  }
  return false;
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
  for (const FriendDecl *Friend : Class->friends())
    if (const NamedDecl *Named = Friend->getFriendDecl();
        Named && Usable(Named))
      return true;
  const DeclContext *Namespace = Class->getDeclContext()->getRedeclContext();
  if (!Namespace->isNamespace() && !Namespace->isTranslationUnit())
    return false;
  const IdentifierInfo &Swap = Class->getASTContext().Idents.get("swap");
  for (const NamedDecl *Each : Namespace->lookup(&Swap))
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
    return std::nullopt;
  const StringRef Name =
      Callee->getIdentifier() ? identifierTextOf(Callee) : StringRef();
  const bool Swap =
      RangesSwap || (Call->getNumArgs() == 2 && isSwapFunction(Name));
  const bool Exchange = Call->getNumArgs() == 2 && isExchangeFunction(Name);
  if (!Swap && !Exchange)
    return std::nullopt;
  if (!RangesSwap && !Callee->isInStdNamespace() &&
      !Callee->isTemplateInstantiation() && Name != "fg_Swap" &&
      Name != "fg_Exchange")
    return std::nullopt;
  const unsigned First = RangesSwap ? 1 : 0;
  // `std::ranges::swap` calls the class's own swap when it has one.
  if (RangesSwap) {
    QualType Type = Call->getArg(First)->getType().getNonReferenceType();
    if (ownSwap(Type->getBaseElementTypeUnsafe()->getAsCXXRecordDecl()))
      return std::nullopt;
  }
  Operation.At = Call;
  Operation.Helper = true;
  const llvm::SmallVector<EMemberwise, 2> Both{EMemberwise::MoveConstructSource,
                                               EMemberwise::MoveTarget};
  Operation.Changed.push_back({Call->getArg(First), Both});
  if (Swap)
    Operation.Changed.push_back({Call->getArg(First + 1), Both});
  return Operation;
}

//===----------------------------------------------------------------------===//
// B. What may be put into DMibActorEntriesOf and DMibStaticStorage
//===----------------------------------------------------------------------===//

namespace {
/// What is asked of a value given to an annotated declaration (B proven).
class CProof {
public:
  CProof(const CBody &Body, bool Static, const FieldDecl *Of, CPath Expected)
      : Body(Body), Context(Body.Context), Static(Static), Of(Of),
        Expected(std::move(Expected)) {}

  /// A pointer value.
  bool value(const Expr *E, int Depth = 0);
  /// What a glvalue designates: static data, or an entry.
  bool designates(const Expr *E, int Depth = 0);
  /// A collection a whole annotated collection is made or assigned from.
  bool collection(const Expr *E, QualType Own);
  /// What the glvalue \p G holds, loaded.
  bool loaded(const Expr *G) { return load(G, 0); }
  /// How an argument of a call on an annotated collection of type \p
  /// Collection, or of a construction of one, is judged (round 325, one
  /// rule for both).
  struct CArgument {
    /// An element by value, which can't be an entry.
    bool ByValue = false;
    /// Asked as an entry or a slot: of a parameter declared a pointer or a
    /// reference to the element type itself (also a reference to such a
    /// pointer), an insert; of another (a base), only a proven entry, not
    /// an insert (round 346).
    bool Asked = false;
    /// Whether the parameter is declared a pointer or reference to the
    /// element type itself, which makes the call an insert.
    bool Inserts = false;
    bool Proven = true;
  };
  CArgument argument(QualType Type, const Expr *Argument, QualType Collection);

private:
  /// What an accessor gives: an entry, a slot of a collection holding one,
  /// a slot Member itself keeps (OwnerSlot, whose load isn't a proven entry,
  /// round 331), an iterator.
  /// What an accessor gives: an entry, a slot holding one (of a collection
  /// annotated with the member), a slot Member itself keeps, an iterator of
  /// such a collection, or one of Member itself (round 340: what Member
  /// gives is an entry only when it IS an element).
  enum class EAccess { None, Entry, Slot, OwnerSlot, Iterator, OwnerIterator };
  bool load(const Expr *G, int Depth);
  bool local(const VarDecl *Local, const Stmt *At, int Depth);
  bool localUncached(const VarDecl *Local, const Stmt *At, int Depth);
  bool annotatedAlike(const ValueDecl *Declared, const Expr *Use);
  bool annotatedCall(const CallExpr *Call);
  EAccess access(const Expr *Call);
  EAccess iterator(const Expr *E, int Depth);
  bool range(const CXXForRangeStmt *Range, bool Loaded);
  /// Whether \p Object, the object a call or a range-for is on, is the
  /// member Of on the expected path, or (\p Index) a collection on it
  /// annotated with it.
  bool onPath(const CPath &Object, bool &Index,
              const FieldDecl **Collection = nullptr);

  const CBody &Body;
  ASTContext &Context;
  bool Static;
  const FieldDecl *Of;
  CPath Expected;
  TCCycleMemo<std::pair<const VarDecl *, const Stmt *>, bool> LocalMemo;
  /// Of each local reference, what load and designates find it bound to,
  /// once per reference at depth 0 of it alone (round 361): a chain of
  /// references each bound to a conditional over the one before was walked
  /// once per path, and cut off by the depth limit.
  TCCycleMemo<std::pair<const VarDecl *, int>, bool> ReferenceMemo;
  bool referenceBound(const VarDecl *Variable, bool Loaded) {
    return ReferenceMemo.get(
        {Variable, Loaded ? 1 : 0}, false,
        [&] {
          return Loaded ? load(Variable->getInit(), 0)
                        : designates(Variable->getInit(), 0);
        },
        [](bool A, bool B) { return A && B; });
  }
};
} // namespace

/// Whether \p Declared is a valid `DMibStaticStorage` declaration.
static bool staticAnnotated(const Decl *Declared) {
  return staticStorageOfDeclaration(Declared) && !staticStorageMisuse(Declared);
}

bool CProof::annotatedAlike(const ValueDecl *Declared, const Expr *Use) {
  // Only where its name stands for it: not a copy a lambda holds of it as an
  // ordinary local of its own (standsFor, round 329).
  if (const auto *Ref = dyn_cast_or_null<DeclRefExpr>(
          Use ? Use->IgnoreParenImpCasts() : nullptr);
      Ref && Ref->getDecl() == Declared && standsFor(Ref, Context) != Declared)
    return false;
  // The credit at the use, which is none before it has its value (rounds
  // 333, 352: in the accessors, one answer for verification and credit)
  // (staticStorageAt, entriesOfAt, round 334): of a name the declaration it
  // stands for, of a member the member.
  if (Use && isa<DeclRefExpr, MemberExpr>(Use->IgnoreParenImpCasts())) {
    const Expr *Named = Use->IgnoreParenImpCasts();
    if (Static)
      return staticStorageAt(Named, Context) && !staticStorageMisuse(Declared);
    if (!entriesOfAt(Named, Context))
      return false;
  }
  if (Static)
    return staticAnnotated(Declared);
  if (creditedEntriesOf(Declared) != Of)
    return false;
  if (const auto *Field = dyn_cast<FieldDecl>(Declared))
    return memberPath(objectOfUse(Use, Body),
                      dyn_cast<CXXRecordDecl>(Field->getParent()),
                      Of) == Expected;
  // A parameter of a member function whose `this` is the path.
  if (const auto *Parameter = dyn_cast<ParmVarDecl>(Declared)) {
    const auto *Method =
        dyn_cast_or_null<CXXMethodDecl>(Parameter->getDeclContext());
    return Method && Method == Body.Root &&
           memberPath(thisPath(), Method->getParent(), Of) == Expected;
  }
  return false;
}

bool CProof::annotatedCall(const CallExpr *Call) {
  // By the one accessor of a call's result annotation, which holds the rule
  // of a call made on, or given, an object still being initialized (round
  // 353).
  const FunctionDecl *Callee = resultAnnotatedCallee(Call, Context);
  if (!Callee)
    return false;
  if (Static)
    return staticAnnotated(Callee);
  const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
  if (!Method || creditedEntriesOf(Method) != Of)
    return false;
  const CReceiver Receiver = receiverOf(Call, Method);
  const auto *Member = dyn_cast<MemberExpr>(Call->getCallee()->IgnoreParens());
  return Receiver.Object &&
         memberPath(
             receiverPath(Receiver.Object, Member && Member->isArrow(), Body),
             Method->getParent(), Of, Call, &Body) == Expected;
}

bool CProof::onPath(const CPath &Given, bool &Index,
                    const FieldDecl **Collection) {
  Index = false;
  // A base of the collection, whose member function is called, is it.
  CPath Object = Given;
  while (!Object.Steps.empty() && Object.Steps.back().second == CPath::Base)
    Object.Steps.pop_back();
  if (!Object.Valid || Object.Steps.empty() ||
      Object.Steps.back().second != CPath::Member)
    return false;
  const auto *Field = cast<FieldDecl>(Object.Steps.back().first);
  if (Collection)
    *Collection = Field;
  if (Field == Of->getCanonicalDecl())
    return Object == Expected;
  if (creditedEntriesOf(Field) != Of ||
      entriesOfShape(Field->getType(), Of, Context) == EEntriesOfShape::Points)
    return false;
  Index = true;
  CPath Holder = Object;
  Holder.Steps.pop_back();
  return memberPath(Holder, dyn_cast<CXXRecordDecl>(Field->getParent()),
                    Of) == Expected;
}

/// An accessor (B entries): a member function of the member on the path, or
/// of a collection on it annotated with the same member, recognised by its
/// declared result, given no pointer or reference to an element.
CProof::EAccess CProof::access(const Expr *E) {
  const auto *Call = dyn_cast<CallExpr>(E);
  const auto *Method =
      Call ? dyn_cast_or_null<CXXMethodDecl>(Call->getDirectCallee())
           : nullptr;
  if (!Method || Method->isStatic())
    return EAccess::None;
  const CReceiver Receiver = receiverOf(Call, Method);
  if (!Receiver.Object)
    return EAccess::None;
  const auto *Member = dyn_cast<MemberExpr>(Call->getCallee()->IgnoreParens());
  bool Index = false;
  const FieldDecl *Collection = nullptr;
  if (!onPath(receiverPath(Receiver.Object, Member && Member->isArrow(), Body),
              Index, &Collection))
    return EAccess::None;
  // A C-variadic one gives nothing, as the credit side (round 325), nor a
  // virtual one that isn't final, whose override can give anything (round
  // 347, the gates of ownerAccessorGivesElement).
  if (Method->isVariadic() ||
      (Method->isVirtual() && !Method->hasAttr<FinalAttr>() &&
       !Method->getParent()->hasAttr<FinalAttr>()))
    return EAccess::None;
  const QualType Result = Method->getReturnType();
  const QualType Referent = Result->isPointerType()
                                ? Result->getPointeeType()
                                : Result.getNonReferenceType();
  // Given nothing it can give back as what it gives, by the one test of an
  // argument (argumentCanGiveBack, rounds 323, 340).
  {
    const Expr *Object = nullptr;
    llvm::SmallVector<const Expr *, 4> Arguments;
    bindCallArguments(Call, Method, Object, Arguments);
    for (unsigned i = 0; i < Arguments.size(); ++i) {
      const ParmVarDecl *Parameter = Method->getParamDecl(i);
      if (Parameter == Receiver.Parameter)
        continue;
      if (argumentCanGiveBack(Parameter->getType(), Arguments[i], Referent,
                              Context))
        return EAccess::None;
    }
  }
  // Of a collection annotated with the member, an entry by the credit
  // side's predicate for its shape (givesEntryOfMember): of a collection of
  // pointers only a stored pointer, any other a lookup (round 325).
  if (Index && Collection) {
    const bool SlotResult =
        Result->isReferenceType() && Referent->isPointerType() &&
        isElementTypeOf(Referent->getPointeeType(), Of->getType(), Context);
    if (givesEntryOfMember(Call, Collection, Of, Context,
                           /*Loaded=*/SlotResult))
      return SlotResult ? EAccess::Slot : EAccess::Entry;
  } else {
    if ((Result->isPointerType() || Result->isReferenceType()) &&
        isElementTypeOf(Referent, Of->getType(), Context))
      return EAccess::Entry;
    // Of Member itself, a reference to a pointer to the element type is a
    // slot the owner keeps, not an entry (round 331).
    if (Result->isReferenceType() && Referent->isPointerType() &&
        isElementTypeOf(Referent->getPointeeType(), Of->getType(), Context))
      return EAccess::OwnerSlot;
  }
  // An iterator of the owner, by the test the credit uses.
  return Result->isRecordType() &&
                 isEntryOfOwnerType(
                     Result,
                     Receiver.Object->getType()->isPointerType()
                         ? Receiver.Object->getType()->getPointeeType()
                         : Receiver.Object->getType(),
                     Context)
             ? (Index ? EAccess::Iterator : EAccess::OwnerIterator)
             : EAccess::None;
}

/// What an iterator \p E is of: one an accessor gives, a copy of one, or a
/// tracked local each of whose reaching values is.
CProof::EAccess CProof::iterator(const Expr *E, int Depth) {
  if (!E || (Depth > 16 && depthCutOff()))
    return EAccess::None;
  // The one look-through of every proof (ignoreParenNoOp, round 334).
  E = ignoreParenNoOp(E);
  if (const auto *Temporary = dyn_cast<MaterializeTemporaryExpr>(E))
    return iterator(Temporary->getSubExpr(), Depth + 1);
  if (const auto *Cast = dyn_cast<ImplicitCastExpr>(E);
      Cast && (Cast->getCastKind() == CK_NoOp ||
               Cast->getCastKind() == CK_LValueToRValue))
    return iterator(Cast->getSubExpr(), Depth + 1);
  if (const auto *Construct = dyn_cast<CXXConstructExpr>(E);
      Construct && Construct->getNumArgs() == 1 &&
      Construct->getConstructor()->isCopyOrMoveConstructor())
    return iterator(Construct->getArg(0), Depth + 1);
  if (const EAccess Kind = access(E);
      Kind == EAccess::Iterator || Kind == EAccess::OwnerIterator)
    return Kind;
  const auto *Ref = dyn_cast<DeclRefExpr>(E);
  const auto *Local = Ref ? dyn_cast<VarDecl>(Ref->getDecl()) : nullptr;
  if (!Local || !Local->hasLocalStorage() || isa<ParmVarDecl>(Local))
    return EAccess::None;
  // Its values at the use, by the one routine (trackedValuesAt): of an
  // iterator nothing changes, its initializer.
  const CTrackedValues Reaching = trackedValuesAt(Local, Ref);
  if (Reaching.Kind != CTrackedValues::EKind::Values || Reaching.Given ||
      Reaching.Values.empty())
    return EAccess::None;
  EAccess Kind = EAccess::None;
  for (const auto &[Value, Stepped] : Reaching.Values) {
    const EAccess Each = Stepped ? EAccess::None : iterator(Value, Depth + 1);
    if (Each == EAccess::None || (Kind != EAccess::None && Each != Kind))
      return EAccess::None;
    Kind = Each;
  }
  return Kind;
}

/// The loop variable of a range-for over the member on the path (an entry,
/// by reference), or over a collection on it annotated with the same member
/// (a `T *` value, \p Loaded).
bool CProof::range(const CXXForRangeStmt *Range, bool Loaded) {
  if (Static || !Range->getRangeInit() ||
      (!Range->getRangeInit()->getType().getNonReferenceType()
            ->isConstantArrayType() &&
       !selectsOwnerAccessors(Range, Context)))
    return false;
  bool Index = false;
  if (!onPath(objectPath(Range->getRangeInit(), Body), Index))
    return false;
  const QualType Type = Range->getLoopVariable()->getType();
  const QualType Held = Type.getNonReferenceType();
  // Of the element itself (boundToElement, round 336).
  if (!boundToElement(Range->getLoopVariable(),
                      /*Loaded=*/!Type->isReferenceType()))
    return false;
  // A pointer by value only of a collection annotated with the member: of
  // Member itself a pointer it stores, not an element (round 340).
  if (Loaded)
    return Index && Held->isPointerType() &&
           isElementTypeOf(Held->getPointeeType(), Of->getType(), Context);
  return Type->isReferenceType() &&
         isElementTypeOf(Held, Of->getType(), Context);
}

bool CProof::local(const VarDecl *Local, const Stmt *At, int Depth) {
  // Memoized per (local, use), bounded by the pairs: a pair met again while
  // it is decided contributes nothing (TCCycleMemo, round 330).
  return LocalMemo.get(
      std::make_pair(Local, At), true,
      [&] { return localUncached(Local, At, Depth); },
      [](bool A, bool B) { return A && B; });
}

bool CProof::localUncached(const VarDecl *Local, const Stmt *At, int Depth) {
  // Its values at the use, by the one routine (trackedValuesAt); none seen
  // proves nothing (round 348).
  const CTrackedValues Reaching = trackedValuesAt(Local, At);
  if (Reaching.Kind != CTrackedValues::EKind::Values || Reaching.Given ||
      Reaching.Values.empty())
    return false;
  const CXXForRangeStmt *Range = Body.rangeForOf(Local);
  for (const auto &[Value, Stepped] : Reaching.Values) {
    if (Range && Range->getLoopVariable() == Local &&
        Value == Local->getInit()) {
      if (!range(Range, /*Loaded=*/true))
        return false;
      continue;
    }
    // Stepped: what it held there, stepped by a number. Its depth anew
    // (TCCycleMemo, round 331).
    if (Stepped ? !(Static && load(Value, 0)) : !value(Value, 0))
      return false;
  }
  return true;
}

/// The call \p E awaits, past wrappers, of a coroutine declared
/// DMibStaticStorage on its result, whose awaited result is static (B, round
/// 327); null otherwise.
static const CallExpr *awaitedStaticCall(const Expr *E) {
  const auto *Await = dyn_cast<CoawaitExpr>(E->IgnoreParens());
  if (!Await)
    return nullptr;
  const auto *Call =
      dyn_cast<CallExpr>(Await->getOperand()->IgnoreImplicit()->IgnoreParens());
  // By the one accessor of a call's result annotation (round 353).
  const FunctionDecl *Callee =
      Call && Call->getDirectCallee()
          ? resultAnnotatedCallee(Call,
                                  Call->getDirectCallee()->getASTContext())
          : nullptr;
  return Callee && returnsMalterlibFuture(Callee) && staticAnnotated(Callee)
             ? Call
             : nullptr;
}

bool CProof::value(const Expr *E, int Depth) {
  if (!E || (Depth > 32 && depthCutOff()) || E->getType().isNull() ||
      E->isInstantiationDependent())
    return false;
  // The one look-through of every proof (ignoreParenNoOp, round 334).
  E = ignoreParenNoOp(E);
  if (Static && awaitedStaticCall(E))
    return true;
  // Null by the lists' one definition (isNullPointerValue, round 338).
  if (isNullPointerValue(E, Context))
    return true;
  if (const auto *List = dyn_cast<InitListExpr>(E);
      List && !E->getType()->isRecordType()) {
    // By the one definition of every list (bracedValue, round 361).
    const Expr *Value = bracedValue(List);
    return Value && value(Value, Depth + 1);
  }
  if (const auto *Temporary = dyn_cast<MaterializeTemporaryExpr>(E))
    return value(Temporary->getSubExpr(), Depth + 1);
  // A template's pointer parameter in an instantiation is what it was given
  // (round 331), as in designates.
  if (const auto *Substituted = dyn_cast<SubstNonTypeTemplateParmExpr>(E))
    return value(Substituted->getReplacement(), Depth + 1);
  if (const auto *Default = dyn_cast<CXXDefaultArgExpr>(E))
    return value(Default->getExpr(), Depth + 1);
  if (const auto *Default = dyn_cast<CXXDefaultInitExpr>(E))
    return value(Default->getExpr(), Depth + 1);
  if (const auto *Cast = dyn_cast<ImplicitCastExpr>(E)) {
    switch (Cast->getCastKind()) {
    case CK_NoOp:
    case CK_BitCast:
    case CK_DerivedToBase:
    case CK_UncheckedDerivedToBase:
      return value(Cast->getSubExpr(), Depth + 1);
    // Through a conversion function, the call it is: declared
    // DMibStaticStorage, as the explicit call (round 328).
    case CK_UserDefinedConversion:
      return value(Cast->getSubExpr(), Depth + 1);
    case CK_NullToPointer:
      return true;
    case CK_LValueToRValue:
      return load(Cast->getSubExpr(), Depth + 1);
    case CK_ArrayToPointerDecay:
      return Static && designates(Cast->getSubExpr(), Depth + 1);
    default:
      return false;
    }
  }
  if (const auto *Cast = dyn_cast<ExplicitCastExpr>(E))
    return keepsOrAddsConst(Cast, Context) &&
           value(Cast->getSubExpr(), Depth + 1);
  if (const auto *Conditional = dyn_cast<ConditionalOperator>(E))
    return value(Conditional->getTrueExpr(), Depth + 1) &&
           value(Conditional->getFalseExpr(), Depth + 1);
  if (const auto *Conditional = dyn_cast<BinaryConditionalOperator>(E))
    return value(Conditional->getCommon(), Depth + 1) &&
           value(Conditional->getFalseExpr(), Depth + 1);
  if (const auto *Binary = dyn_cast<BinaryOperator>(E)) {
    if (Binary->isCommaOp())
      return value(Binary->getRHS(), Depth + 1);
    // A proven pointer stepped by a number.
    if (Static && Binary->isAdditiveOp() && Binary->getType()->isPointerType())
      return value(Binary->getLHS()->getType()->isPointerType()
                       ? Binary->getLHS()
                       : Binary->getRHS(),
                   Depth + 1);
    return false;
  }
  if (const auto *Unary = dyn_cast<UnaryOperator>(E)) {
    if (Unary->getOpcode() == UO_AddrOf)
      return designates(Unary->getSubExpr(), Depth + 1);
    if (Unary->getOpcode() == UO_PostInc || Unary->getOpcode() == UO_PostDec)
      return load(Unary->getSubExpr(), Depth + 1);
    return false;
  }
  if (const auto *Call = dyn_cast<CallExpr>(E)) {
    if (isBuiltinAddressOf(Call))
      return designates(Call->getArg(0), Depth + 1);
    if (annotatedCall(Call) && Call->getType()->isPointerType())
      return true;
    // A future of a function declared alike, its value static, given back
    // by a function whose result is a future too (round 336).
    if (Static && annotatedCall(Call) && Call->getDirectCallee() &&
        returnsMalterlibFuture(Call->getDirectCallee()))
      return true;
    if (!Static) {
      return access(Call) == EAccess::Entry &&
             Call->getType()->isPointerType();
    }
    return false;
  }
  return false;
}


bool CProof::load(const Expr *G, int Depth) {
  if (!G || (Depth > 32 && depthCutOff()) || G->isInstantiationDependent())
    return false;
  // The one look-through of every proof (ignoreParenNoOp, round 334).
  G = ignoreParenNoOp(G);
  // The awaited pointer a coroutine declared so gives, as a glvalue (round
  // 327).
  if (Static && awaitedStaticCall(G))
    return true;
  if (const auto *Cast = dyn_cast<ImplicitCastExpr>(G);
      Cast && Cast->getCastKind() == CK_NoOp)
    return load(Cast->getSubExpr(), Depth + 1);
  if (const auto *Temporary = dyn_cast<MaterializeTemporaryExpr>(G))
    return value(Temporary->getSubExpr(), Depth + 1);
  if (const auto *Conditional = dyn_cast<ConditionalOperator>(G))
    return load(Conditional->getTrueExpr(), Depth + 1) &&
           load(Conditional->getFalseExpr(), Depth + 1);
  if (const auto *Binary = dyn_cast<BinaryOperator>(G)) {
    if (Binary->isCommaOp())
      return load(Binary->getRHS(), Depth + 1);
    if (Binary->getOpcode() == BO_Assign)
      return value(Binary->getRHS(), Depth + 1);
    // Stepped in place, `p += 1`.
    if (Static && (Binary->getOpcode() == BO_AddAssign ||
                   Binary->getOpcode() == BO_SubAssign))
      return load(Binary->getLHS(), Depth + 1);
    return false;
  }
  if (const auto *Unary = dyn_cast<UnaryOperator>(G);
      Unary && (Unary->getOpcode() == UO_PreInc ||
                Unary->getOpcode() == UO_PreDec))
    return Static && load(Unary->getSubExpr(), Depth + 1);
  if (const auto *Member = dyn_cast<MemberExpr>(G)) {
    const auto *Declared = dyn_cast<ValueDecl>(Member->getMemberDecl());
    return Declared && annotatedAlike(Declared, Member);
  }
  if (const auto *Ref = dyn_cast<DeclRefExpr>(G)) {
    const ValueDecl *Declared = Ref->getDecl();
    const auto *Variable = dyn_cast<VarDecl>(Declared);
    // What the name stands for first (standsFor, round 330).
    if (!Variable || standsFor(Ref, Context) != Declared)
      return false;
    // Read in its own initializer, before it has its value (round 333).
    if (beforeItsValueUse(Body, Ref))
      return false;
    // A by-reference init capture is a local reference like any other, on
    // exactly its path below (round 339); a by-copy one is the copy made
    // where the lambda is made.
    if (Variable->isInitCapture() && !Variable->getType()->isReferenceType()) {
      const auto *Lambda =
          dyn_cast_or_null<LambdaExpr>(Body.declaredIn(Variable));
      return Lambda && !Lambda->isMutable() &&
             !Variable->getType()->isReferenceType() &&
             value(Variable->getInit(), Depth + 1);
    }
    // Copied by a lambda: what it was where the lambda is made, of one that
    // isn't mutable.
    // Of a copy of a copy, each non-mutable by-copy level resolved through
    // the next one out, to where the OUTERMOST copying closure is made
    // (round 341).
    if (Ref->refersToEnclosingVariableOrCapture()) {
      const Expr *Copying = nullptr;
      for (const Expr *Closure : Body.closuresAround(Ref)) {
        // A block copies what isn't `__block`, as it is where it is made
        // (round 337).
        if (const auto *Block = dyn_cast<BlockExpr>(Closure)) {
          if (!Block->getBlockDecl()->capturesVariable(Variable))
            continue;
          if (Variable->hasAttr<BlocksAttr>())
            break;
          Copying = Block;
          continue;
        }
        const auto *Lambda = cast<LambdaExpr>(Closure);
        const auto Capture =
            llvm::find_if(Lambda->captures(), [&](const LambdaCapture &Each) {
              return Each.capturesVariable() &&
                     Each.getCapturedVar() == Variable;
            });
        if (Capture == Lambda->capture_end())
          continue;
        if (Capture->getCaptureKind() == LCK_ByCopy) {
          if (Lambda->isMutable())
            return false;
          Copying = Lambda;
          continue;
        }
        break;
      }
      if (Copying) {
        if (annotatedAlike(Variable, Ref))
          return true;
        return Variable->hasLocalStorage() &&
               !Variable->getType()->isReferenceType() &&
               local(Variable, Copying, Depth + 1);
      }
    }
    if (annotatedAlike(Variable, Ref))
      return true;
    if (!Variable->hasLocalStorage() && !Variable->isInitCapture())
      return false;
    // A local reference to a slot: the slot's values at the use, when it is
    // bound to its bare name (trackedValuesAt); bound otherwise to a local
    // slot, nothing; else what it is bound to.
    if (Variable->getType()->isReferenceType()) {
      const Expr *Init = Variable->getInit();
      if (!Init || isa<ParmVarDecl>(Variable))
        return false;
      if (const CXXForRangeStmt *Range = Body.rangeForOf(Variable);
          Range && Range->getLoopVariable() == Variable)
        return range(Range, /*Loaded=*/true);
      const CTrackedValues Of = trackedValuesAt(Variable, Ref);
      // The use of the slot's name it is followed to, which the one routine
      // hands back (OfUse, round 336), standing for what it stands for.
      const Expr *SlotUse =
          Of.OfUse ? static_cast<const Expr *>(Of.OfUse) : Ref;
      switch (Of.Kind) {
      case CTrackedValues::EKind::NotSlot:
        return referenceBound(Variable, /*Loaded=*/true);
      case CTrackedValues::EKind::Nothing:
        return Of.Of && annotatedAlike(Of.Of, SlotUse);
      case CTrackedValues::EKind::Values:
        if (Of.Of && annotatedAlike(Of.Of, SlotUse))
          return true;
        return Of.Of && local(Of.Of, Ref, Depth + 1);
      }
      return false;
    }
    return local(Variable, Ref, Depth + 1);
  }
  if (const auto *Call = dyn_cast<CallExpr>(G)) {
    if (isRecognisedMoveOrForward(Call))
      return load(Call->getArg(0), Depth + 1);
    if (Static)
      return false;
    if (access(Call) == EAccess::Slot)
      return true;
    // `*It` of an iterator of a collection annotated with the member, a
    // slot; of Member's own iterator a pointer it stores, not an element
    // (round 340).
    if (const auto *Star = dyn_cast<CXXOperatorCallExpr>(Call);
        Star && Star->getOperator() == OO_Star && Star->getNumArgs() == 1 &&
        Star->getType()->isPointerType())
      return iterator(Star->getArg(0), Depth + 1) == EAccess::Iterator;
    return false;
  }
  return false;
}

bool CProof::designates(const Expr *E, int Depth) {
  if (!E || (Depth > 32 && depthCutOff()) || E->isInstantiationDependent())
    return false;
  // The one look-through of every proof (ignoreParenNoOp, round 334).
  E = ignoreParenNoOp(E);
  // The awaited reference a coroutine declared so gives (round 327).
  if (Static && E->isGLValue() && awaitedStaticCall(E))
    return true;
  // A template's reference parameter in an instantiation names what it was
  // given, `&tf_Subquery` of `template <auto &tf_Subquery>`, which the
  // language binds only to an object with static storage duration.
  if (const auto *Substituted = dyn_cast<SubstNonTypeTemplateParmExpr>(E))
    return designates(Substituted->getReplacement(), Depth + 1);
  if (const auto *Default = dyn_cast<CXXDefaultArgExpr>(E))
    return designates(Default->getExpr(), Depth + 1);
  if (const auto *Default = dyn_cast<CXXDefaultInitExpr>(E))
    return designates(Default->getExpr(), Depth + 1);
  if (const auto *Cast = dyn_cast<ImplicitCastExpr>(E)) {
    switch (Cast->getCastKind()) {
    case CK_NoOp:
    case CK_DerivedToBase:
    case CK_UncheckedDerivedToBase:
      return designates(Cast->getSubExpr(), Depth + 1);
    // Through a conversion function to a reference, the call it is (round
    // 331), as in value.
    case CK_UserDefinedConversion:
      return designates(Cast->getSubExpr(), Depth + 1);
    default:
      return false;
    }
  }
  if (const auto *Cast = dyn_cast<ExplicitCastExpr>(E))
    return Cast->isGLValue() && keepsOrAddsConst(Cast, Context) &&
           designates(Cast->getSubExpr(), Depth + 1);
  if (const auto *Conditional = dyn_cast<ConditionalOperator>(E))
    return designates(Conditional->getTrueExpr(), Depth + 1) &&
           designates(Conditional->getFalseExpr(), Depth + 1);
  if (const auto *Binary = dyn_cast<BinaryOperator>(E); Binary &&
                                                        Binary->isCommaOp())
    return designates(Binary->getRHS(), Depth + 1);
  // What a proven pointer points to: of static data, `*A` of an annotated
  // pointer; of an entry, the entry.
  auto Pointed = [&](const Expr *Pointer) {
    if (!Static)
      return value(Pointer, Depth + 1);
    const Expr *Bare = Pointer->IgnoreParenImpCasts();
    if (const auto *Address = dyn_cast<UnaryOperator>(Bare);
        Address && Address->getOpcode() == UO_AddrOf)
      return designates(Address->getSubExpr(), Depth + 1);
    if (const auto *Call = dyn_cast<CallExpr>(Bare))
      return annotatedCall(Call);
    if (isa<DeclRefExpr, MemberExpr>(Bare))
      return load(Bare, Depth + 1) &&
             annotatedAlike(isa<DeclRefExpr>(Bare)
                                ? cast<DeclRefExpr>(Bare)->getDecl()
                                : cast<ValueDecl>(
                                      cast<MemberExpr>(Bare)->getMemberDecl()),
                            Bare);
    return false;
  };
  if (const auto *Unary = dyn_cast<UnaryOperator>(E);
      Unary && Unary->getOpcode() == UO_Deref)
    return Pointed(Unary->getSubExpr());
  if (const auto *Call = dyn_cast<CallExpr>(E)) {
    if (isRecognisedMoveOrForward(Call))
      return designates(Call->getArg(0), Depth + 1);
    // Of a callee declared to return a reference (the declared result: a
    // call's own type is never one).
    if (annotatedCall(Call) &&
        Call->getCallReturnType(Context)->isReferenceType())
      return true;
    if (Static)
      return false;
    if (access(Call) == EAccess::Entry && Call->isGLValue())
      return true;
    if (const auto *Star = dyn_cast<CXXOperatorCallExpr>(Call);
        Star && Star->getOperator() == OO_Star && Star->getNumArgs() == 1 &&
        isElementTypeOf(Star->getType(), Of->getType(), Context)) {
      const EAccess Kind = iterator(Star->getArg(0), Depth + 1);
      return Kind == EAccess::Iterator || Kind == EAccess::OwnerIterator;
    }
    return false;
  }
  if (const auto *Ref = dyn_cast<DeclRefExpr>(E)) {
    const auto *Variable = dyn_cast<VarDecl>(Ref->getDecl());
    // What the name stands for first: a by-copy capture of a local
    // reference is the closure's own object, nothing it is bound to
    // (standsFor, round 330).
    if (!Variable || standsFor(Ref, Context) != Variable)
      return false;
    if (Variable->getType()->isReferenceType() &&
        annotatedAlike(Variable, Ref))
      return true;
    if (Static && !Variable->getType()->isReferenceType() &&
        Variable->hasGlobalStorage() &&
        Variable->getTLSKind() == VarDecl::TLS_None)
      return true;
    // A local reference, also a by-reference init capture, made where the
    // lambda is made (round 333): what it is bound to there.
    if ((Variable->hasLocalStorage() || Variable->isInitCapture()) &&
        !isa<ParmVarDecl>(Variable) && Variable->getType()->isReferenceType() &&
        Variable->getInit()) {
      if (const CXXForRangeStmt *Range = Body.rangeForOf(Variable);
          Range && Range->getLoopVariable() == Variable)
        return range(Range, /*Loaded=*/false);
      return referenceBound(Variable, /*Loaded=*/false);
    }
    return false;
  }
  // A string literal, and `__func__` and the other predefined function-name
  // variables, which have static storage duration (round 344).
  if (isa<StringLiteral, PredefinedExpr>(E))
    return Static;
  if (const auto *Member = dyn_cast<MemberExpr>(E)) {
    if (const auto *Variable = dyn_cast<VarDecl>(Member->getMemberDecl()))
      return Variable->getType()->isReferenceType()
                 ? annotatedAlike(Variable, Member)
                 : Static && Variable->hasGlobalStorage() &&
                       Variable->getTLSKind() == VarDecl::TLS_None;
    const auto *Field = dyn_cast<FieldDecl>(Member->getMemberDecl());
    if (!Field)
      return false;
    if (Field->getType()->isReferenceType())
      return annotatedAlike(Field, Member);
    // A part by containment of static data.
    if (!Static)
      return false;
    return Member->isArrow() ? Pointed(Member->getBase())
                             : designates(Member->getBase(), Depth + 1);
  }
  if (const auto *Element = dyn_cast<ArraySubscriptExpr>(E)) {
    if (!Static)
      return false;
    const Expr *Base = Element->getBase()->IgnoreParens();
    if (const auto *Decay = dyn_cast<ImplicitCastExpr>(Base);
        Decay && Decay->getCastKind() == CK_ArrayToPointerDecay)
      return designates(Decay->getSubExpr(), Depth + 1);
    return Pointed(Base);
  }
  return false;
}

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
    for (const FieldDecl *Field : Class->fields())
      if (HoldsCallable(Field->getType(), Depth + 1))
        return true;
    return false;
  };
  return HoldsCallable(Of, 0);
}


CProof::CArgument CProof::argument(QualType Type, const Expr *Argument,
                                   QualType Collection) {
  CArgument Judged;
  // A callable, a closure with or without captures, a function pointer or
  // reference, an object of a class with a call operator: the collection
  // would run it on its slots (round 327).
  // Of the parameter, the converted argument and the argument's own type,
  // before any conversion (argumentOwnType, round 354).
  if (holdsCallable(Type, Context) ||
      holdsCallable(Argument->getType(), Context) ||
      llvm::any_of(argumentOwnTypes(Argument),
                   [&](QualType Own) { return holdsCallable(Own, Context); })) {
    Judged.Proven = false;
    return Judged;
  }
  const QualType Referent = Type.getNonReferenceType();
  auto ElementOf = [&](QualType Element) {
    return isElementTypeOf(Element, Of->getType(), Context);
  };
  if (!Type->isReferenceType() && !Type->isPointerType() &&
      (isElementTypeOf(Type, Collection, Context) || ElementOf(Type))) {
    Judged.ByValue = true;
    Judged.Proven = false;
    return Judged;
  }
  // An argument given by reference or pointer whose own type is related to
  // the element type by inheritance in either direction, the element type,
  // derived from it or a base of it, may be an element: a proven entry
  // whatever the parameter's type, never a key (rounds 341, 345), by the one
  // test the credit's canGiveBack uses (relatedByInheritance).
  auto ElementOrDerived = [&](QualType Object) {
    if (Object.isNull())
      return false;
    if (ElementOf(Object))
      return true;
    llvm::SmallVector<QualType, 4> Elements;
    elementTypesOf(Of->getType(), Context, Elements);
    return llvm::any_of(Elements, [&](QualType Element) {
      return relatedByInheritance(Object, Element);
    });
  };
  // Of a parameter declared a pointer or a reference to the element type
  // itself, also a reference to such a pointer: an insert (round 346).
  Judged.Inserts =
      (Type->isPointerType() && ElementOf(Type->getPointeeType())) ||
      (Type->isReferenceType() && ElementOf(Referent)) ||
      (Type->isReferenceType() && Referent->isPointerType() &&
       ElementOf(Referent->getPointeeType()));
  // Whatever the parameter's spelling, a base pointer or a reference to a
  // pointer too, an argument that may be an element is a proven entry
  // (round 346).
  if ((Type->isPointerType() || Type->isReferenceType()) && !Judged.Inserts) {
    // Of each own object, the worst (argumentOwnTypes, round 355).
    const llvm::SmallVector<QualType, 2> OwnTypes = argumentOwnTypes(Argument);
    const bool Pointer = !OwnTypes.empty() && OwnTypes.front()->isPointerType();
    if (llvm::any_of(OwnTypes, [&](QualType OwnType) {
          return ElementOrDerived(OwnType->isPointerType()
                                      ? OwnType->getPointeeType()
                                      : OwnType.getNonReferenceType());
        })) {
      Judged.Asked = true;
      Judged.Proven =
          Pointer ? (Argument->isGLValue() ? loaded(Argument) : value(Argument))
                  : designates(Argument);
      return Judged;
    }
  }
  if (Type->isPointerType() && ElementOf(Type->getPointeeType())) {
    Judged.Asked = true;
    Judged.Proven = value(Argument);
  } else if (Type->isReferenceType() && Referent->isPointerType() &&
             ElementOf(Referent->getPointeeType())) {
    Judged.Asked = true;
    Judged.Proven = Argument->isGLValue() ? loaded(Argument) : value(Argument);
  } else if (Type->isReferenceType() && ElementOf(Referent)) {
    Judged.Asked = true;
    Judged.Proven = designates(Argument);
  } else if (Referent->isPointerType() ||
             ((Referent->isRecordType() || Referent->isArrayType()) &&
              (isIteratorType(Referent) || canReferBack(Referent, Context) ||
               Referent.getCanonicalType().getUnqualifiedType() ==
                   Collection.getCanonicalType().getUnqualifiedType()))) {
    // Anything else that can carry entries, another collection, an
    // iterator, a view, a record or pointer that can refer to elements,
    // for an insert and a removal alike (`f_InsertAfter(_OtherList,
    // _pAnchor)`, `f_Swap(_Foreign)`): only a collection on the same path
    // annotated with the same member, or one made empty (round 324).
    Judged.Proven = collection(Argument, Collection);
  } else {
    // An allow-list (round 328): a number, an enumeration, bool, or an
    // object of a key class; anything else, a pointer to member too, isn't
    // proven. A key class isn't polymorphic, has no call operator, can't
    // refer by the one walk of what can (cantRefer, round 330), and has
    // conversion functions only to a number, an enumeration, bool or
    // another key class, no conversion function template; of the
    // parameter's type and of the argument's own, before a conversion to a
    // base. It holds no callable anywhere the walk goes (round 331): a
    // closure type, a class with a call operator, a function pointer or
    // reference as a member, a base, an element or a template type
    // argument, captures or not; of a key only, not F's by-value result.
    // The one argument test of the credit and the verification alike
    // (argumentCanGiveBack, round 352): what can't give back an element of
    // Member passes, by what it holds by containment too.
    llvm::SmallVector<QualType, 4> Elements;
    elementTypesOf(Of->getType(), Context, Elements);
    Judged.Proven =
        !Elements.empty() && llvm::none_of(Elements, [&](QualType Element) {
          return argumentCanGiveBack(Type, Argument, Element, Context);
        });
  }
  return Judged;
}

bool CProof::collection(const Expr *E, QualType Own) {
  if (!E || E->isInstantiationDependent())
    return false;
  for (int Depth = 0; Depth < 16; ++Depth) {
    // The one look-through of every proof (ignoreParenNoOp, round 334).
    E = ignoreParenNoOp(E);
    if (const auto *Temporary = dyn_cast<MaterializeTemporaryExpr>(E))
      E = Temporary->getSubExpr();
    // Also written as a functional or other explicit cast that keeps the
    // value, `TCFree<CEntry>{}` (round 324).
    else if (const auto *Cast = dyn_cast<CastExpr>(E);
             Cast && (Cast->getCastKind() == CK_NoOp ||
                      Cast->getCastKind() == CK_ConstructorConversion))
      E = Cast->getSubExpr();
    else if (const auto *Call = dyn_cast<CallExpr>(E);
             Call && isRecognisedMoveOrForward(Call))
      E = Call->getArg(0);
    else
      break;
  }
  // The axioms of what is made apply to the annotated collection's OWN type
  // only (round 341): a record of another class, default-constructed too,
  // is judged like any argument, as a collection on the same path annotated
  // with the same member below.
  const bool OwnType = !Own.isNull() && !E->getType().isNull() &&
                       E->getType().getCanonicalType().getUnqualifiedType() ==
                           Own.getCanonicalType().getUnqualifiedType();
  // Made by a constructor: empty only given nothing written, no defaulted
  // argument used; a copy or a move of a collection on the same path
  // annotated with the same member; or given arguments that are each a
  // proven entry. Anything else, a number, a callable, a foreign pointer,
  // isn't (round 326).
  if (const auto *Construct = dyn_cast<CXXConstructExpr>(E);
      Construct && OwnType) {
    const CXXConstructorDecl *Constructor = Construct->getConstructor();
    if (const auto *Inheriting =
            dyn_cast_or_null<CXXConstructorDecl>(Constructor);
        Inheriting && Inheriting->isInheritingConstructor())
      Constructor = Inheriting->getInheritedConstructor().getConstructor();
    if (!Constructor || Construct->getNumArgs() > Constructor->getNumParams())
      return false;
    if (Construct->getNumArgs() == 0)
      return true;
    if (llvm::any_of(Construct->arguments(), [](const Expr *Argument) {
          return isa<CXXDefaultArgExpr>(Argument);
        }))
      return false;
    if (Constructor->isCopyOrMoveConstructor() && Construct->getNumArgs() == 1)
      return collection(Construct->getArg(0), Own);
    // Each argument by the one routine of what is given to an annotated
    // collection (argument, round 346), whatever the parameter's spelling: a
    // proven entry; a key or a number isn't, which a constructor, passing no
    // gate of a call, could make entries of its own from (round 326).
    for (unsigned i = 0; i < Construct->getNumArgs(); ++i) {
      const CArgument Judged = argument(Constructor->getParamDecl(i)->getType(),
                                        Construct->getArg(i), Own);
      if (!Judged.Proven || !Judged.Asked)
        return false;
    }
    return true;
  }
  if (isa<ImplicitValueInitExpr>(E))
    return OwnType;
  // Made by braces, of an aggregate too, judged like the constructor form
  // (round 331): what is value-initialized, `{}`, is empty; each field or
  // element, written or by its default member initializer, by the SAME
  // routine as a collection-call argument (argument, round 344): null of any
  // pointer type, a proven entry, a key, a nested aggregate walked the same
  // way, or the collection's own type made empty; a default-constructed
  // object of any other class isn't empty.
  // Each by the field's or element's DECLARED type, of a reference field a
  // reference (round 345). Every element is judged, written or not (round
  // 354): the array filler, and of what is value-initialized each default
  // member initializer it runs, by the same routine.
  TCRecursive<bool(const Expr *, QualType)> Made;
  // Each type and each default member initializer once (round 361): a
  // class that holds another several times at each of many levels is a DAG
  // of types; by-value containment has no cycles, so nothing is cut off.
  llvm::DenseMap<const void *, bool> TypesTold;
  llvm::DenseMap<const Expr *, bool> DefaultsTold;
  TCRecursive<bool(QualType, int)> ValueInitialized = [&](QualType Type,
                                                          int Level) -> bool {
    if (Type.isNull())
      return true;
    const void *Key = Type.getCanonicalType().getAsOpaquePtr();
    if (const auto It = TypesTold.find(Key); It != TypesTold.end())
      return It->second;
    TypesTold[Key] = true;
    auto Tell = [&]() -> bool {
      if (const ArrayType *Array = Context.getAsArrayType(Type))
        return ValueInitialized(Array->getElementType(), Level + 1);
      const auto *Record = Type->getAsCXXRecordDecl();
      if (!Record || !Record->hasDefinition())
        return true;
      Record = Record->getDefinition();
      for (const CXXBaseSpecifier &Base : Record->bases())
        if (!ValueInitialized(Base.getType(), Level + 1))
          return false;
      for (const FieldDecl *Field : Record->fields())
        if (Field->hasInClassInitializer() && Field->getInClassInitializer()
                ? !Made(Field->getInClassInitializer(), Field->getType())
                : !ValueInitialized(Field->getType(), Level + 1))
          return false;
      return true;
    };
    const bool Told = Tell();
    TypesTold[Key] = Told;
    return Told;
  };
  Made = [&](const Expr *Init, QualType Declared) -> bool {
    if (!Init)
      return true;
    Init = Init->IgnoreParens();
    if (Declared.isNull())
      Declared = Init->getType();
    if (isa<ImplicitValueInitExpr>(Init))
      return ValueInitialized(Init->getType(), 0);
    if (isa<CXXScalarValueInitExpr>(Init))
      return true;
    if (const auto *Default = dyn_cast<CXXDefaultInitExpr>(Init)) {
      const Expr *Written = Default->getExpr();
      if (const auto It = DefaultsTold.find(Written); It != DefaultsTold.end())
        return It->second;
      DefaultsTold[Written] = true;
      const bool Told = Made(Written, Default->getField()->getType());
      DefaultsTold[Written] = Told;
      return Told;
    }
    if (const auto *Inner = dyn_cast<InitListExpr>(Init)) {
      const QualType Type = Inner->getType();
      if (const ArrayType *Array = Context.getAsArrayType(Type))
        return llvm::all_of(Inner->inits(),
                            [&](const Expr *Each) {
                              return Made(Each, Array->getElementType());
                            }) &&
               (!Inner->hasArrayFiller() ||
                Made(Inner->getArrayFiller(), Array->getElementType()));
      const auto *Record = Type->getAsCXXRecordDecl();
      if (!Record || !Record->hasDefinition())
        return llvm::all_of(Inner->inits(), [&](const Expr *Each) {
          return Made(Each, QualType());
        });
      Record = Record->getDefinition();
      if (const FieldDecl *Union = Inner->getInitializedFieldInUnion())
        return Inner->getNumInits() == 0 ||
               Made(Inner->getInit(0), Union->getType());
      llvm::SmallVector<QualType, 8> Types;
      for (const CXXBaseSpecifier &Base : Record->bases())
        Types.push_back(Base.getType());
      for (const FieldDecl *Field : Record->fields())
        if (!Field->isUnnamedBitField())
          Types.push_back(Field->getType());
      for (unsigned i = 0; i < Inner->getNumInits(); ++i)
        if (!Made(Inner->getInit(i), i < Types.size() ? Types[i] : QualType()))
          return false;
      return true;
    }
    const QualType Type = Declared;
    if ((Type->isAnyPointerType() || Type->isMemberPointerType() ||
         Type->isNullPtrType() || Type->isBlockPointerType()) &&
        isNullPointerValue(Init, Context))
      return true;
    return argument(Type, Init, Own).Proven;
  };
  if (const auto *List = dyn_cast<InitListExpr>(E); List && OwnType)
    return Made(List, QualType());
  // A collection on the same path annotated with the same member.
  bool Index = false;
  return onPath(objectPath(E, Body), Index) && Index;
}

//===----------------------------------------------------------------------===//
// E. What a function declared DMibReturnsPart returns
//===----------------------------------------------------------------------===//

/// Whether \p Type is a declared owner (isDeclaredOwnerType, the one
/// definition the credit uses too).
static bool declaredOwner(QualType Type, const ASTContext &Context) {
  return isDeclaredOwnerType(Type, Context);
}

/// Whether the range of \p Range holds its elements by containment (E): a
/// built-in or fixed array, or a declared owner whose `begin` and `end`, as
/// the loop selects them, are its accessors (selectsOwnerAccessors); not a
/// view, whose elements are elsewhere.
static bool ownedRange(const CXXForRangeStmt *Range, const ASTContext &Context) {
  const QualType Type = Range->getRangeInit()->getType().getNonReferenceType();
  if (Type->isConstantArrayType())
    return true;
  return (isFixedArrayType(Type, Context) || declaredOwner(Type, Context)) &&
         selectsOwnerAccessors(Range, Context);
}

namespace {
/// What a `return` of a function declared `DMibReturnsPart` may give
/// (VERIFY-GRAMMAR E): null, the parameter declared so (or `*this` of a
/// member function declared so) or a part of it by containment.
class CPartProof {
public:
  CPartProof(const CBody &Body, const FunctionDecl *Function)
      : Body(Body), Context(Body.Context), Function(Function),
        Member(returnsPartMember(Function)) {}

  /// What the returned \p E is: a glvalue, a pointer, or a view or iterator
  /// by value.
  bool returned(const Expr *E) {
    if (!E)
      return true;
    // Of a declaration of the value class (returnsLoadedPart, round 345),
    // the value a pointer slot part holds or what it points to, `return
    // _Slot;`, `return *_Slot;`, `return *_pSlot;`, as for the iterator form
    // (handle).
    if (slotValue(E))
      return true;
    if (E->isGLValue())
      return part(E, 0);
    if (E->getType()->isPointerType() || E->getType()->isNullPtrType())
      return pointer(E, 0);
    return handle(E, 0);
  }

private:
  /// Whether \p E is the value a pointer slot that a root parameter of the
  /// value class names holds (a prvalue, its load), or what that value
  /// points to (a glvalue, `*` of its load): of a reference to the slot the
  /// parameter itself, of a pointer to it `*` of the parameter; the slot
  /// const, the parameter neither changed nor given where it can be.
  bool slotValue(const Expr *E) const {
    E = ignoreParenNoOp(E);
    bool Pointee = false;
    if (const auto *Star = dyn_cast<UnaryOperator>(E);
        Star && Star->getOpcode() == UO_Deref && E->isGLValue()) {
      Pointee = true;
      E = ignoreParenNoOp(Star->getSubExpr());
    } else if (E->isGLValue())
      return false;
    // The load of the slot.
    const auto *Load = dyn_cast<ImplicitCastExpr>(E);
    if (!Load || Load->getCastKind() != CK_LValueToRValue)
      return false;
    const Expr *Slot = ignoreParenNoOp(Load->getSubExpr());
    bool ThroughPointer = false;
    if (const auto *Star = dyn_cast<UnaryOperator>(Slot);
        Star && Star->getOpcode() == UO_Deref) {
      ThroughPointer = true;
      Slot = Star->getSubExpr()->IgnoreParenImpCasts();
    }
    const auto *Ref = dyn_cast<DeclRefExpr>(Slot);
    const auto *Parameter =
        Ref ? dyn_cast<ParmVarDecl>(Ref->getDecl()) : nullptr;
    if (!Parameter || Parameter->getDeclContext() != Function ||
        standsFor(Ref, Context) != Parameter || !rootParameter(Parameter) ||
        !returnsLoadedPart(Function, Parameter->getFunctionScopeIndex()) ||
        Body.untracking(Parameter) || Body.assigned(Parameter))
      return false;
    const QualType Type = Parameter->getType();
    if (ThroughPointer ? !Type->isPointerType() : !Type->isReferenceType())
      return false;
    // Of what it points to, `*` of the load; else the load, a pointer.
    const QualType Held = Type->getPointeeType();
    return Held->isPointerType() && Held.isConstQualified() &&
           (Pointee || E->getType()->isPointerType());
  }
  bool part(const Expr *E, int Depth);
  bool pointer(const Expr *E, int Depth);
  /// Whether the pointer \p E points to a whole object, not into an array:
  /// `this`, `&_Param`, `&Object`, a local holding one; indexed or offset it
  /// names nothing (round 356).
  bool wholeObjectPointer(const Expr *E) const;
  bool handle(const Expr *E, int Depth);
  bool call(const CallExpr *Call, int Depth);
  bool rootParameter(const ValueDecl *Declared) const {
    const auto *Parameter = dyn_cast<ParmVarDecl>(Declared);
    return Parameter && Parameter->getDeclContext() == Function &&
           returnsPartOfParameter(Function, Parameter->getFunctionScopeIndex());
  }
  /// Whether \p Declared is the explicit object parameter of the function,
  /// by reference, the object it is called on (round 324).
  bool explicitObject(const ValueDecl *Declared) const {
    const auto *Method = dyn_cast<CXXMethodDecl>(Function);
    return Method && Method->isExplicitObjectMemberFunction() &&
           Method->getNumParams() >= 1 && Method->getParamDecl(0) == Declared &&
           Method->getParamDecl(0)->getType()->isReferenceType();
  }
  /// Whether \p Base, of a member, is the object the function is called on:
  /// `this->`, `(*this).`, its explicit object parameter, also through local
  /// references and pointers made from it, by the shared tracked-local
  /// routine the object form uses (local, round 352).
  bool objectBase(const MemberExpr *Named) {
    return Named->isArrow() ? objectPointer(Named->getBase(), 0)
                            : objectGlvalue(Named->getBase(), 0);
  }
  /// What \p E converts to a base of, the object seen through it, an
  /// inherited Member (round 355): an implicit or written conversion to a
  /// base, `static_cast<CBase const *>(this)`, that removes no const; else
  /// null.
  const Expr *toBase(const Expr *E) const {
    const auto *Cast = dyn_cast<CastExpr>(E);
    if (!Cast)
      return nullptr;
    // The written cast, also its no-op part, `static_cast<CBase const *>`.
    if (const auto *Written = dyn_cast<ExplicitCastExpr>(Cast))
      return (Cast->getCastKind() == CK_NoOp ||
              Cast->getCastKind() == CK_DerivedToBase ||
              Cast->getCastKind() == CK_UncheckedDerivedToBase) &&
                     keepsOrAddsConst(Written, Context)
                 ? Cast->getSubExpr()
                 : nullptr;
    return Cast->getCastKind() == CK_DerivedToBase ||
                   Cast->getCastKind() == CK_UncheckedDerivedToBase
               ? Cast->getSubExpr()
               : nullptr;
  }
  /// Whether the pointer \p E points to exactly the object (objectBase).
  bool objectPointer(const Expr *E, int Depth) {
    if (!E || Depth > 32)
      return false;
    E = E->IgnoreParens();
    if (const Expr *Through = toBase(E))
      return objectPointer(Through, Depth + 1);
    if (const auto *Cast = dyn_cast<ImplicitCastExpr>(E);
        Cast && (Cast->getCastKind() == CK_NoOp ||
                 Cast->getCastKind() == CK_LValueToRValue))
      return Cast->getCastKind() == CK_NoOp
                 ? objectPointer(Cast->getSubExpr(), Depth + 1)
                 : objectPointerLoaded(Cast->getSubExpr(), Depth + 1);
    if (isa<CXXThisExpr>(E))
      return true;
    if (const auto *Address = dyn_cast<UnaryOperator>(E);
        Address && Address->getOpcode() == UO_AddrOf)
      return objectGlvalue(Address->getSubExpr(), Depth + 1);
    return false;
  }
  /// Of a pointer local loaded, each value it holds (local).
  bool objectPointerLoaded(const Expr *E, int Depth) {
    const auto *Ref = dyn_cast<DeclRefExpr>(E->IgnoreParens());
    const auto *Local = Ref ? dyn_cast<VarDecl>(Ref->getDecl()) : nullptr;
    if (!Local || !Local->hasLocalStorage() || isa<ParmVarDecl>(Local) ||
        Local->getType()->isReferenceType())
      return false;
    return local(Local, Ref, Depth + 1, &CPartProof::objectPointer);
  }
  /// Whether the glvalue \p E designates exactly the object (objectBase).
  bool objectGlvalue(const Expr *E, int Depth) {
    if (!E || Depth > 32)
      return false;
    E = E->IgnoreParens();
    if (const Expr *Through = toBase(E))
      return objectGlvalue(Through, Depth + 1);
    if (const auto *Cast = dyn_cast<ImplicitCastExpr>(E);
        Cast && Cast->getCastKind() == CK_NoOp)
      return objectGlvalue(Cast->getSubExpr(), Depth + 1);
    if (const auto *Star = dyn_cast<UnaryOperator>(E);
        Star && Star->getOpcode() == UO_Deref)
      return objectPointer(Star->getSubExpr(), Depth + 1);
    if (const auto *Ref = dyn_cast<DeclRefExpr>(E)) {
      if (standsFor(Ref, Context) != Ref->getDecl())
        return false;
      if (explicitObject(Ref->getDecl()))
        return true;
      // A local reference is what it is bound to.
      const auto *Local = dyn_cast<VarDecl>(Ref->getDecl());
      return Local && Local->hasLocalStorage() && !isa<ParmVarDecl>(Local) &&
             Local->getType()->isReferenceType() && Local->getInit() &&
             !isExtendingReference(Local) &&
             objectGlvalue(Local->getInit(), Depth + 1);
    }
    return false;
  }
  bool local(const VarDecl *Local, const Stmt *At, int Depth,
             bool (CPartProof::*Each)(const Expr *, int));
  bool localUncached(const VarDecl *Local, const Stmt *At, int Depth,
                     bool (CPartProof::*Each)(const Expr *, int));
  TCCycleMemo<std::tuple<const VarDecl *, const Stmt *, int>, bool> LocalMemo;
  /// Of each local reference, what part finds it bound to, once per
  /// reference at depth 0 of it alone (round 361).
  TCCycleMemo<const VarDecl *, bool> ReferenceMemo;

  const CBody &Body;
  ASTContext &Context;
  const FunctionDecl *Function;
  /// Of `DMibReturnsPart(Member)`, the member of `this` it names: the root.
  const FieldDecl *Member;
};
} // namespace

/// Whether \p Value is the address of a whole object, not of an element of
/// an array: `this`, `&*this`, `&Object`, `&Object.m_Member`, past no-op and
/// base casts, which a step, an index or an offset leaves (round 353).
static bool namesWholeObject(const Expr *Value) {
  const Expr *E = Value ? Value->IgnoreParens() : nullptr;
  for (int Depth = 0; E && Depth < 16; ++Depth) {
    const auto *Cast = dyn_cast<CastExpr>(E);
    if (!Cast || !(Cast->getCastKind() == CK_NoOp ||
                   Cast->getCastKind() == CK_DerivedToBase ||
                   Cast->getCastKind() == CK_UncheckedDerivedToBase))
      break;
    E = Cast->getSubExpr()->IgnoreParens();
  }
  if (!E)
    return false;
  if (isa<CXXThisExpr>(E))
    return true;
  const auto *Address = dyn_cast<UnaryOperator>(E);
  if (!Address || Address->getOpcode() != UO_AddrOf)
    return false;
  const Expr *Object = Address->getSubExpr()->IgnoreParens();
  if (const auto *Star = dyn_cast<UnaryOperator>(Object);
      Star && Star->getOpcode() == UO_Deref)
    return isa<CXXThisExpr>(Star->getSubExpr()->IgnoreParenImpCasts());
  return isa<DeclRefExpr, MemberExpr>(Object) &&
         !Object->getType()->isArrayType();
}

bool CPartProof::local(const VarDecl *Local, const Stmt *At, int Depth,
                       bool (CPartProof::*Each)(const Expr *, int)) {
  // Memoized per (local, use, what each value is asked), bounded by those: a
  // key met again while it is decided contributes nothing (TCCycleMemo,
  // round 330).
  const int Asked = Each == &CPartProof::pointer         ? 0
                    : Each == &CPartProof::handle        ? 1
                    : Each == &CPartProof::objectPointer ? 3
                                                         : 2;
  return LocalMemo.get(
      std::make_tuple(Local, At, Asked), true,
      [&] { return localUncached(Local, At, Depth, Each); },
      [](bool A, bool B) { return A && B; });
}

bool CPartProof::localUncached(const VarDecl *Local, const Stmt *At, int Depth,
                               bool (CPartProof::*Each)(const Expr *, int)) {
  // A step of it, `++p`, `p += 2`, stays in what the values that reach the
  // step are in, each step once (a loop steps it again).
  // One that names the object, `this` or a path, and is then stepped,
  // indexed or offset names nothing (round 353): the object form never
  // follows a step, and under a step no value may be a whole object.
  llvm::SmallPtrSet<const Expr *, 4> Stepped;
  bool Valued = false;
  TCRecursive<bool(const Stmt *, bool)> Reaches = [&](const Stmt *Where,
                                                      bool Under) -> bool {
    // Its values there, by the one routine (trackedValuesAt).
    const CTrackedValues Reaching = trackedValuesAt(Local, Where);
    if (Reaching.Kind != CTrackedValues::EKind::Values || Reaching.Given ||
        Reaching.Values.empty())
      return false;
    for (const auto &Value : Reaching.Values) {
      if (Value.second) {
        if (Each == &CPartProof::objectPointer)
          return false;
        if (Stepped.insert(Value.first).second && !Reaches(Value.first, true))
          return false;
        continue;
      }
      if (Under && namesWholeObject(Value.first))
        return false;
      // Its depth anew (TCCycleMemo, round 331).
      if (!(this->*Each)(Value.first, 0))
        return false;
      Valued = true;
    }
    return true;
  };
  return Reaches(At, false) && Valued;
}

/// A call (E): a recognised move or forward of a part; what a callee
/// declared `DMibReturnsPart` gives given only parts; an accessor of a
/// declared owner that is a part, recognised by its declared result and
/// given no pointer or reference to an element.
bool CPartProof::call(const CallExpr *Call, int Depth) {
  if (isRecognisedMoveOrForward(Call) || isBuiltinAddressOf(Call))
    return Call->getArg(0)->isGLValue() ? part(Call->getArg(0), Depth + 1)
                                        : pointer(Call->getArg(0), Depth + 1);
  // By the one classification (returnsLoadedPart, round 344): a place, a
  // part when the part is; the value a part holds, as a load of it is: the
  // root's own value only, as `*_It` or a copy of `_It` is (handle), never a
  // part of what holds the slot, `fg_Deref(_h.m_It)`.
  if (const llvm::SmallVector<CReturnedPart, 2> Parts = returnedPartsOf(Call);
      !Parts.empty())
    return llvm::all_of(Parts, [&](const CReturnedPart &Each) {
      // Of both readings (round 347), a part by each.
      if (Each.Both &&
          !(Each.Argument->isGLValue() ? part(Each.Argument, Depth + 1)
                                       : pointer(Each.Argument, Depth + 1)))
        return false;
      if (Each.Loaded)
        return Each.Slot && handle(Each.Slot, Depth + 1);
      return Each.Argument->isGLValue() ? part(Each.Argument, Depth + 1)
                                        : pointer(Each.Argument, Depth + 1);
    });
  const auto *Method =
      dyn_cast_or_null<CXXMethodDecl>(Call->getDirectCallee());
  if (!Method || Method->isStatic())
    return false;
  const CReceiver Receiver = receiverOf(Call, Method);
  if (!Receiver.Object)
    return false;
  const QualType Owner = Receiver.Object->getType()->isPointerType()
                             ? Receiver.Object->getType()->getPointeeType()
                             : Receiver.Object->getType().getNonReferenceType();
  // `*` or `->` of an iterator, what it is into: of an iterator proven as a
  // handle, an element of a declared owner (round 325).
  if ((Method->getOverloadedOperator() == OO_Star ||
       Method->getOverloadedOperator() == OO_Arrow) &&
      Method->getNumParams() == 0 &&
      !Receiver.Object->getType()->isPointerType() && isIteratorType(Owner))
    return handle(Receiver.Object, Depth + 1);
  // The one test of an accessor of a declared owner that gives one of its
  // elements (ownerAccessorGivesElement, round 347).
  if (!ownerAccessorGivesElement(Call, Method, Owner, Receiver.Parameter,
                                 Context))
    return false;
  return Receiver.Object->getType()->isPointerType()
             ? pointer(Receiver.Object, Depth + 1)
             : part(Receiver.Object, Depth + 1);
}

bool CPartProof::wholeObjectPointer(const Expr *E) const {
  // Past no-op and base conversions, `this`, `&Object`, or a local pointer
  // any value of which is one, or whose values can't be told.
  for (int Depth = 0; E && Depth < 16; ++Depth) {
    E = ignoreParenNoOp(E);
    if (namesWholeObject(E))
      return true;
    const auto *Cast = dyn_cast<CastExpr>(E);
    if (Cast && (Cast->getCastKind() == CK_DerivedToBase ||
                 Cast->getCastKind() == CK_UncheckedDerivedToBase ||
                 Cast->getCastKind() == CK_NoOp)) {
      E = Cast->getSubExpr();
      continue;
    }
    if (Cast && Cast->getCastKind() == CK_LValueToRValue) {
      const auto *Ref =
          dyn_cast<DeclRefExpr>(Cast->getSubExpr()->IgnoreParens());
      const auto *Local = Ref ? dyn_cast<VarDecl>(Ref->getDecl()) : nullptr;
      if (!Local || !Local->hasLocalStorage() || isa<ParmVarDecl>(Local))
        return false;
      const CTrackedValues Reaching = trackedValuesAt(Local, Ref);
      if (Reaching.Kind != CTrackedValues::EKind::Values || Reaching.Given)
        return true;
      return llvm::any_of(Reaching.Values, [&](const auto &Value) {
        return Value.second || wholeObjectPointer(Value.first);
      });
    }
    return false;
  }
  return false;
}

bool CPartProof::part(const Expr *E, int Depth) {
  if (!E || (Depth > 32 && depthCutOff()) || E->isInstantiationDependent())
    return false;
  // The one look-through of every proof (ignoreParenNoOp, round 334).
  E = ignoreParenNoOp(E);
  if (const auto *Cast = dyn_cast<ImplicitCastExpr>(E)) {
    switch (Cast->getCastKind()) {
    case CK_NoOp:
    case CK_DerivedToBase:
    case CK_UncheckedDerivedToBase:
      return part(Cast->getSubExpr(), Depth + 1);
    default:
      return false;
    }
  }
  if (const auto *Cast = dyn_cast<ExplicitCastExpr>(E))
    return Cast->isGLValue() && keepsOrAddsConst(Cast, Context) &&
           part(Cast->getSubExpr(), Depth + 1);
  if (const auto *Conditional = dyn_cast<ConditionalOperator>(E))
    return part(Conditional->getTrueExpr(), Depth + 1) &&
           part(Conditional->getFalseExpr(), Depth + 1);
  if (const auto *Comma = dyn_cast<BinaryOperator>(E);
      Comma && Comma->isCommaOp())
    return part(Comma->getRHS(), Depth + 1);
  if (const auto *Unary = dyn_cast<UnaryOperator>(E);
      Unary && Unary->getOpcode() == UO_Deref)
    return pointer(Unary->getSubExpr(), Depth + 1);
  if (const auto *Named = dyn_cast<MemberExpr>(E)) {
    const auto *Field = dyn_cast<FieldDecl>(Named->getMemberDecl());
    // The member named, of the object.
    if (Member && Field && Field->getCanonicalDecl() == Member)
      return objectBase(Named);
    if (!Field || Field->isMutable() || Field->getType()->isReferenceType())
      return false;
    return Named->isArrow() ? pointer(Named->getBase(), Depth + 1)
                            : part(Named->getBase(), Depth + 1);
  }
  // An element of a built-in array; of a pointer, `_p[i]` as `*(_p + i)`.
  if (const auto *Element = dyn_cast<ArraySubscriptExpr>(E)) {
    const auto *Decay =
        dyn_cast<ImplicitCastExpr>(Element->getBase()->IgnoreParens());
    if (Decay && Decay->getCastKind() == CK_ArrayToPointerDecay)
      return part(Decay->getSubExpr(), Depth + 1);
    // Indexed inside the expression, a pointer to a whole object names
    // nothing (round 356), `this[1]`, `p[1]`.
    return Element->getBase()->getType()->isPointerType() &&
           !wholeObjectPointer(Element->getBase()) &&
           pointer(Element->getBase(), Depth + 1);
  }
  if (const auto *Call = dyn_cast<CallExpr>(E))
    return call(Call, Depth);
  if (const auto *Ref = dyn_cast<DeclRefExpr>(E)) {
    const auto *Variable = dyn_cast<VarDecl>(Ref->getDecl());
    // What the name stands for first (standsFor, round 330).
    if (!Variable || standsFor(Ref, Context) != Variable)
      return false;
    if (rootParameter(Variable))
      return Variable->getType()->isReferenceType();
    // The object, by its explicit object parameter, of the object form.
    if (explicitObject(Variable))
      return returnsPartOfObject(Function) && !Member;
    // A local reference: what it is bound to; the loop variable of a
    // range-for over a part.
    if (Variable->hasLocalStorage() && !isa<ParmVarDecl>(Variable) &&
        Variable->getType()->isReferenceType() && Variable->getInit()) {
      if (const CXXForRangeStmt *Range = Body.rangeForOf(Variable);
          Range && Range->getLoopVariable() == Variable)
        return Range->getRangeInit() && ownedRange(Range, Context) &&
               boundToElement(Variable, /*Loaded=*/false) &&
               part(Range->getRangeInit(), Depth + 1);
      return ReferenceMemo.get(
          Variable, false, [&] { return part(Variable->getInit(), 0); },
          [](bool A, bool B) { return A && B; });
    }
    return false;
  }
  return false;
}

bool CPartProof::pointer(const Expr *E, int Depth) {
  if (!E || (Depth > 32 && depthCutOff()) || E->isInstantiationDependent())
    return false;
  // The one look-through of every proof (ignoreParenNoOp, round 334).
  E = ignoreParenNoOp(E);
  if (isNullPointerValue(E, Context))
    return true;
  if (isa<CXXThisExpr>(E))
    return returnsPartOfObject(Function) && !Member;
  if (const auto *Cast = dyn_cast<ImplicitCastExpr>(E)) {
    switch (Cast->getCastKind()) {
    case CK_NoOp:
    case CK_DerivedToBase:
    case CK_UncheckedDerivedToBase:
      return pointer(Cast->getSubExpr(), Depth + 1);
    case CK_NullToPointer:
      return true;
    case CK_ArrayToPointerDecay:
      return part(Cast->getSubExpr(), Depth + 1);
    case CK_LValueToRValue: {
      // Past the xvalue a return of a local or a parameter makes of it, also
      // an explicit recognised move, which is that value (round 336).
      const Expr *Loaded = ignoreParenNoOp(Cast->getSubExpr());
      if (const auto *Moved = dyn_cast<CallExpr>(Loaded);
          Moved && isRecognisedMoveOrForward(Moved) && Moved->getNumArgs() == 1)
        Loaded = ignoreParenNoOp(Moved->getArg(0));
      const auto *Ref = dyn_cast<DeclRefExpr>(Loaded);
      const auto *Variable = Ref ? dyn_cast<VarDecl>(Ref->getDecl()) : nullptr;
      // What the name stands for first (standsFor, round 330).
      if (!Variable || standsFor(Ref, Context) != Variable ||
          !Variable->getType().getNonReferenceType()->isPointerType())
        return false;
      // The pointer parameter declared so, never pointed elsewhere; only of
      // a pointer type itself, not a reference to a pointer, whose load is
      // the value in the caller's slot (round 329).
      if (rootParameter(Variable))
        return Variable->getType()->isPointerType() &&
               !Body.assigned(Variable) && !Body.untracking(Variable);
      if (!Variable->hasLocalStorage() || isa<ParmVarDecl>(Variable))
        return false;
      // Also a local reference to a pointer local, by the one routine.
      return local(Variable, Ref, Depth, &CPartProof::pointer);
    }
    default:
      return false;
    }
  }
  if (const auto *Cast = dyn_cast<ExplicitCastExpr>(E))
    return keepsOrAddsConst(Cast, Context) &&
           pointer(Cast->getSubExpr(), Depth + 1);
  if (const auto *Conditional = dyn_cast<ConditionalOperator>(E))
    return pointer(Conditional->getTrueExpr(), Depth + 1) &&
           pointer(Conditional->getFalseExpr(), Depth + 1);
  if (const auto *Binary = dyn_cast<BinaryOperator>(E)) {
    if (Binary->isCommaOp())
      return pointer(Binary->getRHS(), Depth + 1);
    // A pointer stepped by a number; of a pointer to a whole object,
    // offset inside the expression, nothing (round 356), `p + 1`.
    if (Binary->isAdditiveOp() && Binary->getType()->isPointerType()) {
      const Expr *Stepped = Binary->getLHS()->getType()->isPointerType()
                                ? Binary->getLHS()
                                : Binary->getRHS();
      return !wholeObjectPointer(Stepped) && pointer(Stepped, Depth + 1);
    }
    return false;
  }
  if (const auto *Unary = dyn_cast<UnaryOperator>(E);
      Unary && Unary->getOpcode() == UO_AddrOf)
    return part(Unary->getSubExpr(), Depth + 1);
  if (const auto *Call = dyn_cast<CallExpr>(E))
    return call(Call, Depth);
  return false;
}

bool CPartProof::handle(const Expr *E, int Depth) {
  for (int Step = 0; E && Step < 16; ++Step) {
    // The one look-through of every proof (ignoreParenNoOp, round 334).
    E = ignoreParenNoOp(E);
    if (const auto *Temporary = dyn_cast<MaterializeTemporaryExpr>(E))
      E = Temporary->getSubExpr();
    // An explicit recognised move of it is that value (round 336).
    else if (const auto *Moved = dyn_cast<CallExpr>(E);
             Moved && isRecognisedMoveOrForward(Moved) &&
             Moved->getNumArgs() == 1)
      E = Moved->getArg(0);
    else if (const auto *Cast = dyn_cast<ImplicitCastExpr>(E);
             Cast && (Cast->getCastKind() == CK_NoOp ||
                      Cast->getCastKind() == CK_LValueToRValue ||
                      Cast->getCastKind() == CK_ConstructorConversion))
      E = Cast->getSubExpr();
    // A copy or move only of an iterator or a handle, not of an owner,
    // which is a new object and not a part (round 331).
    else if (const auto *Construct = dyn_cast<CXXConstructExpr>(E);
             Construct && Construct->getNumArgs() == 1 &&
             Construct->getConstructor() &&
             Construct->getConstructor()->isCopyOrMoveConstructor() &&
             (isIteratorType(Construct->getType()) ||
              (!isDeclaredOwnerType(Construct->getType(), Context) &&
               canReferBack(Construct->getType(), Context))))
      E = Construct->getArg(0);
    else
      break;
  }
  if (!E || (Depth > 32 && depthCutOff()))
    return false;
  if (const auto *Call = dyn_cast<CallExpr>(E))
    return call(Call, Depth);
  // The root parameter itself, an iterator or a handle by value or by
  // reference to const, returned as it is or copied (round 333), that the
  // body neither changes nor gives where it can be.
  if (const auto *Ref = dyn_cast<DeclRefExpr>(E))
    if (const auto *Parameter = dyn_cast<ParmVarDecl>(Ref->getDecl());
        Parameter && standsFor(Ref, Context) == Parameter &&
        rootParameter(Parameter) &&
        (!Parameter->getType()->isReferenceType() ||
         Parameter->getType().getNonReferenceType().isConstQualified()) &&
        !Body.untracking(Parameter) && !Body.assigned(Parameter))
      return true;
  // A local iterator each of whose reaching values is one.
  if (const auto *Ref = dyn_cast<DeclRefExpr>(E))
    if (const auto *Local = dyn_cast<VarDecl>(Ref->getDecl());
        Local && standsFor(Ref, Context) == Local && Local->hasLocalStorage() &&
        !isa<ParmVarDecl>(Local) && !Local->getType()->isReferenceType())
      return local(Local, Ref, Depth, &CPartProof::handle);
  return false;
}

namespace {
/// The verification of one body (A and B).
class CVerifier {
public:
  CVerifier(const CBody &Body,
            llvm::function_ref<void(const CVerifyFinding &)> Report,
            CVerifyLists Lists)
      : Body(Body), Context(Body.Context), Report(Report), Lists(Lists) {}
  void run();
  void members();

private:
  void report(EVerifyFinding Kind, const Stmt *At, const NamedDecl *Declared);
  void fixedUse(const Expr *Use, const FieldDecl *Field, bool OnThis = false);
  void constCastUse(const MemberExpr *Member, const FieldDecl *Field);
  void holder(const CHolderOperation &Operation);
  void annotatedUse(const Expr *Use, const ValueDecl *Declared);
  bool formsView(const Expr *E, const CNode &Parent, const ValueDecl *Declared);
  void slotUse(const Expr *E, const ValueDecl *Declared, const CPath &Path,
               int Depth = 0);
  void collectionUse(const Expr *E, const ValueDecl *Declared,
                     const CPath &Path, int Depth = 0);
  void collectionCall(const CallExpr *Call, const ValueDecl *Declared,
                      const CPath &Path);
  void slotResult(const Expr *Call, const ValueDecl *Declared,
                  const CPath &Path);
  /// What is given to \p Declared, \p Value, with \p Path the object of
  /// where it is put.
  void given(const ValueDecl *Declared, const Expr *Value, const CPath &Path);
  void givenToFunction(const FunctionDecl *Function, const Expr *Value);
  void calls(const Expr *Call);
  void aggregate(const Expr *List);

  const CBody &Body;
  ASTContext &Context;
  llvm::function_ref<void(const CVerifyFinding &)> Report;
  /// The lists that run.
  CVerifyLists Lists;
  llvm::DenseSet<std::pair<const Stmt *, const NamedDecl *>> Reported;
  /// Whether slotUse follows a slot of an annotated collection
  /// (slotResult): what is assigned to it is judged as an entry.
  bool ElementSlot = false;
  /// Of an argument a KEPT bound actor call holds by reference (round 356):
  /// proven only by what can't change before the call runs.
  bool HeldByReference = false;
};
} // namespace

void CVerifier::report(EVerifyFinding Kind, const Stmt *At,
                       const NamedDecl *Declared) {
  if (!At || !Reported.insert({At, Declared}).second)
    return;
  // Not where it can't run: a branch a constant condition never takes.
  for (const Stmt *From = At, *Up = aboveIn(Body, At); Up;
       From = Up, Up = aboveIn(Body, Up))
    if (const auto *If = dyn_cast<IfStmt>(Up);
        If && (From == If->getThen() || From == If->getElse()) &&
        !llvm::is_contained(keptBranches(If, &Context), From))
      return;
  CVerifyFinding Finding;
  Finding.Kind = Kind;
  Finding.At = At;
  Finding.Declared = Declared;
  if (Kind == EVerifyFinding::Fixed || Kind == EVerifyFinding::FixedHolder ||
      Kind == EVerifyFinding::ConstCast) {
    const CWhere Where = whereIn(Body, At);
    Finding.Where = Where.Where;
    Finding.WhereKind = Where.WhereKind;
  }
  Report(Finding);
}

void CVerifier::fixedUse(const Expr *Use, const FieldDecl *Field, bool OnThis) {
  // In a constructor or the destructor of its class acting on `this`, its
  // member initializers and default member initializers, the same analysis,
  // whose changes of M are dropped there, a non-const view that leaves
  // reported (rounds 348, 349, RULES section 2).
  const CWhere Where = whereIn(Body, Use);
  const bool Constructing = Where.Makes && Where.Makes == madeClassOf(Field) &&
                            (OnThis || objectOfUse(Use, Body).isThis());
  CFixedUses Uses(Body, Constructing);
  if (const Stmt *Change = Uses.object(Use, 0))
    report(EVerifyFinding::Fixed, Change, Field);
}

void CVerifier::constCastUse(const MemberExpr *Member, const FieldDecl *Field) {
  // A member that is const itself, which the credit treats as never
  // changing: changed only where its const is cast away, what the cast
  // gives followed as a non-const view of it (decided after the audit of
  // the differential, as before this work), not into a call it is given
  // to, nor what a pointer it is points to.
  const ExplicitCastExpr *Cast = castAway(Member, Body);
  if (!Cast)
    return;
  const CWhere Where = whereIn(Body, Member);
  const bool Constructing = Where.Makes && Where.Makes == madeClassOf(Field) &&
                            objectOfUse(Member, Body).isThis();
  CFixedUses Uses(Body, Constructing);
  Uses.CastAway = true;
  const QualType To = Cast->getTypeAsWritten();
  const Stmt *Change = nullptr;
  if (To->isPointerType())
    Change = Uses.pointer(Cast, 0);
  else if (!To.getNonReferenceType()->isPointerType())
    Change = Uses.object(Cast, 0);
  if (Change)
    report(EVerifyFinding::ConstCast, Change, Field);
}

void CVerifier::holder(const CHolderOperation &Operation) {
  // Not in what a constant condition never runs (report), nor in a
  // defaulted function, whose operations are the operation that calls it.
  if (const FunctionDecl *Function = Body.functionOf(Operation.At);
      Function && Function->isDefaulted())
    return;
  const CWhere Where = whereIn(Body, Operation.At);
  for (const auto &[Object, Kinds] : Operation.Changed) {
    if (!Object || Object->isInstantiationDependent())
      continue;
    QualType Type = Object->getType().getNonReferenceType();
    const bool Pointer = Type->isPointerType();
    if (Pointer)
      Type = Type->getPointeeType();
    const CXXRecordDecl *Class =
        Type->getBaseElementTypeUnsafe()->getAsCXXRecordDecl();
    // Of what isn't the function's own: a local, a by-value parameter, a
    // temporary, and their parts.
    if (!Class || (!Pointer && functionsOwn(Object)))
      continue;
    const bool OnThis = Pointer ? pointerPath(Object, Body).isThis()
                                : objectPath(Object, Body).isThis();
    llvm::SmallVector<const FieldDecl *, 4> Fields;
    for (const EMemberwise Kind : Kinds) {
      // At the top the operation the call runs; of a swap or an exchange
      // the one it selects on the class, when that is defaulted.
      if (Operation.Helper) {
        const CSelected Selected = selectedOperation(Class, Kind);
        if (!defaultedSelection(Selected) ||
            (Selected.Copy && !isTargetKind(Kind)))
          continue;
        memberwiseChanged(Class, memberKind(Kind, Selected), Context, Fields);
        continue;
      }
      memberwiseChanged(Class, Kind, Context, Fields);
    }
    llvm::SmallPtrSet<const FieldDecl *, 4> Seen;
    for (const FieldDecl *Field : Fields) {
      if (!Seen.insert(Field).second)
        continue;
      // Not in a constructor or the destructor of the member's class on
      // `this`, where it is made or ended.
      if (OnThis && Where.Makes && Where.Makes == madeClassOf(Field))
        continue;
      report(EVerifyFinding::FixedHolder, Operation.At, Field);
    }
  }
}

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

/// The object path what is put in \p Declared is asked to be an entry on,
/// where \p Use names it (B): of a member, the object it is named on; of a
/// parameter, `this` of its function.
static CPath destinationOf(const ValueDecl *Declared, const Expr *Use,
                           const CBody &Body) {
  const FieldDecl *Of = creditedEntriesOf(Declared);
  if (!Of)
    return {};
  if (const auto *Field = dyn_cast<FieldDecl>(Declared))
    return memberPath(objectOfUse(Use, Body),
                      dyn_cast<CXXRecordDecl>(Field->getParent()), Of);
  if (const auto *Parameter = dyn_cast<ParmVarDecl>(Declared))
    if (const auto *Method =
            dyn_cast_or_null<CXXMethodDecl>(Parameter->getDeclContext());
        Method && Method == Body.Root)
      return memberPath(thisPath(), Method->getParent(), Of);
  return {};
}

/// Whether the glvalue \p Value names a declaration annotated as \p Static
/// or with \p Of, whose value its annotation tells wherever it is read
/// (round 356): a variable, a parameter or a member, past parentheses and
/// no-op conversions.
static bool namesAnnotatedValue(const Expr *Value, bool Static,
                                const FieldDecl *Of) {
  Value = ignoreParenNoOp(Value);
  const ValueDecl *Named = nullptr;
  if (const auto *Ref = dyn_cast<DeclRefExpr>(Value))
    Named = Ref->getDecl();
  else if (const auto *Member = dyn_cast<MemberExpr>(Value))
    Named = Member->getMemberDecl();
  if (!Named)
    return false;
  return Static ? staticAnnotated(Named) : creditedEntriesOf(Named) == Of;
}

void CVerifier::given(const ValueDecl *Declared, const Expr *Value,
                      const CPath &Path) {
  if (!Value || Value->isInstantiationDependent() || Value->getType().isNull())
    return;
  const bool Static = staticAnnotated(Declared);
  const FieldDecl *Of = Static ? nullptr : creditedEntriesOf(Declared);
  if (!Static && !Of)
    return;
  const QualType Type = Declared->getType();
  // A bound actor call (`App(&C::f, ...)`, `f_Bind<&C::f>(...)`) holds
  // REFERENCES to its arguments and gives them to the target when it RUNS:
  // of one KEPT beyond its full expression (HeldByReference, rounds 356,
  // 357) only an lvalue naming an annotated declaration proves what it is
  // given, never a prvalue, whose temporary is gone when the call runs, nor
  // a tracked local's current value.
  if (HeldByReference &&
      !(Value->isGLValue() &&
        !isa<MaterializeTemporaryExpr>(ignoreParenNoOp(Value)) &&
        namesAnnotatedValue(Value, Static, Of))) {
    report(EVerifyFinding::Unproven, Value, Declared);
    return;
  }
  CProof Proof(Body, Static, Of, Path);
  bool Proven = false;
  if (!Static && entriesOfShape(Type, Of, Context) != EEntriesOfShape::Points)
    Proven = Proof.collection(Value, Type.getNonReferenceType());
  else if (Type->isReferenceType())
    Proven = Proof.designates(Value);
  else
    // A glvalue given by value is loaded where it is read; an array, a
    // string literal or a static one, decays there to a pointer to what it
    // designates.
    Proven = !Value->isGLValue()               ? Proof.value(Value)
             : Value->getType()->isArrayType() ? Proof.designates(Value)
                                               : Proof.loaded(Value);
  if (!Proven)
    report(EVerifyFinding::Unproven, Value, Declared);
}

void CVerifier::givenToFunction(const FunctionDecl *Function,
                                const Expr *Value) {
  if (!Value || Value->isInstantiationDependent() || Value->getType().isNull())
    return;
  const bool Static = staticAnnotated(Function);
  const FieldDecl *Of = Static ? nullptr : creditedEntriesOf(Function);
  if (!Static && !Of)
    return;
  CPath Path;
  if (const auto *Method = dyn_cast<CXXMethodDecl>(Function); Method && Of)
    Path = memberPath(thisPath(), Method->getParent(), Of);
  CProof Proof(Body, Static, Of, Path);
  // Of a coroutine, what its future gives; what a `co_return` names, moved
  // into the promise, is what it holds (an implicit move, a glvalue).
  const bool Proven =
      declaredResultType(Function)->isReferenceType() ? Proof.designates(Value)
      : Value->isGLValue() ? Proof.loaded(ignoreParenNoOp(Value))
                           : Proof.value(Value);
  if (!Proven)
    report(EVerifyFinding::Unproven, Value, Function);
}

/// The parameter \p Argument of \p Call is given: of an actor call, the
/// parameter of the member function it runs, which the call copies it into.
static const ParmVarDecl *boundParameter(const CallExpr *Call,
                                         const Expr *Argument) {
  llvm::SmallVector<const Expr *, 4> Arguments;
  if (const FunctionDecl *Target = bindActorCallArguments(Call, Arguments)) {
    for (unsigned i = 0; i < Arguments.size(); ++i)
      if (Arguments[i] == Argument)
        return Target->getParamDecl(i);
    return nullptr;
  }
  const FunctionDecl *Callee = Call->getDirectCallee();
  return Callee ? parameterOfArgument(Call, Callee, Argument) : nullptr;
}

/// Whether \p Parameter takes what it is given as a copy or a reference to
/// const.
static bool takesConst(const ParmVarDecl *Parameter) {
  const QualType Type = Parameter ? Parameter->getType() : QualType();
  return !Type.isNull() &&
         (!Type->isReferenceType() ||
          Type.getNonReferenceType().isConstQualified());
}

/// A use of an annotated pointer slot (B): loaded, assigned what is proven,
/// or made const; for a static one, stepped; anything else that gives a
/// non-const view of it is reported.
/// Whether \p Return, a `co_return`, gives what it names as a reference
/// that isn't const, of a future that gives one (declaredResultType): judged
/// as `return` of it in a function returning that reference; else the
/// promise takes it by value, a read (round 331).
static bool coreturnGivesSlot(const CBody &Body, const CoreturnStmt *Return) {
  const FunctionDecl *Function = Body.functionOf(Return);
  if (!Function)
    return false;
  const QualType Given = declaredResultType(Function);
  return !Given.isNull() && Given->isReferenceType() &&
         !Given.getNonReferenceType().isConstQualified();
}

/// The ONE classification of how a use \p E of an annotated declaration,
/// a slot or a collection, forms a view of it (round 354), shared by the
/// slot rule (slotUse) and the collection rule (collectionUse); whether \p
/// Parent is such a place, reporting a non-const view where it is formed.
/// Bound to a local reference, also an INIT CAPTURE by reference (a local
/// reference declared with its initializer, `[&r = M]`, round 339), only to
/// const; captured by reference into a lambda that leaves never; by copy,
/// also an init capture by copy (a new local holding a copy), reads; given
/// to a parameter or a constructor, only by value or to const; returned,
/// also by `co_return`, only as const or by value; its address only to
/// const; cast only to `void` or to const; `sizeof`, `noexcept` read.
bool CVerifier::formsView(const Expr *E, const CNode &Parent,
                          const ValueDecl *Declared) {
  auto NonConstReference = [](QualType Type) {
    return Type->isReferenceType() &&
           !Type.getNonReferenceType().isConstQualified();
  };
  if (const auto *Variable = Parent.get<VarDecl>()) {
    if (!(Variable->getType()->isReferenceType() &&
          Variable->getType().getNonReferenceType().isConstQualified()))
      report(EVerifyFinding::Unfollowed, E, Declared);
    return true;
  }
  const Stmt *P = Parent.get<Stmt>();
  if (!P)
    return false;
  if (const auto *Lambda = dyn_cast<LambdaExpr>(P)) {
    const LambdaCapture *Capture = Body.captureOf(E);
    if (Capture && Capture->getCaptureKind() == LCK_ByRef &&
        !Body.calledInPlace(Lambda)) {
      report(EVerifyFinding::Unfollowed, Lambda, Declared);
      return true;
    }
    const auto *Variable = Capture && Capture->capturesVariable()
                               ? dyn_cast<VarDecl>(Capture->getCapturedVar())
                               : nullptr;
    if (Variable && Variable->isInitCapture() &&
        NonConstReference(Variable->getType()))
      report(EVerifyFinding::Unfollowed, Lambda, Declared);
    return true;
  }
  if (const auto *Call = dyn_cast<CallExpr>(P)) {
    if (!takesConst(boundParameter(Call, E)))
      report(EVerifyFinding::Unfollowed, Call, Declared);
    return true;
  }
  if (const auto *Construct = dyn_cast<CXXConstructExpr>(P)) {
    // Copied: the copy is the function's, not annotated.
    bool Const = false;
    for (unsigned i = 0; i < Construct->getNumArgs(); ++i)
      if (Construct->getArg(i) == E && Construct->getConstructor() &&
          i < Construct->getConstructor()->getNumParams()) {
        const QualType Type =
            Construct->getConstructor()->getParamDecl(i)->getType();
        Const = Type->isReferenceType() &&
                Type.getNonReferenceType().isConstQualified();
      }
    if (!Const)
      report(EVerifyFinding::Unfollowed, Construct, Declared);
    return true;
  }
  if (const auto *Unary = dyn_cast<UnaryOperator>(P);
      Unary && Unary->getOpcode() == UO_AddrOf) {
    const Stmt *Above = aboveIn(Body, Unary);
    const auto *Cast = dyn_cast_or_null<ImplicitCastExpr>(Above);
    if (!(Cast && Cast->getCastKind() == CK_NoOp &&
          pointeeConst(Cast->getType())))
      report(EVerifyFinding::Unfollowed, Unary, Declared);
    return true;
  }
  if (const auto *Return = dyn_cast<ReturnStmt>(P)) {
    const FunctionDecl *Function = Body.functionOf(Return);
    if (Function && NonConstReference(Function->getReturnType()))
      report(EVerifyFinding::Unfollowed, Return, Declared);
    return true;
  }
  // A `co_return` of it reads it when the promise takes it by value, a copy
  // (of a coroutine declared DMibStaticStorage on its result verified like a
  // return; round 328); of a future that gives a reference that isn't
  // const, as `return` of it (coreturnGivesSlot, round 331).
  if (const auto *Return = dyn_cast<CoreturnStmt>(P)) {
    if (coreturnGivesSlot(Body, Return))
      report(EVerifyFinding::Unfollowed, Return, Declared);
    return true;
  }
  if (const auto *Cast = dyn_cast<ExplicitCastExpr>(P)) {
    if (!(Cast->getTypeAsWritten()->isVoidType() ||
          (Cast->getTypeAsWritten()->isReferenceType() &&
           Cast->getTypeAsWritten().getNonReferenceType().isConstQualified())))
      report(EVerifyFinding::Unfollowed, Cast, Declared);
    return true;
  }
  return isa<UnaryExprOrTypeTraitExpr, CXXNoexceptExpr>(P);
}

void CVerifier::slotUse(const Expr *E, const ValueDecl *Declared,
                        const CPath &Path, int Depth) {
  if (Depth > 32 && depthCutOff())
    return report(EVerifyFinding::Unfollowed, E, Declared);
  const bool Static = staticAnnotated(Declared);
  const CNode Parent = Body.parentOf(E);
  // Bound to a local reference: the one classification (formsView).
  if (Parent.get<VarDecl>()) {
    formsView(E, Parent, Declared);
    return;
  }
  const Stmt *P = Parent.get<Stmt>();
  if (!P)
    return report(EVerifyFinding::Unfollowed, E, Declared);
  if (const auto *Up = dyn_cast<Expr>(P); Up && Up->isInstantiationDependent())
    return;
  if (Body.unevaluated(E) || discards(P, E))
    return;
  if (isa<ParenExpr, ExprWithCleanups, ConstantExpr>(P))
    return slotUse(cast<Expr>(P), Declared, Path, Depth + 1);
  // Either arm of a glvalue conditional, judged by what uses the
  // conditional, as the collection rule does (round 357): read, a load of
  // each arm; its object path is then none; written through, never
  // followed.
  if (const auto *Conditional = dyn_cast<AbstractConditionalOperator>(P);
      Conditional && Conditional->isGLValue() && Conditional->getCond() != E) {
    const Stmt *Above = aboveIn(Body, Conditional);
    while (isa_and_nonnull<ParenExpr>(Above))
      Above = aboveIn(Body, Above);
    if (const auto *Assign = dyn_cast_or_null<BinaryOperator>(Above);
        Assign && Assign->isAssignmentOp() &&
        Assign->getLHS()->IgnoreParens() == Conditional)
      return report(EVerifyFinding::Unfollowed, Conditional, Declared);
    return slotUse(Conditional, Declared, CPath(), Depth + 1);
  }
  if (const auto *Cast = dyn_cast<ImplicitCastExpr>(P)) {
    if (Cast->getCastKind() == CK_LValueToRValue)
      return;
    if (Cast->getCastKind() == CK_NoOp) {
      if (Cast->getType().isConstQualified())
        return;
      return slotUse(Cast, Declared, Path, Depth + 1);
    }
    return report(EVerifyFinding::Unfollowed, Cast, Declared);
  }
  if (const auto *Binary = dyn_cast<BinaryOperator>(P)) {
    if (Binary->getOpcode() == BO_Comma)
      return Binary->getLHS() == E
                 ? void()
                 : slotUse(Binary, Declared, Path, Depth + 1);
    if (Binary->getOpcode() == BO_Assign && Binary->getLHS() == E) {
      if (ElementSlot) {
        CProof Proof(Body, false, creditedEntriesOf(Declared), Path);
        if (!Proof.value(Binary->getRHS()))
          report(EVerifyFinding::Unproven, Binary->getRHS(), Declared);
      } else
        given(Declared, Binary->getRHS(), Path);
      return slotUse(Binary, Declared, Path, Depth + 1);
    }
    if (Static && (Binary->getOpcode() == BO_AddAssign ||
                   Binary->getOpcode() == BO_SubAssign) &&
        Binary->getLHS() == E)
      return slotUse(Binary, Declared, Path, Depth + 1);
    return report(EVerifyFinding::Unfollowed, Binary, Declared);
  }
  if (const auto *Unary = dyn_cast<UnaryOperator>(P)) {
    if (Static && Unary->isIncrementDecrementOp())
      return Unary->isPrefix() ? slotUse(Unary, Declared, Path, Depth + 1)
                               : void();
    if (Unary->getOpcode() != UO_AddrOf)
      return report(EVerifyFinding::Unfollowed, Unary, Declared);
  }
  if (const auto *Call = dyn_cast<CallExpr>(P);
      Call && isRecognisedMoveOrForward(Call))
    return slotUse(Call, Declared, Path, Depth + 1);
  // How a view of it is formed: the one classification (formsView).
  if (formsView(E, Parent, Declared))
    return;
  report(EVerifyFinding::Unfollowed, P, Declared);
}

/// What a non-const member function of an annotated collection gives back
/// as a reference to a slot: a slot is a slot (round 332), judged by the
/// routine of an annotated pointer named directly (slotUse), what is
/// assigned to it as an entry.
void CVerifier::slotResult(const Expr *Call, const ValueDecl *Declared,
                           const CPath &Path) {
  const bool Outer = ElementSlot;
  ElementSlot = true;
  slotUse(Call, Declared, Path, 0);
  ElementSlot = Outer;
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

/// A non-const member function of an annotated collection (B): an insert,
/// given what is proven for each pointer or reference to an element, never an
/// element by value; a removal of RemovingMethods; or one with a const twin;
/// giving back nothing, a number, a pointer or a reference to an element, or
/// a reference to a slot.
void CVerifier::collectionCall(const CallExpr *Call, const ValueDecl *Declared,
                               const CPath &Path) {
  const auto *Method = cast<CXXMethodDecl>(Call->getDirectCallee());
  const FieldDecl *Of = creditedEntriesOf(Declared);
  if (Method->isStatic() || Method->isConst() || !Of)
    return;
  const QualType Collection = Declared->getType().getNonReferenceType();
  // A result that is a non-const reference or pointer to the collection's
  // own type gives the collection back, `operator=`, compound assignment, a
  // fluent member function: judged as a use of it there (round 338).
  auto GivesBack = [&]() -> bool {
    const QualType Result = Method->getReturnType();
    const QualType To = Result->isReferenceType() ? Result.getNonReferenceType()
                        : Result->isPointerType() ? Result->getPointeeType()
                                                  : QualType();
    if (To.isNull() || To.isConstQualified())
      return false;
    const CXXRecordDecl *Own = Collection->getAsCXXRecordDecl();
    const CXXRecordDecl *Given = To->getAsCXXRecordDecl();
    return Own && Given && Own->getCanonicalDecl() == Given->getCanonicalDecl();
  };
  auto Back = [&]() {
    if (Method->getReturnType()->isReferenceType())
      return collectionUse(Call, Declared, Path, 1);
    // A pointer to it: called on, or converted to one to const.
    const Stmt *Above = aboveIn(Body, Call);
    while (isa_and_nonnull<ParenExpr>(Above))
      Above = aboveIn(Body, Above);
    if (!Above || Body.unevaluated(Call) || discards(Above, Call))
      return;
    if (isa<MemberExpr>(Above))
      return collectionUse(Call, Declared, Path, 1);
    if (const auto *Cast = dyn_cast<ImplicitCastExpr>(Above);
        Cast && Cast->getCastKind() == CK_NoOp && pointeeConst(Cast->getType()))
      return;
    report(EVerifyFinding::Unfollowed, Call, Declared);
  };
  // Replaced as a whole.
  if (Method->getOverloadedOperator() == OO_Equal ||
      Method->isCopyAssignmentOperator() || Method->isMoveAssignmentOperator()) {
    if (Call->getNumArgs() >= 1)
      given(Declared, Call->getArg(Call->getNumArgs() - 1), Path);
    if (GivesBack())
      Back();
    return;
  }
  auto ElementOf = [&](QualType Type) {
    return isElementTypeOf(Type, Of->getType(), Context);
  };
  const Expr *Object = nullptr;
  llvm::SmallVector<const Expr *, 4> Arguments;
  bindCallArguments(Call, Method, Object, Arguments);
  const ParmVarDecl *Receiver = receiverOf(Call, Method).Parameter;
  bool Inserts = false;
  for (unsigned i = 0; i < Arguments.size(); ++i) {
    const ParmVarDecl *Parameter = Method->getParamDecl(i);
    const Expr *Argument = Arguments[i];
    if (!Argument || Parameter == Receiver)
      continue;
    CProof Proof(Body, false, Of, Path);
    const CProof::CArgument Judged =
        Proof.argument(Parameter->getType(), Argument, Collection);
    if (Judged.ByValue) {
      report(EVerifyFinding::Unfollowed, Argument, Declared);
      Inserts = true;
      continue;
    }
    if (!Judged.Proven)
      report(EVerifyFinding::Unproven, Argument, Declared);
    Inserts = Inserts || (Judged.Asked && Judged.Inserts);
  }
  // The arguments past the parameters of a C-variadic one, each judged by
  // its own type (round 328).
  for (unsigned i = argumentShift(Call, Method) + Arguments.size();
       i < Call->getNumArgs(); ++i) {
    const Expr *Argument = Call->getArg(i);
    CProof Proof(Body, false, Of, Path);
    const CProof::CArgument Judged =
        Proof.argument(Argument->getType(), Argument, Collection);
    if (Judged.ByValue || !Judged.Proven)
      report(Judged.ByValue ? EVerifyFinding::Unfollowed
                            : EVerifyFinding::Unproven,
             Argument, Declared);
    Inserts = Inserts || (Judged.Asked && Judged.Inserts);
  }
  // Only an insert, given an entry; a removal (RemovingMethods); or an
  // accessor, with a const twin. Any other could make entries of its own.
  if (!Inserts &&
      !(Method->getIdentifier() &&
        matchesNamePattern(identifierTextOf(Method),
                           vocabulary().RemovingMethods.names())) &&
      !constTwinOf(Method, Context, receiverOf(Call, Method).Object))
    return report(EVerifyFinding::Unfollowed, Call, Declared);
  const QualType Result = Method->getReturnType();
  const QualType Referent = Result.getNonReferenceType();
  if (Result->isVoidType() || Result->isArithmeticType() ||
      Result->isEnumeralType())
    return;
  if ((Result->isPointerType() && ElementOf(Result->getPointeeType())) ||
      (Result->isReferenceType() && ElementOf(Referent)))
    return;
  if (Result->isReferenceType() && Referent->isPointerType() &&
      ElementOf(Referent->getPointeeType()))
    return slotResult(Call, Declared, Path);
  if (GivesBack())
    return Back();
  // The begin and end of a range-for whose loop variable is by value.
  if (Result->isRecordType())
    for (const Stmt *At = aboveIn(Body, Call); At; At = aboveIn(Body, At)) {
      if (isa<Expr>(At))
        continue;
      if (const auto *Statement = dyn_cast<DeclStmt>(At))
        if (const CXXForRangeStmt *Range =
                dyn_cast_or_null<CXXForRangeStmt>(aboveIn(Body, Statement));
            Range &&
            (Range->getBeginStmt() == Statement ||
             Range->getEndStmt() == Statement) &&
            storedByValue(Range->getLoopVariable(), Of, Context))
          return;
      break;
    }
  report(EVerifyFinding::Unfollowed, Call, Declared);
}

/// A use of an annotated collection (B): a const member function reads; a
/// non-const one is told by collectionCall; given or bound only as const; a
/// range-for over it only with its loop variable by value.
void CVerifier::collectionUse(const Expr *E, const ValueDecl *Declared,
                              const CPath &Path, int Depth) {
  if (Depth > 32 && depthCutOff())
    return report(EVerifyFinding::Unfollowed, E, Declared);
  const CNode Parent = Body.parentOf(E);
  if (const auto *Variable = Parent.get<VarDecl>()) {
    if (const CXXForRangeStmt *Range = Body.rangeForOf(Variable);
        Range && Range->getRangeStmt() == Body.declaredIn(Variable)) {
      if (E->getType().isConstQualified() ||
          storedByValue(Range->getLoopVariable(), creditedEntriesOf(Declared),
                        Context))
        return;
      return report(EVerifyFinding::Unfollowed, E, Declared);
    }
    formsView(E, Parent, Declared);
    return;
  }
  const Stmt *P = Parent.get<Stmt>();
  if (!P)
    return report(EVerifyFinding::Unfollowed, E, Declared);
  if (const auto *Up = dyn_cast<Expr>(P); Up && Up->isInstantiationDependent())
    return;
  if (Body.unevaluated(E) || discards(P, E))
    return;
  if (isa<ParenExpr, ExprWithCleanups, ConstantExpr>(P))
    return collectionUse(cast<Expr>(P), Declared, Path, Depth + 1);
  // Either arm of a conditional, which designates it; its object path is
  // then none.
  if (const auto *Conditional = dyn_cast<AbstractConditionalOperator>(P);
      Conditional && Conditional->isGLValue() && Conditional->getCond() != E)
    return collectionUse(Conditional, Declared, CPath(), Depth + 1);
  if (const auto *Cast = dyn_cast<ImplicitCastExpr>(P)) {
    if (Cast->getCastKind() == CK_NoOp ||
        Cast->getCastKind() == CK_DerivedToBase ||
        Cast->getCastKind() == CK_UncheckedDerivedToBase) {
      if (Cast->getType().isConstQualified())
        return;
      return collectionUse(Cast, Declared, Path, Depth + 1);
    }
    if (Cast->getCastKind() == CK_LValueToRValue)
      return;
    return report(EVerifyFinding::Unfollowed, Cast, Declared);
  }
  if (const auto *Member = dyn_cast<MemberExpr>(P)) {
    const auto *Method = dyn_cast<CXXMethodDecl>(Member->getMemberDecl());
    const Stmt *Above = Member;
    while (isa_and_nonnull<ParenExpr>(aboveIn(Body, Above)))
      Above = aboveIn(Body, Above);
    const auto *Call = dyn_cast_or_null<CXXMemberCallExpr>(aboveIn(Body, Above));
    if (Method && Call && Call->getCallee() == Above)
      return collectionCall(Call, Declared, Path);
    return report(EVerifyFinding::Unfollowed, Member, Declared);
  }
  if (const auto *Call = dyn_cast<CallExpr>(P)) {
    const auto *Method =
        dyn_cast_or_null<CXXMethodDecl>(Call->getDirectCallee());
    if (Method && receiverOf(Call, Method).Object == E)
      return collectionCall(Call, Declared, Path);
    if (isRecognisedMoveOrForward(Call))
      return collectionUse(Call, Declared, Path, Depth + 1);
  }
  if (const auto *Unary = dyn_cast<UnaryOperator>(P);
      Unary && Unary->getOpcode() != UO_AddrOf)
    return report(EVerifyFinding::Unfollowed, Unary, Declared);
  // How a view of it is formed: the one classification (formsView).
  if (formsView(E, Parent, Declared))
    return;
  report(EVerifyFinding::Unfollowed, P, Declared);
}

void CVerifier::annotatedUse(const Expr *Use, const ValueDecl *Declared) {
  if (Declared->getType()->isReferenceType() &&
      !(creditedEntriesOf(Declared) &&
        entriesOfShape(Declared->getType(), creditedEntriesOf(Declared),
                       Context) != EEntriesOfShape::Points))
    return;
  // The copy a lambda made of it, not it: what the name stands for first
  // (standsFor, round 330), and any copy a lambda holds.
  if (const auto *Ref = dyn_cast<DeclRefExpr>(Use);
      Ref && standsFor(Ref, Context) != Ref->getDecl())
    return;
  if (const auto *Ref = dyn_cast<DeclRefExpr>(Use);
      Ref && Ref->refersToEnclosingVariableOrCapture())
    for (const Expr *Closure : Body.closuresAround(Ref)) {
      if (const auto *Block = dyn_cast<BlockExpr>(Closure)) {
        const auto *Variable = dyn_cast<VarDecl>(Declared);
        if (Variable && Block->getBlockDecl()->capturesVariable(Variable) &&
            !Variable->hasAttr<BlocksAttr>())
          return;
        continue;
      }
      for (const LambdaCapture &Capture : cast<LambdaExpr>(Closure)->captures())
        if (Capture.capturesVariable() && Capture.getCapturedVar() == Declared)
          if (Capture.getCaptureKind() == LCK_ByCopy)
            return;
    }
  const CPath Path = destinationOf(Declared, Use, Body);
  const FieldDecl *Of = creditedEntriesOf(Declared);
  if (staticAnnotated(Declared)) {
    if (Declared->getType()->isPointerType())
      slotUse(Use, Declared, Path);
    return;
  }
  if (!Of)
    return;
  if (entriesOfShape(Declared->getType(), Of, Context) ==
      EEntriesOfShape::Points) {
    if (Declared->getType()->isPointerType())
      slotUse(Use, Declared, Path);
    return;
  }
  collectionUse(Use, Declared, Path);
}

/// The arguments a call gives annotated parameters (B): of an entries one,
/// an entry on the path of the object the member function is called on; of
/// a static one, what is static.
bool verifiedParameterAnnotation(const ParmVarDecl *Parameter) {
  // The ONE list (round 355): DMibStaticStorage, DMibActorEntriesOf.
  return Parameter &&
         (staticAnnotated(Parameter) || creditedEntriesOf(Parameter));
}

const char *verifiedParameterAnnotationName(const ParmVarDecl *Parameter) {
  if (Parameter && creditedEntriesOf(Parameter))
    return "DMibActorEntriesOf";
  if (Parameter && staticAnnotated(Parameter))
    return "DMibStaticStorage";
  return nullptr;
}

void CVerifier::calls(const Expr *Call) {
  const FunctionDecl *Callee = nullptr;
  llvm::SmallVector<const Expr *, 4> Bound;
  CPath Object;
  bool Actor = false;
  if (const auto *Function = dyn_cast<CallExpr>(Call)) {
    if (const FunctionDecl *Target =
            bindActorCallArguments(Function, Bound)) {
      Callee = Target;
      Actor = true;
    } else if ((Callee = Function->getDirectCallee())) {
      const Expr *Receiver = nullptr;
      bindCallArguments(Function, Callee, Receiver, Bound);
      const auto *Member =
          dyn_cast<MemberExpr>(Function->getCallee()->IgnoreParens());
      if (Receiver)
        Object = receiverPath(Receiver, Member && Member->isArrow(), Body);
    }
  } else if (const auto *Construct = dyn_cast<CXXConstructExpr>(Call)) {
    Callee = Construct->getConstructor();
    // Through `using Base::Base`, the base's constructor (round 326).
    if (const auto *Inheriting = dyn_cast_or_null<CXXConstructorDecl>(Callee);
        Inheriting && Inheriting->isInheritingConstructor())
      if (const CXXConstructorDecl *Inherited =
              Inheriting->getInheritedConstructor().getConstructor())
        Callee = Inherited;
    if (Callee)
      bindConstructArguments(Construct, Bound);
    // Of a promise made from a coroutine's parameters, the parameter each of
    // its copies is made from, which the language names (round 352).
    for (const Expr *&Argument : Bound)
      if (const auto *Copy = dyn_cast_or_null<DeclRefExpr>(
              Argument ? Argument->IgnoreParenImpCasts() : nullptr))
        if (const auto *Variable = dyn_cast<VarDecl>(Copy->getDecl());
            Variable && Variable->isImplicit() && Variable->getInit())
          if (const auto *Original = dyn_cast<DeclRefExpr>(
                  Variable->getInit()->IgnoreImplicit()->IgnoreParenImpCasts());
              Original && isa<ParmVarDecl>(Original->getDecl()) &&
              verifiedParameterAnnotation(
                  cast<ParmVarDecl>(Original->getDecl())))
            // Proven by the parameter's own annotation; any other is
            // reported where the copy is, the coroutine's parameter.
            Argument = Original;
  } else if (const auto *New = dyn_cast<CXXNewExpr>(Call)) {
    // The placement arguments the language gives `operator new`, after the
    // size and, of an over-aligned type, the alignment (round 352).
    Callee = New->getOperatorNew();
    if (Callee) {
      Bound.assign(1 + (New->passAlignment() ? 1 : 0), nullptr);
      for (const Expr *Argument : New->placement_arguments())
        Bound.push_back(Argument);
    }
  }
  if (!Callee)
    return;
  // A bound actor call holds its arguments by reference, but f_BindByValue,
  // which copies them at the bind (TCBoundActorCall's t_bByValue, round
  // 356): kept beyond its full expression, judged as read when it runs.
  const llvm::SaveAndRestore<bool> Held(
      HeldByReference, Actor &&
                           !actorCallCopiesArguments(cast<CallExpr>(Call)) &&
                           boundCallKept(cast<CallExpr>(Call), Context));
  for (unsigned i = 0; i < Bound.size() && i < Callee->getNumParams(); ++i) {
    const ParmVarDecl *Parameter = Callee->getParamDecl(i);
    if (!Bound[i] || !verifiedParameterAnnotation(Parameter))
      continue;
    CPath Path;
    if (const FieldDecl *Of = creditedEntriesOf(Parameter); Of && !Actor)
      if (const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
          Method && !isa<CXXConstructorDecl>(Method))
        Path = memberPath(Object, Method->getParent(), Of);
    given(Parameter, Bound[i], Path);
  }
}

/// Aggregate initialization of what has annotated members (B): of a new
/// object, on no path.
void CVerifier::aggregate(const Expr *List) {
  const auto *Record = List->getType()->getAsCXXRecordDecl();
  if (!Record || !Record->hasDefinition())
    return;
  Record = Record->getDefinition();
  llvm::ArrayRef<Expr *> Inits;
  const FieldDecl *UnionField = nullptr;
  if (const auto *Braces = dyn_cast<InitListExpr>(List)) {
    if (!Braces->isSemanticForm())
      return;
    Inits = llvm::ArrayRef<Expr *>(
        const_cast<InitListExpr *>(Braces)->getInits(), Braces->getNumInits());
    UnionField = Braces->getInitializedFieldInUnion();
  } else if (const auto *Parens = dyn_cast<CXXParenListInitExpr>(List)) {
    Inits = const_cast<CXXParenListInitExpr *>(Parens)->getInitExprs();
    UnionField = Parens->getInitializedFieldInUnion();
  }
  auto Check = [&](const FieldDecl *Field, const Expr *Init) {
    if (!Field || !Init || isa<CXXDefaultInitExpr>(Init))
      return;
    given(Field, Init, CPath());
  };
  if (Record->isUnion()) {
    if (!Inits.empty())
      Check(UnionField, Inits.front());
    return;
  }
  unsigned i = Record->getNumBases();
  for (const FieldDecl *Field : Record->fields()) {
    if (Field->isUnnamedBitField())
      continue;
    if (i >= Inits.size())
      break;
    Check(Field, Inits[i++]);
  }
}

void CVerifier::members() {
  // What a member is initialized with, also where no initializer is written
  // (round 334): an implicit construction of an annotated collection is
  // judged as the same constructor call written out; a default member
  // initializer is judged at the member.
  if (const auto *Constructor = dyn_cast<CXXConstructorDecl>(Body.Root))
    for (const CXXCtorInitializer *Initializer : Constructor->inits())
      if (const FieldDecl *Field = Initializer->getAnyMember();
          Field && Initializer->getInit() &&
          (Initializer->isWritten() ||
           (!isa<CXXDefaultInitExpr>(Initializer->getInit()) &&
            creditedEntriesOf(Field) &&
            entriesOfShape(Field->getType(), creditedEntriesOf(Field),
                           Context) != EEntriesOfShape::Points)))
        given(Field, Initializer->getInit(),
              creditedEntriesOf(Field)
                  ? memberPath(thisPath(),
                               dyn_cast<CXXRecordDecl>(Field->getParent()),
                               creditedEntriesOf(Field))
                  : CPath());
}

void CVerifier::run() {
  const bool bA = Lists.bA, bB = Lists.bB, bE = Lists.bE;
  // What a member, a function or a variable is initialized or given.
  if (bB)
    members();
  if (const auto *Field = dyn_cast<FieldDecl>(Body.Root); bB && Field)
    given(Field, Field->getInClassInitializer(),
          creditedEntriesOf(Field)
              ? memberPath(thisPath(),
                           dyn_cast<CXXRecordDecl>(Field->getParent()),
                           creditedEntriesOf(Field))
              : CPath());
  if (const auto *Variable = dyn_cast<VarDecl>(Body.Root); bB && Variable)
    given(Variable, Variable->getInit(), CPath());
  if (bB)
    for (const VarDecl *Variable : Body.Variables)
      if (Variable->getInit() && !isa<ParmVarDecl>(Variable))
        given(Variable, Variable->getInit(), CPath());
  for (const Stmt *S : Body.Order) {
    const auto *E = dyn_cast<Expr>(S);
    if (E && (E->isInstantiationDependent() || E->getType().isNull()))
      continue;
    if (const auto *Member = dyn_cast<MemberExpr>(S)) {
      if (const auto *Field = dyn_cast<FieldDecl>(Member->getMemberDecl());
          bA && Field && isFixedField(Field))
        fixedUse(Member, Field);
      if (const auto *Field = dyn_cast<FieldDecl>(Member->getMemberDecl());
          bA && Field && isConstField(Field))
        constCastUse(Member, Field);
      if (const auto *Declared = dyn_cast<ValueDecl>(Member->getMemberDecl());
          bB && Declared && isa<FieldDecl, VarDecl>(Declared) &&
          (staticAnnotated(Declared) || creditedEntriesOf(Declared)))
        annotatedUse(Member, Declared);
    } else if (const auto *Applied = dyn_cast<BinaryOperator>(S);
               bA && Applied && Applied->isPtrMemOp()) {
      // A pointer to M applied right away to `this` where it is made,
      // `this->*&CApp::m_Value`, which the declaration check lets through
      // there: a use of M (round 349).
      const auto *Address =
          dyn_cast<UnaryOperator>(Applied->getRHS()->IgnoreParenImpCasts());
      const auto *Named =
          Address && Address->getOpcode() == UO_AddrOf
              ? dyn_cast<DeclRefExpr>(Address->getSubExpr()->IgnoreParens())
              : nullptr;
      const auto *Field =
          Named ? dyn_cast<FieldDecl>(Named->getDecl()) : nullptr;
      const Expr *Object = Applied->getLHS()->IgnoreParenImpCasts();
      if (const auto *Deref = dyn_cast<UnaryOperator>(Object);
          Deref && Deref->getOpcode() == UO_Deref)
        Object = Deref->getSubExpr()->IgnoreParenImpCasts();
      if (Field && isFixedField(Field) && isa<CXXThisExpr>(Object) &&
          whereIn(Body, Applied).Makes == madeClassOf(Field))
        fixedUse(Applied, Field, /*OnThis=*/true);
    } else if (const auto *Ref = dyn_cast<DeclRefExpr>(S)) {
      if (const auto *Binding = dyn_cast<BindingDecl>(Ref->getDecl())) {
        const auto *Member = dyn_cast_or_null<MemberExpr>(
            Binding->getBinding() ? Binding->getBinding()->IgnoreImplicit()
                                  : nullptr);
        const auto *Field =
            Member ? dyn_cast<FieldDecl>(Member->getMemberDecl()) : nullptr;
        const auto *Decomposed =
            dyn_cast_or_null<VarDecl>(Binding->getDecomposedDecl());
        // Of DMibSetInConstructor, a binding of a copy is its own; of
        // DMibStaticStorage and DMibActorEntriesOf a binding by value is
        // verified like the member of any other object (round 327).
        if (Field && Decomposed) {
          if (bA && Decomposed->getType()->isReferenceType() &&
              isFixedField(Field))
            fixedUse(Ref, Field);
          if (bB && (staticAnnotated(Field) || creditedEntriesOf(Field)))
            annotatedUse(Ref, Field);
        }
      } else if (const auto *Variable = dyn_cast<VarDecl>(Ref->getDecl());
                 bB && Variable && (staticAnnotated(Variable) ||
                              creditedEntriesOf(Variable)))
        annotatedUse(Ref, Variable);
    }
    if (bB && isa<CallExpr, CXXConstructExpr, CXXNewExpr>(S))
      calls(cast<Expr>(S));
    if (bA)
      if (std::optional<CHolderOperation> Operation = holderOperation(S))
        if (!Body.unevaluated(cast<Expr>(S)))
          holder(*Operation);
    // The calls the language makes of a resolved declaration without a
    // written call (round 352): a co_await operand given to the promise's
    // await_transform, a coroutine's parameters given to the promise's
    // constructor (co_yield and co_return are calls the walk reads).
    if (const auto *Await = dyn_cast<CoawaitExpr>(S); bB && Await)
      if (const CallExpr *Transform = awaitTransformCall(Await))
        calls(Transform);
    if (const auto *Coroutine = dyn_cast<CoroutineBodyStmt>(S); bB && Coroutine)
      if (const auto *Promise =
              dyn_cast_or_null<VarDecl>(Coroutine->getPromiseDecl()))
        if (const auto *Construct = dyn_cast_or_null<CXXConstructExpr>(
                Promise->getInit() ? Promise->getInit()->IgnoreImplicit()
                                   : nullptr))
          calls(Construct);
    if (const auto *Return = dyn_cast<ReturnStmt>(S); bB && Return)
      if (const FunctionDecl *Function = Body.functionOf(Return))
        givenToFunction(Function, Return->getRetValue());
    // Each co_return of a coroutine declared DMibStaticStorage on its
    // result, like a return: the one result annotation a coroutine takes
    // (round 326).
    if (const auto *Return = dyn_cast<CoreturnStmt>(S); bB && Return)
      if (const FunctionDecl *Function = Body.functionOf(Return);
          Function && coroutineResult(Function))
        givenToFunction(Function, Return->getOperand());
    if (bB && isa<InitListExpr, CXXParenListInitExpr>(S))
      aggregate(cast<Expr>(S));
    // E: a return of a function declared DMibReturnsPart (never of a
    // coroutine, on which it is a misuse, round 326).
    if (bE && isa<ReturnStmt>(S))
      if (const FunctionDecl *Function = Body.functionOf(S);
          Function && returnsPart(Function)) {
        const Expr *Value = cast<ReturnStmt>(S)->getRetValue();
        if (Value && !Value->isInstantiationDependent() &&
            !CPartProof(Body, Function).returned(Value))
          report(EVerifyFinding::NotPart, Value, Function);
      }
  }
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

void verifyAnnotations(const Decl *Root, ASTContext &Context,
                       llvm::function_ref<void(const CVerifyFinding &)> Report,
                       CVerifyLists Lists) {
  if (!Lists.bA && !Lists.bB && !Lists.bE)
    return;
  // Of a constructor clang declares or one defaulted, which has no body to
  // verify, the members it makes (round 334); every constructor clang makes
  // is a root for what it initializes, also the INHERITING constructor of
  // `using Base::Base`, judged as the same constructor written out (round
  // 356).
  if (const auto *Constructor = dyn_cast_or_null<CXXConstructorDecl>(Root);
      Constructor &&
      (Constructor->isImplicit() || Constructor->isDefaulted()) &&
      (Constructor->isDefaultConstructor() ||
       Constructor->isInheritingConstructor()) &&
      Constructor->isThisDeclarationADefinition() &&
      !Constructor->isInvalidDecl() && !Constructor->isTemplated() &&
      !Context.getSourceManager().isInSystemHeader(
          Constructor->getParent()->getLocation())) {
    // What it initializes (B).
    if (!Lists.bB)
      return;
    const CAsIsParents AsIs(Context);
    CVerifier(bodyOf(Root, Context), Report, Lists).members();
    return;
  }
  if (!isVerifiedRoot(Root, Context))
    return;
  const CAsIsParents AsIs(Context);
  CVerifier(bodyOf(Root, Context), Report, Lists).run();
}

//===----------------------------------------------------------------------===//
// C. The body of a function declared DMibKeepsGivenFunction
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
  if (!llvm::any_of(Annotated->specific_attrs<AnnotateAttr>(),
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

/// Whether what is awaited at \p Await, whose operand is the call of the
/// callable, is of one of the types of FutureTypes.
static bool awaitsFuture(const Expr *Await, const CKeepsOptions &Options,
                         ASTContext &Context) {
  const auto *Suspend = dyn_cast<CoroutineSuspendExpr>(Await);
  const Expr *Operand = Suspend ? Suspend->getOperand() : nullptr;
  return Operand && !Operand->isInstantiationDependent() &&
         !Operand->getType().isNull() &&
         matchesTypeName(Operand->getType(), Options.FutureTypes, Context);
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

/// Whether \p Callee vouches for what is given to its parameter \p Index
/// (C1): declared `DMibKeepsGivenFunction` for that parameter
/// (keptFunctionParameters), or still listed by name in SafeCallees in the
/// position the credit side credits it in (namedCalleeCredits), `fg_CallSafe`
/// for its first parameter only.
static bool vouches(const Expr *Call, const FunctionDecl *Callee,
                    unsigned Index, const Expr *Given,
                    const CKeepsOptions &Options, bool Keeper) {
  if (!Callee)
    return false;
  // By name first, exactly as the credit side (judgedByName): the name of
  // what is called, of an operator the class of its object; a hard-coded or
  // still-listed one vouches only listed and in the position the credit
  // side credits a closure in for that name (namedCalleeCredits), whatever
  // it is declared with.
  const auto *Function = dyn_cast<CallExpr>(Call);
  StringRef Name;
  if (Function)
    Name = callTargetName(Function);
  else if (const auto *Constructor = dyn_cast<CXXConstructorDecl>(Callee);
           Constructor && Constructor->getParent()->getIdentifier())
    Name = Constructor->getParent()->getName();
  if (judgedByName(Name, Options.SharedSafeCallees))
    return llvm::is_contained(Options.SafeCallees, Name) &&
           (!Function || namedCalleeCredits(Function, Name, Given));
  return vouchesForOrigin(Callee, Index, Keeper, /*ClassForm=*/true);
}

/// Whether \p Call vouches for the callable \p Given to it, by declaration
/// only (VERIFY-GRAMMAR C1, round 326): (e) an actor call only when the
/// parameter of its target that receives it is declared
/// DMibKeepsGivenFunction, or the target is the listed f_DispatchWithReturn;
/// (b) an assignment only by an `operator =` declared so or of a class
/// declared so; (c, d) a name judged by its name, also of an operator the
/// class of its object, only listed and in the position the name rule
/// credits; (a, b, d) else the kept parameter of a callee declared so, also
/// an operator of a class declared so.
static bool vouchedCall(const CallExpr *Call, const Expr *Given,
                        const CKeepsOptions &Options, bool Keeper,
                        ASTContext &Context) {
  const FunctionDecl *Callee = Call->getDirectCallee();
  const StringRef Name = callTargetName(Call);
  // C1(e), of every actor-call form the binder models (`Actor(&C::f, ...)`,
  // `Actor.f_Call(&C::f, ...)`, `f_Bind<&C::f>`, `f_BindByValue<&C::f>`):
  // only the target's own declaration vouches, and (amended, round 357) only
  // when the bound call is a temporary of its full expression (awaited,
  // called, given on, discarded, or converted to a future, which runs it
  // there) or copies its arguments (f_BindByValue): a kept by-reference
  // bound call holds a reference to the keeper's own parameter and lets it
  // go. Also for the listed f_DispatchWithReturn.
  llvm::SmallVector<const Expr *, 4> Arguments;
  if (const FunctionDecl *Target = bindActorCallArguments(Call, Arguments)) {
    if (!actorCallCopiesArguments(Call) && boundCallKept(Call, Context))
      return false;
    const auto *Method = dyn_cast<CXXMethodDecl>(Target);
    if (Method && Method->getIdentifier() &&
        identifierTextOf(Method) == "f_DispatchWithReturn" &&
        Method->getParent()->getIdentifier() &&
        identifierTextOf(Method->getParent()) == "CActor")
      // Only the function it runs, its first argument; the others it
      // forwards (round 327).
      return llvm::is_contained(Options.SafeCallees, "f_DispatchWithReturn") &&
             !Arguments.empty() && Arguments[0] == Given;
    for (unsigned i = 0; i < Arguments.size(); ++i)
      if (Arguments[i] == Given)
        return vouchesForOrigin(Target, i, Keeper, /*ClassForm=*/false);
    return false;
  }
  // An actor call the binder can't bind (a target not written `&C::f`, not
  // a member of an actor class, or that can't be told) vouches for NOTHING
  // (round 358): the name rule of TCActor and its forms (C1(c)) never
  // applies to an actor call, as the credit gives "can't tell" there. Only
  // to ACTOR CALLS (round 360): the call operator and the binder forms of
  // the handle; another operator or member function of its class is judged
  // by C1(d) as before.
  if (Name == "TCActor" || Name == "TCWeakActor" ||
      Name == "TCDistributedActor") {
    const StringRef Called = Callee && Callee->getIdentifier()
                                 ? identifierTextOf(Callee)
                                 : StringRef();
    if (!Callee || Callee->getOverloadedOperator() == OO_Call ||
        Called == "f_Bind" || Called == "f_BindByValue" || Called == "f_Call")
      return false;
  }
  if (!Callee)
    return false;
  // An assignment: only declared so, or of a class declared so.
  // Declared so itself, or of a class whose annotation covers it, by the
  // credit side's own test (keepsGivenFunctionByClass, round 328).
  if (Callee->getOverloadedOperator() == OO_Equal) {
    const ParmVarDecl *Bound = parameterOfArgument(Call, Callee, Given);
    // By the one test (vouchesForOrigin): never what started from a keeper
    // by the class form, a copy assignment of one (rounds 335, 351, 353).
    return Bound && vouchesForOrigin(Callee, Bound->getFunctionScopeIndex(),
                                     Keeper, /*ClassForm=*/true);
  }
  const ParmVarDecl *Bound = parameterOfArgument(Call, Callee, Given);
  // Never the object operand, which neither a declaration nor a name
  // vouches for, whatever class is listed (round 340).
  if (Bound && objectOperand(Callee, Bound))
    return false;
  return Bound && vouches(Call, Callee, Bound->getFunctionScopeIndex(), Given,
                          Options, Keeper);
}

/// Where a use \p Ref of the callable parameter of \p Function is let go
/// (C): anything but giving it, as it is, moved or forwarded, to a parameter
/// of what vouches for it, or calling it in a coroutine that takes it by
/// value and awaiting a future of the call in the same expression. What is
/// dependent, in the body of a generic lambda as written, isn't judged.
static const Stmt *letGo(const DeclRefExpr *Ref, const ParmVarDecl *Parameter,
                         const FunctionDecl *Function, const CBody &Body,
                         const CKeepsOptions &Options, ASTContext &Context) {
  if (Body.unevaluated(Ref))
    return nullptr;
  // In a lambda that leaves, told where it is captured; a block has no
  // capture written, it leaves with it (round 337).
  if (const Expr *Capture = Body.leavingCapture(Ref))
    return isa<BlockExpr>(Capture) ? Ref : nullptr;
  // Whether what is let go is a keeper, decided once, at the origin
  // (keeperOrigin, round 353).
  const bool Keeper = keeperOrigin(Parameter);
  const Expr *Given = Ref;
  for (int Step = 0; Step < 16; ++Step) {
    const Stmt *Up = aboveIn(Body, Given);
    if (isa_and_nonnull<ParenExpr, ImplicitCastExpr, MaterializeTemporaryExpr,
                        CXXBindTemporaryExpr>(Up)) {
      Given = cast<Expr>(Up);
      continue;
    }
    if (const auto *Call = dyn_cast_or_null<CallExpr>(Up);
        Call && Call->getNumArgs() == 1 && Call->getArg(0) == Given &&
        isRecognisedMoveOrForward(Call)) {
      Given = Call;
      continue;
    }
    // A copy or a move of it gives it, also by a forwarding constructor
    // template chosen for it (ownClassParameter, round 335); only when
    // nothing beyond it is passed, every other argument a defaulted one
    // (round 337).
    if (const auto *Construct = dyn_cast_or_null<CXXConstructExpr>(Up);
        Construct && Construct->getNumArgs() >= 1 &&
        Construct->getArg(0) == Given && Construct->getConstructor() &&
        llvm::all_of(llvm::drop_begin(Construct->arguments()),
                     [](const Expr *Argument) {
                       return isa<CXXDefaultArgExpr>(Argument);
                     }) &&
        // Order without exception (round 356): a constructor whose own
        // declaration keeps the parameter vouches, a copy or move one too;
        // only then a copy, by the class form of the code that runs.
        !keptByOwnDeclaration(Construct->getConstructor(), 0) &&
        (Construct->getConstructor()->isCopyOrMoveConstructor() ||
         keeperCopyConstructor(Construct->getConstructor(),
                               Construct->getNumArgs(), Keeper))) {
      Given = Construct;
      continue;
    }
    break;
  }
  const CNode Parent = Body.parentOf(Given);
  const Stmt *Up = Parent.get<Stmt>();
  if (const auto *Dependent = dyn_cast_or_null<Expr>(Up);
      Dependent && Dependent->isInstantiationDependent())
    return nullptr;
  // Captured by a lambda: called in place, judged by its uses in it.
  if (const auto *Lambda = dyn_cast_or_null<LambdaExpr>(Up)) {
    const LambdaCapture *Capture = Body.captureOf(Given);
    const auto *Variable =
        Capture && Capture->capturesVariable()
            ? dyn_cast<VarDecl>(Capture->getCapturedVar())
            : nullptr;
    return Body.calledInPlace(Lambda) && Variable == Parameter ? nullptr
                                                                : Given;
  }
  // C2: called, and what it gives awaited in the same expression.
  const Expr *Called = nullptr;
  if (const auto *Call = dyn_cast_or_null<CallExpr>(Up)) {
    if (const auto *Operator = dyn_cast<CXXOperatorCallExpr>(Call)) {
      if (Operator->getOperator() == OO_Call && Operator->getArg(0) == Given)
        Called = Call;
    } else if (Call->getCallee() == Given)
      Called = Call;
  } else if (const auto *Member = dyn_cast_or_null<MemberExpr>(Up);
             // Of the callable itself, not through a pointer to it (round
             // 327).
             Member && Member->getBase() == Given && !Member->isArrow() &&
             Member->getMemberDecl()
                     ->getDeclName()
                     .getCXXOverloadedOperator() == OO_Call) {
    if (const auto *Call =
            dyn_cast_or_null<CXXMemberCallExpr>(aboveIn(Body, Member));
        Call && Call->getCallee() == Member)
      Called = Call;
  }
  if (Called) {
    const Expr *Awaited = Called;
    const Stmt *Above = aboveIn(Body, Called);
    while (isa_and_nonnull<ParenExpr, ImplicitCastExpr,
                           MaterializeTemporaryExpr, CXXBindTemporaryExpr,
                           ExprWithCleanups>(Above)) {
      Awaited = cast<Expr>(Above);
      Above = aboveIn(Body, Above);
    }
    const bool Await = isa_and_nonnull<CoawaitExpr>(Above) &&
                       cast<CoawaitExpr>(Above)->getOperand() == Awaited;
    // Held by value in the coroutine frame: the one rule of a coroutine's
    // kept parameter, checked in verifyKeepsGivenFunction (round 329).
    if (Await && isa_and_nonnull<CoroutineBodyStmt>(Function->getBody()) &&
        awaitsFuture(cast<Expr>(Above), Options, Context))
      return nullptr;
    return Called;
  }
  // C1: given to a callee whose declaration vouches for it, nothing else
  // (round 326): never the credit side's leniencies for closures, never a
  // target's body.
  if (const auto *Call = dyn_cast_or_null<CallExpr>(Up))
    return vouchedCall(Call, Given, Options, Keeper, Context) ? nullptr : Given;
  if (const auto *Construct = dyn_cast_or_null<CXXConstructExpr>(Up)) {
    const CXXConstructorDecl *Constructor = Construct->getConstructor();
    for (unsigned i = 0; Constructor && i < Construct->getNumArgs(); ++i)
      if (Construct->getArg(i) == Given && i < Constructor->getNumParams())
        return vouches(Construct, Constructor, i, Given, Options, Keeper)
                   ? nullptr
                   : Given;
    return Given;
  }
  return Given;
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

void verifyKeepsGivenFunction(
    const FunctionDecl *Function, const CKeepsOptions &Options,
    ASTContext &Context,
    llvm::function_ref<void(const Stmt *, const ParmVarDecl *)> Report) {
  if (!keepsGivenFunctionVerified(Function, Context))
    return;
  const CAsIsParents AsIs(Context);
  const CBody &Body = bodyOf(Function, Context);
  // Only the parameter it is declared to keep (keptFunctionParameters). Of
  // a coroutine, held by value, decided on the instantiation: a reference,
  // also a forwarding reference bound to an lvalue, is reported at the
  // parameter, since it can suspend before it hands it on (round 329).
  const bool Coroutine =
      isa_and_nonnull<CoroutineBodyStmt>(Function->getBody());
  for (const ParmVarDecl *Parameter : keptFunctionParameters(Function)) {
    if (Coroutine && Parameter->getType()->isReferenceType()) {
      Report(nullptr, Parameter);
      continue;
    }
    llvm::SmallPtrSet<const Stmt *, 4> Reported;
    for (const DeclRefExpr *Ref : Body.refs(Parameter))
      if (const Stmt *Use =
              letGo(Ref, Parameter, Function, Body, Options, Context);
          Use && Reported.insert(Use).second)
        Report(Use, Parameter);
  }
}

} // namespace clang::tidy::malterlib
