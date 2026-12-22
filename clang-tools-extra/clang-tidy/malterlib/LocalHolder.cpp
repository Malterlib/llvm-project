//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "LocalHolder.h"
#include "ClosureBindings.h"
#include "ASTSnapshot.h"
#include "ActorAnnotations.h"
#include "AnnotationVerifier.h"
#include "CoroutineUtils.h"
#include "FlowLowering.h"
#include "FlowRules.h"
#include "NamingUtils.h"
#include "OncePerTypeVisitor.h"
#include "StorageModel.h"
#include "clang/AST/ExprCXX.h"
#include "clang/AST/ParentMapContext.h"
#include "clang/AST/StmtCXX.h"
#include "clang/Analysis/CFG.h"
#include "clang/Basic/Builtins.h"
#include "llvm/ADT/DenseSet.h"

namespace clang::tidy::malterlib {

using namespace flow;

namespace {

/// Of the types and locals asked about, what was told.
struct CLocalHolders {
  /// The flow graph of the last body asked (givenReaches), with where each
  /// statement is in it.
  struct CFlowOfBody {
    const FunctionDecl *Of = nullptr;
    std::unique_ptr<CFG> pGraph;
    /// Whether it calls a function that can return twice (setjmp): the graph
    /// has no way back to that call.
    bool bReturnsTwice = false;
    llvm::DenseMap<const Stmt *, std::pair<const CFGBlock *, unsigned>> At;
  } Flow;
  llvm::DenseMap<const void *, bool> CanHoldKept;
  llvm::DenseMap<std::pair<const VarDecl *, const Expr *>, bool> Stays[3];
  /// Of each local owner, whether it owns one object all its life
  /// (ownsOneObject).
  llvm::DenseMap<const VarDecl *, bool> OwnsOne;
  /// The names of each variable in a function's body, by that function.
  llvm::DenseMap<const FunctionDecl *,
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

bool canHoldKept(QualType Type, const ASTContext &Context) {
  if (Type.isNull())
    return true;
  const void *Key =
      Type.getNonReferenceType().getCanonicalType().getAsOpaquePtr();
  auto &Known = astCache<CLocalHolders>(Context).CanHoldKept;
  if (const auto It = Known.find(Key); It != Known.end())
    return It->second;
  llvm::SmallPtrSet<const CXXRecordDecl *, 8> Seen;
  const bool bCan = canHoldKept(Type, Context, Seen);
  astCache<CLocalHolders>(Context).CanHoldKept[Key] = bCan;
  return bCan;
}

/// The names of the variables in a body, each closure's body once: of a
/// generic lambda its specializations' (the pattern's when it has none).
struct CNamesVisitor : TCVisitOnce<CNamesVisitor> {
  CNames *Names;
  bool shouldVisitImplicitCode() const { return true; }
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
    if (Variable && Variable->hasLocalStorage())
      (*Names)[Variable].push_back(E);
    return true;
  }
};

/// The function \p Around is in that is no lambda's call operator, or the
/// outermost lambda's.
const FunctionDecl *functionAround(const DeclContext *Around) {
  const FunctionDecl *Outermost = nullptr;
  for (; Around; Around = Around->getParent())
    if (const auto *Function = dyn_cast<FunctionDecl>(Around)) {
      Outermost = Function;
      const auto *Method = dyn_cast<CXXMethodDecl>(Function);
      if (!Method || !Method->getParent()->isLambda())
        break;
    }
  return Outermost;
}

std::shared_ptr<CNames> namesAround(const VarDecl *Variable,
                                    ASTContext &Context) {
  const FunctionDecl *Function = functionAround(Variable->getDeclContext());
  if (!Function || !Function->getBody())
    return nullptr;
  auto &Known = astCache<CLocalHolders>(Context).Names;
  if (const auto It = Known.find(Function); It != Known.end())
    return It->second;
  auto pNames = std::make_shared<CNames>();
  CNamesVisitor Visitor;
  Visitor.Names = pNames.get();
  Visitor.TraverseStmt(Function->getBody());
  if (const auto *Constructor = dyn_cast<CXXConstructorDecl>(Function))
    for (const CXXCtorInitializer *Initializer : Constructor->inits())
      if (Expr *Init = Initializer->getInit())
        Visitor.TraverseStmt(Init);
  astCache<CLocalHolders>(Context).Names[Function] = pNames;
  return pNames;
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

/// The body \p At is written in: the innermost closure's call operator, or
/// the function \p Function.
const FunctionDecl *bodyOf(const Expr *At, const FunctionDecl *Function,
                           ASTContext &Context) {
  DynTypedNode Node = DynTypedNode::create(*At);
  for (int Depth = 0; Depth < 1024; ++Depth) {
    const auto Parents = parentsOf(Context, Node);
    if (Parents.empty())
      return nullptr;
    Node = Parents[0];
    if (const auto *Lambda = Node.get<LambdaExpr>())
      return Lambda->getCallOperator();
    if (const auto *Written = Node.get<FunctionDecl>())
      return Written->getCanonicalDecl() == Function->getCanonicalDecl()
                 ? Function
                 : nullptr;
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
  const FunctionDecl *Function = functionAround(Holder->getDeclContext());
  if (!Function)
    return true;
  const FunctionDecl *Body = bodyOf(Given, Function, Context);
  if (!Body || bodyOf(Use, Function, Context) != Body ||
      dyn_cast<FunctionDecl>(Holder->getDeclContext()) != Body)
    return true;
  auto &Flow = astCache<CLocalHolders>(Context).Flow;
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
    Flow.pGraph = std::move(pGraph);
    Flow.bReturnsTwice = false;
    if (Flow.pGraph)
      for (const CFGBlock *Block : *Flow.pGraph) {
        unsigned Index = 0;
        for (const CFGElement &Element : *Block) {
          if (const auto Statement = Element.getAs<CFGStmt>()) {
            Flow.At.try_emplace(Statement->getStmt(),
                                std::pair{Block, Index});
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
    unsigned Index = 0;
    for (const CFGElement &Element : *Block) {
      if (Index >= First)
        if (const auto Statement = Element.getAs<CFGStmt>())
          if (const auto *Declared = dyn_cast<DeclStmt>(Statement->getStmt());
              Declared && llvm::is_contained(Declared->decls(), Holder))
            return Index;
      ++Index;
    }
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

/// The walk of holderStaysLocal.
struct CHolderWalk {
  ASTContext &Context;
  const VarDecl *Holder;
  const EHolds Holds;
  std::shared_ptr<CNames> pNames;
  /// The function that is walked.
  const FunctionDecl *Function;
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
  };
  llvm::DenseSet<std::pair<const VarDecl *, uint8_t>> Followed;
  unsigned nBudget = 20000;
  /// What the holder is given to keep (holderStaysLocal), or null.
  const Expr *Since = nullptr;
  /// Of variableStays: whether what is followed leaves by a use that isn't
  /// before Since.
  bool bLeavesLater = false;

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
    return canHoldKept(Type, Context);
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
    if (!Variable->hasLocalStorage())
      return false;
    if (Variable == Holder && What != EWhat::Object)
      return true;
    // (What holds a copy of what it keeps ends no later than it.)
    // (A closure's parameter ends with its call; the function's own, by
    // value, ends after every local, DEFINITION-2 7.5.2a.)
    if (What == EWhat::Content && Variable != Holder &&
        !Variable->isInitCapture() && !closureParameter(Variable) &&
        !(CopiedInto && llvm::is_contained(*CopiedInto, Variable)) &&
        !(isa<ParmVarDecl>(Holder) && !isa<ParmVarDecl>(Variable)) &&
        !holderEndsBefore(Variable, Holder, Context))
      return false;
    if (!Followed.insert({Variable, static_cast<uint8_t>(What)}).second)
      return true;
    const auto It = pNames->find(Variable);
    if (It == pNames->end())
      return true;
    return llvm::all_of(It->second, [&](const DeclRefExpr *Name) {
      // (A name of a reference or pointer to the holder: the object it
      // refers to; the pointer variable itself, whose value is the address.)
      // (What leaves by a use before it was given to it isn't it; unless the
      // use makes another name of the holder, which one after it uses.)
      const bool bOuterLater = bLeavesLater;
      bLeavesLater = false;
      const bool bStays =
          stays(Name, What) || (!bLeavesLater && beforeGiven(Name));
      bLeavesLater = !bStays || bOuterLater;
      return bStays;
    });
  }

  /// Whether what the holder is given at Since can't be in it at \p Use: the
  /// use isn't reachable from there (givenReaches).
  bool beforeGiven(const Expr *Use) const {
    return Since && Holder && !givenReaches(Since, Use, Holder, Context);
  }

  /// Whether the closure whose call operator \p Operator is is written in the
  /// function that is walked.
  bool writtenHere(const CXXMethodDecl *Operator) const {
    return functionAround(Operator->getParent()->getDeclContext()) == Function;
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
        return llvm::all_of(Parameters,
                            [&](const VarDecl *Each) {
                              return Each->getType()->isPointerType() ||
                                     variableStays(Each, What);
                            }) &&
               llvm::all_of(Locals, [&](const VarDecl *Each) {
                 return Each == Holder || variableStays(Each, What);
               });
      }
    }
    // (A pointer variable too, given another address.)
    const VarDecl *Local = objectNamedBy(Into, Context);
    return Local && (Local == Holder || variableStays(Local, What));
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

  /// Whether what the holder holds stays when a closure of class \p Closure is
  /// given to what is called on the holder, which can hand it to the closure:
  /// each parameter of its body is followed as what the holder holds. \p bOnly:
  /// it is given nowhere else, so its body runs in this call only.
  bool closureReceives(const CXXRecordDecl *Closure, bool bOnly) {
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
    const bool bOuterLater = bLeavesLater;
    const bool bStays = llvm::all_of(Operators, [&](const FunctionDecl *Each) {
      return Each->getBody() &&
             llvm::all_of(Each->parameters(), [&](const ParmVarDecl *Parameter) {
               return !mayHold(Parameter->getType()) ||
                      variableStays(Parameter, EWhat::Content);
             });
    });
    if (bOnly)
      bLeavesLater = bOuterLater;
    return bStays;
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
            !(k < Constructor->getNumParams() && keepsArgument(Constructor, k)))
          return false;
    } else if (!isa<InitListExpr, CXXParenListInitExpr>(Value))
      return false;
    llvm::SmallVector<CView, 4> Views;
    viewsMadeIn(Value, Views);
    return llvm::all_of(Views, [&](const CView &Each) {
      return Designates(Each.Value, Each.bPlace);
    });
  }

  /// Whether \p Class is a string: made of a pointer to characters.
  static bool stringLike(const CXXRecordDecl *Class) {
    return llvm::any_of(Class->ctors(), [](const CXXConstructorDecl *Each) {
      return Each->getNumParams() > 0 && !Each->isImplicit() &&
             Each->getParamDecl(0)->getType()->isPointerType() &&
             Each->getParamDecl(0)
                 ->getType()
                 ->getPointeeType()
                 ->isAnyCharacterType();
    });
  }

  /// Whether an object of \p Type, a visitor, has a member function of its own
  /// that can be given what the holder holds, by a parameter that doesn't
  /// declare what it does with it, or a member or a base of it has: what that
  /// does isn't told. (Not another object of the holder's class; of the
  /// templates, which take anything, not a string's, nor those of what can
  /// hold it itself, which is followed.)
  bool takesContent(QualType Type, int Depth = 0) const {
    const CXXRecordDecl *Class = Type->getAsCXXRecordDecl();
    if (Depth > 8 || !Class || !Class->hasDefinition() ||
        Context.hasSameUnqualifiedType(Type,
                                       Holder->getType().getNonReferenceType()))
      return false;
    Class = Class->getDefinition();
    auto Takes = [&](const FunctionDecl *Function, bool bTemplate) {
      const auto *Method = dyn_cast<CXXMethodDecl>(Function);
      if (!Method || isa<CXXConstructorDecl, CXXDestructorDecl>(Method) ||
          Method->isCopyAssignmentOperator() ||
          Method->isMoveAssignmentOperator() || !Method->isUserProvided())
        return false;
      return llvm::any_of(Method->parameters(), [&](const ParmVarDecl *Each) {
        const unsigned i = Each->getFunctionScopeIndex();
        return (bTemplate ? Each->getType()->isDependentType()
                          : mayHold(Each->getType())) &&
               !keepsArgument(Method, i) && !notGivenBackParameter(Method, i) &&
               !runsInPlaceParameter(Method, i);
      });
    };
    return llvm::any_of(Class->decls(),
                        [&](const Decl *Each) {
                          if (const auto *Template =
                                  dyn_cast<FunctionTemplateDecl>(Each)) {
                            const FunctionDecl *Of = Template->getTemplatedDecl();
                            return (Of->getOverloadedOperator() == OO_Call ||
                                    (Of->getOverloadedOperator() == OO_None &&
                                     !carries(Type) && !stringLike(Class))) &&
                                   Takes(Of, true);
                          }
                          const auto *Function = dyn_cast<FunctionDecl>(Each);
                          return Function && Takes(Function, false);
                        }) ||
           llvm::any_of(Class->bases(),
                        [&](const CXXBaseSpecifier &Base) {
                          return takesContent(Base.getType(), Depth + 1);
                        }) ||
           llvm::any_of(Class->fields(), [&](const FieldDecl *Field) {
             return takesContent(
                 QualType(Field->getType()->getBaseElementTypeUnsafe(), 0),
                 Depth + 1);
           });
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
      return closureReceives(Closure, !isa<DeclRefExpr>(withoutKeeping(Other)));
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
    if (takesContent(Object))
      return false;
    if (!mayHold(Given))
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
    /// To a comparison operator, to const.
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
    if (bObject)
      return Callee ? EGiven::CalledOn : EGiven::Unknown;
    if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
        Method && iParameter == 0 && Method->isExplicitObjectMemberFunction())
      return EGiven::CalledOn;
    if (Parameter.isNull())
      return EGiven::Unknown;
    if (Callee && runsInPlaceParameter(Callee, iParameter))
      return EGiven::RunInPlace;
    const bool bIndirect =
        Parameter->isReferenceType() || Parameter->isPointerType();
    const bool bConst =
        bIndirect && Parameter->getPointeeType().isConstQualified();
    // (An object kept itself by a changeable name of it is one that what keeps
    // it can take the content out of later, a guard's destructor.)
    if (Callee && keepsArgument(Callee, iParameter) &&
        (!bIndirect || bConst || Parameter->isRValueReferenceType() ||
         !keepsArgumentItself(Callee, iParameter)))
      return EGiven::ValueKept;
    if (!bIndirect)
      return EGiven::ByValue;
    if (Callee && notGivenBackParameter(Callee, iParameter))
      return EGiven::NotGivenBack;
    if (bConst)
      return comparison(Callee) ? EGiven::Compared : EGiven::ToConst;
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
    if (What != EWhat::Content)
      return false;
    const QualType Pointee = Parameter->getPointeeType();
    return !Pointee->isVoidType() && !carries(Pointee);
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
  /// Whether \p Value, an object of a class, is made there or is a local made
  /// with the holder's address or a reference to it.
  bool holdsAddress(const Expr *Value, int Depth = 0) {
    if (!Value || Depth > 8)
      return false;
    Value = withoutKeeping(Value);
    if (const auto *Named = dyn_cast<DeclRefExpr>(Value)) {
      const auto *Variable = dyn_cast<VarDecl>(Named->getDecl());
      return Variable && Variable != Holder && Variable->hasLocalStorage() &&
             !isa<ParmVarDecl>(Variable) &&
             holdsAddress(Variable->getInit(), Depth + 1);
    }
    if (const auto *Copy = dyn_cast<CXXConstructExpr>(Value))
      return Copy->getNumArgs() == 1 && holdsAddress(Copy->getArg(0), Depth + 1);
    if (isa<InitListExpr, CXXParenListInitExpr>(Value)) {
      const ArrayRef<const Expr *> Made =
          isa<InitListExpr>(Value)
              ? ArrayRef<const Expr *>(cast<InitListExpr>(Value)->inits())
              : ArrayRef<const Expr *>(
                    cast<CXXParenListInitExpr>(Value)->getInitExprs());
      return llvm::any_of(Made, [&](const Expr *Each) {
        return ((Each->getType()->isPointerType() || Each->isGLValue()) &&
                objectNamedBy(Each, Context) == Holder) ||
               holdsAddress(Each, Depth + 1);
      });
    }
    return false;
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

  /// The holder's address or a reference to it is where something else can use
  /// it later: put into an object that can (usesWhatItHolds), stored anywhere
  /// but in a plain local pointer, or given to a call that isn't a recognised
  /// swap. It leaves, whenever it is given what it holds.
  bool attached() {
    bLeavesLater = true;
    return false;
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
    const QualType Parameter = ParameterOf(iOperand);
    const EGiven Given =
        givenAs(Made, Callee, bObject ? 0 : iOperand - Offset, Parameter, bObject);
    // What it is made: of a constructor the object.
    if (Construct) {
      const CXXConstructorDecl *Constructor = Construct->getConstructor();
      if (Holds == EHolds::Ownership)
        return !Constructor->isCopyOrMoveConstructor() ||
               !carries(Construct->getType());
      // The whole holder copied or moved: another holder.
      if (Constructor->isCopyOrMoveConstructor() && What == EWhat::Object &&
          Context.hasSameUnqualifiedType(Construct->getType(),
                                         Holder->getType()))
        return false;
      if (!Constructor->isCopyOrMoveConstructor()) {
        switch (Given) {
        case EGiven::ToConst:
        case EGiven::Changeable:
          // (What is made can use it as long as it lives.)
          if (!nothingGiven(Parameter, What))
            return attached();
          break;
        case EGiven::RunInPlace:
        case EGiven::NotGivenBack:
        case EGiven::Compared:
        case EGiven::CalledOn:
        case EGiven::Swapped:
        case EGiven::ValueKept:
        case EGiven::ByValue:
        case EGiven::Unknown:
          break;
        }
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
    // Kept by the object it is called on; by nothing but the call of a free
    // function (what it gives ends with the expression, or it leaves).
    if (Given == EGiven::ValueKept && Holds != EHolds::Ownership)
      return bObjectFirst && storedStays(Operands[0], EWhat::Content);
    // What the call gives of it: by its declaration; of a callee that isn't
    // told, anything (R62).
    const QualType Result = Made->getType();
    // (Run in place: what is declared; else the callable gives it.)
    const bool bGives =
        !Callee || givesArgumentBack(Callee, iOperand) ||
        (Given != EGiven::RunInPlace && !givesNothingBack(Callee, iOperand));
    if (bGives && carries(Result)) {
      if (!stays(Made, valueOf(What, Result, Made->isGLValue())))
        return false;
      if (Given == EGiven::Changeable && What != EWhat::Content &&
          Result->isRecordType() && Made->isPRValue() &&
          usesWhatItHolds(Result->getAsCXXRecordDecl()))
        return attached();
    }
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
      if (bObjectFirst && What == EWhat::Content &&
          objectNamedBy(Operands[0], Context) == Holder)
        return true;
      if (nothingGiven(Parameter, What))
        return true;
      // (A recognised swap is over when it returns: EGiven::Swapped.)
      return What != EWhat::Content && attached();
    case EGiven::ToConst:
      // (An owner lent to const keeps what it owns, 7.6.3.)
      return Holds == EHolds::Ownership || nothingGiven(Parameter, What) ||
             (What != EWhat::Content && attached());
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
      if (i == iOperand || (Callee && keepsArgument(Callee, i - Offset)))
        continue;
      if (!receiverStays(Operands[i],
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
    if (nBudget == 0)
      return false;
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
      if (const auto *Parent = Each.get<Stmt>())
        return staysIn(Parent, E, What);
      return false;
    });
  }

  bool initializedStays(const VarDecl *Variable, const Expr *E, EWhat What) {
    if (Variable->getType()->isReferenceType() ||
        Variable->getType()->isPointerType() || What != EWhat::Object) {
      if (!variableStays(Variable, What))
        return false;
      // (An init capture: the closure holds it.)
      if (Variable->isInitCapture() && What == EWhat::Content)
        for (const DynTypedNode &Each : parentsOf(Context, *Variable))
          if (const auto *Lambda = Each.get<LambdaExpr>();
              Lambda && !stays(Lambda, EWhat::Content))
            return false;
      return true;
    }
    return !carries(Variable->getType()) ||
           variableStays(Variable, EWhat::Content);
  }

  bool staysIn(const Stmt *Parent, const Expr *E, EWhat What) {
    const auto *Above = dyn_cast<Expr>(Parent);
    if (!Above) {
      switch (Parent->getStmtClass()) {
      case Stmt::ReturnStmtClass:
      case Stmt::CoreturnStmtClass:
        return !carries(E->getType()) && !E->isGLValue();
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
        return false;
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
      default:
        return Same();
      }
    }
    if (const auto *Member = dyn_cast<MemberExpr>(Above)) {
      const ValueDecl *Named = Member->getMemberDecl();
      if (const auto *Field = dyn_cast<FieldDecl>(Named)) {
        if (!carries(Field->getType()))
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
        return stays(Above, What == EWhat::Content ? EWhat::Content
                                                   : EWhat::Address);
      case UO_Deref:
        // (A base of the holder, its bytes.)
        return (What == EWhat::Content && !carries(Above->getType())) ||
               stays(Above, What == EWhat::Content ? EWhat::Content
                                                   : EWhat::Object);
      case UO_LNot:
        return true;
      default:
        return As(What);
      }
    }
    case Stmt::ArraySubscriptExprClass:
      return (What == EWhat::Content && !carries(Above->getType())) ||
             stays(Above,
                   What == EWhat::Content ? EWhat::Content : EWhat::Object);
    case Stmt::BinaryOperatorClass:
    case Stmt::CompoundAssignOperatorClass: {
      const auto *Operator = cast<BinaryOperator>(Above);
      if (Operator->isAssignmentOp()) {
        if (Operator->getLHS() == E)
          // (What it held is replaced; the result is the object.)
          return Same();
        // (Its address into anything but a plain local pointer.)
        if (What == EWhat::Address && !plainLocalPointer(Operator->getLHS()))
          return attached();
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
      if (Holds == EHolds::Ownership && What != EWhat::Content)
        return true;
      // (A reference or pointer to it, in an object that can use it.)
      if (isa<InitListExpr, CXXParenListInitExpr>(Above) &&
          (What == EWhat::Address || (What == EWhat::Object && E->isGLValue())))
        if (usedAroundList(Above))
          return attached();
      return stays(Above, EWhat::Content);
    case Stmt::LambdaExprClass: {
      // Captured: by reference its names in the body are followed; by copy
      // the closure holds it.
      if (What != EWhat::Content)
        return true;
      const auto *Lambda = cast<LambdaExpr>(Above);
      auto Init = Lambda->capture_init_begin();
      for (const LambdaCapture &Capture : Lambda->captures()) {
        if (*Init == E && Capture.getCaptureKind() == LCK_ByCopy)
          return stays(Above, EWhat::Content);
        ++Init;
      }
      return true;
    }
    // Not evaluated, or only read.
    case Stmt::UnaryExprOrTypeTraitExprClass:
    case Stmt::CXXNoexceptExprClass:
    case Stmt::CXXTypeidExprClass:
    case Stmt::CXXDeleteExprClass:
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
      return givenStays(Call, Method, nullptr, Operands, 0, true, What);
    }
    const FunctionDecl *Callee = Call->getDirectCallee();
    if (isRecognisedMoveOrForward(Call)) {
      if (What == EWhat::Object && Call->isXValue() && wholeHolder(E))
        return false;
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
        return !carries(Call->getType()) ||
               stays(Call, valueOf(Made, Call->getType(), Call->isGLValue()));
      };
      // (What it held is replaced: what the right side brings is asked by the
      // right side's own names.)
      if (Operands[0] == E)
        return true;
      if (Operands[1] != E)
        return false;
      if (What == EWhat::Object && wholeHolder(E) && !CopiedInto)
        return false;
      // (A plain object that holds its address, copied anywhere.)
      if (What == EWhat::Content && holdsAddress(E))
        return attached();
      return storedStays(Operands[0], EWhat::Content) &&
             ResultStays(EWhat::Content);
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

const VarDecl *ownerNamedBy(const Expr *Value, bool bPlace,
                            ASTContext &Context) {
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
      if (!Method || !Access || !returnsPartOfObject(Method))
        return nullptr;
      bPlace = !Access->isArrow();
      Value = Access->getBase();
      continue;
    }
    if (const auto *Access = dyn_cast<CXXOperatorCallExpr>(Value)) {
      if (Access->getNumArgs() != 1 ||
          Access->getOperator() != (bPlace ? OO_Star : OO_Arrow))
        return nullptr;
      const auto *Named = dyn_cast<DeclRefExpr>(withoutKeeping(Access->getArg(0)));
      const auto *Owner = Named ? dyn_cast<VarDecl>(Named->getDecl()) : nullptr;
      if (!Owner || !Owner->hasLocalStorage() || isa<ParmVarDecl>(Owner) ||
          Owner->getType()->isReferenceType())
        return nullptr;
      switch (ownerKindOf(Owner->getType(), Context)) {
      case EOwnerKind::Unique:
      case EOwnerKind::Shared:
      case EOwnerKind::Buffer:
      case EOwnerKind::SharedBuffer:
        break;
      case EOwnerKind::Weak:
      case EOwnerKind::None:
        return nullptr;
      }
      return Owner;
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
    if (!isa_and_nonnull<CXXMemberCallExpr, ImplicitCastExpr, ParenExpr>(Parent))
      return false;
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
  for (int Depth = 0; Value && Depth < 24; ++Depth) {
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
    else {
      const auto *Named = dyn_cast<DeclRefExpr>(Value);
      const auto *Variable =
          Named ? dyn_cast<VarDecl>(Named->getDecl()) : nullptr;
      if (Variable == Owner)
        return true;
      if (!Variable || isa<ParmVarDecl>(Variable) ||
          !(Variable->getType()->isReferenceType() ||
            Variable->getType()->isPointerType()))
        return false;
      Value = Variable->getInit();
    }
  }
  return false;
}

bool ownsOneObject(const VarDecl *Owner, ASTContext &Context) {
  auto &Known = astCache<CLocalHolders>(Context).OwnsOne;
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
  if (const FunctionDecl *Function = functionAround(Owner->getDeclContext());
      bOne && Function && Function->getBody()) {
    // (What it owns ended by hand: deleted, its destructor called, given to a
    // parameter declared to end it.)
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
    bOne = llvm::none_of(Ends.Ended, [&](const Expr *Each) {
      return reachedFrom(Each, Owner, Context);
    });
  }
  astCache<CLocalHolders>(Context).OwnsOne[Owner] = bOne;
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
                     functionAround(Parameter->getDeclContext())};
    if (!Walk.stays(Name, Parameter->getType()->isPointerType()
                              ? CHolderWalk::EWhat::Address
                              : CHolderWalk::EWhat::Object))
      Out.push_back(Name);
  }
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
    if (Node.get<FunctionDecl>())
      return false;
    const auto Parents = parentsOf(Context, Node);
    if (Parents.size() != 1)
      return false;
    Node = Parents[0];
  }
  return false;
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
      astCache<CLocalHolders>(Context).Stays[static_cast<unsigned>(Holds)];
  if (const auto It = Known.find(Key);
      It != Known.end() && (It->second || !CopiedInto))
    return It->second;
  const auto pNames = namesAround(Holder, Context);
  if (!pNames)
    return false;
  TraversalKindScope AsIs(Context, TK_AsIs);
  CHolderWalk Walk{Context, Holder, Holds, pNames,
                   functionAround(Holder->getDeclContext()), CopiedInto};
  Walk.Since = Since;
  const bool bStays = Walk.variableStays(Holder, CHolderWalk::EWhat::Object);
  if (CopiedInto)
    return bStays;
  astCache<CLocalHolders>(Context)
      .Stays[static_cast<unsigned>(Holds)][Key] = bStays;
  return bStays;
}

} // namespace clang::tidy::malterlib
