//===--- UseClassifier.cpp - clang-tidy -----------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "UseClassifier.h"
#include "ActorAnnotations.h"
#include "CheckedAccess.h"
#include "CoroutineUtils.h"
#include "MalterlibOptions.h"
#include "NamingUtils.h"
#include "ValueFlow.h"
#include "clang/AST/ASTContext.h"
#include "clang/AST/ParentMapContext.h"
#include "clang/AST/StmtCXX.h"
#include "clang/Basic/Builtins.h"

using namespace clang::ast_matchers;

namespace clang::tidy::malterlib {

/// The parent of \p E, through the implicit nodes and parentheses that don't
/// change what it designates.
static DynTypedNode parentOf(const Expr *E, ASTContext &Context,
                             const Expr *&Child) {
  DynTypedNode Node = DynTypedNode::create(*E);
  Child = E;
  // As many as the code has: each step goes up, and parentheses can nest
  // deeply.
  for (int Depth = 0; Depth < 4096; ++Depth) {
    const auto Parents = instantiatedParents(Node, Context);
    if (Parents.empty())
      return {};
    const DynTypedNode &Parent = Parents[0];
    if (const auto *Cast = Parent.get<ImplicitCastExpr>();
        Cast && Cast->getCastKind() != CK_LValueToRValue) {
      Child = Cast;
      Node = Parent;
      continue;
    }
    if (const auto *Paren = Parent.get<ParenExpr>()) {
      Child = Paren;
      Node = Parent;
      continue;
    }
    // A designated initializer, `{.m_Items = Items}`, initializes in the
    // list it is in what it designates, which the list's semantic form has
    // as it is.
    if (Parent.get<DesignatedInitExpr>()) {
      Node = Parent;
      continue;
    }
    // The right side of a comma designates the same object.
    if (const auto *Comma = Parent.get<BinaryOperator>();
        Comma && Comma->getOpcode() == BO_Comma &&
        Comma->getRHS()->IgnoreParenImpCasts() ==
            Child->IgnoreParenImpCasts()) {
      Child = Comma;
      Node = Parent;
      continue;
    }
    // A cast to a reference designates the same object, like
    // `static_cast<TCMap<...> &>(mp_Items)`.
    if (const auto *Cast = Parent.get<ExplicitCastExpr>();
        Cast && Cast->isGLValue()) {
      Child = Cast;
      Node = Parent;
      continue;
    }
    if (const auto *Materialize = Parent.get<MaterializeTemporaryExpr>()) {
      Child = Materialize;
      Node = Parent;
      continue;
    }
    // A temporary with a destructor, like an iterator, is the same object.
    if (const auto *Bind = Parent.get<CXXBindTemporaryExpr>()) {
      Child = Bind;
      Node = Parent;
      continue;
    }
    if (const auto *Cleanups = Parent.get<ExprWithCleanups>()) {
      Child = Cleanups;
      Node = Parent;
      continue;
    }
    // Either value of a conditional that designates it, like `(b ? x : y)`.
    if (const auto *Conditional = Parent.get<AbstractConditionalOperator>();
        Conditional && Conditional->isGLValue() &&
        (Conditional->getTrueExpr()->IgnoreParenImpCasts() ==
             Child->IgnoreParenImpCasts() ||
         Conditional->getFalseExpr()->IgnoreParenImpCasts() ==
             Child->IgnoreParenImpCasts())) {
      // Not the one a constant condition doesn't select, `(false ? x : y)`,
      // which is never used (keptArms).
      if (llvm::none_of(keptArms(Conditional, &Context), [&](const Expr *Arm) {
            return Arm->IgnoreParenImpCasts() == Child->IgnoreParenImpCasts();
          }))
        return {};
      Child = Conditional;
      Node = Parent;
      continue;
    }
    return Parent;
  }
  return {};
}

/// Whether what \p Type designates, an object or an array, is const.
bool isConstData(QualType Type, const ASTContext &Context) {
  Type = Type.getNonReferenceType();
  if (Type.isConstQualified())
    return true;
  return Type->isArrayType() &&
         Context.getBaseElementType(Type).isConstQualified();
}

/// The class whose constructors and destructor make and end \p Field: the
/// class that declares it, past the anonymous structs and unions it is in.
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

/// Whether \p Object, the object of a member access, `->` of \p Arrow, is the
/// one `this` points to: `this->`, also implicit, or `(*this).`.
bool isThisObject(const Expr *Object, bool Arrow, int Nesting) {
  if (Nesting > 8)
    return false;
  for (int Depth = 0; Object && Depth < 16; ++Depth) {
    Object = Object->IgnoreParenImpCasts();
    // A member of an anonymous struct or union is of the object around it.
    if (const auto *Member = dyn_cast<MemberExpr>(Object);
        Member && !Arrow && isa<FieldDecl>(Member->getMemberDecl()) &&
        cast<FieldDecl>(Member->getMemberDecl())
            ->isAnonymousStructOrUnion()) {
      Arrow = Member->isArrow();
      Object = Member->getBase();
      continue;
    }
    if (Arrow) {
      if (isa<CXXThisExpr>(Object))
        return true;
      // A local pointer that only ever points to it, `auto *pSelf = this`.
      const auto *Ref = dyn_cast<DeclRefExpr>(Object);
      const auto *Local = Ref ? dyn_cast<VarDecl>(Ref->getDecl()) : nullptr;
      if (!Local || !Local->hasLocalStorage() || isa<ParmVarDecl>(Local) ||
          !Local->getType()->isPointerType())
        return false;
      const std::optional<llvm::SmallVector<const Expr *, 4>> Values =
          localValuesAt(Local, Ref);
      // Each value `this`, also `&*this` or another such local.
      return Values && !Values->empty() &&
             llvm::all_of(*Values, [&](const Expr *Value) {
               const Expr *Bare = Value->IgnoreParenImpCasts();
               if (const auto *Address = dyn_cast<UnaryOperator>(Bare);
                   Address && Address->getOpcode() == UO_AddrOf)
                 return isThisObject(Address->getSubExpr(), /*Arrow=*/false,
                                     Nesting + 1);
               return isThisObject(Bare, /*Arrow=*/true, Nesting + 1);
             });
    }
    if (const auto *Deref = dyn_cast<UnaryOperator>(Object);
        Deref && Deref->getOpcode() == UO_Deref) {
      Object = Deref->getSubExpr();
      Arrow = true;
      continue;
    }
    // A local reference bound to it, `auto &Self = *this`.
    const auto *Ref = dyn_cast<DeclRefExpr>(Object);
    const auto *Local = Ref ? dyn_cast<VarDecl>(Ref->getDecl()) : nullptr;
    if (!Local || !Local->hasLocalStorage() ||
        !Local->getType()->isReferenceType() || !Local->getInit())
      return false;
    Object = Local->getInit();
  }
  return false;
}

/// Whether \p Lambda is called where it is made, `[&] { ... }()`, also
/// explicitly, `[&] { ... }.operator()()`, which runs it in what makes it.
bool calledInPlace(const LambdaExpr *Lambda, ASTContext &Context) {
  DynTypedNode Node = DynTypedNode::create(*Lambda);
  for (int Level = 0; Level < 8; ++Level) {
    const auto Above = instantiatedParents(Node, Context);
    const Expr *Up = Above.empty() ? nullptr : Above[0].get<Expr>();
    if (!Up)
      return false;
    if (const auto *Call = dyn_cast<CallExpr>(Up)) {
      const CXXMethodDecl *Operator = calledInPlaceLambda(Call);
      return Operator && Operator->getParent()->getCanonicalDecl() ==
                             Lambda->getLambdaClass()->getCanonicalDecl();
    }
    Node = Above[0];
  }
  return false;
}


/// Whether \p S, in the body of \p Lambda, a coroutine, can run after the
/// lambda first suspends: after the first `co_await` or `co_yield` of its
/// body.
static bool afterFirstSuspension(const LambdaExpr *Lambda, const Stmt *S,
                                 ASTContext &Context) {
  const CXXMethodDecl *Operator = Lambda->getCallOperator();
  if (!Operator || !isa_and_nonnull<CoroutineBodyStmt>(Operator->getBody()))
    return false;
  // Whether a statement holds a suspension that can run, which a loop or a
  // jump can bring back to anything in or after it.
  // A lambda's capture initializers run where it is made, its body not.
  auto Suspends = [&](const Stmt *Statement) {
    bool Found = false;
    TCRecursive<void(const Stmt *)> Visit = [&](const Stmt *Each) {
      if (!Each || Found)
        return;
      if (const auto *Inner = dyn_cast<LambdaExpr>(Each)) {
        for (const Expr *Init : Inner->capture_inits())
          Visit(Init);
        return;
      }
      if (isa<CoawaitExpr, CoyieldExpr, DependentCoawaitExpr>(Each) &&
          runsWhereItIs(Each, Context))
        Found = true;
      for (const Stmt *Child : Each->children())
        Visit(Child);
    };
    Visit(Statement);
    return Found;
  };
  // A jump can bring anything back after a suspension.
  bool Jumps = false;
  TCRecursive<void(const Stmt *)> FindJump = [&](const Stmt *Each) {
    if (!Each || Jumps)
      return;
    if (const auto *Inner = dyn_cast<LambdaExpr>(Each)) {
      for (const Expr *Init : Inner->capture_inits())
        FindJump(Init);
      return;
    }
    if (isa<GotoStmt, IndirectGotoStmt>(Each))
      Jumps = true;
    for (const Stmt *Child : Each->children())
      FindJump(Child);
  };
  FindJump(Lambda->getCompoundStmtBody());
  if (Jumps)
    return true;
  // Guaranteed to run before the first suspension: in a statement of the
  // body that comes before each that can suspend, and that can't suspend
  // itself; anything else can run after one.
  const CompoundStmt *Body = Lambda->getCompoundStmtBody();
  if (!Body)
    return true;
  for (const Stmt *Statement : Body->body()) {
    const bool Holds = isWithin(S, Statement, Context) ||
                       [&] {
                         DynTypedNode Node = DynTypedNode::create(*S);
                         for (int Depth = 0; Depth < 4096; ++Depth) {
                           if (Node.get<Stmt>() == Statement)
                             return true;
                           const auto Parents =
                               instantiatedParents(Node, Context);
                           if (Parents.empty())
                             return false;
                           Node = Parents[0];
                         }
                         return false;
                       }();
    if (Holds)
      return Suspends(Statement);
    if (Suspends(Statement))
      return true;
  }
  return true;
}

/// Where \p S runs (CChangeContext): in the innermost function around it; a
/// lambda's body in the lambda's call operator, unless the lambda is called
/// where it is made (calledInPlace), and a capture initializer where the
/// lambda is made; a member initializer of a constructor in the constructor,
/// a default member initializer in the constructors of its class, and the
/// initializer of a variable outside a function in none.
CChangeContext changeContextOf(const Stmt *S, ASTContext &Context) {
  CChangeContext Result;
  DynTypedNode Node = DynTypedNode::create(*S);
  // The call operator of a lambda whose body the walk came up through.
  const CXXMethodDecl *Body = nullptr;
  auto Found = [&](const Decl *Owner, const NamedDecl *Where, unsigned Kind,
                   const CXXRecordDecl *Makes) {
    if (Result.Owner) {
      Result.Where = Where;
      Result.WhereKind = 1;
      return;
    }
    Result.Owner = Owner;
    Result.Where = Where;
    Result.WhereKind = Kind;
    Result.Makes = Makes ? Makes->getCanonicalDecl() : nullptr;
  };
  for (int Depth = 0; Depth < 4096; ++Depth) {
    const auto Parents = instantiatedParents(Node, Context);
    if (Parents.empty())
      return Result;
    const DynTypedNode &Parent = Parents[0];
    if (const auto *Function = Parent.get<FunctionDecl>()) {
      const auto *Method = dyn_cast<CXXMethodDecl>(Function);
      if (Method && Method->getParent()->isLambda()) {
        Body = Node.get<Stmt>() == Method->getBody() ? Method : nullptr;
        Node = Parent;
        continue;
      }
      const bool Makes = isa_and_nonnull<CXXConstructorDecl>(Method) ||
                         isa_and_nonnull<CXXDestructorDecl>(Method);
      if (!Result.Owner)
        Result.Defaulted = Function->isDefaulted();
      Found(Function, diagnosticDecl(Function), 0,
            Makes ? Method->getParent() : nullptr);
      return Result;
    }
    if (const auto *Lambda = Parent.get<LambdaExpr>()) {
      const bool FromBody =
          (Body && Body->getParent()->getCanonicalDecl() ==
                       Lambda->getLambdaClass()->getCanonicalDecl()) ||
          Node.get<Stmt>() == Lambda->getBody();
      // Called where it is made, a coroutine lambda runs there only until it
      // first suspends. One that captures `*this` changes its own copy, not
      // the object around it.
      if (FromBody && !Result.Owner &&
          (!calledInPlace(Lambda, Context) ||
           afterFirstSuspension(Lambda, S, Context) ||
           llvm::any_of(Lambda->captures(), [](const LambdaCapture &Capture) {
             return Capture.capturesThis() &&
                    Capture.getCaptureKind() == LCK_StarThis;
           })))
        Result.Owner = Lambda->getCallOperator();
      Body = nullptr;
    } else if (const auto *Field = Parent.get<FieldDecl>()) {
      Found(Field, Field, 2, dyn_cast<CXXRecordDecl>(Field->getParent()));
      return Result;
    } else if (const auto *Variable = Parent.get<VarDecl>();
               Variable && !isa<ParmVarDecl>(Variable) &&
               !Variable->getParentFunctionOrMethod()) {
      Found(Variable, Variable, 2, nullptr);
      return Result;
    }
    Node = Parent;
  }
  return Result;
}

/// Whether \p Inner is \p Outer or part of it, as an operand of it.
bool isWithin(const Stmt *Inner, const Stmt *Outer,
                     ASTContext &Context) {
  DynTypedNode Node = DynTypedNode::create(*Inner);
  for (int Depth = 0; Inner && Depth < 64; ++Depth) {
    if (Node.get<Stmt>() == Outer)
      return true;
    const auto Parents = instantiatedParents(Node, Context);
    if (Parents.empty() || !Parents[0].get<Expr>())
      return false;
    Node = Parents[0];
  }
  return false;
}

/// Whether what a value of \p Type leads to is const: of a pointer what it
/// Whether \p Function is declared in Malterlib's namespace, NMib or one in
/// it, whose helpers the checks know by name.
static bool isInMalterlibNamespace(const FunctionDecl *Function) {
  for (const DeclContext *Context = Function->getDeclContext(); Context;
       Context = Context->getParent())
    if (const auto *Namespace = dyn_cast<NamespaceDecl>(Context);
        Namespace && Namespace->getIdentifier() &&
        Namespace->getName() == "NMib")
      return true;
  return false;
}

/// Whether \p Type is a handle to what it is obtained from, by what it is,
/// not by its name: a class that can be dereferenced, with an `operator*` or
/// an `operator->` of its own or of a base.
static bool isHandleType(QualType Type) {
  const auto *Record = Type.getNonReferenceType()->getAsCXXRecordDecl();
  if (!Record || !Record->hasDefinition())
    return false;
  llvm::SmallVector<const CXXRecordDecl *, 4> Work{Record->getDefinition()};
  llvm::SmallPtrSet<const CXXRecordDecl *, 8> Seen;
  for (int Step = 0; !Work.empty() && Step < 32; ++Step) {
    const CXXRecordDecl *Class = Work.pop_back_val();
    if (!Seen.insert(Class).second)
      continue;
    for (const CXXMethodDecl *Method : Class->methods())
      if (Method->getOverloadedOperator() == OO_Star &&
              Method->getNumParams() == 0 ||
          Method->getOverloadedOperator() == OO_Arrow)
        return true;
    for (const CXXBaseSpecifier &Base : Class->bases())
      if (const CXXRecordDecl *BaseClass = Base.getType()->getAsCXXRecordDecl();
          BaseClass && BaseClass->hasDefinition())
        Work.push_back(BaseClass->getDefinition());
  }
  return false;
}

/// points to, of an iterator what its `operator*` gives.
bool leadsToConstData(QualType Type, const ASTContext &Context) {
  Type = Type.getNonReferenceType();
  if (Type->isPointerType())
    return isConstData(Type->getPointeeType(), Context);
  const auto *Record = Type->getAsCXXRecordDecl();
  if (!Record || !Record->hasDefinition())
    return false;
  const DeclarationName Star =
      Context.DeclarationNames.getCXXOperatorName(OO_Star);
  const DeclarationName Arrow =
      Context.DeclarationNames.getCXXOperatorName(OO_Arrow);
  const DeclarationName Subscript =
      Context.DeclarationNames.getCXXOperatorName(OO_Subscript);
  // Over the whole class and its bases, whatever their order: each
  // `operator*`, `operator->` and `operator[]` gives what is const, and no
  // other member function that isn't const can change what it leads to, like
  // `f_Remove()`, but moving it on or assigning it.
  llvm::SmallVector<const CXXRecordDecl *, 4> Work{Record->getDefinition()};
  llvm::SmallPtrSet<const CXXRecordDecl *, 8> Seen;
  bool Any = false;
  bool AllConst = true;
  for (int Step = 0; !Work.empty() && Step < 32; ++Step) {
    const CXXRecordDecl *Class = Work.pop_back_val();
    if (!Seen.insert(Class).second)
      continue;
    for (const DeclarationName Name : {Star, Arrow, Subscript})
      for (const NamedDecl *Found : Class->lookup(Name)) {
        const auto *Method =
            dyn_cast<CXXMethodDecl>(Found->getUnderlyingDecl());
        if (!Method)
          continue;
        Any |= Name == Star;
        const QualType Result = Method->getReturnType();
        AllConst &= isConstData(Result, Context) ||
                    (Result->isPointerType() &&
                     isConstData(Result->getPointeeType(), Context));
      }
    for (const CXXMethodDecl *Method : Class->methods()) {
      if (Method->isConst() || Method->isStatic() ||
          isa<CXXConstructorDecl, CXXDestructorDecl, CXXConversionDecl>(
              Method) ||
          Method->isImplicit())
        continue;
      switch (Method->getOverloadedOperator()) {
      case OO_PlusPlus:
      case OO_MinusMinus:
      case OO_PlusEqual:
      case OO_MinusEqual:
      case OO_Equal:
      case OO_Star:
      case OO_Arrow:
      case OO_Subscript:
        continue;
      default:
        AllConst = false;
      }
    }
    for (const CXXBaseSpecifier &Base : Class->bases())
      if (const CXXRecordDecl *BaseClass = Base.getType()->getAsCXXRecordDecl();
          BaseClass && BaseClass->hasDefinition())
        Work.push_back(BaseClass->getDefinition());
  }
  return Any && AllConst && Work.empty();
}

/// Whether \p Value, a pointer or what a reference is bound to, can only be
/// null or an entry of \p Of, a member of the own object, proven step by
/// step: a call on it declared to give a pointer or a reference to one, `&
/// mp_Pool.f_InsertLast()`, or on a collection of the own object declared
/// `DMibActorEntriesOf` of it (givesEntryOfMember); what a pointer member of
/// the own object or a parameter declared so holds; of a local each value that
/// can reach the use (localValuesAt), of a capture what it is made with; a
/// cast that keeps the object; both values of a conditional. Anything else,
/// also what can't be told, isn't.
static bool madeEmpty(QualType Type, const FieldDecl *Of, ASTContext &Context,
                      int Depth);

/// Whether \p Init, what a part of an object given to a declaration
/// declared `DMibActorEntriesOf(Of)` is initialized with, holds only entries
/// of \p Of: a pointer that can point to one is one, or null; a part that is
/// an object holds only entries in turn; anything else holds none.
static bool heldOnlyEntries(const Expr *Init, const FieldDecl *Of,
                            ASTContext &Context, int Depth,
                            CObjectRoot Owner) {
  if (!Init || Depth > 32)
    return false;
  const QualType Type = Init->getType();
  if (Type->isPointerType()) {
    const QualType Pointee = Type->getPointeeType();
    if (!Pointee->isVoidType() &&
        !isElementTypeOf(Pointee, Of->getType(), Context))
      return true;
    return isEntryOf(Init, Of, Context, Depth + 1, Owner);
  }
  if (Type->isRecordType() || Type->isArrayType()) {
    const Expr *E = Init->IgnoreParens();
    if (const auto *Default = dyn_cast<CXXDefaultInitExpr>(E))
      E = Default->getExpr()->IgnoreParens();
    if (const auto *List = dyn_cast<InitListExpr>(E)) {
      const InitListExpr *Semantic =
          List->isSemanticForm() ? List : List->getSemanticForm();
      return Semantic &&
             llvm::all_of(Semantic->inits(), [&](const Expr *Each) {
               return heldOnlyEntries(Each, Of, Context, Depth + 1, Owner);
             });
    }
    if (isa<ImplicitValueInitExpr>(E))
      return madeEmpty(Type, Of, Context, Depth + 1);
    if (const auto *Construct = dyn_cast<CXXConstructExpr>(E);
        Construct && Construct->getNumArgs() == 0)
      return madeEmpty(Type, Of, Context, Depth + 1);
    return false;
  }
  return true;
}

/// Whether an object of \p Type made by its default constructor holds no
/// entries of \p Of: one that the user provides makes it empty, as a
/// collection's does (its body isn't read); one that isn't, by what the
/// declarations of its members and bases initialize them with.
static bool madeEmpty(QualType Type, const FieldDecl *Of, ASTContext &Context,
                      int Depth) {
  const auto *Record = Type->getAsCXXRecordDecl();
  if (!Record || Depth > 32)
    return Type->isScalarType();
  if (!Record->hasDefinition())
    return false;
  Record = Record->getDefinition();
  for (const CXXConstructorDecl *Constructor : Record->ctors())
    if (Constructor->isDefaultConstructor() && !Constructor->isDeleted() &&
        Constructor->isUserProvided())
      return true;
  for (const CXXBaseSpecifier &Base : Record->bases())
    if (!madeEmpty(Base.getType(), Of, Context, Depth + 1))
      return false;
  for (const FieldDecl *Field : Record->fields()) {
    if (const Expr *Init = Field->getInClassInitializer()) {
      if (!heldOnlyEntries(Init, Of, Context, Depth + 1, CObjectRoot{}))
        return false;
    } else if (Field->getType()->isRecordType() &&
               !madeEmpty(Field->getType(), Of, Context, Depth + 1))
      return false;
  }
  return true;
}

CObjectRoot objectRootOf(const Expr *Object, ASTContext &Context, int Depth) {
  if (!Object || Depth > 16 || Object->getType().isNull())
    return {};
  const Expr *E = Object->IgnoreParenImpCasts();
  // A pointer designates what it points to; `*p` and `&Object` the same.
  if (isa<CXXThisExpr>(E))
    return g_ThisObject;
  if (const auto *Unary = dyn_cast<UnaryOperator>(E);
      Unary && (Unary->getOpcode() == UO_Deref ||
                Unary->getOpcode() == UO_AddrOf))
    return objectRootOf(Unary->getSubExpr(), Context, Depth + 1);
  const auto *Ref = dyn_cast<DeclRefExpr>(E);
  const auto *Variable = Ref ? dyn_cast<VarDecl>(Ref->getDecl()) : nullptr;
  if (!Variable || !(Variable->hasLocalStorage() || Variable->isInitCapture()))
    return {};
  const QualType Type = Variable->getType();
  const bool Parameter = isa<ParmVarDecl>(Variable);
  // A local reference is bound once, to what its initializer designates.
  if (Type->isReferenceType())
    return Parameter || !Variable->getInit()
               ? CObjectRoot{Variable, false}
               : objectRootOf(Variable->getInit(), Context, Depth + 1);
  if (Type->isPointerType()) {
    // Pointed elsewhere, it can designate another.
    if (useClassifier(Context).changedAnywhere(Variable))
      return {};
    return Parameter || !Variable->getInit()
               ? CObjectRoot{Parameter ? Variable : nullptr, false}
               : objectRootOf(Variable->getInit(), Context, Depth + 1);
  }
  return {Variable, false};
}

bool isEntryOf(const Expr *Value, const FieldDecl *Of,
                      ASTContext &Context, int Depth, CObjectRoot Owner) {
  if (!Value || Depth > 32 || Value->getType().isNull() ||
      Value->isInstantiationDependent())
    return false;
  const Expr *E = Value->IgnoreParens();
  // What an annotated declaration is given itself, past what only wraps it.
  const bool Given = Depth == 0;
  for (int Steps = 0; Given && Steps < 8; ++Steps) {
    if (const auto *Full = dyn_cast<FullExpr>(E))
      E = Full->getSubExpr()->IgnoreParens();
    else if (const auto *Bind = dyn_cast<CXXBindTemporaryExpr>(E))
      E = Bind->getSubExpr()->IgnoreParens();
    else if (const auto *Temporary = dyn_cast<MaterializeTemporaryExpr>(E);
             Temporary && Temporary->getType()->isRecordType())
      E = Temporary->getSubExpr()->IgnoreParens();
    else
      break;
  }
  if (const auto *Full = dyn_cast<FullExpr>(E))
    return isEntryOf(Full->getSubExpr(), Of, Context, Depth + 1, Owner);
  // A temporary of a pointer holds the pointer it is made with; one of
  // anything else is a copy, not the entry.
  if (const auto *Temporary = dyn_cast<MaterializeTemporaryExpr>(E))
    return Temporary->getType()->isPointerType() &&
           isEntryOf(Temporary->getSubExpr(), Of, Context, Depth + 1, Owner);
  if (E->isNullPointerConstant(Context, Expr::NPC_ValueDependentIsNotNull))
    return true;
  // A pointer value-initialized, `CEntry *pEntry{}`, is null; a collection
  // made empty, what an annotated one is given itself (not a step to it),
  // holds none (madeEmpty); an aggregate holds what each of its pointers to
  // an entry is initialized with; a braced initializer of one value is that
  // value; a default member initializer is what it initializes with.
  if (isa<ImplicitValueInitExpr, CXXScalarValueInitExpr>(E))
    return E->getType()->isPointerType() ||
           (Given && E->getType()->isRecordType() &&
            madeEmpty(E->getType(), Of, Context, Depth + 1));
  if (const auto *List = dyn_cast<InitListExpr>(E)) {
    if (Given && E->getType()->isRecordType() && !List->isTransparent()) {
      const InitListExpr *Semantic =
          List->isSemanticForm() ? List : List->getSemanticForm();
      return Semantic &&
             llvm::all_of(Semantic->inits(), [&](const Expr *Init) {
               return heldOnlyEntries(Init, Of, Context, Depth + 1, Owner);
             });
    }
    if (List->getNumInits() == 0)
      return E->getType()->isPointerType() ||
             (Given && madeEmpty(E->getType(), Of, Context, Depth + 1));
    return List->getNumInits() == 1 && !E->getType()->isRecordType() &&
           isEntryOf(List->getInit(0), Of, Context, Depth + 1, Owner);
  }
  if (const auto *Construct = dyn_cast<CXXConstructExpr>(E);
      Given && Construct && Construct->getNumArgs() == 0 &&
      Construct->getConstructor() &&
      Construct->getConstructor()->isDefaultConstructor())
    return madeEmpty(E->getType(), Of, Context, Depth + 1);
  if (const auto *Default = dyn_cast<CXXDefaultInitExpr>(E))
    return isEntryOf(Default->getExpr(), Of, Context, Depth + 1, Owner);
  if (const auto *Default = dyn_cast<CXXDefaultArgExpr>(E))
    return isEntryOf(Default->getExpr(), Of, Context, Depth + 1, Owner);
  if (const auto *Cast = dyn_cast<CastExpr>(E)) {
    switch (Cast->getCastKind()) {
    case CK_NoOp:
    case CK_DerivedToBase:
    case CK_UncheckedDerivedToBase:
    case CK_LValueToRValue:
      if (isa<CXXReinterpretCastExpr>(Cast) || isa<BuiltinBitCastExpr>(Cast))
        return false;
      // Loaded, a pointer is the value in the slot; anything else is a copy.
      if (Cast->getCastKind() == CK_LValueToRValue &&
          !Cast->getType()->isPointerType())
        return false;
      return isEntryOf(Cast->getSubExpr(), Of, Context, Depth + 1, Owner);
    default:
      return false;
    }
  }
  if (const auto *Conditional = dyn_cast<AbstractConditionalOperator>(E)) {
    const llvm::SmallVector<const Expr *, 2> Arms = keptArms(Conditional);
    return !Arms.empty() && llvm::all_of(Arms, [&](const Expr *Arm) {
      return isEntryOf(Arm, Of, Context, Depth + 1, Owner);
    });
  }
  if (const auto *Comma = dyn_cast<BinaryOperator>(E);
      Comma && Comma->isCommaOp())
    return isEntryOf(Comma->getRHS(), Of, Context, Depth + 1, Owner);
  // The address of what a reference is bound to, and what a pointer points
  // to, are the same entry.
  // Not a pointer loaded through a pointer to where it is held, `*ppEntry`,
  // which can have been pointed elsewhere through it, nor the address of
  // that slot.
  if (const auto *Unary = dyn_cast<UnaryOperator>(E);
      Unary && (Unary->getOpcode() == UO_AddrOf ||
                Unary->getOpcode() == UO_Deref)) {
    if (Unary->getSubExpr()->getType()->isPointerType() &&
        Unary->getSubExpr()->getType()->getPointeeType()->isPointerType() &&
        Unary->getOpcode() == UO_Deref)
      return false;
    if (Unary->getOpcode() == UO_AddrOf &&
        Unary->getSubExpr()->getType()->isPointerType())
      return false;
    return isEntryOf(Unary->getSubExpr(), Of, Context, Depth + 1, Owner);
  }
  auto OfThis = [&](const Expr *Object) {
    return Object && objectRootOf(Object, Context) == Owner;
  };
  auto PointsToEntry = [&](QualType Type) {
    return entriesOfShape(Type, Of, Context) == EEntriesOfShape::Points;
  };
  // What a pointer member of the own object declared so holds.
  if (const auto *Member = dyn_cast<MemberExpr>(E)) {
    const auto *Field = dyn_cast<FieldDecl>(Member->getMemberDecl());
    return Field && entriesOf(Field) == Of && OfThis(Member->getBase()) &&
           PointsToEntry(Field->getType());
  }
  if (const auto *Ref = dyn_cast<DeclRefExpr>(E)) {
    CUseClassifier &Classifier = useClassifier(Context);
    // A parameter declared to point to one, unless the function makes it hold
    // something else (changedAnywhere).
    // Of a member function, of the object it runs on; what it is assigned
    // is verified where it is (checkEntriesOfParameterUse).
    if (const auto *Parameter = dyn_cast<ParmVarDecl>(Ref->getDecl()))
      return Owner.This && entriesOf(Parameter) == Of &&
             PointsToEntry(Parameter->getType());
    const auto *Local = dyn_cast<VarDecl>(Ref->getDecl());
    if (!Local || !(Local->hasLocalStorage() || Local->isInitCapture()))
      return false;
    // A reference to a pointer is to where it is held: what that holds here,
    // of a local held by value, as the flow tells at this use.
    if (Local->getType()->isReferenceType() &&
        Local->getType().getNonReferenceType()->isPointerType()) {
      const Expr *Slot = Local->getInit() ? Local->getInit()->IgnoreParens()
                                          : nullptr;
      for (const auto *Cast = dyn_cast_or_null<ImplicitCastExpr>(Slot);
           Cast && Cast->getCastKind() == CK_NoOp;
           Cast = dyn_cast<ImplicitCastExpr>(Slot))
        Slot = Cast->getSubExpr()->IgnoreParens();
      const auto *Held = dyn_cast_or_null<DeclRefExpr>(Slot);
      const auto *Variable =
          Held ? dyn_cast<VarDecl>(Held->getDecl()) : nullptr;
      if (Variable && Variable->hasLocalStorage() &&
          !Variable->getType()->isReferenceType() &&
          !isa<ParmVarDecl>(Variable)) {
        const std::optional<llvm::SmallVector<const Expr *, 4>> Values =
            localValuesAt(Variable, Ref);
        return Values && !Values->empty() &&
               llvm::all_of(*Values, [&](const Expr *Each) {
                 return isEntryOf(Each, Of, Context, Depth + 1, Owner);
               });
      }
      // A member or a parameter declared so, whose slot holds an entry.
      return isEntryOf(Slot, Of, Context, Depth + 1, Owner);
    }
    // Bound to an entry, or a capture made with a value that its lambda
    // doesn't change, `[pEntry = _pEntry]`, holds that value.
    if (Local->getType()->isReferenceType() ||
        (Local->isInitCapture() && !Classifier.changedAnywhere(Local)))
      return isEntryOf(Local->getInit(), Of, Context, Depth + 1, Owner);
    // Of a local held by value, only a pointer holds an entry; the address
    // of one that is an object is of the frame.
    if (Local->isInitCapture() || !Local->getType()->isPointerType())
      return false;
    const std::optional<llvm::SmallVector<const Expr *, 4>> Reaching =
        localValuesAt(Local, Ref);
    return Reaching && !Reaching->empty() &&
           llvm::all_of(*Reaching, [&](const Expr *Each) {
             return isEntryOf(Each, Of, Context, Depth + 1, Owner);
           });
  }
  // A call on the member, or on a collection declared to hold entries of it,
  // of the own object.
  if (const auto *Call = dyn_cast<CallExpr>(E)) {
    const Expr *Object = nullptr;
    if (const CMemberCall Member = memberCallOf(Call))
      Object = Member->getImplicitObjectArgument();
    else if (const auto *Operator = dyn_cast<CXXOperatorCallExpr>(Call);
             Operator && Operator->getNumArgs() >= 1 &&
             isa_and_nonnull<CXXMethodDecl>(Operator->getDirectCallee()))
      Object = Operator->getArg(0);
    // A member function of the own object declared to give an entry of the
    // member (DMibActorEntriesOf), by its declaration.
    if (const auto *Method =
            dyn_cast_or_null<CXXMethodDecl>(Call->getDirectCallee());
        Method && entriesOf(Method) == Of && OfThis(Object) &&
        entriesOfShape(Method->getReturnType(), Of, Context) ==
            EEntriesOfShape::Points)
      return true;
    // The members the object designates: through a local reference bound to
    // one, `auto &Pool = mp_Pool`, and each arm of a conditional.
    llvm::SmallVector<const FieldDecl *, 2> Fields;
    TCRecursive<bool(const Expr *, int)> Designated = [&](const Expr *Each,
                                                         int Steps) {
      if (!Each || Steps > 16)
        return false;
      Each = Each->IgnoreParenImpCasts();
      if (const auto *Conditional = dyn_cast<ConditionalOperator>(Each))
        return Designated(Conditional->getTrueExpr(), Steps + 1) &&
               Designated(Conditional->getFalseExpr(), Steps + 1);
      if (const auto *Ref = dyn_cast<DeclRefExpr>(Each))
        if (const auto *Local = dyn_cast<VarDecl>(Ref->getDecl());
            Local && Local->hasLocalStorage() && !isa<ParmVarDecl>(Local) &&
            Local->getType()->isReferenceType() && Local->getInit())
          return Designated(Local->getInit(), Steps + 1);
      const auto *Member = dyn_cast<MemberExpr>(Each);
      const auto *Field =
          Member ? dyn_cast<FieldDecl>(Member->getMemberDecl()) : nullptr;
      if (!Field || !OfThis(Member->getBase()))
        return false;
      Fields.push_back(Field);
      return true;
    };
    if (!Designated(Object, 0) || Fields.empty())
      return false;
    return llvm::all_of(Fields, [&](const FieldDecl *Field) {
      if (Field == Of)
        return givesEntryOfMember(Call, Of, Of, Context);
      return entriesOf(Field) == Of &&
             givesEntryOfMember(Call, Field, Of, Context);
    });
  }
  return false;
}

/// Whether \p Function, which takes its parameter \p iParameter by reference
/// to what isn't const, has a twin that takes it by reference to const: a
/// function of the same name in the same scope, that takes the same other
/// parameters, which the same call given what is const would call instead,
/// `begin(TCVector<t_CValue> const &)` of `begin(TCVector<t_CValue> &)`, also
/// of a function template.
static bool hasConstParameterTwin(const FunctionDecl *Function,
                                  unsigned iParameter,
                                  const ASTContext &Context,
                                  const CallExpr *Call = nullptr) {
  const FunctionTemplateDecl *Template = Function->getPrimaryTemplate();
  const FunctionDecl *Pattern =
      Template ? Template->getTemplatedDecl() : Function;
  if (isa<CXXMethodDecl>(Pattern) || iParameter >= Pattern->getNumParams())
    return false;
  const QualType Taken = Pattern->getParamDecl(iParameter)->getType();
  if (!Taken->isLValueReferenceType() ||
      Taken.getNonReferenceType().isConstQualified())
    return false;
  const QualType Wanted =
      Taken.getNonReferenceType().withConst().getCanonicalType();
  for (const NamedDecl *Found :
       Pattern->getDeclContext()->getRedeclContext()->lookup(
           Pattern->getDeclName())) {
    const FunctionDecl *Candidate = nullptr;
    if (const auto *OtherTemplate = dyn_cast<FunctionTemplateDecl>(Found)) {
      if (Template)
        Candidate = OtherTemplate->getTemplatedDecl();
    } else if (!Template)
      Candidate = dyn_cast<FunctionDecl>(Found);
    if (!Candidate || Candidate == Pattern ||
        Candidate->getNumParams() != Pattern->getNumParams())
      continue;
    // Callable where it is called: not deleted, not constrained where the
    // function isn't, and declared before the call.
    if (Candidate->isDeleted() ||
        (Candidate->getTrailingRequiresClause() &&
         !Pattern->getTrailingRequiresClause()) ||
        (Call && !Context.getSourceManager().isBeforeInTranslationUnit(
                     Candidate->getLocation(), Call->getBeginLoc())))
      continue;
    // The other parameters the same, except where the call gives another
    // member declared `DMibSetInConstructor`, which is const there too: one
    // overload must take all of them by reference to const.
    auto ConstToo = [&](unsigned iOther) {
      if (!Call || iOther >= Call->getNumArgs())
        return false;
      const Expr *Argument = Call->getArg(iOther)->IgnoreParenImpCasts();
      while (const auto *Member = dyn_cast<MemberExpr>(Argument)) {
        if (const auto *Field = dyn_cast<FieldDecl>(Member->getMemberDecl());
            Field && setInConstructor(Field))
          return true;
        Argument = Member->getBase()->IgnoreParenImpCasts();
      }
      return false;
    };
    bool Same = true;
    for (unsigned iOther = 0; Same && iOther < Candidate->getNumParams();
         ++iOther) {
      const QualType Type = Candidate->getParamDecl(iOther)->getType();
      const QualType Theirs = Pattern->getParamDecl(iOther)->getType();
      if (iOther == iParameter ||
          (ConstToo(iOther) && Theirs->isLValueReferenceType() &&
           !Theirs.getNonReferenceType().isConstQualified()))
        Same = Type->isLValueReferenceType() &&
               Context.hasSameType(
                   Type.getNonReferenceType(),
                   (iOther == iParameter
                        ? Wanted
                        : Theirs.getNonReferenceType().withConst())
                       .getCanonicalType());
      else
        Same = Context.hasSameType(Type, Theirs);
    }
    if (Same)
      return true;
  }
  return false;
}


const Stmt *CUseClassifier::countedChange(const Stmt *Change, CUse &Use,
                                           bool Escape) {
  // Not what never runs, like in a branch that is discarded or a constant
  // condition never takes.
  if (!Change || !runsWhereItIs(Change, Use.Context))
    return nullptr;
  // What is put in a member declared `DMibActorEntriesOf`, and what changes a
  // variable, is followed wherever it runs.
  if (Use.EntriesOf || Use.Slot || Use.StaticDecl)
    return Change;
  if (!Use.EntryContext)
    Use.EntryContext = changeContextOf(Use.Entry, Use.Context);
  const CChangeContext &Entry = *Use.EntryContext;
  // What a defaulted copy or move does to the members is the copy or move of
  // the whole object, which is told where it is called.
  if (Entry.Defaulted)
    return nullptr;
  // A constructor or the destructor of its class may change it on the object
  // it makes or ends, also through what is followed from there, where that
  // runs there too, not in a lambda that runs later; but not give a view of
  // it that isn't const to what outlives the call (Escape).
  // Only before the constructor first starts a coroutine of the object, or
  // gives `this` to what could (thisReleased): a coroutine that reads the
  // member then sees it settled.
  if (!Escape && Use.OnThis && Entry.Makes &&
      Entry.Makes == madeClassOf(Use.Field) &&
      (Change == Use.Entry ||
       changeContextOf(Change, Use.Context).Owner == Entry.Owner) &&
      !thisReleasedBefore(Change, Entry.Owner, Use.Context))
    return nullptr;
  return Change;
}

const Stmt *CUseClassifier::resultChange(const Expr *Result, CUse &Use,
                                          int Depth) {
  const QualType Type = Result->getType();
  // Of what holds entries, what a call gives is in an entry, which isn't
  // what it holds, unless it is where it holds a pointer to one: that slot,
  // classified by its uses, a load reading it, what is assigned to it
  // verified (S5).
  if (Use.EntriesOf) {
    if (Result->isGLValue() && Type->isPointerType() &&
        !Type.isConstQualified())
      return fixedChange(Result, /*Through=*/false, Use, Depth + 1);
    // An iterator or a pointer into where it holds them, given by value,
    // `*mp_Index.begin() = pEntry`, also of a loop over it.
    if (Result->isPRValue() &&
        ((Type->isPointerType() && Type->getPointeeType()->isPointerType() &&
          !Type->getPointeeType().isConstQualified()) ||
         (isHandleType(Type) && !leadsToConstData(Type, Use.Context))))
      return fixedChange(Result, /*Through=*/true, Use, Depth + 1);
    return nullptr;
  }
  if (Result->isGLValue())
    return fixedChange(Result, /*Through=*/false, Use, Depth + 1);
  if (Type->isPointerType() || isHandleType(Type))
    return fixedChange(Result, /*Through=*/true, Use, Depth + 1);
  if (!canReferBack(Type, Use.Context))
    return nullptr;
  // Another value that refers back into it, a proxy, a view or a handle:
  // what is done with it, as with what it refers to; a copy of it, or a
  // const member function of it, can write through it too.
  const bool WasProxy = Use.Proxy;
  Use.Proxy = true;
  const Stmt *Found = fixedChange(Result, /*Through=*/false, Use, Depth + 1);
  Use.Proxy = WasProxy;
  return Found;
}

bool CUseClassifier::closureEscapes(const LambdaExpr *Lambda,
                                     ASTContext &Context) {
  // Up through what gives the same closure.
  DynTypedNode Node = DynTypedNode::create(*Lambda);
  const Expr *Closure = Lambda;
  for (int Depth = 0; Depth < 16; ++Depth) {
    const auto Parents = instantiatedParents(Node, Context);
    if (Parents.empty())
      return true;
    const DynTypedNode &Parent = Parents[0];
    if (const auto *Up = Parent.get<Expr>();
        Up && isa<ParenExpr, ImplicitCastExpr, MaterializeTemporaryExpr,
                  CXXBindTemporaryExpr, ExprWithCleanups>(Up)) {
      Closure = Up;
      Node = Parent;
      continue;
    }
    // Called where it is made by name, `[&] { ... }.operator()()`.
    if (const auto *Member = Parent.get<MemberExpr>();
        Member && Member->getBase()->IgnoreParenImpCasts() ==
                      Closure->IgnoreParenImpCasts() &&
        isa_and_nonnull<CXXMethodDecl>(Member->getMemberDecl()) &&
        cast<CXXMethodDecl>(Member->getMemberDecl())->getOverloadedOperator() ==
            OO_Call)
      return !calledInPlace(Lambda, Context);
    if (const auto *Call = Parent.get<CallExpr>()) {
      if (calledInPlaceLambda(Call) && calledInPlace(Lambda, Context))
        return false;
      // Given to a function, by its declaration alone: one not declared to
      // keep it (DMibKeepsArgument) keeps nothing (Rule R), like a container
      // given a closure that makes its node; an unknown callee can.
      for (unsigned iArgument = 0; iArgument < Call->getNumArgs();
           ++iArgument)
        if (Call->getArg(iArgument) == Closure)
          return !Call->getDirectCallee() ||
                 keepsArgument(Call->getDirectCallee(),
                               iArgument - argumentShift(
                                               Call, Call->getDirectCallee()));
      return true;
    }
    // Held in a local that is only called.
    const auto *Local = Parent.get<VarDecl>();
    const auto *Function =
        Local && Local->hasLocalStorage() &&
                !Local->getType()->isReferenceType()
            ? dyn_cast_or_null<FunctionDecl>(Local->getParentFunctionOrMethod())
            : nullptr;
    if (!Function)
      return true;
    for (const DeclRefExpr *Use : referencesTo(Function, Local)) {
      const Expr *Called = nullptr;
      const DynTypedNode Above = parentOf(Use, Context, Called);
      const auto *Operator = Above.get<CXXOperatorCallExpr>();
      // Also called by name, `fRead.operator()()`.
      if (const auto *Member = Above.get<MemberExpr>();
          Member && isa_and_nonnull<CXXMethodDecl>(Member->getMemberDecl()) &&
          cast<CXXMethodDecl>(Member->getMemberDecl())
                  ->getOverloadedOperator() == OO_Call) {
        const Expr *Callee = nullptr;
        if (parentOf(Member, Context, Callee).get<CXXMemberCallExpr>())
          continue;
      }
      if (!Operator || Operator->getOperator() != OO_Call ||
          Operator->getNumArgs() < 1 || Operator->getArg(0) != Called)
        return true;
    }
    return false;
  }
  return true;
}

const LambdaExpr *CUseClassifier::capturingClosure(const DeclRefExpr *Ref,
                                                   const VarDecl *Variable,
                                                   ASTContext &Context,
                                                   bool &ByCopy) {
  ByCopy = false;
  if (!Ref->refersToEnclosingVariableOrCapture())
    return nullptr;
  // The outermost lambda between the use and the function of the variable
  // that captures it, and isn't called where it is made.
  const LambdaExpr *Found = nullptr;
  DynTypedNode Node = DynTypedNode::create(*Ref);
  for (int Depth = 0; Depth < 4096; ++Depth) {
    const auto Parents = instantiatedParents(Node, Context);
    if (Parents.empty())
      break;
    if (const auto *Lambda = Parents[0].get<LambdaExpr>())
      for (const LambdaCapture &Capture : Lambda->captures())
        if (Capture.capturesVariable() &&
            Capture.getCapturedVar() == Variable &&
            !calledInPlace(Lambda, Context)) {
          Found = Lambda;
          ByCopy = Capture.getCaptureKind() == LCK_ByCopy;
        }
    if (const auto *Function = Parents[0].get<FunctionDecl>();
        Function && Function == Variable->getParentFunctionOrMethod())
      break;
    Node = Parents[0];
  }
  return Found;
}

const Stmt *CUseClassifier::fixedAlias(const VarDecl *Variable,
                                        const Expr *Origin, bool Through,
                                        CUse &Use, int Depth) {
  ASTContext &Context = Use.Context;
  const auto *Function =
      dyn_cast_or_null<FunctionDecl>(Variable->getParentFunctionOrMethod());
  const QualType Type = Variable->getType();
  const bool Reference = Type->isReferenceType();
  // Kept somewhere that outlives the function, a static or global.
  if (!Function || !(Variable->hasLocalStorage() || Variable->isInitCapture()))
    return countedChange(Origin, Use, /*Escape=*/true);
  // Kept in a closure: what it does with it is followed, and the closure
  // given away is given it.
  if (Variable->isInitCapture()) {
    const LambdaExpr *Lambda = nullptr;
    DynTypedNode Node = DynTypedNode::create(*Origin);
    for (int Step = 0; !Lambda && Step < 8; ++Step) {
      const auto Above = instantiatedParents(Node, Context);
      if (Above.empty())
        break;
      Lambda = Above[0].get<LambdaExpr>();
      Node = Above[0];
    }
    if (Lambda && closureEscapes(Lambda, Context))
      return countedChange(Lambda, Use, /*Escape=*/true);
  }
  // A structured binding by reference, `auto &[Items, Count] = mp_State`:
  // what is done with each of its names, each the member it binds; one of a
  // `mutable` or a reference member isn't of it.
  if (const auto *Decomposition = dyn_cast<DecompositionDecl>(Variable)) {
    if (!Reference)
      return nullptr;
    for (const BindingDecl *Binding : Decomposition->bindings()) {
      const Expr *Bound = Binding->getBinding();
      if (const auto *Member = dyn_cast_or_null<MemberExpr>(
              Bound ? Bound->IgnoreParenImpCasts() : nullptr))
        if (const auto *Field = dyn_cast<FieldDecl>(Member->getMemberDecl());
            Field &&
            (Field->isMutable() || Field->getType()->isReferenceType()))
          continue;
      for (const DeclRefExpr *Ref : referencesTo(Function, Binding))
        if (const Stmt *Found =
                fixedChange(Ref, /*Through=*/false, Use, Depth + 1))
          return Found;
    }
    return nullptr;
  }
  // Declared as what isn't const, `int &rValue = m_Value` or `TCVector<int>::
  // CIterator iValue = m_Values.f_GetIterator()`, which a const member
  // wouldn't compile with; one deduced, `auto &`, is what is done with it.
  // A forwarding reference parameter is deduced by the call; any other
  // parameter is declared so. Of what holds entries or static storage, which
  // isn't verified as const, each alias is what is done with it.
  auto Forwarding = [&] {
    const auto *Parameter = dyn_cast<ParmVarDecl>(Variable);
    const auto *Owner = Parameter ? dyn_cast<FunctionDecl>(
                                        Parameter->getDeclContext())
                                  : nullptr;
    const FunctionDecl *Pattern =
        Owner ? Owner->getTemplateInstantiationPattern() : nullptr;
    if (!Pattern)
      return false;
    for (const ParmVarDecl *Each : Pattern->parameters()) {
      QualType PatternType = Each->getType();
      if (const auto *Expansion = PatternType->getAs<PackExpansionType>())
        PatternType = Expansion->getPattern();
      const auto *Rvalue = PatternType->getAs<RValueReferenceType>();
      if ((Each->isParameterPack() ||
           Each->getFunctionScopeIndex() ==
               Parameter->getFunctionScopeIndex()) &&
          Rvalue && Rvalue->getPointeeType()->getAs<TemplateTypeParmType>())
        return true;
    }
    return false;
  };
  const bool Deduced =
      Type->getContainedDeducedType() != nullptr || Forwarding();
  const QualType Held = Type.getNonReferenceType();
  // Exempt where it is made, as in a constructor of its class, what it is
  // then given is followed through its uses still, which can give it away.
  if (!Deduced && !Use.EntriesOf && !Use.StaticDecl) {
    if (Reference && !Through && !isConstData(Held, Context))
      if (const Stmt *Found = countedChange(Origin, Use, /*Escape=*/false))
        return Found;
    if (Through && (Held->isPointerType() || isHandleType(Held)) &&
        !leadsToConstData(Held, Context))
      if (const Stmt *Found = countedChange(Origin, Use, /*Escape=*/false))
        return Found;
  }
  // A copy that refers to nothing of it is its own.
  if (!Reference && !Through && !canReferBack(Held, Context))
    return nullptr;
  if (!Use.Followed.insert({Variable, Origin}).second)
    return nullptr;
  // Each use, also in the lambdas it makes; of a pointer or an iterator each
  // that the value can reach (localValuesAt), each that can't be told too.
  for (const DeclRefExpr *Ref : referencesTo(Function, Variable)) {
    // In a closure that copies it, what it held where the closure was made.
    bool ByCopy = false;
    const LambdaExpr *Lambda = capturingClosure(Ref, Variable, Context, ByCopy);
    const Stmt *At = ByCopy ? static_cast<const Stmt *>(Lambda) : Ref;
    // Of a capture, every use: the flow doesn't tell what it holds.
    if (Through && !Reference && !Variable->isInitCapture())
      if (const std::optional<llvm::SmallVector<const Expr *, 4>> Values =
              localValuesAt(Variable, At)) {
        const bool Reaches = llvm::any_of(*Values, [&](const Expr *Value) {
          return isWithin(Value, Origin, Context) ||
                 isWithin(Origin, Value, Context);
        });
        if (!Reaches)
          continue;
      }
    // Used in a closure that is given away, which keeps it.
    if (Lambda && closureEscapes(Lambda, Context))
      if (const Stmt *Found = countedChange(Lambda, Use, /*Escape=*/true))
        return Found;
    if (const Stmt *Found = fixedChange(Ref, Through, Use, Depth + 1))
      return Found;
  }
  return nullptr;
}

static bool canKeep(const FunctionDecl *Callee, const ParmVarDecl *Parameter);

const Stmt *CUseClassifier::fixedCall(const CallExpr *Call, const Expr *E,
                                       bool Through, CUse &Use,
                                       int Depth) {
  auto Change = [&](const Stmt *At) {
    return countedChange(At, Use, /*Escape=*/false);
  };
  const FunctionDecl *Callee = Call->getDirectCallee();
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
  const auto *Operator = dyn_cast<CXXOperatorCallExpr>(Call);
  const bool MemberOperator = Operator && Method && !Method->isStatic() &&
                              !Method->isExplicitObjectMemberFunction();
  // Compared by an operator that isn't a member and takes it by value or by
  // reference to const, `iA != iB`, which reads it; one that takes what isn't
  // const, or a member operator, is told as any call is.
  if (Operator && !Method)
    switch (Operator->getOperator()) {
    case OO_EqualEqual:
    case OO_ExclaimEqual:
    case OO_Less:
    case OO_LessEqual:
    case OO_Greater:
    case OO_GreaterEqual:
    case OO_Spaceship:
      // Not given a pointer to it, by value, `int **`, which can write
      // through.
      if (const ParmVarDecl *Compared = parameterOfArgument(Call, Callee, E);
          Compared && !Through &&
          (!Compared->getType()->isReferenceType() ||
                       Compared->getType()
                           .getNonReferenceType()
                           .isConstQualified()))
        return nullptr;
      break;
    default:
      break;
    }
  // Called on it, as the receiver of a member function or operator, also
  // by an explicit object parameter (receiverOf).
  const CReceiver Receiver = receiverOf(Call, Callee);
  if (Method && !Receiver.bStatic && Receiver.Object == E && Operator) {
    if (!Through)
      return fixedMethod(Call, Method, Use, Depth);
    // Of an iterator: what `*`, `->` and `[]` give is what it leads to;
    // moved on, it still leads there; compared, or pointed elsewhere, it
    // changes nothing.
    switch (Operator->getOperator()) {
    // What `*` and `[]` designate is of it, as `*pValue` is: a pointer held
    // there is the slot itself, `*iEntry = pEntry`.
    case OO_Star:
    case OO_Subscript:
      if (Operator->isGLValue())
        return fixedChange(Operator, /*Through=*/false, Use, Depth + 1);
      [[fallthrough]];
    case OO_Arrow:
    case OO_Plus:
    case OO_Minus:
    // Moved on, `++iValue` designates it again and `iValue++` gives a copy:
    // either still leads into it.
    case OO_PlusPlus:
    case OO_MinusMinus:
    case OO_PlusEqual:
    case OO_MinusEqual:
      if (isHandleType(Operator->getType().getNonReferenceType()) ||
          Operator->getType()->isPointerType())
        return fixedChange(Operator, /*Through=*/true, Use, Depth + 1);
      return resultChange(Operator, Use, Depth);
    case OO_EqualEqual:
    case OO_ExclaimEqual:
    case OO_Less:
    case OO_LessEqual:
    case OO_Greater:
    case OO_GreaterEqual:
    case OO_Spaceship:
    case OO_Exclaim:
      return Method->isConst() ? nullptr : Change(Operator);
    case OO_Equal:
      return nullptr;
    default:
      return Change(Operator);
    }
  }
  // A member function of a handle, `iValue.f_Remove()`, judged as one of
  // the data: const, or with a callable const twin, as what it gives is
  // used; any other, `f_Next()` too, a change.
  if (Method && !Receiver.bStatic && Receiver.Object == E && Through &&
      !Operator && !isa<CXXDestructorDecl>(Method)) {
    if (Method->isConst() || hasConstTwin(Method, Use.Context, E))
      return resultChange(Call, Use, Depth);
    return Change(Call);
  }
  // Its address, `std::addressof(m_Value)`.
  if (!Through && Callee && Call->getNumArgs() == 1 && Call->getArg(0) == E &&
      (Callee->getBuiltinID() == Builtin::BI__builtin_addressof ||
       (Callee->isInStdNamespace() && Callee->getIdentifier() &&
        identifierTextOf(Callee) == "addressof")))
    return fixedChange(Call, /*Through=*/true, Use, Depth + 1);
  // An iterator moved on by the standard library, `std::advance(iValue, 1)`,
  // `std::next(iValue)`, which still leads into it, or measured; or by a
  // free operator that gives one of its type, `iValue + 1`.
  if (Through && Callee && Call->getNumArgs() >= 1 && Call->getArg(0) == E) {
    if (Callee->isInStdNamespace() && Callee->getIdentifier()) {
      const StringRef Name = Callee->getName();
      if (Name == "advance" || Name == "distance")
        return nullptr;
      if (Name == "next" || Name == "prev")
        return fixedChange(Call, /*Through=*/true, Use, Depth + 1);
    }
    if (Operator && !Method &&
        (Operator->getOperator() == OO_Plus ||
         Operator->getOperator() == OO_Minus) &&
        Use.Context.hasSameUnqualifiedType(
            Call->getType().getNonReferenceType(),
            E->getType().getNonReferenceType()))
      return fixedChange(Call, /*Through=*/true, Use, Depth + 1);
  }
  // Moved or forwarded, it is what is given: by the standard library's, as
  // clang knows them, or Malterlib's by name, a free function of NMib, never
  // by reading a body, nor a member function named so, `COther::move`.
  if (Call->getNumArgs() >= 1 && Call->getArg(0) == E &&
      givesItsArgument(Call) && Callee &&
      (Callee->isInStdNamespace() || Callee->getBuiltinID() ||
       isAddressOfCall(Call) ||
       (!isa<CXXMethodDecl>(Callee) && isInMalterlibNamespace(Callee))))
    return fixedChange(Call, Through, Use, Depth + 1);
  // An iterator pointed at it, `iItem = mp_Items.begin()`: kept in a local,
  // followed, and what the assignment gives too.
  if (Through && Operator && Operator->getOperator() == OO_Equal &&
      Operator->getNumArgs() == 2 && Operator->getArg(1) == E) {
    const auto *Target =
        dyn_cast<DeclRefExpr>(Operator->getArg(0)->IgnoreParenImpCasts());
    const auto *Local = Target ? dyn_cast<VarDecl>(Target->getDecl()) : nullptr;
    // Stored through a reference, where it is bound: a local held by value
    // it names is followed; anything else, a parameter, a member, gets it.
    if (Local && Local->getType()->isReferenceType()) {
      const auto *Bound =
          Local->getInit() && !isa<ParmVarDecl>(Local)
              ? dyn_cast<DeclRefExpr>(Local->getInit()->IgnoreParenImpCasts())
              : nullptr;
      const auto *Referent =
          Bound ? dyn_cast<VarDecl>(Bound->getDecl()) : nullptr;
      Local = Referent && Referent->hasLocalStorage() &&
                      !Referent->getType()->isReferenceType()
                  ? Referent
                  : nullptr;
    }
    if (!Local)
      return countedChange(Operator, Use, /*Escape=*/true);
    if (const Stmt *Found = fixedAlias(Local, E, Through, Use, Depth))
      return Found;
    return resultChange(Operator, Use, Depth);
  }
  // The receiver of a named call of a member function with an explicit
  // object parameter, which the classifier of a member call tells.
  if (Method && !Receiver.bStatic && Receiver.Object == E && !Through)
    return fixedMethod(Call, Method, Use, Depth);
  // Given as an argument: what its parameter can do with it (the one
  // mapping, parameterOfArgument).
  unsigned iArgument = 0;
  while (iArgument < Call->getNumArgs() && Call->getArg(iArgument) != E)
    ++iArgument;
  if (iArgument == Call->getNumArgs())
    return nullptr;
  QualType Parameter;
  // Of an actor call, the parameter of the member function it runs, which
  // it is copied into (the binder of actor calls).
  const ParmVarDecl *Bound = nullptr;
  llvm::SmallVector<const Expr *, 4> ActorArguments;
  const FunctionDecl *Target = bindActorCallArguments(Call, ActorArguments);
  const auto ActorArgument = llvm::find(ActorArguments, E);
  if (Target && ActorArgument != ActorArguments.end())
    Parameter =
        Target->getParamDecl(ActorArgument - ActorArguments.begin())->getType();
  else if ((Bound = parameterOfArgument(Call, Callee, E)))
    Parameter = Bound->getType();
  else if (const auto *Prototype =
               Call->getCallee()
                   ->getType()
                   ->getPointeeOrArrayElementType()
                   ->getAs<FunctionProtoType>();
           Prototype && iArgument < Prototype->getNumParams())
    Parameter = Prototype->getParamType(iArgument);
  if (Parameter.isNull())
    return E->isGLValue() || Through ? Change(Call) : nullptr;
  // By reference to what isn't const to a function with a twin that takes it
  // by reference to const, as long as what it gives is used only so.
  // Not of whether a variable can hold something else (Slot), which the
  // overload chosen, not its twin, tells.
  // Nor of what may flow into a declaration (StaticDecl): a twin taking the
  // pointer by reference to const can still give it what it points to.
  if (!Through && Callee && Bound && !MemberOperator && !Use.EntriesOf &&
      !Use.Slot && !Use.StaticDecl &&
      Parameter->isLValueReferenceType() &&
      !isConstData(Parameter, Use.Context) &&
      hasConstParameterTwin(Callee, Bound->getFunctionScopeIndex(),
                            Use.Context, Call))
    return resultChange(Call, Use, Depth);
  return fixedParameter(Parameter, Call, Through, Use,
                        canKeep(Callee, Bound));
}

/// Whether \p Callee can keep what its parameter \p Parameter is given past
/// the call, by its declaration alone (DMibKeepsArgument), never its body:
/// one not declared so keeps nothing (Rule R); an unknown callee can.
static bool canKeep(const FunctionDecl *Callee, const ParmVarDecl *Parameter) {
  if (!Callee || !Parameter)
    return true;
  return keepsArgument(Callee, Parameter->getFunctionScopeIndex());
}

const Stmt *CUseClassifier::fixedParameter(QualType Parameter,
                                            const Expr *Site, bool Through,
                                            CUse &Use, bool Keeps) {
  ASTContext &Context = Use.Context;
  // By reference to what isn't const, what it can change; to a pointer or an
  // iterator, also what it leads to.
  if (Parameter->isReferenceType()) {
    const QualType Referred = Parameter.getNonReferenceType();
    if (!isConstData(Referred, Context))
      return countedChange(Site, Use, /*Escape=*/Keeps);
    if (Through && (Referred->isPointerType() || isHandleType(Referred)) &&
        !leadsToConstData(Referred, Context))
      return countedChange(Site, Use, /*Escape=*/Keeps);
    return nullptr;
  }
  // A copy of a proxy, a view or a handle that refers back into it, given
  // to be changed or kept, writes through or keeps it all the same.
  if (Use.Proxy && !isConstData(Parameter, Context) &&
      canReferBack(Parameter, Context))
    return countedChange(Site, Use, /*Escape=*/Keeps);
  if (!Through)
    return nullptr;
  // A pointer or an iterator to what isn't const, what can change through it.
  if (Parameter->isPointerType() || isHandleType(Parameter))
    return leadsToConstData(Parameter, Context)
               ? nullptr
               : countedChange(Site, Use, /*Escape=*/Keeps);
  return canReferBack(Parameter, Context)
             ? countedChange(Site, Use, /*Escape=*/Keeps)
             : nullptr;
}

const Stmt *CUseClassifier::fixedMethod(const CallExpr *Call,
                                         const CXXMethodDecl *Method,
                                         CUse &Use, int Depth) {
  // A const member function is valid on what is const. Ending it isn't
  // followed, as for a const member.
  // Of what holds entries, a const one of a class with `mutable` members
  // can change what it holds: told as one that isn't const.
  // So is one that gives a slot that isn't const, a view's `operator[]`.
  const QualType Gives = Method->getReturnType();
  // So is one that gives a pointer to a slot that isn't const, `T **f_Data()
  // const`, or an iterator or a handle, which can lead to one.
  auto WritableSlot = [&](QualType Type) {
    return Type->isPointerType() && Type->getPointeeType()->isPointerType() &&
           !Type->getPointeeType().isConstQualified();
  };
  const bool ConstOnly =
      Method->isConst() &&
      !(Use.EntriesOf &&
        (llvm::any_of(Method->getParent()->fields(),
                      [](const FieldDecl *Field) { return Field->isMutable(); }) ||
         (Gives->isReferenceType() &&
          Gives.getNonReferenceType()->isPointerType() &&
          !Gives.getNonReferenceType().isConstQualified()) ||
         WritableSlot(Gives) ||
         (!Gives->isReferenceType() && Gives->getAsCXXRecordDecl() &&
          isHandleType(Gives))));
  if (ConstOnly && Use.Proxy && !Method->isStatic() &&
      !isa<CXXConversionDecl>(Method))
    return countedChange(Call, Use, /*Escape=*/false);
  if (Method->isStatic() || ConstOnly || isa<CXXDestructorDecl>(Method))
    return nullptr;
  if (Use.EntriesOf)
    return entriesGiven(Call, Method, Use, Depth);
  // One with an explicit object parameter that is const or a copy.
  if (Method->isExplicitObjectMemberFunction() &&
      Method->getNumParams() >= 1) {
    const QualType Object = Method->getParamDecl(0)->getType();
    if (!Object->isReferenceType() || isConstData(Object, Use.Context))
      return nullptr;
  }
  // One that isn't const, when a const twin of it is, as long as what it
  // gives is used only so.
  const Expr *Receiver = nullptr;
  if (const CMemberCall Member = memberCallOf(Call))
    Receiver = Member->getImplicitObjectArgument();
  else if (const auto *Operator = dyn_cast<CXXOperatorCallExpr>(Call);
           Operator && Operator->getNumArgs() >= 1)
    Receiver = Operator->getArg(0);
  if (const CXXMethodDecl *Twin = constTwinOf(Method, Use.Context, Receiver)) {
    // What the twin gives tells what the call gives what is const: a value,
    // or the same view as the function, `int *f_Data() const`, leaves the
    // member nothing to change through it.
    const QualType TwinGives = Twin->getReturnType();
    if (!Use.Proxy && !Use.StaticDecl && !TwinGives->isReferenceType() &&
        !TwinGives->getAsCXXRecordDecl()) {
      // The same pointer, which const doesn't reach through.
      if (Use.Context.hasSameType(TwinGives, Gives))
        return nullptr;
      // A proxy where the twin gives a value, `std::bitset`'s `operator[]`:
      // what is valid on the value, a const operator of the proxy that gives
      // no view, `~mp_Bits[0]`, or a conversion of it, reads; a named member
      // function isn't valid on it.
      if (!TwinGives->isPointerType() && Gives->getAsCXXRecordDecl() &&
          !Gives->isReferenceType()) {
        const Stmt *Above = Call;
        for (int Steps = 0; Steps < 8; ++Steps) {
          const auto Parents = instantiatedParents(*Above, Use.Context);
          if (Parents.empty() ||
              !(Parents[0].get<MaterializeTemporaryExpr>() ||
                Parents[0].get<CXXBindTemporaryExpr>() ||
                Parents[0].get<ImplicitCastExpr>() ||
                Parents[0].get<ParenExpr>()))
            break;
          Above = Parents[0].get<Stmt>();
        }
        const CXXMethodDecl *Applied = nullptr;
        if (const auto Parents = instantiatedParents(*Above, Use.Context);
            !Parents.empty()) {
          if (const auto *Member = Parents[0].get<MemberExpr>()) {
            if (const auto Calls = instantiatedParents(*Member, Use.Context);
                !Calls.empty())
              if (const auto *Applying = Calls[0].get<CXXMemberCallExpr>();
                  Applying && Applying->getCallee()->IgnoreParens() == Member)
                Applied = Applying->getMethodDecl();
          } else if (const auto *Operator =
                         Parents[0].get<CXXOperatorCallExpr>();
                     Operator && Operator->getNumArgs() >= 1 &&
                     Operator->getArg(0) == Above)
            Applied = dyn_cast_or_null<CXXMethodDecl>(
                Operator->getDirectCallee());
        }
        const QualType AppliedGives =
            Applied ? Applied->getReturnType() : QualType();
        if (Applied && Applied->isConst() &&
            (Applied->isOverloadedOperator() ||
             isa<CXXConversionDecl>(Applied)) &&
            !AppliedGives->isVoidType() && !AppliedGives->isReferenceType() &&
            !AppliedGives->isPointerType() &&
            !AppliedGives->getAsCXXRecordDecl())
          return nullptr;
      }
    }
    return resultChange(Call, Use, Depth);
  }
  return countedChange(Call, Use, /*Escape=*/false);
}

/// Whether what \p Function gives, by its declaration, is a coroutine's
/// return type: a class with a `promise_type`, or a template that
/// `std::coroutine_traits` is specialized for, like Malterlib's futures.
static bool returnsCoroutineType(const FunctionDecl *Function,
                                 ASTContext &Context) {
  const auto *Gives = Function->getReturnType()->getAsCXXRecordDecl();
  if (!Gives || !Gives->hasDefinition())
    return false;
  if (!Gives->getDefinition()
           ->lookup(&Context.Idents.get("promise_type"))
           .empty())
    return true;
  const auto *Specialization = dyn_cast<ClassTemplateSpecializationDecl>(Gives);
  if (!Specialization)
    return false;
  const ClassTemplateDecl *Template = Specialization->getSpecializedTemplate();
  for (const Decl *Each : Context.getTranslationUnitDecl()->decls()) {
    const auto *Namespace = dyn_cast<NamespaceDecl>(Each);
    if (!Namespace || !Namespace->getIdentifier() ||
        Namespace->getName() != "std")
      continue;
    for (const NamedDecl *Found :
         Namespace->lookup(&Context.Idents.get("coroutine_traits"))) {
      const auto *Traits = dyn_cast<ClassTemplateDecl>(Found);
      if (!Traits)
        continue;
      llvm::SmallVector<ClassTemplatePartialSpecializationDecl *, 4> Partials;
      const_cast<ClassTemplateDecl *>(Traits)->getPartialSpecializations(
          Partials);
      for (const ClassTemplatePartialSpecializationDecl *Partial : Partials) {
        const TemplateArgumentList &Arguments = Partial->getTemplateArgs();
        if (Arguments.size() < 1 ||
            Arguments[0].getKind() != TemplateArgument::Type)
          continue;
        if (const auto *Named = Arguments[0]
                                    .getAsType()
                                    ->getAs<TemplateSpecializationType>())
          if (const TemplateDecl *Of =
                  Named->getTemplateName().getAsTemplateDecl();
              Of && Of->getCanonicalDecl() == Template->getCanonicalDecl())
            return true;
      }
    }
  }
  return false;
}

bool thisReleasedBefore(const Stmt *Change, const Decl *Owner,
                        ASTContext &Context) {
  const auto *Constructor = dyn_cast_or_null<CXXConstructorDecl>(Owner);
  const auto *Body =
      Constructor ? dyn_cast_or_null<CompoundStmt>(Constructor->getBody())
                  : nullptr;
  if (!Body)
    return false;
  const CXXRecordDecl *Class = Constructor->getParent();
  // Whether a statement starts a coroutine of the object, a member function
  // of its class or a base that is one by its declaration, called on it
  // (also `(*this).`, or through a local reference or pointer to it), or
  // gives `this` to anything but a member access or such a call.
  auto Releases = [&](const Stmt *Statement) {
    bool Found = false;
    TCRecursive<void(const Stmt *)> Visit = [&](const Stmt *S) {
      if (!S || Found)
        return;
      if (const auto *Call = dyn_cast<CXXMemberCallExpr>(S))
        if (const CXXMethodDecl *Method = Call->getMethodDecl();
            Method &&
            objectRootOf(Call->getImplicitObjectArgument(), Context) ==
                g_ThisObject &&
            (Method->getParent()->getCanonicalDecl() ==
                 Class->getCanonicalDecl() ||
             Class->isDerivedFrom(Method->getParent()))) {
          // A coroutine by its declaration: what it gives can be a
          // coroutine's (returnsCoroutineType), like a `TCFuture`.
          if (returnsCoroutineType(Method, Context)) {
            Found = true;
            return;
          }
        }
      // `this` given as an argument, `fg_Register(this)`, made into an
      // object, returned or thrown; not accessed, `this->m_Value`, aliased in
      // a local the classifier follows, `auto *pSelf = this`, nor captured
      // (told below by the lambda).
      if (const auto *This = dyn_cast<CXXThisExpr>(S)) {
        DynTypedNode Node = DynTypedNode::create(*This);
        const Expr *Child = This;
        for (int Step = 0; Step < 8; ++Step) {
          const auto Parents = instantiatedParents(Node, Context);
          if (Parents.empty())
            break;
          const auto *Up = Parents[0].get<Expr>();
          if (Up && (isa<ImplicitCastExpr, ParenExpr>(Up) ||
                     (isa<UnaryOperator>(Up) &&
                      cast<UnaryOperator>(Up)->getOpcode() == UO_Deref))) {
            Child = Up;
            Node = Parents[0];
            continue;
          }
          if (const auto *Call = Parents[0].get<CallExpr>();
              Call && llvm::is_contained(Call->arguments(), Child))
            Found = true;
          else if (Parents[0].get<CXXConstructExpr>() ||
                   Parents[0].get<ReturnStmt>() ||
                   Parents[0].get<CXXThrowExpr>() ||
                   Parents[0].get<InitListExpr>())
            Found = true;
          else if (const auto *Assign = Parents[0].get<BinaryOperator>();
                   Assign && Assign->isAssignmentOp() &&
                   Assign->getRHS()->IgnoreParenImpCasts() ==
                       Child->IgnoreParenImpCasts())
            Found = true;
          break;
        }
        if (Found)
          return;
      }
      // A lambda that captures it and runs later, or a coroutine one called
      // where it is made, which can go on after it suspends; one that runs
      // there is part of the constructor.
      if (const auto *Lambda = dyn_cast<LambdaExpr>(S)) {
        const bool CapturesThis =
            llvm::any_of(Lambda->captures(), [](const LambdaCapture &Each) {
              return Each.capturesThis() ||
                     Each.getCaptureKind() == LCK_ByRef;
            }) ||
            Lambda->getCaptureDefault() != LCD_None;
        const CXXMethodDecl *Operator = Lambda->getCallOperator();
        const bool Coroutine =
            Operator && isa_and_nonnull<CoroutineBodyStmt>(Operator->getBody());
        if (CapturesThis && (!calledInPlace(Lambda, Context) || Coroutine)) {
          Found = true;
          return;
        }
      }
      for (const Stmt *Child : S->children())
        Visit(Child);
    };
    Visit(Statement);
    return Found;
  };
  // The statement of the body the change is in, found up its parents; in a
  // lambda in it, the part of a coroutine lambda before its first suspension
  // runs there (afterFirstSuspension tells the rest), so only what comes
  // before that statement counts; else also a release in it.
  const Stmt *Holding = nullptr;
  bool InLambda = false;
  DynTypedNode Node = DynTypedNode::create(*Change);
  for (int Depth = 0; Depth < 512 && !Holding; ++Depth) {
    const auto Parents = instantiatedParents(Node, Context);
    if (Parents.empty())
      break;
    if (Parents[0].get<LambdaExpr>())
      InLambda = true;
    if (const auto *Method = Parents[0].get<CXXMethodDecl>();
        Method && Method->getParent()->isLambda())
      InLambda = true;
    if (Parents[0].get<CompoundStmt>() == Body)
      Holding = Node.get<Stmt>();
    Node = Parents[0];
  }
  if (!Holding)
    return false;
  // The member initializers run before the body.
  for (const CXXCtorInitializer *Initializer : Constructor->inits())
    if (Initializer->getInit() && Releases(Initializer->getInit()))
      return true;
  for (const Stmt *Statement : Body->body()) {
    if (Statement == Holding)
      return !InLambda && Releases(Statement);
    if (Releases(Statement))
      return true;
  }
  return false;
}

const Stmt *CUseClassifier::fixedChange(const Expr *E, bool Through,
                                         CUse &Use, int Depth) {
  ASTContext &Context = Use.Context;
  // Past as deep as is followed, what is done with it can't be told.
  if (Depth > 64)
    return countedChange(E, Use, /*Escape=*/false);
  if (stackNearlyExhausted())
    return withStack([&] { return fixedChange(E, Through, Use, Depth); });
  // Seen as const, it is verified as a const member is, by the compiler: a
  // cast that takes the const away isn't followed.
  // Not of what holds entries with `mutable` storage, which a const member
  // function can put in.
  auto HasMutable = [](QualType Type) {
    const auto *Record = Type.getNonReferenceType()->getAsCXXRecordDecl();
    return Record && Record->hasDefinition() &&
           llvm::any_of(Record->getDefinition()->fields(),
                        [](const FieldDecl *Field) {
                          return Field->isMutable();
                        });
  };
  if ((Through ? leadsToConstData(E->getType(), Context)
               : isConstData(E->getType(), Context)) &&
      !(Use.EntriesOf && !Through && HasMutable(E->getType())) &&
      !(Use.Proxy && E->getType()->isRecordType()) &&
      // Nor where a const member function of it can give a slot or an
      // iterator that isn't const, `T **f_Data() const` (fixedMethod).
      !(Use.EntriesOf && !Through && E->getType()->isRecordType()))
    return nullptr;
  auto Change = [&](const Stmt *At) {
    return countedChange(At, Use, /*Escape=*/false);
  };
  auto Escape = [&](const Stmt *At) {
    return countedChange(At, Use, /*Escape=*/true);
  };
  auto Next = [&](const Expr *Up, bool UpThrough) {
    return fixedChange(Up, UpThrough, Use, Depth + 1);
  };
  // Where it is used can't be found: what is done with it can't be told.
  const auto Parents = instantiatedParents(DynTypedNode::create(*E), Context);
  if (Parents.empty())
    return Change(E);
  // Of a braced list, what its semantic form converts the element with, a
  // load or a construction, not the list as written.
  DynTypedNode Parent = Parents[0];
  // Of a default member initializer, the member it initializes, not a
  // constructor's use of it (CXXDefaultInitExpr), which can come first.
  for (const DynTypedNode &Each : Parents)
    if (Each.get<FieldDecl>()) {
      Parent = Each;
      break;
    }
  // Of a node with more than one parent, the conversion of it, like the load
  // of what a return in C++23 moves implicitly, over the return itself.
  for (const DynTypedNode &Each : Parents)
    if (const auto *Cast = Each.get<ImplicitCastExpr>();
        Cast && Cast->getSubExpr() == E) {
      Parent = Each;
      break;
    }
  if (const auto *List = Parent.get<InitListExpr>();
      List && !llvm::is_contained(List->inits(), E)) {
    const InitListExpr *Semantic =
        List->getSemanticForm() ? List->getSemanticForm() : List;
    for (const Expr *Init : Semantic->inits()) {
      if (!Init || Init->IgnoreImplicit() != E->IgnoreImplicit())
        continue;
      const Stmt *Down = Init;
      for (int Step = 0; Down && Down != E && Step < 16; ++Step) {
        const Stmt *Child =
            Down->child_begin() != Down->child_end() ? *Down->child_begin()
                                                     : nullptr;
        if (Child == E) {
          Parent = DynTypedNode::create(*Down);
          break;
        }
        Down = Child;
      }
      break;
    }
  }
  // A default argument is given to its parameter at each call, judged by
  // the parameter's declaration, never by what the function's body does.
  if (const auto *Parameter = Parent.get<ParmVarDecl>()) {
    const auto *Function =
        dyn_cast_or_null<FunctionDecl>(Parameter->getDeclContext());
    return fixedParameter(Parameter->getType(), E, Through, Use,
                          canKeep(Function, Parameter));
  }
  // The initializer of a variable: a local that refers to it, or holds a
  // pointer or an iterator to it, is followed.
  if (const auto *Variable = Parent.get<VarDecl>())
    return fixedAlias(Variable, E, Through, Use, Depth);
  // What a structured binding names, followed where the name is used.
  if (Parent.get<BindingDecl>())
    return nullptr;
  const auto *P = Parent.get<Stmt>();
  // A member's initializer binding a reference member, a default argument:
  // kept where it isn't followed.
  if (!P)
    return E->isGLValue() || Through ? Escape(E) : nullptr;
  switch (P->getStmtClass()) {
  case Stmt::NoStmtClass:
    return Change(P);
  // Through what designates the same, or what it is given as.
  case Stmt::ParenExprClass:
  case Stmt::MaterializeTemporaryExprClass:
  case Stmt::CXXBindTemporaryExprClass:
  case Stmt::ExprWithCleanupsClass:
  case Stmt::ConstantExprClass:
  case Stmt::OpaqueValueExprClass:
  case Stmt::GenericSelectionExprClass:
  case Stmt::ChooseExprClass:
  case Stmt::SubstNonTypeTemplateParmExprClass:
    return Next(cast<Expr>(P), Through);
  case Stmt::ImplicitCastExprClass: {
    const auto *Cast = cast<ImplicitCastExpr>(P);
    switch (Cast->getCastKind()) {
    case CK_NoOp:
    case CK_DerivedToBase:
    case CK_UncheckedDerivedToBase:
    case CK_BaseToDerived:
    case CK_AtomicToNonAtomic:
    case CK_NonAtomicToAtomic:
    case CK_AddressSpaceConversion:
    case CK_LValueBitCast:
    case CK_ConstructorConversion:
    // What a conversion function gives, which its call is classified for.
    case CK_UserDefinedConversion:
      return Next(Cast, Through);
    // A load: of it, a read; of a local pointer to it, what it points to.
    case CK_LValueToRValue:
      return Through ? Next(Cast, true) : nullptr;
    case CK_ArrayToPointerDecay:
      return Next(Cast, true);
    case CK_BitCast:
      return Through ? Next(Cast, true) : nullptr;
    case CK_PointerToBoolean:
    case CK_PointerToIntegral:
    case CK_ToVoid:
    case CK_LValueToRValueBitCast:
      return nullptr;
    default:
      return Change(Cast);
    }
  }
  // A cast as written: what it designates or points to, as its type tells.
  case Stmt::CStyleCastExprClass:
  case Stmt::CXXStaticCastExprClass:
  case Stmt::CXXConstCastExprClass:
  case Stmt::CXXReinterpretCastExprClass:
  case Stmt::CXXFunctionalCastExprClass:
  case Stmt::CXXDynamicCastExprClass:
  case Stmt::CXXAddrspaceCastExprClass:
  case Stmt::BuiltinBitCastExprClass: {
    const auto *Cast = cast<ExplicitCastExpr>(P);
    // To an integer, `reinterpret_cast<uintptr_t>(pValue)`, it is read, as
    // of what is const (getting a pointer back casts const away, which isn't
    // followed).
    if (Cast->getCastKind() == CK_PointerToIntegral && !Use.EntriesOf &&
        !Use.StaticDecl)
      return nullptr;
    const QualType To = Cast->getTypeAsWritten();
    if (To->isVoidType())
      return nullptr;
    // The bits of it as a value, `__builtin_bit_cast(int *, m_Entry)`.
    if (isa<BuiltinBitCastExpr>(Cast) && !Through)
      return nullptr;
    if (To->isReferenceType())
      return Next(Cast, Through);
    if (To->isPointerType())
      return Next(Cast, true);
    if (Through && isHandleType(To))
      return Next(Cast, true);
    // A pointer as a number, which can be cast back.
    if (Through && !To->isBooleanType() && To->isIntegralOrEnumerationType())
      return Escape(Cast);
    return Through && !To->isScalarType() ? Change(Cast) : nullptr;
  }
  case Stmt::UnaryOperatorClass: {
    const auto *Unary = cast<UnaryOperator>(P);
    switch (Unary->getOpcode()) {
    case UO_AddrOf:
      // Of a local pointer, what it holds can be set through it; but kept in
      // a local pointer to it whose every use reads through it, `**ppValue`,
      // each of those is a use of the pointer.
      if (!Through)
        return Next(Unary, true);
      {
        // The local pointer to it, `auto const *ppValue = &pValue`.
        const Expr *Up = Unary;
        DynTypedNode Node = DynTypedNode::create(*Unary);
        const VarDecl *Holder = nullptr;
        for (int Step = 0; Step < 4 && !Holder; ++Step) {
          const auto Above = instantiatedParents(Node, Context);
          if (Above.empty())
            break;
          if (const auto *Variable = Above[0].get<VarDecl>()) {
            if (Variable->getInit() &&
                Variable->getInit()->IgnoreParenImpCasts() == Unary &&
                Variable->hasLocalStorage() && !isa<ParmVarDecl>(Variable) &&
                Variable->getType()->isPointerType())
              Holder = Variable;
            break;
          }
          const auto *Cast = Above[0].get<ImplicitCastExpr>();
          if (!Cast || Cast->getCastKind() != CK_NoOp)
            break;
          Up = Cast;
          Node = Above[0];
        }
        const auto *Function =
            Holder ? dyn_cast_or_null<FunctionDecl>(
                         Holder->getParentFunctionOrMethod())
                   : nullptr;
        if (!Function)
          return Escape(Unary);
        // Each use loads it and dereferences that, `*ppValue`, the pointer
        // again, whose uses are followed; any other gives it away.
        for (const DeclRefExpr *Ref : referencesTo(Function, Holder)) {
          DynTypedNode At = DynTypedNode::create(*Ref);
          const Expr *Loaded = Ref;
          auto Above = instantiatedParents(At, Context);
          while (!Above.empty() && (Above[0].get<ParenExpr>() ||
                                    (Above[0].get<ImplicitCastExpr>() &&
                                     Above[0].get<ImplicitCastExpr>()
                                             ->getCastKind() ==
                                         CK_LValueToRValue))) {
            Loaded = Above[0].get<Expr>();
            Above = instantiatedParents(Above[0], Context);
          }
          const auto *Deref =
              Above.empty() ? nullptr : Above[0].get<UnaryOperator>();
          if (!Deref || Deref->getOpcode() != UO_Deref ||
              Loaded == Ref)
            return Escape(Unary);
          // `*ppValue` is the pointer itself, which still points into it.
          if (const Stmt *Found = Next(Deref, /*UpThrough=*/true))
            return Found;
        }
        return nullptr;
      }
    case UO_Deref:
      return Through ? Next(Unary, false) : nullptr;
    case UO_PreInc:
    case UO_PreDec:
    case UO_PostInc:
    case UO_PostDec:
      // A local pointer moved on still points into it, as does what the
      // step gives. A pointer declared `DMibStaticStorage` stepped still
      // points into the same static object: `++pName` designates it again.
      if (!Through && Use.StaticDecl && E->getType()->isPointerType())
        return Unary->isPrefix() ? Next(Unary, false) : nullptr;
      return Through ? Next(Unary, true) : Change(Unary);
    case UO_Real:
    case UO_Imag:
    case UO_Extension:
      return Next(Unary, Through);
    case UO_Coawait:
      return Escape(Unary);
    // Of a pointer, `+pValue` is the same pointer.
    case UO_Plus:
      return Through ? Next(Unary, true) : nullptr;
    case UO_Minus:
    case UO_Not:
    case UO_LNot:
      return nullptr;
    }
    return Change(Unary);
  }
  case Stmt::BinaryOperatorClass:
  case Stmt::CompoundAssignOperatorClass: {
    const auto *Binary = cast<BinaryOperator>(P);
    const bool Left = Binary->getLHS() == E;
    if (Binary->isAssignmentOp()) {
      // A pointer declared `DMibStaticStorage` assigned what is static, or
      // null.
      if (Left && !Through && Use.StaticDecl &&
          Binary->getOpcode() == BO_Assign && E->getType()->isPointerType()) {
        // The assignment designates it again, `(pValue = &g_Value) = pOther`.
        if (staticValueDeclared(Binary->getRHS(), Context) != EStatic::None)
          return Next(Binary, false);
        Use.Unproven = Binary->getRHS();
        return countedChange(Binary->getRHS(), Use, /*Escape=*/false);
      }
      // Assigned, or of a local pointer pointed elsewhere; a pointer member
      // declared `DMibActorEntriesOf`, or a slot of a collection declared so
      // that holds pointers to entries, assigned an entry, or null.
      if (Left && !Through && Use.EntriesOf &&
          Binary->getOpcode() == BO_Assign && E->getType()->isPointerType() &&
          isElementTypeOf(E->getType()->getPointeeType(),
                          Use.EntriesOf->getType(), Context)) {
        // The assignment designates it again, `(pEntry = pFirst) = pOther`.
        if (isEntryOf(Binary->getRHS(), Use.EntriesOf, Context, 0, Use.Owner))
          return Next(Binary, false);
        Use.Unproven = Binary->getRHS();
        return countedChange(Binary->getRHS(), Use, /*Escape=*/false);
      }
      // Stepped, `pName += 1`, it still points into the same static object.
      if (Left && !Through && Use.StaticDecl && E->getType()->isPointerType() &&
          (Binary->getOpcode() == BO_AddAssign ||
           Binary->getOpcode() == BO_SubAssign))
        return Next(Binary, false);
      if (Left) {
        if (!Through)
          return Change(Binary);
        // A local pointer pointed elsewhere holds what isn't of it; moved on,
        // `pValue += 1`, it still points into it.
        return Binary->getOpcode() == BO_Assign ? nullptr
                                                : Next(Binary, true);
      }
      if (!Through || Binary->getOpcode() != BO_Assign)
        return nullptr;
      // A pointer to it kept: in a local, followed, and what the assignment
      // gives too; anywhere else, given out.
      const auto *Target =
          dyn_cast<DeclRefExpr>(Binary->getLHS()->IgnoreParenImpCasts());
      const auto *Local =
          Target ? dyn_cast<VarDecl>(Target->getDecl()) : nullptr;
      // Stored through a reference, where it is bound: a local held by
      // value it names is followed; anything else, a parameter, a member,
      // a global, gets it.
      if (Local && Local->getType()->isReferenceType()) {
        const auto *Bound =
            Local->getInit() && !isa<ParmVarDecl>(Local)
                ? dyn_cast<DeclRefExpr>(Local->getInit()->IgnoreParenImpCasts())
                : nullptr;
        const auto *Referent =
            Bound ? dyn_cast<VarDecl>(Bound->getDecl()) : nullptr;
        Local = Referent && Referent->hasLocalStorage() &&
                        !Referent->getType()->isReferenceType()
                    ? Referent
                    : nullptr;
      }
      if (!Local)
        return Escape(Binary);
      if (const Stmt *Found = fixedAlias(Local, E, Through, Use, Depth))
        return Found;
      return Next(Binary, true);
    }
    switch (Binary->getOpcode()) {
    case BO_Comma:
      return Left ? nullptr : Next(Binary, Through);
    case BO_PtrMemD:
    case BO_PtrMemI: {
      if (!Left)
        return nullptr;
      // A member function called through a pointer to it: what isn't const
      // can change it.
      if (Binary->getType()->isSpecificPlaceholderType(
              BuiltinType::BoundMember)) {
        const auto *Pointer =
            Binary->getRHS()->getType()->getAs<MemberPointerType>();
        const auto *Function =
            Pointer ? Pointer->getPointeeType()->getAs<FunctionProtoType>()
                    : nullptr;
        return Function && Function->getMethodQuals().hasConst()
                   ? nullptr
                   : Change(Binary);
      }
      return Next(Binary, false);
    }
    case BO_Add:
    case BO_Sub:
      return Through && Binary->getType()->isPointerType()
                 ? Next(Binary, true)
                 : nullptr;
    default:
      return nullptr;
    }
  }
  case Stmt::ConditionalOperatorClass:
  case Stmt::BinaryConditionalOperatorClass: {
    const auto *Conditional = cast<AbstractConditionalOperator>(P);
    if (E == Conditional->getCond())
      return nullptr;
    // An arm a constant condition never chooses gives nothing.
    if (const Expr *Chosen = chosenValue(Conditional, &Context);
        Chosen && !isWithin(E, Chosen, Context))
      return nullptr;
    return Next(Conditional, Through);
  }
  case Stmt::ArraySubscriptExprClass: {
    const auto *Element = cast<ArraySubscriptExpr>(P);
    return Element->getBase() == E ? Next(Element, false) : nullptr;
  }
  case Stmt::MemberExprClass: {
    const auto *Member = cast<MemberExpr>(P);
    if (Member->getBase() != E)
      return nullptr;
    if (const auto *Field = dyn_cast<FieldDecl>(Member->getMemberDecl())) {
      // A `mutable` member, and what a reference member refers to, aren't
      // part of what is const; of what holds entries or static storage, a
      // `mutable` member holds them too.
      if ((Field->isMutable() && !Use.EntriesOf && !Use.StaticDecl) ||
          Field->getType()->isReferenceType())
        return nullptr;
      return Next(Member, false);
    }
    const auto *Method = dyn_cast<CXXMethodDecl>(Member->getMemberDecl());
    if (!Method)
      return nullptr;
    // The call, also with the callee in parentheses, `(m_Value.f_Clear)()`.
    DynTypedNode Node = DynTypedNode::create(*Member);
    const CXXMemberCallExpr *Call = nullptr;
    for (int Step = 0; Step < 16; ++Step) {
      const auto Above = instantiatedParents(Node, Context);
      if (Above.empty())
        break;
      if (Above[0].get<ParenExpr>()) {
        Node = Above[0];
        continue;
      }
      Call = Above[0].get<CXXMemberCallExpr>();
      break;
    }
    if (!Call || Call->getCallee()->IgnoreParens() != Member)
      return Change(Member);
    // A member function of an iterator to it: a const one, or one with a
    // const twin, gives what leads to it; any other, like `f_Remove()` or
    // `f_Next()`, can change it.
    if (Through && !Member->isArrow()) {
      if (Method->isStatic() || Method->isConst() ||
          hasConstTwin(Method, Context, Call->getImplicitObjectArgument()))
        return resultChange(Call, Use, Depth);
      return Change(Call);
    }
    return fixedMethod(Call, Method, Use, Depth);
  }
  case Stmt::CallExprClass:
  case Stmt::CXXMemberCallExprClass:
  case Stmt::CXXOperatorCallExprClass:
  case Stmt::UserDefinedLiteralClass:
  case Stmt::CUDAKernelCallExprClass:
    return fixedCall(cast<CallExpr>(P), E, Through, Use, Depth);
  case Stmt::CXXConstructExprClass:
  case Stmt::CXXTemporaryObjectExprClass: {
    const auto *Construct = cast<CXXConstructExpr>(P);
    const CXXConstructorDecl *Constructor = Construct->getConstructor();
    unsigned iArgument = 0;
    while (iArgument < Construct->getNumArgs() &&
           Construct->getArg(iArgument) != E)
      ++iArgument;
    if (!Constructor || iArgument == Construct->getNumArgs())
      return nullptr;
    // A copy of an iterator is at the same place.
    if (Through && iArgument == 0 && Constructor->isCopyOrMoveConstructor())
      return Next(Construct, true);
    if (iArgument >= Constructor->getNumParams())
      return E->isGLValue() || Through ? Change(Construct) : nullptr;
    return fixedParameter(Constructor->getParamDecl(iArgument)->getType(),
                          Construct, Through, Use,
                          canKeep(Constructor,
                                  Constructor->getParamDecl(iArgument)));
  }
  // A braced initializer of one value, `int &rValue{m_Value}`, is that value;
  // one of an aggregate keeps it in a member.
  case Stmt::InitListExprClass:
  case Stmt::CXXParenListInitExprClass: {
    const auto *List = cast<Expr>(P);
    const QualType Type = List->getType();
    const auto *Init = dyn_cast<InitListExpr>(List);
    if (Init && Init->getNumInits() == 1 && !Type->isRecordType() &&
        !Type->isArrayType())
      return Next(List, Through);
    // A reference bound by braces, `auto &rBox{mp_Box}`, binds the value.
    if (Init && Init->getNumInits() == 1)
      if (const auto Parents = instantiatedParents(*List, Context);
          !Parents.empty())
        if (const auto *Bound = Parents[0].get<VarDecl>();
            Bound && Bound->getType()->isReferenceType() &&
            Bound->getInit() && Bound->getInit()->IgnoreImplicit() == List)
          return Next(List, Through);
    return E->isGLValue() || Through ? Escape(P) : nullptr;
  }
  // Kept where it isn't followed.
  // Returned, thrown or returned by a coroutine: a pointer to it, or of a
  // function that returns a reference, a view of it, is given out; the
  // object itself moved, as an xvalue, is changed, unless a move copies it;
  // any other is a copy.
  case Stmt::ReturnStmtClass:
  case Stmt::CXXThrowExprClass:
  case Stmt::CoreturnStmtClass: {
    // So is a copy of a proxy that writes into it (Proxy).
    if (Through || Use.Proxy)
      return Escape(P);
    if (!E->isGLValue())
      return nullptr;
    if (const auto *Return = dyn_cast<ReturnStmt>(P))
      if (const FunctionDecl *Function = bodyFunctionOf(Return, Context);
          Function && Function->getReturnType()->isReferenceType())
        return Escape(P);
    // What the promise is given it by, `return_value(int &)`, can keep it.
    if (const auto *Return = dyn_cast<CoreturnStmt>(P))
      if (const auto *Promise =
              dyn_cast_or_null<CallExpr>(Return->getPromiseCall())) {
        const FunctionDecl *Callee = Promise->getDirectCallee();
        const QualType Parameter =
            Callee && Callee->getNumParams() >= 1
                ? Callee->getParamDecl(0)->getType()
                : QualType();
        if (Parameter.isNull() ||
            (Parameter->isLValueReferenceType() &&
             !Parameter.getNonReferenceType().isConstQualified()))
          return Escape(P);
      }
    if (E->isXValue() && !E->getType().isTriviallyCopyableType(Context))
      return Change(P);
    return nullptr;
  }
  case Stmt::ParenListExprClass:
  case Stmt::DesignatedInitExprClass:
  case Stmt::CXXNewExprClass:
  case Stmt::CXXDeleteExprClass:
  case Stmt::CoawaitExprClass:
  case Stmt::CoyieldExprClass:
  case Stmt::CompoundLiteralExprClass:
    return E->isGLValue() || Through ? Escape(P) : nullptr;
  // A capture: by an init capture, followed where it is used; any other is a
  // copy, or a variable followed itself.
  case Stmt::LambdaExprClass: {
    const auto *Lambda = cast<LambdaExpr>(P);
    for (const LambdaCapture &Capture : Lambda->captures())
      if (Capture.capturesVariable())
        if (const auto *Initialized =
                dyn_cast<VarDecl>(Capture.getCapturedVar());
            Initialized && Initialized->isInitCapture() &&
            Initialized->getInit() == E)
          return fixedAlias(Initialized, E, Through, Use, Depth);
    return nullptr;
  }
  // A label on the last statement of a statement expression, which is its
  // value.
  // So is an attribute on it, `[[likely]]`, also several, `One: Two:`.
  case Stmt::LabelStmtClass:
  case Stmt::AttributedStmtClass: {
    const Stmt *Last = P;
    for (int Steps = 0; Steps < 16; ++Steps) {
      const auto Parents = instantiatedParents(*Last, Context);
      if (Parents.empty())
        return nullptr;
      if (const auto *Label = Parents[0].get<LabelStmt>()) {
        Last = Label;
        continue;
      }
      if (const auto *Attributed = Parents[0].get<AttributedStmt>()) {
        Last = Attributed;
        continue;
      }
      const auto *Compound = Parents[0].get<CompoundStmt>();
      if (!Compound || Compound->body_empty() || Compound->body_back() != Last)
        return nullptr;
      if (const auto Above = instantiatedParents(*Compound, Context);
          !Above.empty())
        if (const auto *Statement = Above[0].get<StmtExpr>())
          return Next(Statement, Through);
      return nullptr;
    }
    // Too deep to tell: fail closed.
    return Change(P);
  }
  // The value of a statement expression, `({ ...; &m_Value; })`, is its
  // last statement.
  case Stmt::CompoundStmtClass: {
    const auto *Compound = cast<CompoundStmt>(P);
    if (!Compound->body_empty() && Compound->body_back() == E) {
      const auto Parents = instantiatedParents(*Compound, Context);
      if (!Parents.empty())
        if (const auto *Statement = Parents[0].get<StmtExpr>())
          return Next(Statement, Through);
    }
    return nullptr;
  }
  // Each element of an array copied from what is moved is moved from it.
  case Stmt::ArrayInitLoopExprClass:
    return E->isXValue() ? Change(P) : nullptr;
  // Read: discarded, tested, compared, copied, or not evaluated.
  case Stmt::IfStmtClass:
  case Stmt::WhileStmtClass:
  case Stmt::DoStmtClass:
  case Stmt::ForStmtClass:
  case Stmt::SwitchStmtClass:
  case Stmt::CaseStmtClass:
  case Stmt::DefaultStmtClass:
  case Stmt::CXXForRangeStmtClass:
  case Stmt::UnaryExprOrTypeTraitExprClass:
  case Stmt::CXXTypeidExprClass:
  case Stmt::CXXNoexceptExprClass:
  case Stmt::CXXStdInitializerListExprClass:
  case Stmt::CXXRewrittenBinaryOperatorClass:
    return nullptr;
#define ABSTRACT_STMT(Type)
#define STMT(Type, Base) case Stmt::Type##Class:
#define PARENEXPR(Type, Base)
#define MATERIALIZETEMPORARYEXPR(Type, Base)
#define CXXBINDTEMPORARYEXPR(Type, Base)
#define EXPRWITHCLEANUPS(Type, Base)
#define CONSTANTEXPR(Type, Base)
#define OPAQUEVALUEEXPR(Type, Base)
#define GENERICSELECTIONEXPR(Type, Base)
#define CHOOSEEXPR(Type, Base)
#define SUBSTNONTYPETEMPLATEPARMEXPR(Type, Base)
#define IMPLICITCASTEXPR(Type, Base)
#define CSTYLECASTEXPR(Type, Base)
#define CXXSTATICCASTEXPR(Type, Base)
#define CXXCONSTCASTEXPR(Type, Base)
#define CXXREINTERPRETCASTEXPR(Type, Base)
#define CXXFUNCTIONALCASTEXPR(Type, Base)
#define CXXDYNAMICCASTEXPR(Type, Base)
#define CXXADDRSPACECASTEXPR(Type, Base)
#define BUILTINBITCASTEXPR(Type, Base)
#define UNARYOPERATOR(Type, Base)
#define BINARYOPERATOR(Type, Base)
#define COMPOUNDASSIGNOPERATOR(Type, Base)
#define CONDITIONALOPERATOR(Type, Base)
#define BINARYCONDITIONALOPERATOR(Type, Base)
#define ARRAYSUBSCRIPTEXPR(Type, Base)
#define MEMBEREXPR(Type, Base)
#define CALLEXPR(Type, Base)
#define CXXMEMBERCALLEXPR(Type, Base)
#define CXXOPERATORCALLEXPR(Type, Base)
#define USERDEFINEDLITERAL(Type, Base)
#define CUDAKERNELCALLEXPR(Type, Base)
#define CXXCONSTRUCTEXPR(Type, Base)
#define CXXTEMPORARYOBJECTEXPR(Type, Base)
#define INITLISTEXPR(Type, Base)
#define CXXPARENLISTINITEXPR(Type, Base)
#define PARENLISTEXPR(Type, Base)
#define DESIGNATEDINITEXPR(Type, Base)
#define RETURNSTMT(Type, Base)
#define CXXNEWEXPR(Type, Base)
#define CXXDELETEEXPR(Type, Base)
#define COAWAITEXPR(Type, Base)
#define COYIELDEXPR(Type, Base)
#define COMPOUNDLITERALEXPR(Type, Base)
#define CXXTHROWEXPR(Type, Base)
#define CORETURNSTMT(Type, Base)
#define LAMBDAEXPR(Type, Base)
#define COMPOUNDSTMT(Type, Base)
#define IFSTMT(Type, Base)
#define WHILESTMT(Type, Base)
#define DOSTMT(Type, Base)
#define FORSTMT(Type, Base)
#define SWITCHSTMT(Type, Base)
#define CASESTMT(Type, Base)
#define DEFAULTSTMT(Type, Base)
#define LABELSTMT(Type, Base)
#define ATTRIBUTEDSTMT(Type, Base)
#define CXXFORRANGESTMT(Type, Base)
#define UNARYEXPRORTYPETRAITEXPR(Type, Base)
#define CXXTYPEIDEXPR(Type, Base)
#define CXXNOEXCEPTEXPR(Type, Base)
#define CXXSTDINITIALIZERLISTEXPR(Type, Base)
#define ARRAYINITLOOPEXPR(Type, Base)
#define CXXREWRITTENBINARYOPERATOR(Type, Base)
#include "clang/AST/StmtNodes.inc"
    // Every other kind: what it does with it can't be told.
    return Change(P);
  }
  llvm_unreachable("a statement of a kind clang doesn't have");
}

const Stmt *CUseClassifier::entriesGiven(const CallExpr *Call,
                                          const CXXMethodDecl *Method,
                                          CUse &Use, int Depth) {
  ASTContext &Context = Use.Context;
  // Of a parameter that points to one, what it is called on is the entry.
  if (!Use.Field)
    return countedChange(Call, Use, /*Escape=*/false);
  const QualType Holder = Use.Field->getType();
  // Each argument but the receiver (bindCallArguments) that is, or points
  // to, what it holds, an entry of the member, or null; any other that can
  // refer back can't be told.
  const Expr *Object = nullptr;
  llvm::SmallVector<const Expr *, 4> Arguments;
  bindCallArguments(Call, Method, Object, Arguments);
  const ParmVarDecl *Receiver = receiverOf(Call, Method).Parameter;
  for (unsigned iParameter = 0; iParameter < Arguments.size(); ++iParameter) {
    const Expr *Argument = Arguments[iParameter];
    if (!Argument || Method->getParamDecl(iParameter) == Receiver)
      continue;
    const QualType Type = Method->getParamDecl(iParameter)->getType();
    const QualType Referred = Type.getNonReferenceType();
    const QualType Pointee =
        Type->isPointerType() ? Type->getPointeeType() : Referred;
    // Also a pointer it holds given by value, `f_Push(CEntry *)`.
    if ((Type->isPointerType() || Type->isReferenceType()) &&
        (isElementTypeOf(Pointee, Holder, Context) ||
         (Type->isPointerType() && isElementTypeOf(Type, Holder, Context)))) {
      if (isEntryOf(Argument, Use.EntriesOf, Context, 0, Use.Owner))
        continue;
      Use.Unproven = Argument;
      if (const Stmt *Change = countedChange(Argument, Use, /*Escape=*/false))
        return Change;
      continue;
    }
    if (Type->isPointerType() || isHandleType(Referred) ||
        canReferBack(Referred, Context) ||
        (Type->isReferenceType() && !Referred.isConstQualified()))
      if (const Stmt *Change = countedChange(Call, Use, /*Escape=*/false))
        return Change;
  }
  // Arguments past the parameters, of a variadic function, can't be told.
  if (Call->getNumArgs() > argumentShift(Call, Method) + Arguments.size())
    if (const Stmt *Change = countedChange(Call, Use, /*Escape=*/false))
      return Change;
  // Replaced as a whole, whatever it is given (S5).
  if (Method->getOverloadedOperator() == OO_Equal ||
      Method->isCopyAssignmentOperator() || Method->isMoveAssignmentOperator())
    return countedChange(Call, Use, /*Escape=*/false);
  // One given no entry, which can put in what it makes or finds itself,
  // `f_Emplace(1)`: only taking from it, which gives an entry or nothing, a
  // removal (RemovingMethods), or a const one, tells nothing is put in.
  {
    bool GivenEntry = false;
    for (unsigned iParameter = 0; iParameter < Arguments.size(); ++iParameter) {
      const QualType Type = Method->getParamDecl(iParameter)->getType();
      const QualType Pointee = Type->isPointerType()
                                   ? Type->getPointeeType()
                                   : Type.getNonReferenceType();
      GivenEntry |= (Type->isPointerType() || Type->isReferenceType()) &&
                    (isElementTypeOf(Pointee, Holder, Context) ||
                     (Type->isPointerType() &&
                      isElementTypeOf(Type, Holder, Context)));
    }
    const QualType Result = Method->getReturnType();
    const QualType Gives = Result->isPointerType()
                               ? Result->getPointeeType()
                               : Result.getNonReferenceType();
    const bool Takes =
        (Result->isPointerType() || Result->isReferenceType()) &&
        (isElementTypeOf(Gives, Holder, Context) ||
         isElementTypeOf(Gives, Use.EntriesOf->getType(), Context));
    const bool Removes =
        Method->getIdentifier() &&
        matchesNamePattern(Method->getName(),
                           vocabulary().RemovingMethods.names());
    // A const one given nothing that can lead to an entry (the arguments
    // above) puts nothing in, also of a class with `mutable` members.
    if (!GivenEntry && !Takes && !Removes && !Method->isConst())
      if (const Stmt *Change = countedChange(Call, Use, /*Escape=*/false))
        return Change;
  }
  // Where it holds a pointer to one, given to be set.
  return resultChange(Call, Use, Depth);
}

llvm::ArrayRef<const DeclRefExpr *>
CUseClassifier::referencesTo(const FunctionDecl *Function,
                             const ValueDecl *Variable) {
  auto Emplaced = References.try_emplace(Function);
  auto It = Emplaced.first;
  if (Emplaced.second && Function->getBody()) {
    // Also in the lambdas it makes, which reach its variables. Each once,
    // also the initializer of an init capture, which is reached both as
    // what initializes the capture and as the initializer of its variable.
    llvm::SmallPtrSet<const Stmt *, 32> Seen;
    TCRecursive<void(const Stmt *)> Visit = [&](const Stmt *S) {
      if (!S || !Seen.insert(S).second)
        return;
      if (const auto *Ref = dyn_cast<DeclRefExpr>(S))
        if (isa<VarDecl, BindingDecl>(Ref->getDecl()))
          It->second[Ref->getDecl()].push_back(Ref);
      if (const auto *Lambda = dyn_cast<LambdaExpr>(S)) {
        for (const Expr *Init : Lambda->capture_inits())
          Visit(Init);
        for (const LambdaCapture &Capture : Lambda->captures())
          if (Capture.capturesVariable())
            if (const auto *Initialized =
                    dyn_cast<VarDecl>(Capture.getCapturedVar());
                Initialized && Initialized->isInitCapture())
              Visit(Initialized->getInit());
        Visit(Lambda->getBody());
        return;
      }
      for (const Stmt *Child : keptChildren(S))
        Visit(Child);
    };
    // Also in the member initializers of a constructor.
    if (const auto *Constructor = dyn_cast<CXXConstructorDecl>(Function))
      for (const CXXCtorInitializer *Initializer : Constructor->inits())
        if (Initializer->isWritten())
          Visit(Initializer->getInit());
    Visit(Function->getBody());
  }
  auto Found = It->second.find(Variable);
  return Found == It->second.end() ? llvm::ArrayRef<const DeclRefExpr *>()
                                   : llvm::ArrayRef<const DeclRefExpr *>(
                                         Found->second);
}

const Stmt *CUseClassifier::changeOf(const Expr *E, bool Through, CUse &Use) {
  const CAsIsParents AsIs(Context);
  return fixedChange(E, Through, Use, 0);
}

bool CUseClassifier::changedAnywhere(const VarDecl *Variable,
                                     const Stmt *Except) {
  if (!Variable)
    return true;
  if (const auto It = Changed.find({Variable, Except}); It != Changed.end())
    return It->second;
  const CAsIsParents AsIs(Context);
  // While it is told, a use that reaches it again, through an alias, is told
  // by the first.
  Changed[{Variable, Except}] = false;
  bool Result = false;
  const auto *Function =
      dyn_cast_or_null<FunctionDecl>(Variable->getParentFunctionOrMethod());
  // A reference is bound once, and what is const can't be made to hold
  // anything else.
  if (Variable->getType()->isReferenceType() ||
      isConstData(Variable->getType(), Context))
    Result = false;
  else if (!Function || !Function->getBody() ||
           !(Variable->hasLocalStorage() || Variable->isInitCapture()))
    Result = true;
  else
    for (const DeclRefExpr *Ref : referencesTo(Function, Variable)) {
      if (Except && isWithin(Ref, Except, Context))
        continue;
      CUse Use{Context, nullptr, Ref, false, std::nullopt, {}};
      Use.Slot = true;
      if (changeOf(Ref, /*Through=*/false, Use)) {
        Result = true;
        break;
      }
    }
  Changed[{Variable, Except}] = Result;
  return Result;
}

namespace {
struct CUseClassifierCache {
  std::unique_ptr<CUseClassifier> Classifier;
};
} // namespace

CUseClassifier &useClassifier(ASTContext &Context) {
  std::unique_ptr<CUseClassifier> &Classifier =
      astCache<CUseClassifierCache>(Context).Classifier;
  if (!Classifier)
    Classifier = std::make_unique<CUseClassifier>(Context);
  return *Classifier;
}

} // namespace clang::tidy::malterlib
