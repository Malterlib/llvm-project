//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "FlowVerify.h"
#include "CoroutineUtils.h"
#include "FlowCells.h"
#include "FlowLowering.h"
#include "clang/AST/ASTContext.h"
#include "clang/AST/DeclCXX.h"
#include "clang/AST/DeclObjC.h"
#include "clang/AST/ExprCXX.h"
#include "clang/AST/ExprConcepts.h"
#include "clang/AST/ParentMapContext.h"
#include "clang/AST/StmtObjC.h"
#include "clang/AST/StmtCXX.h"
#include "clang/AST/Attr.h"
#include "llvm/ADT/BitVector.h"
#include "llvm/ADT/DenseMap.h"

namespace clang::tidy::malterlib::flow {

void CVerifyStats::add(llvm::StringRef Kind, SourceLocation At,
                       std::string What) {
  ++Violations[Kind];
  auto &Where = Examples[Kind];
  if (Where.size() < 8)
    Where.push_back({At, std::move(What)});
}

void CVerifyStats::merge(const CVerifyStats &Other) {
  Roots += Other.Roots;
  Objects += Other.Objects;
  Throwing += Other.Throwing;
  Uses += Other.Uses;
  Landings += Other.Landings;
  EndPoints += Other.EndPoints;
  for (const auto &Each : Other.Violations)
    Violations[Each.getKey()] += Each.getValue();
  for (const auto &Each : Other.Examples) {
    auto &Where = Examples[Each.getKey()];
    for (const auto &At : Each.getValue())
      if (Where.size() < 8)
        Where.push_back(At);
  }
}

namespace {

/// Whether a call of \p Callee, a function of type \p Type when it is
/// unknown, can throw, by its declaration.
/// Whether a call through a value (a function pointer, a member function
/// pointer, a block) can throw, by the type of what it calls.
bool indirectCanThrow(const CallExpr *Call) {
  if (!Call)
    return false;
  const Expr *Callee = Call->getCallee()->IgnoreParens();
  QualType Type = Callee->getType();
  if (const auto *Member = dyn_cast<BinaryOperator>(Callee);
      Member && Member->isPtrMemOp())
    Type = Member->getRHS()->getType();
  if (const auto *Pointer = Type->getAs<PointerType>())
    Type = Pointer->getPointeeType();
  else if (const auto *Member = Type->getAs<MemberPointerType>())
    Type = Member->getPointeeType();
  else if (const auto *Block = Type->getAs<BlockPointerType>())
    Type = Block->getPointeeType();
  else if (const auto *Reference = Type->getAs<ReferenceType>())
    Type = Reference->getPointeeType();
  const auto *Proto = Type->getAs<FunctionProtoType>();
  return !Proto || !Proto->isNothrow();
}

bool canThrow(const FunctionDecl *Callee);
bool typeidThrows(const CXXTypeidExpr *Typeid);

/// Whether evaluating \p S can throw, from the statements alone (not from
/// what the lowering recorded): a call or a construction of what can throw,
/// a `throw`, an allocation, a `delete`, a `dynamic_cast` to a reference, a
/// `typeid` of a dereference, a temporary's destructor that can throw. A
/// lambda's or a block's body, and unevaluated operands, aren't evaluated
/// here.
bool subtreeCanThrow(const Stmt *S) {
  if (!S)
    return false;
  if (const auto *Call = dyn_cast<CallExpr>(S)) {
    if (const FunctionDecl *Callee = Call->getDirectCallee();
        Callee ? canThrow(Callee) : indirectCanThrow(Call))
      return true;
  } else if (const auto *Construct = dyn_cast<CXXConstructExpr>(S)) {
    if (canThrow(Construct->getConstructor()))
      return true;
  } else if (isa<CXXThrowExpr>(S))
    return true;
  else if (const auto *New = dyn_cast<CXXNewExpr>(S)) {
    if (canThrow(New->getOperatorNew()))
      return true;
  } else if (const auto *Delete = dyn_cast<CXXDeleteExpr>(S)) {
    if (canThrow(Delete->getOperatorDelete()))
      return true;
  } else if (const auto *Cast = dyn_cast<CXXDynamicCastExpr>(S)) {
    if (Cast->getTypeAsWritten()->isReferenceType())
      return true;
  } else if (const auto *Typeid = dyn_cast<CXXTypeidExpr>(S)) {
    if (Typeid->isTypeOperand() || !Typeid->isPotentiallyEvaluated())
      return false;
    if (typeidThrows(Typeid))
      return true;
  } else if (const auto *Bind = dyn_cast<CXXBindTemporaryExpr>(S)) {
    if (const CXXDestructorDecl *Destructor =
            Bind->getTemporary()->getDestructor();
        Destructor && canThrow(Destructor))
      return true;
  } else if (const auto *Lambda = dyn_cast<LambdaExpr>(S)) {
    for (const Expr *Init : Lambda->capture_inits())
      if (subtreeCanThrow(Init))
        return true;
    return false;
  } else if (isa<BlockExpr>(S) || isa<UnaryExprOrTypeTraitExpr>(S) ||
             isa<CXXNoexceptExpr>(S) || isa<RequiresExpr>(S))
    return false;
  for (const Stmt *Child : childrenOnce(S))
    if (subtreeCanThrow(Child))
      return true;
  return false;
}

/// Whether a `typeid` throws itself (`std::bad_typeid` of a null
/// dereference), its operand aside.
bool typeidThrows(const CXXTypeidExpr *Typeid) {
  if (!Typeid || Typeid->isTypeOperand() || !Typeid->isPotentiallyEvaluated())
    return false;
  const auto *Deref =
      dyn_cast<UnaryOperator>(Typeid->getExprOperand()->IgnoreParens());
  return Deref && Deref->getOpcode() == UO_Deref;
}

/// Whether what an `unknown` stands for can throw, from the statements: an
/// atomic builtin's or an `asm`'s operation (its operands are lowered as
/// instructions of their own) can't; a call by its callee's declaration; a
/// statement whose body isn't lowered, if anything in it can.
bool unknownCanThrow(const Stmt *S) {
  if (isa_and_nonnull<AtomicExpr>(S) || isa_and_nonnull<AsmStmt>(S))
    return false;
  if (const auto *Call = dyn_cast_or_null<CallExpr>(S))
    return Call->getDirectCallee() ? canThrow(Call->getDirectCallee())
                                   : indirectCanThrow(Call);
  return subtreeCanThrow(S);
}

bool canThrow(const FunctionDecl *Callee) {
  if (!Callee)
    return true;
  // Declared not to throw (clang marks the library builtins so; resuming
  // or destroying a coroutine isn't: what it runs can throw).
  if (Callee->hasAttr<NoThrowAttr>())
    return false;
  const auto *Proto = Callee->getType()->getAs<FunctionProtoType>();
  if (const auto *Destructor = dyn_cast<CXXDestructorDecl>(Callee);
      Proto && Destructor &&
      isUnresolvedExceptionSpec(Proto->getExceptionSpecType()))
    return !destructorIsNoexcept(Destructor->getParent());
  return !Proto || !Proto->isNothrow();
}

/// The variable a `Local` root is of; null of any other root, whose anchor
/// is a statement or another declaration and isn't looked at.
static const VarDecl *localVariable(const CPlace &Place) {
  return Place.Root == ERoot::Local
             ? dyn_cast_or_null<VarDecl>(Place.anchorDecl())
             : nullptr;
}

/// The type of \p Place, from its root's declaration or recorded type and
/// its steps' declarations; null where it can't be told.
QualType typeOf(const CFunctionIR &IR, const CPlace &Place) {
  QualType Type;
  switch (Place.Root) {
  case ERoot::Local:
  case ERoot::Global:
  case ERoot::ThreadLocal:
    // The roots whose anchor is a declaration.
    if (const auto *Declared = dyn_cast_or_null<ValueDecl>(
            Place.anchorDecl()))
      Type = Declared->getType();
    break;
  case ERoot::Temporary:
  case ERoot::Heap:
  case ERoot::Exception:
  case ERoot::StaticLiteral:
  case ERoot::Synthetic:
    Type = Place.Type;
    break;
  case ERoot::This:
  case ERoot::ReturnSlot:
  case ERoot::ParamReferent:
  case ERoot::Captured:
  case ERoot::MakerObject:
    return {};
  }
  for (const CStep &Step : Place.Path) {
    if (Type.isNull())
      return {};
    switch (Step.Kind) {
    case EStep::Field:
      if (const auto *Member = dyn_cast_or_null<ValueDecl>(Step.Declaration))
        Type = Member->getType();
      else
        return {};
      break;
    case EStep::Element:
      if (const ArrayType *Array = Type->getAsArrayTypeUnsafe())
        Type = Array->getElementType();
      break;
    case EStep::Base:
    case EStep::Deref:
    case EStep::Any:
      return {};
    }
  }
  return Type;
}

/// Whether an object of \p Type has a destructor that isn't trivial.
bool hasDestructor(QualType Type) {
  if (Type.isNull() || Type->isReferenceType())
    return false;
  Type = Type.getCanonicalType();
  while (const ArrayType *Array = Type->getAsArrayTypeUnsafe()) {
    // An array of no elements destroys none.
    if (const auto *Constant = dyn_cast<ConstantArrayType>(Array);
        Constant && Constant->getSize() == 0)
      return false;
    Type = Array->getElementType().getCanonicalType();
  }
  const auto *Class = Type->getAsCXXRecordDecl();
  return Class && Class->hasDefinition() && !Class->hasTrivialDestructor();
}

// The possible states of an object on the paths to a point.
enum : unsigned {
  /// Not made (or made and ended before an earlier making, in a loop:
  /// that is Ended).
  Unmade = 1,
  /// Made, its destructor not run.
  Alive = 2,
  /// Made, its destructor run.
  Destroyed = 4,
  /// Ended.
  Ended = 8,
  /// Not given its value yet (no construction, call result or store).
  Uninitialized = 16,
};

} // namespace

// A place's text with the root it is in, which tells where to look.
static std::string placeIn(const CFunctionIR &IR, unsigned Place) {
  std::string Text = placeText(IR, Place);
  if (const auto *Named = dyn_cast_or_null<NamedDecl>(IR.Owner)) {
    Text += " in ";
    Text += Named->getQualifiedNameAsString();
    Text += " @";
    Text += Named->getLocation().printToString(
        Named->getASTContext().getSourceManager());
  }
  return Text;
}

static bool isWithin(const CFunctionIR &IR, ASTContext &Context,
                     const Stmt *Source, unsigned Ctx, const Stmt *Block);

/// The innermost `try` whose handlers an exception from \p Source in the
/// context \p Ctx goes to, found from the statements and the contexts alone
/// (not from what the lowering recorded); null when it leaves the root's
/// body (to its unwind exit, a coroutine's `unhandled_exception`).
static const Stmt *expectedTry(const CFunctionIR &IR, ASTContext &Context,
                               const Stmt *Source, unsigned Ctx,
                               bool &bTerminates) {
  // A `noexcept` boundary before a `try` (an in-place lambda's call
  // operator, the function's own outside a coroutine): `std::terminate`.
  bTerminates = false;
  TraversalKindScope AsIs(Context, TK_AsIs);
  const Stmt *From = Source;
  for (unsigned At = Ctx;;) {
    if (From) {
      DynTypedNode Previous = DynTypedNode::create(*From);
      for (DynTypedNode Node = Previous;;) {
        const auto Parents = parentsOf(Context, Node);
        if (Parents.empty())
          break;
        Previous = Node;
        Node = Parents[0];
        if (const auto *Try = Node.get<CXXTryStmt>())
          // From its block, not from a handler.
          if (!Previous.get<CXXCatchStmt>())
            return Try;
        // An `@try`: from its body; from a handler of one
        // with an `@finally`, that `@finally` (LOWERING.md §5.14).
        if (const auto *Try = Node.get<ObjCAtTryStmt>()) {
          if (Previous.get<Stmt>() == Try->getTryBody())
            return Try;
          if (Previous.get<ObjCAtCatchStmt>() && Try->getFinallyStmt())
            return Try->getFinallyStmt();
        }
        if (Node.get<FunctionDecl>() || Node.get<BlockDecl>() ||
            Node.get<ObjCMethodDecl>() || Node.get<TranslationUnitDecl>())
          break;
      }
    }
    if (At == 0 || At >= IR.Contexts.size())
      break;
    if (IR.Contexts[At].Kind == EContext::InlinedLambda)
      if (const auto *Call = dyn_cast_or_null<CallExpr>(IR.Contexts[At].Anchor);
          Call && Call->getDirectCallee() &&
          !canThrow(Call->getDirectCallee())) {
        bTerminates = true;
        return nullptr;
      }
    From = IR.Contexts[At].Anchor;
    At = IR.Contexts[At].Parent;
  }
  // The root's own boundary; of a coroutine only on its ramp: what its body
  // throws (and the initial suspension's await_resume, [dcl.fct.def.
  // coroutine]) goes to `unhandled_exception`.
  if (const auto *Function = dyn_cast_or_null<FunctionDecl>(IR.Owner);
      Function &&
      (IR.Kind == ERootKind::Function || IR.Kind == ERootKind::Lambda) &&
      !canThrow(Function)) {
    bTerminates = true;
    if (const auto *Coroutine =
            dyn_cast_or_null<CoroutineBodyStmt>(Function->getBody())) {
      const auto *Initial = dyn_cast_or_null<CoroutineSuspendExpr>(
          Coroutine->getInitSuspendStmt());
      if (const auto *Full =
              dyn_cast_or_null<FullExpr>(Coroutine->getInitSuspendStmt()))
        Initial = dyn_cast<CoroutineSuspendExpr>(Full->getSubExpr());
      bTerminates =
          !isWithin(IR, Context, Source, Ctx, Coroutine->getBody()) &&
          !(Initial && isWithin(IR, Context, Source, Ctx,
                                Initial->getResumeExpr()));
    }
  }
  return nullptr;
}

/// Whether \p Source, evaluated in the context \p Ctx, is within \p Block,
/// through the parents and the contexts it is evaluated in, up to a
/// function-like declaration.
static bool isWithin(const CFunctionIR &IR, ASTContext &Context,
                     const Stmt *Source, unsigned Ctx, const Stmt *Block) {
  TraversalKindScope AsIs(Context, TK_AsIs);
  const Stmt *From = Source;
  for (unsigned At = Ctx;;) {
    if (From)
      for (DynTypedNode Node = DynTypedNode::create(*From);;) {
        if (Node.get<Stmt>() == Block)
          return true;
        const auto Parents = parentsOf(Context, Node);
        if (Parents.empty() || Node.get<FunctionDecl>() ||
            Node.get<BlockDecl>() || Node.get<ObjCMethodDecl>() ||
            Node.get<TranslationUnitDecl>())
          break;
        Node = Parents[0];
      }
    if (At == 0 || At >= IR.Contexts.size())
      return false;
    From = IR.Contexts[At].Anchor;
    At = IR.Contexts[At].Parent;
  }
}

/// Of a root's own statements, walked down from its declaration (never up):
/// each statement's parent, and each local's declaring scope.
class CScopes {
public:
  CScopes(const Decl *Owner, ASTContext &Context) : Owner(Owner) {
    llvm::SmallVector<const Stmt *, 4> Tops;
    if (const auto *Function = dyn_cast_or_null<FunctionDecl>(Owner)) {
      if (const auto *Constructor = dyn_cast<CXXConstructorDecl>(Function))
        for (const CXXCtorInitializer *Initializer : Constructor->inits())
          Tops.push_back(Initializer->getInit());
      Tops.push_back(Function->getBody());
    } else if (const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(Owner)) {
      // A default argument's root.
      if (Parameter->hasDefaultArg() && !Parameter->hasUnparsedDefaultArg() &&
          !Parameter->hasUninstantiatedDefaultArg())
        Tops.push_back(Parameter->getDefaultArg());
    } else if (const auto *Variable = dyn_cast_or_null<VarDecl>(Owner))
      Tops.push_back(Variable->getInit());
    else if (const auto *Field = dyn_cast_or_null<FieldDecl>(Owner))
      // A default member initializer's root.
      Tops.push_back(Field->getInClassInitializer());
    else if (const auto *Block = dyn_cast_or_null<BlockDecl>(Owner))
      Tops.push_back(Block->getBody());
    else if (const auto *Method = dyn_cast_or_null<ObjCMethodDecl>(Owner))
      Tops.push_back(Method->getBody());
    for (const Stmt *Top : Tops) {
      llvm::SmallVector<const Stmt *, 32> Work{Top};
      while (!Work.empty()) {
        const Stmt *S = Work.pop_back_val();
        if (!S)
          continue;
        for (const Stmt *Child : S->children())
          if (Child && Parent.try_emplace(Child, S).second)
            Work.push_back(Child);
        if (const auto *Declared = dyn_cast<DeclStmt>(S))
          for (const Decl *Each : Declared->decls())
            if (const auto *Variable = dyn_cast<VarDecl>(Each))
              DeclaredBy[Variable] = S;
        if (const auto *Catch = dyn_cast<CXXCatchStmt>(S))
          if (const VarDecl *Variable = Catch->getExceptionDecl())
            DeclaredBy[Variable] = S;
        if (const auto *Catch = dyn_cast<ObjCAtCatchStmt>(S))
          if (const VarDecl *Variable = Catch->getCatchParamDecl())
            DeclaredBy[Variable] = S;
        if (const auto *Lambda = dyn_cast<LambdaExpr>(S)) {
          Functions.insert(Lambda->getCallOperator());
          // Of a generic lambda called in place, the specialization the
          // call names: its body is the one lowered (the lambda expression
          // holds the pattern's).
          for (const CXXMethodDecl *Operator :
               operatorsCalledInPlace(Lambda, Context)) {
            if (Operator == Lambda->getCallOperator())
              continue;
            Functions.insert(Operator);
            if (const Stmt *Body = writtenBody(Operator);
                Body && Parent.try_emplace(Body, S).second)
              Work.push_back(Body);
          }
        }
        // A default member initializer a constructor runs inline.
        if (const auto *Default = dyn_cast<CXXDefaultInitExpr>(S))
          if (const Expr *Initializer = Default->getExpr();
              Initializer && Parent.try_emplace(Initializer, S).second)
            Work.push_back(Initializer);
      }
    }
  }
  /// The statement a local's scope is: the innermost block, selection,
  /// iteration statement or handler around its declaration; null of one
  /// not declared in the root's statements.
  const Stmt *scopeOf(const VarDecl *Variable) const {
    const Stmt *At = DeclaredBy.lookup(Variable);
    if (isa_and_nonnull<CXXCatchStmt, ObjCAtCatchStmt>(At))
      return At;
    // A declaration that is a loop's or a selection's substatement without
    // braces is in a block scope of its own, the substatement.
    if (const Stmt *Above = At ? Parent.lookup(At) : nullptr) {
      const auto *If = dyn_cast<IfStmt>(Above);
      if ((isa<ForStmt>(Above) && cast<ForStmt>(Above)->getBody() == At) ||
          (isa<WhileStmt>(Above) && cast<WhileStmt>(Above)->getBody() == At) ||
          (isa<DoStmt>(Above) && cast<DoStmt>(Above)->getBody() == At) ||
          (isa<CXXForRangeStmt>(Above) &&
           cast<CXXForRangeStmt>(Above)->getBody() == At) ||
          (isa<ObjCForCollectionStmt>(Above) &&
           cast<ObjCForCollectionStmt>(Above)->getBody() == At) ||
          (If && (If->getThen() == At || If->getElse() == At)))
        return At;
    }
    // (A fast enumeration is an iteration statement, its element's scope.)
    for (At = At ? Parent.lookup(At) : nullptr; At; At = Parent.lookup(At))
      if (isa<CompoundStmt, IfStmt, SwitchStmt, WhileStmt, DoStmt, ForStmt,
              CXXForRangeStmt, ObjCForCollectionStmt, CXXCatchStmt,
              ObjCAtCatchStmt>(At))
        return At;
    return nullptr;
  }
  bool known(const Stmt *S) const { return S && Parent.count(S); }
  /// The statement that declares \p Variable.
  const Stmt *declarationOf(const VarDecl *Variable) const {
    return DeclaredBy.lookup(Variable);
  }
  /// Whether \p Variable is the root's: of its own function-like
  /// declaration or of a lambda written in its statements.
  bool ownVariable(const VarDecl *Variable) const {
    const auto *Context = dyn_cast<Decl>(Variable->getDeclContext());
    if (Context == Owner || Functions.contains(Context))
      return true;
    // A lambda's, of the one a default's use rewrote (its expression is
    // not the declaration's the walk saw).
    const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Context);
    return Method && Method->getParent()->isLambda() &&
           isa_and_nonnull<FieldDecl, ParmVarDecl>(Owner);
  }
  bool within(const Stmt *S, const Stmt *Scope) const {
    for (; S; S = Parent.lookup(S))
      if (S == Scope)
        return true;
    return false;
  }

private:
  const Decl *Owner = nullptr;
  llvm::DenseMap<const Stmt *, const Stmt *> Parent;
  llvm::DenseMap<const VarDecl *, const Stmt *> DeclaredBy;
  llvm::DenseSet<const Decl *> Functions;
};

/// POINTS OF `ends` (LOWERING.md §12), recomputed from the statements: a
/// local's end on a normal way stands at the end of its declaring scope.
/// Across blocks, on every normal way: the nearest statement that runs
/// before the `ends` (in its context) is within the scope, and the nearest
/// that runs after it isn't, but of a loop's condition variable (made again
/// before each condition).
static void checkEndPoints(const CFunctionIR &IR, const CScopes &Scopes,
                           CVerifyStats &Stats) {
  const unsigned nBlocks = IR.Blocks.size();
  std::vector<llvm::SmallVector<unsigned, 2>> Predecessors(nBlocks);
  for (unsigned iBlock = 0; iBlock < nBlocks; ++iBlock)
    for (const CEdge &Edge : IR.Blocks[iBlock].Successors)
      if (Edge.Kind == EEdge::Normal && Edge.Block < nBlocks)
        Predecessors[Edge.Block].push_back(iBlock);
  // The edges the walks below don't take: a loop's back edges, a normal
  // edge to a block not after its source that dominates it (over every edge,
  // from the entry). An edge to an earlier block that doesn't dominate its
  // source enters a loop of irreducible flow (a `goto` into it, valid code):
  // a way like any other, taken. A landing's edge on to its handlers or the
  // exit isn't taken back, as before.
  std::vector<llvm::BitVector> Dominators(nBlocks, llvm::BitVector(nBlocks, true));
  {
    if (IR.Entry < nBlocks) {
      Dominators[IR.Entry].reset();
      Dominators[IR.Entry].set(IR.Entry);
    }
    std::vector<llvm::SmallVector<unsigned, 2>> AllPredecessors(nBlocks);
    for (unsigned iBlock = 0; iBlock < nBlocks; ++iBlock)
      for (const CEdge &Edge : IR.Blocks[iBlock].Successors)
        if (Edge.Block < nBlocks)
          AllPredecessors[Edge.Block].push_back(iBlock);
    for (bool bChanged = true; bChanged;) {
      bChanged = false;
      for (unsigned iBlock = 0; iBlock < nBlocks; ++iBlock) {
        if (iBlock == IR.Entry)
          continue;
        llvm::BitVector Made(nBlocks, true);
        bool bAny = false;
        for (const unsigned Previous : AllPredecessors[iBlock]) {
          Made &= Dominators[Previous];
          bAny = true;
        }
        if (!bAny)
          Made.reset();
        Made.set(iBlock);
        if (Made != Dominators[iBlock]) {
          Dominators[iBlock] = Made;
          bChanged = true;
        }
      }
    }
  }
  auto Taken = [&](unsigned From, unsigned To) {
    return To > From ||
           (!IR.Blocks[From].bLanding && !Dominators[From].test(To));
  };
  for (unsigned iBlock = 0; iBlock < nBlocks; ++iBlock) {
    const CBlock &Block = IR.Blocks[iBlock];
    for (unsigned Index = 0; Index < Block.Instructions.size(); ++Index) {
      const CInstruction &Ended = Block.Instructions[Index];
      if (Ended.Op != EOp::Ends || Ended.Kind != 0)
        continue;
      // A statement of the `ends`'s context (bookkeeping aside).
      auto Statement = [&](const CInstruction &Made) {
        return Made.Context == Ended.Context && Made.Op != EOp::Ends &&
               Made.Op != EOp::Unwound && Scopes.known(Made.Source);
      };
      // Of each scope its entries end at: the nearest statements before
      // and after, each way (one walk each, however many locals end there).
      llvm::DenseMap<const Stmt *, bool> Checked;
      llvm::DenseMap<const Stmt *, llvm::SmallVector<const Stmt *, 4>>
          AfterFound;
      llvm::DenseMap<const Stmt *,
                     llvm::SmallVector<std::pair<unsigned, int>, 4>>
          BeforeOutside;
      // From where a statement outside the scope was found, further back:
      // whether the local's `decl` is.
      auto BeforeViolates = [&](const COperand &Object,
                                llvm::ArrayRef<std::pair<unsigned, int>> From) {
        std::vector<bool> Seen(nBlocks);
        llvm::SmallVector<std::pair<unsigned, int>, 8> Work(From.begin(),
                                                            From.end());
        while (!Work.empty()) {
          auto [At, Last] = Work.pop_back_val();
          const auto &Instructions = IR.Blocks[At].Instructions;
          for (int iMade = Last; iMade >= 0; --iMade)
            if (Instructions[iMade].Op == EOp::Decl &&
                Instructions[iMade].Target == Object)
              return true;
          for (const unsigned Previous : Predecessors[At])
            if (Taken(Previous, At) && !Seen[Previous]) {
              Seen[Previous] = true;
              Work.push_back(
                  {Previous,
                   static_cast<int>(IR.Blocks[Previous].Instructions.size()) -
                       1});
            }
        }
        return false;
      };
      for (const CEnd &End : Ended.Ends) {
        if (End.Object.Kind != EOperand::Place)
          continue;
        const CPlace &Place = IR.Places[End.Object.Id];
        const VarDecl *Variable = localVariable(Place);
        if (!Place.Path.empty() || !Variable)
          continue;
        const Stmt *Scope = Scopes.scopeOf(Variable);
        if (!Scope)
          continue;
        ++Stats.EndPoints;
        // A loop's condition variable or range-based `for`'s variable is
        // made again before each condition or iteration; so is a fast
        // enumeration's element.
        const auto *ForIn = dyn_cast<ObjCForCollectionStmt>(Scope);
        const auto *ForInElement =
            ForIn ? dyn_cast_or_null<DeclStmt>(ForIn->getElement()) : nullptr;
        const bool bCondition =
            (isa<WhileStmt>(Scope) &&
             cast<WhileStmt>(Scope)->getConditionVariable() == Variable) ||
            (isa<ForStmt>(Scope) &&
             cast<ForStmt>(Scope)->getConditionVariable() == Variable) ||
            (isa<CXXForRangeStmt>(Scope) &&
             cast<CXXForRangeStmt>(Scope)->getLoopVariable() == Variable) ||
            (ForInElement && ForInElement->isSingleDecl() &&
             ForInElement->getSingleDecl() == Variable);
        // A statement after the end that makes the local again (a `goto`
        // back before its declaration) is no statement of the scope after
        // its end.
        auto AfterViolates = [&](const Stmt *Found) {
          const Stmt *Declaration = Scopes.declarationOf(Variable);
          return Found != Scope && Scopes.within(Found, Scope) &&
                 !(Declaration && Scopes.within(Found, Declaration));
        };
        if (!Checked.try_emplace(Scope, true).second) {
          if (BeforeViolates(End.Object, BeforeOutside[Scope]))
            Stats.add("a local's end after a statement outside its scope",
                      Ended.Anchor, placeText(IR, End.Object.Id));
          if (!bCondition)
            for (const Stmt *Found : AfterFound[Scope])
              if (AfterViolates(Found)) {
                Stats.add("a local's end before a statement of its scope",
                          Ended.Anchor, placeText(IR, End.Object.Id));
                break;
              }
          continue;
        }
        // Before: back over the block, then each normal predecessor's end,
        // to the nearest statement on each way; where it is outside the
        // scope, the way is one the local was made on only if its `decl`
        // lies further back (a way that skipped the declaration ends
        // nothing, LOWERING.md §5.10).
        llvm::SmallVector<std::pair<unsigned, int>, 4> &Outside =
            BeforeOutside[Scope];
        {
          std::vector<bool> Seen(nBlocks);
          llvm::SmallVector<std::pair<unsigned, int>, 8> Work{
              {iBlock, static_cast<int>(Index) - 1}};
          while (!Work.empty()) {
            auto [At, From] = Work.pop_back_val();
            const auto &Instructions = IR.Blocks[At].Instructions;
            bool bFound = false;
            for (int iMade = From; iMade >= 0; --iMade)
              if (Statement(Instructions[iMade])) {
                if (!Scopes.within(Instructions[iMade].Source, Scope))
                  Outside.push_back({At, iMade - 1});
                bFound = true;
                break;
              }
            if (bFound)
              continue;
            for (const unsigned Previous : Predecessors[At])
              if (Taken(Previous, At) && !Seen[Previous]) {
                Seen[Previous] = true;
                Work.push_back(
                    {Previous,
                     static_cast<int>(IR.Blocks[Previous].Instructions.size()) -
                         1});
              }
          }
        }
        if (BeforeViolates(End.Object, Outside))
          Stats.add("a local's end after a statement outside its scope",
                    Ended.Anchor, placeText(IR, End.Object.Id));
        // After: on over the block, then each normal successor's start; a
        // statement reached back along a loop (an edge to a block not after
        // this one, the blocks being in reverse post order) is the scope's
        // next run, not this one's.
        llvm::SmallVector<const Stmt *, 4> &Found = AfterFound[Scope];
        {
          std::vector<bool> Seen(nBlocks);
          llvm::SmallVector<std::pair<unsigned, unsigned>, 8> Work{
              {iBlock, Index + 1}};
          while (!Work.empty()) {
            auto [At, From] = Work.pop_back_val();
            const auto &Instructions = IR.Blocks[At].Instructions;
            bool bFound = false;
            for (unsigned iMade = From; iMade < Instructions.size(); ++iMade)
              if (Statement(Instructions[iMade])) {
                Found.push_back(Instructions[iMade].Source);
                bFound = true;
                break;
              }
            if (bFound)
              continue;
            for (const CEdge &Edge : IR.Blocks[At].Successors)
              if (Edge.Kind == EEdge::Normal && Edge.Block < nBlocks &&
                  Taken(At, Edge.Block) && !Seen[Edge.Block]) {
                Seen[Edge.Block] = true;
                Work.push_back({Edge.Block, 0});
              }
          }
        }
        if (!bCondition && llvm::any_of(Found, AfterViolates))
          Stats.add("a local's end before a statement of its scope",
                    Ended.Anchor, placeText(IR, End.Object.Id));
      }
    }
  }
}

/// No place of another root's frame (review 6's #2): every local named is
/// of the root's own function-like declaration or of a lambda written in
/// its statements.
static void checkOwnPlaces(const CFunctionIR &IR, const CScopes &Scopes,
                           CVerifyStats &Stats) {
  llvm::DenseSet<unsigned> Reported;
  auto Check = [&](const COperand &Operand, SourceLocation At) {
    if (Operand.Kind != EOperand::Place && Operand.Kind != EOperand::Address &&
        Operand.Kind != EOperand::Object)
      return;
    if (Operand.Id >= IR.Places.size())
      return;
    const CPlace &Place = IR.Places[Operand.Id];
    const VarDecl *Variable = localVariable(Place);
    if (!Variable || Scopes.ownVariable(Variable) ||
        !Reported.insert(Operand.Id).second)
      return;
    // (What a closure lowered here captured by copy: a variable of the closure
    // object, by the name of the one it is a copy of.)
    if (Place.Context && Place.Context < IR.Contexts.size() &&
        IR.Contexts[Place.Context].Kind == EContext::Binding &&
        isa_and_nonnull<LambdaExpr>(IR.Contexts[Place.Context].Anchor))
      return;
    Stats.add("a place of another root's frame", At, placeText(IR, Operand.Id));
  };
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Made : Block.Instructions) {
      Check(Made.Target, Made.Anchor);
      for (const COperand &Operand : Made.Operands)
        Check(Operand, Made.Anchor);
      for (const CEnd &End : Made.Ends)
        Check(End.Object, Made.Anchor);
    }
}

/// Every function value of the root has its formation, a `formfn` of the
/// same function in the root (CONTRACTS.md §2.0.3: one function of the
/// lowering makes a function value and forms it).
static void checkFormations(const CFunctionIR &IR, CVerifyStats &Stats) {
  llvm::DenseSet<const Decl *> Formed;
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Made : Block.Instructions)
      if (Made.Op == EOp::FormFn && Made.Declaration)
        Formed.insert(Made.Declaration->getCanonicalDecl());
  llvm::DenseSet<const Decl *> Reported;
  auto Check = [&](const COperand &Operand, SourceLocation At) {
    if (Operand.Kind != EOperand::Function || !Operand.Function)
      return;
    const Decl *Function = Operand.Function->getCanonicalDecl();
    if (Formed.contains(Function) || !Reported.insert(Function).second)
      return;
    Stats.add("a function value without its formation", At,
              dumpName(Operand.Function));
  };
  for (const CBlock &Block : IR.Blocks) {
    for (const CInstruction &Made : Block.Instructions) {
      Check(Made.Target, Made.Anchor);
      Check(Made.Callee, Made.Anchor);
      for (const COperand &Operand : Made.Operands)
        Check(Operand, Made.Anchor);
    }
    Check(Block.Condition, SourceLocation());
  }
}

/// Whether control can flow off the end of \p Function's body (valid code,
/// undefined only where it runs): its graph's exit has a way in that isn't a
/// `return`, a `throw` or a call that doesn't return.
static bool mayFallOffEnd(const FunctionDecl *Function, ASTContext &Context) {
  const std::unique_ptr<CFG> Graph =
      buildGraph(Function, Function->getBody(), Context, CFG::BuildOptions());
  if (!Graph)
    return false;
  for (const CFGBlock::AdjacentBlock &In : Graph->getExit().preds()) {
    const CFGBlock *From = In.getReachableBlock();
    if (!From || From->hasNoReturnElement() ||
        isa_and_nonnull<CXXThrowExpr>(From->getTerminatorStmt()))
      continue;
    const std::optional<CFGStmt> Last =
        From->empty() ? std::nullopt : From->back().getAs<CFGStmt>();
    if (!Last || !isa<ReturnStmt, CXXThrowExpr>(Last->getStmt()))
      return true;
  }
  return false;
}

/// Every normal exit of a root that returns a value passed a `ret` on every
/// way (a coroutine returns by `rampret`; `main` may end without one; a body
/// control can flow off the end of isn't asked: mayFallOffEnd).
static void checkReturns(const CFunctionIR &IR, ASTContext &Context,
                         CVerifyStats &Stats) {
  const auto *Function = dyn_cast_or_null<FunctionDecl>(IR.Owner);
  if (!Function || Function->getReturnType()->isVoidType() ||
      Function->hasImplicitReturnZero() ||
      (IR.Kind != ERootKind::Function && IR.Kind != ERootKind::Lambda))
    return;
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Made : Block.Instructions)
      if (Made.Op == EOp::RampRet)
        return;
  // Must: a `ret` of the root on every normal way to the block.
  const unsigned nBlocks = IR.Blocks.size();
  std::vector<int> In(nBlocks, -1), Out(nBlocks, -1);
  std::vector<llvm::SmallVector<unsigned, 2>> Predecessors(nBlocks);
  for (unsigned Block = 0; Block < nBlocks; ++Block)
    for (const CEdge &Edge : IR.Blocks[Block].Successors)
      if (Edge.Kind == EEdge::Normal && Edge.Block < nBlocks)
        Predecessors[Edge.Block].push_back(Block);
  auto Returns = [&](unsigned Block) {
    return llvm::any_of(IR.Blocks[Block].Instructions, [](const CInstruction &Made) {
      return Made.Op == EOp::Ret && Made.Context == 0;
    });
  };
  for (bool bChanged = true; bChanged;) {
    bChanged = false;
    for (unsigned Block = 0; Block < nBlocks; ++Block) {
      int Value;
      if (Block == IR.Entry)
        Value = 0;
      else {
        Value = -1;
        for (const unsigned From : Predecessors[Block])
          if (Out[From] != -1)
            Value = Value == -1 ? Out[From] : (Value && Out[From]);
      }
      const int Made = Value == -1 ? -1 : (Value || Returns(Block));
      if (Value != In[Block] || Made != Out[Block]) {
        In[Block] = Value;
        Out[Block] = Made;
        bChanged = true;
      }
    }
  }
  if (IR.Exit < nBlocks && In[IR.Exit] == 0 &&
      !mayFallOffEnd(Function, Context))
    Stats.add("a normal exit of a root returning a value without a ret",
              SourceLocation(), dumpName(Function));
}

void verifyIR(const CFunctionIR &IR, ASTContext &Context, bool bExceptions,
              CVerifyStats &Stats) {
  checkReturns(IR, Context, Stats);
  ++Stats.Roots;
  {
    const CScopes Scopes(IR.Owner, Context);
    checkEndPoints(IR, Scopes, Stats);
    checkOwnPlaces(IR, Scopes, Stats);
  }
  checkFormations(IR, Stats);
  // The throwing instructions: each the last of its block, which has an
  // exceptional edge; and where that edge goes: through its landing (one
  // `unwound`) to the handlers of the `try` the statements say (D2).
  // Of each throwing block, the `try` its exception goes to.
  llvm::DenseMap<unsigned, const Stmt *> TargetTry;
  for (unsigned iBlock = 0; iBlock < IR.Blocks.size(); ++iBlock) {
    const CBlock &Block = IR.Blocks[iBlock];
    unsigned Landing = ~0u;
    for (const CEdge &Edge : Block.Successors)
      if (Edge.Kind == EEdge::Exception)
        Landing = Edge.Block;
    const bool bExceptional = Landing != ~0u;
    for (unsigned Index = 0; Index < Block.Instructions.size(); ++Index) {
      const CInstruction &Made = Block.Instructions[Index];
      bool bCan = false;
      // Whether the statements tell if it can throw (a default's use, whose
      // root decides, and a call with no declaration nor call expression,
      // aren't asked the other way).
      bool bAsked = Made.Op != EOp::Default && Made.Op != EOp::Call;
      switch (Made.Op) {
      case EOp::Call:
        // A callee that returns twice is marked (C4).
        if (!callNotNamed(static_cast<ECall>(Made.Kind)) &&
            returnsTwice(dyn_cast_or_null<FunctionDecl>(Made.Declaration)) &&
            !Made.bReturnsTwice)
          Stats.add("a call that returns twice not marked", Made.Anchor);
        // Through a value: by the callee's type, from the call (review 6's
        // verifier); of no declaration nor call (a cleanup, `va_arg`): not
        // asked.
        if (callNotNamed(static_cast<ECall>(Made.Kind))) {
          bCan = indirectCanThrow(dyn_cast_or_null<CallExpr>(Made.Source));
          bAsked = isa_and_nonnull<CallExpr>(Made.Source);
        } else {
          bCan = Made.Declaration &&
                 canThrow(dyn_cast<FunctionDecl>(Made.Declaration));
          bAsked = Made.Declaration != nullptr;
        }
        break;
      case EOp::Unknown:
        // An `unknown` is of what can't throw, jump, suspend or make an
        // object (LOWERING.md §0): asked of its statement, not of what the
        // lowering recorded.
        if (bExceptions && unknownCanThrow(Made.Source))
          Stats.add("an unknown of what can throw", Made.Anchor);
        bAsked = true;
        break;
      case EOp::Pointer:
        // A `dynamic_cast` to a reference throws when it fails.
        bCan = isa_and_nonnull<CXXDynamicCastExpr>(Made.Source) &&
               cast<CXXDynamicCastExpr>(Made.Source)
                   ->getTypeAsWritten()
                   ->isReferenceType();
        break;
      case EOp::Load:
        // `typeid` of a dereference throws on null.
        bCan = typeidThrows(dyn_cast_or_null<CXXTypeidExpr>(Made.Source));
        break;
      case EOp::Construct:
        // A catch parameter's copy that throws terminates.
        bCan = canThrow(dyn_cast_or_null<FunctionDecl>(Made.Declaration)) &&
               !(Index > 0 &&
                 Block.Instructions[Index - 1].Op == EOp::CatchParam &&
                 Block.Instructions[Index - 1].Target == Made.Target);
        break;
      case EOp::Ends:
        // On a normal way (a destruction while suspended can't throw on,
        // the caller's ends are the caller's): a destructor in it that can
        // throw (N14).
        if (Made.Kind == 0)
          for (const CEnd &End : Made.Ends)
            bCan |= End.Destructor &&
                    canThrow(dyn_cast<FunctionDecl>(End.Destructor));
        break;
      case EOp::Throw:
        bCan = true;
        break;
      default:
        break;
      }
      if (!bExceptions)
        bCan = false;
      if (bCan || Made.bThrows)
        ++Stats.Throwing;
      if (bExceptions && bAsked && !bCan && Made.bThrows)
        Stats.add("an exceptional edge on what can't throw", Made.Anchor,
                  opName(Made.Op).str());
      if (bCan && !Made.bThrows)
        Stats.add("can throw but has no exceptional edge", Made.Anchor,
                  (opName(Made.Op) + " " +
                   (isa_and_nonnull<NamedDecl>(Made.Declaration)
                        ? cast<NamedDecl>(Made.Declaration)
                              ->getQualifiedNameAsString()
                        : std::string("?")))
                      .str());
      if (Made.bThrows &&
          (Index + 1 != Block.Instructions.size() || !bExceptional))
        Stats.add("throwing instruction that doesn't end its block with an "
                  "exceptional edge",
                  Made.Anchor);
      if (!Made.bThrows || Index + 1 != Block.Instructions.size() ||
          !bExceptional || Landing >= IR.Blocks.size())
        continue;
      // The landing: one `unwound`, on to where the exception goes; one with
      // nothing to unwind goes straight on.
      const CBlock &Land = IR.Blocks[Landing];
      unsigned To = Landing;
      if (Land.bLanding) {
        ++Stats.Landings;
        if (Land.Instructions.size() != 1 ||
            Land.Instructions[0].Op != EOp::Unwound ||
            Land.Successors.size() != 1)
          Stats.add("a landing that isn't one unwound", Made.Anchor);
        if (Land.Successors.size() != 1)
          continue;
        To = Land.Successors[0].Block;
      }
      bool bTerminates = false;
      const Stmt *Expected =
          expectedTry(IR, Context, Made.Source, Made.Context, bTerminates);
      // To a terminate, nothing unwinds (the landing set isn't asked).
      if (!bTerminates)
        TargetTry[iBlock] = Expected;
      const CBlock &Target = IR.Blocks[To];
      const bool bDispatch = Target.Terminator == ETerminator::Dispatch;
      const bool bTerminate = Target.Terminator == ETerminator::Terminate;
      if (bTerminates != bTerminate)
        Stats.add(bTerminates ? "an exceptional edge past a noexcept boundary"
                              : "a terminate where no noexcept boundary is",
                  Made.Anchor);
      if (Expected && (!bDispatch || Target.TerminatorStmt != Expected))
        Stats.add("an exceptional edge that misses its handler", Made.Anchor);
      if (!Expected && bDispatch)
        Stats.add("an exceptional edge into a handler that doesn't enclose it",
                  Made.Anchor);
    }
  }
  // A `try`'s dispatch where no handler matches: on to where an exception
  // from the `try` itself goes, past its own handlers (#2 of the seventh
  // review), routed from the statements as every other.
  for (unsigned iBlock = 0; bExceptions && iBlock < IR.Blocks.size();
       ++iBlock) {
    const CBlock &Block = IR.Blocks[iBlock];
    const Stmt *Try = Block.TerminatorStmt;
    const auto *ObjCTry = dyn_cast_or_null<ObjCAtTryStmt>(Try);
    if (Block.Terminator != ETerminator::Dispatch ||
        !isa_and_nonnull<CXXTryStmt, ObjCAtTryStmt>(Try))
      continue;
    bool bCatchesAll = false;
    if (const auto *CXXTry = dyn_cast<CXXTryStmt>(Try))
      for (unsigned iHandler = 0; iHandler < CXXTry->getNumHandlers();
           ++iHandler)
        bCatchesAll |= !CXXTry->getHandler(iHandler)->getExceptionDecl();
    // Of an `@try`: `@catch (...)`.
    if (ObjCTry)
      for (const ObjCAtCatchStmt *Catch : ObjCTry->catch_stmts())
        bCatchesAll |= Catch->hasEllipsis();
    unsigned Landing = ~0u;
    for (const CEdge &Edge : Block.Successors)
      if (Edge.Kind == EEdge::Exception)
        Landing = Edge.Block;
    if (bCatchesAll) {
      if (Landing != ~0u)
        Stats.add("a dispatch that catches all with an exceptional edge",
                  Try->getBeginLoc());
      continue;
    }
    if (Landing >= IR.Blocks.size()) {
      Stats.add("a dispatch without catch (...) and no exceptional edge",
                Try->getBeginLoc());
      continue;
    }
    ++Stats.Landings;
    const CBlock &Land = IR.Blocks[Landing];
    // The context the `try` is evaluated in: its handlers'.
    unsigned To = Landing, Ctx = 0;
    for (const CEdge &Edge : Block.Successors)
      if (Edge.Kind == EEdge::Normal && Edge.Block < IR.Blocks.size() &&
          !IR.Blocks[Edge.Block].Instructions.empty()) {
        Ctx = IR.Blocks[Edge.Block].Instructions.front().Context;
        break;
      }
    if (Land.bLanding) {
      if (Land.Instructions.size() != 1 ||
          Land.Instructions[0].Op != EOp::Unwound ||
          Land.Successors.size() != 1) {
        Stats.add("a landing that isn't one unwound", Try->getBeginLoc());
        continue;
      }
      To = Land.Successors[0].Block;
    }
    bool bTerminates = false;
    // Of an `@try` with an `@finally`: that `@finally`.
    const Stmt *Expected =
        ObjCTry && ObjCTry->getFinallyStmt()
            ? ObjCTry->getFinallyStmt()
            : expectedTry(IR, Context, Try, Ctx, bTerminates);
    const CBlock &Target = IR.Blocks[To];
    const bool bDispatch = Target.Terminator == ETerminator::Dispatch;
    if (bTerminates != (Target.Terminator == ETerminator::Terminate))
      Stats.add(bTerminates ? "an unmatched exception past a noexcept boundary"
                            : "an unmatched exception to a terminate where no "
                              "noexcept boundary is",
                Try->getBeginLoc());
    if (Expected && (!bDispatch || Target.TerminatorStmt != Expected))
      Stats.add("an unmatched exception that misses its handler",
                Try->getBeginLoc());
    if (!Expected && bDispatch)
      Stats.add("an unmatched exception into a handler that doesn't enclose it",
                Try->getBeginLoc());
  }
  // The objects: every place a `decl` makes, but an exception object, which
  // has no lifetime in the IR (LOWERING.md §5.6).
  llvm::DenseMap<unsigned, unsigned> ObjectOf;
  std::vector<unsigned> Places;
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Made : Block.Instructions)
      if (Made.Op == EOp::Decl && Made.Target.Kind == EOperand::Place &&
          Made.Target.Id < IR.Places.size() &&
          IR.Places[Made.Target.Id].Root != ERoot::Exception &&
          ObjectOf.try_emplace(Made.Target.Id, Places.size()).second)
        Places.push_back(Made.Target.Id);
  const unsigned nObjects = Places.size();
  Stats.Objects += nObjects;
  // An object listed in an `ends` or an `unwound` that no `decl` makes
  // anywhere (N7's phantoms), of whatever root; an exception object listed;
  // a destructor that isn't of the object's own class.
  // A destructor ends the members and bases of its object, which it doesn't
  // make.
  auto Listed = [&](const CInstruction &Made, unsigned Place) {
    const CPlace &Listed = IR.Places[Place];
    if (Listed.Root == ERoot::Exception)
      Stats.add("an exception object listed", Made.Anchor, placeIn(IR, Place));
    else if (Listed.Root == ERoot::This) {
      if (!isa_and_nonnull<CXXDestructorDecl>(IR.Owner) ||
          Listed.Path.size() != 1 ||
          (Listed.Path[0].Kind != EStep::Field &&
           Listed.Path[0].Kind != EStep::Base))
        Stats.add("listed but never made", Made.Anchor, placeIn(IR, Place));
    } else if (Listed.Root == ERoot::Heap) {
      // What a `new` made, which `delete` ends: never a frame's object.
    } else if (!ObjectOf.count(Place)) {
      // A local whose declaration no way reaches is in scope where a jump
      // passed over it (LOWERING.md §5.10): one of the root's own.
      const VarDecl *Variable = localVariable(Listed);
      const auto *Function = Variable
                                 ? dyn_cast_or_null<CXXMethodDecl>(
                                       Variable->getParentFunctionOrMethod())
                                 : nullptr;
      if (Listed.Root != ERoot::Local || !Variable ||
          !Variable->isLocalVarDecl() ||
          (Variable->getParentFunctionOrMethod() !=
               dyn_cast_or_null<DeclContext>(const_cast<Decl *>(IR.Owner)) &&
           !(Function && Function->getParent()->isLambda())))
        Stats.add("listed but never made", Made.Anchor, placeIn(IR, Place));
    }
  };
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Made : Block.Instructions) {
      if (Made.Op == EOp::Unwound)
        for (const COperand &Place : Made.Operands)
          if (Place.Kind == EOperand::Place)
            Listed(Made, Place.Id);
      if (Made.Op != EOp::Ends)
        continue;
      for (const CEnd &End : Made.Ends) {
        if (End.Object.Kind != EOperand::Place)
          continue;
        const CPlace &Place = IR.Places[End.Object.Id];
        Listed(Made, End.Object.Id);
        const QualType Type = typeOf(IR, Place);
        if (Type.isNull() || !End.Destructor)
          continue;
        QualType Element = Type.getCanonicalType();
        while (const ArrayType *Array = Element->getAsArrayTypeUnsafe())
          Element = Array->getElementType().getCanonicalType();
        if (const auto *Class = Element->getAsCXXRecordDecl();
            Class && Class->hasDefinition() &&
            Class->getDefinition()->getDestructor() &&
            Class->getDefinition()->getDestructor()->getCanonicalDecl() !=
                End.Destructor->getCanonicalDecl())
          Stats.add("a destructor not of the object's class", Made.Anchor,
                    placeIn(IR, End.Object.Id));
      }
    }
  if (!nObjects)
    return;
  std::vector<bool> NeedsDestructor(nObjects);
  std::vector<bool> MustEnd(nObjects);
  std::vector<bool> bLocal(nObjects);
  std::vector<bool> bConstructed(nObjects);
  // A frame's own place: a local, a temporary.
  std::vector<bool> bFramePlace(nObjects);
  // A by-value parameter of the root: the caller's, which ends it.
  std::vector<bool> bParameter(nObjects);
  // A coroutine frame's object (a `decl` of kind 2): an exception that
  // leaves after the ramp leaves it to the frame.
  std::vector<bool> bFrame(nObjects);
  // A `decl kept` object: a static variable's, one it extends, a default's
  // temporary (N12): never listed, never required to end.
  std::vector<bool> bKept(nObjects);
  // Where each object is made: the statement and context of its first
  // `decl`; and of its `decl` in each splice instance (a local's place is
  // its declaration's in every copy of its code, CContextInfo::Instance).
  std::vector<std::pair<const Stmt *, unsigned>> MadeAt(nObjects);
  llvm::DenseMap<std::pair<unsigned, unsigned>,
                 std::pair<const Stmt *, unsigned>>
      MadeIn;
  auto InstanceOf = [&](unsigned Ctx) {
    return Ctx < IR.Contexts.size() ? IR.Contexts[Ctx].Instance : 0;
  };
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Made : Block.Instructions)
      if (Made.Op == EOp::Decl && Made.Target.Kind == EOperand::Place)
        if (const auto It = ObjectOf.find(Made.Target.Id);
            It != ObjectOf.end()) {
          if (Made.Kind == 2 || Made.Kind == 3)
            (Made.Kind == 2 ? bFrame : bKept)[It->second] = true;
          if (!MadeAt[It->second].first)
            MadeAt[It->second] = {Made.Source, Made.Context};
          MadeIn.try_emplace({InstanceOf(Made.Context), It->second},
                             Made.Source, Made.Context);
        }
  // Where \p Object was made in the copy of the code \p Ctx is evaluated in:
  // of the innermost context from \p Ctx out whose instance made it.
  auto MadeFor = [&](unsigned Object, unsigned Ctx) {
    for (unsigned At = Ctx; At < IR.Contexts.size();
         At = IR.Contexts[At].Parent) {
      if (const auto It = MadeIn.find({IR.Contexts[At].Instance, Object});
          It != MadeIn.end())
        return It->second;
      if (At == 0)
        break;
    }
    return MadeAt[Object];
  };
  const bool bDefault = IR.Kind == ERootKind::DefaultArgument ||
                        IR.Kind == ERootKind::DefaultInitializer;
  for (unsigned iObject = 0; iObject < nObjects; ++iObject) {
    const CPlace &Place = IR.Places[Places[iObject]];
    const QualType Type = typeOf(IR, Place);
    NeedsDestructor[iObject] = hasDestructor(Type);
    bLocal[iObject] = Place.Root == ERoot::Local;
    if (const auto *Parameter =
            dyn_cast_or_null<ParmVarDecl>(localVariable(Place));
        Parameter && Place.Path.empty())
      bParameter[iObject] =
          Parameter->getDeclContext() ==
          dyn_cast_or_null<DeclContext>(const_cast<Decl *>(IR.Owner));
    bFramePlace[iObject] =
        Place.Path.empty() &&
        (Place.Root == ERoot::Local || Place.Root == ERoot::Temporary);
    // Of a temporary of a class: made by a construction, a call's result, a
    // store into it or its parts.
    // A default's temporaries are made in its own root.
    const bool bOfDefault =
        Place.Context < IR.Contexts.size() &&
        (IR.Contexts[Place.Context].Kind == EContext::DefaultArgument ||
         IR.Contexts[Place.Context].Kind == EContext::DefaultInitializer);
    // Of a class that a constructor must make (not an aggregate braces
    // make, which can make nothing of an empty one).
    const auto *Class = Type.isNull() ? nullptr : Type->getAsCXXRecordDecl();
    // Nor one a constant initializes (an immediate invocation of a
    // constructor: its value's stores, none of an empty class, LOWERING.md
    // §9).
    bool bConstant = false;
    for (const Expr *Made = Place.Root == ERoot::Temporary
                                ? dyn_cast_or_null<Expr>(
                                      Place.anchorStmt())
                                : nullptr;
         Made;) {
      if (const auto *Constant = dyn_cast<ConstantExpr>(Made)) {
        bConstant =
            Constant->getResultStorageKind() != ConstantResultStorageKind::None;
        break;
      }
      if (const auto *Cast = dyn_cast<ImplicitCastExpr>(Made))
        Made = Cast->getSubExpr();
      else if (const auto *Materialized =
                   dyn_cast<MaterializeTemporaryExpr>(Made))
        Made = Materialized->getSubExpr();
      else if (const auto *Bound = dyn_cast<CXXBindTemporaryExpr>(Made))
        Made = Bound->getSubExpr();
      else if (const auto *Parenthesized = dyn_cast<ParenExpr>(Made))
        Made = Parenthesized->getSubExpr();
      else
        break;
    }
    // A local of such a class too (review 6's verifier): not a parameter
    // (the caller makes it), nor a constant (its value's stores, none of an
    // empty class).
    const auto *LocalVariable =
        Place.Root == ERoot::Local && Place.Path.empty()
            ? dyn_cast_or_null<VarDecl>(Place.anchorDecl())
            : nullptr;
    const bool bConstructedLocal =
        LocalVariable && !isa<ParmVarDecl>(LocalVariable) &&
        !LocalVariable->isConstexpr() && !LocalVariable->hasGlobalStorage() &&
        !LocalVariable->isImplicit() && !isa<DecompositionDecl>(LocalVariable);
    bConstructed[iObject] =
        (Place.Root == ERoot::Temporary || bConstructedLocal) && Class &&
        Class->hasDefinition() &&
        Class->getDefinition()->hasUserDeclaredConstructor() &&
        !Class->getDefinition()->isAggregate() && !bOfDefault && !bConstant;
    // A default's temporaries are its use's, which ends them.
    MustEnd[iObject] =
        bFramePlace[iObject] &&
        !(bDefault && Place.Root == ERoot::Temporary && Place.Context == 0);
  }
  // Of a place, the objects it is in (itself, the wholes it is a part of).
  auto ObjectsUnder = [&](unsigned Place,
                          llvm::SmallVectorImpl<unsigned> &Found) {
    CPlace Whole = IR.Places[Place];
    for (;;) {
      for (unsigned iObject = 0; iObject < nObjects; ++iObject) {
        const CPlace &Other = IR.Places[Places[iObject]];
        if (Other.Root == Whole.Root && Other.anchorKey() == Whole.anchorKey() &&
            Other.Context == Whole.Context && Other.Path == Whole.Path)
          Found.push_back(iObject);
      }
      if (Whole.Path.empty())
        break;
      Whole.Path.pop_back();
    }
  };
  // An object leaves its state: on every way it was alive, it has ended.
  auto EndIt = [](uint8_t &At) {
    At = (At & (Unmade | Uninitialized)) | ((At & (Alive | Ended)) ? Ended : 0);
  };
  const unsigned nBlocks = IR.Blocks.size();
  // Of each register, the static place it designates (or whose address it
  // holds) when that is known: defined once, by a step, a `deref`, an `addr`
  // or a `move` of such a place, or by a `load` of a reference variable bound
  // once to one; ~0u otherwise. A step designates a part of its base, which
  // is in the objects the base is in.
  std::vector<unsigned> StaticOf(IR.RegisterSources.size(), ~0u);
  {
    std::vector<uint8_t> Definitions(StaticOf.size());
    llvm::DenseMap<unsigned, std::pair<unsigned, COperand>> Bound;
    for (const CBlock &Block : IR.Blocks)
      for (const CInstruction &Made : Block.Instructions) {
        if (Made.Result && Made.Result < Definitions.size() &&
            Definitions[Made.Result] < 2)
          ++Definitions[Made.Result];
        if (Made.Op == EOp::Store && Made.Target.Kind == EOperand::Place &&
            !Made.Operands.empty()) {
          auto &[Count, Value] = Bound[Made.Target.Id];
          ++Count;
          Value = Made.Operands[0];
        }
      }
    auto PlaceOf = [&](const COperand &Operand) {
      if (Operand.Kind == EOperand::Place || Operand.Kind == EOperand::Address)
        return Operand.Id;
      if (Operand.Kind == EOperand::Register && Operand.Id < StaticOf.size())
        return StaticOf[Operand.Id];
      return ~0u;
    };
    for (bool bChanged = true; bChanged;) {
      bChanged = false;
      for (const CBlock &Block : IR.Blocks)
        for (const CInstruction &Made : Block.Instructions) {
          if (!Made.Result || Made.Result >= StaticOf.size() ||
              Definitions[Made.Result] != 1 || StaticOf[Made.Result] != ~0u)
            continue;
          unsigned Place = ~0u;
          switch (Made.Op) {
          case EOp::Field:
          case EOp::Base:
          case EOp::Element:
          case EOp::Deref:
          case EOp::Addr:
            Place = PlaceOf(Made.Target);
            break;
          case EOp::Move:
            if (!Made.Operands.empty())
              Place = PlaceOf(Made.Operands[0]);
            break;
          case EOp::Load:
            if (Made.Target.Kind == EOperand::Place) {
              const CPlace &Slot = IR.Places[Made.Target.Id];
              const VarDecl *Variable = localVariable(Slot);
              if (Slot.Path.empty() && Variable &&
                  Variable->getType()->isReferenceType())
                if (const auto It = Bound.find(Made.Target.Id);
                    It != Bound.end() && It->second.first == 1)
                  Place = PlaceOf(It->second.second);
            }
            break;
          default:
            break;
          }
          if (Place != ~0u) {
            StaticOf[Made.Result] = Place;
            bChanged = true;
          }
        }
    }
  }
  // The edges back into a loop (to a block on the depth-first path to
  // them), each with the objects made in its loop: the blocks that reach
  // its source without passing its target.
  llvm::DenseMap<std::pair<unsigned, unsigned>, llvm::BitVector> MadeAgain;
  {
    std::vector<llvm::SmallVector<unsigned, 2>> Predecessors(nBlocks);
    for (unsigned Block = 0; Block < nBlocks; ++Block)
      for (const CEdge &Edge : IR.Blocks[Block].Successors)
        if (Edge.Block < nBlocks)
          Predecessors[Edge.Block].push_back(Block);
    std::vector<llvm::SmallVector<unsigned, 2>> DeclaredIn(nBlocks);
    for (unsigned Block = 0; Block < nBlocks; ++Block)
      for (const CInstruction &Made : IR.Blocks[Block].Instructions)
        if (Made.Op == EOp::Decl && Made.Target.Kind == EOperand::Place)
          if (const auto It = ObjectOf.find(Made.Target.Id);
              It != ObjectOf.end())
            DeclaredIn[Block].push_back(It->second);
    std::vector<uint8_t> Visit(nBlocks);
    llvm::SmallVector<std::pair<unsigned, unsigned>, 32> Stack;
    Stack.push_back({IR.Entry, 0});
    Visit[IR.Entry] = 1;
    while (!Stack.empty()) {
      auto &[Block, Next] = Stack.back();
      const auto &Successors = IR.Blocks[Block].Successors;
      if (Next == Successors.size()) {
        Visit[Block] = 2;
        Stack.pop_back();
        continue;
      }
      const unsigned To = Successors[Next++].Block;
      // An edge out of range is counted by checkEndPoints.
      if (To >= nBlocks)
        continue;
      if (Visit[To] == 1) {
        const unsigned From = Block;
        llvm::BitVector Loop(nObjects);
        llvm::BitVector In(nBlocks);
        llvm::SmallVector<unsigned, 16> Work{To};
        In.set(To);
        if (!In.test(From)) {
          In.set(From);
          Work.push_back(From);
        }
        while (!Work.empty()) {
          const unsigned At = Work.pop_back_val();
          for (const unsigned Object : DeclaredIn[At])
            Loop.set(Object);
          if (At == To)
            continue;
          for (const unsigned Predecessor : Predecessors[At])
            if (!In.test(Predecessor)) {
              In.set(Predecessor);
              Work.push_back(Predecessor);
            }
        }
        MadeAgain[{From, To}] = std::move(Loop);
      } else if (!Visit[To]) {
        Visit[To] = 1;
        Stack.push_back({To, 0});
      }
    }
  }
  // A forward dataflow of the possible states.
  std::vector<std::vector<uint8_t>> In(nBlocks);
  std::vector<bool> Reached(nBlocks);
  In[IR.Entry].assign(nObjects, Unmade | Uninitialized);
  Reached[IR.Entry] = true;
  auto Apply = [&](const CInstruction &Made, std::vector<uint8_t> &State,
                   bool bReport) {
    // USE WHILE ALIVE: what an instruction reads, writes or gives names an
    // object between its making and its end, on every way here. What
    // makes it (a construction, a call's result, a store that initializes,
    // a closure, a default, a catch parameter) may come before its `decl`;
    // a local may be used on a way that skipped its declaration (§5.10).
    if (bReport && Made.Op != EOp::Decl && Made.Op != EOp::Ends &&
        Made.Op != EOp::Unwound && Made.Op != EOp::EndLife &&
        Made.Op != EOp::Param && Made.Op != EOp::CatchParam &&
        Made.Op != EOp::InitDone) {
      const bool bMakes = Made.Op == EOp::Construct || Made.Op == EOp::Call ||
                          Made.Op == EOp::MkClosure ||
                          Made.Op == EOp::Default ||
                          (Made.Op == EOp::Store &&
                           static_cast<EStore>(Made.Kind) != EStore::Assign);
      auto Check = [&](const COperand &Operand, bool bTarget) {
        unsigned Place = Operand.Id;
        if (Operand.Kind == EOperand::Register)
          Place = Operand.Id < StaticOf.size() ? StaticOf[Operand.Id] : ~0u;
        else if (Operand.Kind != EOperand::Place &&
                 Operand.Kind != EOperand::Object &&
                 Operand.Kind != EOperand::Address)
          return;
        if (Place == ~0u)
          return;
        llvm::SmallVector<unsigned, 2> Found;
        ObjectsUnder(Place, Found);
        for (const unsigned Object : Found) {
          // Made again (in a loop, after its end): not a use.
          if (!bFramePlace[Object] || (bTarget && bMakes))
            continue;
          ++Stats.Uses;
          if (State[Object] & Ended)
            Stats.add("used where it may have ended", Made.Anchor,
                      placeIn(IR, Places[Object]));
          // A default member initializer's use is given the object it
          // initializes.
          else if ((State[Object] & Unmade) && !bLocal[Object] &&
                   Made.Op != EOp::Default)
            Stats.add("used where it may not have been made", Made.Anchor,
                      placeIn(IR, Places[Object]));
        }
      };
      Check(Made.Target, true);
      for (const COperand &Operand : Made.Operands)
        Check(Operand, false);
    }
    // What gives an object its value: it is constructed.
    if ((Made.Op == EOp::Construct || Made.Op == EOp::Call ||
         Made.Op == EOp::Store || Made.Op == EOp::MkClosure ||
         Made.Op == EOp::Default || Made.Op == EOp::CatchParam) &&
        Made.Target.Kind == EOperand::Place) {
      llvm::SmallVector<unsigned, 2> Found;
      ObjectsUnder(Made.Target.Id, Found);
      for (const unsigned Object : Found)
        State[Object] &= ~Uninitialized;
    }
    // An exception's way: the places it leaves hold no object.
    if (Made.Op == EOp::Unwound) {
      for (const COperand &Place : Made.Operands)
        if (const auto It = ObjectOf.find(Place.Id);
            Place.Kind == EOperand::Place && It != ObjectOf.end())
          EndIt(State[It->second]);
      return;
    }
    if (Made.Op == EOp::Ends) {
      for (const CEnd &End : Made.Ends) {
        if (End.Object.Kind != EOperand::Place)
          continue;
        const auto It = ObjectOf.find(End.Object.Id);
        if (It == ObjectOf.end())
          continue;
        const unsigned Object = It->second;
        uint8_t &At = State[Object];
        if (bReport && bKept[Object])
          Stats.add("a kept object listed", Made.Anchor,
                    placeIn(IR, End.Object.Id));
        // A local whose declaration a jump passed over ends with its scope
        // (LOWERING.md §5.10); anything else listed on every way must have
        // been made.
        if (bReport && !End.bMaybe && !bLocal[Object] && (At & Unmade))
          Stats.add("listed where it may not have been made", Made.Anchor,
                    placeIn(IR, End.Object.Id));
        // No way ends an object twice, "if made" or not: a way that ended
        // it and didn't make it again since (a making in a later iteration
        // of a loop is another object, LOWERING.md §5.10).
        if (bReport && (At & Ended))
          Stats.add(End.bMaybe ? "listed \"if made\" where it may have ended"
                               : "ended where it may have ended",
                    Made.Anchor, placeIn(IR, End.Object.Id));
        if (bReport && NeedsDestructor[Object] && !End.Destructor &&
            (At & Alive))
          Stats.add("ended without its destructor", Made.Anchor,
                    placeIn(IR, End.Object.Id));
        EndIt(At);
      }
      return;
    }
    if (Made.Op != EOp::Decl || Made.Target.Kind != EOperand::Place)
      return;
    const auto It = ObjectOf.find(Made.Target.Id);
    if (It == ObjectOf.end())
      return;
    const unsigned Object = It->second;
    uint8_t &At = State[Object];
    // A kept object (a static variable's) is made once, whatever the `once`
    // branch looks like to a dataflow.
    if (bReport && !bKept[Object] && (At & Alive))
      Stats.add("made again while it may be alive", Made.Anchor,
                placeIn(IR, Made.Target.Id));
    if (bReport && bConstructed[Object] && (At & Uninitialized))
      Stats.add("made without being constructed", Made.Anchor,
                placeIn(IR, Made.Target.Id));
    At = Alive | (At & Uninitialized);
  };
  // THE LANDING'S SET: exactly the frame places that may be alive before
  // the throwing instruction and whose scopes the exception leaves: made
  // within the `try` it goes to (to the root's exit: every one). A
  // coroutine frame's objects are the frame's (not asked).
  auto CheckLanding = [&](unsigned iBlock, const std::vector<uint8_t> &Before) {
    const CBlock &Block = IR.Blocks[iBlock];
    const auto Target = TargetTry.find(iBlock);
    if (Target == TargetTry.end() || Block.Instructions.empty())
      return;
    const CInstruction &Thrower = Block.Instructions.back();
    llvm::DenseSet<unsigned> Listed;
    for (const CEdge &Edge : Block.Successors)
      if (Edge.Kind == EEdge::Exception && Edge.Block < IR.Blocks.size() &&
          IR.Blocks[Edge.Block].bLanding)
        for (const CInstruction &Made : IR.Blocks[Edge.Block].Instructions)
          if (Made.Op == EOp::Unwound)
            for (const COperand &Place : Made.Operands)
              if (const auto It = ObjectOf.find(Place.Id); It != ObjectOf.end())
                Listed.insert(It->second);
    for (unsigned Object = 0; Object < nObjects; ++Object) {
      if (!bFramePlace[Object] || bFrame[Object] || bParameter[Object])
        continue;
      bool bLeaves = !bKept[Object] && (Before[Object] & Alive);
      if (bLeaves && Target->second) {
        const auto [Source, Ctx] = MadeFor(Object, Thrower.Context);
        // The statements whose objects an exception to it leaves: of a C++
        // `try`, its block; of an `@try`, its body; of an `@finally`, the
        // handlers of its `@try`.
        llvm::SmallVector<const Stmt *, 2> Regions;
        if (const auto *Try = dyn_cast<CXXTryStmt>(Target->second))
          Regions.push_back(Try->getTryBlock());
        else if (const auto *Try = dyn_cast<ObjCAtTryStmt>(Target->second))
          Regions.push_back(Try->getTryBody());
        else if (isa<ObjCAtFinallyStmt>(Target->second))
          // (Its `@try`: the one whose dispatch the IR has.)
          for (const CBlock &Each : IR.Blocks)
            if (const auto *Try =
                    dyn_cast_or_null<ObjCAtTryStmt>(Each.TerminatorStmt);
                Try && Try->getFinallyStmt() == Target->second)
              for (const ObjCAtCatchStmt *Catch : Try->catch_stmts())
                if (!llvm::is_contained(Regions, Catch))
                  Regions.push_back(Catch);
        bLeaves = llvm::any_of(Regions, [&](const Stmt *Region) {
          return isWithin(IR, Context, Source, Ctx, Region);
        });
      }
      if (bLeaves && !Listed.contains(Object))
        Stats.add("a landing that doesn't unwind a place it leaves",
                  Thrower.Anchor, placeIn(IR, Places[Object]));
      if (!bLeaves && Listed.contains(Object))
        Stats.add("a landing that unwinds a place it doesn't leave",
                  Thrower.Anchor, placeIn(IR, Places[Object]));
    }
  };
  // Every block once in order, then those whose start changed; then one
  // pass that reports. Along an edge back into a loop, what the loop makes
  // is made again in the next iteration: what has ended there is not made
  // yet.
  llvm::SmallVector<unsigned, 32> Work;
  for (unsigned Block = nBlocks; Block-- > 0;)
    Work.push_back(Block);
  llvm::BitVector Queued(nBlocks, true);
  while (!Work.empty()) {
    const unsigned Block = Work.pop_back_val();
    Queued.reset(Block);
    if (!Reached[Block])
      continue;
    std::vector<uint8_t> State = In[Block];
    std::vector<uint8_t> Before;
    const auto &Instructions = IR.Blocks[Block].Instructions;
    for (unsigned Index = 0; Index < Instructions.size(); ++Index) {
      // (A throw does nothing it could throw before.)
      if (Index + 1 == Instructions.size() && Instructions[Index].bThrows &&
          Instructions[Index].Op != EOp::Throw)
        Before = State;
      Apply(Instructions[Index], State, false);
    }
    for (const CEdge &Edge : IR.Blocks[Block].Successors) {
      if (Edge.Block >= IR.Blocks.size())
        continue;
      std::vector<uint8_t> Out = State;
      // An exception from the last instruction: before or after what it
      // did.
      if (Edge.Kind == EEdge::Exception && !Before.empty())
        for (unsigned Object = 0; Object < nObjects; ++Object)
          Out[Object] |= Before[Object];
      if (const auto Again = MadeAgain.find({Block, Edge.Block});
          Again != MadeAgain.end())
        for (const unsigned Object : Again->second.set_bits())
          if (Out[Object] & Ended)
            Out[Object] = (Out[Object] & ~Ended) | Unmade;
      bool bChanged = false;
      if (!Reached[Edge.Block]) {
        Reached[Edge.Block] = true;
        In[Edge.Block] = Out;
        bChanged = true;
      } else
        for (unsigned Object = 0; Object < nObjects; ++Object)
          if ((In[Edge.Block][Object] | Out[Object]) !=
              In[Edge.Block][Object]) {
            In[Edge.Block][Object] |= Out[Object];
            bChanged = true;
          }
      if (bChanged && !Queued.test(Edge.Block)) {
        Queued.set(Edge.Block);
        Work.push_back(Edge.Block);
      }
    }
  }
  for (unsigned Block = 0; Block < nBlocks; ++Block) {
    if (!Reached[Block])
      continue;
    std::vector<uint8_t> State = In[Block];
    const auto &Instructions = IR.Blocks[Block].Instructions;
    for (unsigned Index = 0; Index < Instructions.size(); ++Index) {
      if (Index + 1 == Instructions.size() && Instructions[Index].bThrows)
        CheckLanding(Block, State);
      Apply(Instructions[Index], State, true);
    }
    const ETerminator Terminator = IR.Blocks[Block].Terminator;
    if (Terminator != ETerminator::Return && Terminator != ETerminator::Unwind)
      continue;
    for (unsigned Object = 0; Object < nObjects; ++Object) {
      if (!MustEnd[Object] || bKept[Object] || !(State[Object] & Alive))
        continue;
      // A frame's object leaves with the frame.
      if (bFrame[Object] && Terminator == ETerminator::Unwind)
        continue;
      Stats.add("never ends",
                MadeAt[Object].first ? MadeAt[Object].first->getBeginLoc()
                                     : SourceLocation(),
                placeIn(IR, Places[Object]));
    }
  }
}

} // namespace clang::tidy::malterlib::flow
