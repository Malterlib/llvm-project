//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "LocalHolder.h"
#include "ASTSnapshot.h"
#include "ActorAnnotations.h"
#include "AnnotationVerifier.h"
#include "ClosureBindings.h"
#include "CoroutineUtils.h"
#include "FlowLowering.h"
#include "FlowRules.h"
#include "LocalEntries.h"
#include "NamingUtils.h"
#include "OncePerTypeVisitor.h"
#include "RunsToCompletion.h"
#include "StorageModel.h"
#include "clang/AST/DeclObjC.h"
#include "clang/AST/ExprCXX.h"
#include "clang/AST/ExprObjC.h"
#include "clang/AST/ParentMap.h"
#include "clang/AST/ParentMapContext.h"
#include "clang/AST/StmtCXX.h"
#include "clang/Analysis/CFG.h"
#include "clang/Basic/Builtins.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/ScopeExit.h"
#include "llvm/ADT/SetVector.h"
#include <deque>
#include <map>

namespace clang::tidy::malterlib {

using namespace flow;

/// Whether the assignment \p Assign, a copy or a move, replaces what its object
/// held, by its declaration: `DMibReplacesHeldValue`, or one the compiler makes
/// of such.
static bool replacedByDeclaration(const CXXMethodDecl *Assign);
static bool declaredCopy(const CXXMethodDecl *Copy);

static const VarDecl *variableBehind(const Expr *Place, bool bUndeclared);

namespace {

/// What a class does with what its functions are given to keep (keptBy).
struct CKeptBy {
  /// The members that are bound to it, or given it or something made from it.
  llvm::SmallPtrSet<const FieldDecl *, 4> Bound;
  /// The types of what is given where that can't be followed, with the class of
  /// the function that is: every member of it or of a base of it that can refer
  /// to or hold one can have it.
  llvm::SmallVector<std::pair<QualType, const CXXRecordDecl *>, 2> Lost;
};

/// The functions in which the walk of what a result holds was given up
/// (CHolderWalk::gaveUp).
struct CTooLarge {
  llvm::SetVector<const Decl *> Functions;
};

/// Of the types and locals asked about, what was told.
struct CLocalHolders {
  /// The kinds of what is asked (EHolds).
  static constexpr unsigned HoldsCount = static_cast<unsigned>(EHolds::Count);
  /// Of each parameter asked, whether it stays the function that it was given
  /// (staysGiven).
  llvm::DenseMap<const ParmVarDecl *, bool> StaysGiven;
  /// Of the owners asked by ownedStaysLocal.
  llvm::DenseMap<const VarDecl *, bool> OwnedStays;
  /// The names written in a block of a variable declared outside it.
  llvm::DenseSet<const DeclRefExpr *> InBlocks;
  /// Those of them whose block is in a closure that is made where the variable is.
  llvm::DenseSet<const DeclRefExpr *> InBlocksOfClosures;
  /// What each function ends by hand (endedByHand).
  llvm::DenseMap<const Decl *, std::vector<const Expr *>> Ended;
  /// The flow graph of the last body asked (givenReaches), with where each
  /// statement is in it.
  struct CFlowOfBody {
    const Decl *Of = nullptr;
    std::unique_ptr<CFG> pGraph;
    /// Whether it calls a function that can return twice (setjmp): the graph
    /// has no way back to that call.
    bool bReturnsTwice = false;
    llvm::DenseMap<const Stmt *, std::pair<const CFGBlock *, unsigned>> At;
    /// Where each block declares a variable, in order.
    llvm::DenseMap<const CFGBlock *,
                   llvm::SmallVector<std::pair<unsigned, const DeclStmt *>, 2>>
        Declares;
  } Flow;
  llvm::DenseMap<const void *, bool> CanHoldKept;
  llvm::DenseMap<const void *, bool> CanHoldOfResult;
  /// The names of each holder whose use stays whatever the holder is given and
  /// when: asked once, not for each closure a holder is given (by EHolds).
  llvm::DenseSet<const DeclRefExpr *> Harmless[HoldsCount];
  /// The holders all of whose names are remembered so.
  llvm::DenseSet<const VarDecl *> AllHarmless[HoldsCount];
  /// Those whose use is a way out that is over when it returns, whatever else is
  /// asked: only the order counts (CHolderWalk::over).
  llvm::DenseSet<const DeclRefExpr *> OverOnly[HoldsCount];
  /// Of each class, what keeps what it is given (keptBy).
  std::map<const CXXRecordDecl *, CKeptBy> Keepers;
  llvm::DenseMap<std::pair<const VarDecl *, const Expr *>, bool>
      Stays[HoldsCount];
  /// Of the walks of what a result holds (EHolds::OfResult): the names whose use
  /// stays whatever the holder is given and when, by the holder and what the
  /// name is of it (CHolderWalk::EWhat); last, of those that follow a result
  /// against a local that it refers to (CHolderWalk::bReferred), which stands
  /// for the holder.
  llvm::DenseSet<
      std::pair<std::pair<const DeclRefExpr *, const VarDecl *>, unsigned>>
      HarmlessOfResult[2];
  /// The names that only copy what the holder has into other locals
  /// (CHolderWalk::CopiedInto), by the holder and what the name is, with those
  /// locals, by EHolds: of a local that holds a result, and of any other where
  /// the copy is a result's (DMibResultHoldsCopyOfArgument).
  llvm::DenseMap<
      std::pair<std::pair<const DeclRefExpr *, const VarDecl *>, unsigned>,
      llvm::SmallVector<const VarDecl *, 1>>
      CopiesOfResult[HoldsCount];
  /// Of a holder all of whose names are remembered so, or as Harmless, at least
  /// one of them as a copy: those locals, whatever the order is (by EHolds).
  llvm::DenseMap<std::pair<const VarDecl *, unsigned>,
                 llvm::SmallVector<const VarDecl *, 2>>
      CopiesOfHolder[HoldsCount];
  /// And a name by which it leaves such a local, whatever else is asked: only
  /// the order counts (CHolderWalk::beforeGiven).
  llvm::DenseMap<std::pair<const VarDecl *, unsigned>, const DeclRefExpr *>
      LeavesOfResult;
  /// Of a result's local, a name that copies it into another that lets it leave
  /// or that ends later (resultLeavesByCopy). Not of the same local asked as a
  /// copy of another one: what ends later is told against that one then.
  llvm::DenseMap<const VarDecl *, const DeclRefExpr *> LeavesByCopy;
  /// Of the locals asked, whether nothing but its initializer gives it what it
  /// holds (CEndsFirst::unchanged).
  llvm::DenseMap<const VarDecl *, bool> Unchanged;
  /// Of a local that is given what refers to another one, and by what it is
  /// given (CHolderWalk::EWhat), whether that stays (resultContentStays): each
  /// result put into the local asks the same.
  llvm::DenseMap<
      std::pair<std::pair<const VarDecl *, const VarDecl *>, unsigned>, bool>
      ContentStays;
  /// How many names a function has: how large it is.
  llvm::DenseMap<const Decl *, unsigned> NamesCount;
  /// Of a container, a closure that has a copy of it, or null, and what the view
  /// is of, or null (containerStaysLocal).
  std::map<std::tuple<const VarDecl *, const LambdaExpr *, const VarDecl *,
                      const VarDecl *, bool>,
           bool>
      ContainerStays;
  /// Of each local owner, whether it owns one object all its life
  /// (ownsOneObject).
  llvm::DenseMap<const VarDecl *, bool> OwnsOne;
  llvm::DenseMap<std::pair<const VarDecl *, const CXXRecordDecl *>, bool> Through;
  /// The names of each variable in a body, by its function, method or block.
  llvm::DenseMap<
      const Decl *,
      std::shared_ptr<llvm::DenseMap<
          const VarDecl *, llvm::SmallVector<const DeclRefExpr *, 4>>>>
      Names;
};

using CNames =
    llvm::DenseMap<const VarDecl *, llvm::SmallVector<const DeclRefExpr *, 4>>;

/// Whether an object of \p Type can hold a closure or a view it was given to
/// keep: a pointer (not to a number or a function), a closure, a class that
/// can be called, one with a borrowed part, or with a member, a base, an
/// element or an owned object that can. Not a number, a string, or another
/// value all its own.
bool canHoldKept(QualType Type, const ASTContext &Context,
                 llvm::SmallPtrSetImpl<const CXXRecordDecl *> &Seen) {
  if (Type.isNull())
    return true;
  if (stackNearlyExhausted())
    return withStack([&] { return canHoldKept(Type, Context, Seen); });
  Type = Type.getNonReferenceType().getCanonicalType();
  while (const ArrayType *Array = Type->getAsArrayTypeUnsafe())
    Type = Array->getElementType().getCanonicalType();
  if (const auto *Atomic = Type->getAs<AtomicType>())
    Type = Atomic->getValueType().getCanonicalType();
  if (Type->isPointerType()) {
    const QualType Pointee = Type->getPointeeType();
    return !Pointee->isFunctionType() &&
           !Pointee->isIntegralOrEnumerationType() &&
           !Pointee->isFloatingType();
  }
  if (Type->isBlockPointerType())
    return true;
  const CXXRecordDecl *Record = Type->getAsCXXRecordDecl();
  if (!Record)
    return false;
  if (!Record->hasDefinition() || Record->isLambda())
    return true;
  Record = Record->getDefinition();
  if (!Seen.insert(Record).second)
    return false;
  if (llvm::any_of(Record->methods(), [](const CXXMethodDecl *Method) {
        return Method->getOverloadedOperator() == OO_Call;
      }))
    return true;
  if (canReferBack(Type, Context) && !isIndependentType(Type, Context))
    return true;
  auto Argument = [&](const TemplateArgument &Each) {
    return Each.getKind() == TemplateArgument::Type &&
           (Each.getAsType()->isRecordType() ||
            Each.getAsType()->isPointerType()) &&
           canHoldKept(Each.getAsType(), Context, Seen);
  };
  if (const auto *Specialization =
          dyn_cast<ClassTemplateSpecializationDecl>(Record))
    for (const TemplateArgument &Each :
         Specialization->getTemplateArgs().asArray()) {
      if (Argument(Each))
        return true;
      if (Each.getKind() == TemplateArgument::Pack &&
          llvm::any_of(Each.pack_elements(), Argument))
        return true;
    }
  for (const FieldDecl *Field : Record->fields()) {
    // (What it owns: by what it points to.)
    const QualType Held = Field->getType();
    if (Held->isPointerType() && Held->getPointeeType()->isRecordType()
            ? canHoldKept(Held->getPointeeType(), Context, Seen)
            : !Held->isPointerType() && canHoldKept(Held, Context, Seen))
      return true;
  }
  return llvm::any_of(Record->bases(), [&](const CXXBaseSpecifier &Base) {
    return canHoldKept(Base.getType(), Context, Seen);
  });
}

bool canHoldKept(QualType Type, const ASTContext &Context);

/// Whether an object of \p Type can hold what the result it is of holds by
/// declaration, a closure or a view. What it is at run time isn't what its type
/// says: a class that can be a base of what is there can hold it. The closed
/// list of what can't: a number, an enumerator, a pointer to such, to a
/// function or to a member, a value that is a string or a buffer of its own,
/// and a class of nothing but these that is no interface.
bool canHoldOfResult(QualType Type, const ASTContext &Context,
                     llvm::SmallPtrSetImpl<const CXXRecordDecl *> &Seen,
                     bool bPointee = false) {
  if (Type.isNull())
    return true;
  if (stackNearlyExhausted())
    return withStack(
        [&] { return canHoldOfResult(Type, Context, Seen, bPointee); });
  Type = Type.getNonReferenceType().getCanonicalType();
  while (const ArrayType *Array = Type->getAsArrayTypeUnsafe())
    Type = Array->getElementType().getCanonicalType();
  if (const auto *Atomic = Type->getAs<AtomicType>())
    return canHoldOfResult(Atomic->getValueType(), Context, Seen, bPointee);
  if (Type->isVoidType())
    return bPointee;
  if (Type->isArithmeticType() || Type->isEnumeralType() ||
      Type->isNullPtrType() || Type->isMemberPointerType() ||
      Type->isFunctionType() || Type->isVectorType())
    return false;
  if (Type->isPointerType())
    return canHoldOfResult(Type->getPointeeType(), Context, Seen,
                           /*bPointee=*/true);
  const CXXRecordDecl *Record = Type->getAsCXXRecordDecl();
  if (!Record || !Record->hasDefinition() || Record->isLambda())
    return true;
  Record = Record->getDefinition();
  if (isIndependentType(Type, Context)) {
    const EOwnerKind Kind = ownerKindOf(Type, Context);
    if (Kind == EOwnerKind::Buffer || Kind == EOwnerKind::SharedBuffer)
      return false;
  }
  // (Behind a pointer or a reference, or as what an owner is an owner of.)
  if (!Record->isEffectivelyFinal() && (bPointee || Record->isPolymorphic()))
    return true;
  if (canHoldKept(Type, Context))
    return true;
  if (!Seen.insert(Record).second)
    return false;
  if (const auto *Specialization =
          dyn_cast<ClassTemplateSpecializationDecl>(Record)) {
    auto Argument = [&](const TemplateArgument &Each) {
      return Each.getKind() == TemplateArgument::Type &&
             canHoldOfResult(Each.getAsType(), Context, Seen);
    };
    for (const TemplateArgument &Each :
         Specialization->getTemplateArgs().asArray())
      if (Argument(Each) || (Each.getKind() == TemplateArgument::Pack &&
                             llvm::any_of(Each.pack_elements(), Argument)))
        return true;
  }
  return llvm::any_of(Record->fields(),
                      [&](const FieldDecl *Field) {
                        return canHoldOfResult(Field->getType(), Context, Seen);
                      }) ||
         llvm::any_of(Record->bases(), [&](const CXXBaseSpecifier &Base) {
           return canHoldOfResult(Base.getType(), Context, Seen);
         });
}

bool canHoldOfResult(QualType Type, const ASTContext &Context) {
  if (Type.isNull())
    return true;
  const void *Key =
      Type.getNonReferenceType().getCanonicalType().getAsOpaquePtr();
  auto &Known = bodyCache<CLocalHolders>(Context).CanHoldOfResult;
  if (const auto It = Known.find(Key); It != Known.end())
    return It->second;
  llvm::SmallPtrSet<const CXXRecordDecl *, 8> Seen;
  const bool bCan = canHoldOfResult(Type, Context, Seen);
  Known[Key] = bCan;
  return bCan;
}

bool canHoldKept(QualType Type, const ASTContext &Context) {
  if (Type.isNull())
    return true;
  const void *Key =
      Type.getNonReferenceType().getCanonicalType().getAsOpaquePtr();
  auto &Known = bodyCache<CLocalHolders>(Context).CanHoldKept;
  if (const auto It = Known.find(Key); It != Known.end())
    return It->second;
  llvm::SmallPtrSet<const CXXRecordDecl *, 8> Seen;
  const bool bCan = canHoldKept(Type, Context, Seen);
  bodyCache<CLocalHolders>(Context).CanHoldKept[Key] = bCan;
  return bCan;
}

/// The names of the variables in a body, each closure's body once: of a
/// generic lambda its specializations' (the pattern's when it has none).
struct CNamesVisitor : TCVisitOnce<CNamesVisitor> {
  CNames *Names;
  /// The names written in a block of a variable declared outside it.
  llvm::DenseSet<const DeclRefExpr *> *InBlocks;
  llvm::DenseSet<const DeclRefExpr *> *InBlocksOfClosures;
  const BlockDecl *Block = nullptr;
  bool shouldVisitImplicitCode() const { return true; }
  bool TraverseBlockDecl(BlockDecl *D) {
    const BlockDecl *const Outer = std::exchange(Block, D);
    const bool bGoOn = TCVisitOnce<CNamesVisitor>::TraverseBlockDecl(D);
    Block = Outer;
    return bGoOn;
  }
  bool TraverseLambdaExpr(LambdaExpr *E) {
    for (unsigned i = 0; i < E->capture_size(); ++i) {
      const LambdaCapture *Capture = E->capture_begin() + i;
      if (E->isInitCapture(Capture)) {
        if (!TraverseDecl(Capture->getCapturedVar()))
          return false;
      } else if (Expr *Init = E->capture_init_begin()[i];
                 Init && !TraverseStmt(Init))
        return false;
    }
    bool bWalked = false;
    if (const FunctionTemplateDecl *Generic = E->getDependentCallOperator())
      for (const FunctionDecl *Each : snapshotOf(Generic->specializations()))
        if (Stmt *Body = Each->getBody()) {
          bWalked = true;
          if (!TraverseStmt(Body))
            return false;
        }
    const CXXMethodDecl *Operator = E->getCallOperator();
    return bWalked || !Operator || !Operator->getBody() ||
           TraverseStmt(Operator->getBody());
  }
  bool VisitDeclRefExpr(DeclRefExpr *E) {
    const auto *Variable = dyn_cast<VarDecl>(E->getDecl());
    if (const auto *Binding = dyn_cast<BindingDecl>(E->getDecl()))
      Variable = dyn_cast_or_null<VarDecl>(Binding->getDecomposedDecl());
    if (Variable && Variable->hasLocalStorage()) {
      (*Names)[Variable].push_back(E);
      if (Block && !Block->Encloses(Variable->getDeclContext())) {
        InBlocks->insert(E);
        for (const DeclContext *Around = Block->getParent();
             Around && !Around->Encloses(Variable->getDeclContext());
             Around = Around->getParent())
          if (const auto *Method = dyn_cast<CXXMethodDecl>(Around);
              Method && Method->getParent()->isLambda()) {
            InBlocksOfClosures->insert(E);
            break;
          }
      }
    }
    return true;
  }
};

/// The body \p Around is in: of the function that is no lambda's call operator,
/// or the outermost lambda's; or that of an Objective-C method, or of a block
/// that is in neither.
const Decl *bodyAround(const DeclContext *Around) {
  const Decl *Outermost = nullptr;
  for (; Around; Around = Around->getParent()) {
    if (isa<ObjCMethodDecl>(Around))
      return cast<Decl>(Around);
    if (isa<BlockDecl>(Around))
      Outermost = cast<Decl>(Around);
    else if (const auto *Function = dyn_cast<FunctionDecl>(Around)) {
      const auto *Method = dyn_cast<CXXMethodDecl>(Function);
      if (!Method || !Method->getParent()->isLambda())
        return Function;
      Outermost = Function;
    }
  }
  return Outermost;
}

std::shared_ptr<CNames> namesIn(const Decl *Function, ASTContext &Context) {
  if (!Function || !Function->getBody())
    return nullptr;
  auto &Known = bodyCache<CLocalHolders>(Context).Names;
  if (const auto It = Known.find(Function); It != Known.end())
    return It->second;
  auto pNames = std::make_shared<CNames>();
  CNamesVisitor Visitor;
  Visitor.Names = pNames.get();
  Visitor.InBlocks = &bodyCache<CLocalHolders>(Context).InBlocks;
  Visitor.InBlocksOfClosures =
      &bodyCache<CLocalHolders>(Context).InBlocksOfClosures;
  Visitor.TraverseStmt(Function->getBody());
  if (const auto *Constructor = dyn_cast<CXXConstructorDecl>(Function))
    for (const CXXCtorInitializer *Initializer : Constructor->inits())
      if (Expr *Init = Initializer->getInit())
        Visitor.TraverseStmt(Init);
  unsigned nNames = 0;
  for (const auto &Each : *pNames)
    nNames += Each.second.size();
  bodyCache<CLocalHolders>(Context).Names[Function] = pNames;
  bodyCache<CLocalHolders>(Context).NamesCount[Function] = nNames;
  return pNames;
}

std::shared_ptr<CNames> namesAround(const VarDecl *Variable,
                                    ASTContext &Context) {
  return namesIn(bodyAround(Variable->getDeclContext()), Context);
}

/// Whether \p Name is only read, or captured by reference (its names in the
/// closure's body are its own).
bool onlyRead(const DeclRefExpr *Name, ASTContext &Context) {
  const Expr *Below = Name;
  for (int Depth = 0; Depth < 8; ++Depth) {
    const auto Parents = parentsOf(Context, *Below);
    if (Parents.size() != 1)
      return false;
    const auto *Parent = Parents[0].get<Expr>();
    if (const auto *Cast = dyn_cast_or_null<ImplicitCastExpr>(Parent);
        Cast && Cast->getCastKind() == CK_LValueToRValue)
      return true;
    if (isa_and_nonnull<LambdaExpr>(Parent))
      return true;
    if (!isa_and_nonnull<ParenExpr>(Parent))
      return false;
    Below = Parent;
  }
  return false;
}

/// \p E without what only wraps it: parentheses, temporaries, and implicit
/// conversions that load nothing. \p bLoaded: whether \p E is the value
/// loaded from what is given back.
const Expr *unwrapped(const Expr *E, bool &bLoaded) {
  bLoaded = false;
  while (E) {
    if (const auto *Paren = dyn_cast<ParenExpr>(E))
      E = Paren->getSubExpr();
    else if (const auto *Full = dyn_cast<FullExpr>(E))
      E = Full->getSubExpr();
    else if (const auto *Temporary = dyn_cast<MaterializeTemporaryExpr>(E))
      E = Temporary->getSubExpr();
    else if (const auto *Bind = dyn_cast<CXXBindTemporaryExpr>(E))
      E = Bind->getSubExpr();
    else if (const auto *Cast = dyn_cast<ImplicitCastExpr>(E);
             Cast && !bLoaded) {
      bLoaded = Cast->getCastKind() == CK_LValueToRValue;
      E = Cast->getSubExpr();
    } else
      return E;
  }
  return E;
}

const VarDecl *objectNamedBy(const Expr *Object, ASTContext &Context) {
  for (unsigned Depth = 0; Object && Depth < 24; ++Depth) {
    bool bLoaded;
    Object = unwrapped(Object, bLoaded);
    const auto *Named = dyn_cast_or_null<DeclRefExpr>(Object);
    if (!Named) {
      // (What a pointer that is loaded from an object points to isn't in that
      // object: an element of an array of pointers, a pointer member.)
      if (!Object || bLoaded)
        return nullptr;
      if (const auto *Operator = dyn_cast<UnaryOperator>(Object)) {
        if (Operator->getOpcode() != UO_AddrOf &&
            Operator->getOpcode() != UO_Deref)
          return nullptr;
        Object = Operator->getSubExpr();
        continue;
      }
      if (const auto *Member = dyn_cast<MemberExpr>(Object)) {
        // (Nor what a reference member refers to.)
        const auto *Field = dyn_cast<FieldDecl>(Member->getMemberDecl());
        if (!Field || Field->getType()->isReferenceType())
          return nullptr;
        Object = Member->getBase();
        continue;
      }
      if (const auto *Element = dyn_cast<ArraySubscriptExpr>(Object)) {
        Object = Element->getBase();
        continue;
      }
      return nullptr;
    }
    const auto *Variable = dyn_cast<VarDecl>(Named->getDecl());
    if (!Variable || !Variable->hasLocalStorage())
      return nullptr;
    // Another name: a reference, or the value of a pointer that always points
    // where its initializer does.
    if (!Variable->getType()->isReferenceType() && !bLoaded)
      return Variable;
    if (isa<ParmVarDecl>(Variable) || !Variable->getInit())
      return nullptr;
    if (!Variable->getType()->isReferenceType()) {
      const auto pNames = namesAround(Variable, Context);
      if (!pNames)
        return nullptr;
      if (const auto It = pNames->find(Variable);
          It != pNames->end() &&
          !llvm::all_of(It->second, [&](const DeclRefExpr *Name) {
            return onlyRead(Name, Context);
          }))
        return nullptr;
    } else if (bLoaded) {
      // (A pointer read through a reference to its slot: which value it has
      // isn't told.)
      return nullptr;
    }
    Object = Variable->getInit();
  }
  return nullptr;
}

/// The body \p At is written in: the innermost closure's call operator or
/// block, or \p Outermost.
const Decl *bodyOf(const Expr *At, const Decl *Outermost, ASTContext &Context) {
  DynTypedNode Node = DynTypedNode::create(*At);
  for (int Depth = 0; Depth < 1024; ++Depth) {
    const auto Parents = parentsOf(Context, Node);
    if (Parents.empty())
      return nullptr;
    Node = Parents[0];
    if (const auto *Lambda = Node.get<LambdaExpr>())
      return Lambda->getCallOperator();
    const auto *Written = Node.get<Decl>();
    if (!isa_and_nonnull<FunctionDecl, ObjCMethodDecl, BlockDecl>(Written))
      continue;
    if (Written->getCanonicalDecl() == Outermost->getCanonicalDecl())
      return Outermost;
    return isa<BlockDecl>(Written) ? Written : nullptr;
  }
  return nullptr;
}

/// Whether \p Call can return twice: a function declared `returns_twice`, a
/// builtin that is (`setjmp`).
bool returnsTwice(const CallExpr *Call, const ASTContext &Context) {
  const FunctionDecl *Callee = Call->getDirectCallee();
  if (!Callee)
    return false;
  const unsigned Builtin = Callee->getBuiltinID();
  return Callee->hasAttr<ReturnsTwiceAttr>() ||
         (Builtin && Context.BuiltinInfo.isReturnsTwice(Builtin));
}

/// Whether what \p Holder is given at \p Given can be in it when \p Use is
/// evaluated: \p Use's full expression can run after it, on some way of the
/// body's flow that doesn't make the holder anew. Asked of clang's flow graph
/// (buildGraph, the one a function is lowered from): whether a closure is in
/// place decides how its maker is lowered, so the lowered form can't be asked.
/// True when it can't be told: another body (a closure can run at any time
/// after it is made, and more than once), no graph, or a body that calls a
/// function that can return twice.
bool givenReaches(const Expr *Given, const Expr *Use, const VarDecl *Holder,
                  ASTContext &Context) {
  const Decl *Outermost = bodyAround(Holder->getDeclContext());
  if (!Outermost)
    return true;
  const Decl *Body = bodyOf(Given, Outermost, Context);
  if (!Body || bodyOf(Use, Outermost, Context) != Body ||
      dyn_cast<Decl>(Holder->getDeclContext()) != Body)
    return true;
  auto &Flow = bodyCache<CLocalHolders>(Context).Flow;
  if (Flow.Of != Body) {
    CFG::BuildOptions Options;
    Options.setAllAlwaysAdd();
    Options.AddImplicitDtors = true;
    Options.AddTemporaryDtors = true;
    Options.OmitRepeatedSharedTemporaryDtors = true;
    auto pGraph = buildGraph(Body, Body->getBody(), Context, Options);
    if (pGraph)
      addExceptionEdges(*pGraph, Context);
    Flow.Of = Body;
    Flow.At.clear();
    Flow.Declares.clear();
    Flow.pGraph = std::move(pGraph);
    Flow.bReturnsTwice = false;
    if (Flow.pGraph)
      for (const CFGBlock *Block : *Flow.pGraph) {
        unsigned Index = 0;
        for (const CFGElement &Element : *Block) {
          if (const auto Statement = Element.getAs<CFGStmt>()) {
            Flow.At.try_emplace(Statement->getStmt(),
                                std::pair{Block, Index});
            if (const auto *Declared = dyn_cast<DeclStmt>(Statement->getStmt()))
              Flow.Declares[Block].push_back({Index, Declared});
            if (const auto *Call = dyn_cast<CallExpr>(Statement->getStmt()))
              Flow.bReturnsTwice |= returnsTwice(Call, Context);
          }
          ++Index;
        }
      }
  }
  if (!Flow.pGraph || Flow.bReturnsTwice)
    return true;
  const auto From = Flow.At.find(Given);
  if (From == Flow.At.end())
    return true;
  // The end of the full expression (or the declaration) the use is in.
  std::optional<std::pair<const CFGBlock *, unsigned>> To;
  DynTypedNode Node = DynTypedNode::create(*Use);
  for (int Depth = 0; Depth < 1024; ++Depth) {
    const auto *Statement = Node.get<Stmt>();
    if (Statement)
      if (const auto At = Flow.At.find(Statement); At != Flow.At.end())
        To = At->second;
    if (Statement && !isa<Expr>(Statement))
      break;
    const auto Parents = parentsOf(Context, Node);
    if (Parents.empty())
      break;
    Node = Parents[0];
  }
  if (!To)
    return true;
  // Where a block makes the holder anew, or its size.
  auto Anew = [&](const CFGBlock *Block, unsigned First) {
    if (const auto It = Flow.Declares.find(Block); It != Flow.Declares.end())
      for (const auto &[Index, Declared] : It->second)
        if (Index >= First && llvm::is_contained(Declared->decls(), Holder))
          return Index;
    return ~0u;
  };
  // (Given in the holder's own initializer, the holder is made with it: its
  // declaration, which comes after, doesn't make it anew.)
  bool bMadeWith = false;
  Node = DynTypedNode::create(*Given);
  for (int Depth = 0; Depth < 1024 && !bMadeWith; ++Depth) {
    const auto Parents = parentsOf(Context, Node);
    if (Parents.empty())
      break;
    Node = Parents[0];
    bMadeWith = Node.get<VarDecl>() == Holder;
    if (Node.get<Stmt>() && !Node.get<Expr>())
      break;
  }
  struct CFrom {
    const CFGBlock *Block;
    unsigned First;
    bool bMaking;
  };
  llvm::SmallVector<CFrom, 16> Work{
      {From->second.first, From->second.second, bMadeWith}};
  llvm::SmallPtrSet<const CFGBlock *, 16> Entered[2];
  while (!Work.empty()) {
    const CFrom Each = Work.pop_back_val();
    const unsigned End = Anew(Each.Block, Each.First);
    if (To->first == Each.Block && To->second >= Each.First && To->second < End)
      return true;
    if (End != ~0u) {
      if (Each.bMaking)
        Work.push_back({Each.Block, End + 1, false});
      continue;
    }
    for (const CFGBlock::AdjacentBlock &Next : Each.Block->succs())
      if (const CFGBlock *Successor = Next.getReachableBlock();
          Successor && Entered[Each.bMaking].insert(Successor).second)
        Work.push_back({Successor, 0, Each.bMaking});
  }
  return false;
}

} // namespace
static bool sharesNothing(QualType Type, const ASTContext &Context);

/// holderEndsBefore, of what a result holds (DMibResultHoldsCopyOfArgument): a
/// closure's parameter ends with the call, after every local of that call, one
/// of a closure in it too.
bool endsBeforeOfResult(const VarDecl *Holder, const ValueDecl *Name,
                               ASTContext &Context) {
  if (const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(Name);
      Parameter && Holder && Holder != Name)
    if (const auto *Of = dyn_cast<CXXMethodDecl>(Parameter->getDeclContext());
        Of && isLambdaFunction(Of)) {
      if (!Holder->hasLocalStorage())
        return false;
      for (const DeclContext *Within = Holder->getDeclContext(); Within;
           Within = Within->getParent())
        if (Within == Of)
          return !isa<ParmVarDecl>(Holder) || Holder->getDeclContext() != Of;
      return false;
    }
  return holderEndsBefore(Holder, Name, Context);
}
namespace {

/// The walk of holderStaysLocal.
struct CHolderWalk {
  ASTContext &Context;
  const VarDecl *Holder;
  const EHolds Holds;
  std::shared_ptr<CNames> pNames;
  /// The function that is walked.
  const Decl *Function;
  /// The other locals it is assigned to, whatever their scope (null: one that
  /// ends later is a way out).
  llvm::SmallVectorImpl<const VarDecl *> *CopiedInto = nullptr;
  /// What an expression is of the holder.
  enum class EWhat : uint8_t {
    /// A glvalue of it or of a part of it.
    Object,
    /// A pointer to it or to a part of it.
    Address,
    /// A value read or copied out of it (or a glvalue of what holds one):
    /// may be what it was given to keep.
    Content,
    /// A plain object or an array, or a pointer to one, that holds its address
    /// (holdingStaysIn).
    Holding,
  };
  llvm::DenseSet<std::pair<const VarDecl *, uint8_t>> Followed;
  /// The local pointers that are given the address of a local that keeps what
  /// the holder holds (keeperPointedTo).
  llvm::SmallPtrSet<const VarDecl *, 2> PointsToKeeper;
  /// What was added to Followed, in order.
  llvm::SmallVector<std::pair<const VarDecl *, uint8_t>, 8> FollowedOrder;
  /// Of the walks of the names of one container that is kept (KeepsOf): whether
  /// what each local is given stays, answered once for all of them. Only a final
  /// answer is here: that it leaves, and that it stays once no local that it was
  /// asked with is still being asked (a ring of locals is answered together).
  enum class ESettled : uint8_t { Stays, Leaves, Ends };
  using CSettled =
      llvm::DenseMap<std::pair<const VarDecl *, uint8_t>, ESettled>;
  CSettled *pSettled = nullptr;
  /// With pSettled: where each of FollowedOrder is in it, the first of them that
  /// what is asked now rests on, and how many answers were "leaves".
  llvm::DenseMap<std::pair<const VarDecl *, uint8_t>, size_t> FollowedAt =
      llvm::DenseMap<std::pair<const VarDecl *, uint8_t>, size_t>();
  size_t RestsOn = ~size_t(0);
  unsigned nLeft = 0;
  /// The steps that are left. Of what a result holds (EHolds::OfResult) many for
  /// each name in the function (allowedSteps), so that how large it is decides
  /// nothing: a walk that uses them up all the same is given up, and the function
  /// gets the one report that says so, "too large to verify" (gaveUp,
  /// tooLargeForHolders; DEFINITION-2 0.3.7). That report is the unsafe answer
  /// for the whole function: the walk itself then answers "stays" so that no
  /// statement is reported beside it.
  unsigned nBudget = 20000;
  bool bGaveUp = false;
  /// Whether the name that is asked copies what the holder has into other
  /// locals, and which (CLocalHolders::CopiesOfResult).
  bool bCopiesHere = false;
  /// Whether it was given to a parameter declared
  /// DMibResultHoldsCopyOfArgument on the way.
  bool bIntoResult = false;
  llvm::SmallVector<const VarDecl *, 1> CopiesHere;
  /// Holder is no holder but what the content of a result refers to
  /// (resultContentStays): it is followed like any local when it is given the
  /// content itself.
  bool bReferred = false;
  /// The closures whose results are followed to their calls, in order
  /// (closureResultStays).
  llvm::SmallVector<const LambdaExpr *, 4> ResultsFollowed =
      llvm::SmallVector<const LambdaExpr *, 4>();
  /// What the holder is given to keep (holderStaysLocal), or null.
  const Expr *Since = nullptr;
  /// Of a container (containerStaysLocal), else null: the other locals that are
  /// given the address of a part of it, or are made as a copy of it (true). It
  /// stays when they do.
  llvm::SmallVectorImpl<std::pair<const VarDecl *, bool>> *Linked = nullptr;
  /// Whether a function that declares nothing takes away what it is given
  /// (takenAway); else that is lent to it.
  bool bUntoldLeaves = false;
  /// Beside it, the other locals that what a container holds is put into and that
  /// don't end before it: who asks of a view of one says whether it stays there.
  /// Also a parameter of a closure that is given the container in the same call.
  llvm::SmallVectorImpl<const VarDecl *> *GoesInto = nullptr;
  /// The closure whose copy of the holder is asked (containerStaysLocal), or null:
  /// the holder's names in its body are that copy's, the others another object's.
  const LambdaExpr *CopyOf = nullptr;
  /// The class of the object that the holder, an owner, owns (ownedStaysLocal).
  const CXXRecordDecl *Owned = nullptr;
  /// Whether a part of the holder that is given out leaves too, not only what
  /// the holder holds (usesThatLeave).
  bool bPartsToo = false;
  /// The function that declares that the holder, a parameter of it, keeps its
  /// entries (usesThatGiveOut), or null: what an entry holds may go into the
  /// function's own result, and to what it is given to run.
  const FunctionDecl *KeepsOf = nullptr;
  /// Whether an entry of it is ended by hand: a destructor's call, a delete.
  bool bEnded = false;
  /// The local pointers met by one question of pointsToEntry.
  llvm::SmallPtrSet<const VarDecl *, 4> AskedPointers;
  /// Whether what is followed left by a use that is over when it returns
  /// (over): the only one that counts for nothing before Since.
  bool bOver = false;
  /// Whether an answer since was "stays" only for this question: by the order
  /// (beforeGiven), or where it may be copied to other locals (CopiedInto).
  bool bConditional = false;

  /// The holder leaves by a use that is over when it returns, so what it is
  /// given later doesn't: a recognised swap (EGiven::Swapped), or a copy made
  /// at the call by declaration (copiedAtCall). No other use has an order:
  /// what it is given can keep its address and use it later.
  bool over() {
    bOver = true;
    return false;
  }

  /// Whether a value of \p Type can be what must stay.
  bool carries(QualType Type) const {
    if (Type.isNull() || Type->isDependentType())
      return false;
    if (Type->isVoidType())
      return false;
    if (Holds == EHolds::Ownership) {
      const EOwnerKind Kind = ownerKindOf(Type.getNonReferenceType(), Context);
      return Kind == EOwnerKind::Shared || Kind == EOwnerKind::SharedBuffer ||
             Kind == EOwnerKind::Unique || Kind == EOwnerKind::Buffer;
    }
    // (R271: also a number that an address fits in, R240 (a).)
    if (KeepsOf) {
      const QualType Of(
          Type.getNonReferenceType()->getBaseElementTypeUnsafe(), 0);
      if (Of->isIntegralOrEnumerationType() && !Of->isBooleanType() &&
          !Of->isIncompleteType() &&
          Context.getTypeSize(Of) >= Context.getTypeSize(Context.VoidPtrTy))
        return true;
    }
    if (Holds == EHolds::Parts)
      return !isIndependentType(Type.getNonReferenceType(), Context);
    return Holds == EHolds::OfResult ? canHoldOfResult(Type, Context)
                                     : canHoldKept(Type, Context);
  }

  /// What a value of \p Type made of what is \p What is.
  static EWhat valueOf(EWhat What, QualType Type, bool bGLValue) {
    if (What == EWhat::Content)
      return EWhat::Content;
    if (bGLValue)
      return EWhat::Object;
    return Type->isPointerType() ? EWhat::Address : EWhat::Content;
  }

  /// Whether \p Variable is a parameter of a closure.
  static bool closureParameter(const VarDecl *Variable) {
    const auto *Method = dyn_cast<CXXMethodDecl>(Variable->getDeclContext());
    return isa<ParmVarDecl>(Variable) && Method && Method->getParent()->isLambda();
  }

  /// Whether what \p Variable is given of the holder stays: every name of it.
  bool variableStays(const VarDecl *Variable, EWhat What) {
    if (bReferred)
      return contentStays(Variable, What);
    return namesStay(Variable, What);
  }

  /// variableStays of a walk of a result against what it refers to (bReferred).
  /// The answer is remembered when no other question was open as it was asked:
  /// the walk had followed nothing yet, so all that it took for granted on the
  /// way is this question itself and what was asked for it. One asked within
  /// another can rest on that one, and isn't. (Such a walk has no Since and no
  /// CopiedInto, so nothing else depends on who asks.)
  bool contentStays(const VarDecl *Variable, EWhat What) {
    const std::pair<std::pair<const VarDecl *, const VarDecl *>, unsigned> Key{
        {Variable, Holder}, static_cast<unsigned>(What)};
    {
      auto &Known = bodyCache<CLocalHolders>(Context).ContentStays;
      if (const auto It = Known.find(Key); It != Known.end())
        return It->second;
    }
    const bool bFirst = FollowedOrder.empty() && PointsToKeeper.empty() &&
                        ResultsFollowed.empty();
    const bool bStays = namesStay(Variable, What);
    // (What it found out about pointers counts for the rest of the walk, which
    // an answer that is remembered can't tell.)
    if (bFirst && PointsToKeeper.empty() && !bGaveUp) {
      bodyCache<CLocalHolders>(Context).ContentStays[Key] = bStays;
      // (All that was asked for it is answered: what is asked next is the
      // first question again.)
      Followed.clear();
      FollowedOrder.clear();
    }
    return bStays;
  }

  bool namesStay(const VarDecl *Variable, EWhat What) {
    if (!Variable->hasLocalStorage())
      return false;
    if (Variable == Holder && What != EWhat::Object && !bReferred)
      return true;
    // (When these end is left open below, by what this walk found: an answer
    // that rests on it is this walk's only.)
    if (Holds == EHolds::OfResult &&
        (PointsToKeeper.contains(Variable) ||
         (CopiedInto && llvm::is_contained(*CopiedInto, Variable))))
      bConditional = true;
    // (What holds a copy of what it keeps ends no later than it.)
    // (A closure's parameter ends with its call; the function's own, by
    // value, ends after every local, DEFINITION-2 7.5.2a.)
    if (What == EWhat::Content && Variable != Holder &&
        !Variable->isInitCapture() && !closureParameter(Variable) &&
        !(CopiedInto && llvm::is_contained(*CopiedInto, Variable)) &&
        !(isa<ParmVarDecl>(Holder) &&
          !(Holds == EHolds::OfResult && closureParameter(Holder)) &&
          !isa<ParmVarDecl>(Variable)) &&
        !PointsToKeeper.contains(Variable) &&
        !(Linked && endsWithRun(Variable)) &&
        // (Another name of a local that is followed itself.)
        !(Variable->getType()->isReferenceType() &&
          objectNamedBy(Variable->getInit(), Context)) &&
        !(Holds == EHolds::OfResult
              ? endsBeforeOfResult(Variable, Holder, Context)
              : holderEndsBefore(Variable, Holder, Context)))
      return false;
    const std::pair<const VarDecl *, uint8_t> Asked{Variable,
                                                    static_cast<uint8_t>(What)};
    if (pSettled)
      if (const auto Known = pSettled->find(Asked); Known != pSettled->end()) {
        bEnded |= Known->second == ESettled::Ends;
        return Known->second == ESettled::Stays;
      }
    if (!Followed.insert(Asked).second) {
      // (Asked before, or being asked: how isn't known here.)
      bConditional = true;
      if (const auto At = FollowedAt.find(Asked); At != FollowedAt.end())
        RestsOn = std::min(RestsOn, At->second);
      return true;
    }
    const size_t nOwn = FollowedOrder.size();
    FollowedOrder.push_back(Asked);
    if (!pSettled)
      return eachNameStays(Variable, What);
    FollowedAt[Asked] = nOwn;
    const size_t OuterRestsOn = std::exchange(RestsOn, nOwn);
    const unsigned nLeftBefore = nLeft;
    const bool bOuterEnded = std::exchange(bEnded, false);
    const bool bStays = eachNameStays(Variable, What);
    if (!bStays) {
      ++nLeft;
      // (Not where the walk gave up, or by a use that is over when it returns.)
      if (nBudget != 0 && !bOver)
        pSettled->try_emplace(Asked,
                              bEnded ? ESettled::Ends : ESettled::Leaves);
    } else if (RestsOn >= nOwn && nLeft == nLeftBefore)
      for (size_t i = nOwn; i < FollowedOrder.size(); ++i)
        pSettled->try_emplace(FollowedOrder[i], ESettled::Stays);
    bEnded |= bOuterEnded;
    RestsOn = std::min(OuterRestsOn, RestsOn);
    return bStays;
  }

  /// Of variableStays: each name of \p Variable.
  bool eachNameStays(const VarDecl *Variable, EWhat What) {
    const auto It = pNames->find(Variable);
    if (It == pNames->end())
      return true;
    // (Of a local that is given a result, those from where it is given first:
    // what leaves there answers it, and what is before counts for nothing.)
    const llvm::ArrayRef<const DeclRefExpr *> Names = It->second;
    const bool bHolderAlone = CopiedInto && Variable == Holder && !bReferred &&
                              !CopyOf && !KeepsOf && !Linked;
    const bool bResultLocal = Holds == EHolds::OfResult && bHolderAlone;
    const std::pair<const VarDecl *, unsigned> OfHolder{
        Holder, static_cast<unsigned>(What)};
    if (bResultLocal) {
      const auto &Leaves = bodyCache<CLocalHolders>(Context).LeavesOfResult;
      if (const auto At = Leaves.find(OfHolder);
          At != Leaves.end() && !beforeGiven(At->second)) {
        bConditional = true;
        return false;
      }
    }
    const auto CopyInto = [&](llvm::ArrayRef<const VarDecl *> Copies) {
      for (const VarDecl *Each : Copies)
        if (!llvm::is_contained(*CopiedInto, Each))
          CopiedInto->push_back(Each);
    };
    if (bHolderAlone && !bResultLocal) {
      const auto &Copies = bodyCache<CLocalHolders>(Context)
                               .CopiesOfHolder[static_cast<unsigned>(Holds)];
      if (const auto At = Copies.find(OfHolder); At != Copies.end()) {
        bConditional = true;
        CopyInto(At->second);
        return true;
      }
    }
    // (Each name would be found in Harmless, below.)
    const bool bOwnNames = Variable == Holder && !bReferred;
    if (bOwnNames && !KeepsOf && bodyCache<CLocalHolders>(Context)
                                     .AllHarmless[static_cast<unsigned>(Holds)]
                                     .contains(Holder))
      return true;
    size_t nHarmless = 0;
    size_t nRemembered = 0;
    llvm::SmallVector<const VarDecl *, 2> Remembered;
    size_t iFirst = 0;
    if (Holds == EHolds::OfResult && Since && CopiedInto && Variable == Holder) {
      const SourceManager &SM = Context.getSourceManager();
      const SourceLocation Begin = SM.getExpansionLoc(Since->getBeginLoc());
      iFirst = llvm::partition_point(Names,
                                     [&](const DeclRefExpr *Name) {
                                       return SM.isBeforeInTranslationUnit(
                                           SM.getExpansionLoc(
                                               Name->getLocation()),
                                           Begin);
                                     }) -
               Names.begin();
    }
    auto Stay = [&](const DeclRefExpr *Name) {
      const bool bOwnName = Variable == Holder && !bReferred;
      const std::pair<std::pair<const DeclRefExpr *, const VarDecl *>, unsigned>
          OfResult{{Name, Holder}, static_cast<unsigned>(What)};
      if (Holds == EHolds::OfResult && bodyCache<CLocalHolders>(Context)
                                           .HarmlessOfResult[bReferred ? 1 : 0]
                                           .contains(OfResult))
        return true;
      if (bHolderAlone) {
        const auto &Copies = bodyCache<CLocalHolders>(Context)
                                 .CopiesOfResult[static_cast<unsigned>(Holds)];
        if (const auto At = Copies.find(OfResult); At != Copies.end()) {
          bConditional = true;
          CopyInto(At->second);
          ++nRemembered;
          for (const VarDecl *Each : At->second)
            if (!llvm::is_contained(Remembered, Each))
              Remembered.push_back(Each);
          return true;
        }
      }
      if (bOwnName && CopyOf && !writtenIn(Name, CopyOf->getBody(), Context))
        return true;
      // (A block leaves, always: DEFINITION-2 3.4.5. The holder itself is copied
      // into it, which its copy shows, but not in a closure that names it; another
      // name of it, or the address of a `__block` variable, goes with it.)
      if ((!bOwnName || Variable->hasAttr<BlocksAttr>() ||
           bodyCache<CLocalHolders>(Context).InBlocksOfClosures.contains(Name)) &&
          bodyCache<CLocalHolders>(Context).InBlocks.contains(Name))
        return false;
      const unsigned iHolds = static_cast<unsigned>(Holds);
      if (bOwnName && !KeepsOf &&
          bodyCache<CLocalHolders>(Context).Harmless[iHolds].contains(Name)) {
        ++nHarmless;
        ++nRemembered;
        return true;
      }
      if (bOwnName && !CopiedInto && !KeepsOf &&
          bodyCache<CLocalHolders>(Context).OverOnly[iHolds].contains(Name)) {
        bConditional = true;
        return beforeGiven(Name);
      }
      const bool bOuterConditional = bConditional;
      bConditional = false;
      llvm::SmallVector<const VarDecl *, 1> OuterCopies;
      std::swap(OuterCopies, CopiesHere);
      const bool bOuterCopies = std::exchange(bCopiesHere, false);
      const bool bOuterIntoResult = std::exchange(bIntoResult, false);
      const llvm::scope_exit Restore([&] {
        std::swap(OuterCopies, CopiesHere);
        bCopiesHere = bOuterCopies;
        bIntoResult = bOuterIntoResult;
      });
      // (A name of a reference or pointer to the holder: the object it
      // refers to; the pointer variable itself, whose value is the address.)
      // (What leaves by a use that is over before it was given to it isn't
      // it.)
      bOver = false;
      const size_t nFollowed = FollowedOrder.size();
      const size_t nCopied = CopiedInto ? CopiedInto->size() : 0;
      const size_t nResults = ResultsFollowed.size();
      const size_t nPointing = PointsToKeeper.size();
      if (stays(Name, What)) {
        bOver = false;
        if (Holds == EHolds::OfResult && !bConditional && !bCopiesHere &&
            PointsToKeeper.size() == nPointing)
          bodyCache<CLocalHolders>(Context)
              .HarmlessOfResult[bReferred ? 1 : 0]
              .insert(OfResult);
        if (bHolderAlone && bCopiesHere && !bConditional &&
            PointsToKeeper.size() == nPointing)
          bodyCache<CLocalHolders>(Context)
              .CopiesOfResult[iHolds][OfResult] = CopiesHere;
        bConditional |= bCopiesHere;
        // (What is asked of a container isn't told of any holder.)
        if (bOwnName && !bConditional && !Linked && !KeepsOf)
          bodyCache<CLocalHolders>(Context).Harmless[iHolds].insert(Name);
        bConditional |= bOuterConditional;
        return true;
      }
      if (bResultLocal && !bConditional && !bCopiesHere && !bGaveUp &&
          PointsToKeeper.size() == nPointing)
        bodyCache<CLocalHolders>(Context).LeavesOfResult[OfHolder] = Name;
      if (bOwnName && bOver && !bConditional && !CopiedInto && !KeepsOf)
        bodyCache<CLocalHolders>(Context).OverOnly[iHolds].insert(Name);
      bConditional = true;
      const bool bBefore = bOver && beforeGiven(Name);
      bOver = false;
      if (!bBefore)
        return false;
      // (What was asked for it, with an answer that doesn't count, is asked
      // anew for a use after it.)
      while (FollowedOrder.size() > nFollowed) {
        FollowedAt.erase(FollowedOrder.back());
        Followed.erase(FollowedOrder.pop_back_val());
      }
      ResultsFollowed.truncate(nResults);
      if (CopiedInto)
        CopiedInto->truncate(nCopied);
      return true;
    };
    const bool bStays = llvm::all_of(Names.drop_front(iFirst), Stay) &&
                        llvm::all_of(Names.take_front(iFirst), Stay);
    // (Each answered by what doesn't depend on the order, nor on this walk.)
    if (bStays && bHolderAlone && !bResultLocal && !Remembered.empty() &&
        nRemembered == Names.size())
      bodyCache<CLocalHolders>(Context)
          .CopiesOfHolder[static_cast<unsigned>(Holds)][OfHolder] = Remembered;
    if (nHarmless == Names.size())
      bodyCache<CLocalHolders>(Context)
          .AllHarmless[static_cast<unsigned>(Holds)]
          .insert(Holder);
    return bStays;
  }

  /// Whether \p E can be evaluated more than once for one holder: it is in a
  /// loop, below a label or in a closure that the holder is declared around.
  bool madeAgain(const Expr *E) const {
    DynTypedNode Node = DynTypedNode::create(*E);
    for (int Depth = 0; Depth < 1024; ++Depth) {
      if (Node.get<ForStmt>() || Node.get<WhileStmt>() || Node.get<DoStmt>() ||
          Node.get<CXXForRangeStmt>() || Node.get<LabelStmt>() ||
          Node.get<LambdaExpr>() || Node.get<BlockExpr>())
        return true;
      if (const auto *Block = Node.get<CompoundStmt>())
        if (llvm::any_of(Block->body(), [&](const Stmt *Each) {
              const auto *Declares = dyn_cast<DeclStmt>(Each);
              return Declares &&
                     llvm::is_contained(Declares->decls(), Holder);
            }))
          // (A label in the holder's own block can be gone back to.)
          return llvm::any_of(Block->body(), [](const Stmt *Each) {
            return isa<LabelStmt>(Each);
          });
      const auto Parents = parentsOf(Context, Node);
      if (Parents.empty())
        return true;
      Node = Parents[0];
    }
    return true;
  }

  /// Whether \p E is written in \p Around.
  bool within(const Expr *E, const Expr *Around) const {
    DynTypedNode Node = DynTypedNode::create(*E);
    for (int Depth = 0; Depth < 1024; ++Depth) {
      if (Node.get<Expr>() == Around)
        return true;
      const auto Parents = parentsOf(Context, Node);
      if (Parents.empty() || !Parents[0].get<Expr>())
        return false;
      Node = Parents[0];
    }
    return false;
  }

  /// What the walk of a result may take in \p Function: a use is some steps from
  /// the end of its statement, by each of the kinds it can be of.
  static unsigned allowedSteps(const Decl *Function, ASTContext &Context) {
    // (For the tests: a limit that a small function reaches.)
    static const char *const Given = getenv("MALTERLIB_HOLDER_STEPS");
    if (unsigned Steps; Given && !llvm::StringRef(Given).getAsInteger(10, Steps))
      return Steps;
    return 20000 +
           256 * bodyCache<CLocalHolders>(Context).NamesCount.lookup(Function);
  }
  /// Whether the walk of a result was given up, which is noted at the function.
  bool gaveUp() const {
    if (Holds != EHolds::OfResult || !bGaveUp)
      return false;
    // (Of a method nobody would hear that: what it holds leaves then.)
    if (!Function)
      return false;
    astCache<CTooLarge>(Context).Functions.insert(Function);
    return true;
  }

  /// Whether what the holder is given at Since can't be in it at \p Use: the
  /// use isn't reachable from there (givenReaches).
  bool beforeGiven(const Expr *Use) const {
    return Since && Holder && !givenReaches(Since, Use, Holder, Context);
  }

  /// Whether the closure whose call operator \p Operator is is written in the
  /// function that is walked.
  bool writtenHere(const CXXMethodDecl *Operator) const {
    return bodyAround(Operator->getParent()->getDeclContext()) == Function;
  }

  /// Whether every object \p Into names (with \p bPointer: points to) can be
  /// told: of a parameter of a closure (added to \p Parameters) what each call
  /// gives it, in turn.
  bool placeTold(const Expr *Into, bool bPointer,
                 llvm::SmallVectorImpl<const VarDecl *> &Parameters,
                 llvm::SmallPtrSetImpl<const VarDecl *> &References) {
    for (int Steps = 0; Into && Steps < 32; ++Steps) {
      Into = withoutKeeping(Into);
      if (const auto *Member = dyn_cast<MemberExpr>(Into)) {
        const auto *Field = dyn_cast<FieldDecl>(Member->getMemberDecl());
        if (bPointer || !Field || Field->getType()->isReferenceType())
          return false;
        bPointer = Member->isArrow();
        Into = Member->getBase();
        continue;
      }
      if (const auto *Element = dyn_cast<ArraySubscriptExpr>(Into)) {
        if (bPointer)
          return false;
        Into = Element->getBase()->IgnoreParenImpCasts();
        bPointer = !Into->getType()->isArrayType();
        continue;
      }
      if (const auto *Unary = dyn_cast<UnaryOperator>(Into)) {
        const bool bAddress = Unary->getOpcode() == UO_AddrOf;
        if ((!bAddress && Unary->getOpcode() != UO_Deref) ||
            bAddress != bPointer)
          return false;
        bPointer = !bAddress;
        Into = Unary->getSubExpr();
        continue;
      }
      if (const auto *Either = dyn_cast<AbstractConditionalOperator>(Into))
        return placeTold(Either->getTrueExpr(), bPointer, Parameters,
                         References) &&
               placeTold(Either->getFalseExpr(), bPointer, Parameters,
                         References);
      break;
    }
    const auto *Named = dyn_cast_or_null<DeclRefExpr>(Into);
    const auto *Variable = Named ? dyn_cast<VarDecl>(Named->getDecl()) : nullptr;
    if (!Variable)
      return false;
    const QualType Type = Variable->getType();
    if (bPointer ? Type->isArrayType() : !Type->isReferenceType())
      return true;
    if (bPointer && !Type->isPointerType())
      return false;
    if (llvm::is_contained(Parameters, Variable))
      return true;
    const auto *Parameter = dyn_cast<ParmVarDecl>(Variable);
    // (What a local pointer holds isn't asked here: objectNamedBy. Each
    // reference is asked once: one that can't be told ends the question.)
    if (!Parameter)
      return !bPointer && Variable->getInit() &&
             (!References.insert(Variable).second ||
              placeTold(Variable->getInit(), false, Parameters, References));
    if (!closureParameter(Parameter))
      return false;
    Parameters.push_back(Parameter);
    const auto *Operator = cast<CXXMethodDecl>(Parameter->getDeclContext());
    const auto Calls = closureCalls(Operator->getParent(), Context);
    return !Calls.empty() && llvm::all_of(Calls, [&](const CClosureCall &Each) {
      // (Of a generic closure, a call of another instantiation gives another
      // parameter.)
      if (const auto *Called =
              dyn_cast_or_null<CXXMethodDecl>(Each.Site->getDirectCallee());
          Called && Called->getParent() == Operator->getParent() &&
          Called->getCanonicalDecl() != Operator->getCanonicalDecl())
        return true;
      const Expr *Given = argumentOf(Each, Parameter);
      return Given && placeTold(Given, bPointer, Parameters, References);
    });
  }

  /// Whether what is stored into \p Into stays.
  bool storedStays(const Expr *Into, EWhat What) {
    if (CopiedInto && What == EWhat::Content) {
      const bool bOuterConditional = std::exchange(bConditional, true);
      // (Through the parameters of closures in place, each what its calls
      // give it; the parameter's own name is followed too.)
      llvm::SmallVector<const VarDecl *, 2> Locals;
      llvm::SmallVector<const VarDecl *, 2> Parameters;
      llvm::SmallPtrSet<const VarDecl *, 8> References;
      designatedVariables(Into, /*bPlace=*/true, Context, Locals);
      if (!Locals.empty() && placeTold(Into, /*bPointer=*/false, Parameters, References) &&
          llvm::all_of(Locals, [](const VarDecl *Each) {
            return Each->hasLocalStorage() && !isa<ParmVarDecl>(Each);
          })) {
        for (const VarDecl *Each : Locals)
          if (Each != Holder && !llvm::is_contained(*CopiedInto, Each))
            CopiedInto->push_back(Each);
        // (Of a result the copies themselves are remembered.)
        if ((Holds == EHolds::OfResult || bIntoResult) && Parameters.empty()) {
          bConditional = bOuterConditional;
          bCopiesHere = true;
          for (const VarDecl *Each : Locals)
            if (Each != Holder && !llvm::is_contained(CopiesHere, Each))
              CopiesHere.push_back(Each);
        }
        // (Each of the locals is asked as a holder of its own by who asks for
        // CopiedInto: followed here too, a chain of copies would be walked from
        // every one of them.)
        return llvm::all_of(Parameters, [&](const VarDecl *Each) {
          return Each->getType()->isPointerType() || variableStays(Each, What);
        });
      }
      // (Into what isn't told to be a local: that rests on nothing that this
      // walk found, and is a way out of a result's local for all that it is
      // given, LeavesOfResult.)
      if (Holds == EHolds::OfResult)
        bConditional = bOuterConditional;
    }
    // (A pointer variable too, given another address.)
    const VarDecl *Local = objectNamedBy(Into, Context);
    // (Into another entry of what keeps its entries: a pointer to that one names
    // other content then.)
    if (KeepsOf && Local == Holder)
      return false;
    return Local &&
           ((Local == Holder && !bReferred) || variableStays(Local, What));
  }

  /// The closure that \p Given is, or that a function object or a function
  /// pointer is made of there; null for anything else.
  static const CXXRecordDecl *closureGiven(const Expr *Given) {
    for (int Depth = 0; Given && Depth < 16; ++Depth) {
      Given = withoutKeeping(Given);
      if (const CXXRecordDecl *Class =
              Given->getType().getNonReferenceType()->getAsCXXRecordDecl();
          Class && Class->isLambda())
        return Class;
      if (const auto *Construct = dyn_cast<CXXConstructExpr>(Given);
          Construct && Construct->getNumArgs() == 1)
        Given = Construct->getArg(0);
      else if (const auto *List = dyn_cast<InitListExpr>(Given);
               List && List->getNumInits() == 1)
        Given = List->getInit(0);
      else if (const auto *Call = dyn_cast<CXXMemberCallExpr>(Given);
               Call && isa_and_nonnull<CXXConversionDecl>(Call->getMethodDecl()))
        Given = Call->getImplicitObjectArgument();
      else if (const auto *Unary = dyn_cast<UnaryOperator>(Given);
               Unary && Unary->getOpcode() == UO_Plus)
        Given = Unary->getSubExpr();
      else
        return nullptr;
    }
    return nullptr;
  }

  /// Of a return in a closure that nothing but calls names: whether what each
  /// call gives stays; nothing for any other return.
  std::optional<bool> closureResultStays(const Stmt *Return) {
    const LambdaExpr *Lambda = nullptr;
    DynTypedNode Node = DynTypedNode::create(*Return);
    for (const Stmt *Child = Return; !Lambda;) {
      // (The body of a closure is one of its call operator and of the lambda
      // expression.)
      const auto Parents = parentsOf(Context, Node);
      for (const DynTypedNode &Each : Parents) {
        if (const auto *Around = Each.get<LambdaExpr>();
            Around && Around->getBody() == Child)
          Lambda = Around;
        if (const auto *Within = Each.get<CXXMethodDecl>();
            Within && isLambdaFunction(Within) && !Lambda)
          Lambda = lambdaOfClosure(Within->getParent(), Context);
      }
      if (Lambda)
        break;
      if (Parents.size() != 1 || !Parents[0].get<Stmt>())
        return std::nullopt;
      Node = Parents[0];
      Child = Node.get<Stmt>();
    }
    const CXXMethodDecl *Operator = Lambda->getCallOperator();
    if (!Operator || !writtenHere(Operator) || Lambda->isGenericLambda())
      return std::nullopt;
    // (Each closure once: one that is called by two others, or twice, gives the
    // same result to each.)
    if (llvm::is_contained(ResultsFollowed, Lambda)) {
      bConditional = true;
      return true;
    }
    ResultsFollowed.push_back(Lambda);
    llvm::SmallVector<const Expr *, 4> Objects;
    if (const VarDecl *Local = localOfClosure(Lambda)) {
      const auto It = pNames->find(Local);
      if (It == pNames->end())
        return std::nullopt;
      Objects.append(It->second.begin(), It->second.end());
    } else
      Objects.push_back(Lambda);
    return llvm::all_of(Objects, [&](const Expr *Object) {
      // (Captured by another closure: its body's names are asked too.)
      if (capturedAt(Object))
        return true;
      const CallExpr *Call = callOf(Object);
      return Call && stays(Call, EWhat::Content);
    });
  }
  /// The local that \p Lambda initializes, or null.
  const VarDecl *localOfClosure(const LambdaExpr *Lambda) const {
    const Expr *Made = Lambda;
    for (int Depth = 0; Depth < 8; ++Depth) {
      const auto Parents = parentsOf(Context, *Made);
      if (Parents.size() != 1)
        return nullptr;
      if (const auto *Local = Parents[0].get<VarDecl>())
        return Local->hasLocalStorage() && !Local->getType()->isReferenceType()
                   ? Local
                   : nullptr;
      const auto *Above = Parents[0].get<Expr>();
      if (!Above || !isa<ImplicitCastExpr, ParenExpr, ExprWithCleanups,
                         MaterializeTemporaryExpr, CXXBindTemporaryExpr>(Above))
        return nullptr;
      Made = Above;
    }
    return nullptr;
  }
  /// Whether \p Name is what a closure captures without an init-capture.
  bool capturedAt(const Expr *Name) const {
    const auto Parents = parentsOf(Context, *Name);
    const auto *Lambda =
        Parents.size() == 1 ? Parents[0].get<LambdaExpr>() : nullptr;
    if (!Lambda)
      return false;
    unsigned i = 0;
    for (const Expr *Init : Lambda->capture_inits()) {
      if (Init == Name)
        return !Lambda->isInitCapture(Lambda->capture_begin() + i);
      ++i;
    }
    return false;
  }
  /// The call of the closure \p Object, by its call operator, or null.
  const CallExpr *callOf(const Expr *Object) const {
    for (int Depth = 0; Depth < 8; ++Depth) {
      const auto Parents = parentsOf(Context, *Object);
      if (Parents.size() != 1)
        return nullptr;
      const auto *Above = Parents[0].get<Expr>();
      if (const auto *Call = dyn_cast_or_null<CXXOperatorCallExpr>(Above))
        return Call->getOperator() == OO_Call && Call->getArg(0) == Object
                   ? Call
                   : nullptr;
      if (!Above || !isa<ImplicitCastExpr, ParenExpr, MaterializeTemporaryExpr,
                         CXXBindTemporaryExpr>(Above))
        return nullptr;
      Object = Above;
    }
    return nullptr;
  }

  /// Whether what the holder holds stays when a closure of class \p Closure is
  /// given to what is called on the holder, which can hand it to the closure:
  /// each parameter of its body is followed as what the holder holds.
  bool closureReceives(const CXXRecordDecl *Closure) {
    const CXXMethodDecl *Written = Closure->getLambdaCallOperator();
    if (!Written)
      return false;
    llvm::SmallVector<const FunctionDecl *, 2> Operators{Written};
    if (const FunctionTemplateDecl *Generic =
            Closure->getDependentLambdaCallOperator()) {
      Operators.clear();
      for (const FunctionDecl *Each : snapshotOf(Generic->specializations()))
        Operators.push_back(Each);
    }
    if (Written->param_empty())
      return true;
    if (Operators.empty() || !writtenHere(Written))
      return false;
    return llvm::all_of(Operators, [&](const FunctionDecl *Each) {
      return Each->getBody() &&
             llvm::all_of(Each->parameters(), [&](const ParmVarDecl *Parameter) {
               // (In a walk of a part one question, or each callback within
               // a callback asks twice what the one around it does.)
               if (Holds == EHolds::Parts)
                 return !mayReferToPart(Parameter->getType()) ||
                        variableStays(Parameter, EWhat::Object);
               return (!mayHold(Parameter->getType()) ||
                       variableStays(Parameter, EWhat::Content)) &&
                      (!bPartsToo || !mayReferToPart(Parameter->getType()) ||
                       partStays(Parameter));
             });
    });
  }

  /// Whether a parameter of \p Type of what is called with something of the
  /// holder can be given what must stay.
  bool mayReceive(QualType Type) const {
    return mayHold(Type) || (asksParts() && mayReferToPart(Type));
  }

  /// Whether a part that is given out leaves: of the holder too, or of what is
  /// walked as a part itself.
  bool asksParts() const { return bPartsToo || Holds == EHolds::Parts; }

  /// Whether what \p E is can be, or can give, what must stay: by its type, and
  /// of a part any place, whose address can be taken.
  bool carriesAt(const Expr *E) const {
    return carries(E->getType()) || (Holds == EHolds::Parts && E->isGLValue());
  }

  /// Whether a parameter of \p Type can be given a part of the holder, or what
  /// refers to one.
  bool mayReferToPart(QualType Type) const {
    return Type->isReferenceType() || !isIndependentType(Type, Context);
  }

  /// Whether the part of the holder that \p Parameter, a parameter of a closure
  /// written here, is given stays: what the body does with it, only reads.
  bool partStays(const ParmVarDecl *Parameter) const {
    CHolderWalk Walk{Context, Parameter, EHolds::Parts, pNames, Function};
    return Walk.variableStays(Parameter, EWhat::Object);
  }

  /// Whether a member function called on the holder, which declares nothing of
  /// it, can give a part of the holder out by \p Other, given for a parameter
  /// of type \p Parameter: written to it, or as what \p Other is called with
  /// (R184). A closure is asked by its body (closureReceives).
  bool partGivenTo(const Expr *Other, QualType Parameter) {
    const QualType Given = Parameter.getNonReferenceType();
    const QualType Pointee = Given->getPointeeType();
    const QualType Object = Pointee.isNull() ? Given : Pointee;
    if (const auto *Called = Object->getAs<FunctionProtoType>())
      return llvm::any_of(Called->param_types(), [&](QualType Each) {
        return mayReferToPart(Each);
      });
    // (What is written to a temporary ends with it.)
    if ((Given->isPointerType() || Parameter->isReferenceType()) &&
        !Object.isConstQualified() && !isIndependentType(Object, Context) &&
        !withoutKeeping(Other)->isPRValue())
      return true;
    // (`T *&`, `T const *&`: the pointer is written.)
    if (Parameter->isReferenceType() && Given->isPointerType() &&
        !Given.isConstQualified())
      return true;
    const CXXRecordDecl *Class = Object->getAsCXXRecordDecl();
    if (!Class)
      return false;
    // (A function object; an object that points at something outside, which
    // can be written through it, whatever way it is given.)
    return !Class->hasDefinition() || callable(Object) ||
           (!isIndependentType(Object, Context) &&
            copySharesPointees(Object, Context) && !pointsWithin(Other));
  }

  /// Whether \p Type, a value's or what it refers or points to, can be given
  /// what the holder holds.
  bool mayHold(QualType Type) const {
    Type = Type.getNonReferenceType();
    if (carries(Type))
      return true;
    const QualType Pointee = Type->getPointeeType();
    return !Pointee.isNull() && (Pointee->isVoidType() || carries(Pointee));
  }

  /// Whether what \p Value, a pointer or an object that can point elsewhere
  /// (copySharesPointees), points to is only locals that stay.
  bool pointsWithin(const Expr *Value, int Depth = 0) {
    if (!Value || Depth > 8)
      return false;
    Value = withoutKeeping(Value);
    auto Within = [&](const VarDecl *Local) {
      return Local && Local->hasLocalStorage() &&
             (Local == Holder || (!Local->getType()->isPointerType() &&
                                  variableStays(Local, EWhat::Content)));
    };
    auto Designates = [&](const Expr *Of, bool bPlace) {
      llvm::SmallVector<const VarDecl *, 4> Designated;
      bool bUntold = false;
      designatedVariables(Of, bPlace, Context, Designated, &bUntold);
      return !bUntold && llvm::all_of(Designated, Within);
    };
    const QualType Type = Value->getType();
    if (Type->isPointerType())
      return Designates(Value, /*bPlace=*/false);
    // (What a member function of a local gives: into that local, an iterator.)
    const Expr *Object = nullptr;
    if (const auto *Member = dyn_cast<CXXMemberCallExpr>(Value))
      Object = Member->getImplicitObjectArgument();
    else if (const auto *Operator = dyn_cast<CXXOperatorCallExpr>(Value);
             Operator && Operator->getNumArgs() > 0 &&
             isa_and_nonnull<CXXMethodDecl>(Operator->getDirectCallee()))
      Object = Operator->getArg(0);
    if (Object)
      return Within(objectNamedBy(Object, Context));
    if (const auto *Named = dyn_cast<DeclRefExpr>(Value)) {
      const auto *Variable = dyn_cast<VarDecl>(Named->getDecl());
      if (!Variable || !Variable->hasLocalStorage() ||
          isa<ParmVarDecl>(Variable) ||
          !(Variable->getType().isConstQualified() ||
            isIteratorType(Variable->getType())))
        return false;
      llvm::SmallVector<const Expr *, 4> Values;
      heldValues(Variable, Value, Context, Values);
      return !Values.empty() && llvm::all_of(Values, [&](const Expr *Each) {
        return pointsWithin(Each, Depth + 1);
      });
    }
    if (const auto *Construct = dyn_cast<CXXConstructExpr>(Value)) {
      const CXXConstructorDecl *Constructor = Construct->getConstructor();
      if (Constructor->isCopyOrMoveConstructor())
        return pointsWithin(Construct->getArg(0), Depth + 1);
      for (unsigned k = 0; k < Construct->getNumArgs(); ++k)
        if (mayHold(Construct->getArg(k)->getType()) &&
            !(k < Constructor->getNumParams() && keepsValueOf(Constructor, k)))
          return false;
    } else if (!isa<InitListExpr, CXXParenListInitExpr>(Value))
      return false;
    llvm::SmallVector<CView, 4> Views;
    viewsMadeIn(Value, Views);
    return llvm::all_of(Views, [&](const CView &Each) {
      return Designates(Each.Value, Each.bPlace);
    });
  }

  /// Whether a value of \p Type is one all its own, whatever its functions
  /// take: no class, or an independent one (isIndependentType) of a type that
  /// is listed to own its elements, a string or a vector. The one exemption of
  /// takesContent.
  bool ownValue(QualType Type) const {
    if (!isIndependentType(Type, Context))
      return false;
    if (!Type->isRecordType())
      return true;
    const EOwnerKind Kind = ownerKindOf(Type, Context);
    return Kind == EOwnerKind::Buffer || Kind == EOwnerKind::SharedBuffer;
  }

  /// Whether an object of \p Type, a visitor, has a member function or member
  /// function template of its own that can be given what the holder holds, by a
  /// parameter that doesn't declare what it does with it, or a base of it has,
  /// or what a member of it is, refers or points to: what that does isn't told.
  /// Of a class only one that is a value of its own (ownValue) is exempt.
  /// \p bKept: of one the holder keeps, not what it is assigned.
  bool takesContent(QualType Type, bool bKept = false) const {
    llvm::SmallPtrSet<const CXXRecordDecl *, 8> Asked;
    return takesContent(Type, bKept, Asked);
  }
  bool takesContent(QualType Type, bool bKept,
                    llvm::SmallPtrSetImpl<const CXXRecordDecl *> &Asked) const {
    while (true) {
      const QualType Pointee = Type->getPointeeType();
      Type = Pointee.isNull() ? QualType(Type->getBaseElementTypeUnsafe(), 0)
                              : Pointee;
      if (Pointee.isNull())
        break;
    }
    if (ownValue(Type))
      return false;
    const CXXRecordDecl *Class = Type->getAsCXXRecordDecl();
    if (!Class)
      return false;
    if (!Class->hasDefinition())
      return true;
    Class = Class->getDefinition();
    if (!Asked.insert(Class).second)
      return false;
    auto Takes = [&](const FunctionDecl *Function, bool bTemplate) {
      const auto *Method = dyn_cast<CXXMethodDecl>(Function);
      if (!Method || isa<CXXConstructorDecl, CXXDestructorDecl>(Method) ||
          Method->isCopyAssignmentOperator() ||
          Method->isMoveAssignmentOperator() || !Method->isUserProvided() ||
          (bKept && Method->getOverloadedOperator() == OO_Equal))
        return false;
      return llvm::any_of(Method->parameters(), [&](const ParmVarDecl *Each) {
        const unsigned i = Each->getFunctionScopeIndex();
        return (bTemplate ? Each->getType()->isDependentType()
                          : mayHold(Each->getType())) &&
               !keepsValueOf(Method, i) && !notGivenBackParameter(Method, i) &&
               !runsInPlaceParameter(Method, i);
      });
    };
    return llvm::any_of(Class->decls(),
                        [&](const Decl *Each) {
                          if (const auto *Template =
                                  dyn_cast<FunctionTemplateDecl>(Each))
                            return Takes(Template->getTemplatedDecl(), true);
                          const auto *Function = dyn_cast<FunctionDecl>(Each);
                          return Function && Takes(Function, false);
                        }) ||
           llvm::any_of(Class->bases(),
                        [&](const CXXBaseSpecifier &Base) {
                          return takesContent(Base.getType(), bKept, Asked);
                        }) ||
           llvm::any_of(Class->fields(), [&](const FieldDecl *Field) {
             return takesContent(Field->getType(), bKept, Asked);
           });
  }

  /// Whether \p Other, given to a member function or a constructor of the
  /// holder for a parameter of type \p Parameter, can't keep the holder's
  /// address: the closed list. A null pointer; a closure or a function (what
  /// it is given is asked by receiverStays); what has no part that can refer
  /// to anything (isIndependentType); anything to const, which isn't written
  /// to; by value what shares nothing it points to, or only with locals that
  /// stay (pointsWithin); the holder itself. Anything else can, another local too: what its functions
  /// and its destructor do with the address is seen by nobody.
  bool keepsNoAddress(const Expr *Other, QualType Parameter) {
    if (const auto *Default = dyn_cast<CXXDefaultArgExpr>(Other))
      Other = Default->getExpr();
    const Expr *Bare = Other->IgnoreParenImpCasts();
    if (isa<CXXNullPtrLiteralExpr, GNUNullExpr>(Bare) ||
        Bare->isNullPointerConstant(Context,
                                    Expr::NPC_ValueDependentIsNotNull) ||
        closureGiven(Other))
      return true;
    const QualType Given = Parameter.getNonReferenceType();
    const bool bPointer = Given->isPointerType();
    const QualType Object = bPointer ? Given->getPointeeType() : Given;
    if (Object->isFunctionType() || isIndependentType(Object, Context))
      return true;
    if ((bPointer || Parameter->isReferenceType()) && Object.isConstQualified())
      return true;
    if (Object->isVoidType())
      return false;
    if (!bPointer && (!Parameter->isReferenceType() ||
                      withoutKeeping(Other)->isPRValue()))
      return !copySharesPointees(Object, Context) || pointsWithin(Other);
    return objectNamedBy(Other, Context) == Holder || partOfHolder(Other);
  }
  /// Whether \p Other is a part of the holder that a function of it gives by
  /// its declaration, an element to remove from a list: the holder has it
  /// already.
  bool partOfHolder(const Expr *Other) const {
    if (!Other->isGLValue())
      return false;
    llvm::SmallVector<const VarDecl *, 2> Of;
    bool bUntold = false;
    bool bPart = false;
    designatedVariables(Other, /*bPlace=*/true, Context, Of, &bUntold,
                        /*pPointedTo=*/nullptr, &bPart);
    return !bUntold && bPart && Of.size() == 1 && Of[0] == Holder;
  }

  /// Whether \p Variable is a local of a closure that runs in place and that the
  /// holder isn't a local of: it ends with the run, which was given the holder,
  /// also where that is declared after the closure.
  bool endsWithRun(const VarDecl *Variable) const {
    const auto *Operator = dyn_cast<CXXMethodDecl>(Variable->getDeclContext());
    return Operator && Operator->getParent()->isLambda() &&
           !Operator->Encloses(Holder->getDeclContext()) &&
           closureInPlace(Operator->getParent(), Context);
  }
  /// The key of the container \p Container: the first type among its template
  /// parameters.
  static std::optional<unsigned> keyIndex(const ClassTemplateDecl *Template) {
    const TemplateParameterList *List = Template->getTemplateParameters();
    for (unsigned i = 0; i < List->size(); ++i)
      if (const auto *Type = dyn_cast<TemplateTypeParmDecl>(List->getParam(i)))
        return Type->isParameterPack() ? std::nullopt : std::optional(i);
    return std::nullopt;
  }
  /// Whether the parameter \p i of \p Method, a function of a container, takes a
  /// key, a value to compare or to store: as the container's declaration writes
  /// it. By value, by reference to const or by rvalue reference it is of the
  /// class's key parameter; or of a template parameter of the function's own (a
  /// lookup by another type): each one of a function that is declared to add an
  /// entry, and the first parameter of all of one that is declared to give or find
  /// one. Any other, `f_Exists(&Key)`, `f_FindTo(&Key, &Out)`, `f_TryGet(0, &Out)`,
  /// only when \p Given is the container's key up to const and to a class derived
  /// from the key's.
  static bool takesKey(const CXXMethodDecl *Method, unsigned i,
                       QualType Given) {
    const auto *Special =
        dyn_cast<ClassTemplateSpecializationDecl>(Method->getParent());
    const FunctionDecl *Written = Method->getTemplateInstantiationPattern();
    if (!Special || !Written)
      return false;
    const ClassTemplateDecl *Template = Special->getSpecializedTemplate();
    const std::optional<unsigned> Key = keyIndex(Template);
    if (!Key || i >= Written->getNumParams())
      return false;
    QualType Type = Written->getParamDecl(i)->getType();
    if (const auto *Pack = Type->getAs<PackExpansionType>())
      Type = Pack->getPattern();
    if (Type->isLValueReferenceType() &&
        !Type->getPointeeType().isConstQualified())
      return false;
    const auto *Parameter =
        Type.getNonReferenceType()->getAs<TemplateTypeParmType>();
    if (!Parameter)
      return false;
    if (Parameter->getDepth() == Template->getTemplateParameters()->getDepth())
      return Parameter->getIndex() == *Key;
    const auto Entries = localDeclaredEntries(Method);
    if (Entries && Entries->Kind == "adds")
      return true;
    if (i == 0 &&
        ((Entries && Entries->Kind == "gives") || returnsPartOfObject(Method) ||
         returnsReachableOfObject(Method)))
      return true;
    const TemplateArgument &Argument = Special->getTemplateArgs()[*Key];
    if (Argument.getKind() != TemplateArgument::Type)
      return false;
    const QualType Of = Argument.getAsType()->getPointeeType();
    const QualType To = Given->getPointeeType();
    if (Of.isNull() || To.isNull())
      return false;
    const CXXRecordDecl *Class = To->getAsCXXRecordDecl();
    const CXXRecordDecl *Base = Of->getAsCXXRecordDecl();
    return To.getCanonicalType().getUnqualifiedType() ==
               Of.getCanonicalType().getUnqualifiedType() ||
           (Class && Base && Class->hasDefinition() && Base->hasDefinition() &&
            Class->isDerivedFrom(Base));
  }
  /// Whether \p Given, a pointer, is given for the parameter \p i of the member
  /// function \p Callee of a class that declares to be a container
  /// (DMibEntryContainer), and nothing of the container can be written through
  /// it: it is a key (takesKey), which is no place to write to; or the function
  /// says what it does with the entries or is const, and the pointer isn't a
  /// variable, and is to const or can't hold what the container holds.
  static bool keyOfContainer(const FunctionDecl *Callee, unsigned i,
                             const Expr *Given) {
    const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
    return Method && Given->getType()->isPointerType() &&
           !Given->getType()->isFunctionPointerType() &&
           localAnnotatedContainer(Method->getParent()).first ==
               Method->getParent() &&
           (takesKey(Method, i, Given->getType()) ||
            ((Method->isConst() || localDeclaredEntries(Method)) &&
             !Given->isLValue() &&
             (Given->getType()->getPointeeType().isConstQualified() ||
              !canHoldFrom(Given->getType()->getPointeeType(),
                           Method->getParent()))));
  }
  /// Whether an object of \p Type, or what it leads to, can hold a pointer that
  /// the container \p Container holds, or one to an entry, by the types.
  static bool canHoldFrom(QualType Type, const CXXRecordDecl *Container) {
    // The entries and keys, by the container's template arguments, and what the
    // pointers in them point to.
    llvm::SmallPtrSet<const clang::Type *, 16> Targets;
    bool bAny = false;
    auto KeyOf = [](QualType Each) {
      return Each.getCanonicalType().getUnqualifiedType().getTypePtr();
    };
    auto Opaque = [](QualType To) {
      return To->isVoidType() || To->isCharType() || To->isIncompleteType();
    };
    llvm::SmallVector<QualType, 16> Work;
    if (const auto *Special =
            dyn_cast<ClassTemplateSpecializationDecl>(Container))
      for (const TemplateArgument &Each : Special->getTemplateArgs().asArray())
        if (Each.getKind() == TemplateArgument::Type)
          Work.push_back(Each.getAsType());
    if (Work.empty())
      return true;
    for (const QualType Each : Work)
      Targets.insert(KeyOf(Each));
    llvm::SmallPtrSet<const clang::Type *, 32> Seen;
    auto Parts = [&](QualType Each) {
      const auto *Class = Each->getAsCXXRecordDecl();
      if (!Class || !Class->hasDefinition())
        return;
      for (const FieldDecl *Field : Class->getDefinition()->fields())
        Work.push_back(Field->getType());
      for (const CXXBaseSpecifier &Base : Class->getDefinition()->bases())
        Work.push_back(Base.getType());
    };
    while (!Work.empty()) {
      const QualType Each(Work.pop_back_val()->getBaseElementTypeUnsafe(), 0);
      if (!Seen.insert(KeyOf(Each)).second)
        continue;
      if (const QualType To = Each->getPointeeType(); !To.isNull()) {
        bAny |= Opaque(To);
        Targets.insert(KeyOf(To));
      }
      Parts(Each);
    }
    auto Related = [&](QualType To) {
      if (Targets.contains(KeyOf(To)))
        return true;
      const auto *Class = To->getAsCXXRecordDecl();
      if (!Class)
        return false;
      if (Class->isPolymorphic() && !Class->isEffectivelyFinal())
        return true;
      return Class->hasDefinition() && llvm::any_of(Targets, [&](const clang::Type *Each) {
        const auto *Other = Each->getAsCXXRecordDecl();
        return Other && Other->hasDefinition() &&
               (Class->isDerivedFrom(Other) || Other->isDerivedFrom(Class));
      });
    };
    Seen.clear();
    Work.push_back(Type);
    while (!Work.empty()) {
      const QualType Each(Work.pop_back_val()->getBaseElementTypeUnsafe(), 0);
      if (!Seen.insert(KeyOf(Each)).second)
        continue;
      if (Each->isIncompleteType())
        return true;
      if (const QualType To = Each->getPointeeType(); !To.isNull()) {
        if (bAny || Opaque(To) || Related(To))
          return true;
        Work.push_back(To);
      }
      Parts(Each);
    }
    return false;
  }
  /// Whether \p Return is in a closure that runs in place, and what its calls
  /// give, which is \p What of the holder, stays at each of them.
  bool returnedToHere(const Stmt *Return, EWhat What) {
    DynTypedNode Node = DynTypedNode::create(*Return);
    const CXXRecordDecl *Closure = nullptr;
    for (int Depth = 0; !Closure && Depth < 256; ++Depth) {
      const auto Parents = parentsOf(Context, Node);
      if (Parents.empty())
        return false;
      Node = Parents[0];
      if (const auto *Function = Node.get<FunctionDecl>()) {
        const auto *Method = dyn_cast<CXXMethodDecl>(Function);
        if (!Method || !Method->getParent()->isLambda())
          return false;
        Closure = Method->getParent();
      } else if (const auto *Lambda = Node.get<LambdaExpr>())
        Closure = Lambda->getLambdaClass();
      else if (Node.get<BlockDecl>())
        return false;
    }
    if (!Closure || !closureInPlace(Closure, Context))
      return false;
    const auto Calls = closureCalls(Closure, Context);
    return !Calls.empty() && llvm::all_of(Calls, [&](const CClosureCall &Each) {
      // (Not by what it is given to: what that does with what it gives isn't
      // told. Of a link, what it can give is asked by its declaration.)
      return Each.Site && !Each.bLater && !(KeepsOf && Each.iGiven >= 0) &&
             stays(Each.Site,
                   valueOf(What, Each.Site->getType(), Each.Site->isGLValue()));
    });
  }
  /// Whether \p Into, given the address of a part of the holder, is a part of
  /// locals only: of the holder itself, or of others that are asked for it. With
  /// \p bContent, given what the holder holds: those that don't end before it are
  /// told apart (GoesInto).
  bool linkedInto(const Expr *Into, bool bContent = false) {
    llvm::SmallVector<const VarDecl *, 2> Locals;
    bool bUntold = false;
    designatedVariables(Into, /*bPlace=*/!Into->getType()->isPointerType() ||
                                  Into->isLValue(),
                        Context, Locals, &bUntold);
    if (bUntold || Locals.empty() ||
        !llvm::all_of(Locals, [&](const VarDecl *Each) {
          return Each->hasLocalStorage() && !isa<ParmVarDecl>(Each) &&
                 !Each->getType()->isReferenceType() &&
                 (!bContent || Each->getType()->isRecordType());
        }))
      return false;
    for (const VarDecl *Each : Locals)
      if (Each != Holder) {
        if (bContent && !holderEndsBefore(Each, Holder, Context))
          GoesInto->push_back(Each);
        else
          Linked->push_back({Each, false});
      }
    return true;
  }
  /// Whether what the holder holds, put into \p Into, is in locals then: one that
  /// can't be told is taken for the object of the member functions on the way.
  bool contentInto(const Expr *Into) {
    if (linkedInto(Into, /*bContent=*/true) || intoBeside(Into))
      return true;
    const VarDecl *Behind = variableBehind(Into, /*bUndeclared=*/true);
    if (!Behind || !Behind->hasLocalStorage() || isa<ParmVarDecl>(Behind) ||
        !Behind->getType()->isRecordType())
      return false;
    if (Behind != Holder)
      GoesInto->push_back(Behind);
    return true;
  }
  /// Whether \p Into, given what the holder holds, is a part of what a reference
  /// parameter of a closure refers to that is given the holder too, in one call,
  /// which runs once for each holder.
  bool intoBeside(const Expr *Into) {
    const ParmVarDecl *Beside = parameterBehind(Into);
    const auto *Operator =
        Beside ? dyn_cast<CXXMethodDecl>(Beside->getDeclContext()) : nullptr;
    if (!Operator || !Operator->getParent()->isLambda() ||
        !closureInPlace(Operator->getParent(), Context))
      return false;
    const CallExpr *Site = nullptr;
    for (const CClosureCall &Each :
         closureCalls(Operator->getParent(), Context)) {
      bool bGiven = false;
      for (const Expr *Argument : Each.Arguments)
        bGiven |= objectNamedBy(Argument, Context) == Holder;
      if (!bGiven)
        continue;
      if (Site || !Each.Site)
        return false;
      Site = Each.Site;
    }
    // (Not in a loop that the holder is declared around.)
    if (!Site)
      return false;
    const auto Declared = parentsOf(Context, *Holder);
    const Stmt *Scope = nullptr;
    if (Declared.size() == 1)
      if (const auto *Statement = Declared[0].get<DeclStmt>())
        if (const auto Around = parentsOf(Context, *Statement);
            Around.size() == 1)
          Scope = Around[0].get<Stmt>();
    DynTypedNode Node = DynTypedNode::create(*Site);
    for (int Depth = 0; Scope && Depth < 64; ++Depth) {
      const auto Parents = parentsOf(Context, Node);
      if (Parents.size() != 1)
        return false;
      Node = Parents[0];
      const auto *Each = Node.get<Stmt>();
      if (Each == Scope) {
        GoesInto->push_back(Beside);
        return true;
      }
      if (!Each || isa<ForStmt, WhileStmt, DoStmt, CXXForRangeStmt, LambdaExpr>(
                       Each))
        return false;
    }
    return false;
  }
  /// Whether \p Copy, a copy of the whole holder or what is made to keep the
  /// address of a part of it, makes a local, which is asked for it.
  bool linkedCopy(const Expr *Copy) {
    for (int Depth = 0; Depth < 4; ++Depth) {
      const auto Parents = parentsOf(Context, *Copy);
      if (Parents.size() != 1)
        return false;
      if (const auto *Local = Parents[0].get<VarDecl>()) {
        if (!Local->hasLocalStorage() || Local->isInitCapture() ||
            Local->getType()->isReferenceType())
          return false;
        Linked->push_back({Local, true});
        return true;
      }
      Copy = Parents[0].get<ExprWithCleanups>();
      if (!Copy)
        return false;
    }
    return false;
  }

  /// Whether nothing the holder is made with can keep its address: the closed
  /// list, of its initializer and of each part a list or a closure makes. None;
  /// a default or value initialization; a plain constructor call given nothing
  /// that can (keepsNoAddress), nor to keep a callback that takes the content
  /// (callbackTakes), or a copy known by declaration; a value that isn't of a
  /// class. A call's result, a conditional, anything else can.
  bool madeAlone() {
    return isa<ParmVarDecl>(Holder) || partMadeAlone(Holder->getInit());
  }
  bool partMadeAlone(const Expr *Init, int Depth = 0) {
    if (!Init)
      return true;
    if (Depth > 16)
      return false;
    while (true) {
      const Expr *Below = Init->IgnoreParenImpCasts();
      if (const auto *Temporary = dyn_cast<MaterializeTemporaryExpr>(Below))
        Below = Temporary->getSubExpr();
      else if (const auto *Bind = dyn_cast<CXXBindTemporaryExpr>(Below))
        Below = Bind->getSubExpr();
      else if (const auto *Cleanups = dyn_cast<ExprWithCleanups>(Below))
        Below = Cleanups->getSubExpr();
      else if (const auto *Default = dyn_cast<CXXDefaultInitExpr>(Below))
        Below = Default->getExpr();
      else if (const auto *Cast = dyn_cast<CXXFunctionalCastExpr>(Below))
        Below = Cast->getSubExpr();
      else if (const auto *Cast = dyn_cast<CXXStaticCastExpr>(Below))
        Below = Cast->getSubExpr();
      if (Below == Init)
        break;
      Init = Below;
    }
    if (!Init->getType()->getBaseElementTypeUnsafe()->isRecordType())
      return true;
    if (isa<ImplicitValueInitExpr, CXXScalarValueInitExpr, NoInitExpr>(Init))
      return true;
    auto Each = [&](ArrayRef<const Expr *> Parts) {
      return llvm::all_of(Parts, [&](const Expr *Part) {
        return partMadeAlone(Part, Depth + 1);
      });
    };
    if (const auto *List = dyn_cast<InitListExpr>(Init)) {
      const InitListExpr *Semantic =
          List->isSemanticForm() ? List : List->getSemanticForm();
      return (!List->hasArrayFiller() ||
              partMadeAlone(List->getArrayFiller(), Depth + 1)) &&
             Each((Semantic ? Semantic : List)->inits());
    }
    if (const auto *List = dyn_cast<CXXParenListInitExpr>(Init))
      return Each(List->getInitExprs());
    // What a function gives by value whose declarations say that the result
    // holds the values of arguments and refers to none of them.
    if (const auto *Call = dyn_cast<CallExpr>(Init))
      if (const FunctionDecl *Callee = Call->getDirectCallee();
          Callee && Init->isPRValue() && !resultDesignatesObject(Callee)) {
        bool bCopies = false;
        bool bRefers = false;
        for (unsigned i = 0; i < Callee->getNumParams(); ++i) {
          bRefers |= resultDesignatesParameter(Callee, i);
          bCopies |= resultHoldsCopyOfParameter(Callee, i);
        }
        if (bCopies)
          return !bRefers;
      }
    if (const auto *Lambda = dyn_cast<LambdaExpr>(Init)) {
      auto Made = Lambda->capture_init_begin();
      for (const LambdaCapture &Capture : Lambda->captures()) {
        if (Capture.getCaptureKind() == LCK_ByCopy &&
            !partMadeAlone(*Made, Depth + 1))
          return false;
        ++Made;
      }
      return true;
    }
    // What a closure of this function returns, made there.
    if (const auto *Call = dyn_cast<CallExpr>(Init)) {
      CClosureCall Through;
      const CXXMethodDecl *Operator = resultOfClosure(Call, Context, Through);
      // (What a function gives by value that declares what its result is of,
      // DMibReturnsPart(), shares nothing with anything else: launch
      // parameters made of a function object made there.)
      if (const FunctionDecl *Callee = Call->getDirectCallee();
          !Operator && Callee && !Call->isGLValue() &&
          !returnsPartOfObject(Callee) && !returnsReachable(Callee) &&
          !isa<CXXOperatorCallExpr>(Call)) {
        bool bDeclared = false;
        for (unsigned i = 0; i < Callee->getNumParams(); ++i) {
          if (!resultRefersToParameter(Callee, i))
            continue;
          bDeclared = true;
          if (i >= Call->getNumArgs() ||
              !Call->getArg(i)
                   ->getType()
                   ->getBaseElementTypeUnsafe()
                   ->isRecordType() ||
              !partMadeAlone(Call->getArg(i), Depth + 1))
            return false;
        }
        return bDeclared;
      }
      if (!Operator || Operator->getReturnType()->isReferenceType())
        return false;
      llvm::SmallVector<const Expr *, 4> Values;
      returnedValues(Operator, Values);
      return !Values.empty() && Each(Values);
    }
    const auto *Made = dyn_cast<CXXConstructExpr>(Init);
    if (!Made)
      return false;
    const CXXConstructorDecl *Constructor = Made->getConstructor();
    if (Constructor->isCopyOrMoveConstructor() &&
        copiedByDeclaration(Constructor))
      return true;
    for (unsigned i = 0; i < Made->getNumArgs(); ++i)
      if (goesIntoHolder(Constructor, i)
              ? callbackTakes(Made->getArg(i))
              : !keepsNoAddress(Made->getArg(i),
                                i < Constructor->getNumParams()
                                    ? Constructor->getParamDecl(i)->getType()
                                    : Made->getArg(i)->getType()))
        return false;
    return true;
  }
  /// Whether \p Given, which the holder is given to keep, is a callback that is
  /// given what the holder holds and doesn't leave it there: a closure by its
  /// body, a function by its parameters, an object, also by a pointer to it, as
  /// a visitor (takesContent).
  bool callbackTakes(const Expr *Given) {
    if (const auto *Default = dyn_cast<CXXDefaultArgExpr>(Given))
      Given = Default->getExpr();
    if (const CXXRecordDecl *Closure = closureGiven(Given))
      return !closureReceives(Closure);
    const QualType Type = Given->getType().getNonReferenceType();
    const QualType Pointee = Type->getPointeeType();
    if (const auto *Function =
            (Pointee.isNull() ? Type : Pointee)->getAs<FunctionProtoType>())
      return llvm::any_of(Function->param_types(),
                          [&](QualType Each) { return mayReceive(Each); });
    // (A function object made of anything called, `TCFunction`: it only hands
    // on what it is called with.)
    QualType Object = Type;
    while (!Object->getPointeeType().isNull())
      Object = Object->getPointeeType();
    if (erasesCallable(Object->getAsCXXRecordDecl()))
      return callTakes(Object->getAsCXXRecordDecl());
    // (A listed owner is asked by what it owns, its own functions take none.)
    if (const auto *Owner = dyn_cast_or_null<ClassTemplateSpecializationDecl>(
            Object->getAsCXXRecordDecl());
        Owner && ownerKindOf(Object, Context) != EOwnerKind::None &&
        Owner->getTemplateArgs().size() > 0 &&
        Owner->getTemplateArgs()[0].getKind() == TemplateArgument::Type)
      return takesContent(Owner->getTemplateArgs()[0].getAsType(),
                          /*bKept=*/true);
    return takesContent(Type, /*bKept=*/true);
  }
  /// Whether \p Class is a function object that is made of any other: by a
  /// constructor template, and called by an operator that isn't a template.
  static bool erasesCallable(const CXXRecordDecl *Class) {
    if (!Class || !Class->hasDefinition() || Class->isLambda())
      return false;
    Class = Class->getDefinition();
    return callable(Class->getASTContext().getCanonicalTagType(Class)) &&
           llvm::any_of(Class->decls(), [](const Decl *Each) {
             const auto *Template = dyn_cast<FunctionTemplateDecl>(Each);
             return Template &&
                    isa<CXXConstructorDecl>(Template->getTemplatedDecl()) &&
                    Template->getTemplatedDecl()->getNumParams() == 1;
           });
  }
  /// Whether a call operator of \p Class or of a base of it can be given what
  /// the holder holds.
  bool callTakes(const CXXRecordDecl *Class) const {
    if (!Class || !Class->hasDefinition())
      return true;
    Class = Class->getDefinition();
    for (const CXXBaseSpecifier &Base : Class->bases())
      if (const CXXRecordDecl *Of = Base.getType()->getAsCXXRecordDecl();
          Of && callTakes(Of))
        return true;
    return llvm::any_of(Class->decls(), [&](const Decl *Each) {
      const auto *Template = dyn_cast<FunctionTemplateDecl>(Each);
      const auto *Method = dyn_cast<CXXMethodDecl>(
          Template ? Template->getTemplatedDecl() : Each);
      return Method && Method->getOverloadedOperator() == OO_Call &&
             llvm::any_of(Method->parameters(), [&](const ParmVarDecl *Given) {
               const unsigned i = Given->getFunctionScopeIndex();
               return (Given->getType()->isDependentType() ||
                       mayReceive(Given->getType())) &&
                      !notGivenBackParameter(Method, i) &&
                      !runsInPlaceParameter(Method, i);
             });
    });
  }
  /// Whether \p Given goes into the holder by the parameter \p i of \p Callee,
  /// not the other way: declared to keep a value of it, by value, to const, by
  /// an rvalue reference, or declared to keep a copy; by a changeable reference
  /// (also a forwarding one given an lvalue) only a function object is a value;
  /// by a pointer what a listed owner is made to own.
  bool goesIntoHolder(const FunctionDecl *Callee, unsigned i) const {
    if (!Callee || i >= Callee->getNumParams() || !keepsValueOf(Callee, i))
      return false;
    const QualType Type = Callee->getParamDecl(i)->getType();
    if ((!Type->isLValueReferenceType() && !Type->isPointerType()) ||
        Type->getPointeeType().isConstQualified() ||
        keepsCopyOfArgument(Callee, i))
      return true;
    if (Type->isPointerType()) {
      const auto *Constructor = dyn_cast<CXXConstructorDecl>(Callee);
      return Constructor &&
             ownerKindOf(Context.getCanonicalTagType(Constructor->getParent()),
                         Context) != EOwnerKind::None;
    }
    return callable(Type->getPointeeType());
  }
  /// Whether \p Type is a class that is called: a closure, a function object.
  static bool callable(QualType Type) {
    const CXXRecordDecl *Class = Type->getAsCXXRecordDecl();
    if (!Class || !Class->hasDefinition())
      return false;
    Class = Class->getDefinition();
    return llvm::any_of(Class->decls(),
                        [](const Decl *Each) {
                          const auto *Template =
                              dyn_cast<FunctionTemplateDecl>(Each);
                          const auto *Method = dyn_cast<CXXMethodDecl>(
                              Template ? Template->getTemplatedDecl() : Each);
                          return Method &&
                                 Method->getOverloadedOperator() == OO_Call;
                        }) ||
           llvm::any_of(Class->bases(), [](const CXXBaseSpecifier &Base) {
             return callable(Base.getType());
           });
  }

  /// Whether \p Type is the holder's class or a base of it.
  bool holdersClass(QualType Type) const {
    const CXXRecordDecl *Class = Type->getAsCXXRecordDecl();
    const CXXRecordDecl *Own =
        Holder->getType().getNonReferenceType()->getAsCXXRecordDecl();
    return Class && Own &&
           (Class->getCanonicalDecl() == Own->getCanonicalDecl() ||
            (Own->hasDefinition() && Own->isDerivedFrom(Class)));
  }

  /// Whether what the holder holds stays when \p Other is given to what is
  /// called on the holder, for a parameter of type \p Parameter: harmless only
  /// when it can carry nothing of it, or is an object made there or a local
  /// that stays, and points at none outside. A closure is given it.
  bool receiverStays(const Expr *Other, QualType Parameter) {
    const Expr *Bare = Other->IgnoreParenImpCasts();
    if (isa<CXXNullPtrLiteralExpr, GNUNullExpr>(Bare) ||
        Bare->isNullPointerConstant(Context, Expr::NPC_ValueDependentIsNotNull))
      return true;
    if (const CXXRecordDecl *Closure = closureGiven(Other))
      return closureReceives(Closure);
    if (asksParts() && partGivenTo(Other, Parameter))
      return false;
    if (partOfHolder(Other))
      return true;
    const QualType Given = Parameter.getNonReferenceType();
    const QualType Pointee = Given->getPointeeType();
    if (const auto *Function =
            Pointee.isNull() ? Given->getAs<FunctionProtoType>()
                             : Pointee->getAs<FunctionProtoType>())
      return llvm::none_of(Function->param_types(), [&](QualType Each) {
        return mayHold(Each);
      });
    const bool bPointer = Given->isPointerType();
    const QualType Object = bPointer ? Pointee : Given;
    // (Another object of the holder's class, or of a base of it, by value or to
    // const, which keeps nothing of it, is asked as what it is.)
    const bool bChangeable = (Parameter->isReferenceType() || bPointer) &&
                             !Object.isConstQualified();
    if ((bChangeable || !holdersClass(Object)) && takesContent(Object))
      return false;
    if (!mayHold(Given))
      // (Whether it can keep the address: keepsNoAddress.)
      return true;
    // Written to: a local that stays, or an object made in the expression.
    const bool bWritten = (bPointer || Parameter->isReferenceType()) &&
                          !Object.isConstQualified();
    const Expr *Named = withoutKeeping(Other);
    if (bWritten && !(Named->isPRValue() && !bPointer) &&
        !storedStays(Named, EWhat::Content))
      return false;
    if (!Object->isVoidType() && !copySharesPointees(Object, Context))
      return true;
    return !bPointer && pointsWithin(Other);
  }

  /// What is done with the holder, a part of it or what it holds by giving it
  /// to a call: the one list of what a call can do with it. Only what a
  /// declaration or the language says is harmless keeps it local (givenStays);
  /// everything else leaves.
  enum class EGiven : uint8_t {
    /// The object a named member function is called on: a use of the holder
    /// by its own class.
    CalledOn,
    /// To a parameter declared to run it in place.
    RunInPlace,
    /// To a parameter declared DMibNotGivenBack, verified in its body.
    NotGivenBack,
    /// To a comparison operator, to const, or its object.
    Compared,
    /// To a swap, with another object that can hold it: which must stay too.
    Swapped,
    /// Its value (a closure, a function object, a view) to a parameter
    /// declared to keep it: held by the object that is called on.
    ValueKept,
    /// By value: the callee's own copy.
    ByValue,
    /// To a parameter to const that nothing of the above is said of: what the
    /// holder holds can be copied out of it, and no body reports that.
    ToConst,
    /// By a changeable reference or pointer, declared to keep it or not.
    Changeable,
    /// What can't be told: a variadic argument, the object of a pointer to
    /// member.
    Unknown,
  };
  static bool comparison(const FunctionDecl *Callee) {
    switch (Callee ? Callee->getOverloadedOperator() : OO_None) {
    case OO_EqualEqual:
    case OO_ExclaimEqual:
    case OO_Less:
    case OO_LessEqual:
    case OO_Greater:
    case OO_GreaterEqual:
    case OO_Spaceship:
      return true;
    default:
      return false;
    }
  }
  /// \p iParameter of \p Callee (null: not told), of type \p Parameter (null:
  /// none), of the call or construction \p Made; \p bObject: the object.
  EGiven givenAs(const Expr *Made, const FunctionDecl *Callee,
                 unsigned iParameter, QualType Parameter, bool bObject) const {
    if (bObject) {
      if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
          Method && Method->isConst() && comparison(Method))
        return EGiven::Compared;
      return Callee ? EGiven::CalledOn : EGiven::Unknown;
    }
    if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
        Method && iParameter == 0 && Method->isExplicitObjectMemberFunction())
      return EGiven::CalledOn;
    if (Parameter.isNull())
      return EGiven::Unknown;
    if (Callee && (runsInPlaceParameter(Callee, iParameter) ||
                   runsHeldFunctionsParameter(Callee, iParameter)))
      return EGiven::RunInPlace;
    const bool bIndirect =
        Parameter->isReferenceType() || Parameter->isPointerType();
    const bool bConst =
        bIndirect && Parameter->getPointeeType().isConstQualified();
    // (Declared to keep it: by a reference, to const or changeable, the local
    // that keeps it has it until it ends, R121.)
    if (Callee && keepsValueOf(Callee, iParameter) &&
        (!Parameter->isPointerType() || bConst ||
         !keepsArgumentItself(Callee, iParameter) ||
         keepsCopyOfArgument(Callee, iParameter)))
      return EGiven::ValueKept;
    if (!bIndirect)
      return EGiven::ByValue;
    if (Callee && notGivenBackParameter(Callee, iParameter))
      return EGiven::NotGivenBack;
    // (Declared to keep the entries of the collection it is given: as the object
    // of a member function.)
    if (Parameter->isReferenceType() && localKeepsParameter(Callee, iParameter))
      return EGiven::CalledOn;
    if (bConst)
      // (An operator that is written is a function as any other: its name says
      // nothing of what it does. Asked where such a one takes what it is given.)
      return comparison(Callee) && !(bUntoldLeaves && Callee->isUserProvided())
                 ? EGiven::Compared
                 : EGiven::ToConst;
    if (const auto *Call = dyn_cast<CallExpr>(Made);
        Call && swappedArguments(Call).first &&
        carries(swappedArguments(Call).first->getType()) &&
        carries(swappedArguments(Call).second->getType()))
      return EGiven::Swapped;
    return EGiven::Changeable;
  }

  /// Whether what a parameter of type \p Parameter, by reference or pointer,
  /// is given can't be, or hold, what must stay. A name or an address of the
  /// holder is it whatever it is given as: a base, its bytes.
  bool nothingGiven(QualType Parameter, EWhat What) const {
    const QualType Pointee = Parameter->getPointeeType();
    // (Of what is declared to keep its entries, a number or a text of an entry
    // read by a reference to const: formatted, logged, R271.)
    if (What != EWhat::Content &&
        !(KeepsOf && What == EWhat::Object && Parameter->isLValueReferenceType() &&
          Pointee.isConstQualified()))
      return false;
    if (Holds == EHolds::OfResult)
      return !canHoldOfResult(Context.getPointerType(Pointee), Context);
    return !Pointee->isVoidType() && !carries(Pointee);
  }

  /// Whether what is given to const to \p Callee, called or constructed by
  /// \p Made, is lent for the call: with KeptConstParameters off to a function
  /// without a body in the translation unit (runsNoBodyHere).
  static bool lentToConst(const Expr *Made, const FunctionDecl *Callee) {
    if (vocabulary().KeptConstParameters)
      return false;
    const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
    // (What a function object made of any other runs can't be told: that isn't
    // "no body", as of a function pointer.)
    if (Method && Method->getOverloadedOperator() == OO_Call &&
        erasesCallable(Method->getParent()))
      return false;
    const auto *Called = dyn_cast<CallExpr>(Made);
    const auto *Named =
        Called ? dyn_cast<MemberExpr>(Called->getCallee()->IgnoreParens())
               : nullptr;
    return runsNoBodyHere(Made, Callee,
                          Method && Method->isVirtual() &&
                              !(Named && Named->hasQualifier()));
  }

  /// What an object can do with what the holder holds when it is handed that.
  enum class ETakes : uint8_t {
    /// Nothing: its class is seen whole, and no part of it can have it.
    Cant,
    /// Hold it, or be called with it.
    Can,
    /// Its class isn't seen whole: not complete, or the object can be of
    /// another one that is derived from it.
    Untold,
  };

  /// The one answer to whether an object of \p Type can take what the holder
  /// holds, asked of the object a function is called on and of every operand.
  /// \p bExact: it is of that class itself, not of one derived from it (which
  /// one with virtual functions that isn't final, and one without a member, can
  /// be a base of). \p bChangeable: not const, which a mutable member, a pointer,
  /// a reference and an owner don't pass on. \p bCalled: it can be called.
  ETakes takes(QualType Type, bool bExact, bool bChangeable, bool bCalled,
               llvm::SmallPtrSetImpl<const CXXRecordDecl *> &Asked) const {
    if (Type.isNull())
      return ETakes::Untold;
    Type = QualType(Type->getBaseElementTypeUnsafe(), 0);
    if (const auto *Atomic = Type->getAs<AtomicType>())
      Type = Atomic->getValueType();
    if (Type->isDependentType())
      return ETakes::Untold;
    if (Type->isVoidType())
      return bChangeable ? ETakes::Can : ETakes::Cant;
    const QualType Pointee = Type->getPointeeType();
    if (!Pointee.isNull()) {
      if (const auto *Function = Pointee->getAs<FunctionProtoType>())
        return llvm::any_of(Function->param_types(),
                            [&](QualType Each) { return mayHold(Each); })
                   ? ETakes::Can
                   : ETakes::Cant;
      if (bChangeable && !Type->isReferenceType() && mayHold(Type))
        return ETakes::Can;
      return takes(Pointee, /*bExact=*/false, !Pointee.isConstQualified(),
                   bCalled, Asked);
    }
    const CXXRecordDecl *Class = Type->getAsCXXRecordDecl();
    if (!Class)
      return bChangeable && mayHold(Type) ? ETakes::Can : ETakes::Cant;
    if (ownValue(Type))
      return ETakes::Cant;
    if (!Class->hasDefinition())
      return ETakes::Untold;
    Class = Class->getDefinition();
    if (bChangeable && mayHold(Type))
      return ETakes::Can;
    // (A function object is a value: what it holds is replaced by a changeable
    // one only.)
    if (erasesCallable(Class))
      return callTakes(Class) ? ETakes::Can : ETakes::Cant;
    if (ownerKindOf(Type, Context) != EOwnerKind::None) {
      const auto *Owner = dyn_cast<ClassTemplateSpecializationDecl>(Class);
      if (!Owner || Owner->getTemplateArgs().size() == 0 ||
          Owner->getTemplateArgs()[0].getKind() != TemplateArgument::Type)
        return ETakes::Untold;
      const QualType Owned = Owner->getTemplateArgs()[0].getAsType();
      return takes(Owned, /*bExact=*/false, !Owned.isConstQualified(), bCalled,
                   Asked);
    }
    if (!bExact &&
        ((Class->isPolymorphic() && !Class->isEffectivelyFinal()) ||
         (Class->isEmpty() && !Class->isEffectivelyFinal())))
      return ETakes::Untold;
    if (bCalled && callable(Type) && callTakes(Class))
      return ETakes::Can;
    if (!Asked.insert(Class).second)
      return ETakes::Cant;
    for (const FieldDecl *Each : Class->fields())
      if (const ETakes Part =
              takes(Each->getType(), /*bExact=*/true,
                    bChangeable || Each->isMutable(), /*bCalled=*/true, Asked);
          Part != ETakes::Cant)
        return Part;
    for (const CXXBaseSpecifier &Base : Class->bases())
      if (const ETakes Part = takes(Base.getType(), /*bExact=*/true, bChangeable,
                                    bCalled, Asked);
          Part != ETakes::Cant)
        return Part;
    return ETakes::Cant;
  }

  /// Whether \p Object is of the class it is written as itself: a variable, a
  /// member, an element, what is made there; not what a reference or a pointer
  /// leads to, but for a local name of one of these.
  static bool exactObject(const Expr *Object) {
    for (int Depth = 0; Object && Depth < 16; ++Depth) {
      Object = withoutKeeping(Object);
      if (Object->isPRValue())
        return !Object->getType()->isPointerType();
      if (const auto *Name = dyn_cast<DeclRefExpr>(Object)) {
        const auto *Variable = dyn_cast<VarDecl>(Name->getDecl());
        if (!Variable || !Variable->getType()->isReferenceType())
          return Variable;
        if (isa<ParmVarDecl>(Variable) || !Variable->hasLocalStorage())
          return false;
        Object = Variable->getInit();
        continue;
      }
      if (const auto *Member = dyn_cast<MemberExpr>(Object))
        return isa<FieldDecl, VarDecl>(Member->getMemberDecl()) &&
               !Member->getMemberDecl()->getType()->isReferenceType();
      if (const auto *Element = dyn_cast<ArraySubscriptExpr>(Object))
        return Element->getBase()->IgnoreParenImpCasts()->getType()->isArrayType();
      return false;
    }
    return false;
  }

  /// Whether the object \p Object that \p Method is called on can take none of
  /// what the call is given: asked of the class it is written as, which the
  /// function can be of a base of.
  bool objectTakesNothing(const CXXMethodDecl *Method, const Expr *Object) const {
    Object = withoutKeeping(Object);
    QualType Type = Object->getType().getNonReferenceType();
    const bool bPointer = Type->isPointerType();
    if (bPointer)
      Type = Type->getPointeeType();
    llvm::SmallPtrSet<const CXXRecordDecl *, 8> Asked;
    return takes(Type, !bPointer && exactObject(Object), !Method->isConst(),
                 /*bCalled=*/false, Asked) == ETakes::Cant;
  }

  /// Whether what the holder holds stays when \p Given is handed to a function
  /// beside it, for a parameter of type \p Parameter.
  bool besideStays(const Expr *Given, QualType Parameter) {
    if (emptyCallable(Given))
      return true;
    if (closureGiven(Given))
      return receiverStays(Given, Parameter);
    // (A part of the holder, whatever the object can take of its content.)
    if (asksParts() && partGivenTo(Given, Parameter))
      return false;
    const bool bReference = Parameter->isReferenceType();
    const QualType Object = Parameter.getNonReferenceType();
    auto Takes = [&](bool bExact) {
      llvm::SmallPtrSet<const CXXRecordDecl *, 8> Asked;
      return takes(Object, bExact, bReference && !Object.isConstQualified(),
                   /*bCalled=*/true, Asked);
    };
    const ETakes Answer = Takes(!bReference || exactObject(Given));
    if (Answer == ETakes::Cant && !takesContent(Object))
      return true;
    // (A local that stays, whatever its class is a base of, or what points to
    // such ones only.)
    if (Answer == ETakes::Untold && !pointsWithin(Given) &&
        !(Takes(/*bExact=*/true) == ETakes::Cant &&
          storedStays(withoutKeeping(Given), EWhat::Content)))
      return false;
    return receiverStays(Given, Parameter);
  }

  /// Whether \p Given is a function object, made of any other, that is empty.
  static bool emptyCallable(const Expr *Given) {
    Given = withoutKeeping(Given);
    if (!erasesCallable(Given->getType()->getAsCXXRecordDecl()))
      return false;
    if (const auto *Construct = dyn_cast<CXXConstructExpr>(Given))
      return Construct->getNumArgs() == 0;
    return isa<CXXScalarValueInitExpr, ImplicitValueInitExpr>(Given);
  }

  /// Whether \p Callee can take away the container, or the part of it, that it is
  /// given for its parameter \p i: unless all that the parameter declares is that
  /// the result is of it (onlyGivenBack), which is asked where the call gives it.
  /// (One that is declared to keep it, not to give it back, or to run it in place
  /// is answered by givenAs before.)
  bool takenAway(const FunctionDecl *Callee, unsigned i) const {
    return bUntoldLeaves && !(Callee && onlyGivenBack(Callee, i));
  }

  /// Whether the holder stays when its operand \p iOperand of \p Made is given to
  /// const: it is lent for the call (lentToConst), and what it holds comes out of
  /// that call by none of the ways it has (R184, R202): what it gives, unless a
  /// declaration says where that comes from (4.3.4a; fresh storage says nothing
  /// of what is put in it); any other operand and the object a member function
  /// is called on, asked by what it can do (takes).
  bool lentStays(const Expr *Made, const FunctionDecl *Callee,
                 llvm::function_ref<QualType(unsigned)> ParameterOf,
                 llvm::ArrayRef<const Expr *> Operands, unsigned iOperand,
                 unsigned Offset) {
    // (A container's elements: what a function that declares nothing is given by
    // reference or pointer to const it doesn't keep, which its body is asked,
    // 4.3.4.)
    if (!Linked && !lentToConst(Made, Callee))
      return false;
    // (Of a constructor what it makes, asked by the caller.)
    if (const auto *Call = dyn_cast<CallExpr>(Made);
        Call && carries(Call->getCallReturnType(Context)) &&
        !declaresResultSources(Callee) && !stays(Made, EWhat::Content))
      return false;
    for (unsigned i = 0; i < Operands.size(); ++i) {
      if (i == iOperand)
        continue;
      if (i < Offset) {
        const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
        if (Method && !objectTakesNothing(Method, Operands[i]) &&
            !storedStays(withoutKeeping(Operands[i]), EWhat::Content))
          return false;
        continue;
      }
      const QualType Other = ParameterOf(i);
      if (Other.isNull())
        return false;
      if (!notGivenBackParameter(Callee, i - Offset) &&
          !besideStays(Operands[i], Other) &&
          !(Linked && Operands[i]->isLValue() &&
            linkedInto(Operands[i], /*bContent=*/true)))
        return false;
    }
    return true;
  }

  /// Whether an object of class \p Class can use what a member of it refers to
  /// by itself: by a destructor or a member function that is written.
  static bool usesWhatItHolds(const CXXRecordDecl *Class) {
    if (!Class || !Class->hasDefinition())
      return true;
    Class = Class->getDefinition();
    if (llvm::any_of(Class->methods(), [](const CXXMethodDecl *Method) {
          return Method->isUserProvided() && !Method->isStatic() &&
                 !isa<CXXConstructorDecl>(Method);
        }) ||
        llvm::any_of(Class->decls(), [](const Decl *Each) {
          const auto *Template = dyn_cast<FunctionTemplateDecl>(Each);
          return Template &&
                 !isa<CXXConstructorDecl>(Template->getTemplatedDecl());
        }))
      return true;
    return llvm::any_of(Class->bases(), [](const CXXBaseSpecifier &Base) {
      return usesWhatItHolds(Base.getType()->getAsCXXRecordDecl());
    });
  }

  static bool plainLocalPointer(const Expr *Place) {
    const auto *Named = dyn_cast<DeclRefExpr>(Place->IgnoreParenImpCasts());
    const auto *Variable = Named ? dyn_cast<VarDecl>(Named->getDecl()) : nullptr;
    return Variable && Variable->hasLocalStorage() &&
           Variable->getType()->isPointerType();
  }
  /// What a part of type \p Type of what holds the address is.
  static EWhat partOfHolding(QualType Type) {
    if (Type->isReferenceType())
      return EWhat::Object;
    return Type->isPointerType() && !Type->getPointeeType()->isPointerType()
               ? EWhat::Address
               : EWhat::Holding;
  }
  /// Whether \p Above, what is done with \p E, a plain object or an array that
  /// holds the holder's address (EWhat::Holding), keeps it local: the closed
  /// list. A part of it, asked in turn; a copy the compiler makes, which a
  /// local is made with, or its address in a local; captured, its names in the
  /// body are asked; given to a parameter declared to run it in place or not to
  /// give it back; replaced; discarded. Handed on in any other way it leaves.
  bool holdingStaysIn(const Expr *Above, const Expr *E) {
    auto Same = [&] { return stays(Above, EWhat::Holding); };
    if (const auto *Cast = dyn_cast<CastExpr>(Above))
      switch (Cast->getCastKind()) {
      case CK_ToVoid:
        return true;
      case CK_NoOp:
      case CK_LValueToRValue:
      case CK_ArrayToPointerDecay:
        return Same();
      default:
        return false;
      }
    if (const auto *Member = dyn_cast<MemberExpr>(Above)) {
      const auto *Field = dyn_cast<FieldDecl>(Member->getMemberDecl());
      return Field && (isIndependentType(Field->getType(), Context) ||
                       stays(Above, partOfHolding(Field->getType())));
    }
    if (const auto *Construct = dyn_cast<CXXConstructExpr>(Above))
      return Construct->getConstructor()->isCopyOrMoveConstructor() &&
             !Construct->getConstructor()->isUserProvided() && Same();
    if (const auto *Call = dyn_cast<CallExpr>(Above)) {
      const FunctionDecl *Callee = Call->getDirectCallee();
      const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
      const unsigned Offset = isa<CXXOperatorCallExpr>(Call) && Method &&
                                      Method->isImplicitObjectMemberFunction()
                                  ? 1
                                  : 0;
      if (Offset == 1 && Call->getArg(0) == E)
        return Method->isCopyAssignmentOperator() ||
               Method->isMoveAssignmentOperator();
      for (unsigned i = Offset; Callee && i < Call->getNumArgs(); ++i)
        if (Call->getArg(i) == E && i - Offset < Callee->getNumParams())
          return runsInPlaceParameter(Callee, i - Offset) ||
                 notGivenBackParameter(Callee, i - Offset);
      return false;
    }
    switch (Above->getStmtClass()) {
    case Stmt::ParenExprClass:
    case Stmt::ExprWithCleanupsClass:
    case Stmt::ConstantExprClass:
    case Stmt::MaterializeTemporaryExprClass:
    case Stmt::CXXBindTemporaryExprClass:
    case Stmt::DesignatedInitExprClass:
    case Stmt::CompoundLiteralExprClass:
      return Same();
    case Stmt::InitListExprClass:
    case Stmt::CXXParenListInitExprClass:
      return !usedAroundList(Above) && Same();
    case Stmt::ArraySubscriptExprClass:
      return stays(Above, partOfHolding(Above->getType()));
    case Stmt::UnaryOperatorClass:
      switch (cast<UnaryOperator>(Above)->getOpcode()) {
      case UO_AddrOf:
        return Same();
      case UO_Deref:
        return stays(Above, partOfHolding(Above->getType()));
      default:
        return false;
      }
    case Stmt::ConditionalOperatorClass:
      return Same();
    case Stmt::LambdaExprClass:
    case Stmt::UnaryExprOrTypeTraitExprClass:
    case Stmt::CXXNoexceptExprClass:
      return true;
    default:
      return false;
    }
  }
  static bool usesClass(QualType Type) {
    const CXXRecordDecl *Class =
        Type->getBaseElementTypeUnsafe()->getAsCXXRecordDecl();
    return Class && usesWhatItHolds(Class);
  }
  /// Whether the class the initializer list \p List makes, or one that a list
  /// around it makes, can use what it holds (usesWhatItHolds).
  bool usedAroundList(const Expr *List) const {
    DynTypedNode Node = DynTypedNode::create(*List);
    for (int Depth = 0; Depth < 24; ++Depth) {
      if (const auto *Made = Node.get<Expr>();
          Made && usesClass(Made->getType()))
        return true;
      const auto Parents = parentsOf(Context, Node);
      if (Parents.empty() || !Parents[0].get<Expr>() ||
          !isa<InitListExpr, CXXParenListInitExpr, DesignatedInitExpr,
               ImplicitCastExpr, MaterializeTemporaryExpr,
               CXXBindTemporaryExpr>(Parents[0].get<Expr>()))
        return false;
      Node = Parents[0];
    }
    return false;
  }

  /// The holder copied or moved to another by \p Copy, a constructor or an
  /// assignment, leaves: over when it is known to copy what it holds then and
  /// there (copiedByDeclaration); one that is written can keep its address.
  bool copiedAtCall(const CXXMethodDecl *Copy) {
    return copiedByDeclaration(Copy) && over();
  }

  /// Of \p Call, a call of a function that calls a closure of this function
  /// with what it is given (closureCalls): whether \p Given stays by what the
  /// closure does with the parameters that name it; nothing when it isn't one,
  /// or gives it to none of them.
  std::optional<bool> handedOnStays(const CallExpr *Call, const Expr *Given,
                                    EWhat What) {
    std::optional<bool> Stays;
    for (const Expr *Argument : Call->arguments()) {
      const CXXRecordDecl *Closure =
          Argument->getType().getNonReferenceType()->getAsCXXRecordDecl();
      if (Argument == Given || !Closure || !Closure->isLambda())
        continue;
      const CXXMethodDecl *Written = Closure->getLambdaCallOperator();
      if (!Written || !writtenHere(Written))
        continue;
      llvm::SmallVector<const CXXMethodDecl *, 2> Operators{Written};
      if (const FunctionTemplateDecl *Generic =
              Closure->getDependentLambdaCallOperator()) {
        Operators.clear();
        for (const FunctionDecl *Each : snapshotOf(Generic->specializations()))
          Operators.push_back(cast<CXXMethodDecl>(Each));
      }
      for (const CClosureCall &Each : closureCalls(Closure, Context)) {
        if (Each.Site != Call)
          continue;
        for (const CXXMethodDecl *Operator : Operators)
          for (const ParmVarDecl *Parameter : Operator->parameters())
            if (argumentOf(Each, Parameter) == Given)
              Stays = Stays.value_or(true) && variableStays(Parameter, What);
      }
    }
    return Stays;
  }

  /// Whether what \p Callee, called or constructing by \p Made, is given as
  /// its operand \p iOperand (the object first of a member function) stays.
  bool givenStays(const Expr *Made, const FunctionDecl *Callee,
                  const FunctionProtoType *Type,
                  llvm::ArrayRef<const Expr *> Operands, unsigned iOperand,
                  bool bObjectFirst, EWhat What) {
    const auto *Construct = dyn_cast<CXXConstructExpr>(Made);
    const unsigned Offset = bObjectFirst ? 1 : 0;
    const bool bObject = iOperand < Offset;
    const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
    auto ParameterOf = [&](unsigned i) {
      if (i < Offset)
        return QualType();
      if (Callee && i - Offset < Callee->getNumParams())
        return Callee->getParamDecl(i - Offset)->getType();
      if (!Callee && Type && i - Offset < Type->getNumParams())
        return Type->getParamType(i - Offset);
      return QualType();
    };
    // (What the holder holds, or a part of it, given back to a function of the
    // holder itself, an element to remove from its list: that has it already.
    // The call is asked
    // by the holder's own name there.)
    if (!Construct && !bObject && bObjectFirst && Method &&
        What != EWhat::Holding && Holds == EHolds::Kept &&
        objectNamedBy(Operands[0], Context) == Holder)
      return true;
    const QualType Parameter = ParameterOf(iOperand);
    const EGiven Given =
        givenAs(Made, Callee, bObject ? 0 : iOperand - Offset, Parameter, bObject);
    // What it is made: of a constructor the object.
    if (Construct) {
      const CXXConstructorDecl *Constructor = Construct->getConstructor();
      // (A share given to what isn't an owner itself is asked as of any function,
      // R197, R202 (e); what is made then as an object, localOwnerStaysLocal.)
      if (Holds == EHolds::Ownership &&
          (Constructor->isCopyOrMoveConstructor() ||
           carries(Construct->getType()) || !vocabulary().KeptConstParameters ||
           Given != EGiven::ToConst))
        return !Constructor->isCopyOrMoveConstructor() ||
               !carries(Construct->getType());
      // The whole holder copied or moved: another holder.
      if (Constructor->isCopyOrMoveConstructor() && What == EWhat::Object &&
          Context.hasSameUnqualifiedType(Construct->getType(),
                                         Holder->getType()))
        return copyOnlyRun(Construct) || copiedAtCall(Constructor) ||
               (Linked && linkedCopy(Construct));
      if (Constructor->isCopyOrMoveConstructor())
        return !carries(Construct->getType()) ||
               stays(Construct, EWhat::Content) || copiedAtCall(Constructor);
      // (What is made can use the holder as long as it lives, or keep what it
      // is given of what that holds.)
      if (Linked && What == EWhat::Address &&
          keepsArgument(Callee, iOperand - Offset))
        return linkedCopy(Construct);
      switch (Given) {
      case EGiven::RunInPlace:
      case EGiven::NotGivenBack:
      case EGiven::Compared:
        if (What != EWhat::Content)
          return true;
        break;
      case EGiven::ValueKept:
        // (Given by reference it is kept by the local that is made, until that
        // ends: R121. Its address is a way out.)
        if (What == EWhat::Address)
          return false;
        break;
      case EGiven::ToConst:
        if (!nothingGiven(Parameter, What) &&
            (takenAway(Callee, iOperand - Offset) ||
             !lentStays(Construct, Callee, ParameterOf, Operands, iOperand,
                        Offset)))
          return false;
        break;
      case EGiven::Changeable:
        if (!nothingGiven(Parameter, What))
          return false;
        break;
      case EGiven::ByValue:
        if (What != EWhat::Content)
          return false;
        break;
      case EGiven::CalledOn:
      case EGiven::Swapped:
      case EGiven::Unknown:
        return false;
      }
      return !carries(Construct->getType()) || stays(Construct, EWhat::Content);
    }
    // A closure of this function: its parameter is another name of what the
    // call gives it, followed in its body (each instantiation's).
    if (!bObject && Method && Method->getParent()->isLambda() &&
        iOperand - Offset < Callee->getNumParams())
      if (const ParmVarDecl *Alias = Callee->getParamDecl(iOperand - Offset);
          Callee->getBody() && writtenHere(Method))
        return variableStays(Alias, What);
    // Handed on to such a closure by what calls it (`std::invoke(f, Holder)`):
    // the same, of each parameter that is given it.
    if (const auto *Call = dyn_cast<CallExpr>(Made); Call && !bObject)
      if (const std::optional<bool> Stays =
              handedOnStays(Call, Operands[iOperand], What))
        return *Stays;
    if (bObject && What != EWhat::Content && releasesOwned(Callee))
      return false;
    // Its value goes into the result (DMibResultHoldsCopyOfArgument): what is
    // done with that is done with it, and nothing else is; what is put into it
    // later isn't there when the copy shares nothing.
    if (!bObject && Holds != EHolds::Ownership &&
        resultHoldsCopyOfParameter(Callee, iOperand - Offset) &&
        !resultDesignatesParameter(Callee, iOperand - Offset) &&
        !keepsValueOf(Callee, iOperand - Offset)) {
      bIntoResult = true;
      return !carries(Made->getType()) || stays(Made, EWhat::Content) ||
             (sharesNothing(Parameter.getNonReferenceType(), Context) && over());
    }
    // Kept by the object it is called on; by nothing but the call of a free
    // function (what it gives ends with the expression, or it leaves).
    // (Of an owner a share: R197.)
    if (Linked && What == EWhat::Address && bObjectFirst && !bObject &&
        keepsArgument(Callee, iOperand - Offset))
      return linkedInto(Operands[0]);
    if (Given == EGiven::ValueKept)
      // (Given by reference it is kept by the local object the call is made on,
      // until that ends: R121. Its address is a way out.)
      // (Of what is declared to keep its entries, the address of one that is given
      // as a value, of which a copy is kept: `Pointers.f_Insert(&Entry)`.)
      return bObjectFirst &&
             (What != EWhat::Address ||
              (KeepsOf && keepsCopyOfArgument(Callee, iOperand - Offset) &&
               Parameter->isReferenceType() &&
               Parameter->getPointeeType()->isPointerType())) &&
             storedStays(Operands[0], EWhat::Content);
    // What the call gives of it: by its declaration; of a callee that isn't
    // told, anything (R62).
    const QualType Result = Made->getType();
    // (Run in place: what is declared; else the callable gives it.)
    const bool bGives =
        !ownNumber(Made, Method, Operands[iOperand], Given) &&
        (!Callee || givesArgumentBack(Callee, iOperand) ||
         (Given != EGiven::RunInPlace && !givesNothingBack(Callee, iOperand)));
    // (A number or a base of an entry that is read by a reference to const: what
    // the call gives can refer to it. Not the object it is called on, given back,
    // where the result's type is neither the argument's nor a base of it, R275.)
    if (KeepsOf && !bGives && What == EWhat::Object && carriesAt(Made) &&
        !bObject && nothingGiven(Parameter, What) &&
        !(bObjectFirst &&
          Context.hasSameUnqualifiedType(Result, Operands[0]->getType()) &&
          // (As it is before its cast to a base.)
          !sameOrBase(Result,
                      Operands[iOperand]->IgnoreParenImpCasts()->getType()) &&
          !sameOrBase(Result, Parameter->getPointeeType())))
      return stays(Made, valueOf(What, Result, Made->isGLValue())) &&
             givenItselfStays(Made, Callee, Parameter, Given, ParameterOf,
                              Operands, iOperand, Offset, What);
    if (bGives && carriesAt(Made) && !intoOwnElement(Made)) {
      if (!stays(Made, valueOf(What, Result, Made->isGLValue()))) {
        // (Over by what is done with the result says nothing of the call.)
        if (!bOver)
          return false;
        bOver = false;
        return givenItselfStays(Made, Callee, Parameter, Given, ParameterOf,
                                Operands, iOperand, Offset, What) &&
               over();
      }
    }
    return givenItselfStays(Made, Callee, Parameter, Given, ParameterOf,
                            Operands, iOperand, Offset, What);
  }

  /// Whether \p E is the container itself, by the parameter's own name.
  bool namesContainer(const Expr *E) const {
    for (E = E->IgnoreParenImpCasts();;) {
      const auto *Operator = dyn_cast<UnaryOperator>(E);
      if (!Operator || (Operator->getOpcode() != UO_Deref &&
                        Operator->getOpcode() != UO_AddrOf))
        break;
      E = Operator->getSubExpr()->IgnoreParenImpCasts();
    }
    const auto *Named = dyn_cast<DeclRefExpr>(E);
    return Named && Named->getDecl() == Holder;
  }

  /// Whether \p Made, a call of \p Method on \p Object, gives a number that the
  /// container tells of itself: its length, not what an entry holds. One that
  /// isn't declared to give an entry or a part.
  bool ownNumber(const Expr *Made, const CXXMethodDecl *Method,
                 const Expr *Object, EGiven Given) const {
    return KeepsOf && Method && Given == EGiven::CalledOn &&
           Made->isPRValue() && Made->getType()->isIntegralOrEnumerationType() &&
           (namesContainer(Object) ||
            goesOverEntries(Object)) &&
           !givesArgumentBack(Method, 0) && !flow::localDeclaredEntries(Method);
  }

  /// Whether \p Given is an element of the holder itself, also one just
  /// assigned: what gets into it is in the holder.
  bool ownElement(const Expr *Given) const {
    for (int Depth = 0; Depth < 16; ++Depth) {
      Given = withoutKeeping(Given);
      const auto *Call = dyn_cast_or_null<CXXOperatorCallExpr>(Given);
      if (!Call || Call->getNumArgs() == 0)
        return false;
      if (Call->getOperator() == OO_Subscript)
        return objectNamedBy(Call->getArg(0), Context) == Holder;
      if (Call->getOperator() != OO_Equal)
        return false;
      Given = Call->getArg(0);
    }
    return false;
  }

  /// Whether what the assignment \p Made gives is only assigned to another
  /// element of the holder itself (`H[A] = H[B] = Value`), the last of them a
  /// statement of its own.
  bool intoOwnElement(const Expr *Made) const {
    TraversalKindScope AsIs(Context, TK_AsIs);
    bool bAny = false;
    for (int Depth = 0; Depth < 16; ++Depth) {
      const auto Parents = parentsOf(Context, *Made);
      const Expr *Above =
          Parents.size() == 1 ? Parents[0].get<Expr>() : nullptr;
      if (!Above)
        return bAny && Parents.size() == 1 && Parents[0].get<CompoundStmt>();
      const auto *Construct = dyn_cast<CXXConstructExpr>(Above);
      if (isa<MaterializeTemporaryExpr, CXXBindTemporaryExpr, ImplicitCastExpr,
              ParenExpr, ExprWithCleanups>(Above) ||
          (Construct &&
           Construct->getConstructor()->isCopyOrMoveConstructor())) {
        Made = Above;
        continue;
      }
      const auto *Assign = dyn_cast<CXXOperatorCallExpr>(Above);
      const auto *Element = Assign && Assign->getOperator() == OO_Equal &&
                                    Assign->getNumArgs() == 2 &&
                                    Assign->getArg(1) == Made
                                ? dyn_cast<CXXOperatorCallExpr>(
                                      Assign->getArg(0)->IgnoreParenImpCasts())
                                : nullptr;
      if (!Element || Element->getOperator() != OO_Subscript ||
          objectNamedBy(Element->getArg(0), Context) != Holder)
        return false;
      bAny = true;
      Made = Assign;
    }
    return false;
  }

  /// Whether the copy \p Copy is a parameter's by value that is declared to run
  /// what it holds before the call returns, and to keep none.
  bool copyOnlyRun(const Expr *Copy) const {
    TraversalKindScope AsIs(Context, TK_AsIs);
    for (int Depth = 0; Depth < 4; ++Depth) {
      const auto Parents = parentsOf(Context, *Copy);
      const Expr *Above =
          Parents.size() == 1 ? Parents[0].get<Expr>() : nullptr;
      if (isa_and_nonnull<MaterializeTemporaryExpr, CXXBindTemporaryExpr,
                          ImplicitCastExpr, ParenExpr>(Above)) {
        Copy = Above;
        continue;
      }
      const auto *Call = dyn_cast_or_null<CallExpr>(Above);
      const FunctionDecl *Callee = Call ? Call->getDirectCallee() : nullptr;
      if (!Callee)
        return false;
      const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
      const unsigned Offset = isa<CXXOperatorCallExpr>(Call) && Method &&
                                      Method->isImplicitObjectMemberFunction()
                                  ? 1
                                  : 0;
      for (unsigned k = Offset; k < Call->getNumArgs(); ++k)
        if (Call->getArg(k) == Copy)
          return k - Offset < Callee->getNumParams() &&
                 runsHeldFunctionsParameter(Callee, k - Offset);
      return false;
    }
    return false;
  }

  /// Of givenStays: whether it stays by what the call itself can do with it,
  /// whatever it gives. Harmless by the declaration of the parameter, or a
  /// member function of the holder that is given nothing that can take what it
  /// holds (receiverStays) or keep its address (keepsNoAddress).
  bool givenItselfStays(const Expr *Made, const FunctionDecl *Callee,
                        QualType Parameter, EGiven Given,
                        llvm::function_ref<QualType(unsigned)> ParameterOf,
                        llvm::ArrayRef<const Expr *> Operands,
                        unsigned iOperand, unsigned Offset, EWhat What) {
    const bool bObjectFirst = Offset == 1;
    // (The object that a shared owner owns is a parameter of its member functions
    // like any other: none declares what it does with it, R215 (a). Temporary,
    // until the bodies of the class are checked, 7.2.1g: R218, Q164. Of the
    // holder itself a member function that is given nothing is harmless, 7.5.3.)
    // Asked of the object, whatever class of it the function is of.
    // (One that is declared to keep what it is given puts that into the object:
    // no way out as long as nothing was put there before.)
    auto OwnedObject = [&] {
      const QualType Type =
          withoutKeeping(Operands[iOperand])->getType().getNonReferenceType();
      const CXXRecordDecl *Class = Type->isPointerType()
                                       ? Type->getPointeeCXXRecordDecl()
                                       : Type->getAsCXXRecordDecl();
      if (!Class || !Class->hasDefinition())
        return false;
      Class = Class->getDefinition();
      return Class->getCanonicalDecl() == Owned->getCanonicalDecl() ||
             Class->isDerivedFrom(Owned) || Owned->isDerivedFrom(Class);
    };
    auto OnlyPutsInto = [&] {
      bool bKeeps = false;
      for (unsigned i = Offset; i < Operands.size(); ++i)
        bKeeps |= i != iOperand && keepsValueOf(Callee, i - Offset);
      if (!bKeeps || madeAgain(Made))
        return false;
      const auto Names = pNames->find(Holder);
      return Names != pNames->end() &&
             llvm::none_of(Names->second, [&](const DeclRefExpr *Each) {
               return !within(Each, Made) &&
                      givenReaches(Each, Made, Holder, Context);
             });
    };
    if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
        Owned && Given == EGiven::CalledOn && Method &&
        Method->isUserProvided() && !isa<CXXDestructorDecl>(Method) &&
        !Method->isCopyAssignmentOperator() &&
        !Method->isMoveAssignmentOperator() && OwnedObject() && !OnlyPutsInto())
      return false;
    // (An entry's own function that can change it, and declares nothing, can hand
    // on what it holds: as one that is given the entry changeably. Not one of
    // the container, or of an iterator of it: what those do is declared or
    // listed, and asked by the names rule.)
    if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
        KeepsOf && Given == EGiven::CalledOn && Method && !Method->isConst() &&
        Method->isUserProvided() && !isa<CXXDestructorDecl>(Method) &&
        !Method->getParent()->isLambda() &&
        // (Declared what it gives: that is followed.)
        !givesArgumentBack(Method, 0) && !flow::localDeclaredEntries(Method) &&
        !flow::localAnnotatedContainer(Method->getParent()).first &&
        !isListedContainer(Context.getCanonicalTagType(Method->getParent()),
                           Context) &&
        !wholeHolder(Operands[iOperand]) &&
        carries(Operands[iOperand]->getType()->isPointerType()
                    ? Operands[iOperand]->getType()->getPointeeType()
                    : Operands[iOperand]->getType()))
      return false;
    switch (Given) {
    case EGiven::RunInPlace:
    case EGiven::ValueKept:
    case EGiven::NotGivenBack:
    case EGiven::Compared:
      return true;
    case EGiven::ByValue:
      // (Its address, as an integer.)
      return What != EWhat::Address && !carries(Parameter);
    case EGiven::Changeable:
      // (To a member function of the holder itself, beside which it was given
      // what the holder holds: back into it.)
      if (bObjectFirst && What == EWhat::Content && !KeepsOf &&
          objectNamedBy(Operands[0], Context) == Holder)
        return true;
      // (What a function that declares nothing does with an element that it can
      // change can't be told: a container's is taken for lent.)
      return nothingGiven(Parameter, What) ||
             (Linked && !takenAway(Callee, iOperand - Offset) &&
              lentStays(Made, Callee, ParameterOf, Operands, iOperand, Offset));
    case EGiven::ToConst:
      // (Of an owner too: what is given it can take a share, R197.)
      return nothingGiven(Parameter, What) ||
             (!takenAway(Callee, iOperand - Offset) &&
              lentStays(Made, Callee, ParameterOf, Operands, iOperand, Offset));
    case EGiven::Unknown:
      return Holds == EHolds::Ownership;
    case EGiven::CalledOn:
    case EGiven::Swapped:
      break;
    }
    // What it holds can get into what the call is given besides it. (The
    // object of a const member function too: it can copy what it holds into
    // another argument.)
    for (unsigned i = Offset; i < Operands.size(); ++i) {
      const QualType Other = ParameterOf(i);
      // (What the call keeps goes into the holder, not out of it.)
      if (i == iOperand || ownElement(Operands[i]) ||
          handsOnOwnGiven(Callee, i - Offset, Operands[i]) ||
          (Linked && Given == EGiven::CalledOn &&
           keyOfContainer(Callee, i - Offset, Operands[i])))
        continue;
      if (Callee && keepsValueOf(Callee, i - Offset)) {
        // (A callback that is kept is given it later.)
        // (The holder itself, kept by another local, isn't one.)
        if (Given == EGiven::CalledOn &&
            objectNamedBy(Operands[i], Context) != Holder &&
            callbackTakes(Operands[i]))
          return false;
        continue;
      }
      // (The other object of a swap gets the value: asked as a holder.)
      if (Given == EGiven::Swapped) {
        if (!storedStays(withoutKeeping(Operands[i]), EWhat::Content))
          return over();
        continue;
      }
      if (!besideStays(Operands[i],
                       Other.isNull() ? Operands[i]->getType() : Other))
        return false;
    }
    // (Nor can what it is given keep its address.)
    if (Given == EGiven::CalledOn && Holds != EHolds::Ownership &&
        What != EWhat::Content)
      for (unsigned i = Offset; i < Operands.size(); ++i) {
        const QualType Other = ParameterOf(i);
        // (What a container is given to keep is in it, a pointer too.)
        if (i != iOperand && !ownElement(Operands[i]) &&
            !handsOnOwnGiven(Callee, i - Offset, Operands[i]) &&
            !goesIntoHolder(Callee, i - Offset) &&
            !(Linked && (keepsArgument(Callee, i - Offset) ||
                         keyOfContainer(Callee, i - Offset, Operands[i]))) &&
            !keepsNoAddress(Operands[i],
                            Other.isNull() ? Operands[i]->getType() : Other))
          return false;
      }
    return true;
  }

  /// Whether what is done with \p E, which is \p What of the holder, leaves
  /// it, and every other name it gives it, local.
  bool stays(const Expr *E, EWhat What) {
    if (stackNearlyExhausted())
      return withStack([&] { return stays(E, What); });
    if (nBudget == 0) {
      bGaveUp = true;
      return false;
    }
    --nBudget;
    if (E->isInstantiationDependent())
      return true;
    const auto Parents = parentsOf(Context, *E);
    if (Parents.empty())
      return false;
    // (The operand of a `co_await`, which the calls that await it are given
    // too: what the `co_await` gives.)
    for (const DynTypedNode &Each : Parents)
      if (const auto *Await = Each.get<CoawaitExpr>())
        return !carries(Await->getType()) || stays(Await, EWhat::Content);
    return llvm::all_of(Parents, [&](const DynTypedNode &Each) {
      if (const auto *Variable = Each.get<VarDecl>())
        return initializedStays(Variable, E, What);
      // (Of a node that the pattern and its instantiations share, only what
      // those do with it: a generic closure's `List.f_Insert([&] {...})`.)
      if (const auto *Pattern = Each.get<Expr>();
          Pattern && Parents.size() > 1 &&
          (Pattern->isInstantiationDependent() || isa<OverloadExpr>(Pattern)))
        return true;
      if (const auto *Parent = Each.get<Stmt>())
        return staysIn(Parent, E, What);
      return false;
    });
  }

  /// Of \p Address, the address of \p Object: where that is another local, which
  /// keeps what the holder holds, and the address is stored, whether what the
  /// local keeps stays. The local still ends with its own scope, so storing its
  /// address takes nothing out of it (R121); a local pointer is another name of
  /// it, whatever its scope. Nothing for anything else.
  std::optional<bool> keeperPointedTo(const Expr *Address, const Expr *Object) {
    const auto *Named = dyn_cast<DeclRefExpr>(Object->IgnoreParens());
    const auto *Keeper = Named ? dyn_cast<VarDecl>(Named->getDecl()) : nullptr;
    if (!Keeper || Keeper == Holder || !Keeper->hasLocalStorage() ||
        isa<ParmVarDecl>(Keeper) || !Keeper->getType()->isRecordType())
      return std::nullopt;
    const Expr *Below = Address;
    for (int Depth = 0; Depth < 8; ++Depth) {
      const auto Parents = parentsOf(Context, *Below);
      if (Parents.size() != 1)
        return std::nullopt;
      const VarDecl *Into = Parents[0].get<VarDecl>();
      const auto *Parent = Parents[0].get<Expr>();
      if (const auto *Store = dyn_cast_or_null<BinaryOperator>(Parent)) {
        if (Store->getOpcode() != BO_Assign || Store->getRHS() != Below)
          return std::nullopt;
        if (!plainLocalPointer(Store->getLHS()))
          return true;
        Into = cast<VarDecl>(
            cast<DeclRefExpr>(Store->getLHS()->IgnoreParenImpCasts())
                ->getDecl());
      }
      if (Into) {
        if (!Into->getType()->isPointerType())
          return std::nullopt;
        if (!Into->hasLocalStorage())
          return true;
        PointsToKeeper.insert(Into);
        return variableStays(Into, EWhat::Content);
      }
      if (!isa_and_nonnull<ImplicitCastExpr, ParenExpr>(Parent))
        return std::nullopt;
      Below = Parent;
    }
    return std::nullopt;
  }

  bool initializedStays(const VarDecl *Variable, const Expr *E, EWhat What) {
    // (The names of a decomposition aren't the variable's.)
    if (What == EWhat::Holding)
      return !isa<DecompositionDecl>(Variable) && variableStays(Variable, What);
    if (Variable->getType()->isReferenceType() ||
        Variable->getType()->isPointerType() || What != EWhat::Object) {
      if (!variableStays(Variable, What))
        return false;
      // (An init capture: the closure holds it.)
      if (Variable->isInitCapture() && (What == EWhat::Content || KeepsOf))
        for (const DynTypedNode &Each : parentsOf(Context, *Variable))
          if (const auto *Lambda = Each.get<LambdaExpr>();
              Lambda && !closureStays(Lambda))
            return false;
      return true;
    }
    return !carries(Variable->getType()) ||
           variableStays(Variable, EWhat::Content);
  }

  /// Whether a closure that holds something of the holder stays, by where it
  /// goes; or, of what is declared to keep its entries, by being joined before
  /// the function ends: dispatched in one that runs to completion, and awaited in
  /// its full expression or by a guard (lambdaJoin). What it does with what it
  /// holds is asked of its names.
  bool closureStays(const LambdaExpr *Lambda) {
    bool bAbortable = false;
    if (KeepsOf && inRunsToCompletionContext(Lambda, Context) &&
        lambdaJoin(Lambda, Context, &bAbortable) && !bAbortable)
      return true;
    return stays(Lambda, EWhat::Content);
  }

  /// Whether \p Return gives the result of the function that declares the word,
  /// not of a closure in it.
  bool ownResult(const Stmt *Return) const {
    DynTypedNode Node = DynTypedNode::create(*Return);
    for (int Depth = 0; Depth < 4096; ++Depth) {
      const auto Parents = parentsOf(Context, Node);
      if (Parents.empty())
        return false;
      Node = Parents[0];
      if (const auto *Lambda = Node.get<LambdaExpr>())
        return Lambda->getCallOperator() == KeepsOf;
      if (const auto *Of = Node.get<FunctionDecl>())
        return Of->getCanonicalDecl() == KeepsOf->getCanonicalDecl();
    }
    return false;
  }

  /// Whether \p Call gives the promise of the function that declares the word
  /// what it returns (`co_return`).
  bool givesOwnResult(const CallExpr *Call) const {
    const Expr *Below = Call;
    for (int Depth = 0; Depth < 4; ++Depth) {
      const auto Parents = parentsOf(Context, *Below);
      if (Parents.size() != 1)
        return false;
      if (const auto *Return = Parents[0].get<CoreturnStmt>())
        return Return->getPromiseCall() == Below && ownResult(Return);
      Below = Parents[0].get<ExprWithCleanups>();
      if (!Below)
        return false;
    }
    return false;
  }

  /// Whether what is made by \p New of what it is given, where it says where,
  /// stays: each of what it is given for that is a local's storage, by its name,
  /// or a tag, which leads to none.
  bool placedStays(const CXXNewExpr *New) {
    if (!carries(New->getAllocatedType()))
      return true;
    for (const Expr *Given : New->placement_arguments()) {
      const QualType Type = Given->getType().getNonReferenceType();
      if (!Type->isPointerType()) {
        if (isIndependentType(Type, Context))
          continue;
        return false;
      }
      const Expr *Place = nullptr;
      for (const Expr *Below = Given; !Place;) {
        Below = Below->IgnoreParens();
        const auto *Cast = dyn_cast<CastExpr>(Below);
        const auto *Address = dyn_cast<UnaryOperator>(Below);
        if (Cast && Cast->getCastKind() == CK_ArrayToPointerDecay)
          Place = Cast->getSubExpr();
        else if (Cast && Cast->getSubExpr()->getType()->isPointerType() &&
                 Cast->getCastKind() != CK_LValueToRValue)
          Below = Cast->getSubExpr();
        else if (Cast && Cast->getCastKind() == CK_BitCast)
          Below = Cast->getSubExpr();
        else if (Address && Address->getOpcode() == UO_AddrOf)
          Place = Address->getSubExpr();
        else
          return false;
      }
      if (!storedStays(Place, EWhat::Content))
        return false;
    }
    return stays(New, EWhat::Content);
  }

  /// Each value that the local pointer \p Variable is given, also in a closure;
  /// false when it can be given one otherwise than by an assignment of it.
  bool valuesOf(const VarDecl *Variable,
                llvm::SmallVectorImpl<const Expr *> &Values) const {
    if (Variable->getInit())
      Values.push_back(Variable->getInit());
    const auto Names = pNames->find(Variable);
    if (Names != pNames->end())
      for (const DeclRefExpr *Name : Names->second) {
        const Stmt *Below = Name;
        const Stmt *Above = nullptr;
        while (true) {
          const auto Parents = parentsOf(Context, *Below);
          Above = Parents.size() == 1 ? Parents[0].get<Stmt>() : nullptr;
          if (!isa_and_nonnull<ParenExpr>(Above))
            break;
          Below = Above;
        }
        if (const auto *Assign = dyn_cast_or_null<BinaryOperator>(Above);
            Assign && Assign->getOpcode() == BO_Assign &&
            Assign->getLHS() == Below) {
          Values.push_back(Assign->getRHS());
          continue;
        }
        if (const auto *Step = dyn_cast_or_null<UnaryOperator>(Above);
            Step && Step->isIncrementDecrementOp())
          continue;
        const auto *Read = dyn_cast_or_null<ImplicitCastExpr>(Above);
        if (!isa_and_nonnull<LambdaExpr>(Above) &&
            !(Read && Read->getCastKind() == CK_LValueToRValue))
          return false;
      }
    return !Values.empty();
  }

  /// Of what comes out of the container as Content: whether \p Pointer can point
  /// to an entry or a part of one (R275 (a)). Only what is shown not to doesn't: a
  /// pointer that is read from inside an entry, its own content, what a `new` here
  /// gives, and the address of a local that isn't a reference.
  bool pointsToEntry(const Expr *Pointer, int Depth = 0) {
    if (Depth == 0)
      AskedPointers.clear();
    if (Depth > 32)
      return true;
    Pointer = Pointer->IgnoreParens();
    if (const auto *Cast = dyn_cast<CastExpr>(Pointer)) {
      const Expr *Below = Cast->getSubExpr();
      if (Cast->getCastKind() == CK_ArrayToPointerDecay)
        return inEntry(Below, Depth + 1);
      if (Cast->getCastKind() != CK_LValueToRValue)
        return pointsToEntry(Below, Depth + 1);
      if (const VarDecl *Variable = pointerVariable(Below)) {
        // (Asked once: what it is given counts where it is met first.)
        if (!AskedPointers.insert(Variable).second)
          return false;
        llvm::SmallVector<const Expr *, 4> Values;
        return !valuesOf(Variable, Values) ||
               llvm::any_of(Values, [&](const Expr *Each) {
                 return pointsToEntry(Each, Depth + 1);
               });
      }
      llvm::SmallPtrSet<const VarDecl *, 4> Asked;
      return !shownInEntry(Below, Asked);
    }
    if (isa<CXXNewExpr, CXXNullPtrLiteralExpr, GNUNullExpr>(Pointer))
      return false;
    if (const auto *Whole = dyn_cast<ExprWithCleanups>(Pointer))
      return pointsToEntry(Whole->getSubExpr(), Depth + 1);
    if (const auto *Address = dyn_cast<UnaryOperator>(Pointer);
        Address && Address->getOpcode() == UO_AddrOf)
      return inEntry(Address->getSubExpr(), Depth + 1);
    if (const auto *Choice = dyn_cast<ConditionalOperator>(Pointer))
      return pointsToEntry(Choice->getTrueExpr(), Depth + 1) ||
             pointsToEntry(Choice->getFalseExpr(), Depth + 1);
    return true;
  }

  /// The same of the object \p Place designates.
  bool inEntry(const Expr *Place, int Depth = 0) {
    if (Depth == 0)
      AskedPointers.clear();
    if (Depth > 32)
      return true;
    Place = Place->IgnoreParenNoopCasts(Context);
    if (const auto *Cast = dyn_cast<CastExpr>(Place);
        Cast && Cast->isGLValue() && Cast->getSubExpr()->isGLValue())
      return inEntry(Cast->getSubExpr(), Depth + 1);
    if (isa<MaterializeTemporaryExpr>(Place))
      return false;
    if (const auto *Named = dyn_cast<DeclRefExpr>(Place)) {
      const auto *Variable = dyn_cast<VarDecl>(Named->getDecl());
      if (!Variable || isa<DecompositionDecl>(Variable))
        return true;
      // (A local of its own is a copy.)
      if (!Variable->getType()->isReferenceType())
        return !Variable->hasLocalStorage();
      return !Variable->getInit() || inEntry(Variable->getInit(), Depth + 1);
    }
    if (const auto *Member = dyn_cast<MemberExpr>(Place))
      return Member->isArrow() ? pointsToEntry(Member->getBase(), Depth + 1)
                               : inEntry(Member->getBase(), Depth + 1);
    if (const auto *Behind = dyn_cast<UnaryOperator>(Place);
        Behind && Behind->getOpcode() == UO_Deref)
      return pointsToEntry(Behind->getSubExpr(), Depth + 1);
    if (const auto *Element = dyn_cast<ArraySubscriptExpr>(Place))
      return pointsToEntry(Element->getBase(), Depth + 1);
    // (What an owner inside an entry owns is no part of the entry.)
    // (An entry of an entry is a part of it.)
    if (const Expr *Object = objectOfCall(Place);
        Object && !goesOverEntries(Object) &&
        ownerKindOf(classTypeOf(Object), Context) != EOwnerKind::None) {
      llvm::SmallPtrSet<const VarDecl *, 4> Asked;
      return !(Object->getType()->isPointerType() ? shownAtEntry(Object, Asked)
                                                  : shownInEntry(Object, Asked));
    }
    return true;
  }

  /// Whether \p Result is the type \p Given or a base of it.
  bool sameOrBase(QualType Result, QualType Given) const {
    const CXXRecordDecl *Base = Result->getAsCXXRecordDecl();
    const CXXRecordDecl *Class = Given->getAsCXXRecordDecl();
    return Context.hasSameUnqualifiedType(Result, Given) ||
           (Base && Class && Class->hasDefinition() && Base->hasDefinition() &&
            Class->isDerivedFrom(Base));
  }

  /// The local pointer, not a reference to one, that \p Place names, or null.
  static const VarDecl *pointerVariable(const Expr *Place) {
    const auto *Named = dyn_cast<DeclRefExpr>(Place->IgnoreParens());
    const auto *Variable = Named ? dyn_cast<VarDecl>(Named->getDecl()) : nullptr;
    return Variable && Variable->hasLocalStorage() &&
                   !isa<ParmVarDecl>(Variable) &&
                   Variable->getType()->isPointerType()
               ? Variable
               : nullptr;
  }

  /// Whether \p Place is shown to be an entry of the container or a part of one:
  /// what a container or an iterator gives by a reference, a member, an element or
  /// a part by declaration of that, by a pointer that is shown to point to one, or
  /// by a reference that is bound to one. The rest isn't shown.
  bool shownInEntry(const Expr *Place,
                    llvm::SmallPtrSetImpl<const VarDecl *> &Asked) const {
    Place = Place->IgnoreParenNoopCasts(Context);
    if (const auto *Whole = dyn_cast<ExprWithCleanups>(Place))
      return shownInEntry(Whole->getSubExpr(), Asked);
    if (const auto *Cast = dyn_cast<CastExpr>(Place))
      return Cast->isGLValue() && Cast->getSubExpr()->isGLValue() &&
             shownInEntry(Cast->getSubExpr(), Asked);
    if (const auto *Named = dyn_cast<DeclRefExpr>(Place)) {
      if (const auto *Binding = dyn_cast<BindingDecl>(Named->getDecl()))
        return Binding->getBinding() && !Binding->getHoldingVar() &&
               shownInEntry(Binding->getBinding(), Asked);
      const auto *Variable = dyn_cast<VarDecl>(Named->getDecl());
      return Variable && Variable->getType()->isReferenceType() &&
             Variable->getInit() && Asked.insert(Variable).second &&
             shownInEntry(Variable->getInit(), Asked);
    }
    if (const auto *Member = dyn_cast<MemberExpr>(Place))
      return isa<FieldDecl>(Member->getMemberDecl()) &&
             !Member->getMemberDecl()->getType()->isReferenceType() &&
             (Member->isArrow() ? shownAtEntry(Member->getBase(), Asked)
                                : shownInEntry(Member->getBase(), Asked));
    if (const auto *Behind = dyn_cast<UnaryOperator>(Place))
      return Behind->getOpcode() == UO_Deref &&
             shownAtEntry(Behind->getSubExpr(), Asked);
    if (const auto *Element = dyn_cast<ArraySubscriptExpr>(Place))
      return shownAtEntry(Element->getBase(), Asked);
    return Place->isGLValue() && callGivesEntry(Place, Asked);
  }

  /// Whether \p Pointer is shown to point to such a place.
  bool shownAtEntry(const Expr *Pointer,
                    llvm::SmallPtrSetImpl<const VarDecl *> &Asked) const {
    Pointer = Pointer->IgnoreParens();
    if (const auto *Whole = dyn_cast<ExprWithCleanups>(Pointer))
      return shownAtEntry(Whole->getSubExpr(), Asked);
    if (const auto *Cast = dyn_cast<CastExpr>(Pointer)) {
      if (Cast->getCastKind() == CK_ArrayToPointerDecay)
        return shownInEntry(Cast->getSubExpr(), Asked);
      if (Cast->getCastKind() != CK_LValueToRValue)
        return Cast->getSubExpr()->getType()->isPointerType() &&
               shownAtEntry(Cast->getSubExpr(), Asked);
      const VarDecl *Variable = pointerVariable(Cast->getSubExpr());
      llvm::SmallVector<const Expr *, 4> Values;
      return Variable && Asked.insert(Variable).second &&
             valuesOf(Variable, Values) &&
             llvm::all_of(Values, [&](const Expr *Each) {
               return shownAtEntry(Each, Asked);
             });
    }
    if (const auto *Address = dyn_cast<UnaryOperator>(Pointer))
      return Address->getOpcode() == UO_AddrOf &&
             shownInEntry(Address->getSubExpr(), Asked);
    return callGivesEntry(Pointer, Asked);
  }

  /// Whether \p Given, what a call gives, is an entry or a part of one: of the
  /// declared container or an iterator of it (goesOverKept), by what a function
  /// declares to give back of it (`begin`), or of an entry itself.
  bool callGivesEntry(const Expr *Given,
                      llvm::SmallPtrSetImpl<const VarDecl *> &Asked) const {
    const auto *Call = dyn_cast<CallExpr>(Given);
    if (!Call)
      return false;
    if (const Expr *Object = objectOfCall(Call))
      return goesOverKept(Object, Asked) ||
             (givesArgumentBack(Call->getDirectCallee(), 0) &&
              (Object->getType()->isPointerType()
                   ? shownAtEntry(Object, Asked)
                   : shownInEntry(Object, Asked)));
    const FunctionDecl *Callee = Call->getDirectCallee();
    for (unsigned i = 0; Callee && i < Call->getNumArgs(); ++i)
      if (givesArgumentBack(Callee, i) && goesOverKept(Call->getArg(i), Asked))
        return true;
    return false;
  }

    /// The object that \p Call calls a member function on, or null.
  static const Expr *objectOfCall(const Expr *Call) {
    if (const auto *Named = dyn_cast<CXXMemberCallExpr>(Call))
      return Named->getImplicitObjectArgument();
    const auto *Operator = dyn_cast<CXXOperatorCallExpr>(Call);
    return Operator && Operator->getNumArgs() > 0 &&
                   isa_and_nonnull<CXXMethodDecl>(Operator->getDirectCallee())
               ? Operator->getArg(0)
               : nullptr;
  }
  static QualType classTypeOf(const Expr *Object) {
    const QualType Type = Object->getType();
    return Type->isPointerType() ? Type->getPointeeType() : Type;
  }
  /// Whether \p Class says itself that it is an iterator (`DMibEntryIterator`), or
  /// is one of a container's own classes and doesn't say that it is a container.
  static bool iteratorClass(const CXXRecordDecl *Class) {
    if (!Class)
      return false;
    const CXXRecordDecl *Pattern = Class;
    if (const auto *Made = dyn_cast<ClassTemplateSpecializationDecl>(Class))
      Pattern = Made->getSpecializedTemplate()->getTemplatedDecl();
    for (const CXXRecordDecl *Each : {Class, Pattern})
      for (const auto *Annotation : Each->specific_attrs<AnnotateAttr>()) {
        if (Annotation->getAnnotation() == "malterlib-entry-iterator")
          return true;
        if (Annotation->getAnnotation() == "malterlib-entry-container")
          return false;
      }
    const auto *Around = dyn_cast<CXXRecordDecl>(Class->getDeclContext());
    return Around && flow::localAnnotatedContainer(Around).first;
  }

  /// Whether \p Object is the declared container, an iterator or a view that is
  /// made from it, or a container or an iterator inside one of its entries
  /// (R277 (a)). A container of the function's own isn't: what is read out of it
  /// can be anything that was put there.
  bool goesOverKept(const Expr *Object,
                    llvm::SmallPtrSetImpl<const VarDecl *> &Asked) const {
    if (!goesOverEntries(Object))
      return false;
    Object = Object->IgnoreParenImpCasts();
    while (true) {
      if (const auto *Whole = dyn_cast<ExprWithCleanups>(Object))
        Object = Whole->getSubExpr()->IgnoreParenImpCasts();
      else if (const auto *Kept = dyn_cast<MaterializeTemporaryExpr>(Object))
        Object = Kept->getSubExpr()->IgnoreParenImpCasts();
      else if (const auto *Ends = dyn_cast<CXXBindTemporaryExpr>(Object))
        Object = Ends->getSubExpr()->IgnoreParenImpCasts();
      else
        break;
    }
    if (namesContainer(Object))
      return true;
    const bool bIterator = iteratorClass(classTypeOf(Object)->getAsCXXRecordDecl());
    if (const auto *Named = dyn_cast<DeclRefExpr>(Object)) {
      const auto *Variable = dyn_cast<VarDecl>(Named->getDecl());
      if (!Variable || !Asked.insert(Variable).second)
        return false;
      if (Variable->getType()->isReferenceType())
        return Variable->getInit() &&
               (goesOverKept(Variable->getInit(), Asked) ||
                shownInEntry(Variable->getInit(), Asked));
      llvm::SmallVector<const Expr *, 4> Values;
      return bIterator && Variable->hasLocalStorage() &&
             !isa<ParmVarDecl>(Variable) && objectValuesOf(Variable, Values) &&
             llvm::all_of(Values, [&](const Expr *Each) {
               return goesOverKept(Each, Asked);
             });
    }
    // (Made from it, or a copy of such: `CIterator i(_Map)`.)
    if (const auto *Made = dyn_cast<CXXConstructExpr>(Object))
      return bIterator && Made->getNumArgs() > 0 &&
             goesOverKept(Made->getArg(0), Asked);
    // (What a function of such gives by value, `_Map.f_GetIterator()`, or one that
    // is given it and no other, a range loop's `begin(_Map)`.)
    if (const auto *Call = dyn_cast<CallExpr>(Object);
        Call && Object->isPRValue() && Object->getType()->isRecordType()) {
      if (const Expr *Of = objectOfCall(Call))
        return bIterator && goesOverKept(Of, Asked);
      bool bKept = false;
      for (const Expr *Given : Call->arguments())
        if (goesOverEntries(Given)) {
          if (!goesOverKept(Given, Asked))
            return false;
          bKept = true;
        }
      return bIterator && bKept;
    }
    return Object->isGLValue() && shownInEntry(Object, Asked);
  }

  /// Each value that the local object \p Variable, an iterator, is given as a
  /// whole; false when it can be given one otherwise: its address or a changeable
  /// reference to it is handed on.
  bool objectValuesOf(const VarDecl *Variable,
                      llvm::SmallVectorImpl<const Expr *> &Values) const {
    if (Variable->getInit())
      Values.push_back(Variable->getInit());
    const auto Names = pNames->find(Variable);
    if (Names != pNames->end())
      for (const DeclRefExpr *Name : Names->second) {
        const Expr *Below = Name;
        const Expr *Above = nullptr;
        bool bConst = false;
        while (true) {
          const auto Parents = parentsOf(Context, *Below);
          Above = Parents.size() == 1 ? Parents[0].get<Expr>() : nullptr;
          if (!isa_and_nonnull<ParenExpr, ImplicitCastExpr>(Above))
            break;
          Below = Above;
          bConst |= Below->getType().isConstQualified();
        }
        if (bConst || isa_and_nonnull<LambdaExpr, MemberExpr>(Above))
          continue;
        const auto *Call = dyn_cast_or_null<CXXOperatorCallExpr>(Above);
        // (A range loop's `__begin != __end`, by a free operator.)
        if (Call && Call->isComparisonOp())
          continue;
        if (!objectIsFirst(Call, Below))
          return false;
        if (Call->getOperator() == OO_Equal)
          Values.push_back(Call->getArg(1));
      }
    return !Values.empty();
  }
  /// Whether \p Object is what the operator that \p Call calls is a member of.
  static bool objectIsFirst(const CXXOperatorCallExpr *Call,
                            const Expr *Object) {
    return Call && Call->getNumArgs() > 0 && Call->getArg(0) == Object &&
           isa_and_nonnull<CXXMethodDecl>(Call->getDirectCallee());
  }

  /// Whether \p Object is a container or an iterator, of anything: what its
  /// functions give is an entry of it.
  bool goesOverEntries(const Expr *Object) const {
    const CXXRecordDecl *Class = classTypeOf(Object)->getAsCXXRecordDecl();
    return Class && (flow::localAnnotatedContainer(Class).first ||
                     isListedContainer(Context.getCanonicalTagType(Class),
                                       Context));
  }

  /// Whether \p Call calls what the function that declares the word is given to
  /// run, in place or before its completion.
  bool runsOwnGiven(const CallExpr *Call) const {
    const auto *Operator = dyn_cast<CXXOperatorCallExpr>(Call);
    return ownGivenToRun(Operator && Operator->getOperator() == OO_Call &&
                                 Call->getNumArgs() > 0
                             ? Call->getArg(0)
                             : Call->getCallee());
  }

  /// Whether \p Given, for the parameter \p i of \p Callee, is what the function
  /// that declares the word is given to run, handed on to one that runs it in
  /// place: what that one gives it is judged where it is written, as what this
  /// function gives it itself (R260, R290 (e)).
  bool handsOnOwnGiven(const FunctionDecl *Callee, unsigned i,
                       const Expr *Given) const {
    return KeepsOf && Callee && runsInPlaceParameter(Callee, i) &&
           ownGivenToRun(Given);
  }

  /// Whether \p Given, a parameter, is the function that it was given all through
  /// its function's body: every use of it there, in the closures too, is one of
  /// these (R296 (b)): it is read, a pointer; called; moved or forwarded, and what
  /// that gives used so; copied or moved from into an object of its own class; given
  /// by value or to const; called a const member function of; a member of it read as
  /// a value; given to a parameter
  /// that runs it in place; named by a closure that captures it itself. By any other
  /// (another name of it, its address, a cast, a member of it, a function that gives
  /// it back) it may have been made another function. By the parameter alone, so
  /// answered once.
  bool staysGiven(const ParmVarDecl *Given) const {
    if (!KeepsOf->getBody())
      return false;
    auto &Known = bodyCache<CLocalHolders>(Context).StaysGiven;
    if (const auto It = Known.find(Given); It != Known.end())
      return It->second;
    const bool bStays = llvm::all_of(
        referencesIn(KeepsOf->getBody(), Given, Context),
        [&](const DeclRefExpr *Each) { return onlyRun(Each, Each); });
    // (By the cache again: what is asked above can have added to it.)
    bodyCache<CLocalHolders>(Context).StaysGiven[Given] = bStays;
    return bStays;
  }

  /// Whether the use \p Name of a parameter, of which \p Below is all so far, is on
  /// staysGiven's list; by each parent of a node that a generic closure shares with
  /// its instantiations.
  bool onlyRun(const DeclRefExpr *Name, const Expr *Below, int Depth = 0) const {
    TraversalKindScope AsIs(Context, TK_AsIs);
    const auto Parents = parentsOf(Context, *Below);
    return Depth < 16 && !Parents.empty() &&
           llvm::all_of(Parents, [&](const DynTypedNode &Each) {
             const auto *Above = Each.get<Expr>();
             if (Above)
               return onlyRunBy(Name, Below, Above, Depth);
             // (A coroutine moves each parameter into a copy that the compiler
             // makes: it is still the parameter that the body names.)
             const auto *Made = Each.get<VarDecl>();
             return Below->isPRValue() || (Made && Made->isImplicit());
           });
  }

  /// Whether the value \p Value, a pointer, is only compared or asked for null.
  bool onlyAsked(const Expr *Value) const {
    const auto Parents = parentsOf(Context, *Value);
    return !Parents.empty() && llvm::all_of(Parents, [&](const DynTypedNode &Each) {
      const auto *Above = Each.get<Expr>();
      if (const auto *Cast = dyn_cast_or_null<ImplicitCastExpr>(Above))
        return Cast->getCastKind() == CK_PointerToBoolean ||
               Cast->getCastKind() == CK_MemberPointerToBoolean ||
               onlyAsked(Cast);
      if (isa_and_nonnull<ParenExpr>(Above))
        return onlyAsked(Above);
      const auto *Binary = dyn_cast_or_null<BinaryOperator>(Above);
      return Binary && Binary->isComparisonOp();
    });
  }

  /// Whether the member \p Member of an object, or one in it, is only read as a
  /// value that leads to nothing: `if (_fRun.m_bDone)`. Through a pointer that is
  /// read the function that is run can be set, so one is only compared or asked for
  /// null (R305 (a)).
  bool onlyRead(const MemberExpr *Member) const {
    const Expr *Below = Member;
    for (int Depth = 0; Depth < 16; ++Depth) {
      const auto Parents = parentsOf(Context, *Below);
      if (Parents.empty())
        return false;
      const Expr *Next = nullptr;
      for (const DynTypedNode &Each : Parents) {
        const auto *Above = Each.get<Expr>();
        const auto *Cast = dyn_cast_or_null<ImplicitCastExpr>(Above);
        if (Cast && Cast->getCastKind() == CK_LValueToRValue) {
          if (!Cast->getType()->isArithmeticType() &&
              !Cast->getType()->isEnumeralType() && !onlyAsked(Cast))
            return false;
          continue;
        }
        const auto *Inner = dyn_cast_or_null<MemberExpr>(Above);
        const bool bPast =
            isa_and_nonnull<ParenExpr>(Above) ||
            (Inner && !Inner->isArrow() && isa<FieldDecl>(Inner->getMemberDecl()));
        if (!bPast || (Next && Next != Above))
          return false;
        Next = Above;
      }
      if (!Next)
        return true;
      Below = Next;
    }
    return false;
  }

  /// Of onlyRun: by its parent \p Above.
  bool onlyRunBy(const DeclRefExpr *Name, const Expr *Below, const Expr *Above,
                 int Depth) const {
    // (A capture is a child of its closure, one with an initializer also of the
    // variable that this makes: another name of it.)
    if (isa<LambdaExpr>(Above))
      return Below->isPRValue() ||
             llvm::none_of(cast<LambdaExpr>(Above)->captures(),
                           [&](const LambdaCapture &Each) {
                             const auto *Made =
                                 Each.capturesVariable()
                                     ? dyn_cast<VarDecl>(Each.getCapturedVar())
                                     : nullptr;
                             return Made && Made->isInitCapture() &&
                                    Made->getInit() &&
                                    namesGiven(Made->getInit(), Name);
                           });
    if (isa<ParenExpr, MaterializeTemporaryExpr, CXXBindTemporaryExpr,
            ExprWithCleanups>(Above))
      return onlyRun(Name, Above, Depth + 1);
    if (const auto *Cast = dyn_cast<CastExpr>(Above)) {
      // (Read: a pointer's value.)
      if (Cast->getCastKind() == CK_LValueToRValue ||
          Cast->getCastKind() == CK_ToVoid)
        return true;
      // (`static_cast<F &&>(_f)`: forwarded.)
      return isa<ImplicitCastExpr, CXXStaticCastExpr>(Cast) &&
             Context.hasSameUnqualifiedType(Cast->getType(), Name->getType()) &&
             (!isa<CXXStaticCastExpr>(Cast) ||
              Cast->getType().isAtLeastAsQualifiedAs(Below->getType(), Context)) &&
             onlyRun(Name, Cast, Depth + 1);
    }
    if (const auto *Member = dyn_cast<MemberExpr>(Above)) {
      if (isa<FieldDecl>(Member->getMemberDecl()))
        return !Member->isArrow() && onlyRead(Member);
      const auto *Method = dyn_cast<CXXMethodDecl>(Member->getMemberDecl());
      return Method && !Member->isArrow() &&
             (Method->isStatic() || Method->isConst() ||
              Method->getOverloadedOperator() == OO_Call);
    }
    if (const auto *Copy = dyn_cast<CXXConstructExpr>(Above))
      return takenHarmlessly(Copy->getConstructor(), Copy->getArgs(),
                             Copy->getNumArgs(), 0, Below);
    const auto *Call = dyn_cast<CallExpr>(Above);
    if (!Call)
      return false;
    if (Call->getCallee() == Below)
      return true;
    if (isRecognisedMoveOrForward(Call))
      return onlyRun(Name, Call, Depth + 1);
    const FunctionDecl *Callee = Call->getDirectCallee();
    const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
    const auto *Operator = dyn_cast<CXXOperatorCallExpr>(Call);
    // (A static call operator is called on an object too.)
    const bool bCalls = Operator && Operator->getOperator() == OO_Call;
    const unsigned Offset =
        Operator && Method &&
                (Method->isImplicitObjectMemberFunction() || Method->isStatic())
            ? 1
            : 0;
    if (Operator && Call->getArg(0) == Below && (bCalls || Offset == 1 || !Callee))
      return bCalls || (Method && Method->isConst());
    return takenHarmlessly(Callee, Call->getArgs(), Call->getNumArgs(), Offset,
                           Below);
  }

  /// Whether \p Init, or what is in it, is \p Name.
  static bool namesGiven(const Expr *Init, const DeclRefExpr *Name) {
    llvm::SmallVector<const Stmt *, 8> Work{Init};
    while (!Work.empty()) {
      const Stmt *Each = Work.pop_back_val();
      if (Each == Name)
        return true;
      for (const Stmt *Child : childrenOnce(Each))
        if (Child)
          Work.push_back(Child);
    }
    return false;
  }

  /// Whether \p Callee can't make \p Given, one of its \p nArguments \p Arguments,
  /// another: it is given by value, to const, or to be run in place, or it is moved
  /// from into an object of its own class. (A callee that isn't told can.)
  bool takenHarmlessly(const FunctionDecl *Callee, const Expr *const *Arguments,
                       unsigned nArguments, unsigned Offset,
                       const Expr *Given) const {
    if (!Callee)
      return false;
    if (const auto *Constructor = dyn_cast<CXXConstructorDecl>(Callee);
        Constructor && Constructor->isCopyOrMoveConstructor() &&
        (Constructor->isCopyConstructor() || Given->isXValue()))
      return Constructor->isMoveConstructor() ||
             Constructor->getParamDecl(0)->getType()->getPointeeType()
                 .isConstQualified();
    for (unsigned i = Offset; i < nArguments; ++i)
      if (Arguments[i] == Given) {
        if (i - Offset >= Callee->getNumParams())
          return Given->isPRValue();
        const QualType Type = Callee->getParamDecl(i - Offset)->getType();
        return !Type->isReferenceType() ||
               Type->getPointeeType().isConstQualified() ||
               runsInPlaceParameter(Callee, i - Offset);
      }
    return false;
  }

  /// Whether \p Called names what the function that declares the word is given to
  /// run, in place or before its completion, also moved or forwarded.
  bool ownGivenToRun(const Expr *Called) const {
    for (int Depth = 0; Called && Depth < 8; ++Depth) {
      Called = withoutKeeping(Called);
      const auto *Moved = dyn_cast_or_null<CallExpr>(Called);
      if (!Moved || !isRecognisedMoveOrForward(Moved) ||
          Moved->getNumArgs() != 1)
        break;
      Called = Moved->getArg(0);
    }
    const auto *Named = dyn_cast_or_null<DeclRefExpr>(Called);
    const auto *Given =
        Named ? dyn_cast<ParmVarDecl>(Named->getDecl()) : nullptr;
    if (!Given || Given->getDeclContext() != KeepsOf)
      return false;
    const unsigned i = Given->getFunctionScopeIndex();
    return (runsInPlaceParameter(KeepsOf, i) ||
            runsBeforeCompletionParameter(KeepsOf, i) ||
            runsToCompletionParameter(KeepsOf, i)) &&
           staysGiven(Given);
  }

  bool staysIn(const Stmt *Parent, const Expr *E, EWhat What) {
    const auto *Above = dyn_cast<Expr>(Parent);
    if (!Above) {
      switch (Parent->getStmtClass()) {
      case Stmt::ReturnStmtClass:
        // (The result of a closure that is only called: what is done with it
        // at each call.)
        if (Holds == EHolds::OfResult && What == EWhat::Content &&
            carries(E->getType()) && !E->isGLValue())
          if (const std::optional<bool> Stays = closureResultStays(Parent))
            return *Stays;
        if (KeepsOf && ownResult(Parent))
          return true;
        if ((Linked || KeepsOf) && What != EWhat::Holding &&
            returnedToHere(Parent, What))
          return true;
        return What != EWhat::Holding && !carries(E->getType()) &&
               !E->isGLValue();
      case Stmt::CoreturnStmtClass:
        if (KeepsOf && ownResult(Parent))
          return true;
        return What != EWhat::Holding && !carries(E->getType()) &&
               !E->isGLValue();
      case Stmt::CompoundStmtClass: {
        // The value of a statement expression; discarded otherwise.
        const auto Outer = parentsOf(Context, *Parent);
        for (const DynTypedNode &Each : Outer)
          if (const auto *Value = Each.get<StmtExpr>())
            if (cast<CompoundStmt>(Parent)->body_back() == E)
              return stays(Value, What);
        return true;
      }
      // A condition, an increment, a label's or a declaration's statement:
      // what it gives is read or discarded.
      case Stmt::NullStmtClass:
      case Stmt::DeclStmtClass:
      case Stmt::IfStmtClass:
      case Stmt::SwitchStmtClass:
      case Stmt::CaseStmtClass:
      case Stmt::DefaultStmtClass:
      case Stmt::WhileStmtClass:
      case Stmt::DoStmtClass:
      case Stmt::ForStmtClass:
      case Stmt::CXXForRangeStmtClass:
      case Stmt::LabelStmtClass:
      case Stmt::AttributedStmtClass:
      case Stmt::CXXTryStmtClass:
      case Stmt::CXXCatchStmtClass:
      case Stmt::CoroutineBodyStmtClass:
        return true;
      // Inline assembly, and what can't be told.
      default:
        return false;
      }
    }
    if (What == EWhat::Holding)
      return holdingStaysIn(Above, E);
    auto Same = [&] { return stays(Above, What); };
    // (An address is one as an integer too.)
    auto As = [&](EWhat Made) {
      return (Made != EWhat::Address && !carries(Above->getType())) ||
             stays(Above, Made);
    };
    if (const auto *Cast = dyn_cast<CastExpr>(Above)) {
      if (const auto *Written = dyn_cast<ExplicitCastExpr>(Cast);
          Written && Written->isXValue() && What == EWhat::Object &&
          wholeHolder(E))
        return movedAway(Above);
      switch (Cast->getCastKind()) {
      case CK_LValueToRValue:
      case CK_LValueToRValueBitCast:
      case CK_AtomicToNonAtomic: {
        if (What == EWhat::Address)
          return Same();
        // The value of a pointer to a base or to the bytes of the holder.
        const auto *Alias = dyn_cast<DeclRefExpr>(E->IgnoreParens());
        if (!carries(Above->getType()) &&
            !(What == EWhat::Object && Alias && Alias->getDecl() != Holder &&
              Above->getType()->isPointerType()))
          return true;
        // The value of a pointer variable that points to the holder is its
        // address; of anything of the holder, what it holds.
        const auto *Named = dyn_cast<DeclRefExpr>(E->IgnoreParens());
        const auto *Variable =
            Named ? dyn_cast<VarDecl>(Named->getDecl()) : nullptr;
        if (What == EWhat::Address ||
            (Variable && Variable != Holder && What == EWhat::Object &&
             Variable->getType()->isPointerType()))
          return stays(Above, EWhat::Address);
        return stays(Above, EWhat::Content);
      }
      case CK_ToVoid:
      case CK_PointerToBoolean:
      case CK_IntegralToBoolean:
      case CK_MemberPointerToBoolean:
        return true;
      case CK_PointerToIntegral:
        return stays(Above, What);
      case CK_ArrayToPointerDecay:
        return stays(Above,
                     What == EWhat::Object ? EWhat::Address : What);
      case CK_IntegralCast:
        // (A number that an address fits in, made one that none does.)
        return (KeepsOf && What == EWhat::Content &&
                !carries(Above->getType())) ||
               Same();
      default:
        return Same();
      }
    }
    if (const auto *Member = dyn_cast<MemberExpr>(Above)) {
      const ValueDecl *Named = Member->getMemberDecl();
      if (const auto *Field = dyn_cast<FieldDecl>(Named)) {
        // (Of a part the address can be taken, whatever it holds.)
        if (!carries(Field->getType()) && !carriesAt(Above))
          return true;
        // (What a reference member refers to is what it holds.)
        return stays(Above, What == EWhat::Content ||
                                    Field->getType()->isReferenceType()
                                ? EWhat::Content
                                : EWhat::Object);
      }
      // A member function: judged at its call; a static member isn't of it.
      if (!isa<CXXMethodDecl>(Named) || cast<CXXMethodDecl>(Named)->isStatic())
        return true;
      return stays(Above, What);
    }
    if (const auto *Call = dyn_cast<CallExpr>(Above))
      return calledStays(Call, E, What);
    if (const auto *Construct = dyn_cast<CXXConstructExpr>(Above)) {
      llvm::SmallVector<const Expr *, 4> Operands(Construct->arguments());
      for (unsigned i = 0; i < Operands.size(); ++i)
        if (Operands[i] == E &&
            !givenStays(Construct, Construct->getConstructor(), nullptr,
                        Operands, i, false, What))
          return false;
      return true;
    }
    switch (Above->getStmtClass()) {
    // Itself.
    case Stmt::ParenExprClass:
    case Stmt::ExprWithCleanupsClass:
    case Stmt::ConstantExprClass:
    case Stmt::MaterializeTemporaryExprClass:
    case Stmt::CXXBindTemporaryExprClass:
    case Stmt::SubstNonTypeTemplateParmExprClass:
    case Stmt::StmtExprClass:
    case Stmt::OpaqueValueExprClass:
    case Stmt::GenericSelectionExprClass:
    case Stmt::ChooseExprClass:
    case Stmt::PseudoObjectExprClass:
      return Same();
    case Stmt::UnaryOperatorClass: {
      const auto *Operator = cast<UnaryOperator>(Above);
      switch (Operator->getOpcode()) {
      case UO_AddrOf:
        if (What == EWhat::Content)
          if (const std::optional<bool> Stays = keeperPointedTo(Above, E))
            return *Stays;
        return stays(Above, What == EWhat::Content ? EWhat::Content
                                                   : EWhat::Address);
      case UO_Deref:
        // (A base of the holder, its bytes.)
        return (What == EWhat::Content && !carriesAt(Above)) ||
               stays(Above, What == EWhat::Content ? EWhat::Content
                                                   : EWhat::Object);
      case UO_LNot:
        return true;
      default:
        return As(What);
      }
    }
    case Stmt::ArraySubscriptExprClass:
      return (What == EWhat::Content && !carriesAt(Above)) ||
             stays(Above,
                   What == EWhat::Content ? EWhat::Content : EWhat::Object);
    case Stmt::BinaryOperatorClass:
    case Stmt::CompoundAssignOperatorClass: {
      const auto *Operator = cast<BinaryOperator>(Above);
      if (Operator->isAssignmentOp()) {
        if (Operator->getLHS() == E)
          // (What it held is replaced; the result is the object.)
          return Same();
        if (Linked && ((What == EWhat::Address &&
                        !plainLocalPointer(Operator->getLHS()) &&
                        linkedInto(Operator->getLHS())) ||
                       (What == EWhat::Content &&
                        carries(Operator->getLHS()->getType()) &&
                        contentInto(Operator->getLHS()))))
          return As(What);
        // (Into a member of a local object: that is followed, with all its
        // uses.)
        if (const auto *Into =
                dyn_cast<MemberExpr>(Operator->getLHS()->IgnoreParens());
            KeepsOf && What == EWhat::Address && Into && !Into->isArrow())
          if (const auto *Named =
                  dyn_cast<DeclRefExpr>(Into->getBase()->IgnoreParens()))
            if (const auto *Local = dyn_cast<VarDecl>(Named->getDecl());
                Local && Local->hasLocalStorage() && !isa<ParmVarDecl>(Local) &&
                Local->getType()->isRecordType() &&
                !Local->getType()->isUnionType())
              return variableStays(Local, EWhat::Holding) && As(What);
        // (Its address into anything but a plain local pointer.)
        if (What == EWhat::Address && !plainLocalPointer(Operator->getLHS()))
          return false;
        return storedStays(Operator->getLHS(), What) && As(What);
      }
      if (Operator->isCommaOp())
        return Operator->getLHS() == E || Same();
      if (Operator->isComparisonOp() || Operator->isLogicalOp() ||
          (Operator->getOpcode() == BO_Sub &&
           Operator->getLHS()->getType()->isPointerType() &&
           Operator->getRHS()->getType()->isPointerType()))
        return true;
      if (Operator->isPtrMemOp())
        return Operator->getRHS() == E ||
               stays(Above,
                     What == EWhat::Content ? EWhat::Content : EWhat::Object);
      return As(What);
    }
    case Stmt::ConditionalOperatorClass:
      return cast<ConditionalOperator>(Above)->getCond() == E || Same();
    case Stmt::BinaryConditionalOperatorClass:
      return Same();
    // Held by what is made of it.
    case Stmt::InitListExprClass:
    case Stmt::CXXParenListInitExprClass:
    case Stmt::CompoundLiteralExprClass:
    case Stmt::CXXStdInitializerListExprClass:
    case Stmt::ArrayInitLoopExprClass:
    case Stmt::DesignatedInitExprClass:
    case Stmt::CXXNewExprClass:
      // (Made by a placement `new` it is where the pointer points, anywhere;
      // `new (std::nothrow)` makes it on the heap. The content of a result
      // made into a new object is in it until somebody deletes that.)
      if (const auto *New = dyn_cast<CXXNewExpr>(Above);
          Holds == EHolds::OfResult && New && New->getInitializer() == E &&
          What == EWhat::Content &&
          (bReferred || (New->getNumPlacementArgs() != 0 &&
                         !New->shouldNullCheckAllocation())))
        return false;
      if (const auto *New = dyn_cast<CXXNewExpr>(Above);
          KeepsOf && What == EWhat::Content && New &&
          New->getNumPlacementArgs() > 0) {
        if (New->getInitializer() == E)
          return placedStays(New);
        // (Something is made over the entry.)
        if (E->getType()->isPointerType() && pointsToEntry(E)) {
          bEnded = true;
          return false;
        }
      }
      if (Holds == EHolds::Ownership && What != EWhat::Content)
        return true;
      // (A reference or pointer to it: only in a plain object.)
      if (What == EWhat::Address || (What == EWhat::Object && E->isGLValue()))
        return isa<InitListExpr, CXXParenListInitExpr, DesignatedInitExpr>(
                   Above) &&
               !usedAroundList(Above) && stays(Above, EWhat::Holding);
      return stays(Above, EWhat::Content);
    case Stmt::LambdaExprClass: {
      // Captured: by reference its names in the body are followed; by copy
      // the closure holds it.
      // (A closure that refers to a part carries it where it goes.)
      if (What != EWhat::Content)
        return Holds != EHolds::Parts || closureStays(cast<LambdaExpr>(Above));
      const auto *Lambda = cast<LambdaExpr>(Above);
      auto Init = Lambda->capture_init_begin();
      for (const LambdaCapture &Capture : Lambda->captures()) {
        if (*Init == E && Capture.getCaptureKind() == LCK_ByCopy)
          return stays(Above, EWhat::Content);
        ++Init;
      }
      return true;
    }
    case Stmt::CXXDeleteExprClass:
      if (!KeepsOf ||
          (What != EWhat::Address &&
           !pointsToEntry(cast<CXXDeleteExpr>(Above)->getArgument())))
        return true;
      bEnded = true;
      return false;
    // Not evaluated, or only read.
    case Stmt::UnaryExprOrTypeTraitExprClass:
    case Stmt::CXXNoexceptExprClass:
    case Stmt::CXXTypeidExprClass:
    case Stmt::RequiresExprClass:
    case Stmt::CXXPseudoDestructorExprClass:
    case Stmt::SizeOfPackExprClass:
      return true;
    // Thrown, yielded, or what can't be told.
    default:
      return false;
    }
  }

  /// Whether \p E names the holder itself (or another name of the whole).
  bool wholeHolder(const Expr *E) const {
    return isa<DeclRefExpr>(E->IgnoreParenImpCasts()) &&
           Context.hasSameUnqualifiedType(
               E->getType(), Holder->getType().getNonReferenceType());
  }

  /// The whole holder moved from, by \p Moved: it leaves, over where the move is
  /// (copiedAtCall).
  bool movedAway(const Expr *Moved) {
    if (stays(Moved, EWhat::Object))
      bOver = false;
    return false;
  }

  /// Whether \p Assigned, the result of an assignment to the holder that
  /// replaced what it held, is only copied on: the copy has the right side's
  /// value (R119).
  bool copiedOn(const Expr *Assigned) const {
    const Expr *Below = Assigned;
    for (int Depth = 0; Depth < 8; ++Depth) {
      const auto Parents = parentsOf(Context, *Below);
      const auto *Parent = Parents.size() == 1 ? Parents[0].get<Expr>() : nullptr;
      if (const auto *Made = dyn_cast_or_null<CXXConstructExpr>(Parent))
        return Made->getConstructor()->isCopyOrMoveConstructor();
      if (const auto *Call = dyn_cast_or_null<CXXOperatorCallExpr>(Parent)) {
        const auto *Method =
            dyn_cast_or_null<CXXMethodDecl>(Call->getDirectCallee());
        return Method && Call->getNumArgs() == 2 && Call->getArg(1) == Below &&
               (Method->isCopyAssignmentOperator() ||
                Method->isMoveAssignmentOperator());
      }
      if (!isa_and_nonnull<ImplicitCastExpr, ParenExpr>(Parent))
        return false;
      Below = Parent;
    }
    return false;
  }

  bool calledStays(const CallExpr *Call, const Expr *E, EWhat What) {
    if (Call->getCallee() == E) {
      const auto *Member = dyn_cast<MemberExpr>(E->IgnoreParens());
      const auto *MemberCall = dyn_cast<CXXMemberCallExpr>(Call);
      // Called through a pointer to a member function: the object of a callee
      // that isn't known.
      if (const auto *Through = dyn_cast<BinaryOperator>(E->IgnoreParens());
          Through && Through->isPtrMemOp()) {
        llvm::SmallVector<const Expr *, 4> Operands{Through->getLHS()};
        Operands.append(Call->arg_begin(), Call->arg_end());
        const auto *Pointer =
            Through->getRHS()->getType()->getAs<MemberPointerType>();
        return givenStays(
            Call, nullptr,
            Pointer ? Pointer->getPointeeType()->getAs<FunctionProtoType>()
                    : nullptr,
            Operands, 0, true, What);
      }
      // Called: a function pointer or a block it holds.
      if (!Member || !MemberCall)
        return true;
      llvm::SmallVector<const Expr *, 4> Operands{
          MemberCall->getImplicitObjectArgument()};
      Operands.append(Call->arg_begin(), Call->arg_end());
      const auto *Method = MemberCall->getMethodDecl();
      if (!Method)
        return false;
      // (Of the container itself the names rule tells it.)
      if (KeepsOf && isa<CXXDestructorDecl>(Method) &&
          !namesContainer(Operands[0]) &&
          (What != EWhat::Content ||
           (Member->isArrow() ? pointsToEntry(Operands[0])
                              : inEntry(Operands[0])))) {
        bEnded = true;
        return false;
      }
      return givenStays(Call, Method, nullptr, Operands, 0, true, What);
    }
    if (KeepsOf && givesOwnResult(Call))
      return true;
    // (What that is given may go into it. What it gives back is followed; of a
    // future, what that gives: the future itself is only its end.)
    if (KeepsOf && runsOwnGiven(Call)) {
      const QualType Value =
          Call->isPRValue() ? futureValueType(Call->getType()) : QualType();
      return (Value.isNull() ? !carriesAt(Call) : !carries(Value)) ||
             stays(Call, valueOf(What, Call->getType(), Call->isGLValue()));
    }
    const FunctionDecl *Callee = Call->getDirectCallee();
    if (isRecognisedMoveOrForward(Call)) {
      if (What == EWhat::Object && Call->isXValue() && wholeHolder(E))
        return movedAway(Call);
      return stays(Call, What);
    }
    if (const unsigned Builtin = Call->getBuiltinCallee()) {
      if (Builtin == Builtin::BI__builtin_addressof ||
          Builtin == Builtin::BI__addressof || Builtin == Builtin::BIaddressof)
        return stays(Call, What == EWhat::Content ? EWhat::Content
                                                  : EWhat::Address);
    }
    llvm::SmallVector<const Expr *, 4> Operands;
    const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
    const auto *Operator = dyn_cast<CXXOperatorCallExpr>(Call);
    const auto *MemberCall = dyn_cast<CXXMemberCallExpr>(Call);
    bool bObjectFirst =
        Operator && Method && Method->isImplicitObjectMemberFunction();
    if (MemberCall && Method && Method->isImplicitObjectMemberFunction()) {
      if (const Expr *Object = MemberCall->getImplicitObjectArgument()) {
        Operands.push_back(Object);
        bObjectFirst = true;
      }
    }
    Operands.append(Call->arg_begin(), Call->arg_end());
    // An assignment: what its right side holds is stored into its object.
    if (Method && bObjectFirst && Operands.size() == 2 &&
        Method->getOverloadedOperator() == OO_Equal) {
      // (The result is the object assigned to: what is done with it.)
      auto ResultStays = [&](EWhat Made) {
        return !carriesAt(Call) ||
               stays(Call, valueOf(Made, Call->getType(), Call->isGLValue()));
      };
      const bool bCopy = Method->isCopyAssignmentOperator() ||
                         Method->isMoveAssignmentOperator();
      if (Operands[0] == E) {
        // (What it held is replaced: what the right side brings is asked by
        // the right side's own names.)
        if (What == EWhat::Content)
          return true;
        // (The holder's own member function: what it is given can keep its
        // address, unless it is copied by declaration, and what it gives is
        // the holder.)
        if (!bCopy)
          return givenStays(Call, Method, nullptr, Operands, 0, true, What);
        // (A copy or move into a part of a container brings something in.)
        return (Linked || copiedByDeclaration(Method) ||
                goesIntoHolder(Method, 0) ||
                keepsNoAddress(Operands[1],
                               Method->getParamDecl(0)->getType())) &&
               ((replacedByDeclaration(Method) && copiedOn(Call)) ||
                ResultStays(What));
      }
      if (Operands[1] != E)
        return false;
      // (Of a container: into what is assigned, by a pointer class's assignment
      // as by the built-in one.)
      if (Linked && carries(Operands[0]->getType()) &&
          (What == EWhat::Content
               ? contentInto(Operands[0])
               : What == EWhat::Address && keepsArgument(Method, 0) &&
                     linkedInto(Operands[0])))
        return ResultStays(EWhat::Content);
      // (Of an entry that leads nowhere, a text: R271.)
      if (KeepsOf && bCopy && !wholeHolder(E) && !carries(E->getType()))
        return true;

      // (An iterator that is given an entry's address, and declares that it keeps
      // it: followed where it goes, R275 (e).)
      if (What != EWhat::Content && !bCopy &&
          (What != EWhat::Object || !keepsValueOf(Method, 0)) &&
          !(KeepsOf && What == EWhat::Address && !wholeHolder(E) &&
            keepsArgument(Method, 0)))
        return false;
      // (Into another holder, which the caller asks. By an assignment that is
      // known by declaration: a written one that declares nothing can take the
      // content anywhere, a member's too, 7.5.3 (6). That both can share what
      // they hold doesn't matter: each is asked.)
      if ((What == EWhat::Object && wholeHolder(E) &&
           (!CopiedInto || !declaredCopy(Method))) ||
          !storedStays(Operands[0], EWhat::Content))
        return bCopy && copiedAtCall(Method);
      return ResultStays(EWhat::Content);
    }
    const auto *Prototype =
        Callee ? nullptr
               : [&]() -> const FunctionProtoType * {
      QualType Type = Call->getCallee()->getType();
      if (const auto *Pointer = Type->getAs<PointerType>())
        Type = Pointer->getPointeeType();
      else if (const auto *Block = Type->getAs<BlockPointerType>())
        Type = Block->getPointeeType();
      return Type->getAs<FunctionProtoType>();
    }();
    for (unsigned i = 0; i < Operands.size(); ++i)
      if (Operands[i] == E && !givenStays(Call, Callee, Prototype, Operands, i,
                                          bObjectFirst, What))
        return false;
    return true;
  }
};

} // namespace

/// The local owner \p Value names: of a listed type, or any when what is asked
/// of it is \p bDeclared to give what it reaches (DMibReturnsReachable). Else
/// null.
static const VarDecl *localOwner(const Expr *Value, bool bDeclared,
                                 ASTContext &Context) {
  const auto *Named = dyn_cast<DeclRefExpr>(withoutKeeping(Value));
  const auto *Owner = Named ? dyn_cast<VarDecl>(Named->getDecl()) : nullptr;
  if (!Owner || !Owner->hasLocalStorage() || isa<ParmVarDecl>(Owner) ||
      Owner->getType()->isReferenceType())
    return nullptr;
  switch (ownerKindOf(Owner->getType(), Context)) {
  case EOwnerKind::Unique:
  case EOwnerKind::Shared:
  case EOwnerKind::Buffer:
  case EOwnerKind::SharedBuffer:
    return Owner;
  case EOwnerKind::Weak:
    return nullptr;
  case EOwnerKind::None:
    return bDeclared ? Owner : nullptr;
  }
  llvm_unreachable("every kind of owner is handled");
}

const VarDecl *ownerNamedBy(
    const Expr *Value, bool bPlace, ASTContext &Context,
    llvm::SmallVectorImpl<const CXXRecordDecl *> &Through) {
  for (int Depth = 0; Value && Depth < 24; ++Depth) {
    Value = withoutKeeping(Value);
    if (const auto *Unary = dyn_cast<UnaryOperator>(Value)) {
      if (Unary->getOpcode() != (bPlace ? UO_Deref : UO_AddrOf))
        return nullptr;
      bPlace = !bPlace;
      Value = Unary->getSubExpr();
      continue;
    }
    if (const auto *Member = dyn_cast<MemberExpr>(Value)) {
      if (!bPlace || !isa<FieldDecl>(Member->getMemberDecl()) ||
          Member->getMemberDecl()->getType()->isReferenceType())
        return nullptr;
      bPlace = !Member->isArrow();
      Value = Member->getBase();
      continue;
    }
    if (const auto *Call = dyn_cast<CXXMemberCallExpr>(Value)) {
      const CXXMethodDecl *Method = Call->getMethodDecl();
      const auto *Access = dyn_cast<MemberExpr>(Call->getCallee()->IgnoreParens());
      if (!Method || !Access || !resultDesignatesObject(Method))
        return nullptr;
      bPlace = !Access->isArrow();
      if (!returnsPartOfObject(Method)) {
        if (const VarDecl *Owner =
                bPlace ? localOwner(Access->getBase(), true, Context) : nullptr)
          return Owner;
        const QualType Object = Access->getBase()->getType();
        Through.push_back(bPlace ? Object->getAsCXXRecordDecl()
                                 : Object->getPointeeCXXRecordDecl());
        if (!Through.back())
          return nullptr;
      }
      Value = Access->getBase();
      continue;
    }
    if (const auto *Access = dyn_cast<CXXOperatorCallExpr>(Value)) {
      if (Access->getNumArgs() != 1 ||
          Access->getOperator() != (bPlace ? OO_Star : OO_Arrow))
        return nullptr;
      const auto *Method =
          dyn_cast_or_null<CXXMethodDecl>(Access->getDirectCallee());
      return localOwner(Access->getArg(0),
                        Method && returnsReachableOfObject(Method), Context);
    }
    const auto *Named = dyn_cast<DeclRefExpr>(Value);
    const auto *Variable = Named ? dyn_cast<VarDecl>(Named->getDecl()) : nullptr;
    if (!Variable || isa<ParmVarDecl>(Variable) ||
        !(Variable->getType()->isReferenceType() ||
          (!bPlace && Variable->getType()->isPointerType())))
      return nullptr;
    llvm::SmallVector<const Expr *, 2> Values;
    heldValues(Variable, Value, Context, Values);
    if (Values.size() != 1)
      return nullptr;
    Value = Values[0];
  }
  return nullptr;
}

/// Whether what the conversion \p Conversion of an owner gives is only read: a
/// value, or its slot where that is loaded.
static bool onlyLoaded(const MemberExpr *Conversion, ASTContext &Context) {
  const Expr *Below = Conversion;
  for (int Depth = 0; Depth < 8; ++Depth) {
    const auto Parents = parentsOf(Context, *Below);
    const auto *Parent = Parents.size() == 1 ? Parents[0].get<Expr>() : nullptr;
    if (const auto *Call = dyn_cast_or_null<CXXMemberCallExpr>(Parent);
        Call && !Call->isGLValue())
      return true;
    if (const auto *Cast = dyn_cast_or_null<ImplicitCastExpr>(Parent);
        Cast && Cast->getCastKind() == CK_LValueToRValue)
      return true;
    if (!isa_and_nonnull<CXXMemberCallExpr, ImplicitCastExpr, CXXStaticCastExpr,
                         ParenExpr>(Parent))
      return false;
    // (To const: nothing it is given to can change it.)
    if (Parent->isGLValue() && Parent->getType().isConstQualified())
      return true;
    Below = Parent;
  }
  return false;
}

/// Whether the use \p Name of a local owner leaves it what it owns: its access
/// (`*`, `->`, `[]`), a const member function or a conversion, a test, a read
/// of a member, or given to what is const.
static bool onlyAccessed(const DeclRefExpr *Name, ASTContext &Context) {
  const Expr *Below = Name;
  // (A view of it to const, until a cast takes the const away.)
  bool bConst = false;
  for (int Depth = 0; Depth < 16; ++Depth) {
    const auto Parents = parentsOf(Context, *Below);
    if (Parents.size() != 1)
      return false;
    if (const auto *Variable = Parents[0].get<VarDecl>())
      return Variable->getType()->isReferenceType() &&
             Variable->getType()->getPointeeType().isConstQualified();
    const auto *Parent = Parents[0].get<Expr>();
    if (!Parent)
      return Parents[0].get<CompoundStmt>() != nullptr;
    if (const auto *Cast = dyn_cast<CastExpr>(Parent)) {
      if (Cast->getCastKind() == CK_LValueToRValue ||
          Cast->getCastKind() == CK_ToVoid)
        return true;
      const bool bToConst = Cast->isGLValue() && Cast->getType().isConstQualified();
      if (!isa<ImplicitCastExpr>(Cast) && !bToConst)
        return false;
      bConst |= bToConst;
    } else if (const auto *Member = dyn_cast<MemberExpr>(Parent)) {
      if (const auto *Method = dyn_cast<CXXMethodDecl>(Member->getMemberDecl()))
        return Method->isConst() || Method->isStatic() ||
               (isa<CXXConversionDecl>(Method) && onlyLoaded(Member, Context));
    } else if (const auto *Call = dyn_cast<CXXOperatorCallExpr>(Parent)) {
      if (Call->getNumArgs() == 0 || Call->getArg(0) != Below)
        return bConst;
      const auto *Method =
          dyn_cast_or_null<CXXMethodDecl>(Call->getDirectCallee());
      switch (Call->getOperator()) {
      case OO_Star:
      case OO_Arrow:
      case OO_Subscript:
      case OO_Exclaim:
        return true;
      default:
        return Method && Method->isConst();
      }
    } else if (const auto *Lambda = dyn_cast<LambdaExpr>(Parent)) {
      // (Captured by reference, its names in the body are asked; a copy is
      // another owner.)
      (void)Lambda;
      return true;
    } else if (!isa<ParenExpr>(Parent))
      return bConst;
    Below = Parent;
  }
  return false;
}

/// Whether \p Value is reached from the local \p Owner: through its access,
/// a member, what a function called on it gives, or a local name of that.
static bool reachedFrom(const Expr *Value, const VarDecl *Owner,
                        ASTContext &Context) {
  llvm::SmallPtrSet<const VarDecl *, 8> Asked;
  llvm::SmallVector<const Expr *, 4> Open{Value};
  while (!Open.empty()) {
    Value = Open.pop_back_val();
    while (Value) {
      Value = withoutKeeping(Value);
      if (const auto *Unary = dyn_cast<UnaryOperator>(Value))
        Value = Unary->getSubExpr();
      else if (const auto *Cast = dyn_cast<CastExpr>(Value))
        Value = Cast->getSubExpr();
      else if (const auto *Member = dyn_cast<MemberExpr>(Value))
        Value = Member->getBase();
      else if (const auto *Element = dyn_cast<ArraySubscriptExpr>(Value))
        Value = Element->getBase();
      else if (const auto *Call = dyn_cast<CXXMemberCallExpr>(Value))
        Value = Call->getImplicitObjectArgument();
      else if (const auto *Operator = dyn_cast<CXXOperatorCallExpr>(Value))
        Value = Operator->getNumArgs() ? Operator->getArg(0) : nullptr;
      else if (const auto *Either = dyn_cast<AbstractConditionalOperator>(Value)) {
        Open.push_back(Either->getFalseExpr());
        Value = Either->getTrueExpr();
      } else
        break;
    }
    const auto *Named = dyn_cast_or_null<DeclRefExpr>(Value);
    const auto *Variable = Named ? dyn_cast<VarDecl>(Named->getDecl()) : nullptr;
    if (Variable == Owner && Variable)
      return true;
    if (!Variable || isa<ParmVarDecl>(Variable) || !Asked.insert(Variable).second)
      continue;
    if (Variable->getType()->isReferenceType())
      Open.push_back(Variable->getInit());
    else if (Variable->getType()->isPointerType())
      // (Every value it holds.)
      heldValues(Variable, Value, Context, Open);
  }
  return false;
}

/// Whether the use \p Value of an object, or of a pointer to it, only passes
/// through it (onlyReachedThrough).
static bool onlyPassed(const Expr *Value, ASTContext &Context) {
  const Expr *Below = Value;
  for (int Depth = 0; Depth < 16; ++Depth) {
    const auto Parents = parentsOf(Context, *Below);
    if (Parents.size() != 1)
      return false;
    if (const auto *Variable = Parents[0].get<VarDecl>())
      return Variable->hasLocalStorage() &&
             (Variable->getType()->isReferenceType() ||
              Variable->getType()->isPointerType());
    const auto *Parent = Parents[0].get<Expr>();
    if (!Parent)
      return Parents[0].get<CompoundStmt>() != nullptr;
    if (const auto *Member = dyn_cast<MemberExpr>(Parent)) {
      const auto *Method = dyn_cast<CXXMethodDecl>(Member->getMemberDecl());
      return Method && (Method->isConst() || resultDesignatesObject(Method));
    }
    if (const auto *Cast = dyn_cast<CastExpr>(Parent)) {
      if (Cast->getCastKind() == CK_ToVoid)
        return true;
      if (!isa<ImplicitCastExpr>(Cast))
        return false;
    } else if (const auto *Unary = dyn_cast<UnaryOperator>(Parent)) {
      if (Unary->getOpcode() == UO_LNot)
        return true;
      if (Unary->getOpcode() != UO_Deref && Unary->getOpcode() != UO_AddrOf)
        return false;
    } else if (isa<LambdaExpr>(Parent))
      // (Captured: its names in the body are asked.)
      return true;
    else if (!isa<ParenExpr, ExprWithCleanups>(Parent))
      return false;
    Below = Parent;
  }
  return false;
}

/// Whether the use \p Name of a local owner is its access, a const member
/// function or a test: nothing gets a copy of it.
static bool notShared(const DeclRefExpr *Name, ASTContext &Context) {
  const Expr *Below = Name;
  for (int Depth = 0; Depth < 16; ++Depth) {
    const auto Parents = parentsOf(Context, *Below);
    const auto *Parent = Parents.size() == 1 ? Parents[0].get<Expr>() : nullptr;
    if (const auto *Call = dyn_cast_or_null<CXXOperatorCallExpr>(Parent))
      return Call->getNumArgs() == 1 && Call->getOperator() != OO_Amp;
    if (isa_and_nonnull<MemberExpr, LambdaExpr>(Parent))
      return true;
    if (!isa_and_nonnull<ImplicitCastExpr, ParenExpr>(Parent))
      return false;
    Below = Parent;
  }
  return false;
}

bool onlyReachedThrough(const VarDecl *Owner, const CXXRecordDecl *Class,
                        ASTContext &Context) {
  auto &Known = bodyCache<CLocalHolders>(Context).Through;
  const std::pair Key(Owner, Class->getCanonicalDecl());
  if (const auto It = Known.find(Key); It != Known.end())
    return It->second;
  const auto pNames = namesAround(Owner, Context);
  const Decl *Function = bodyAround(Owner->getDeclContext());
  bool bOnly = pNames && Function && Function->getBody();
  TraversalKindScope AsIs(Context, TK_AsIs);
  if (bOnly)
    if (const auto It = pNames->find(Owner); It != pNames->end())
      bOnly = llvm::all_of(It->second, [&](const DeclRefExpr *Name) {
        return notShared(Name, Context);
      });
  if (bOnly) {
    // (Every expression that is the object or a pointer to it: a call's
    // result or a local name.)
    struct CObjects : TCVisitOnce<CObjects> {
      const CXXRecordDecl *Class;
      llvm::SmallVector<const Expr *, 4> Found;
      bool shouldVisitImplicitCode() const { return true; }
      bool VisitExpr(Expr *E) {
        if (!isa<CallExpr, DeclRefExpr>(E))
          return true;
        const QualType Type = E->getType();
        const CXXRecordDecl *Of = Type->isPointerType()
                                      ? Type->getPointeeCXXRecordDecl()
                                      : Type->getAsCXXRecordDecl();
        if (Of && Of->getCanonicalDecl() == Class)
          Found.push_back(E);
        return true;
      }
    } Objects;
    Objects.Class = Class->getCanonicalDecl();
    Objects.TraverseStmt(Function->getBody());
    bOnly = llvm::all_of(Objects.Found, [&](const Expr *Each) {
      return !reachedFrom(Each, Owner, Context) || onlyPassed(Each, Context);
    });
  }
  Known[Key] = bOnly;
  return bOnly;
}

/// What the body of \p Function ends by hand: deleted, its destructor called,
/// given to a parameter declared to end it. Collected once for each function.
static const std::vector<const Expr *> &endedByHand(const Decl *Function,
                                                    ASTContext &Context) {
  auto &Known = bodyCache<CLocalHolders>(Context).Ended;
  if (const auto It = Known.find(Function); It != Known.end())
    return It->second;
  struct CEnds : TCVisitOnce<CEnds> {
    llvm::SmallVector<const Expr *, 2> Ended;
    bool shouldVisitImplicitCode() const { return true; }
    bool VisitCXXDeleteExpr(CXXDeleteExpr *E) {
      Ended.push_back(E->getArgument());
      return true;
    }
    bool VisitCXXPseudoDestructorExpr(CXXPseudoDestructorExpr *E) {
      Ended.push_back(E->getBase());
      return true;
    }
    bool VisitCallExpr(CallExpr *E) {
      if (const auto *Member = dyn_cast<CXXMemberCallExpr>(E);
          Member &&
          isa_and_nonnull<CXXDestructorDecl>(Member->getMethodDecl()))
        Ended.push_back(Member->getImplicitObjectArgument());
      const FunctionDecl *Callee = E->getDirectCallee();
      const unsigned Offset =
          isa<CXXOperatorCallExpr>(E) && isa_and_nonnull<CXXMethodDecl>(Callee)
              ? 1
              : 0;
      for (unsigned i = Offset; Callee && i < E->getNumArgs() &&
                                i - Offset < Callee->getNumParams();
           ++i)
        for (const FunctionDecl *Each : Callee->redecls())
          if (llvm::any_of(
                  Each->getParamDecl(i - Offset)->specific_attrs<AnnotateAttr>(),
                  [](const AnnotateAttr *Attribute) {
                    return Attribute->getAnnotation() ==
                           "malterlib-ends-argument";
                  }))
            Ended.push_back(E->getArg(i));
      return true;
    }
  } Ends;
  Ends.TraverseStmt(Function->getBody());
  return bodyCache<CLocalHolders>(Context).Ended[Function] =
             std::vector<const Expr *>(Ends.Ended.begin(), Ends.Ended.end());
}

bool ownsOneObject(const VarDecl *Owner, ASTContext &Context) {
  auto &Known = bodyCache<CLocalHolders>(Context).OwnsOne;
  if (const auto It = Known.find(Owner); It != Known.end())
    return It->second;
  const auto pNames = namesAround(Owner, Context);
  TraversalKindScope AsIs(Context, TK_AsIs);
  bool bOne = pNames != nullptr;
  if (bOne)
    if (const auto It = pNames->find(Owner); It != pNames->end())
      bOne = llvm::all_of(It->second, [&](const DeclRefExpr *Name) {
        return onlyAccessed(Name, Context);
      });
  if (const Decl *Function = bodyAround(Owner->getDeclContext());
      bOne && Function && Function->getBody()) {
    // (What it owns ended by hand.)
    bOne = llvm::none_of(endedByHand(Function, Context), [&](const Expr *Each) {
      return reachedFrom(Each, Owner, Context);
    });
  }
  bodyCache<CLocalHolders>(Context).OwnsOne[Owner] = bOne;
  return bOne;
}

bool changeableHolder(const ParmVarDecl *Parameter, ASTContext &Context) {
  const QualType Type = Parameter->getType();
  if (!Type->isLValueReferenceType() && !Type->isPointerType())
    return false;
  const QualType Pointee = Type->getPointeeType();
  return !Pointee.isConstQualified() && Pointee->isRecordType() &&
         canHoldKept(Pointee, Context);
}

void usesThatLeave(const ParmVarDecl *Parameter, ASTContext &Context,
                   llvm::SmallVectorImpl<const DeclRefExpr *> &Out) {
  const auto pNames = namesAround(Parameter, Context);
  if (!pNames)
    return;
  const auto It = pNames->find(Parameter);
  if (It == pNames->end())
    return;
  TraversalKindScope AsIs(Context, TK_AsIs);
  for (const DeclRefExpr *Name : It->second) {
    CHolderWalk Walk{Context, Parameter, EHolds::Kept, pNames,
                     bodyAround(Parameter->getDeclContext())};
    Walk.bPartsToo = true;
    if (!Walk.stays(Name, Parameter->getType()->isPointerType()
                              ? CHolderWalk::EWhat::Address
                              : CHolderWalk::EWhat::Object))
      Out.push_back(Name);
  }
}

void usesThatGiveOut(
    const ParmVarDecl *Parameter, ASTContext &Context,
    llvm::SmallVectorImpl<std::pair<const DeclRefExpr *, bool>> &Out) {
  const auto pNames = namesAround(Parameter, Context);
  if (!pNames)
    return;
  const auto It = pNames->find(Parameter);
  if (It == pNames->end())
    return;
  TraversalKindScope AsIs(Context, TK_AsIs);
  CHolderWalk::CSettled Settled;
  for (const DeclRefExpr *Name : It->second) {
    CHolderWalk Walk{Context, Parameter, EHolds::Parts, pNames,
                     bodyAround(Parameter->getDeclContext())};
    Walk.pSettled = &Settled;
    Walk.KeepsOf = dyn_cast<FunctionDecl>(Parameter->getDeclContext());
    if (!Walk.stays(Name, Parameter->getType()->isPointerType()
                              ? CHolderWalk::EWhat::Address
                              : CHolderWalk::EWhat::Object))
      Out.push_back({Name, Walk.bEnded});
  }
}

/// Whether an object of \p Type can refer to or hold one of \p Given, or a part
/// of it: a pointer or reference to it, a member, an element or a template
/// argument, to nothing told (`void *`), a class only named.
static bool leadsTo(QualType Type, QualType Given, ASTContext &Context) {
  auto Classes = [&](QualType From,
                     llvm::SmallPtrSetImpl<const CXXRecordDecl *> &Out) {
    // (Whether something in it isn't told.)
    bool bUntold = false;
    llvm::SmallVector<QualType, 8> Open{From};
    while (!Open.empty()) {
      QualType Of(Open.pop_back_val().getNonReferenceType()
                      ->getBaseElementTypeUnsafe(), 0);
      while (!Of->getPointeeType().isNull())
        Of = QualType(Of->getPointeeType()->getBaseElementTypeUnsafe(), 0);
      bUntold |= Of->isVoidType() || Of->isDependentType();
      const CXXRecordDecl *Class = Of->getAsCXXRecordDecl();
      if (!Class || !canHoldKept(Of, Context) ||
          !Out.insert(Class->getCanonicalDecl()).second)
        continue;
      if (const auto *Instance = dyn_cast<ClassTemplateSpecializationDecl>(Class))
        for (const TemplateArgument &Each : Instance->getTemplateArgs().asArray())
          if (Each.getKind() == TemplateArgument::Type)
            Open.push_back(Each.getAsType());
      if (!Class->hasDefinition()) {
        bUntold = true;
        continue;
      }
      for (const CXXBaseSpecifier &Base : Class->getDefinition()->bases())
        Open.push_back(Base.getType());
      for (const FieldDecl *Field : Class->getDefinition()->fields())
        Open.push_back(Field->getType());
    }
    return bUntold;
  };
  llvm::SmallPtrSet<const CXXRecordDecl *, 8> Of, Parts;
  if (Classes(Type, Of) || Given->isDependentType())
    return true;
  Classes(Given, Parts);
  return llvm::any_of(Parts, [&](const CXXRecordDecl *Each) {
    return Of.contains(Each) ||
           llvm::any_of(Of, [&](const CXXRecordDecl *Held) {
             return Held->hasDefinition() && Each->hasDefinition() &&
                    (Held->isDerivedFrom(Each) || Each->isDerivedFrom(Held));
           });
  });
}

namespace {

/// Follows what the functions of a class are given to keep to its members
/// (keptBy): from each parameter, by everything that is made with an expression
/// that names it, a local made so or a member that has it.
struct CKeptFlow {
  ASTContext &Context;
  CKeptBy &Kept;
  /// The functions of the class and its bases, and their member initializers.
  llvm::ArrayRef<const FunctionDecl *> Functions;
  llvm::ArrayRef<const Expr *> Initializers;
  llvm::SmallPtrSet<const ParmVarDecl *, 8> Asked;
  llvm::SmallVector<const ParmVarDecl *, 8> Open;
  std::optional<bool> Away;

  /// The member of the object that \p Into is or is a part of.
  static const FieldDecl *ownMember(const Expr *Into) {
    const FieldDecl *Field = nullptr;
    for (int Depth = 0; Into && Depth < 32; ++Depth) {
      Into = Into->IgnoreParenCasts();
      if (const auto *Named = dyn_cast<MemberExpr>(Into)) {
        if (const auto *Of = dyn_cast<FieldDecl>(Named->getMemberDecl()))
          Field = Of;
        Into = Named->getBase();
      } else if (const auto *Element = dyn_cast<ArraySubscriptExpr>(Into))
        Into = Element->getBase();
      else if (const auto *Unary = dyn_cast<UnaryOperator>(Into))
        Into = Unary->getSubExpr();
      else if (const auto *Call = dyn_cast<CXXMemberCallExpr>(Into))
        Into = Call->getImplicitObjectArgument();
      else if (const auto *Operator = dyn_cast<CXXOperatorCallExpr>(Into))
        Into = Operator->getNumArgs() ? Operator->getArg(0) : nullptr;
      else
        break;
    }
    return isa_and_nonnull<CXXThisExpr>(Into) ? Field : nullptr;
  }

  /// What an expression names.
  struct CNamed : TCVisitOnce<CNamed> {
    const llvm::SmallPtrSetImpl<const VarDecl *> &Locals;
    const llvm::SmallPtrSetImpl<const FieldDecl *> &Members;
    bool bGiven = false, bThis = false;
    CNamed(const llvm::SmallPtrSetImpl<const VarDecl *> &Locals,
           const llvm::SmallPtrSetImpl<const FieldDecl *> &Members)
        : Locals(Locals), Members(Members) {}
    bool shouldVisitImplicitCode() const { return true; }
    bool VisitDeclRefExpr(DeclRefExpr *E) {
      const auto *Variable = dyn_cast<VarDecl>(E->getDecl());
      if (const auto *Binding = dyn_cast<BindingDecl>(E->getDecl()))
        Variable = dyn_cast_or_null<VarDecl>(Binding->getDecomposedDecl());
      bGiven |= Variable && Locals.contains(Variable);
      return true;
    }
    bool VisitMemberExpr(MemberExpr *E) {
      const auto *Field = dyn_cast<FieldDecl>(E->getMemberDecl());
      bGiven |= Field && Members.contains(Field);
      return true;
    }
  };

  /// The object itself, or its address.
  static bool isObject(const Expr *E) {
    E = E->IgnoreParenImpCasts();
    if (const auto *Unary = dyn_cast<UnaryOperator>(E);
        Unary && (Unary->getOpcode() == UO_Deref ||
                  Unary->getOpcode() == UO_AddrOf))
      return isObject(Unary->getSubExpr());
    return isa<CXXThisExpr>(E);
  }

  /// The members and locals that an expression for a place names, and whether
  /// the object is used in another way (a function of it that gives a place).
  struct CPlaces : TCVisitOnce<CPlaces> {
    llvm::SmallVector<const FieldDecl *, 4> Members;
    llvm::SmallVector<const VarDecl *, 4> Locals;
    unsigned nObject = 0, nOfMembers = 0;
    bool shouldVisitImplicitCode() const { return true; }
    bool VisitDeclRefExpr(DeclRefExpr *E) {
      const auto *Variable = dyn_cast<VarDecl>(E->getDecl());
      if (const auto *Binding = dyn_cast<BindingDecl>(E->getDecl()))
        Variable = dyn_cast_or_null<VarDecl>(Binding->getDecomposedDecl());
      if (Variable && Variable->hasLocalStorage())
        Locals.push_back(Variable);
      return true;
    }
    bool VisitMemberExpr(MemberExpr *E) {
      if (const auto *Field = dyn_cast<FieldDecl>(E->getMemberDecl());
          Field && isObject(E->getBase()->IgnoreParenCasts())) {
        Members.push_back(Field);
        ++nOfMembers;
      }
      return true;
    }
    bool VisitCXXThisExpr(CXXThisExpr *) {
      ++nObject;
      return true;
    }
  };

  /// Each thing a body does that can put a value somewhere.
  struct CEvents : TCVisitOnce<CEvents> {
    llvm::SmallVector<std::pair<const Expr *, const Expr *>, 16> Stored;
    llvm::SmallVector<std::pair<const VarDecl *, const Expr *>, 16> Made;
    llvm::SmallVector<const Expr *, 16> Calls;
    bool shouldVisitImplicitCode() const { return true; }
    bool VisitVarDecl(VarDecl *Variable) {
      if (Variable->getInit())
        Made.push_back({Variable, Variable->getInit()});
      return true;
    }
    bool VisitBinaryOperator(BinaryOperator *E) {
      if (E->isAssignmentOp())
        Stored.push_back({E->getLHS(), E->getRHS()});
      return true;
    }
    bool VisitCallExpr(CallExpr *E) {
      Calls.push_back(E);
      return true;
    }
    bool VisitCXXConstructExpr(CXXConstructExpr *E) {
      Calls.push_back(E);
      return true;
    }
    bool VisitCXXNewExpr(CXXNewExpr *E) {
      if (E->getInitializer())
        for (const Expr *Place : E->placement_arguments())
          Given.push_back({Place, E->getInitializer()});
      return true;
    }
    /// A class made of its members, one a reference or a pointer to another
    /// place: what is beside it can get there.
    bool VisitInitListExpr(InitListExpr *E) {
      if (E->getType()->isRecordType())
        for (const Expr *Place : E->inits())
          if (Place && (Place->isGLValue() || Place->getType()->isPointerType()))
            Given.push_back({Place, E});
      return true;
    }
    /// Where something is made at an address that is given, or beside one.
    llvm::SmallVector<std::pair<const Expr *, const Expr *>, 2> Given;
  };

  void ask(const FunctionDecl *Callee, unsigned i) {
    if (Callee && i < Callee->getNumParams() &&
        Asked.insert(Callee->getParamDecl(i)).second)
      Open.push_back(Callee->getParamDecl(i));
  }
  void lost(QualType Type, const FunctionDecl *Function) {
    Type = Type.getNonReferenceType();
    if (Type->isPointerType())
      Type = Type->getPointeeType();
    if (const auto *Method = dyn_cast<CXXMethodDecl>(Function))
      if (const std::pair Each(Type, Method->getParent());
          !llvm::is_contained(Kept.Lost, Each))
        Kept.Lost.push_back(Each);
  }

  /// Whether \p Type is a parameter's that a function can change what it is given
  /// through.
  static bool changeable(QualType Type) {
    if (Type->isReferenceType() || Type->isPointerType())
      return !Type->getPointeeType().isConstQualified();
    return Type->isRecordType();
  }

  /// Whether \p Type is or has a designation, or is a class.
  static bool carries(QualType Type) {
    Type = QualType(Type.getNonReferenceType()->getBaseElementTypeUnsafe(), 0);
    return !Type->isArithmeticType() && !Type->isEnumeralType() &&
           !Type->isVoidType() && !Type->isNullPtrType();
  }

  /// Whether a body of the class, of a base or of a member initializer gives the
  /// object to something: then a function that is given only the parameter can
  /// have a way to every member. To a member whose address is given away it has
  /// one: that one gets the parameter.
  bool givesObjectAway() {
    if (Away)
      return *Away;
    struct CAway : TCVisitOnce<CAway> {
      bool bAway = false;
      llvm::SmallPtrSet<const FieldDecl *, 4> Members;
      /// The uses of the object that give it to nothing.
      llvm::SmallPtrSet<const Expr *, 16> Used;
      bool shouldVisitImplicitCode() const { return true; }
      void giveMember(const Expr *E) {
        if (const FieldDecl *Field = ownMember(E))
          Members.insert(Field);
      }
      void use(const Expr *E) {
        for (E = E->IgnoreParenImpCasts();;) {
          const auto *Unary = dyn_cast<UnaryOperator>(E);
          if (!Unary)
            break;
          Used.insert(Unary);
          E = Unary->getSubExpr()->IgnoreParenImpCasts();
        }
        Used.insert(E);
      }
      bool VisitMemberExpr(MemberExpr *E) {
        use(E->getBase());
        return true;
      }
      bool VisitBinaryOperator(BinaryOperator *E) {
        if (E->isComparisonOp()) {
          use(E->getLHS());
          use(E->getRHS());
        }
        return true;
      }
      bool VisitReturnStmt(ReturnStmt *S) {
        if (S->getRetValue() && S->getRetValue()->isGLValue() &&
            isObject(S->getRetValue()))
          use(S->getRetValue());
        return true;
      }
      bool VisitLambdaExpr(LambdaExpr *E) {
        for (const Expr *Each : E->capture_inits())
          if (Each && isa<CXXThisExpr>(Each->IgnoreParenImpCasts()))
            use(Each);
        return true;
      }
      bool VisitUnaryOperator(UnaryOperator *E) {
        if (E->getOpcode() == UO_AddrOf && !Used.contains(E))
          giveMember(E->getSubExpr());
        return true;
      }
      bool VisitCXXThisExpr(CXXThisExpr *E) {
        bAway |= !Used.contains(E);
        return true;
      }
      bool VisitCallExpr(CallExpr *E) {
        const FunctionDecl *Callee = E->getDirectCallee();
        const bool bObject = isa<CXXOperatorCallExpr>(E) &&
                             isa_and_nonnull<CXXMethodDecl>(Callee);
        if (bObject && E->getNumArgs())
          use(E->getArg(0));
        for (unsigned i = bObject ? 1 : 0; Callee && i < E->getNumArgs(); ++i)
          if (i - bObject < Callee->getNumParams())
            given(Callee->getParamDecl(i - bObject)->getType(), E->getArg(i));
        return true;
      }
      bool VisitCXXConstructExpr(CXXConstructExpr *E) {
        for (unsigned i = 0; i < E->getNumArgs(); ++i)
          if (i < E->getConstructor()->getNumParams())
            given(E->getConstructor()->getParamDecl(i)->getType(), E->getArg(i));
        return true;
      }
      /// (By a changeable reference; one to what is moved from takes the value.)
      void given(QualType Type, const Expr *Argument) {
        if (Type->isLValueReferenceType() && changeable(Type))
          giveMember(Argument);
      }
    };
    CAway Uses;
    for (const Expr *Each : Initializers)
      Uses.TraverseStmt(const_cast<Expr *>(Each));
    for (const FunctionDecl *Function : Functions) {
      const FunctionDecl *Defined = nullptr;
      if (!Function->hasBody(Defined) || Defined->isDependentContext())
        continue;
      Uses.TraverseStmt(Defined->getBody());
      if (const auto *Constructor = dyn_cast<CXXConstructorDecl>(Defined))
        for (const CXXCtorInitializer *Init : Constructor->inits())
          if (Init->getInit())
            Uses.TraverseStmt(Init->getInit());
      if (Uses.bAway)
        break;
    }
    Kept.Bound.insert(Uses.Members.begin(), Uses.Members.end());
    Away = Uses.bAway;
    return *Away;
  }

  /// Whether what is stored in \p Place is followed: in a member or a local, or
  /// through one; not in static storage, nor where it isn't told.
  static bool followedPlace(const Expr *Place) {
    if (ownMember(Place))
      return true;
    const Expr *Root = Place;
    for (int Depth = 0; Depth < 32; ++Depth) {
      Root = Root->IgnoreParenCasts();
      if (const auto *Named = dyn_cast<MemberExpr>(Root))
        Root = Named->getBase();
      else if (const auto *Element = dyn_cast<ArraySubscriptExpr>(Root))
        Root = Element->getBase();
      else if (const auto *Unary = dyn_cast<UnaryOperator>(Root))
        Root = Unary->getSubExpr();
      else
        break;
    }
    if (const auto *Name = dyn_cast<DeclRefExpr>(Root))
      if (const auto *Variable = dyn_cast<VarDecl>(Name->getDecl());
          Variable && !Variable->hasLocalStorage())
        return false;
    CPlaces Places;
    Places.TraverseStmt(const_cast<Expr *>(Place));
    return !Places.Members.empty() || !Places.Locals.empty() || Places.nObject;
  }

  /// Whether the call or construction \p Use, given \p Given, does with it what
  /// is followed: it goes no further than the operands and the result, by what
  /// the function can do with it.
  bool followedCall(const Expr *Use, const Stmt *Given) {
    if (const auto *Made = dyn_cast<CXXConstructExpr>(Use)) {
      for (unsigned i = 0; i < Made->getNumArgs(); ++i)
        if (Made->getArg(i) == Given && i < Made->getConstructor()->getNumParams())
          return !changeable(
                     Made->getConstructor()->getParamDecl(i)->getType()) ||
                 !givesObjectAway();
      return !givesObjectAway();
    }
    const auto *Call = cast<CallExpr>(Use);
    const FunctionDecl *Callee = Call->getDirectCallee();
    const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
    if (Call->getCallee() == Given)
      // (Called itself, or a function of it.)
      return (Method && Method->isConst()) || !givesObjectAway();
    if (!Callee && isa<CXXMemberCallExpr>(Call))
      return false;
    if (Callee && Callee->getBuiltinID())
      switch (Callee->getBuiltinID()) {
      case Builtin::BI__builtin_addressof:
      case Builtin::BIaddressof:
      case Builtin::BI__addressof:
      case Builtin::BImove:
      case Builtin::BImove_if_noexcept:
      case Builtin::BIforward:
      case Builtin::BIforward_like:
      case Builtin::BIas_const:
      case Builtin::BI__builtin_launder:
      case Builtin::BI__builtin_expect:
      case Builtin::BI__builtin_memcpy:
      case Builtin::BI__builtin_memmove:
      case Builtin::BI__builtin_memcmp:
      case Builtin::BI__builtin_memset:
      case Builtin::BImemcpy:
      case Builtin::BImemmove:
      case Builtin::BImemcmp:
      case Builtin::BImemset:
        return true;
      default:
        return false;
      }
    const bool bObject = isa<CXXOperatorCallExpr>(Call) && Method &&
                         Method->isImplicitObjectMemberFunction();
    if (Method && Method->getParent()->isLambda())
      // (Its parameter is followed in its body: follow; not a template's.)
      return (bObject && Call->getNumArgs() && Call->getArg(0) == Given) ||
             !Method->isTemplateInstantiation();
    if (const auto *Member = dyn_cast<CXXMemberCallExpr>(Call);
        Member && isObject(Member->getImplicitObjectArgument()))
      // (On to a function of the object: ask, in the body that is run.)
      return Method && (!Method->isVirtual() || Method->hasAttr<FinalAttr>());
    const auto *Type =
        Callee ? Callee->getType()->getAs<FunctionProtoType>()
               : dyn_cast_or_null<FunctionProtoType>([&]() -> const ::clang::Type * {
                   QualType Of = Call->getCallee()->getType();
                   if (!Of->getPointeeType().isNull())
                     Of = Of->getPointeeType();
                   return Of->getAs<FunctionProtoType>();
                 }());
    for (unsigned i = 0; i < Call->getNumArgs(); ++i) {
      if (Call->getArg(i) != Given)
        continue;
      if (bObject && i == 0)
        return Method->isConst() || !givesObjectAway();
      const unsigned iParameter = i - (bObject ? 1 : 0);
      if (Type && iParameter < Type->getNumParams() &&
          !changeable(Type->getParamType(iParameter)))
        return true;
      return !givesObjectAway();
    }
    return false;
  }

  /// Whether every use of what \p Locals have in the bodies of \p Parents is one
  /// that is followed: a closed list; any other use loses it.
  bool followed(llvm::ArrayRef<const DeclRefExpr *> Mentions,
                const ParentMap &Parents,
                llvm::function_ref<bool(const Expr *)> Names) {
    // (Many names of it in one expression go the same way on.)
    llvm::SmallPtrSet<const Stmt *, 32> Seen;
    for (const DeclRefExpr *Mention : Mentions) {
      const Stmt *At = Mention;
      bool bAddress = false;
      for (bool bOn = true; bOn;) {
        const Stmt *On = Parents.getParent(At);
        if (!On)
          break;
        // (A number or a truth value got from it, unless it is its address.)
        if (const auto *Cast = dyn_cast<CastExpr>(At))
          bAddress |= Cast->getCastKind() == CK_PointerToIntegral;
        if (const auto *Value = dyn_cast<Expr>(At);
            Value && !Value->isGLValue() && !carries(Value->getType()) &&
            (!bAddress || Value->getType()->isBooleanType()))
          break;
        const Stmt *From = At;
        At = On;
        switch (On->getStmtClass()) {
        // The same value, a part of it, or something made of it.
        case Stmt::ParenExprClass:
        case Stmt::ImplicitCastExprClass:
        case Stmt::CStyleCastExprClass:
        case Stmt::CXXStaticCastExprClass:
        case Stmt::CXXReinterpretCastExprClass:
        case Stmt::CXXConstCastExprClass:
        case Stmt::CXXDynamicCastExprClass:
        case Stmt::CXXFunctionalCastExprClass:
        case Stmt::BuiltinBitCastExprClass:
        case Stmt::MaterializeTemporaryExprClass:
        case Stmt::CXXBindTemporaryExprClass:
        case Stmt::ExprWithCleanupsClass:
        case Stmt::ConstantExprClass:
        case Stmt::SubstNonTypeTemplateParmExprClass:
        case Stmt::MemberExprClass:
        case Stmt::ArraySubscriptExprClass:
        case Stmt::OpaqueValueExprClass:
        case Stmt::InitListExprClass:
        case Stmt::CXXParenListInitExprClass:
        case Stmt::CXXStdInitializerListExprClass:
        case Stmt::ArrayInitLoopExprClass:
        case Stmt::CompoundLiteralExprClass:
        case Stmt::ParenListExprClass:
        case Stmt::CXXNewExprClass:
        case Stmt::LambdaExprClass:
          break;
        case Stmt::ConditionalOperatorClass:
          bOn = cast<ConditionalOperator>(On)->getCond() != From;
          break;
        case Stmt::BinaryConditionalOperatorClass:
          break;
        case Stmt::UnaryOperatorClass:
          bOn = cast<UnaryOperator>(On)->getOpcode() != UO_LNot;
          break;
        case Stmt::CompoundAssignOperatorClass:
        case Stmt::BinaryOperatorClass: {
          const auto *Binary = cast<BinaryOperator>(On);
          if (Binary->isAssignmentOp()) {
            if (Binary->getRHS() == From && !followedPlace(Binary->getLHS()))
              return false;
          } else if (Binary->isComparisonOp() || Binary->isLogicalOp())
            bOn = false;
          else if (Binary->getOpcode() == BO_Comma)
            bOn = Binary->getRHS() == From;
          break;
        }
        case Stmt::CallExprClass:
        case Stmt::CXXMemberCallExprClass:
        case Stmt::CXXOperatorCallExprClass:
        case Stmt::UserDefinedLiteralClass:
        case Stmt::CXXConstructExprClass:
        case Stmt::CXXTemporaryObjectExprClass:
          if (!followedCall(cast<Expr>(On), From))
            return false;
          break;
        case Stmt::DeclStmtClass:
          for (const Decl *Each : cast<DeclStmt>(On)->decls())
            if (const auto *Variable = dyn_cast<VarDecl>(Each);
                Variable && !Variable->hasLocalStorage() &&
                Variable->getInit() && Names(Variable->getInit()))
              return false;
          bOn = false;
          break;
        // Only read, asked about, given back or ended.
        case Stmt::CompoundStmtClass:
        case Stmt::IfStmtClass:
        case Stmt::WhileStmtClass:
        case Stmt::DoStmtClass:
        case Stmt::ForStmtClass:
        case Stmt::CXXForRangeStmtClass:
        case Stmt::SwitchStmtClass:
        case Stmt::CaseStmtClass:
        case Stmt::DefaultStmtClass:
        case Stmt::LabelStmtClass:
        case Stmt::AttributedStmtClass:
        case Stmt::ReturnStmtClass:
        case Stmt::UnaryExprOrTypeTraitExprClass:
        case Stmt::CXXNoexceptExprClass:
        case Stmt::CXXTypeidExprClass:
        case Stmt::CXXDeleteExprClass:
        case Stmt::CXXPseudoDestructorExprClass:
          bOn = false;
          break;
        default:
          return false;
        }
        if (bOn && !Seen.insert(On).second)
          // (Not for a call or an assignment: which operand it is matters.)
          if (!isa<CallExpr, CXXConstructExpr, BinaryOperator,
                   ConditionalOperator>(On))
            break;
      }
    }
    return true;
  }

  /// What \p Defined, a body, does with what \p Locals (a parameter) and the
  /// members that are kept have. \p bThis: it is a function of the object.
  void follow(const FunctionDecl *Defined, const ParmVarDecl *Parameter) {
    llvm::SmallPtrSet<const VarDecl *, 8> Locals;
    if (Parameter)
      Locals.insert(Parameter);
    CEvents Events;
    Events.TraverseStmt(Defined->getBody());
    const auto *Constructor = dyn_cast<CXXConstructorDecl>(Defined);
    if (Constructor)
      for (const CXXCtorInitializer *Init : Constructor->inits())
        if (Init->getInit())
          Events.TraverseStmt(Init->getInit());
    auto Names = [&](const Expr *E) {
      CNamed Named(Locals, Kept.Bound);
      Named.TraverseStmt(const_cast<Expr *>(E));
      return Named.bGiven;
    };
    for (bool bMore = true; bMore;) {
      bMore = false;
      for (const auto &[Variable, Value] : Events.Made)
        if (!Locals.contains(Variable) && Names(Value)) {
          Locals.insert(Variable);
          bMore = true;
        }
      if (Constructor)
        for (const CXXCtorInitializer *Init : Constructor->inits())
          if (const FieldDecl *Field = Init->getAnyMember();
              Field && !Kept.Bound.contains(Field) && Init->getInit() &&
              Names(Init->getInit())) {
            Kept.Bound.insert(Field);
            bMore = true;
          }
      // \p bGiven: \p Place is given on, so that what it points to can be
      // written; else it is what is written.
      auto Into = [&](const Expr *Place, const Expr *Value, bool bGiven) {
        if (const FieldDecl *Field = ownMember(Place)) {
          bMore |= Kept.Bound.insert(Field).second;
          return;
        }
        const Expr *Written = Place->IgnoreParenImpCasts();
        for (;;) {
          if (const auto *Named = dyn_cast<MemberExpr>(Written);
              Named && !Named->isArrow())
            Written = Named->getBase()->IgnoreParenImpCasts();
          else if (const auto *Element = dyn_cast<ArraySubscriptExpr>(Written);
                   Element && Element->getBase()
                                  ->IgnoreParenImpCasts()
                                  ->getType()
                                  ->isArrayType())
            Written = Element->getBase()->IgnoreParenImpCasts();
          else
            break;
        }
        const auto *Name = dyn_cast<DeclRefExpr>(Written);
        const auto *Local = Name ? dyn_cast<VarDecl>(Name->getDecl()) : nullptr;
        if (Local && Local->hasLocalStorage()) {
          bMore |= Locals.insert(Local).second;
          if (!Local->getType()->isReferenceType() && !bGiven)
            return;
        }
        // (Through a name of it, a pointer or an iterator to it, or what a
        // function of the object gives: what they are made from.)
        CPlaces Places;
        Places.TraverseStmt(const_cast<Expr *>(Place));
        llvm::SmallPtrSet<const VarDecl *, 8> Followed;
        for (size_t i = 0; i < Places.Locals.size(); ++i) {
          const VarDecl *From = Places.Locals[i];
          if (!Followed.insert(From).second)
            continue;
          if (carries(From->getType()))
            bMore |= Locals.insert(From).second;
          const size_t nMembers = Places.Members.size();
          for (const auto &[Variable, Init] : Events.Made)
            if (Variable == From)
              Places.TraverseStmt(const_cast<Expr *>(Init));
          for (const auto &[Into, Init] : Events.Stored)
            if (const auto *Named =
                    dyn_cast<DeclRefExpr>(Into->IgnoreParenImpCasts());
                Named && Named->getDecl() == From)
              Places.TraverseStmt(const_cast<Expr *>(Init));
          // (A local of the member's own type is a copy of it.)
          const QualType Type = From->getType();
          if (!Type->isReferenceType() && !Type->isPointerType())
            Places.Members.erase(
                std::remove_if(Places.Members.begin() + nMembers,
                               Places.Members.end(),
                               [&](const FieldDecl *Each) {
                                 return Context.hasSameUnqualifiedType(
                                     Each->getType().getNonReferenceType(),
                                     Type);
                               }),
                Places.Members.end());
        }
        for (const FieldDecl *Field : Places.Members)
          bMore |= Kept.Bound.insert(Field).second;
        if (Places.nObject > Places.nOfMembers)
          lost(Parameter ? Parameter->getType() : Value->getType(), Defined);
      };
      for (const auto &[Place, Value] : Events.Stored)
        if (Names(Value))
          Into(Place, Value, false);
      for (const auto &[Place, Value] : Events.Given)
        if (Names(Value) && !Names(Place))
          Into(Place, Value, true);
      for (const Expr *Use : Events.Calls) {
        llvm::SmallVector<const Expr *, 4> Arguments;
        const Expr *Object = nullptr;
        const FunctionDecl *Callee = nullptr;
        if (const auto *Made = dyn_cast<CXXConstructExpr>(Use)) {
          Arguments.append(Made->arg_begin(), Made->arg_end());
          Callee = Made->getConstructor();
        } else {
          const auto *Call = cast<CallExpr>(Use);
          Callee = Call->getDirectCallee();
          Arguments.append(Call->arg_begin(), Call->arg_end());
          if (const auto *Member = dyn_cast<CXXMemberCallExpr>(Call))
            Object = Member->getImplicitObjectArgument();
          else if (isa<CXXOperatorCallExpr>(Call) &&
                   isa_and_nonnull<CXXMethodDecl>(Callee) &&
                   !Arguments.empty()) {
            Object = Arguments.front();
            Arguments.erase(Arguments.begin());
          }
        }
        const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
        const bool bClosure = Method && Method->getParent()->isLambda() &&
                              !Method->isTemplateInstantiation();
        const bool bObjectGiven = Object && Names(Object);
        bool bAny = bObjectGiven;
        for (unsigned i = 0; i < Arguments.size(); ++i)
          if (Names(Arguments[i])) {
            bAny = true;
            // (On to a closure's parameter, whose body is a part of this one.)
            if (bClosure && i < Method->getNumParams())
              bMore |= Locals.insert(Method->getParamDecl(i)).second;
            // (On to a function of the object: what that does with it.)
            if ((Object && isObject(Object)) ||
                (isa<CXXConstructExpr>(Use) && Constructor &&
                 llvm::any_of(Constructor->inits(),
                              [&](const CXXCtorInitializer *Init) {
                                return !Init->isAnyMemberInitializer() &&
                                       Init->getInit() &&
                                       Init->getInit()->IgnoreImplicit() == Use;
                              })))
              ask(Callee, i);
          }
        if (!bAny)
          continue;
        // (What the call is made on, or is given beside it, can get it.)
        if (Object && !bObjectGiven && !isObject(Object))
          Into(Object, Use, Object->getType()->isPointerType());
        for (const Expr *Argument : Arguments) {
          if (isObject(Argument)) {
            // (The object itself: anything can be done to its members.)
            if (Parameter)
              lost(Parameter->getType(), Defined);
          } else if (!Names(Argument))
            Into(Argument, Use, true);
        }
      }
    }
    if (!Parameter)
      return;
    // Every use of it is one of those above, or it can be anywhere.
    struct CMentions : TCVisitOnce<CMentions> {
      const llvm::SmallPtrSetImpl<const VarDecl *> &Locals;
      llvm::SmallVector<const DeclRefExpr *, 16> Of;
      CMentions(const llvm::SmallPtrSetImpl<const VarDecl *> &Locals)
          : Locals(Locals) {}
      bool shouldVisitImplicitCode() const { return true; }
      bool VisitDeclRefExpr(DeclRefExpr *E) {
        const auto *Variable = dyn_cast<VarDecl>(E->getDecl());
        if (const auto *Binding = dyn_cast<BindingDecl>(E->getDecl()))
          Variable = dyn_cast_or_null<VarDecl>(Binding->getDecomposedDecl());
        if (Variable && Locals.contains(Variable))
          Of.push_back(E);
        return true;
      }
    } Mentions(Locals);
    ParentMap Parents(Defined->getBody());
    Mentions.TraverseStmt(Defined->getBody());
    if (Constructor)
      for (const CXXCtorInitializer *Init : Constructor->inits())
        if (Init->getInit()) {
          Parents.addStmt(Init->getInit());
          Mentions.TraverseStmt(Init->getInit());
        }
    if (!followed(Mentions.Of, Parents, Names))
      lost(Parameter->getType(), Defined);
  }
};

} // namespace

/// What \p Class and its bases do with what their constructors and member
/// functions are given by a parameter that is declared to keep it and can hold
/// something: the members that get it, followed through the bodies that are
/// seen; where one isn't, the type, for every member that can have it.
static const CKeptBy &keptBy(const CXXRecordDecl *Class, ASTContext &Context) {
  Class = Class->getDefinition();
  auto &Known = bodyCache<CLocalHolders>(Context).Keepers;
  if (const auto It = Known.find(Class); It != Known.end())
    return It->second;
  CKeptBy Kept;
  llvm::SmallVector<const FunctionDecl *, 16> Functions;
  llvm::SmallVector<const Expr *, 8> Initializers;
  llvm::SmallPtrSet<const CXXRecordDecl *, 4> Asked;
  llvm::SmallVector<const CXXRecordDecl *, 4> Classes{Class};
  while (!Classes.empty()) {
    const CXXRecordDecl *Of = Classes.pop_back_val();
    if (!Of || !Of->hasDefinition() ||
        !Asked.insert(Of->getCanonicalDecl()).second)
      continue;
    for (const Decl *Each : Of->getDefinition()->decls())
      if (const auto *Template = dyn_cast<FunctionTemplateDecl>(Each))
        for (const FunctionDecl *Made : snapshotOf(Template->specializations()))
          Functions.push_back(Made);
      else if (const auto *Method = dyn_cast<CXXMethodDecl>(Each))
        Functions.push_back(Method);
      else if (const auto *Field = dyn_cast<FieldDecl>(Each);
               Field && Field->hasInClassInitializer() &&
               Field->getInClassInitializer())
        Initializers.push_back(Field->getInClassInitializer());
    for (const CXXBaseSpecifier &Base : Of->getDefinition()->bases())
      Classes.push_back(Base.getType()->getAsCXXRecordDecl());
  }
  CKeptFlow Flow{Context, Kept, Functions, Initializers, {}, {}, {}};
  for (const FunctionDecl *Function : Functions)
    for (const ParmVarDecl *Each : Function->parameters()) {
      const QualType Type = Each->getType().getNonReferenceType();
      if (keepsValueOf(Function, Each->getFunctionScopeIndex()) &&
          canHoldKept(Type->isPointerType() ? Type->getPointeeType() : Type,
                      Context))
        Flow.ask(Function, Each->getFunctionScopeIndex());
    }
  while (!Flow.Open.empty()) {
    const ParmVarDecl *Parameter = Flow.Open.pop_back_val();
    const auto *Function = cast<FunctionDecl>(Parameter->getDeclContext());
    const FunctionDecl *Defined = nullptr;
    if (Function->hasBody(Defined) && !Defined->isDependentContext())
      Flow.follow(Defined,
                  Defined->getParamDecl(Parameter->getFunctionScopeIndex()));
    else if (!Function->isDefaulted() && !Function->isDeleted())
      Flow.lost(Parameter->getType(), Function);
  }
  // (One member's to another, in any function of the class.)
  for (size_t nBound = 0; !Kept.Bound.empty() && nBound != Kept.Bound.size();) {
    nBound = Kept.Bound.size();
    for (const FunctionDecl *Function : Functions)
      if (const FunctionDecl *Defined = nullptr;
          Function->hasBody(Defined) && !Defined->isDependentContext())
        Flow.follow(Defined, nullptr);
  }
  return bodyCache<CLocalHolders>(Context).Keepers[Class] = std::move(Kept);
}

namespace {

/// The body of a member function of a class that keeps what it is given
/// (keptMemberStores): what is stored where.
struct CKeeperBody : TCVisitOnce<CKeeperBody> {
  ASTContext &Context;
  const CXXRecordDecl *Class;
  const CKeptBy &Kept;
  /// The locals that have, or refer to, what the object keeps, with the member.
  llvm::DenseMap<const VarDecl *, const FieldDecl *> Derived;
  /// Those of them that have it by more than a value that a call gave.
  llvm::DenseMap<const VarDecl *, const FieldDecl *> Direct;
  /// Each value given to a local, and to the parameters of a closure by what the
  /// call it is given to is made on or with.
  llvm::SmallVector<std::pair<const VarDecl *, const Expr *>, 8> Given;
  /// The statements that can store: assignments, calls, declarations.
  llvm::SmallVector<const Expr *, 16> Uses;
  llvm::SmallVector<const VarDecl *, 4> Statics;

  CKeeperBody(ASTContext &Context, const CXXRecordDecl *Class,
              const CKeptBy &Kept)
      : Context(Context), Class(Class), Kept(Kept) {}
  bool shouldVisitImplicitCode() const { return true; }

  /// Whether a value of \p Type can be what is kept or lead to it.
  bool carries(QualType Type) const {
    if (Type.isNull() || Type->isDependentType())
      return false;
    Type = QualType(Type.getNonReferenceType()->getBaseElementTypeUnsafe(), 0);
    if (Type->isPointerType())
      return Type->getPointeeType()->isPointerType() ||
             (!Type->getPointeeType()->isFunctionType() &&
              !Type->getPointeeType()->isAnyCharacterType());
    return canHoldKept(Type, Context);
  }
  bool memberKept(const FieldDecl *Field) const {
    const QualType Type(Field->getType()->getBaseElementTypeUnsafe(), 0);
    const QualType Pointee = Type->getPointeeType();
    return canHoldKept(Pointee.isNull() ? Type : Pointee, Context) &&
           !staticStorageOfDeclaration(Field) &&
           (Kept.Bound.contains(Field) ||
            llvm::any_of(Kept.Lost, [&](const auto &Each) {
              const auto *Of = cast<CXXRecordDecl>(Field->getParent());
              return (Each.second->getCanonicalDecl() == Of->getCanonicalDecl() ||
                      Each.second->isDerivedFrom(Of)) &&
                     leadsTo(Field->getType(), Each.first, Context);
            }));
  }
  /// Whether \p E is an object of the class, `this` or another, or its address.
  bool ownObject(const Expr *E) const {
    for (int Depth = 0; E && Depth < 8; ++Depth) {
      E = withoutKeeping(E);
      const auto *Unary = dyn_cast<UnaryOperator>(E);
      if (!Unary)
        break;
      E = Unary->getSubExpr();
    }
    if (isa_and_nonnull<CXXThisExpr>(E))
      return true;
    if (!isa_and_nonnull<DeclRefExpr>(E))
      return false;
    const QualType Type = E->getType();
    const CXXRecordDecl *Of = Type->isPointerType()
                                  ? Type->getPointeeCXXRecordDecl()
                                  : Type->getAsCXXRecordDecl();
    return Of && Of->hasDefinition() &&
           (Of->getCanonicalDecl() == Class->getCanonicalDecl() ||
            Of->isDerivedFrom(Class) || Class->isDerivedFrom(Of));
  }

  /// The kept member that \p Of is, is a part of, points to, is given by a
  /// function of, or is a copy of or made with one of these; else null. Each
  /// expression is asked once, in the order they are written. With \p bResults
  /// false not by a value that a call gives, which can be another one.
  const FieldDecl *behind(const Expr *Of, bool bResults = true) const {
    llvm::SmallVector<const Expr *, 8> Open{Of};
    llvm::SmallPtrSet<const Expr *, 8> Asked;
    auto Ask = [&](llvm::ArrayRef<const Expr *> Each) {
      Open.append(Each.rbegin(), Each.rend());
    };
    while (!Open.empty()) {
      const Expr *Value = Open.pop_back_val();
      if (!Value)
        continue;
      Value = withoutKeeping(Value);
      if (!Asked.insert(Value).second ||
          (!carries(Value->getType()) && !isa<InitListExpr>(Value)))
        continue;
      if (const auto *Named = dyn_cast<MemberExpr>(Value)) {
        const auto *Field = dyn_cast<FieldDecl>(Named->getMemberDecl());
        if (!Field)
          continue;
        if (!ownObject(Named->getBase()))
          Ask(Named->getBase());
        else if (memberKept(Field))
          return Field;
      } else if (const auto *Name = dyn_cast<DeclRefExpr>(Value)) {
        const auto *Binding = dyn_cast<BindingDecl>(Name->getDecl());
        const auto *Variable = dyn_cast_or_null<VarDecl>(
            Binding ? Binding->getDecomposedDecl() : Name->getDecl());
        if (const FieldDecl *Field =
                Variable ? (bResults ? Derived : Direct).lookup(Variable)
                         : nullptr)
          return Field;
      } else if (const auto *Unary = dyn_cast<UnaryOperator>(Value))
        Ask(Unary->getSubExpr());
      else if (const auto *Binary = dyn_cast<BinaryOperator>(Value)) {
        if (Binary->isAssignmentOp() || Binary->isCommaOp())
          Ask(Binary->getRHS());
        else
          Ask({Binary->getLHS(), Binary->getRHS()});
      } else if (const auto *Either = dyn_cast<AbstractConditionalOperator>(Value))
        Ask({Either->getTrueExpr(), Either->getFalseExpr()});
      else if (const auto *Element = dyn_cast<ArraySubscriptExpr>(Value))
        Ask(Element->getBase());
      else if (const auto *Opaque = dyn_cast<OpaqueValueExpr>(Value))
        Ask(Opaque->getSourceExpr());
      else if (const auto *List = dyn_cast<InitListExpr>(Value))
        Ask(List->inits());
      else if (const auto *List = dyn_cast<CXXParenListInitExpr>(Value))
        Ask(List->getInitExprs());
      else if (const auto *Made = dyn_cast<CXXConstructExpr>(Value))
        Ask({Made->getArgs(), Made->getNumArgs()});
      else if (const auto *New = dyn_cast<CXXNewExpr>(Value))
        Ask(New->getInitializer());
      else if (isa<CallExpr>(Value) && !bResults && !Value->isGLValue() &&
               !Value->getType()->isPointerType())
        continue;
      else if (const auto *Call = dyn_cast<CXXMemberCallExpr>(Value))
        Ask(Call->getImplicitObjectArgument());
      else if (const auto *Call = dyn_cast<CallExpr>(Value)) {
        const FunctionDecl *Callee = Call->getDirectCallee();
        if (isa<CXXOperatorCallExpr>(Call) &&
            isa_and_nonnull<CXXMethodDecl>(Callee) && Call->getNumArgs() > 0) {
          Ask(Call->getArg(Call->getNumArgs() == 2 &&
                                   Callee->getOverloadedOperator() == OO_Equal
                               ? 1
                               : 0));
          continue;
        }
        for (unsigned i = Callee ? Call->getNumArgs() : 0; i-- > 0;)
          if (givesArgumentBack(Callee, i))
            Ask(Call->getArg(i));
      }
    }
    return nullptr;
  }

  /// Asked before by inStatic, with no static storage behind them.
  mutable llvm::DenseSet<const Expr *> NotStatic;

  /// Whether \p Of is, or points to, a variable with static or thread storage,
  /// a part of it or what it leads to, what a function called on it gives, or
  /// what one that is given nothing gives. Each expression is asked once: the
  /// values of a pointer that is stepped lead to each other.
  bool inStatic(const Expr *Of) const {
    llvm::SmallVector<const Expr *, 8> Open{Of};
    llvm::SmallVector<const Expr *, 8> Asked;
    // (One is found: of what was asked on the way nothing is known.)
    auto Found = [&] {
      for (const Expr *Each : Asked)
        NotStatic.erase(Each);
      return true;
    };
    while (!Open.empty()) {
      const Expr *Into = Open.pop_back_val();
      if (!Into)
        continue;
      Into = Into->IgnoreParenImpCasts();
      if (!NotStatic.insert(Into).second)
        continue;
      Asked.push_back(Into);
      if (const auto *Named = dyn_cast<MemberExpr>(Into)) {
        if (const auto *Variable = dyn_cast<VarDecl>(Named->getMemberDecl())) {
          if (!Variable->hasLocalStorage())
            return Found();
        } else if (isa<FieldDecl>(Named->getMemberDecl()))
          Open.push_back(Named->getBase());
      } else if (const auto *Name = dyn_cast<DeclRefExpr>(Into)) {
        const auto *Variable = dyn_cast<VarDecl>(Name->getDecl());
        if (!Variable || isa<ParmVarDecl>(Variable))
          continue;
        if (!Variable->hasLocalStorage())
          return Found();
        if (Variable->getType()->isReferenceType())
          Open.push_back(Variable->getInit());
        else if (Variable->getType()->isPointerType())
          heldValues(Variable, Into, Context, Open);
      } else if (const auto *Unary = dyn_cast<UnaryOperator>(Into))
        Open.push_back(Unary->getSubExpr());
      else if (const auto *Element = dyn_cast<ArraySubscriptExpr>(Into))
        Open.push_back(Element->getBase());
      else if (const auto *Cast = dyn_cast<ExplicitCastExpr>(Into))
        Open.push_back(Cast->getSubExpr());
      else if (const auto *Either = dyn_cast<AbstractConditionalOperator>(Into))
        Open.append({Either->getTrueExpr(), Either->getFalseExpr()});
      else if (const auto *Call = dyn_cast<CXXMemberCallExpr>(Into))
        Open.push_back(Call->getImplicitObjectArgument());
      else if (const auto *Call = dyn_cast<CallExpr>(Into)) {
        if (!Call->isGLValue() && !Call->getType()->isPointerType())
          continue;
        // (A part of what it is called on, or of what it is declared to give a
        // part of; not of what it is only given, a key.)
        const FunctionDecl *Callee = Call->getDirectCallee();
        if (isa<CXXOperatorCallExpr>(Call) &&
            isa_and_nonnull<CXXMethodDecl>(Callee)) {
          if (Call->getNumArgs() > 0)
            Open.push_back(Call->getArg(0));
          continue;
        }
        if (Call->getNumArgs() == 0)
          return Found();
        for (unsigned i = 0; Callee && i < Call->getNumArgs(); ++i)
          if (givesArgumentBack(Callee, i))
            Open.push_back(Call->getArg(i));
      }
    }
    return false;
  }

  bool VisitVarDecl(VarDecl *Variable) {
    if (!Variable->getInit())
      return true;
    if (Variable->hasLocalStorage())
      Given.push_back({Variable, Variable->getInit()});
    else
      Statics.push_back(Variable);
    return true;
  }
  void assigned(const Expr *Into, const Expr *Value) {
    const auto *Name = dyn_cast<DeclRefExpr>(Into->IgnoreParenImpCasts());
    if (const auto *Variable =
            Name ? dyn_cast<VarDecl>(Name->getDecl()) : nullptr;
        Variable && Variable->hasLocalStorage())
      Given.push_back({Variable, Value});
  }
  bool VisitBinaryOperator(BinaryOperator *E) {
    if (E->getOpcode() == BO_Assign) {
      Uses.push_back(E);
      assigned(E->getLHS(), E->getRHS());
    }
    return true;
  }
  bool VisitCallExpr(CallExpr *E) {
    Uses.push_back(E);
    const auto *Operator = dyn_cast<CXXOperatorCallExpr>(E);
    if (Operator && Operator->getOperator() == OO_Equal && E->getNumArgs() == 2)
      assigned(E->getArg(0), E->getArg(1));
    // (A closure is given what the call it is given to is made on or with.)
    llvm::SmallVector<const Expr *, 4> Operands(E->arguments());
    if (const auto *Member = dyn_cast<CXXMemberCallExpr>(E))
      Operands.push_back(Member->getImplicitObjectArgument());
    for (const Expr *Argument : E->arguments()) {
      const auto *Closure = dyn_cast<LambdaExpr>(withoutKeeping(Argument));
      if (!Closure)
        continue;
      llvm::SmallVector<const FunctionDecl *, 2> Operators{
          Closure->getCallOperator()};
      if (const FunctionTemplateDecl *Generic =
              Closure->getDependentCallOperator())
        for (const FunctionDecl *Each : snapshotOf(Generic->specializations()))
          Operators.push_back(Each);
      for (const FunctionDecl *Each : Operators)
        for (const ParmVarDecl *Parameter : Each->parameters())
          for (const Expr *Operand : Operands)
            if (Operand && Operand != Argument)
              Given.push_back({Parameter, Operand});
    }
    return true;
  }

  /// What \p Use stores of what the object keeps into static storage.
  void stores(const Expr *Use,
              llvm::SmallVectorImpl<std::pair<const FieldDecl *, const Expr *>>
                  &Out) const {
    auto Store = [&](const Expr *Value) {
      if (const FieldDecl *Field = behind(Value))
        Out.push_back({Field, Value});
    };
    if (const auto *Assign = dyn_cast<BinaryOperator>(Use)) {
      if (inStatic(Assign->getLHS()))
        Store(Assign->getRHS());
      return;
    }
    const auto *Call = cast<CallExpr>(Use);
    const FunctionDecl *Callee = Call->getDirectCallee();
    const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
    llvm::SmallVector<const Expr *, 4> Operands;
    bool bObject = false;
    if (const auto *Member = dyn_cast<CXXMemberCallExpr>(Call)) {
      Operands.push_back(Member->getImplicitObjectArgument());
      bObject = true;
    } else
      bObject = isa<CXXOperatorCallExpr>(Call) && Method &&
                Method->isImplicitObjectMemberFunction();
    Operands.append(Call->arg_begin(), Call->arg_end());
    const unsigned Offset = bObject ? 1 : 0;
    // By its form: an assignment, a recognised swap or exchange, a copy of
    // bytes. By its declaration: a parameter declared to keep what it is given,
    // of a function called on it. (What any other call does isn't told, R126,
    // but where it can put it.)
    if (bObject && Callee && Callee->getOverloadedOperator() == OO_Equal) {
      if (Operands.size() == 2 && inStatic(Operands[0]))
        Store(Operands[1]);
      return;
    }
    if (const auto [First, Second] = swappedArguments(Call); First && Second) {
      if (inStatic(First))
        Store(Second);
      else if (inStatic(Second))
        Store(First);
      return;
    }
    if (Callee && Operands.size() >= 2 && !bObject &&
        ((Callee->getIdentifier() && isExchangeFunction(Callee->getName())) ||
         Callee->getMemoryFunctionKind() == Builtin::BImemcpy ||
         Callee->getMemoryFunctionKind() == Builtin::BImemmove)) {
      if (inStatic(Operands[0]))
        Store(Operands[1]);
      return;
    }
    // Given on beside an object in static storage that is given changeably, and
    // can hold it: it can go into that (R215 (b)).
    auto Takes = [&](unsigned i) {
      if (!Operands[i])
        return false;
      if (i >= Offset) {
        if (!Callee || i - Offset >= Callee->getNumParams() ||
            notGivenBackParameter(Callee, i - Offset))
          return false;
        const QualType Type = Callee->getParamDecl(i - Offset)->getType();
        if ((!Type->isLValueReferenceType() && !Type->isPointerType()) ||
            Type->getPointeeType().isConstQualified())
          return false;
      } else if (!Method || Method->isConst())
        return false;
      QualType Object = Operands[i]->getType().getNonReferenceType();
      if (Object->isPointerType())
        Object = Object->getPointeeType();
      return (Object->isVoidType() || canHoldKept(Object, Context)) &&
             inStatic(Operands[i]);
    };
    unsigned Into = 0;
    while (Into < Operands.size() && !Takes(Into))
      ++Into;
    const bool bTakes = Into < Operands.size();
    if (!bTakes && !(bObject && Callee && inStatic(Operands[0])))
      return;
    for (unsigned i = Offset; i < Operands.size(); ++i) {
      const bool bTold = Callee && i - Offset < Callee->getNumParams();
      if (bTold && bObject && keepsValueOf(Callee, i - Offset)
              ? inStatic(Operands[0])
              : bTakes && i != Into &&
                    !(bTold && (notGivenBackParameter(Callee, i - Offset) ||
                                runsInPlaceParameter(Callee, i - Offset))) &&
                    behind(Operands[i], /*bResults=*/false))
        Store(Operands[i]);
    }
  }
};

} // namespace

void keptMemberStores(
    const CXXMethodDecl *Method, ASTContext &Context,
    llvm::SmallVectorImpl<std::pair<const FieldDecl *, const Expr *>> &Out) {
  if (!Method->doesThisDeclarationHaveABody() || Method->isDependentContext() ||
      Method->getParent()->isLambda() || unverifiedFunction(Method))
    return;
  const CKeptBy &Kept = keptBy(Method->getParent(), Context);
  if (Kept.Bound.empty() && Kept.Lost.empty())
    return;
  TraversalKindScope AsIs(Context, TK_AsIs);
  CKeeperBody Body(Context, Method->getParent(), Kept);
  Body.TraverseStmt(Method->getBody());
  if (Body.Uses.empty() && Body.Statics.empty())
    return;
  for (bool bMore = true; bMore;) {
    bMore = false;
    for (const auto &[Variable, Value] : Body.Given)
      if (!Body.Derived.contains(Variable) && Body.carries(Variable->getType()))
        if (const FieldDecl *Field = Body.behind(Value)) {
          Body.Derived[Variable] = Field;
          bMore = true;
        }
    for (const auto &[Variable, Value] : Body.Given)
      if (Body.Derived.contains(Variable) && !Body.Direct.contains(Variable))
        if (const FieldDecl *Field = Body.behind(Value, /*bResults=*/false)) {
          Body.Direct[Variable] = Field;
          bMore = true;
        }
  }
  for (const Expr *Use : Body.Uses)
    Body.stores(Use, Out);
  for (const VarDecl *Variable : Body.Statics)
    if (const FieldDecl *Field = Body.behind(Variable->getInit()))
      Out.push_back({Field, Variable->getInit()});
}

/// The variable that \p Place, or what the pointer \p Place points to, is a part
/// of, by members, elements, what functions give by their declaration and local
/// references; with \p bUndeclared also what a member function gives that
/// declares nothing: of its object, as C-N2 takes it. Or null.
static const VarDecl *variableBehind(const Expr *Place, bool bUndeclared) {
  for (int Depth = 0; Place && Depth < 32; ++Depth) {
    Place = Place->IgnoreParenImpCasts();
    if (const auto *Unary = dyn_cast<UnaryOperator>(Place);
        Unary && (Unary->getOpcode() == UO_AddrOf ||
                  Unary->getOpcode() == UO_Deref))
      Place = Unary->getSubExpr();
    else if (const auto *Member = dyn_cast<MemberExpr>(Place);
             Member && !Member->isArrow())
      Place = Member->getBase();
    else if (const auto *Element = dyn_cast<ArraySubscriptExpr>(Place))
      Place = Element->getBase();
    else if (const auto *Call = dyn_cast<CallExpr>(Place)) {
      if (!returnsPartOfObject(Call->getDirectCallee()) &&
          !(bUndeclared &&
            isa_and_nonnull<CXXMethodDecl>(Call->getDirectCallee())))
        return nullptr;
      if (const auto *Named = dyn_cast<CXXMemberCallExpr>(Call))
        Place = Named->getImplicitObjectArgument();
      else if (isa<CXXOperatorCallExpr>(Call) && Call->getNumArgs() > 0)
        Place = Call->getArg(0);
      else
        return nullptr;
    } else {
      const auto *Name = dyn_cast<DeclRefExpr>(Place);
      const auto *Variable = Name ? dyn_cast<VarDecl>(Name->getDecl()) : nullptr;
      if (!Variable || isa<ParmVarDecl>(Variable) ||
          !Variable->getType()->isReferenceType())
        return Variable;
      Place = Variable->getInit();
    }
  }
  return nullptr;
}

const ParmVarDecl *parameterBehind(const Expr *Place) {
  const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(
      variableBehind(Place, /*bUndeclared=*/false));
  return Parameter && Parameter->getType()->isReferenceType() ? Parameter
                                                              : nullptr;
}

const VarDecl *localObjectOf(const Expr *Object, ASTContext &Context) {
  return objectNamedBy(Object, Context);
}

bool holderEndsBefore(const VarDecl *Holder, const ValueDecl *Name,
                      ASTContext &Context) {
  if (!Holder || !Name || Holder == Name)
    return false;
  // An init capture lives in its closure, as long as the body runs.
  if (const auto *Capture = dyn_cast<VarDecl>(Name);
      Capture && Capture->isInitCapture() && !Holder->isInitCapture() &&
      !isa<ParmVarDecl>(Holder)) {
    // (Of a generic lambda the specialization the holder is in is another
    // operator of the same closure.)
    const auto *Of = dyn_cast<CXXMethodDecl>(Capture->getDeclContext());
    for (const DeclContext *Within = Holder->getDeclContext(); Of && Within;
         Within = Within->getParent())
      if (const auto *Operator = dyn_cast<CXXMethodDecl>(Within);
          Operator && Operator->getParent() == Of->getParent())
        return true;
    return false;
  }
  const SourceManager &SM = Context.getSourceManager();
  if (!SM.isBeforeInTranslationUnit(Name->getLocation(), Holder->getLocation()))
    return false;
  TraversalKindScope AsIs(Context, TK_AsIs);
  // The scope a variable is declared in: the compound statement of its
  // declaration statement (null: not found).
  auto ScopeOf = [&](const Decl *Variable) -> const Stmt * {
    // (An init capture and a parameter: before the whole body.)
    if (const auto *Own = dyn_cast<VarDecl>(Variable);
        Own && (Own->isInitCapture() || isa<ParmVarDecl>(Own))) {
      return cast<Decl>(Own->getDeclContext())->getBody();
    }
    auto Parents = parentsOf(Context, *Variable);
    if (Parents.size() != 1)
      return nullptr;
    const auto *Declaration = Parents[0].get<DeclStmt>();
    if (!Declaration)
      return nullptr;
    Parents = parentsOf(Context, *Declaration);
    return Parents.size() == 1 ? Parents[0].get<Stmt>() : nullptr;
  };
  const Stmt *NameScope = ScopeOf(Name);
  const Stmt *At = ScopeOf(Holder);
  // A local of a closure ends with the call of it: in the scope the closure is
  // written in.
  const DeclContext *Within = Holder->getDeclContext();
  for (int Depth = 0; At && Within != Name->getDeclContext(); ++Depth) {
    const auto *Operator = dyn_cast<CXXMethodDecl>(Within);
    if (Depth == 64 || !Operator || !Operator->getParent()->isLambda())
      return false;
    const LambdaExpr *Closure = lambdaOfClosure(Operator->getParent(), Context);
    if (!Closure || !SM.isBeforeInTranslationUnit(Name->getLocation(),
                                                  Closure->getBeginLoc()))
      return false;
    At = Closure;
    Within = Operator->getParent()->getDeclContext();
  }
  if (!NameScope || !At)
    return false;
  // (Through a declaration too, whose initializer the closure is written in.)
  DynTypedNode Node = DynTypedNode::create(*At);
  for (int Depth = 0; Depth < 256; ++Depth) {
    if (Node.get<Stmt>() == NameScope)
      return true;
    if (Node.get<FunctionDecl>() || Node.get<ObjCMethodDecl>())
      return false;
    const auto Parents = parentsOf(Context, Node);
    // (The operand of a `co_await`, which the calls that await it are given too.)
    const auto *Within =
        Parents.size() == 1
            ? Parents.begin()
            : llvm::find_if(Parents, [](const DynTypedNode &Each) {
                return Each.get<CoawaitExpr>() != nullptr;
              });
    if (Within == Parents.end())
      return false;
    Node = *Within;
  }
  return false;
}

/// Whether a copy of an object of \p Type shares nothing changeable with it, so
/// that what is put into either afterwards isn't in the other: the closed list.
/// A number, an enumerator, null, a pointer to a member; a pointer to
/// characters or to a function; an array or a class of such; a type listed
/// (OwnerTypes) to own characters that are copied when they are written to, or
/// to own elements that are such by its template arguments; a class whose copy
/// is declared to keep only a copy (DMibKeepsCopyOfArgument), which copies what
/// its own pointers point to: by its other members and its template arguments.
/// A shared or weak owner, a class whose copy is declared
/// DMibSharesStateWithArgument, any other pointer or reference, a class only
/// named, anything else shares.
static bool sharesNothing(QualType Type, const ASTContext &Context) {
  llvm::SmallPtrSet<const CXXRecordDecl *, 8> Asked;
  llvm::SmallVector<QualType, 8> Open{Type};
  // (What a template is made with: the type of its elements.)
  auto Arguments = [&](const CXXRecordDecl *Class) {
    const auto *Instance = dyn_cast<ClassTemplateSpecializationDecl>(Class);
    if (!Instance)
      return false;
    llvm::SmallVector<TemplateArgument, 8> Given(
        Instance->getTemplateArgs().asArray());
    while (!Given.empty()) {
      const TemplateArgument Each = Given.pop_back_val();
      if (Each.getKind() == TemplateArgument::Pack)
        Given.append(Each.pack_begin(), Each.pack_end());
      else if (Each.getKind() == TemplateArgument::Type)
        Open.push_back(Each.getAsType());
    }
    return true;
  };
  while (!Open.empty()) {
    const QualType Of =
        QualType(Open.pop_back_val()->getBaseElementTypeUnsafe(), 0)
            .getCanonicalType();
    if (Of->isArithmeticType() || Of->isEnumeralType() || Of->isNullPtrType() ||
        Of->isMemberPointerType() || Of->isVoidType())
      continue;
    if (Of->isPointerType()) {
      const QualType Pointee = Of->getPointeeType();
      if (Pointee->isAnyCharacterType() || Pointee->isFunctionType())
        continue;
      return false;
    }
    const CXXRecordDecl *Class = Of->getAsCXXRecordDecl();
    if (!Class)
      return false;
    if (!Asked.insert(Class->getCanonicalDecl()).second)
      continue;
    switch (ownerKindOf(Of, Context)) {
    case EOwnerKind::Shared:
    case EOwnerKind::Weak:
      return false;
    case EOwnerKind::SharedBuffer:
      continue;
    case EOwnerKind::Unique:
    case EOwnerKind::Buffer:
      if (!Arguments(Class))
        return false;
      continue;
    case EOwnerKind::None:
      break;
    }
    if (!Class->hasDefinition())
      return false;
    Class = Class->getDefinition();
    bool bDeclared = false;
    for (const CXXMethodDecl *Each : Class->methods()) {
      const auto *Constructor = dyn_cast<CXXConstructorDecl>(Each);
      if (!Each->isCopyAssignmentOperator() &&
          !(Constructor && Constructor->isCopyConstructor()))
        continue;
      if (sharesStateWithArgument(Each, 0))
        return false;
      bDeclared |= Each->isUserProvided() && keepsCopyOfArgument(Each, 0);
    }
    if (bDeclared)
      Arguments(Class);
    for (const CXXBaseSpecifier &Base : Class->bases())
      Open.push_back(Base.getType());
    for (const FieldDecl *Field : Class->fields())
      if (!bDeclared || !Field->getType()->isPointerType())
        Open.push_back(Field->getType());
  }
  return true;
}

/// Whether \p Copy, a copy or move the compiler makes, copies each base and
/// member, at any depth, by one the compiler makes too or that is \p Declared.
static bool
memberwise(const CXXMethodDecl *Copy,
           llvm::function_ref<bool(const CXXMethodDecl *)> Declared) {
  const bool bConstructs = isa<CXXConstructorDecl>(Copy);
  llvm::SmallPtrSet<const CXXRecordDecl *, 8> Asked;
  llvm::SmallVector<QualType, 8> Open;
  auto Parts = [&](const CXXRecordDecl *Class) {
    for (const CXXBaseSpecifier &Base : Class->bases())
      Open.push_back(Base.getType());
    for (const FieldDecl *Field : Class->fields())
      Open.push_back(QualType(Field->getType()->getBaseElementTypeUnsafe(), 0));
  };
  Parts(Copy->getParent());
  while (!Open.empty()) {
    const CXXRecordDecl *Class = Open.pop_back_val()->getAsCXXRecordDecl();
    if (!Class || !Asked.insert(Class->getCanonicalDecl()).second)
      continue;
    if (!Class->hasDefinition())
      return false;
    Class = Class->getDefinition();
    if (llvm::any_of(Class->methods(), [&](const CXXMethodDecl *Each) {
          const auto *Constructor = dyn_cast<CXXConstructorDecl>(Each);
          return Each->isUserProvided() && !Declared(Each) &&
                 (bConstructs
                      ? Constructor && Constructor->isCopyOrMoveConstructor()
                      : Each->isCopyAssignmentOperator() ||
                            Each->isMoveAssignmentOperator());
        }))
      return false;
    Parts(Class);
  }
  return true;
}

bool runsNoBodyHere(const Stmt *Made, const FunctionDecl *Callee,
                    bool bDispatches) {
  // (A specialization runs its pattern's body, also one that isn't instantiated
  // here: an `extern template`, a member of a class template specialization.)
  // A body the compiler makes isn't one that is written: what it calls counts,
  // of an inheriting constructor the one that is inherited.
  auto BodyHere = [](const FunctionDecl *Function) {
    llvm::SmallPtrSet<const FunctionDecl *, 8> Asked;
    llvm::SmallVector<const FunctionDecl *, 8> Open{Function};
    while (!Open.empty()) {
      const FunctionDecl *Each = Open.pop_back_val();
      if (!Each || !Asked.insert(Each->getCanonicalDecl()).second)
        continue;
      const auto *Constructor = dyn_cast<CXXConstructorDecl>(Each);
      if (Constructor && Constructor->isInheritingConstructor()) {
        Open.push_back(Constructor->getInheritedConstructor().getConstructor());
        continue;
      }
      const auto *Method = dyn_cast<CXXMethodDecl>(Each);
      if (Method && !Method->isUserProvided() &&
          (Method->isDefaulted() || Method->isImplicit())) {
        const FunctionDecl *Made = nullptr;
        if (!Method->hasBody(Made))
          continue;
        llvm::SmallVector<const Stmt *, 16> Parts{Made->getBody()};
        if (const auto *Makes = dyn_cast<CXXConstructorDecl>(Made))
          for (const CXXCtorInitializer *Init : Makes->inits())
            Parts.push_back(Init->getInit());
        while (!Parts.empty()) {
          const Stmt *Part = Parts.pop_back_val();
          if (!Part)
            continue;
          if (const auto *Construct = dyn_cast<CXXConstructExpr>(Part))
            Open.push_back(Construct->getConstructor());
          else if (const auto *Call = dyn_cast<CallExpr>(Part))
            Open.push_back(Call->getDirectCallee());
          for (const Stmt *Child : childrenOnce(Part))
            Parts.push_back(Child);
        }
        continue;
      }
      if (Each->hasBody())
        return true;
      if (const FunctionDecl *Pattern = Each->getTemplateInstantiationPattern();
          Pattern && Pattern->hasBody())
        return true;
    }
    return false;
  };
  if (!Callee || BodyHere(Callee))
    return false;
  // (A known copier copies, whether its body is here or not.)
  switch (Callee->getMemoryFunctionKind()) {
  case Builtin::BImemcpy:
  case Builtin::BImempcpy:
  case Builtin::BImemmove:
  case Builtin::BIstrncpy:
  case Builtin::BIstrlcpy:
    return false;
  default:
    break;
  }
  if (Callee->getIdentifier() && isCopyFunction(Callee->getName()))
    return false;
  if (!bDispatches)
    return true;
  // (dispatchedMethods: the overrides in the translation unit of the classes
  // the object can be, from the AST's index of overrides. False when the call
  // isn't one it can tell.)
  const CMemberCall Member = CMemberCall::of(Made, /*Operators=*/true);
  return Member && Member.getMethodDecl() &&
         Member.getMethodDecl()->getCanonicalDecl() ==
             Callee->getCanonicalDecl() &&
         llvm::none_of(dispatchedMethods(Member), BodyHere);
}

bool copiedByDeclaration(const CXXMethodDecl *Copy) {
  const ASTContext &Shared = Copy->getASTContext();
  return sharesNothing(Shared.getCanonicalTagType(Copy->getParent()),
                       Shared) &&
         declaredCopy(Copy);
}

/// Whether \p Copy, a constructor or an assignment that copies or moves, does
/// nothing else with what it is given by its declaration: a written one that is
/// declared to keep a copy, or the compiler's, asked member by member.
static bool declaredCopy(const CXXMethodDecl *Copy) {
  if (Copy->isUserProvided())
    return keepsCopyOfArgument(Copy, 0);
  return memberwise(Copy, [](const CXXMethodDecl *Each) {
    return keepsCopyOfArgument(Each, 0);
  });
}

static bool replacedByDeclaration(const CXXMethodDecl *Assign) {
  return Assign->isUserProvided()
             ? replacesHeldValueDeclared(Assign)
             : memberwise(Assign, [](const CXXMethodDecl *Each) {
                 return replacesHeldValueDeclared(Each);
               });
}

bool usedBeforeGiven(const Expr *Use, ASTContext &Context) {
  const auto *Named =
      Use ? dyn_cast<DeclRefExpr>(withoutKeeping(Use)) : nullptr;
  const auto *Object = Named ? dyn_cast<VarDecl>(Named->getDecl()) : nullptr;
  if (!Object || !Object->hasLocalStorage() || isa<ParmVarDecl>(Object) ||
      !Object->getType()->isRecordType())
    return false;
  if (const Expr *Init = Object->getInit()) {
    const auto *Made = dyn_cast<CXXConstructExpr>(Init->IgnoreImplicit());
    if (!Made || Made->getNumArgs() != 0)
      return false;
  }
  const auto pNames = namesAround(Object, Context);
  if (!pNames)
    return false;
  const auto It = pNames->find(Object);
  return It != pNames->end() &&
         llvm::all_of(It->second, [&](const DeclRefExpr *Name) {
           return Name == Named || !givenReaches(Name, Use, Object, Context);
         });
}

bool eachName(const VarDecl *Local, ASTContext &Context,
              llvm::function_ref<bool(const DeclRefExpr *)> Ask) {
  const std::shared_ptr<CNames> pNames = namesAround(Local, Context);
  if (!pNames)
    return false;
  const auto Found = pNames->find(Local);
  return Found == pNames->end() || llvm::all_of(Found->second, Ask);
}

namespace {
/// Of each block and each local that was asked for: every one that is met on
/// the way is answered with the first.
struct CBlocksHeld {
  llvm::DenseMap<const void *, std::unique_ptr<CBlockHeld>> Of;
};

/// Of blockHeld: the blocks and the locals that a block is given on to, each
/// once, with what each leads to. One stays when nothing that it leads to
/// leaves, so that those that lead to each other stay together or not at all.
struct CBlockWalk {
  ASTContext &Context;
  struct CNode {
    const BlockExpr *Block = nullptr;
    const VarDecl *Local = nullptr;
    CBlockHeld Held;
    /// Those that lead to it.
    llvm::SmallVector<unsigned, 2> From;
  };
  std::deque<CNode> Nodes;
  llvm::DenseMap<const void *, unsigned> Index;
  llvm::SmallVector<unsigned, 8> Work;
  /// The closures whose calls are asked, by what they return.
  llvm::SmallPtrSet<const LambdaExpr *, 4> Returning;

  explicit CBlockWalk(ASTContext &Context) : Context(Context) {}

  /// \p Of, a block or a local; one that was answered before as it was.
  template <typename t_CNamed> unsigned node(const t_CNamed *Of) {
    const auto [It, bNew] = Index.try_emplace(Of, Nodes.size());
    if (!bNew)
      return It->second;
    CNode &Made = Nodes.emplace_back();
    if constexpr (std::is_same_v<t_CNamed, BlockExpr>)
      Made.Block = Of;
    else
      Made.Local = Of;
    const auto &Known = bodyCache<CBlocksHeld>(Context).Of;
    if (const auto Found = Known.find(Of); Found != Known.end())
      Made.Held = *Found->second;
    else {
      Made.Held.bStays = true;
      Work.push_back(It->second);
    }
    return It->second;
  }
  bool leadsTo(unsigned iNode, unsigned iTo) {
    Nodes[iTo].From.push_back(iNode);
    return true;
  }

  /// Whether a parameter only runs the block that it is given.
  bool runs(unsigned iNode, const ParmVarDecl *Parameter) {
    const bool bRuns =
        runsInPlaceParameter(Parameter) ||
        (Parameter->hasAttr<NoEscapeAttr>() &&
         Context.getSourceManager().isInSystemHeader(Parameter->getLocation()));
    Nodes[iNode].Held.bRuns |= bRuns;
    return bRuns;
  }

  /// Whether \p Name of \p Local is in closures that stay themselves; to the
  /// blocks that it is in it leads.
  bool within(unsigned iNode, const DeclRefExpr *Name, const VarDecl *Local) {
    const auto *Body = dyn_cast<Decl>(Local->getDeclContext());
    DynTypedNode Node = DynTypedNode::create(*Name);
    for (int Depth = 0; Depth < 4096; ++Depth) {
      const auto Parents = parentsOf(Context, Node);
      if (Parents.empty())
        return false;
      Node = Parents[0];
      const auto *Around = Node.get<Decl>();
      if (Around == Body)
        return true;
      // (Of a closure's body its operator is a parent, its expression can be.)
      const auto *Lambda = Node.get<LambdaExpr>();
      if (const auto *Operator = dyn_cast_or_null<CXXMethodDecl>(Around);
          Operator && Operator->getParent()->isLambda())
        Lambda = lambdaOfClosure(Operator->getParent(), Context);
      if (Lambda) {
        if (const auto *Operator = dyn_cast_or_null<CXXMethodDecl>(Body);
            Operator && Operator->getParent() == Lambda->getLambdaClass())
          return true;
        if (!calledOnlyInPlace(Lambda, Context) &&
            !awaitedWhereCalled(Lambda, Context))
          return false;
        Node = DynTypedNode::create(*Lambda);
        continue;
      }
      if (isa_and_nonnull<FunctionDecl, ObjCMethodDecl>(Around))
        return false;
      if (const auto *Block = Node.get<BlockExpr>())
        leadsTo(iNode, node(Block));
    }
    return false;
  }

  void local(unsigned iNode) {
    const VarDecl *Local = Nodes[iNode].Local;
    Nodes[iNode].Held.Holders.push_back(Local);
    bool bStays = Local->hasLocalStorage() && !isa<ParmVarDecl>(Local) &&
                  !Local->isInitCapture() &&
                  Local->getType()->isBlockPointerType();
    // (Of all its names, not only up to one that leaves: the others are
    // answered by them too.)
    if (bStays && !eachName(Local, Context, [&](const DeclRefExpr *Name) {
          bStays &= within(iNode, Name, Local) && given(iNode, Name);
          return true;
        }))
      bStays = false;
    Nodes[iNode].Held.bStays = bStays;
  }

  /// The statement expression whose value the statement \p Of is, its last one
  /// through labels and attributes; null when it is none's.
  const StmtExpr *valueOf(const Stmt *Of) const {
    while (true) {
      const auto Parents = parentsOf(Context, *Of);
      const auto *Around =
          Parents.size() == 1 ? Parents[0].get<Stmt>() : nullptr;
      if (isa_and_nonnull<LabelStmt, AttributedStmt>(Around)) {
        Of = Around;
        continue;
      }
      const auto *Body = dyn_cast_or_null<CompoundStmt>(Around);
      if (!Body || Body->body_empty() || Body->body_back() != Of)
        return nullptr;
      const auto Above = parentsOf(Context, *Body);
      return Above.size() == 1 ? Above[0].get<StmtExpr>() : nullptr;
    }
  }

  /// Whether the block of \p iNode, which \p Given returns, is returned by a
  /// closure in place whose every call gives it on to nothing that keeps it. It
  /// is called after the run of that closure: only one that captures nothing of
  /// the closure's own.
  bool returned(unsigned iNode, const Expr *Given) {
    const BlockExpr *Block = Nodes[iNode].Block;
    DynTypedNode Node = DynTypedNode::create(*Given);
    const LambdaExpr *Closure = nullptr;
    while (!Closure) {
      const auto Parents = parentsOf(Context, Node);
      if (Parents.empty())
        return false;
      Node = Parents[0];
      const auto *Around = Node.get<Decl>();
      Closure = Node.get<LambdaExpr>();
      if (const auto *Operator = dyn_cast_or_null<CXXMethodDecl>(Around);
          Operator && Operator->getParent()->isLambda())
        Closure = lambdaOfClosure(Operator->getParent(), Context);
      if (!Closure &&
          isa_and_nonnull<FunctionDecl, ObjCMethodDecl, BlockDecl>(Around))
        return false;
    }
    const CXXRecordDecl *Class = Closure->getLambdaClass();
    if (!Block || !calledOnlyInPlace(Closure, Context) ||
        llvm::any_of(Block->getBlockDecl()->captures(),
                     [&](const BlockDecl::Capture &Each) {
                       return Class->Encloses(
                           Each.getVariable()->getDeclContext());
                     }) ||
        !Returning.insert(Closure).second)
      return false;
    const llvm::ArrayRef<CClosureCall> Calls = closureCalls(Class, Context);
    const bool bStays =
        !Calls.empty() && llvm::all_of(Calls, [&](const CClosureCall &Each) {
          return Each.Site && !Each.bLater && Each.iGiven < 0 &&
                 !Each.bErased && given(iNode, Each.Site);
        });
    Returning.erase(Closure);
    return bStays;
  }

  /// Whether \p Given, the block or a name of what holds it, is given to
  /// nothing that keeps it but a local, which is asked in turn.
  bool given(unsigned iNode, const Expr *Given) {
    for (int Depth = 0; Depth < 64; ++Depth) {
      const auto Parents = parentsOf(Context, *Given);
      if (Parents.size() != 1)
        return false;
      if (const auto *Local = Parents[0].get<VarDecl>())
        return leadsTo(iNode, node(Local));
      const auto *Above = Parents[0].get<Expr>();
      if (!Above) {
        if (const StmtExpr *Value = valueOf(Given)) {
          Given = Value;
          continue;
        }
        if (Parents[0].get<ReturnStmt>())
          return returned(iNode, Given);
        // (A statement of its own.)
        return isa_and_nonnull<CompoundStmt, IfStmt, ForStmt, WhileStmt, DoStmt,
                               CXXForRangeStmt, LabelStmt, CaseStmt,
                               DefaultStmt, AttributedStmt>(
            Parents[0].get<Stmt>());
      }
      if (isa<ImplicitCastExpr, ParenExpr, ExprWithCleanups,
              MaterializeTemporaryExpr, CXXBindTemporaryExpr>(Above) ||
          (isa<ExplicitCastExpr>(Above) &&
           Above->getType()->isBlockPointerType())) {
        // (Tested.)
        if (Above->getType()->isArithmeticType())
          return true;
        Given = Above;
        continue;
      }
      // (Discarded.)
      if (isa<CastExpr>(Above) && Above->getType()->isVoidType())
        return true;
      if (const auto *Either = dyn_cast<ConditionalOperator>(Above)) {
        if (Either->getCond() == Given)
          return true;
        Given = Above;
        continue;
      }
      if (const auto *Operator = dyn_cast<BinaryOperator>(Above)) {
        if (Operator->isComparisonOp())
          return true;
        if (Operator->getOpcode() == BO_Comma) {
          if (Operator->getLHS() == Given)
            return true;
        } else if (Operator->getOpcode() != BO_Assign)
          return false;
        else if (Operator->getRHS() == Given) {
          const auto *Into =
              dyn_cast<DeclRefExpr>(Operator->getLHS()->IgnoreParens());
          const auto *Local =
              Into ? dyn_cast<VarDecl>(Into->getDecl()) : nullptr;
          if (!Local)
            return false;
          leadsTo(iNode, node(Local));
        }
        // (What it held is replaced; the result names it.)
        Given = Above;
        continue;
      }
      if (const auto *Call = dyn_cast<CallExpr>(Above)) {
        if (Call->getCallee() == Given) {
          Nodes[iNode].Held.bRuns = true;
          return true;
        }
        const FunctionDecl *Callee = Call->getDirectCallee();
        const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
        const unsigned Offset = isa<CXXOperatorCallExpr>(Call) && Method &&
                                        Method->isImplicitObjectMemberFunction()
                                    ? 1
                                    : 0;
        for (unsigned k = Offset; Callee && k < Call->getNumArgs(); ++k)
          if (Call->getArg(k) == Given)
            return k - Offset < Callee->getNumParams() &&
                   runs(iNode, Callee->getParamDecl(k - Offset));
        return false;
      }
      if (const auto *Construct = dyn_cast<CXXConstructExpr>(Above)) {
        for (unsigned k = 0; k < Construct->getNumArgs(); ++k)
          if (Construct->getArg(k) == Given)
            return k < Construct->getConstructor()->getNumParams() &&
                   runs(iNode, Construct->getConstructor()->getParamDecl(k));
        return false;
      }
      if (const auto *Message = dyn_cast<ObjCMessageExpr>(Above)) {
        const ObjCMethodDecl *Method = Message->getMethodDecl();
        for (unsigned k = 0; Method && k < Message->getNumArgs(); ++k)
          if (Message->getArg(k) == Given)
            return k < Method->param_size() &&
                   runs(iNode, Method->parameters()[k]);
        return false;
      }
      // (Captured: the closure that it is captured by was asked, within.)
      return isa<LambdaExpr>(Above);
    }
    return false;
  }

  /// Adds \p Local to \p Holders, of which only those are kept that no other
  /// one outlives. Whether that changed them.
  bool hold(llvm::SmallVectorImpl<const VarDecl *> &Holders,
            const VarDecl *Local) {
    if (llvm::any_of(Holders, [&](const VarDecl *Each) {
          return Each == Local || holderEndsBefore(Local, Each, Context);
        }))
      return false;
    llvm::erase_if(Holders, [&](const VarDecl *Each) {
      return holderEndsBefore(Each, Local, Context);
    });
    Holders.push_back(Local);
    return true;
  }

  void walk() {
    while (!Work.empty()) {
      const unsigned iNode = Work.pop_back_val();
      if (Nodes[iNode].Local)
        local(iNode);
      else if (!given(iNode, Nodes[iNode].Block))
        Nodes[iNode].Held.bStays = false;
    }
    // What each is told of what it leads to.
    for (unsigned iNode = 0; iNode < Nodes.size(); ++iNode)
      Work.push_back(iNode);
    while (!Work.empty()) {
      const CNode &To = Nodes[Work.pop_back_val()];
      for (const unsigned iFrom : To.From) {
        CBlockHeld &From = Nodes[iFrom].Held;
        bool bChanged =
            (From.bStays && !To.Held.bStays) || (!From.bRuns && To.Held.bRuns);
        From.bStays &= To.Held.bStays;
        From.bRuns |= To.Held.bRuns;
        if (&From != &To.Held)
          for (const VarDecl *Local : To.Held.Holders)
            bChanged |= hold(From.Holders, Local);
        if (bChanged)
          Work.push_back(iFrom);
      }
    }
    auto &Known = bodyCache<CBlocksHeld>(Context).Of;
    for (CNode &Each : Nodes) {
      auto &pKnown = Known[Each.Block ? static_cast<const void *>(Each.Block)
                                      : static_cast<const void *>(Each.Local)];
      if (pKnown)
        continue;
      declaredFirst(Each.Held.Holders, Context);
      pKnown = std::make_unique<CBlockHeld>(std::move(Each.Held));
    }
  }
};
} // namespace

const CBlockHeld &blockHeld(const BlockExpr *Block, ASTContext &Context) {
  const auto &Known = bodyCache<CBlocksHeld>(Context).Of;
  if (const auto Found = Known.find(Block); Found != Known.end())
    return *Found->second;
  TraversalKindScope AsIs(Context, TK_AsIs);
  CBlockWalk Walk(Context);
  Walk.node(Block);
  Walk.walk();
  return *bodyCache<CBlocksHeld>(Context).Of.find(Block)->second;
}

const BlockExpr *writtenBlock(const BlockDecl *Block, ASTContext &Context) {
  if (!Block)
    return nullptr;
  TraversalKindScope AsIs(Context, TK_AsIs);
  for (const DynTypedNode &Each : parentsOf(Context, *Block))
    if (const auto *Written = Each.get<BlockExpr>())
      return Written;
  return nullptr;
}

bool blockStays(const BlockDecl *Block, ASTContext &Context) {
  const BlockExpr *Written = writtenBlock(Block, Context);
  return Written && blockHeld(Written, Context).bStays;
}

namespace {
/// Of endsBeforeReferents.
struct CEndsFirst {
  const VarDecl *Local;
  ASTContext &Context;
  llvm::SmallPtrSet<const VarDecl *, 8> Asked;

  /// Against the end of \p Named itself. (What isn't local never ends, and the
  /// function's own parameters end after all its locals.)
  bool against(const VarDecl *Named) const {
    if (!Named->hasLocalStorage())
      return true;
    if (isa<ParmVarDecl>(Named) &&
        !isLambdaFunction(dyn_cast<FunctionDecl>(Named->getDeclContext())))
      return true;
    return endsBeforeOfResult(Local, Named, Context);
  }

  /// Whether nothing but its initializer gives \p Named what it holds: every
  /// name of it is read, called or given as const, moved from, or captured by
  /// reference.
  bool unchanged(const VarDecl *Named) const {
    auto &Known = bodyCache<CLocalHolders>(Context).Unchanged;
    if (const auto It = Known.find(Named); It != Known.end())
      return It->second;
    const bool bUnchanged = unchangedByNames(Named);
    bodyCache<CLocalHolders>(Context).Unchanged[Named] = bUnchanged;
    return bUnchanged;
  }
  bool unchangedByNames(const VarDecl *Named) const {
    if (Named->getType().isConstQualified())
      return true;
    // (What a closure captured is changed by its own body only.)
    if (const CXXRecordDecl *Class = Named->getType()->getAsCXXRecordDecl();
        Class && Class->isLambda() && Class->getLambdaCallOperator() &&
        Class->getLambdaCallOperator()->isConst())
      return true;
    const auto pNames = namesAround(Named, Context);
    if (!pNames)
      return false;
    const auto It = pNames->find(Named);
    if (It == pNames->end())
      return true;
    TraversalKindScope AsIs(Context, TK_AsIs);
    return llvm::all_of(It->second, [&](const DeclRefExpr *Name) {
      const Expr *At = Name;
      for (int Depth = 0; Depth < 16; ++Depth) {
        // (Also of a copy that a closure captured, in its body.)
        if (At->getType().isConstQualified())
          return true;
        const auto Parents = parentsOf(Context, *At);
        if (Parents.size() != 1)
          return false;
        const auto *Above = Parents[0].get<Expr>();
        if (!Above)
          return false;
        if (const auto *Cast = dyn_cast<ImplicitCastExpr>(Above)) {
          if (Cast->getCastKind() == CK_LValueToRValue ||
              Cast->getType().isConstQualified())
            return true;
        } else if (const auto *Lambda = dyn_cast<LambdaExpr>(Above)) {
          return llvm::none_of(Lambda->captures(),
                               [&](const LambdaCapture &Each) {
                                 return Each.capturesVariable() &&
                                        Each.getCapturedVar() == Named &&
                                        Each.getCaptureKind() != LCK_ByRef &&
                                        Lambda->isMutable();
                               });
        } else if (const auto *Call = dyn_cast<CallExpr>(Above))
          return isRecognisedMoveOrForward(Call);
        // (Another of its class made of it alone, a copy, also where a
        // constructor template that takes anything is the better match.)
        else if (const auto *Made = dyn_cast<CXXConstructExpr>(Above))
          return Made->getNumArgs() == 1 &&
                 Context.hasSameUnqualifiedType(Made->getType(), At->getType());
        else if (const auto *Member = dyn_cast<MemberExpr>(Above);
                 !(Member && !Member->isArrow() &&
                   isa<FieldDecl>(Member->getMemberDecl())) &&
                 !isa<ParenExpr>(Above))
          return false;
        At = Above;
      }
      return false;
    });
  }

  /// What the closure \p Lambda refers to.
  bool closure(const LambdaExpr *Lambda) {
    return llvm::all_of(Lambda->captures(), [&](const LambdaCapture &Each) {
      if (!Each.capturesVariable())
        return true;
      const ValueDecl *Captured = Each.getCapturedVar();
      if (const auto *Binding = dyn_cast<BindingDecl>(Captured))
        Captured = Binding->getDecomposedDecl();
      const auto *Named = dyn_cast_or_null<VarDecl>(Captured);
      if (!Named)
        return false;
      if (Each.getCaptureKind() == LCK_ByRef)
        return Named->getType()->isReferenceType() ? referred(Named)
                                                   : against(Named);
      // (What a pointer points to is the solve's, which follows its values.)
      return Named->getType()->isPointerType() ||
             !canReferBack(Named->getType(), Context) || held(Named);
    });
  }

  /// What the reference \p Reference refers to: that object.
  bool referred(const VarDecl *Reference) {
    const Expr *Init =
        isa<ParmVarDecl>(Reference) ? nullptr : Reference->getInit();
    if (!Init)
      return against(Reference);
    if (const VarDecl *Object = localObjectOf(Init, Context))
      return against(Object);
    const auto *Name =
        dyn_cast<DeclRefExpr>(Init->IgnoreImplicit()->IgnoreParens());
    const auto *Variable = Name ? dyn_cast<VarDecl>(Name->getDecl()) : nullptr;
    return (Variable && !Variable->hasLocalStorage()) || against(Reference);
  }

  /// What the variable \p Named holds.
  bool held(const VarDecl *Named) {
    if (!Asked.insert(Named).second)
      return true;
    if (Named->getType()->isReferenceType()) {
      const VarDecl *Object =
          !isa<ParmVarDecl>(Named) && Named->getInit()
              ? localObjectOf(Named->getInit(), Context)
              : nullptr;
      return Object ? held(Object) : referred(Named);
    }
    if (!isa<ParmVarDecl>(Named) && Named->hasLocalStorage() &&
        Named->getInit() && !isa<DecompositionDecl>(Named) && unchanged(Named))
      if (const std::optional<bool> Told = value(Named->getInit()))
        return *Told;
    return against(Named);
  }

  /// What the value of \p Value refers to; nothing when it can't be told.
  std::optional<bool> value(const Expr *Value) {
    if (stackNearlyExhausted())
      return withStack([&] { return value(Value); });
    Value = Value->IgnoreImplicit()->IgnoreParenCasts()->IgnoreImplicit();
    auto All = [&](auto &&Parts) {
      std::optional<bool> Told = true;
      for (const Expr *Each : Parts) {
        const std::optional<bool> Part =
            Each ? value(Each) : std::optional<bool>();
        if (Part && !*Part)
          return Part;
        if (!Part)
          Told = std::nullopt;
      }
      return Told;
    };
    if (const auto *Lambda = dyn_cast<LambdaExpr>(Value))
      return closure(Lambda);
    if (isa<CXXNullPtrLiteralExpr, CXXDefaultArgExpr, ImplicitValueInitExpr>(
            Value) ||
        Value->getType()->isArithmeticType() ||
        Value->getType()->isEnumeralType())
      return true;
    if (const auto *Name = dyn_cast<DeclRefExpr>(Value)) {
      if (isa<FunctionDecl>(Name->getDecl()))
        return true;
      if (const auto *Named = dyn_cast<VarDecl>(Name->getDecl()))
        return held(Named);
      if (const auto *Binding = dyn_cast<BindingDecl>(Name->getDecl()))
        if (const auto *Of =
                dyn_cast_or_null<VarDecl>(Binding->getDecomposedDecl()))
          return against(Of);
      return std::nullopt;
    }
    if (const auto *Made = dyn_cast<CXXConstructExpr>(Value))
      return All(llvm::ArrayRef(Made->getArgs(), Made->getNumArgs()));
    if (const auto *List = dyn_cast<InitListExpr>(Value))
      return All(List->inits());
    if (const auto *Either = dyn_cast<ConditionalOperator>(Value)) {
      const Expr *Parts[] = {Either->getTrueExpr(), Either->getFalseExpr()};
      return All(Parts);
    }
    if (const auto *Call = dyn_cast<CallExpr>(Value);
        Call && isRecognisedMoveOrForward(Call) && Call->getNumArgs() > 0)
      return value(Call->getArg(0));
    if (const auto *Address = dyn_cast<UnaryOperator>(Value);
        Address && Address->getOpcode() == UO_AddrOf) {
      if (const VarDecl *Object = localObjectOf(Address->getSubExpr(), Context))
        return against(Object);
      const auto *Name = dyn_cast<DeclRefExpr>(
          Address->getSubExpr()->IgnoreImplicit()->IgnoreParens());
      if (Name && (isa<FunctionDecl>(Name->getDecl()) ||
                   (isa<VarDecl>(Name->getDecl()) &&
                    !cast<VarDecl>(Name->getDecl())->hasLocalStorage())))
        return true;
    }
    // (A part of a local: asked of that local.)
    if (const VarDecl *Object = localObjectOf(Value, Context))
      return against(Object);
    return std::nullopt;
  }
};
} // namespace

bool endsBeforeReferents(const VarDecl *Local, const Expr *Given,
                         ASTContext &Context) {
  CEndsFirst Ends{Local, Context, {}};
  const std::optional<bool> Told = Ends.value(Given);
  return Told && *Told;
}

llvm::ArrayRef<const Decl *> tooLargeForHolders(ASTContext &Context) {
  return astCache<CTooLarge>(Context).Functions.getArrayRef();
}

bool resultContentStays(const CallExpr *Call, const VarDecl *Referred,
                      ASTContext &Context) {
  const auto pNames = namesAround(Referred, Context);
  if (!pNames)
    return false;
  TraversalKindScope AsIs(Context, TK_AsIs);
  // (The local it refers to stands for the holder: what gets the content is
  // asked against when that ends.)
  CHolderWalk Walk{Context,
                   Referred,
                   EHolds::OfResult,
                   pNames,
                   bodyAround(Referred->getDeclContext()),
                   nullptr};
  Walk.bReferred = true;
  Walk.nBudget = CHolderWalk::allowedSteps(Walk.Function, Context);
  return Walk.stays(Call, CHolderWalk::EWhat::Content) || Walk.gaveUp();
}

void resultLeavesByCopy(const VarDecl *Holder, const VarDecl *Copied,
                        ASTContext &Context) {
  const auto pNames = namesAround(Holder, Context);
  if (!pNames)
    return;
  const auto It = pNames->find(Holder);
  if (It == pNames->end())
    return;
  auto &Known = bodyCache<CLocalHolders>(Context);
  constexpr auto What = static_cast<unsigned>(CHolderWalk::EWhat::Object);
  const auto &Copies =
      Known.CopiesOfResult[static_cast<unsigned>(EHolds::OfResult)];
  for (const DeclRefExpr *Name : llvm::reverse(It->second))
    if (const auto At = Copies.find({{Name, Holder}, What});
        At != Copies.end() && llvm::is_contained(At->second, Copied)) {
      Known.LeavesByCopy[Holder] = Name;
      return;
    }
}

bool resultLeftByCopy(const VarDecl *Holder, const Expr *Since,
                      ASTContext &Context) {
  const auto &Known = bodyCache<CLocalHolders>(Context).LeavesByCopy;
  const auto It = Known.find(Holder);
  if (It == Known.end())
    return false;
  const DeclRefExpr *Name = It->second;
  // (One that stays by all that is done with it, its copies too, is asked no
  // further: holderStaysLocal.)
  return !holderStaysLocal(Holder, Context, EHolds::OfResult) &&
         (!Since || givenReaches(Since, Name, Holder, Context));
}

bool holderStaysLocal(const VarDecl *Holder, ASTContext &Context,
                      EHolds Holds, const Expr *Since,
                      llvm::SmallVectorImpl<const VarDecl *> *CopiedInto) {
  if (!Holder || !Holder->hasLocalStorage())
    return false;
  // (One that stays whatever the order is.)
  if (Since && holderStaysLocal(Holder, Context, Holds))
    return true;
  const std::pair<const VarDecl *, const Expr *> Key{Holder, Since};
  auto &Known =
      bodyCache<CLocalHolders>(Context).Stays[static_cast<unsigned>(Holds)];
  if (const auto It = Known.find(Key);
      It != Known.end() && (It->second || !CopiedInto))
    return It->second;
  const auto pNames = namesAround(Holder, Context);
  if (!pNames)
    return false;
  TraversalKindScope AsIs(Context, TK_AsIs);
  CHolderWalk Walk{
      Context,   Holder, Holds, pNames, bodyAround(Holder->getDeclContext()),
      CopiedInto};
  Walk.Since = Since;
  if (Holds == EHolds::OfResult)
    Walk.nBudget = CHolderWalk::allowedSteps(Walk.Function, Context);
  const bool bStays =
      ((Holds == EHolds::Ownership || Walk.madeAlone()) &&
       Walk.variableStays(Holder, CHolderWalk::EWhat::Object)) ||
      Walk.gaveUp();
  if (CopiedInto)
    return bStays;
  bodyCache<CLocalHolders>(Context).Stays[static_cast<unsigned>(Holds)][Key] =
      bStays;
  return bStays;
}

namespace {
/// Of a container and a closure that has a copy of it, or null: whether it stays
/// by what is done with it, when the locals that it is linked with do.
struct CContainersAlone {
  struct CAlone {
    bool bStays = false;
    llvm::SmallVector<std::pair<const VarDecl *, bool>, 2> Linked;
    llvm::SmallVector<const VarDecl *, 2> GoesInto;
  };
  std::map<std::tuple<const VarDecl *, const LambdaExpr *, bool, bool>, CAlone>
      Of;
};
} // namespace

static const CContainersAlone::CAlone &
containerAlone(const VarDecl *Holder, const LambdaExpr *Copy, bool bMadeOf,
               bool bUntoldLeaves, ASTContext &Context) {
  const std::tuple Key{Holder, Copy, bMadeOf, bUntoldLeaves};
  auto &Known = bodyCache<CContainersAlone>(Context).Of;
  if (const auto It = Known.find(Key); It != Known.end())
    return It->second;
  CContainersAlone::CAlone Alone;
  if (const auto pNames = namesAround(Holder, Context)) {
    TraversalKindScope AsIs(Context, TK_AsIs);
    CHolderWalk Walk{Context,
                     Holder,
                     EHolds::Kept,
                     pNames,
                     bodyAround(Holder->getDeclContext()),
                     nullptr};
    Walk.CopyOf = Copy;
    Walk.bUntoldLeaves = bUntoldLeaves;
    Walk.Linked = &Alone.Linked;
    Walk.GoesInto = &Alone.GoesInto;
    // (Made as a copy of one that is asked: it can share what that has.)
    Alone.bStays = (Copy || bMadeOf || Walk.madeAlone()) &&
                   Walk.variableStays(Holder, CHolderWalk::EWhat::Object);
  }
  return bodyCache<CContainersAlone>(Context)
      .Of.insert_or_assign(Key, std::move(Alone))
      .first->second;
}

bool containerStaysLocal(const VarDecl *Holder, const LambdaExpr *Copy,
                         ASTContext &Context, const VarDecl *Viewed,
                         const ParmVarDecl *Through, bool bUntoldLeaves) {
  if (!Holder || !Holder->hasLocalStorage())
    return false;
  const std::tuple Key{Holder, Copy, Viewed,
                       static_cast<const VarDecl *>(Through), bUntoldLeaves};
  auto &Known = bodyCache<CLocalHolders>(Context).ContainerStays;
  if (const auto It = Known.find(Key); It != Known.end())
    return It->second;
  // (All that are linked with it, each asked alone: two that refer to each other
  // stay when nothing takes either out.)
  llvm::SmallVector<std::pair<const VarDecl *, bool>, 4> All{{Holder, false}};
  llvm::SmallPtrSet<const VarDecl *, 8> Asked{Holder};
  bool bStays = true;
  for (unsigned i = 0; bStays && i < All.size(); ++i) {
    const CContainersAlone::CAlone &Alone = containerAlone(
        All[i].first, i == 0 ? Copy : nullptr, All[i].second, bUntoldLeaves,
        Context);
    // (A view of what it is put into, or of what ends later, is no longer there
    // than that. An owner's object isn't asked for what goes on with it.)
    bStays = Alone.bStays && llvm::all_of(Alone.GoesInto, [&](const VarDecl *Each) {
               if (isa<ParmVarDecl>(Each))
                 return Each == Through;
               return Viewed && (Each == Viewed ||
                                 holderEndsBefore(Each, Viewed, Context));
             });
    if (bStays)
      for (const VarDecl *Each : Alone.GoesInto)
        if (!isa<ParmVarDecl>(Each) &&
            ownerKindOf(Each->getType(), Context) == EOwnerKind::None &&
            Asked.insert(Each).second)
          All.push_back({Each, false});
    for (const auto &Each : Alone.Linked)
      if (Asked.insert(Each.first).second)
        All.push_back(Each);
  }
  bodyCache<CLocalHolders>(Context).ContainerStays[Key] = bStays;
  return bStays;
}

bool ownedStaysLocal(const VarDecl *Owner, ASTContext &Context) {
  auto &Known = bodyCache<CLocalHolders>(Context).OwnedStays;
  if (const auto It = Known.find(Owner); It != Known.end())
    return It->second;
  const auto pNames = namesAround(Owner, Context);
  if (!pNames)
    return false;
  TraversalKindScope AsIs(Context, TK_AsIs);
  CHolderWalk Walk{
      Context, Owner, EHolds::Kept, pNames, bodyAround(Owner->getDeclContext()),
      nullptr};
  if (const auto *Class = dyn_cast_or_null<ClassTemplateSpecializationDecl>(
          Owner->getType()->getAsCXXRecordDecl());
      Class && Class->getTemplateArgs().size() > 0 &&
      Class->getTemplateArgs()[0].getKind() == TemplateArgument::Type)
    if (const CXXRecordDecl *Owned =
            Class->getTemplateArgs()[0].getAsType()->getAsCXXRecordDecl())
      Walk.Owned = Owned->getDefinition();
  const bool bStays = Walk.variableStays(Owner, CHolderWalk::EWhat::Object);
  bodyCache<CLocalHolders>(Context).OwnedStays[Owner] = bStays;
  return bStays;
}

bool onlyNamedWithin(const VarDecl *Holder, const Stmt *Expression,
                     ASTContext &Context) {
  if (!Holder || !isa_and_nonnull<Expr>(Expression) ||
      !Holder->hasLocalStorage() || !Holder->getType()->isPointerType())
    return false;
  const auto pNames = namesAround(Holder, Context);
  if (!pNames)
    return false;
  const auto Found = pNames->find(Holder);
  if (Found == pNames->end())
    return false;
  TraversalKindScope AsIs(Context, TK_AsIs);
  return llvm::all_of(Found->second, [&](const DeclRefExpr *Name) {
    const Expr *Above = Name;
    if (const auto Parents = parentsOf(Context, *Name); Parents.size() == 1)
      if (const auto *Assigned = Parents[0].get<BinaryOperator>();
          Assigned && Assigned->getOpcode() == BO_Assign &&
          Assigned->getLHS() == Name)
        Above = Assigned;
    // (The assignment's own value, used: another name of the variable.)
    if (Above == Name && !onlyRead(Name, Context))
      return false;
    for (int Depth = 0; Depth < 256; ++Depth) {
      if (Above == Expression)
        return true;
      const auto Parents = parentsOf(Context, *Above);
      Above = Parents.size() == 1 ? Parents[0].get<Expr>() : nullptr;
      if (!Above || isa<LambdaExpr>(Above))
        return false;
    }
    return false;
  });
}

} // namespace clang::tidy::malterlib
