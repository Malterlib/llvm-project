//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "ActorPhaseCheck.h"
#include "CheckedAccess.h"
#include "../utils/ASTUtils.h"
#include "ActorAnnotations.h"
#include "CoroutineUtils.h"
#include "ValueFlow.h"
#include "clang/AST/ASTContext.h"
#include "clang/AST/ParentMapContext.h"
#include "clang/AST/StmtCXX.h"
#include "clang/Basic/Builtins.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/ScopeExit.h"

using namespace clang::ast_matchers;

namespace clang::tidy::malterlib {

ActorPhaseCheck::ActorPhaseCheck(StringRef Name, ClangTidyContext *Context)
    : MalterlibCheck(Name, Context),
      RemovingMethods(listOption("RemovingMethods",
                                 CVocabulary::builtIn("RemovingMethods"))),
      IteratorMethods(listOption("IteratorMethods", BuiltInIteratorMethods)),
      FreshKeyFunctions(listOption("FreshKeyFunctions", "")) {
  splitOptionList(RemovingMethods, RemovingMethodList);
  splitOptionList(IteratorMethods, IteratorMethodList);
  splitOptionList(FreshKeyFunctions, FreshKeyFunctionList);
}

/// Whether the address \p Address, through parentheses and casts, is cast
/// to a pointer that can change what it points to, also after a cast that
/// Whether \p Operator is one that Malterlib's collections use to add
/// entries, `+=` and `|=`, like `TCMap::operator+=`, which keeps those it has.
static bool isAddingOperator(OverloadedOperatorKind Operator) {
  return Operator == OO_PlusEqual || Operator == OO_PipeEqual;
}

/// Whether \p Operator is a binary one that makes a new value of its
/// operands, `mp_Items - _Other` or `mp_Items == _Other`, rather than changing
/// the left one, like `-=` does, also when its object isn't const, `operator-
/// (this Self &&_Self, ...)` of a `TCSet`.
static bool isValueOperator(OverloadedOperatorKind Operator) {
  switch (Operator) {
  case OO_Plus:
  case OO_Minus:
  case OO_Star:
  case OO_Slash:
  case OO_Percent:
  case OO_Caret:
  case OO_Amp:
  case OO_Pipe:
  case OO_EqualEqual:
  case OO_ExclaimEqual:
  case OO_Less:
  case OO_Greater:
  case OO_LessEqual:
  case OO_GreaterEqual:
  case OO_Spaceship:
  case OO_AmpAmp:
  case OO_PipePipe:
    return true;
  default:
    return false;
  }
}

/// adds const, `const_cast<bool *>(static_cast<bool const *>(&bFlag))`.
static bool castToChangeable(const Expr *Address, ASTContext &Context) {
  DynTypedNode Node = DynTypedNode::create(*Address);
  for (int Depth = 0; Depth < 256; ++Depth) {
    const auto Parents = instantiatedParents(Node, Context);
    if (Parents.empty())
      return false;
    const auto *Cast = Parents[0].get<ExplicitCastExpr>();
    if (!Cast && !Parents[0].get<ParenExpr>() &&
        !Parents[0].get<ImplicitCastExpr>())
      return false;
    if (Cast) {
      if (!Cast->getType()->isPointerType())
        return false;
      if (!pointsToConst(Cast->getType()))
        return true;
    }
    Node = Parents[0];
  }
  return false;
}

void ActorPhaseCheck::storeCheckOptions(ClangTidyOptions::OptionMap &Opts) {
  Options.store(Opts, "RemovingMethods", RemovingMethods);
  Options.store(Opts, "IteratorMethods", IteratorMethods);
  Options.store(Opts, "FreshKeyFunctions", FreshKeyFunctions);
}

void ActorPhaseCheck::registerMatchers(MatchFinder *Finder) {
  // What refers to an annotated function, and to an annotated field. Whether
  // it is evaluated is told in `check`, after what it refers to is known to be
  // annotated, since most references aren't, and telling it walks the parents.
  Finder->addMatcher(declRefExpr(to(functionDecl())).bind("functionRef"), this);
  Finder->addMatcher(memberExpr().bind("member"), this);
  // A structured binding of an annotated member, like `Items` of `auto
  // &[Items, bFlag] = m_State`.
  Finder->addMatcher(declRefExpr(to(bindingDecl())).bind("bindingRef"), this);
  // A pointer to an annotated data member, like `&CApp::m_bDestroyed`.
  Finder->addMatcher(declRefExpr(to(fieldDecl())).bind("fieldRef"), this);
  // The const cast away from what a getter gives back of an annotated
  // member, `const_cast<bool &>(f_Status())`, also by a C-style cast,
  // `(bool &)f_Status()`.
  Finder->addMatcher(
      explicitCastExpr(anyOf(cxxConstCastExpr(), cStyleCastExpr()),
                       unless(isInUnevaluatedContext()))
          .bind("constCast"),
      this);
  // A static flag, named without an object, also through its definition
  // outside of its class, which isn't declared `static`.
  Finder->addMatcher(
      declRefExpr(to(varDecl(hasStaticStorageDuration()))).bind("variableRef"),
      this);
  // Assigning a whole object that holds a phase flag, like `mp_State = {}`.
  Finder->addMatcher(
      cxxOperatorCallExpr(isAssignmentOperator(),
                          unless(isInUnevaluatedContext()))
          .bind("assignment"),
      this);
  Finder->addMatcher(binaryOperator(isAssignmentOperator(),
                                    unless(isInUnevaluatedContext()))
                         .bind("assignment"),
                     this);
  // Called by name, like `mp_State.operator=({})`.
  Finder->addMatcher(callExpr(isMemberCallExpr(), callee(cxxMethodDecl(
                                           hasOverloadedOperatorName("="))),
                                       unless(isInUnevaluatedContext()))
                         .bind("assignment"),
                     this);
  // A declaration of what holds or points to entries of another member,
  // `DMibActorEntriesOf(Member)`, which names a member of its class, and what
  // is given to it: an argument of a parameter declared so, also of a
  // constructor, and the initializer of a member declared so.
  Finder->addMatcher(fieldDecl(hasAttr(attr::Annotate)).bind("annotatedField"),
                     this);
  Finder->addMatcher(
      parmVarDecl(hasAttr(attr::Annotate)).bind("annotatedParameter"), this);
  Finder->addMatcher(
      callExpr(callee(functionDecl(
                   hasAnyParameter(parmVarDecl(hasAttr(attr::Annotate))))),
               unless(isInUnevaluatedContext()))
          .bind("annotatedCall"),
      this);
  Finder->addMatcher(
      cxxConstructExpr(hasDeclaration(cxxConstructorDecl(hasAnyParameter(
                           parmVarDecl(hasAttr(attr::Annotate))))),
                       unless(isInUnevaluatedContext()))
          .bind("annotatedCall"),
      this);
  Finder->addMatcher(
      cxxCtorInitializer(forField(hasAttr(attr::Annotate)))
          .bind("annotatedInitializer"),
      this);
  // Moving a whole object out, like `CState Old = fg_Move(mp_State)`, which
  // takes the entries of the collections it holds.
  Finder->addMatcher(cxxConstructExpr(hasDeclaration(cxxConstructorDecl(
                                          isMoveConstructor())),
                                      unless(isInUnevaluatedContext()))
                         .bind("moveFrom"),
                     this);
  // Swapping objects, `std::swap(mp_State, Other)`, assigns each of them, and
  // exchanging one, `std::exchange(mp_State, CState{})`, assigns the first.
  Finder->addMatcher(
      callExpr(
          argumentCountIs(2),
          callee(functionDecl(hasAnyName(vocabulary().SwapFunctions.names()))),
          unless(isInUnevaluatedContext()))
          .bind("swap"),
      this);
  // Also `std::ranges::swap(mp_State, Other)`, a call of the object that
  // customizes it.
  Finder->addMatcher(
      cxxOperatorCallExpr(hasOverloadedOperatorName("()"), argumentCountIs(3),
                          hasArgument(0, ignoringParenImpCasts(declRefExpr(
                                             to(varDecl(hasName("swap")))))),
                          unless(isInUnevaluatedContext()))
          .bind("swap"),
      this);
  Finder->addMatcher(
      callExpr(argumentCountIs(2),
               callee(functionDecl(
                   hasAnyName(vocabulary().ExchangeFunctions.names()))),
               unless(isInUnevaluatedContext()))
          .bind("exchange"),
      this);
  // Clearing a pointer that owns an object holding annotated collections,
  // like `mp_pState.f_Clear()` of a `TCUniquePointer<CState>`, destroys them,
  // and detaching it, `mp_pState.f_Detach()`, gives them to what can. So does
  // making a new one in its place, `mp_State.f_CreateNew()` of a
  // `TCOptional<CState>`, which destroys the one it holds first.
  Finder->addMatcher(
      callExpr(isMemberCallExpr(), callee(cxxMethodDecl(hasAnyName(
                            "f_Clear", "clear", "reset", "f_Reset", "f_Detach",
                            "release", "f_CreateNew", "emplace"))),
                        unless(isInUnevaluatedContext()))
          .bind("clearOwner"),
      this);
  // Destroying an object that holds them, `mp_State.~CState()`.
  Finder->addMatcher(callExpr(isMemberCallExpr(), callee(cxxDestructorDecl()),
                                       unless(isInUnevaluatedContext()))
                         .bind("destroy"),
                     this);
  // Making one again where it is, `new (&mp_State) CState{}` or
  // `std::construct_at(&mp_State)`, or destroying it, `std::destroy_at(
  // &mp_State)`.
  Finder->addMatcher(cxxNewExpr(unless(isInUnevaluatedContext()))
                         .bind("placement"),
                     this);
  // Also writing its bytes, `memset(&mp_State, 0, sizeof(mp_State))` or
  // `fg_MemClear(mp_State)`.
  Finder->addMatcher(callExpr(callee(functionDecl(hasAnyName(
                                  "::std::construct_at", "::std::destroy_at",
                                  "memset", "memcpy", "memmove", "bzero",
                                  "__builtin_memset", "__builtin_memcpy",
                                  "__builtin_memmove", "fg_MemClear",
                                  "fg_MemCopy", "fg_MemMove"))),
                              unless(isInUnevaluatedContext()))
                         .bind("placement"),
                     this);
  // An override restricted to phases, which callers of what it overrides
  // don't know about.
  Finder->addMatcher(cxxMethodDecl(isOverride()).bind("override"), this);
}

/// Where a pointer that the call \p Call gives back, the address of what it
/// is given as \p Child, `T const *fg_Pointer(T const &_Value) { return
/// &_Value; }`, can change it: the call, when it points to what isn't const,
/// or where the const is cast away, `const_cast<bool *>(fg_Pointer(Flag))`.
/// Null when it can't.
static const Expr *mutableAddressOf(const CallExpr *Call, const Expr *Child,
                                    ASTContext &Context) {
  if (!Call->getType()->isPointerType() ||
      !llvm::is_contained(returnedArguments(Call, /*Addressed=*/true), Child))
    return nullptr;
  if (!pointsToConst(Call->getType()))
    return Call;
  DynTypedNode Node = DynTypedNode::create(*Call);
  for (int Depth = 0; Depth < 8; ++Depth) {
    const auto Parents = instantiatedParents(Node, Context);
    if (Parents.empty())
      return nullptr;
    const auto *Cast = Parents[0].get<CastExpr>();
    if (!Cast && !Parents[0].get<ParenExpr>())
      return nullptr;
    if (Cast && Cast->getType()->isPointerType() &&
        !pointsToConst(Cast->getType()))
      return Cast;
    if (Cast && !Cast->getType()->isPointerType())
      return nullptr;
    Node = Parents[0];
  }
  return nullptr;
}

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
        Comma->getRHS()->IgnoreParenImpCasts() == Child->IgnoreParenImpCasts()) {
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

/// The type that a `return` or `co_return` in \p Parent gives the caller of
/// \p Use's function: its return type, or the value of its future. Null when
/// \p Parent is neither.
static QualType returnedType(const DynTypedNode &Parent, const Expr *Use,
                             ASTContext &Context) {
  const bool Return = Parent.get<ReturnStmt>() != nullptr;
  const bool Coreturn = Parent.get<CoreturnStmt>() != nullptr;
  if (!Return && !Coreturn)
    return QualType();
  // The function it returns from, also a lambda.
  const FunctionDecl *Enclosing = nullptr;
  DynTypedNode Node = DynTypedNode::create(*Use);
  for (int Depth = 0; Depth < 256 && !Enclosing; ++Depth) {
    const auto Parents = instantiatedParents(Node, Context);
    if (Parents.empty())
      return QualType();
    Node = Parents[0];
    if (const auto *Lambda = Node.get<LambdaExpr>())
      Enclosing = Lambda->getCallOperator();
    else
      Enclosing = Node.get<FunctionDecl>();
  }
  if (!Enclosing)
    return QualType();
  return Coreturn ? futureValueType(Enclosing->getReturnType())
                  : Enclosing->getReturnType();
}

/// The collections declared with DMibActorEntries that an object of \p Type
/// holds, also in its members and bases.
static void heldCollections(QualType Type,
                            llvm::SmallVectorImpl<const FieldDecl *> &Held);

/// The phase flag that an object of \p Type holds, also in the objects it
/// holds by value or owns through an owning pointer.
static const FieldDecl *heldPhaseFlag(QualType Type);

static QualType ownedType(const CXXRecordDecl *Record);

/// Whether what \p Type designates, an object or an array, is const.
static bool isConstData(QualType Type, const ASTContext &Context) {
  Type = Type.getNonReferenceType();
  if (Type.isConstQualified())
    return true;
  return Type->isArrayType() &&
         Context.getBaseElementType(Type).isConstQualified();
}

/// Whether \p Field is declared `DMibSetInConstructor`, which is verified as
/// const would be: not `mutable`, nor a reference, whose referent isn't part
/// of the object. A member that is const itself the compiler verifies.
static bool isFixedField(const FieldDecl *Field) {
  return !Field->isMutable() && !Field->getType()->isReferenceType() &&
         setInConstructor(Field);
}

/// The class whose constructors and destructor make and end \p Field: the
/// class that declares it, past the anonymous structs and unions it is in.
static const CXXRecordDecl *madeClassOf(const FieldDecl *Field) {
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
static bool isThisObject(const Expr *Object, bool Arrow) {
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
      return Values && !Values->empty() &&
             llvm::all_of(*Values, [](const Expr *Value) {
               return isa<CXXThisExpr>(Value->IgnoreParenImpCasts());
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
static bool calledInPlace(const LambdaExpr *Lambda, ASTContext &Context) {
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

namespace {
/// Where a statement runs (changeContextOf), for what changes a member that
/// only what makes or ends its object may change.
struct CChangeContext {
  /// What runs it: a function, the call operator of a lambda that runs where
  /// it is called, the member whose default initializer it is in, or the
  /// variable outside a function whose initializer it is in. Null when that
  /// can't be told.
  const Decl *Owner = nullptr;
  /// What a report names (diagnosticDecl), as \p WhereKind tells: 0 in it, 1
  /// in a lambda in it, 2 in its initializer.
  const NamedDecl *Where = nullptr;
  unsigned WhereKind = 0;
  /// The class whose objects it makes or ends: of a constructor or the
  /// destructor, and of a default member initializer, which runs in the
  /// constructors of its class.
  const CXXRecordDecl *Makes = nullptr;
  /// In a defaulted function, whose copy or move of the members is the
  /// operation that calls it, which is told there.
  bool Defaulted = false;
};
} // namespace

/// Whether \p S, in the body of \p Lambda, a coroutine, can run after the
/// lambda first suspends: after the first `co_await` or `co_yield` of its
/// body.
static bool afterFirstSuspension(const LambdaExpr *Lambda, const Stmt *S,
                                 ASTContext &Context) {
  const CXXMethodDecl *Operator = Lambda->getCallOperator();
  if (!Operator || !isa_and_nonnull<CoroutineBodyStmt>(Operator->getBody()))
    return false;
  const SourceManager &SM = Context.getSourceManager();
  SourceLocation First;
  TCRecursive<void(const Stmt *)> Visit = [&](const Stmt *Each) {
    if (!Each || isa<LambdaExpr>(Each))
      return;
    if (isa<CoawaitExpr, CoyieldExpr, DependentCoawaitExpr>(Each) &&
        (First.isInvalid() ||
         SM.isBeforeInTranslationUnit(Each->getBeginLoc(), First)))
      First = Each->getBeginLoc();
    for (const Stmt *Child : Each->children())
      Visit(Child);
  };
  Visit(Lambda->getCompoundStmtBody());
  return First.isValid() &&
         SM.isBeforeInTranslationUnit(First, S->getBeginLoc());
}

/// Where \p S runs (CChangeContext): in the innermost function around it; a
/// lambda's body in the lambda's call operator, unless the lambda is called
/// where it is made (calledInPlace), and a capture initializer where the
/// lambda is made; a member initializer of a constructor in the constructor,
/// a default member initializer in the constructors of its class, and the
/// initializer of a variable outside a function in none.
static CChangeContext changeContextOf(const Stmt *S, ASTContext &Context) {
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
      // first suspends.
      if (FromBody && !Result.Owner &&
          (!calledInPlace(Lambda, Context) ||
           afterFirstSuspension(Lambda, S, Context)))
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
static bool isWithin(const Stmt *Inner, const Stmt *Outer,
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
/// points to, of an iterator what its `operator*` gives.
static bool leadsToConstData(QualType Type, const ASTContext &Context) {
  Type = Type.getNonReferenceType();
  if (Type->isPointerType())
    return isConstData(Type->getPointeeType(), Context);
  const auto *Record = Type->getAsCXXRecordDecl();
  if (!Record || !Record->hasDefinition())
    return false;
  const DeclarationName Star =
      Context.DeclarationNames.getCXXOperatorName(OO_Star);
  llvm::SmallVector<const CXXRecordDecl *, 4> Work{Record->getDefinition()};
  for (int Step = 0; !Work.empty() && Step < 16; ++Step) {
    const CXXRecordDecl *Class = Work.pop_back_val();
    // Const only when each of them gives what is const, whatever the order
    // they are declared in.
    bool Any = false;
    bool AllConst = true;
    for (const NamedDecl *Found : Class->lookup(Star)) {
      const auto *Method = dyn_cast<CXXMethodDecl>(Found->getUnderlyingDecl());
      if (!Method)
        continue;
      Any = true;
      const QualType Result = Method->getReturnType();
      AllConst &= isConstData(Result, Context) ||
                  (Result->isPointerType() &&
                   isConstData(Result->getPointeeType(), Context));
    }
    if (Any)
      return AllConst;
    for (const CXXBaseSpecifier &Base : Class->bases())
      if (const CXXRecordDecl *BaseClass = Base.getType()->getAsCXXRecordDecl();
          BaseClass && BaseClass->hasDefinition())
        Work.push_back(BaseClass->getDefinition());
  }
  return false;
}

/// Whether replacing an object of \p Type as a whole is the defaulted
/// assignment of its members: no assignment of it is provided by the user,
/// whose body is checked where it is.
static bool replacedByDefault(QualType Type) {
  const auto *Record = Type.getNonReferenceType()->getAsCXXRecordDecl();
  if (!Record || !Record->hasDefinition())
    return false;
  // The move assignment a swap or an exchange runs, or without one, the copy
  // assignment.
  const CXXMethodDecl *Move = nullptr;
  const CXXMethodDecl *Copy = nullptr;
  for (const CXXMethodDecl *Method : Record->getDefinition()->methods()) {
    if (Method->isMoveAssignmentOperator() && !Method->isDeleted())
      Move = Method;
    else if (Method->isCopyAssignmentOperator() && !Method->isDeleted())
      Copy = Method;
  }
  const CXXMethodDecl *Runs = Move ? Move : Copy;
  return !Runs || !Runs->isUserProvided();
}

static void fixedFieldsHeld(QualType Type, ActorPhaseCheck::EHolderChange Kind,
                            llvm::SmallVectorImpl<const FieldDecl *> &Held);

void ActorPhaseCheck::check(const MatchFinder::MatchResult &Result) {
  // Nothing in a translation unit with an error that stops it from compiling
  // (hasUncompilableErrors): no flow is built there, and what the errors leave
  // can't be relied on.
  if (hasUncompilableErrors(*Result.Context))
    return;
  if (Repeated.repeated(Result))
    return;
  ASTContext &Context = *Result.Context;
  // What a template is instantiated as, not the template, whose types and
  // calls its instantiations tell.
  for (const auto &[Id, Node] : Result.Nodes.getMap())
    if (isInTemplatePattern(Node, Context))
      return;
  auto Unevaluated = [&](const Stmt *S) {
    return !runsWhereItIs(S, Context);
  };
  if (const auto *Ref = Result.Nodes.getNodeAs<DeclRefExpr>("functionRef")) {
    const auto *Function = cast<FunctionDecl>(Ref->getDecl());
    // A pointer to the defaulted assignment of an object that holds members
    // declared `DMibSetInConstructor`, through which it can be replaced
    // anywhere.
    if (const auto *Method = dyn_cast<CXXMethodDecl>(Function);
        Method && Method->isDefaulted() &&
        (Method->isCopyAssignmentOperator() ||
         Method->isMoveAssignmentOperator()) &&
        !Unevaluated(Ref)) {
      const Expr *Child = nullptr;
      const auto *Address = parentOf(Ref, Context, Child).get<UnaryOperator>();
      llvm::SmallVector<const FieldDecl *, 4> Fields;
      fixedFieldsHeld(Context.getCanonicalTagType(Method->getParent()),
                      EHolderChange::Replaced, Fields);
      if (Address && Address->getOpcode() == UO_AddrOf && !Fields.empty())
        diag(Ref->getBeginLoc(),
             "a pointer to the defaulted assignment of %0, which replaces %1, "
             "declared to change only while its object is made "
             "(DMibSetInConstructor), is taken here, through which it can be "
             "replaced anywhere")
            << Method->getParent() << Fields.front();
      return;
    }
    if (std::optional<unsigned> Phases =
            annotatedPhases(Function, AnnotationActorPhase);
        Phases && !Unevaluated(Ref))
      checkPhaseUse(Ref, Function, *Phases & ~ActorPhase_Owner, Context);
    return;
  }
  // A member or parameter declared `DMibActorEntriesOf` names a member of its
  // class, and a member's in-class initializer gives it an entry of that.
  for (const char *Bound : {"annotatedField", "annotatedParameter"})
    if (const auto *Declared = Result.Nodes.getNodeAs<DeclaratorDecl>(Bound)) {
      const std::optional<StringRef> Name = entriesOfName(Declared);
      if (!Name)
        return;
      if (!entriesOf(Declared)) {
        const DeclContext *Class = Declared->getDeclContext();
        if (const auto *Method = dyn_cast<CXXMethodDecl>(Class))
          Class = Method->getParent();
        if (const auto *Record = dyn_cast<CXXRecordDecl>(Class))
          diag(Declared->getLocation(),
               "%0 is declared to hold entries of '%1' (DMibActorEntriesOf), "
               "but %2 has no member named so")
              << Declared << *Name << Record;
        else
          diag(Declared->getLocation(),
               "%0 is declared to hold entries of '%1' (DMibActorEntriesOf), "
               "but only a member, or a parameter of a member function, can "
               "be")
              << Declared << *Name;
        return;
      }
      if (const auto *Field = dyn_cast<FieldDecl>(Declared);
          Field && Field->getInClassInitializer() &&
          (Field->getType()->isPointerType() ||
           Field->getType()->isReferenceType()))
        checkEntriesOfValue(Field->getInClassInitializer(), Field, Context);
      return;
    }
  if (const auto *Call = Result.Nodes.getNodeAs<Expr>("annotatedCall")) {
    if (Unevaluated(Call))
      return;
    const FunctionDecl *Callee = nullptr;
    llvm::ArrayRef<const Expr *> Arguments;
    unsigned Offset = 0;
    if (const auto *Function = dyn_cast<CallExpr>(Call)) {
      Callee = Function->getDirectCallee();
      Arguments = llvm::ArrayRef(Function->getArgs(), Function->getNumArgs());
      Offset = argumentShift(Function, Callee);
    } else if (const auto *Construct = dyn_cast<CXXConstructExpr>(Call)) {
      Callee = Construct->getConstructor();
      Arguments =
          llvm::ArrayRef(Construct->getArgs(), Construct->getNumArgs());
    }
    if (!Callee)
      return;
    for (unsigned iArgument = Offset; iArgument < Arguments.size();
         ++iArgument)
      if (const ParmVarDecl *Parameter =
              iArgument - Offset < Callee->getNumParams()
                  ? Callee->getParamDecl(iArgument - Offset)
                  : nullptr;
          Parameter && entriesOf(Parameter))
        checkEntriesOfValue(Arguments[iArgument], Parameter, Context);
    return;
  }
  if (const auto *Initializer =
          Result.Nodes.getNodeAs<CXXCtorInitializer>("annotatedInitializer")) {
    if (const FieldDecl *Field = Initializer->getMember();
        Field && Initializer->getInit() && entriesOf(Field) &&
        (Field->getType()->isPointerType() ||
         Field->getType()->isReferenceType()))
      checkEntriesOfValue(Initializer->getInit(), Field, Context);
    return;
  }
  if (const auto *Cast = Result.Nodes.getNodeAs<ExplicitCastExpr>("constCast")) {
    // A C-style cast that casts const away, to a reference or pointer.
    if (isa<CStyleCastExpr>(Cast)) {
      const QualType To = Cast->getTypeAsWritten();
      const QualType From = Cast->getSubExpr()->IgnoreParenImpCasts()->getType();
      auto Pointee = [](QualType Type) {
        return Type->isPointerType() ? Type->getPointeeType()
                                     : Type.getNonReferenceType();
      };
      if ((!To->isPointerType() && !To->isReferenceType()) ||
          !Pointee(From).isConstQualified() || Pointee(To).isConstQualified())
        return;
    }
    // A getter whose body can be seen, which returns only a member of its
    // object, `bool const &f_Status() const { return m_bStopping; }`, also
    // through a local reference to what it gives, `auto const &Alias =
    // f_Items();`.
    // Also what a pointer it gives points to, `*f_Items()`, and a local
    // pointer to it, `auto pItems = f_Items();`, what it holds there.
    const Expr *Source = Cast->getSubExpr()->IgnoreParenImpCasts();
    for (int Depth = 0; Depth < 8; ++Depth) {
      if (const auto *Deref = dyn_cast<UnaryOperator>(Source);
          Deref && Deref->getOpcode() == UO_Deref) {
        Source = Deref->getSubExpr()->IgnoreParenImpCasts();
        continue;
      }
      const auto *Ref = dyn_cast<DeclRefExpr>(Source);
      const auto *Alias = Ref ? dyn_cast<VarDecl>(Ref->getDecl()) : nullptr;
      if (!Alias || !Alias->hasLocalStorage() || isa<ParmVarDecl>(Alias) ||
          !Alias->getInit())
        break;
      const Expr *Value = Alias->getType()->isReferenceType() ? Alias->getInit()
                          : Alias->getType()->isPointerType()
                              ? assignedValueAt(Alias, Ref)
                              : nullptr;
      if (!Value)
        break;
      Source = Value->IgnoreParenImpCasts();
    }
    const CMemberCall Getter = memberCallOf(Source);
    // Of the body that runs (calledDefinition).
    const FunctionDecl *Definition =
        Getter ? calledDefinition(Getter) : nullptr;
    const Stmt *Body = Definition ? Definition->getBody() : nullptr;
    // Each of its returns, also through a local reference to the member,
    // `bool const &Alias = m_bStopping; return Alias;`, gives the same one.
    const FieldDecl *Field = nullptr;
    bool Other = false;
    TCRecursive<void(const Stmt *)> Returns = [&](const Stmt *S) {
      if (!S || Other || isa<LambdaExpr>(S))
        return;
      if (const auto *Return = dyn_cast<ReturnStmt>(S)) {
        const Expr *Returned =
            Return->getRetValue()
                ? Return->getRetValue()->IgnoreParenImpCasts()
                : nullptr;
        for (int Depth = 0; Returned && Depth < 8; ++Depth) {
          const auto *Ref = dyn_cast<DeclRefExpr>(Returned);
          const auto *Alias = Ref ? dyn_cast<VarDecl>(Ref->getDecl()) : nullptr;
          if (!Alias || !Alias->hasLocalStorage() ||
              !Alias->getType()->isReferenceType() || !Alias->getInit())
            break;
          Returned = Alias->getInit()->IgnoreParenImpCasts();
        }
        if (const auto *Address = dyn_cast_or_null<UnaryOperator>(Returned);
            Address && Address->getOpcode() == UO_AddrOf)
          Returned = Address->getSubExpr()->IgnoreParenImpCasts();
        const auto *Member = dyn_cast_or_null<MemberExpr>(Returned);
        const auto *Returning =
            Member &&
                    isa<CXXThisExpr>(Member->getBase()->IgnoreParenImpCasts())
                ? dyn_cast<FieldDecl>(Member->getMemberDecl())
                : nullptr;
        if (!Returning || (Field && Field != Returning))
          Other = true;
        else
          Field = Returning;
        return;
      }
      for (const Stmt *Child : keptChildren(S))
        Returns(Child);
    };
    Returns(Body);
    if (!Field || Other)
      return;
    // What is done through the cast is done with the member of the object
    // the getter is called on.
    const Expr *Through = Cast;
    if (Cast->getType()->isPointerType())
      if (const auto *Deref = parentOf(Cast, Context, Through)
                                  .get<UnaryOperator>();
          Deref && Deref->getOpcode() == UO_Deref)
        Through = Deref;
    if (annotatedPhases(Field, AnnotationActorPhaseFlag))
      checkFlagUse(Through, Field, Context);
    else if (std::optional<unsigned> Phases =
                 annotatedPhases(Field, AnnotationActorEntries))
      checkEntriesUse(Through, Field, *Phases, Context, 0,
                      Getter->getImplicitObjectArgument());
    return;
  }
  if (const auto *Ref = Result.Nodes.getNodeAs<DeclRefExpr>("fieldRef")) {
    // Through a pointer to a non-const member, the flag can be cleared and the
    // collection changed anywhere, also on another object.
    const auto *Field = cast<FieldDecl>(Ref->getDecl());
    const bool Flag = annotatedPhases(Field, AnnotationActorPhaseFlag).has_value();
    const bool Entries =
        annotatedPhases(Field, AnnotationActorEntries).has_value();
    // Also of a member declared `DMibSetInConstructor`.
    const bool Fixed = !Flag && !Entries && isFixedField(Field);
    if ((!Flag && !Entries && !Fixed) || Unevaluated(Ref))
      return;
    const Expr *Child = nullptr;
    const auto *Address = parentOf(Ref, Context, Child).get<UnaryOperator>();
    if (!Address || Address->getOpcode() != UO_AddrOf)
      return;
    // As what it is converted to, like `bool const CApp::*`.
    const Expr *Converted = nullptr;
    const DynTypedNode Held = parentOf(Address, Context, Converted);
    const auto *Pointer = Converted->getType()->getAs<MemberPointerType>();
    if (!Pointer)
      return;
    // Of a member declared `DMibSetInConstructor`, as of a const member: a
    // pointer to const isn't followed. One that isn't const, in a constructor
    // or the destructor of its class applied right away to the object it
    // makes or ends, `this->*&CApp::m_Value = 1`, is a use of the member
    // there; any other is reported.
    if (Fixed) {
      if (Pointer->getPointeeType().isConstQualified())
        return;
      if (const auto *Applied = Held.get<BinaryOperator>();
          Applied && Applied->isPtrMemOp() && Applied->getRHS() == Converted &&
          changeContextOf(Ref, Context).Makes == madeClassOf(Field) &&
          isThisObject(Applied->getLHS(),
                       Applied->getOpcode() == BO_PtrMemI)) {
        checkFixedUse(Applied, Field, /*OnThis=*/true, Context);
        return;
      }
      diag(Ref->getBeginLoc(),
           "a pointer to %0, a member declared DMibSetInConstructor, is taken "
           "here, through which it can be changed anywhere; use the member "
           "directly, or take a pointer to const")
          << Field;
      return;
    }
    // To const, kept in a local whose const is cast away, `this->*
    // const_cast<bool CApp::*>(pFlag) = false`, which changes it too, also
    // cast right away.
    if (Pointer->getPointeeType().isConstQualified()) {
      const auto *Cast = Held.get<ExplicitCastExpr>();
      const auto *To =
          Cast ? Cast->getType()->getAs<MemberPointerType>() : nullptr;
      if (To && !To->getPointeeType().isConstQualified())
        goto CastAway;
      const auto *Local = Held.get<VarDecl>();
      const auto *Function =
          Local && Local->hasLocalStorage()
              ? dyn_cast_or_null<FunctionDecl>(Local->getParentFunctionOrMethod())
              : nullptr;
      if (!Function || !Function->getBody())
        return;
      // Also of a copy of it, `auto pCopy = pFlag`, also one assigned it.
      llvm::SmallPtrSet<const ValueDecl *, 4> Copies{Local};
      for (bool Added = true; Added && Copies.size() < 64;) {
        Added = false;
        TCRecursive<void(const Stmt *)> Collect = [&](const Stmt *S) {
          if (!S)
            return;
          auto IsCopy = [&](const Expr *E) {
            const auto *From =
                E ? dyn_cast<DeclRefExpr>(E->IgnoreParenImpCasts()) : nullptr;
            return From && Copies.contains(From->getDecl());
          };
          if (const auto *Declaration = dyn_cast<DeclStmt>(S))
            for (const Decl *Declared : Declaration->decls())
              if (const auto *Copy = dyn_cast<VarDecl>(Declared);
                  Copy && IsCopy(Copy->getInit()))
                Added |= Copies.insert(Copy).second;
          if (const auto *Assign = dyn_cast<BinaryOperator>(S);
              Assign && Assign->getOpcode() == BO_Assign &&
              IsCopy(Assign->getRHS()))
            if (const auto *Target = dyn_cast<DeclRefExpr>(
                    Assign->getLHS()->IgnoreParenImpCasts()))
              Added |= Copies.insert(Target->getDecl()).second;
          for (const Stmt *Child : keptChildren(S))
            Collect(Child);
        };
        Collect(Function->getBody());
      }
      bool CastAway = false;
      TCRecursive<void(const Stmt *)> Visit = [&](const Stmt *S) {
        if (!S || CastAway)
          return;
        if (const auto *Cast = dyn_cast<ExplicitCastExpr>(S))
          if (const auto *To = Cast->getType()->getAs<MemberPointerType>();
              To && !To->getPointeeType().isConstQualified())
            if (const auto *Ref = dyn_cast<DeclRefExpr>(
                    Cast->getSubExpr()->IgnoreParenImpCasts());
                Ref && Copies.contains(Ref->getDecl()))
              CastAway = true;
        for (const Stmt *Child : keptChildren(S))
          Visit(Child);
      };
      Visit(Function->getBody());
      if (!CastAway)
        return;
    }
  CastAway:
    diag(Ref->getBeginLoc(),
         "a pointer to %0, %select{the flag of a phase|a collection declared "
         "with DMibActorEntries}1, is taken here, through which it can be "
         "changed anywhere; use the member directly, or take a pointer to "
         "const")
        << Field << (Flag ? 0 : 1);
    return;
  }
  if (const auto *Ref = Result.Nodes.getNodeAs<DeclRefExpr>("bindingRef")) {
    const auto *Binding = cast<BindingDecl>(Ref->getDecl());
    // A binding of a copy, `auto [Items] = mp_State`, is its own.
    if (const auto *Decomposition =
            dyn_cast_or_null<VarDecl>(Binding->getDecomposedDecl());
        Decomposition && !Decomposition->getType()->isReferenceType())
      return;
    const auto *Member =
        Binding->getBinding()
            ? dyn_cast<MemberExpr>(Binding->getBinding()->IgnoreParenImpCasts())
            : nullptr;
    const auto *Field =
        Member ? dyn_cast<FieldDecl>(Member->getMemberDecl()) : nullptr;
    // A member that holds or points to entries of another member: what is
    // put in it through the name.
    if (Field && !Field->getType()->isReferenceType() && entriesOf(Field))
      checkEntriesOfFieldUse(Ref, Field, Context);
    // A member that never changes after its object is made: what is done
    // with the name, on the object the binding is of.
    if (Field && isFixedField(Field)) {
      const auto *Decomposition =
          dyn_cast_or_null<VarDecl>(Binding->getDecomposedDecl());
      checkFixedUse(Ref, Field,
                    Decomposition && Decomposition->getInit() &&
                        isThisObject(Decomposition->getInit(), false),
                    Context);
    }
    if (!Field ||
        (!annotatedPhases(Field, AnnotationActorPhaseFlag) &&
         !annotatedPhases(Field, AnnotationActorEntries)) ||
        Unevaluated(Ref))
      return;
    if (annotatedPhases(Field, AnnotationActorPhaseFlag))
      checkFlagUse(Ref, Field, Context);
    else if (std::optional<unsigned> Phases =
                 annotatedPhases(Field, AnnotationActorEntries))
      checkEntriesUse(Ref, Field, *Phases, Context, 0, Member->getBase());
    return;
  }
  if (const auto *Ref = Result.Nodes.getNodeAs<DeclRefExpr>("variableRef")) {
    if (annotatedPhases(Ref->getDecl(), AnnotationActorPhaseFlag) &&
        !Unevaluated(Ref))
      checkFlagUse(Ref, Ref->getDecl(), Context);
    return;
  }
  if (const auto *Move = Result.Nodes.getNodeAs<CXXConstructExpr>("moveFrom")) {
    if (Move->getNumArgs() < 1)
      return;
    // What is moved: given to `fg_Move`, `std::move` or cast to an rvalue.
    const Expr *Source = Move->getArg(0)->IgnoreParenImpCasts();
    if (const auto *Call = dyn_cast<CallExpr>(Source);
        Call && Call->getNumArgs() == 1 && (isMoveFunction(calleeName(Call))))
      Source = Call->getArg(0)->IgnoreParenImpCasts();
    else if (const auto *Cast = dyn_cast<CXXStaticCastExpr>(Source))
      Source = Cast->getSubExpr()->IgnoreParenImpCasts();
    // A defaulted move of an object, not a temporary, moves out the members
    // declared `DMibSetInConstructor` it holds; one provided by the user is
    // checked where it is.
    if (const CXXConstructorDecl *Constructor = Move->getConstructor();
        Constructor && Constructor->isDefaulted() && Source->isGLValue())
      checkFixedHolder(Move, Source, EHolderChange::MovedFrom, Context);
    // Each once, which a chain of conditionals of the same aliases, `auto
    // &rNext = bChoose ? rPrevious : rPrevious`, meets a number of times that
    // doubles with each.
    llvm::SmallPtrSet<const Expr *, 16> Checked;
    TCRecursive<void(const Expr *, int)> CheckSource = [&](const Expr *Source,
                                                             int Depth) {
      Source = Source->IgnoreParenImpCasts();
      if (!Checked.insert(Source).second)
        return;
      // Also through local references to it, `auto &State = mp_State`, each
      // bound to one declared before it, and either of a conditional,
      // `fg_Move(bChoose ? mp_First : mp_Second)`.
      for (int iAlias = 0; iAlias < 64; ++iAlias) {
        const auto *Ref = dyn_cast<DeclRefExpr>(Source);
        const auto *Alias = Ref ? dyn_cast<VarDecl>(Ref->getDecl()) : nullptr;
        if (!Alias || !Alias->hasLocalStorage() ||
            !Alias->getType()->isReferenceType() || !Alias->getInit())
          break;
        Source = Alias->getInit()->IgnoreParenImpCasts();
      }
      if (const auto *Conditional = dyn_cast<ConditionalOperator>(Source);
          Conditional && Conditional->isGLValue() && Depth < 256) {
        for (const Expr *Arm : keptArms(Conditional))
          CheckSource(Arm, Depth + 1);
        return;
      }
      // A whole object, not a collection itself, whose moves are its uses,
      // also through an owning pointer, `fg_Move(*mp_pState)`.
      const Expr *Moved = Source;
      if (const auto *Deref = dyn_cast<UnaryOperator>(Moved);
          Deref && Deref->getOpcode() == UO_Deref)
        Moved = Deref->getSubExpr()->IgnoreParenImpCasts();
      else if (const auto *Star = dyn_cast<CXXOperatorCallExpr>(Moved);
               Star && Star->getOperator() == OO_Star &&
               Star->getNumArgs() == 1)
        Moved = Star->getArg(0)->IgnoreParenImpCasts();
      // Also through a local pointer to the member, `auto *pState = &mp_State;
      // fg_Move(*pState)`, what it points to where it is used.
      for (int iPointer = 0; iPointer < 4; ++iPointer) {
        const auto *Ref = dyn_cast<DeclRefExpr>(Moved);
        const auto *Pointer = Ref ? dyn_cast<VarDecl>(Ref->getDecl()) : nullptr;
        if (!Pointer || !Pointer->hasLocalStorage() ||
            !Pointer->getType()->isPointerType() || isa<ParmVarDecl>(Pointer))
          break;
        const Expr *Value = assignedValueAt(Pointer, Ref);
        if (!Value)
          break;
        Value = Value->IgnoreParenImpCasts();
        if (const auto *Address = dyn_cast<UnaryOperator>(Value);
            Address && Address->getOpcode() == UO_AddrOf)
          Moved = Address->getSubExpr()->IgnoreParenImpCasts();
        else
          Moved = Value;
      }
      // A member of the object, or what a helper is given by reference that
      // can be it, `State stolen(fg_Move(_State))` of `void fg_Steal(State
      // &_State)`.
      const auto *Member = dyn_cast<MemberExpr>(Moved);
      const auto *Given = dyn_cast<DeclRefExpr>(Moved);
      const auto *Parameter =
          Given ? dyn_cast<ParmVarDecl>(Given->getDecl()) : nullptr;
      if (!(Member && !annotatedPhases(Member->getMemberDecl(),
                                       AnnotationActorEntries)) &&
          !(Parameter && Parameter->getType()->isLValueReferenceType() &&
            !Parameter->getType().getNonReferenceType().isConstQualified()))
        return;
      llvm::SmallVector<const FieldDecl *, 4> Collections;
      heldCollections(Source->getType().getNonReferenceType(), Collections);
      // Also the flag of a phase it holds, also through an owning pointer.
      const FieldDecl *Flag =
          heldPhaseFlag(Source->getType().getNonReferenceType());
      if (Collections.empty() && !Flag)
        return;
      if (const FunctionDecl *Enclosing = enclosingPhaseFunction(Move, Context);
          Enclosing && Enclosing->isDefaulted())
        return;
      for (const FieldDecl *Collection : Collections)
        checkChange(Move, Source, nullptr, Collection,
                    *annotatedPhases(Collection, AnnotationActorEntries),
                    Context);
      if (Flag)
        diag(
            Move->getBeginLoc(),
            "moving the object out takes %0, the flag of a phase, which is "
            "only ever set to true, so that what runs in the phase can rely on "
            "it staying set")
            << Flag;
    };
    CheckSource(Source, 0);
    return;
  }
  if (const CMemberCall Clear =
          memberCallOf(Result.Nodes.getNodeAs<CallExpr>("clearOwner"))) {
    const Expr *Owner = Clear->getImplicitObjectArgument();
    const CXXRecordDecl *Record =
        Owner ? Owner->getType().getNonReferenceType()->getAsCXXRecordDecl()
              : nullptr;
    // Of a pointer that owns the object, which `operator->` reaches; or of a
    // record that holds it by value, `TCOptional<CState>`, by a member
    // function that isn't const and whose body can't be seen, which can
    // replace what it holds.
    const CXXMethodDecl *Method = Clear->getMethodDecl();
    if (Record && Record->hasDefinition() &&
        (!ownedType(Record->getDefinition()).isNull() ||
         (Method && !Method->isConst() && !Method->hasBody())))
      checkFlagHolderAssignment(Clear, Owner, Context);
    return;
  }
  if (const CMemberCall Destroy =
          memberCallOf(Result.Nodes.getNodeAs<CallExpr>("destroy"))) {
    if (const Expr *Object = Destroy->getImplicitObjectArgument()) {
      checkFlagHolderAssignment(Destroy, Object, Context);
    }
    return;
  }
  if (const auto *Placement = Result.Nodes.getNodeAs<Expr>("placement")) {
    const Expr *Address = nullptr;
    if (const auto *New = dyn_cast<CXXNewExpr>(Placement))
      Address = New->getNumPlacementArgs() >= 1 ? New->getPlacementArg(0)
                                                : nullptr;
    else if (const auto *Call = dyn_cast<CallExpr>(Placement))
      Address = Call->getNumArgs() >= 1 ? Call->getArg(0) : nullptr;
    // Also through a cast or a local pointer to it, `auto *pState = &m_State;
    // memset(pState, ...)`, where it is given.
    for (int Depth = 0; Address && Depth < 16; ++Depth) {
      const Expr *Inner = Address->IgnoreParenImpCasts();
      if (const auto *Cast = dyn_cast<ExplicitCastExpr>(Inner)) {
        Address = Cast->getSubExpr();
        continue;
      }
      const auto *Ref = dyn_cast<DeclRefExpr>(Inner);
      const auto *Local = Ref ? dyn_cast<VarDecl>(Ref->getDecl()) : nullptr;
      if (!Local || !Local->hasLocalStorage() || isa<ParmVarDecl>(Local) ||
          !Local->getType()->isPointerType())
        break;
      const Expr *Value = assignedValueAt(Local, Ref);
      if (!Value)
        break;
      Address = Value;
    }
    const auto *Unary =
        Address ? dyn_cast<UnaryOperator>(Address->IgnoreParenImpCasts())
                : nullptr;
    if (Unary && Unary->getOpcode() == UO_AddrOf)
      checkFlagHolderAssignment(Placement, Unary->getSubExpr(), Context);
    // Given by reference, `fg_MemClear(mp_State)`.
    else if (Address && Address->IgnoreParenImpCasts()->isGLValue() &&
             Address->IgnoreParenImpCasts()->getType()->isRecordType())
      checkFlagHolderAssignment(Placement, Address->IgnoreParenImpCasts(),
                                Context);
    return;
  }
  if (const auto *Swap = Result.Nodes.getNodeAs<CallExpr>("swap")) {
    // Not the swap of a class, a member function of it, which is checked
    // where it assigns its members.
    if (const auto [Left, Right] = swappedArguments(Swap); Left) {
      // Not a swap written for the class, whose body is checked where it is.
      const FunctionDecl *Callee = Swap->getDirectCallee();
      const bool Written = Callee && !Callee->isInStdNamespace() &&
                           !Callee->isTemplateInstantiation() &&
                           Callee->getIdentifier() &&
                           identifierTextOf(Callee) != "fg_Swap";
      if (!Written && replacedByDefault(Left->getType())) {
        checkFixedHolder(Swap, Left, EHolderChange::Replaced, Context);
        checkFixedHolder(Swap, Right, EHolderChange::Replaced, Context);
      }
      checkFlagHolderAssignment(Swap, Left, Context);
      checkFlagHolderAssignment(Swap, Right, Context);
    }
    return;
  }
  if (const auto *Exchange = Result.Nodes.getNodeAs<CallExpr>("exchange")) {
    if (replacedByDefault(Exchange->getArg(0)->getType()))
      checkFixedHolder(Exchange, Exchange->getArg(0), EHolderChange::Replaced,
                       Context);
    checkFlagHolderAssignment(Exchange, Exchange->getArg(0), Context);
    return;
  }
  if (const auto *Assignment = Result.Nodes.getNodeAs<Expr>("assignment")) {
    const Expr *Target = nullptr;
    if (const auto *Call = dyn_cast<CXXOperatorCallExpr>(Assignment))
      Target = Call->getNumArgs() >= 1 ? Call->getArg(0) : nullptr;
    else if (const CMemberCall Call = memberCallOf(Assignment))
      Target = Call->getImplicitObjectArgument();
    else if (const auto *Binary = dyn_cast<BinaryOperator>(Assignment))
      Target = Binary->getLHS();
    // A defaulted assignment of an object replaces the members declared
    // `DMibSetInConstructor` it holds, and of a move, also those of what it
    // moves from; one provided by the user is checked where it is.
    const auto *Call = dyn_cast<CallExpr>(Assignment);
    if (const auto *Method = Call ? dyn_cast_or_null<CXXMethodDecl>(
                                        Call->getDirectCallee())
                                  : nullptr;
        Target && Method && Method->isDefaulted()) {
      checkFixedHolder(Assignment, Target, EHolderChange::Replaced, Context);
      const Expr *Source =
          Call->getArg(Call->getNumArgs() - 1)->IgnoreParenImpCasts();
      if (const auto *Moved = dyn_cast<CallExpr>(Source);
          Moved && Moved->getNumArgs() == 1 &&
          isMoveFunction(calleeName(Moved)))
        Source = Moved->getArg(0)->IgnoreParenImpCasts();
      if (Method->isMoveAssignmentOperator() && Source->isGLValue())
        checkFixedHolder(Assignment, Source, EHolderChange::MovedFrom,
                         Context);
    }
    if (Target)
      checkFlagHolderAssignment(Assignment, Target, Context);
    return;
  }
  if (const auto *Method = Result.Nodes.getNodeAs<CXXMethodDecl>("override")) {
    // Also of an instantiation, `CApp<CBase>::f_Clear`, whose template can't
    // tell what it overrides, which is reported where it is written.
    if (!Method->isFirstDecl())
      return;
    // Its phases, also annotated on a later declaration, like its definition,
    // or inherited from one of the functions it overrides: its body runs in
    // them, but callers of one that isn't annotated may call it in any phase.
    std::optional<unsigned> Phases;
    for (const FunctionDecl *Redeclaration : Method->redecls()) {
      if (std::optional<unsigned> Own =
              annotatedPhases(Redeclaration, AnnotationActorPhase))
        Phases = Phases.value_or(0) | *Own;
    }
    if (!Phases)
      return;
    for (const CXXMethodDecl *Overridden : Method->overridden_methods()) {
      if (annotatedPhases(Overridden, AnnotationActorPhase))
        continue;
      diag(Method->getLocation(),
           "%0 runs only in %1, but overrides %q2, which callers may call "
           "in any phase; declare %q2 with DMibActorPhase of the same phases")
          << diagnosticDecl(Method) << phaseNames(*Phases)
          << diagnosticDecl(Overridden);
      return;
    }
    return;
  }
  const auto *Member = Result.Nodes.getNodeAs<MemberExpr>("member");
  if (!Member)
    return;
  const ValueDecl *Decl = Member->getMemberDecl();
  // A member that never changes after its object is made, declared
  // `DMibSetInConstructor` or const itself, which coroutines keep what they
  // look up in across suspensions (malterlib-coroutine-actor-reference):
  // changed only by what makes or ends it.
  if (const auto *Field = dyn_cast<FieldDecl>(Decl);
      Field && isFixedField(Field))
    checkFixedUse(Member, Field,
                  isThisObject(Member->getBase(), Member->isArrow()), Context);
  // A member that holds or points to entries of another member: what is put
  // in it.
  if (const auto *Field = dyn_cast<FieldDecl>(Decl);
      Field && !Field->getType()->isReferenceType() && entriesOf(Field))
    checkEntriesOfFieldUse(Member, Field, Context);
  // Only a member that is annotated, which most aren't.
  if (!(isa<CXXMethodDecl>(Decl) &&
        annotatedPhases(Decl, AnnotationActorPhase)) &&
      !annotatedPhases(Decl, AnnotationActorPhaseFlag) &&
      !(isa<FieldDecl>(Decl) && annotatedPhases(Decl, AnnotationActorEntries)))
    return;
  if (Unevaluated(Member))
    return;
  // What a defaulted copy or move does to the members is the copy or move of
  // the whole object, which isn't a use of a member.
  if (const FunctionDecl *Enclosing = enclosingPhaseFunction(Member, Context);
      Enclosing && Enclosing->isDefaulted())
    return;
  if (const auto *Method = dyn_cast<CXXMethodDecl>(Decl)) {
    if (std::optional<unsigned> Phases =
            annotatedPhases(Method, AnnotationActorPhase)) {
      if (!isOwnActorObject(Member->isImplicitAccess() ? nullptr
                                                       : Member->getBase(),
                            &Context)) {
        diag(Member->getMemberLoc(),
             "%0 runs only in the %1 phase%s2 of its actor, but is used here "
             "on another object, which may not be in %select{that phase|those "
             "phases}3")
            << diagnosticDecl(Method) << phaseNames(*Phases & ~ActorPhase_Owner)
            << llvm::popcount(*Phases & ~ActorPhase_Owner)
            << (llvm::popcount(*Phases & ~ActorPhase_Owner) > 1);
        return;
      }
      checkPhaseUse(Member, Method, *Phases & ~ActorPhase_Owner, Context);
    }
    return;
  }
  if (annotatedPhases(Decl, AnnotationActorPhaseFlag)) {
    checkFlagUse(Member, Decl, Context);
    return;
  }
  if (const auto *Field = dyn_cast<FieldDecl>(Decl)) {
    if (std::optional<unsigned> Phases =
            annotatedPhases(Field, AnnotationActorEntries))
      checkEntriesUse(Member, Field, *Phases, Context, 0, nullptr);
  }
}

void ActorPhaseCheck::checkPhaseUse(const Expr *Use,
                                    const FunctionDecl *Function,
                                    unsigned Phases, ASTContext &Context) {
  // A pointer to a member function is only called right away on the own
  // object, like `(this->*&CApp::fp_DestroyAll)()`: one that escapes can be
  // called later, outside of the phase, or on another object.
  // One with an explicit object, `void f_Clear(this CApp &_This)`, is called
  // directly by its name, `f_Clear()`, on the object it is given first.
  bool CalledDirectly = false;
  if (const auto *Method = dyn_cast<CXXMethodDecl>(Function);
      Method && Method->isExplicitObjectMemberFunction() &&
      isa<DeclRefExpr>(Use)) {
    const Expr *Child = nullptr;
    const auto *Call = parentOf(Use, Context, Child).get<CallExpr>();
    if (Call && Call->getCallee()->IgnoreParenImpCasts() ==
                    Child->IgnoreParenImpCasts() &&
        Call->getNumArgs() >= 1) {
      if (!isOwnActorObject(Call->getArg(0), &Context)) {
        diag(Use->getBeginLoc(),
             "%0 runs only in the %1 phase%s2 of its actor, but is used here "
             "on another object, which may not be in %select{that phase|those "
             "phases}3")
            << diagnosticDecl(Function) << phaseNames(Phases) << llvm::popcount(Phases)
            << (llvm::popcount(Phases) > 1);
        return;
      }
      CalledDirectly = true;
    }
  }
  if (const auto *Method = dyn_cast<CXXMethodDecl>(Function);
      Method && !Method->isStatic() && isa<DeclRefExpr>(Use) &&
      !CalledDirectly) {
    const Expr *Child = nullptr;
    DynTypedNode Parent = parentOf(Use, Context, Child);
    if (const auto *Address = Parent.get<UnaryOperator>();
        Address && Address->getOpcode() == UO_AddrOf)
      Parent = parentOf(Address, Context, Child);
    const auto *Binary = Parent.get<BinaryOperator>();
    if (!Binary || !Binary->isPtrMemOp() ||
        Binary->getRHS()->IgnoreParenImpCasts() != Child->IgnoreParenImpCasts()) {
      diag(Use->getBeginLoc(),
           "%0 runs only in the %1 phase%s2 of its actor, but a pointer to it "
           "is taken here, which can be called outside of %select{it|them}3 "
           "or on another object; call it directly")
          << diagnosticDecl(Function) << phaseNames(Phases) << llvm::popcount(Phases)
          << (llvm::popcount(Phases) > 1);
      return;
    }
    if (!isOwnActorObject(Binary->getLHS(), &Context)) {
      diag(Use->getBeginLoc(),
           "%0 runs only in the %1 phase%s2 of its actor, but is used here on "
           "another object, which may not be in %select{that phase|those "
           "phases}3")
          << diagnosticDecl(Function) << phaseNames(Phases) << llvm::popcount(Phases)
          << (llvm::popcount(Phases) > 1);
      return;
    }
  }
  // A static or free function of the phase gets the actor as an argument,
  // like `fs_DestroyEntries(pThis)`: it must be the own object, which is in
  // the phase.
  if (const auto *Method = dyn_cast<CXXMethodDecl>(Function);
      !Method || Method->isStatic()) {
    const Expr *Child = nullptr;
    DynTypedNode Parent = parentOf(Use, Context, Child);
    const auto *Call = Parent.get<CallExpr>();
    // A pointer to it can be called by another actor, outside of the phase.
    if (!Call || Call->getCallee()->IgnoreParenImpCasts() !=
                     Child->IgnoreParenImpCasts()) {
      diag(Use->getBeginLoc(),
           "%0 runs only in the %1 phase%s2 of its actor, but a pointer to it "
           "is taken here, which can be called outside of %select{it|them}3 "
           "or on another object; call it directly")
          << diagnosticDecl(Function) << phaseNames(Phases) << llvm::popcount(Phases)
          << (llvm::popcount(Phases) > 1);
      return;
    }
    {
      // The actor object that \p Type, a pointer or an object, is of.
      auto ActorOf = [](QualType Type) -> const CXXRecordDecl * {
        const CXXRecordDecl *Record = Type->isPointerType()
                                          ? Type->getPointeeCXXRecordDecl()
                                          : Type->getAsCXXRecordDecl();
        return Record && isActorClass(Record) ? Record : nullptr;
      };
      // Also what is part of another actor, `&pOther->m_State`, which isn't
      // in the phase either, also through a local alias of it, `auto *pState
      // = &pOther->m_State`, a cast, a comma, either value of a conditional,
      // or the one a constant condition chooses, and what a member function
      // of it gives a pointer or reference to, `pOther->f_GetData()`: what
      // is in an actor (objectRelation), held by value or within, not through
      // a pointer it holds, that isn't in the own one.
      // Not a local pointer to an actor, whose storage is the local's, not
      // the actor's, `fg_Reset(&pLocal)`: what it points to is what it was
      // pointed to, followed from its values.
      // Of each alternative, through casts, commas, conditionals, also by a
      // constant condition, local aliases and what helpers give back, as
      // objectRelation follows them, relative to another actor only: an
      // object of an actor that isn't the own one (isOwnActorObject), so
      // that the own object and what is no actor's, `b ? &m_State : &Local`,
      // aren't another's, also as `static_cast<CState *>(...)` or through
      // `auto *pState = ...`.
      auto OfAnotherActor = [&](const Expr *Argument) {
        const CObjectRelation OfOther = pointeeRelation(
            Argument,
            [&](const Expr *E) {
              if (const auto *Ref = dyn_cast<DeclRefExpr>(E))
                if (const auto *Local = dyn_cast<VarDecl>(Ref->getDecl());
                    Local && Local->hasLocalStorage() &&
                    !isa<ParmVarDecl>(Local) &&
                    Local->getType()->isPointerType())
                  return false;
              return ActorOf(E->getType()) != nullptr &&
                     !isOwnActorObject(E, &Context);
            },
            &Context);
        return OfOther.Kind != EObjectRelation::Unrelated &&
               !OfOther.bThroughPointer && !isCopyStorage(OfOther);
      };
      for (const Expr *Argument : Call->arguments()) {
        if (ActorOf(Argument->getType()) ? isOwnActorObject(Argument, &Context)
                                         : !OfAnotherActor(Argument))
          continue;
        diag(Argument->getBeginLoc(),
             "%0 runs only in the %1 phase%s2 of its actor, but is given "
             "another object here, which may not be in %select{that phase|"
             "those phases}3")
            << diagnosticDecl(Function) << phaseNames(Phases) << llvm::popcount(Phases)
            << (llvm::popcount(Phases) > 1);
        return;
      }
    }
  }
  const FunctionDecl *Enclosing = enclosingPhaseFunction(Use, Context);
  // A default member initializer runs in the constructor, in no phase.
  if (!Enclosing) {
    diag(Use->getBeginLoc(),
         "%0 runs only in the %1 phase%s2 of the actor, but is used here "
         "outside of a function, like in a default member initializer, which "
         "runs outside of %select{it|them}3")
        << diagnosticDecl(Function) << phaseNames(Phases) << llvm::popcount(Phases)
        << (llvm::popcount(Phases) > 1);
    return;
  }
  const unsigned Current = contextPhases(Enclosing);
  if (Current && !(Current & ~Phases))
    return;
  diag(Use->getBeginLoc(),
       "%0 runs only in the %1 phase%s3 of the actor, but is used here in "
       "%2, which can run outside of %select{it|them}4; use it only from a "
       "function of %select{that phase|those phases}4 (DMibActorPhase), or "
       "from the entry of %select{the phase|a phase}4")
      << diagnosticDecl(Function) << phaseNames(Phases) << diagnosticDecl(Enclosing) << llvm::popcount(Phases)
      << (llvm::popcount(Phases) > 1);
}

/// Whether \p Child, an initializer of the aggregate \p List, `CAlias{...}`
/// or `CAlias(...)`, is bound to a non-const reference member.
static bool bindsMutableReferenceMember(const Expr *List, const Expr *Child) {
  llvm::ArrayRef<Expr *> Inits;
  // The initializers in the order of what they initialize, also designated
  // ones, `{.m_Items = Items}`.
  if (const auto *Written = dyn_cast_or_null<InitListExpr>(List);
      Written && Written->isSyntacticForm() && Written->getSemanticForm())
    List = Written->getSemanticForm();
  if (const auto *Braces = dyn_cast_or_null<InitListExpr>(List))
    Inits = llvm::ArrayRef<Expr *>(Braces->getInits(), Braces->getNumInits());
  else if (const auto *Parens = dyn_cast_or_null<CXXParenListInitExpr>(List))
    Inits = Parens->getInitExprs();
  else
    return false;
  const auto *Record = List->getType()->getAsCXXRecordDecl();
  if (!Record)
    return false;
  // The initializers of the bases come first.
  unsigned iInit = Record->getNumBases();
  for (const FieldDecl *Member : Record->fields()) {
    // An unnamed bit-field isn't initialized, `int : 0`.
    if (Member->isUnnamedBitField())
      continue;
    if (iInit < Inits.size() && Inits[iInit] == Child &&
        Member->getType()->isReferenceType() &&
        !Member->getType().getNonReferenceType().isConstQualified())
      return true;
    ++iInit;
  }
  return false;
}

/// The type of what a member of type \p Type holds by value: itself, or the
/// elements of an array.
static QualType heldType(QualType Type) {
  return QualType(Type->getBaseElementTypeUnsafe(), 0);
}

/// The flags of phases an object of \p Type holds, as heldPhaseFlag tells,
/// each of them, or with \p First only the first.
static void heldPhaseFlags(QualType Type,
                           llvm::SmallVectorImpl<const FieldDecl *> &Flags,
                           bool First = false) {
  // Each class once, also of a deep hierarchy, or one that holds itself
  // through an owning pointer, also the elements of an array that is
  // replaced as a whole, `fg_Swap(mp_States, Empty)`.
  llvm::SmallVector<QualType, 8> Work{heldType(Type)};
  llvm::SmallPtrSet<const CXXRecordDecl *, 16> Visited;
  while (!Work.empty()) {
    const auto *Record = Work.pop_back_val()->getAsCXXRecordDecl();
    if (!Record || !Record->hasDefinition() ||
        !Visited.insert(Record->getDefinition()).second)
      continue;
    Record = Record->getDefinition();
    // Also through an owning pointer, `TCSharedPointer<CState>`, whose
    // replacement replaces the flag, but not a handle to an actor.
    if (const QualType Owned = ownedType(Record); !Owned.isNull()) {
      const CXXRecordDecl *OwnedRecord = Owned->getAsCXXRecordDecl();
      if (OwnedRecord && !isActorClass(OwnedRecord))
        Work.push_back(Owned);
      continue;
    }
    for (const FieldDecl *Field : Record->fields()) {
      if (annotatedPhases(Field, AnnotationActorPhaseFlag)) {
        Flags.push_back(Field);
        if (First)
          return;
        continue;
      }
      // Also in the elements of an array.
      const QualType Held = heldType(Field->getType());
      if (!Held->isReferenceType() && !Held->isPointerType())
        Work.push_back(Held);
    }
    // Also one it inherits.
    for (const CXXBaseSpecifier &Base : Record->bases())
      Work.push_back(Base.getType());
  }
}

static const FieldDecl *heldPhaseFlag(QualType Type) {
  llvm::SmallVector<const FieldDecl *, 1> Flags;
  heldPhaseFlags(Type, Flags, /*First=*/true);
  return Flags.empty() ? nullptr : Flags.front();
}

/// What an owner of OwnerTypes, of \p Record's type, owns, like `CState` of
/// `TCSharedPointer<CState>`: replacing or releasing it destroys that. Of a
/// `shared` or `unique` owner, what it points to (ownedPointee). Null of any
/// other class: what an object holds is its by-value members, whatever its
/// destructor does, so `TCAutoClearPtr<CState>` owns no `CState`.
static QualType ownedType(const CXXRecordDecl *Record) {
  const ASTContext &Context = Record->getASTContext();
  const QualType Type = Context.getCanonicalTagType(Record);
  const EOwnerKind Kind = ownerKindOf(Type, Context);
  if (Kind != EOwnerKind::Shared && Kind != EOwnerKind::Unique)
    return {};
  return ownedPointee(Type);
}

/// The members that \p Holds is true of that an object of \p Type holds,
/// also in the objects it holds by value or owns through an owning pointer,
/// and its bases: what replacing or moving the object as a whole changes.
static void heldFields(QualType Type,
                       llvm::function_ref<bool(const FieldDecl *)> Holds,
                       llvm::SmallVectorImpl<const FieldDecl *> &Held) {
  // Each class once, also of a deep hierarchy, or one that holds itself
  // through an owning pointer, also the elements of an array that is
  // replaced as a whole, `fg_Swap(mp_States, Empty)`.
  llvm::SmallVector<QualType, 8> Work{heldType(Type)};
  llvm::SmallPtrSet<const CXXRecordDecl *, 16> Visited;
  while (!Work.empty()) {
    const auto *Record = Work.pop_back_val()->getAsCXXRecordDecl();
    if (!Record || !Record->hasDefinition() ||
        !Visited.insert(Record->getDefinition()).second)
      continue;
    Record = Record->getDefinition();
    // But not through a handle to an actor, which is of another object.
    if (const QualType Owned = ownedType(Record); !Owned.isNull()) {
      if (const CXXRecordDecl *OwnedRecord = Owned->getAsCXXRecordDecl();
          OwnedRecord && !isActorClass(OwnedRecord))
        Work.push_back(Owned);
      continue;
    }
    for (const FieldDecl *Field : Record->fields()) {
      if (Holds(Field))
        Held.push_back(Field);
      else if (const QualType Element = heldType(Field->getType());
               !Element->isReferenceType() && !Element->isPointerType())
        Work.push_back(Element);
    }
    for (const CXXBaseSpecifier &Base : Record->bases())
      Work.push_back(Base.getType());
  }
}

/// The annotated collections that an object of \p Type holds, also in the
/// objects it holds by value or owns through an owning pointer, and its
/// bases.
static void heldCollections(QualType Type,
                            llvm::SmallVectorImpl<const FieldDecl *> &Held) {
  heldFields(
      Type,
      [](const FieldDecl *Field) {
        return annotatedPhases(Field, AnnotationActorEntries).has_value();
      },
      Held);
}


static bool isConstantTrue(const Expr *Value, const ASTContext &Context);
static bool setsFlag(const Expr *Made, const FieldDecl *Flag,
                     const ASTContext &Context, int Depth = 0);

/// Whether \p Value, a pointer or what a reference is bound to, can only be
/// null or an entry of \p Of, a member of the own object, proven step by
/// step: a call on it declared to give a pointer or a reference to one, `&
/// mp_Pool.f_InsertLast()`, or on a collection of the own object declared
/// `DMibActorEntriesOf` of it (givesEntryOfMember); what a pointer member of
/// the own object or a parameter declared so holds; of a local each value that
/// can reach the use (localValuesAt), of a capture what it is made with; a
/// cast that keeps the object; both values of a conditional. Anything else,
/// also what can't be told, isn't.
static bool isEntryOf(const Expr *Value, const FieldDecl *Of,
                      ASTContext &Context, int Depth = 0) {
  if (!Value || Depth > 32)
    return false;
  const Expr *E = Value->IgnoreParens();
  if (const auto *Full = dyn_cast<FullExpr>(E))
    return isEntryOf(Full->getSubExpr(), Of, Context, Depth + 1);
  if (const auto *Temporary = dyn_cast<MaterializeTemporaryExpr>(E))
    return isEntryOf(Temporary->getSubExpr(), Of, Context, Depth + 1);
  if (E->isNullPointerConstant(Context, Expr::NPC_ValueDependentIsNotNull))
    return true;
  if (const auto *Cast = dyn_cast<CastExpr>(E)) {
    switch (Cast->getCastKind()) {
    case CK_NoOp:
    case CK_DerivedToBase:
    case CK_UncheckedDerivedToBase:
    case CK_LValueToRValue:
      if (isa<CXXReinterpretCastExpr>(Cast) || isa<BuiltinBitCastExpr>(Cast))
        return false;
      return isEntryOf(Cast->getSubExpr(), Of, Context, Depth + 1);
    default:
      return false;
    }
  }
  if (const auto *Conditional = dyn_cast<AbstractConditionalOperator>(E)) {
    const llvm::SmallVector<const Expr *, 2> Arms = keptArms(Conditional);
    return !Arms.empty() && llvm::all_of(Arms, [&](const Expr *Arm) {
      return isEntryOf(Arm, Of, Context, Depth + 1);
    });
  }
  if (const auto *Comma = dyn_cast<BinaryOperator>(E);
      Comma && Comma->isCommaOp())
    return isEntryOf(Comma->getRHS(), Of, Context, Depth + 1);
  // The address of what a reference is bound to, and what a pointer points
  // to, are the same entry.
  if (const auto *Unary = dyn_cast<UnaryOperator>(E);
      Unary && (Unary->getOpcode() == UO_AddrOf ||
                Unary->getOpcode() == UO_Deref))
    return isEntryOf(Unary->getSubExpr(), Of, Context, Depth + 1);
  auto OfThis = [](const Expr *Object) {
    return Object && isa<CXXThisExpr>(Object->IgnoreParenImpCasts());
  };
  auto PointsToEntry = [&](QualType Type) {
    const QualType Pointee = Type->isPointerType()
                                 ? Type->getPointeeType()
                                 : Type.getNonReferenceType();
    return (Type->isPointerType() || Type->isReferenceType()) &&
           isElementTypeOf(Pointee, Of->getType(), Context);
  };
  // What a pointer member of the own object declared so holds.
  if (const auto *Member = dyn_cast<MemberExpr>(E)) {
    const auto *Field = dyn_cast<FieldDecl>(Member->getMemberDecl());
    return Field && entriesOf(Field) == Of && OfThis(Member->getBase()) &&
           PointsToEntry(Field->getType());
  }
  if (const auto *Ref = dyn_cast<DeclRefExpr>(E)) {
    if (isa<ParmVarDecl>(Ref->getDecl()))
      return entriesOf(Ref->getDecl()) == Of &&
             PointsToEntry(Ref->getDecl()->getType());
    const auto *Local = dyn_cast<VarDecl>(Ref->getDecl());
    if (!Local || !(Local->hasLocalStorage() || Local->isInitCapture()))
      return false;
    // A capture made with a value, `[pEntry = _pEntry]`, holds that value.
    if (Local->isInitCapture() || Local->getType()->isReferenceType())
      return isEntryOf(Local->getInit(), Of, Context, Depth + 1);
    const std::optional<llvm::SmallVector<const Expr *, 4>> Reaching =
        localValuesAt(Local, Ref);
    return Reaching && !Reaching->empty() &&
           llvm::all_of(*Reaching, [&](const Expr *Each) {
             return isEntryOf(Each, Of, Context, Depth + 1);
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
    const auto *Member =
        Object ? dyn_cast<MemberExpr>(Object->IgnoreParenImpCasts()) : nullptr;
    const auto *Field =
        Member ? dyn_cast<FieldDecl>(Member->getMemberDecl()) : nullptr;
    if (!Field || !OfThis(Member->getBase()))
      return false;
    if (Field == Of)
      return givesEntryOfMember(Call, Of, Of, Context);
    return entriesOf(Field) == Of &&
           givesEntryOfMember(Call, Field, Of, Context);
  }
  return false;
}

void ActorPhaseCheck::checkEntriesOfValue(const Expr *Value, const Decl *Into,
                                          ASTContext &Context) {
  const FieldDecl *Of = entriesOf(Into);
  if (!Of || !Value || !runsWhereItIs(Value, Context) ||
      isEntryOf(Value, Of, Context))
    return;
  const SourceLocation Loc =
      reportLocation(Value->getBeginLoc(), Context.getSourceManager());
  if (Loc.isInvalid())
    return;
  // A collection holds entries; a pointer member or a parameter points to
  // one.
  const QualType Type = cast<ValueDecl>(Into)->getType();
  const bool Points = Type->isPointerType() || Type->isReferenceType();
  diag(Loc, "%0 is declared to %select{hold entries|point to an entry}1 of %2 "
            "(DMibActorEntriesOf), but what is given to it here may not be "
            "one; give it only an entry of %2, or null")
      << cast<NamedDecl>(Into) << Points << Of;
}

/// Whether \p Function, which takes its parameter \p iParameter by reference
/// to what isn't const, has a twin that takes it by reference to const: a
/// function of the same name in the same scope, that takes the same other
/// parameters, which the same call given what is const would call instead,
/// `begin(TCVector<t_CValue> const &)` of `begin(TCVector<t_CValue> &)`, also
/// of a function template.
static bool hasConstParameterTwin(const FunctionDecl *Function,
                                  unsigned iParameter,
                                  const ASTContext &Context) {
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
    bool Same = true;
    for (unsigned iOther = 0; Same && iOther < Candidate->getNumParams();
         ++iOther) {
      const QualType Type = Candidate->getParamDecl(iOther)->getType();
      if (iOther != iParameter)
        Same = Context.hasSameType(Type,
                                   Pattern->getParamDecl(iOther)->getType());
      else
        Same = Type->isLValueReferenceType() &&
               Context.hasSameType(Type.getNonReferenceType(), Wanted);
    }
    if (Same)
      return true;
  }
  return false;
}

/// What a use of a member declared `DMibSetInConstructor` is followed with
/// (fixedChange): where it is named, which is exempt when it makes or ends
/// the object it is named on (countedChange), and the locals followed.
struct ActorPhaseCheck::CFixedUse {
  ASTContext &Context;
  /// The member, and where it is named.
  const FieldDecl *Field;
  const Stmt *Entry;
  /// Whether it is named on the object `this` points to there.
  bool OnThis;
  /// Where it is named (changeContextOf), told once a change is found.
  std::optional<CChangeContext> EntryContext;
  /// Each local, with the value it is followed for, once.
  llvm::SmallDenseSet<std::pair<const ValueDecl *, const Stmt *>, 8> Followed;
  /// Of a member declared `DMibActorEntriesOf`, the member whose entries it
  /// holds or points to: what is put in it is followed instead of what
  /// changes it, and the value given that isn't shown to be one.
  const FieldDecl *EntriesOf = nullptr;
  const Expr *Unproven = nullptr;
};

const Stmt *ActorPhaseCheck::countedChange(const Stmt *Change, CFixedUse &Use,
                                           bool Escape) {
  // Not what never runs, like in a branch that is discarded or a constant
  // condition never takes.
  if (!Change || !runsWhereItIs(Change, Use.Context))
    return nullptr;
  // What is put in a member declared `DMibActorEntriesOf` is followed
  // wherever it runs.
  if (Use.EntriesOf)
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
  if (!Escape && Use.OnThis && Entry.Makes &&
      Entry.Makes == madeClassOf(Use.Field) &&
      (Change == Use.Entry ||
       changeContextOf(Change, Use.Context).Owner == Entry.Owner))
    return nullptr;
  return Change;
}

const Stmt *ActorPhaseCheck::resultChange(const Expr *Result, CFixedUse &Use,
                                          int Depth) {
  const QualType Type = Result->getType();
  // Of what holds entries, what a call gives is in an entry, which isn't
  // what it holds, unless it is where it holds a pointer to one.
  if (Use.EntriesOf)
    return Result->isGLValue() && Type->isPointerType() &&
                   !Type.isConstQualified()
               ? countedChange(Result, Use, /*Escape=*/false)
               : nullptr;
  if (Result->isGLValue())
    return fixedChange(Result, /*Through=*/false, Use, Depth + 1);
  if (Type->isPointerType() || isIteratorType(Type))
    return fixedChange(Result, /*Through=*/true, Use, Depth + 1);
  if (!canReferBack(Type, Use.Context))
    return nullptr;
  // Another value that refers back into it, a proxy, a view or a handle:
  // what is done with it, as with what it refers to.
  return fixedChange(Result, /*Through=*/false, Use, Depth + 1);
}

bool ActorPhaseCheck::closureEscapes(const LambdaExpr *Lambda,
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
    if (const auto *Call = Parent.get<CallExpr>())
      return !(calledInPlaceLambda(Call) && calledInPlace(Lambda, Context));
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
      if (!Operator || Operator->getOperator() != OO_Call ||
          Operator->getNumArgs() < 1 || Operator->getArg(0) != Called)
        return true;
    }
    return false;
  }
  (void)Closure;
  return true;
}

const LambdaExpr *ActorPhaseCheck::capturingClosure(const DeclRefExpr *Ref,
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

const Stmt *ActorPhaseCheck::fixedAlias(const VarDecl *Variable,
                                        const Expr *Origin, bool Through,
                                        CFixedUse &Use, int Depth) {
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
  const bool Deduced = Type->getContainedDeducedType() != nullptr;
  const QualType Held = Type.getNonReferenceType();
  if (!Deduced) {
    if (Reference && !Through && !isConstData(Held, Context))
      return countedChange(Origin, Use, /*Escape=*/false);
    if (Through && (Held->isPointerType() || isIteratorType(Held)) &&
        !leadsToConstData(Held, Context))
      return countedChange(Origin, Use, /*Escape=*/false);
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
    if (Through && !Reference)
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

const Stmt *ActorPhaseCheck::fixedCall(const CallExpr *Call, const Expr *E,
                                       bool Through, CFixedUse &Use,
                                       int Depth) {
  auto Change = [&](const Stmt *At) {
    return countedChange(At, Use, /*Escape=*/false);
  };
  const FunctionDecl *Callee = Call->getDirectCallee();
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
  const auto *Operator = dyn_cast<CXXOperatorCallExpr>(Call);
  const bool MemberOperator = Operator && Method && !Method->isStatic() &&
                              !Method->isExplicitObjectMemberFunction();
  // Compared, also by an operator that isn't a member, `iA != iB`.
  if (Operator)
    switch (Operator->getOperator()) {
    case OO_EqualEqual:
    case OO_ExclaimEqual:
    case OO_Less:
    case OO_LessEqual:
    case OO_Greater:
    case OO_GreaterEqual:
    case OO_Spaceship:
      return nullptr;
    default:
      break;
    }
  // An operator of it, its first operand.
  if (MemberOperator && Operator->getNumArgs() >= 1 &&
      Operator->getArg(0) == E) {
    if (!Through)
      return fixedMethod(Call, Method, Use, Depth);
    // Of an iterator: what `*`, `->` and `[]` give is what it leads to;
    // moved on, it still leads there; compared, or pointed elsewhere, it
    // changes nothing.
    switch (Operator->getOperator()) {
    case OO_Star:
    case OO_Subscript:
    case OO_Arrow:
    case OO_Plus:
    case OO_Minus:
    case OO_PlusPlus:
    case OO_MinusMinus:
    case OO_PlusEqual:
    case OO_MinusEqual:
      return resultChange(Operator, Use, Depth);
    case OO_EqualEqual:
    case OO_ExclaimEqual:
    case OO_Less:
    case OO_LessEqual:
    case OO_Greater:
    case OO_GreaterEqual:
    case OO_Spaceship:
    case OO_Exclaim:
    case OO_Equal:
      return nullptr;
    default:
      return Change(Operator);
    }
  }
  // Its address, `std::addressof(m_Value)`.
  if (!Through && Callee && Call->getNumArgs() == 1 && Call->getArg(0) == E &&
      (Callee->getBuiltinID() == Builtin::BI__builtin_addressof ||
       (Callee->isInStdNamespace() && Callee->getIdentifier() &&
        identifierTextOf(Callee) == "addressof")))
    return fixedChange(Call, /*Through=*/true, Use, Depth + 1);
  // Moved or forwarded, it is what is given.
  if (Call->getNumArgs() >= 1 && Call->getArg(0) == E &&
      givesItsArgument(Call))
    return fixedChange(Call, Through, Use, Depth + 1);
  // An iterator pointed at it, `iItem = mp_Items.begin()`: kept in a local,
  // followed, and what the assignment gives too.
  if (Through && Operator && Operator->getOperator() == OO_Equal &&
      Operator->getNumArgs() == 2 && Operator->getArg(1) == E) {
    const auto *Target =
        dyn_cast<DeclRefExpr>(Operator->getArg(0)->IgnoreParenImpCasts());
    const auto *Local = Target ? dyn_cast<VarDecl>(Target->getDecl()) : nullptr;
    if (!Local)
      return countedChange(Operator, Use, /*Escape=*/true);
    if (const Stmt *Found = fixedAlias(Local, E, Through, Use, Depth))
      return Found;
    return resultChange(Operator, Use, Depth);
  }
  // Given as an argument: what its parameter can do with it.
  unsigned iArgument = 0;
  while (iArgument < Call->getNumArgs() && Call->getArg(iArgument) != E)
    ++iArgument;
  if (iArgument == Call->getNumArgs())
    return nullptr;
  const unsigned Shift = argumentShift(Call, Callee);
  QualType Parameter;
  if (Callee && iArgument >= Shift &&
      iArgument - Shift < Callee->getNumParams())
    Parameter = Callee->getParamDecl(iArgument - Shift)->getType();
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
  if (!Through && Callee && !MemberOperator &&
      Parameter->isLValueReferenceType() &&
      !isConstData(Parameter, Use.Context) &&
      hasConstParameterTwin(Callee, iArgument, Use.Context))
    return resultChange(Call, Use, Depth);
  return fixedParameter(Parameter, Call, Through, Use);
}

const Stmt *ActorPhaseCheck::fixedParameter(QualType Parameter,
                                            const Expr *Site, bool Through,
                                            CFixedUse &Use) {
  ASTContext &Context = Use.Context;
  // By reference to what isn't const, what it can change; to a pointer or an
  // iterator, also what it leads to.
  if (Parameter->isReferenceType()) {
    const QualType Referred = Parameter.getNonReferenceType();
    if (!isConstData(Referred, Context))
      return countedChange(Site, Use, /*Escape=*/false);
    if (Through && (Referred->isPointerType() || isIteratorType(Referred)) &&
        !leadsToConstData(Referred, Context))
      return countedChange(Site, Use, /*Escape=*/false);
    return nullptr;
  }
  if (!Through)
    return nullptr;
  // A pointer or an iterator to what isn't const, what can change through it.
  if (Parameter->isPointerType() || isIteratorType(Parameter))
    return leadsToConstData(Parameter, Context)
               ? nullptr
               : countedChange(Site, Use, /*Escape=*/false);
  return canReferBack(Parameter, Context)
             ? countedChange(Site, Use, /*Escape=*/false)
             : nullptr;
}

const Stmt *ActorPhaseCheck::fixedMethod(const CallExpr *Call,
                                         const CXXMethodDecl *Method,
                                         CFixedUse &Use, int Depth) {
  // A const member function is valid on what is const. Ending it isn't
  // followed, as for a const member.
  if (Method->isStatic() || Method->isConst() ||
      isa<CXXDestructorDecl>(Method))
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
  if (hasConstTwin(Method, Use.Context, Receiver))
    return resultChange(Call, Use, Depth);
  return countedChange(Call, Use, /*Escape=*/false);
}

const Stmt *ActorPhaseCheck::fixedChange(const Expr *E, bool Through,
                                         CFixedUse &Use, int Depth) {
  ASTContext &Context = Use.Context;
  // Past as deep as is followed, what is done with it can't be told.
  if (Depth > 64)
    return countedChange(E, Use, /*Escape=*/false);
  if (stackNearlyExhausted())
    return withStack([&] { return fixedChange(E, Through, Use, Depth); });
  // Seen as const, it is verified as a const member is, by the compiler: a
  // cast that takes the const away isn't followed.
  if (Through ? leadsToConstData(E->getType(), Context)
              : isConstData(E->getType(), Context))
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
  const auto Parents = instantiatedParents(DynTypedNode::create(*E), Context);
  if (Parents.empty())
    return nullptr;
  // Of a braced list, what its semantic form converts the element with, a
  // load or a construction, not the list as written.
  DynTypedNode Parent = Parents[0];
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
    if (Through && isIteratorType(To))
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
      // Of a local pointer, what it holds can be set through it.
      return Through ? Escape(Unary) : Next(Unary, true);
    case UO_Deref:
      return Through ? Next(Unary, false) : nullptr;
    case UO_PreInc:
    case UO_PreDec:
    case UO_PostInc:
    case UO_PostDec:
      // A local pointer moved on still points into it, as does what the
      // step gives.
      return Through ? Next(Unary, true) : Change(Unary);
    case UO_Real:
    case UO_Imag:
    case UO_Extension:
      return Next(Unary, Through);
    case UO_Coawait:
      return Escape(Unary);
    case UO_Plus:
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
      // Assigned, or of a local pointer pointed elsewhere; a pointer member
      // declared `DMibActorEntriesOf` assigned an entry, or null.
      if (Left && !Through && Use.EntriesOf &&
          Binary->getOpcode() == BO_Assign &&
          Use.Field->getType()->isPointerType() &&
          E->getType()->isPointerType()) {
        if (isEntryOf(Binary->getRHS(), Use.EntriesOf, Context))
          return nullptr;
        Use.Unproven = Binary->getRHS();
        return countedChange(Binary->getRHS(), Use, /*Escape=*/false);
      }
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
    case BO_PtrMemI:
      return Left ? Next(Binary, false) : nullptr;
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
      // part of what is const.
      if (Field->isMutable() || Field->getType()->isReferenceType())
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
    // const twin, gives what leads to it; any other, like `f_Remove()`, can
    // change it.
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
                          Construct, Through, Use);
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
    return E->isGLValue() || Through ? Escape(P) : nullptr;
  }
  // Kept where it isn't followed.
  case Stmt::ParenListExprClass:
  case Stmt::DesignatedInitExprClass:
  case Stmt::ReturnStmtClass:
  case Stmt::CXXNewExprClass:
  case Stmt::CXXDeleteExprClass:
  case Stmt::CoawaitExprClass:
  case Stmt::CoyieldExprClass:
  case Stmt::CompoundLiteralExprClass:
    return E->isGLValue() || Through ? Escape(P) : nullptr;
  // Thrown or returned by a coroutine: a pointer to it given out; the object
  // itself, a copy.
  case Stmt::CXXThrowExprClass:
  case Stmt::CoreturnStmtClass:
    return Through ? Escape(P) : nullptr;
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
  // Read: discarded, tested, compared, copied, or not evaluated.
  case Stmt::CompoundStmtClass:
  case Stmt::IfStmtClass:
  case Stmt::WhileStmtClass:
  case Stmt::DoStmtClass:
  case Stmt::ForStmtClass:
  case Stmt::SwitchStmtClass:
  case Stmt::CaseStmtClass:
  case Stmt::DefaultStmtClass:
  case Stmt::LabelStmtClass:
  case Stmt::AttributedStmtClass:
  case Stmt::CXXForRangeStmtClass:
  case Stmt::UnaryExprOrTypeTraitExprClass:
  case Stmt::CXXTypeidExprClass:
  case Stmt::CXXNoexceptExprClass:
  case Stmt::CXXStdInitializerListExprClass:
  case Stmt::ArrayInitLoopExprClass:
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

void ActorPhaseCheck::checkFixedUse(const Expr *Use, const FieldDecl *Field,
                                    bool OnThis, ASTContext &Context) {
  CFixedUse State{Context, Field, Use, OnThis, std::nullopt, {}};
  const Stmt *Change = fixedChange(Use, /*Through=*/false, State, 0);
  if (!Change)
    return;
  const SourceLocation Loc =
      reportLocation(Change->getBeginLoc(), Context.getSourceManager());
  if (Loc.isInvalid())
    return;
  const CChangeContext Where = changeContextOf(Change, Context);
  const NamedDecl *Name = Where.Where ? Where.Where : madeClassOf(Field);
  diag(Loc, "%0 is declared to change only while its object is made "
            "(DMibSetInConstructor), but is changed here in %select{|a "
            "lambda in |the initializer of }1%2, or given where it can be; "
            "change it only in a constructor or the destructor of %3, of the "
            "object it makes or ends, and use it elsewhere as if it were "
            "const")
      << Field << Where.WhereKind << Name << madeClassOf(Field);
}

const Stmt *ActorPhaseCheck::entriesGiven(const CallExpr *Call,
                                          const CXXMethodDecl *Method,
                                          CFixedUse &Use, int Depth) {
  ASTContext &Context = Use.Context;
  const QualType Holder = Use.Field->getType();
  // Each argument that is, or points to, what it holds, an entry of the
  // member, or null; any other that can refer back can't be told.
  const unsigned Offset = isa<CXXOperatorCallExpr>(Call) ? 1 : 0;
  for (unsigned iArgument = Offset; iArgument < Call->getNumArgs();
       ++iArgument) {
    const Expr *Argument = Call->getArg(iArgument);
    const unsigned iParameter = iArgument - Offset;
    const QualType Type = iParameter < Method->getNumParams()
                              ? Method->getParamDecl(iParameter)->getType()
                              : Argument->getType();
    const QualType Referred = Type.getNonReferenceType();
    const QualType Pointee =
        Type->isPointerType() ? Type->getPointeeType() : Referred;
    if ((Type->isPointerType() || Type->isReferenceType()) &&
        isElementTypeOf(Pointee, Holder, Context)) {
      if (isEntryOf(Argument, Use.EntriesOf, Context))
        continue;
      Use.Unproven = Argument;
      if (const Stmt *Change = countedChange(Argument, Use, /*Escape=*/false))
        return Change;
      continue;
    }
    if (Type->isPointerType() || isIteratorType(Referred) ||
        canReferBack(Referred, Context) ||
        (Type->isReferenceType() && !Referred.isConstQualified()))
      if (const Stmt *Change = countedChange(Call, Use, /*Escape=*/false))
        return Change;
  }
  // Where it holds a pointer to one, given to be set.
  return resultChange(Call, Use, Depth);
}

void ActorPhaseCheck::checkEntriesOfFieldUse(const Expr *Use,
                                             const FieldDecl *Field,
                                             ASTContext &Context) {
  const FieldDecl *Of = entriesOf(Field);
  if (!Of)
    return;
  CFixedUse State{Context, Field, Use, false, std::nullopt, {}};
  State.EntriesOf = Of;
  const Stmt *Change = fixedChange(Use, /*Through=*/false, State, 0);
  if (!Change)
    return;
  const SourceLocation Loc =
      reportLocation(Change->getBeginLoc(), Context.getSourceManager());
  if (Loc.isInvalid())
    return;
  const bool Points = Field->getType()->isPointerType();
  if (State.Unproven == Change)
    diag(Loc, "%0 is declared to %select{hold entries|point to an entry}1 of "
              "%2 (DMibActorEntriesOf), but what is given to it here may not "
              "be one; give it only an entry of %2, or null")
        << Field << Points << Of;
  else
    diag(Loc, "%0 is declared to %select{hold entries|point to an entry}1 of "
              "%2 (DMibActorEntriesOf), but is changed or given here where "
              "what is put in it can't be told; put in it only entries of %2, "
              "or null")
        << Field << Points << Of;
}

/// Whether an object of \p Record's type does what \p Kind is to it with an
/// operation of its own, provided by the user, whose body is checked where
/// it is: an assignment, or for a move from it, a move constructor or a move
/// assignment.
static bool ownOperationProvided(const CXXRecordDecl *Record,
                                 ActorPhaseCheck::EHolderChange Kind) {
  if (!Record || !Record->hasDefinition())
    return false;
  for (const CXXMethodDecl *Method : Record->getDefinition()->methods()) {
    if (!Method->isUserProvided())
      continue;
    if (Kind == ActorPhaseCheck::EHolderChange::Replaced &&
        (Method->isCopyAssignmentOperator() ||
         Method->isMoveAssignmentOperator()))
      return true;
    if (Kind == ActorPhaseCheck::EHolderChange::MovedFrom &&
        (Method->isMoveAssignmentOperator() ||
         (isa<CXXConstructorDecl>(Method) &&
          cast<CXXConstructorDecl>(Method)->isMoveConstructor())))
      return true;
  }
  return false;
}

/// The members declared `DMibSetInConstructor` that the defaulted operation
/// \p Kind of an object of \p Type changes: its own and its bases', also in
/// the objects it holds by value and the elements of its arrays, also in one
/// that is such a member itself, but not in one whose own operation is
/// provided by the user (ownOperationProvided), checked where its body is;
/// not of a union, nor through a pointer or a reference, nor what an owner
/// owns.
static void fixedFieldsHeld(QualType Type, ActorPhaseCheck::EHolderChange Kind,
                            llvm::SmallVectorImpl<const FieldDecl *> &Held) {
  llvm::SmallVector<QualType, 8> Work{heldType(Type.getNonReferenceType())};
  llvm::SmallPtrSet<const CXXRecordDecl *, 16> Visited;
  bool First = true;
  while (!Work.empty()) {
    const auto *Record = Work.pop_back_val()->getAsCXXRecordDecl();
    if (!Record || !Record->hasDefinition() ||
        !Visited.insert(Record->getDefinition()).second)
      continue;
    Record = Record->getDefinition();
    if (Record->isUnion() || (!First && ownOperationProvided(Record, Kind)))
      continue;
    First = false;
    for (const FieldDecl *Field : Record->fields()) {
      if (Field->isMutable() || Field->getType()->isReferenceType())
        continue;
      // A move copies what is trivially copyable, which changes nothing of
      // what it moves from.
      if (isFixedField(Field) &&
          !(Kind == ActorPhaseCheck::EHolderChange::MovedFrom &&
            Field->getType().isTriviallyCopyableType(Field->getASTContext())))
        Held.push_back(Field);
      Work.push_back(heldType(Field->getType()));
    }
    for (const CXXBaseSpecifier &Base : Record->bases())
      Work.push_back(Base.getType());
  }
}

/// Whether \p Object is the function's own: a temporary, a local or a
/// parameter held by value, or a member held by value or an element of an
/// array of one, whose change no other code sees while it runs. Not what is
/// reached through a reference or a pointer.
static bool isFunctionsOwn(const Expr *Object) {
  for (int Depth = 0; Object && Depth < 64; ++Depth) {
    Object = Object->IgnoreParenImpCasts();
    if (const auto *Member = dyn_cast<MemberExpr>(Object);
        Member && !Member->isArrow() &&
        isa<FieldDecl>(Member->getMemberDecl())) {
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
    break;
  }
  if (!Object)
    return false;
  if (Object->isPRValue() || isa<MaterializeTemporaryExpr>(Object))
    return true;
  const auto *Ref = dyn_cast<DeclRefExpr>(Object);
  const auto *Local = Ref ? dyn_cast<VarDecl>(Ref->getDecl()) : nullptr;
  return Local && Local->hasLocalStorage() &&
         !Local->getType()->isReferenceType();
}

/// Whether \p Type is, as written in the template it is instantiated from, a
/// template parameter or made of one, `t_CValue` or `TCBox<t_CValue>`, which
/// generic code, like a container moving its elements, handles whatever it
/// is.
static bool isSubstitutedType(QualType Type, int Depth = 0) {
  if (Type.isNull() || Depth > 8)
    return false;
  if (Type->getAs<SubstTemplateTypeParmType>())
    return true;
  if (const auto *Specialization = Type->getAs<TemplateSpecializationType>())
    for (const TemplateArgument &Argument :
         Specialization->template_arguments())
      if (Argument.getKind() == TemplateArgument::Type &&
          isSubstitutedType(Argument.getAsType(), Depth + 1))
        return true;
  return false;
}

void ActorPhaseCheck::checkFixedHolder(const Expr *Operation,
                                       const Expr *Object, EHolderChange Kind,
                                       ASTContext &Context) {
  if (!Object)
    return;
  // Replacing or moving from the function's own object, or one of a type
  // generic code is given.
  if (isFunctionsOwn(Object) ||
      isSubstitutedType(Object->getType().getNonReferenceType()))
    return;
  llvm::SmallVector<const FieldDecl *, 4> Fields;
  fixedFieldsHeld(Object->getType(), Kind, Fields);
  if (Fields.empty() || !runsWhereItIs(Operation, Context))
    return;
  const CChangeContext Where = changeContextOf(Operation, Context);
  if (Where.Defaulted)
    return;
  const SourceLocation Loc =
      reportLocation(Operation->getBeginLoc(), Context.getSourceManager());
  if (Loc.isInvalid())
    return;
  const bool OnThis = isThisObject(Object, /*Arrow=*/false);
  const NamedDecl *Name =
      Where.Where ? Where.Where : madeClassOf(Fields.front());
  llvm::SmallPtrSet<const FieldDecl *, 4> Reported;
  for (const FieldDecl *Field : Fields) {
    // A constructor or the destructor of its class, on the object it makes or
    // ends.
    if ((OnThis && Where.Makes && Where.Makes == madeClassOf(Field)) ||
        !Reported.insert(Field).second)
      continue;
    diag(Loc, "%0 is declared to change only while its object is made "
              "(DMibSetInConstructor), but is changed here in %select{|a "
              "lambda in |the initializer of }1%2, where what holds it is "
              "replaced or moved from by its defaulted operation; change it "
              "only in a constructor or the destructor of %3")
        << Field << Where.WhereKind << Name << madeClassOf(Field);
  }
}

void ActorPhaseCheck::checkFlagHolderAssignment(const Expr *Assignment,
                                                const Expr *Target,
                                                ASTContext &Context) {
  // Not what never runs, like in a branch of an `if constexpr` that is
  // discarded.
  if (!runsWhereItIs(Assignment, Context))
    return;
  // What a defaulted assignment does is the assignment that calls it.
  if (const FunctionDecl *Enclosing = enclosingPhaseFunction(Assignment, Context);
      Enclosing && Enclosing->isDefaulted())
    return;
  // Assigning the flag itself is checked as a use of the flag.
  if (const auto *Member = dyn_cast<MemberExpr>(Target->IgnoreParenImpCasts());
      Member && annotatedPhases(Member->getMemberDecl(), AnnotationActorPhaseFlag))
    return;
  const QualType Type = Target->getType().getNonReferenceType();
  // Assigning an object that holds an annotated collection replaces it, and
  // with it its entries.
  if (const auto *Member = dyn_cast<MemberExpr>(Target->IgnoreParenImpCasts());
      !Member || !annotatedPhases(Member->getMemberDecl(), AnnotationActorEntries))
  {
    llvm::SmallVector<const FieldDecl *, 4> Collections;
    heldCollections(Type, Collections);
    for (const FieldDecl *Collection : Collections)
      checkChange(Assignment, Target, nullptr, Collection,
                  *annotatedPhases(Collection, AnnotationActorEntries), Context);
  }
  llvm::SmallVector<const FieldDecl *, 2> Flags;
  heldPhaseFlags(Type, Flags);
  if (Flags.empty())
    return;
  // Not an object made with each flag set, `mp_State = CState{true, 3}`,
  // also in what it holds, `mp_State = CState{{true}}`, which sets it whatever
  // it was: the first that isn't is overwritten.
  const Expr *Assigned = nullptr;
  if (const auto *Binary = dyn_cast<BinaryOperator>(Assignment);
      Binary && Binary->getOpcode() == BO_Assign)
    Assigned = Binary->getRHS();
  else if (const auto *Operator = dyn_cast<CXXOperatorCallExpr>(Assignment);
           Operator && Operator->getOperator() == OO_Equal &&
           Operator->getNumArgs() == 2)
    Assigned = Operator->getArg(1);
  const auto *Overwritten =
      llvm::find_if_not(Flags, [&](const FieldDecl *Flag) {
        return Assigned && setsFlag(Assigned, Flag, Context);
      });
  if (Overwritten == Flags.end())
    return;
  const FieldDecl *Flag = *Overwritten;
  diag(Assignment->getBeginLoc(),
       "assigning the object overwrites %0, the flag of a phase, which is "
       "only ever set to true, so that what runs in the phase can rely on it "
       "staying set")
      << Flag;
}

/// Whether \p Value is a constant that is true, `true`, `!false` or a
/// constant that is, `c_bYes`.
static bool isConstantTrue(const Expr *Value, const ASTContext &Context) {
  Value = skipWrappers(Value)->IgnoreParenImpCasts();
  const std::optional<APValue> Folded = foldedValueOf(Value, Context);
  return Folded && Folded->isInt() && !Folded->getInt().isZero();
}

/// Whether what \p Made makes sets each copy of \p Flag it holds to true, as
/// what a list makes, `CState{true, 3}`, also in what it holds,
/// `CState{{true}}`, its bases and the elements of its arrays.
static bool setsFlag(const Expr *Made, const FieldDecl *Flag,
                     const ASTContext &Context, int Depth) {
  if (stackNearlyExhausted())
    return withStack([&] { return setsFlag(Made, Flag, Context, Depth); });
  if (Depth > 8)
    return false;
  for (int Skipped = 0; Skipped < 8; ++Skipped) {
    Made = Made->IgnoreImplicit()->IgnoreParens();
    if (const auto *Cast = dyn_cast<CXXFunctionalCastExpr>(Made))
      Made = Cast->getSubExpr();
    else if (const auto *Construct = dyn_cast<CXXConstructExpr>(Made);
             Construct && Construct->getNumArgs() == 1 &&
             Construct->getConstructor()->isCopyOrMoveConstructor())
      Made = Construct->getArg(0);
    else
      break;
  }
  // What doesn't hold it can't clear it.
  llvm::SmallVector<const FieldDecl *, 2> Held;
  heldPhaseFlags(Made->getType(), Held);
  if (!llvm::is_contained(Held, Flag))
    return true;
  llvm::ArrayRef<Expr *> Inits;
  if (const auto *List = dyn_cast<InitListExpr>(Made)) {
    if (List->hasArrayFiller() || List->getInitializedFieldInUnion())
      return false;
    Inits = List->inits();
  } else if (const auto *Parens = dyn_cast<CXXParenListInitExpr>(Made)) {
    if (Parens->getArrayFiller())
      return false;
    Inits = Parens->getInitExprs();
  } else
    return false;
  if (const auto *Array = Context.getAsConstantArrayType(Made->getType())) {
    if (Inits.size() != Array->getZExtSize())
      return false;
    return llvm::all_of(Inits, [&](const Expr *Element) {
      return setsFlag(Element, Flag, Context, Depth + 1);
    });
  }
  const auto *Record = Made->getType()->getAsCXXRecordDecl();
  if (!Record || !Record->hasDefinition())
    return false;
  Record = Record->getDefinition();
  unsigned iInit = 0;
  for (; iInit < Record->getNumBases(); ++iInit)
    if (iInit >= Inits.size() ||
        !setsFlag(Inits[iInit], Flag, Context, Depth + 1))
      return false;
  // The list has no element for an unnamed bit-field.
  for (const FieldDecl *Field : Record->fields()) {
    if (Field->isUnnamedBitField())
      continue;
    if (iInit >= Inits.size())
      return false;
    const Expr *Init = Inits[iInit++];
    if (Field == Flag ? !isConstantTrue(Init, Context)
                      : !setsFlag(Init, Flag, Context, Depth + 1))
      return false;
  }
  return true;
}

void ActorPhaseCheck::checkFlagUse(const Expr *Use, const ValueDecl *Flag,
                                   ASTContext &Context) {
  if (stackNearlyExhausted())
    return withStack([&] { checkFlagUse(Use, Flag, Context); });
  const Expr *Child = nullptr;
  const DynTypedNode Parent = parentOf(Use, Context, Child);
  auto Report = [&](SourceLocation Loc) {
    diag(Loc, "%0 is the flag of a phase, which is only ever set to true, so "
              "that what runs in the phase can rely on it staying set")
        << Flag;
  };
  // An output of assembly, `asm("..." : "=m"(bFlag))`, can write anything.
  if (const auto *Assembly = Parent.get<AsmStmt>()) {
    for (unsigned iOutput = 0; iOutput < Assembly->getNumOutputs(); ++iOutput)
      if (Assembly->getOutputExpr(iOutput) == Child) {
        Report(Use->getBeginLoc());
        return;
      }
    return;
  }
  if (const auto *Binary = Parent.get<BinaryOperator>()) {
    if (Binary->getLHS() != Child)
      return;
    // A member function called through a pointer to it, `(bFlag.*pStore)(
    // false)` or `(bFlag.*&CFlag::store)(false)`, which can't be told, can
    // clear it unless it is const; a member through one is part of it.
    if (Binary->isPtrMemOp()) {
      const auto *Pointer =
          Binary->getRHS()->getType()->getAs<MemberPointerType>();
      if (Pointer && Pointer->isMemberFunctionPointer()) {
        const auto *Function =
            Pointer->getPointeeType()->getAs<FunctionProtoType>();
        if (!Function || !Function->isConst())
          Report(Binary->getOperatorLoc());
      } else
        checkFlagUse(Binary, Flag, Context);
      return;
    }
    // Setting it to what is true, `bFlag = true` or a constant that is,
    // `bFlag = c_bYes`, or or-ing it, `bFlag |= bOther`, also in the value,
    // `bFlag = bFlag || bOther`, which can't clear it, but not when what is
    // or-ed suspends, `bFlag = bFlag || co_await fg_Work()`, where the flag
    // read before can be set while it is suspended, or starts a phase,
    // `bFlag = bFlag || f_Begin()`, which can set it before it is written
    // back.
    bool SetsTrue = false;
    if (Binary->getOpcode() == BO_OrAssign &&
        Binary->getLHS()->getType()->isBooleanType())
      SetsTrue = true;
    // Whether what \p S calls can set the flag before it is written back: a
    // function whose body can't be seen, or one whose body names the flag
    // other than to read its value, `return mp_bDestroyed || ...`, also
    // through what it calls in turn, each once.
    // Also what constructs, `Set{this}`, and destroys temporaries, and the
    // default arguments it evaluates. A virtual function that isn't final can
    // be overridden by one that does.
    llvm::SmallPtrSet<const FunctionDecl *, 8> Followed;
    llvm::DenseMap<const Expr *, bool> Defaults;
    // Whether the body of a member function, called on a local object of its
    // own, writes the flag other than through `this`, each once; one that is
    // reached again while its body is being walked, `Other.f_Check(_n - 1)`
    // in `f_Check`, adds nothing to what that walk finds.
    llvm::DenseMap<const FunctionDecl *, bool> LocalMembers;
    TCRecursive<bool(const Stmt *)> MayWriteFlag;
    auto Follow = [&](const FunctionDecl *Callee) {
      if (!Callee)
        return true;
      if (Callee->getBuiltinID() || Callee->isTrivial())
        return false;
      if (const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
          Method && Method->isVirtual() && !Method->hasAttr<FinalAttr>() &&
          !Method->getParent()->hasAttr<FinalAttr>())
        return true;
      const FunctionDecl *Definition = Callee->getDefinition();
      if (!Definition || !Definition->getBody())
        return true;
      if (Followed.size() >= 64)
        return true;
      if (!Followed.insert(Definition).second)
        return false;
      if (const auto *Constructor = dyn_cast<CXXConstructorDecl>(Definition))
        for (const CXXCtorInitializer *Initializer : Constructor->inits())
          if (MayWriteFlag(Initializer->getInit()))
            return true;
      return MayWriteFlag(Definition->getBody());
    };
    auto IsFlag = [&](const Expr *E) {
      E = E->IgnoreParens();
      if (const auto *Ref = dyn_cast<DeclRefExpr>(E))
        return Ref->getDecl() == Flag;
      const auto *Member = dyn_cast<MemberExpr>(E);
      return Member && Member->getMemberDecl() == Flag &&
             !MayWriteFlag(Member->getBase());
    };
    MayWriteFlag = [&](const Stmt *S) {
      if (!S || isa<LambdaExpr>(S))
        return false;
      // Its value read, `mp_bDestroyed || ...`, or discarded, `(void)
      // mp_bDestroyed`, which can't set it.
      if (const auto *Read = dyn_cast<ImplicitCastExpr>(S);
          Read && Read->getCastKind() == CK_LValueToRValue &&
          IsFlag(Read->getSubExpr()))
        return false;
      if (const auto *Discard = dyn_cast<ExplicitCastExpr>(S);
          Discard && Discard->getType()->isVoidType() &&
          IsFlag(Discard->getSubExpr()))
        return false;
      if (const auto *Ref = dyn_cast<DeclRefExpr>(S);
          Ref && Ref->getDecl() == Flag)
        return true;
      if (const auto *Member = dyn_cast<MemberExpr>(S);
          Member && Member->getMemberDecl() == Flag)
        return true;
      // A member function of a local object of its own, `Other.f_Stop()` of
      // `CState Other = mp_State;`, sets the flag of that object through
      // `this`, which isn't the one assigned.
      if (const CMemberCall Member = memberCallOf(S)) {
        const auto *Object = dyn_cast_or_null<DeclRefExpr>(
            Member->getImplicitObjectArgument()
                ? Member->getImplicitObjectArgument()->IgnoreParenImpCasts()
                : nullptr);
        const auto *Local =
            Object ? dyn_cast<VarDecl>(Object->getDecl()) : nullptr;
        const FunctionDecl *Definition =
            Member->getMethodDecl() ? Member->getMethodDecl()->getDefinition()
                                    : nullptr;
        if (Local && Local->hasLocalStorage() && !isa<ParmVarDecl>(Local) &&
            !Local->getType()->isReferenceType() &&
            !Local->getType()->isPointerType() && Definition &&
            Definition->getBody() && !callsOverride(Member)) {
          TCRecursive<bool(const Stmt *)> OtherThanOwn =
              [&](const Stmt *Inner) {
                if (!Inner || isa<LambdaExpr>(Inner))
                  return false;
                if (const auto *Access = dyn_cast<MemberExpr>(Inner);
                    Access && Access->getMemberDecl() == Flag &&
                    isa<CXXThisExpr>(Access->getBase()->IgnoreParenImpCasts()))
                  return false;
                if (isa<CallExpr, CXXConstructExpr, CXXBindTemporaryExpr,
                        DeclRefExpr, MemberExpr, CXXDefaultArgExpr,
                        CXXDefaultInitExpr>(Inner))
                  return MayWriteFlag(Inner);
                return llvm::any_of(keptChildren(Inner), OtherThanOwn);
              };
          auto [It, Inserted] = LocalMembers.try_emplace(Definition, false);
          bool Writes = It->second;
          if (Inserted) {
            Writes = OtherThanOwn(Definition->getBody());
            LocalMembers[Definition] = Writes;
          }
          return Writes || llvm::any_of(Member->arguments(), MayWriteFlag);
        }
      }
      if (const auto *Call = dyn_cast<CallExpr>(S);
          Call && Follow(Call->getDirectCallee()))
        return true;
      if (const auto *Construct = dyn_cast<CXXConstructExpr>(S);
          Construct && Follow(Construct->getConstructor()))
        return true;
      if (const auto *Temporary = dyn_cast<CXXBindTemporaryExpr>(S);
          Temporary && Follow(Temporary->getTemporary()->getDestructor()))
        return true;
      // Each default once, which the calls of a function share.
      const Expr *Default = nullptr;
      if (const auto *Argument = dyn_cast<CXXDefaultArgExpr>(S))
        Default = Argument->getExpr();
      else if (const auto *Init = dyn_cast<CXXDefaultInitExpr>(S))
        Default = Init->getExpr();
      if (Default) {
        auto [It, Inserted] = Defaults.try_emplace(Default, false);
        if (!Inserted)
          return It->second;
        const bool Writes = MayWriteFlag(Default);
        Defaults[Default] = Writes;
        return Writes;
      }
      return llvm::any_of(keptChildren(S), MayWriteFlag);
    };
    // Whether the target of the assignment is the object it is when the flag
    // is read: it is reached again after the right side, which runs first,
    // `States[i].m_bStopped = States[i].m_bStopped || (++i, false)`, so only
    // through `this`, members, constant indices and locals that don't change.
    TCRecursive<bool(const Expr *, bool)> Fixed = [&](const Expr *E,
                                                        bool Value) {
      E = E->IgnoreParenImpCasts();
      if (isa<CXXThisExpr>(E))
        return true;
      if (const auto *Ref = dyn_cast<DeclRefExpr>(E)) {
        const auto *Variable = dyn_cast<VarDecl>(Ref->getDecl());
        if (!Value)
          return Ref->getDecl() == Flag ||
                 (Variable && (!Variable->getType()->isPointerType() ||
                               (Variable->hasLocalStorage() &&
                                !isChangedVariable(Variable))));
        return Variable && Variable->hasLocalStorage() &&
               !isChangedVariable(Variable);
      }
      if (const auto *Member = dyn_cast<MemberExpr>(E))
        return Fixed(Member->getBase(), Member->isArrow());
      if (const auto *Subscript = dyn_cast<ArraySubscriptExpr>(E)) {
        const Expr *Index = Subscript->getIdx();
        return (Index->isValueDependent() ||
                        !integerConstantExprOf(Index, Context)
                    ? Fixed(Index, true)
                    : true) &&
               Fixed(Subscript->getBase(), Subscript->getBase()
                                               ->IgnoreParenImpCasts()
                                               ->getType()
                                               ->isPointerType());
      }
      if (const auto *Deref = dyn_cast<UnaryOperator>(E);
          Deref && Deref->getOpcode() == UO_Deref)
        return Fixed(Deref->getSubExpr(), true);
      return false;
    };
    TCRecursive<bool(const Expr *)> KeepsSet = [&](const Expr *Value) {
      Value = Value->IgnoreParenImpCasts();
      // The flag itself, which an expression that changes something, like
      // `States[i++].m_bDestroyed`, can't tell is the same.
      if (!Binary->getLHS()->HasSideEffects(Context) &&
          Fixed(Binary->getLHS(), false) &&
          utils::areStatementsIdentical(
              Value, Binary->getLHS()->IgnoreParenImpCasts(), Context))
        return true;
      if (const std::optional<APValue> Folded = foldedValueOf(Value, Context);
          Folded && Folded->isInt())
        return !Folded->getInt().isZero();
      const auto *Or = dyn_cast<BinaryOperator>(Value);
      return Or && Or->getOpcode() == BO_LOr &&
             ((KeepsSet(Or->getLHS()) && !suspendsIn(Or->getRHS(), Context) &&
               !startedPhases(Or->getRHS(), Context) &&
               !MayWriteFlag(Or->getRHS())) ||
              KeepsSet(Or->getRHS()));
    };
    if (Binary->getOpcode() == BO_Assign && KeepsSet(Binary->getRHS()))
      SetsTrue = true;
    if (SetsTrue) {
      checkFlagUse(Binary, Flag, Context);
      return;
    }
    if (Binary->getOpcode() == BO_Assign) {
      const auto *Literal = dyn_cast<CXXBoolLiteralExpr>(
          Binary->getRHS()->IgnoreParenImpCasts());
      if (!Literal || !Literal->getValue())
        Report(Binary->getOperatorLoc());
      // What the assignment gives is the flag, like in `(bFlag = true) =
      // false`.
      else
        checkFlagUse(Binary, Flag, Context);
      return;
    }
    if (Binary->isAssignmentOp() || Binary->isCompoundAssignmentOp())
      Report(Binary->getOperatorLoc());
    return;
  }
  // The address of the flag, `&bFlag` or `std::addressof(bFlag)`, at
  // \p Loc.
  auto CheckAddress = [&](const Expr *Address, SourceLocation Loc) {
    // Cast to a pointer that can change it, also after a cast that adds
    // const, `const_cast<bool *>(static_cast<bool const *>(&bFlag))`.
    if (castToChangeable(Address, Context)) {
      Report(Loc);
      return;
    }
    // As what it is converted to, like `bool const *`.
    // Only tested, like `bool(&bFlag)`, it changes nothing.
    const Expr *Converted = nullptr;
    const DynTypedNode Held = parentOf(Address, Context, Converted);
    // What an atomic operation does to it: loads it, `__atomic_load_n(
    // &bFlag, ...)`, or stores true, `__atomic_store_n(&bFlag, true, ...)`,
    // which can't clear it, as what it operates on; anything else, also as
    // where it puts a result, `__atomic_load(&bOther, &bFlag, ...)`, can.
    if (const auto *Atomic = Held.get<AtomicExpr>()) {
      if (Atomic->getPtr()->IgnoreParenImpCasts() !=
          Address->IgnoreParenImpCasts()) {
        Report(Loc);
        return;
      }
      if (isAtomicLoad(Atomic))
        return;
      switch (Atomic->getOp()) {
      case AtomicExpr::AO__atomic_store_n:
      case AtomicExpr::AO__c11_atomic_store:
      case AtomicExpr::AO__atomic_exchange_n:
      case AtomicExpr::AO__c11_atomic_exchange:
        if (isConstantTrue(Atomic->getVal1(), Context))
          return;
        break;
      default:
        break;
      }
      Report(Loc);
      return;
    }
    const QualType Pointee = Converted && Converted->getType()->isPointerType()
                                 ? Converted->getType()->getPointeeType()
                                 : QualType();
    if (!Pointee.isNull() && !Pointee.isConstQualified())
      Report(Loc);
    // Kept in a local pointer to const, which changes it where the const
    // is cast away, `*const_cast<bool *>(pFlag) = false`, also in copies of
    // it, `bool const *pCopy = pFlag`, also assigned to one, `pFlag =
    // &bFlag`.
    else if (const VarDecl *Local = [&]() -> const VarDecl * {
               if (const auto *Variable = Held.get<VarDecl>())
                 return Variable;
               const auto *Assign = Held.get<BinaryOperator>();
               if (!Assign || Assign->getOpcode() != BO_Assign ||
                   Assign->getRHS() != Converted)
                 return nullptr;
               const auto *Target = dyn_cast<DeclRefExpr>(
                   Assign->getLHS()->IgnoreParenImpCasts());
               return Target ? dyn_cast<VarDecl>(Target->getDecl()) : nullptr;
             }();
             Local && Local->hasLocalStorage() &&
             Local->getType()->isPointerType())
      if (const auto *Function = dyn_cast_or_null<FunctionDecl>(
              Local->getParentFunctionOrMethod());
          Function && Function->getBody()) {
        llvm::SmallVector<const VarDecl *, 4> Aliases{Local};
        llvm::SmallPtrSet<const VarDecl *, 4> Seen{Local};
        // What a pointer has where it is used: the address of the flag or
        // a copy of a pointer that has it, or what can't be told. Pointed
        // elsewhere before, `pFlag = &bLocal`, it doesn't point at it.
        // Also either value of a conditional, `bChoose ? pFlag : &bLocal`,
        // the last of a comma and a cast.
        TCRecursive<bool(const Expr *, int)> PointsAtFlagIn =
            [&](const Expr *Value, int Depth) {
              if (!Value || Depth > 8)
                return true;
              Value = Value->IgnoreParenImpCasts();
              if (const auto *Conditional =
                      dyn_cast<ConditionalOperator>(Value))
                return llvm::any_of(keptArms(Conditional),
                                    [&](const Expr *Arm) {
                                      return PointsAtFlagIn(Arm, Depth + 1);
                                    });
              if (const auto *Comma = dyn_cast<BinaryOperator>(Value);
                  Comma && Comma->getOpcode() == BO_Comma)
                return PointsAtFlagIn(Comma->getRHS(), Depth + 1);
              if (const auto *Cast = dyn_cast<ExplicitCastExpr>(Value))
                return PointsAtFlagIn(Cast->getSubExpr(), Depth + 1);
              const auto *Ref = dyn_cast<DeclRefExpr>(Value);
              return Value == Address ||
                     (Ref && Seen.contains(dyn_cast<VarDecl>(Ref->getDecl())));
            };
        auto PointsAtFlag = [&](const Expr *Value) {
          return PointsAtFlagIn(Value, 0);
        };
        // The uses of the locals of the function, found once however many
        // aliases there are.
        llvm::DenseMap<const VarDecl *,
                       llvm::SmallVector<const DeclRefExpr *, 4>>
            Uses;
        for (const auto &Nodes : matchEach<DeclRefExpr>(
                 declRefExpr(to(varDecl(hasLocalStorage()))).bind("ref"),
                 *Function->getBody(), Context)) {
          const auto *Use = Nodes.getNodeAs<DeclRefExpr>("ref");
          Uses[cast<VarDecl>(Use->getDecl())].push_back(Use);
        }
        for (size_t iAlias = 0; iAlias < Aliases.size(); ++iAlias)
          for (const DeclRefExpr *Ref : Uses.lookup(Aliases[iAlias])) {
            if (!runsWhereItIs(Ref, Context) ||
                !PointsAtFlag(assignedValueAt(Aliases[iAlias], Ref)))
              continue;
            // Past the read of the pointer, which `parentOf` stops at.
            DynTypedNode Up = DynTypedNode::create(*Ref);
            const ExplicitCastExpr *Cast = nullptr;
            for (int Depth = 0; Depth < 256 && !Cast; ++Depth) {
              const auto Parents = instantiatedParents(Up, Context);
              if (Parents.empty())
                break;
              // Also as a value of a conditional, `bChoose ? pFlag :
              // pFlag`, the last of a comma, `(0, pFlag)`, or moved along,
              // `pFlag + 0`, which point there too.
              const Expr *Child = Up.get<Expr>();
              const auto *Conditional =
                  Parents[0].get<AbstractConditionalOperator>();
              const auto *Binary = Parents[0].get<BinaryOperator>();
              const bool Value =
                  (Conditional && Conditional->getCond() != Child) ||
                  (Binary && Binary->getOpcode() == BO_Comma &&
                   Binary->getRHS() == Child) ||
                  (Binary && Binary->isAdditiveOp() &&
                   Binary->getType()->isPointerType());
              if (!(Value || Parents[0].get<ImplicitCastExpr>() ||
                    Parents[0].get<ParenExpr>() ||
                    Parents[0].get<ExplicitCastExpr>()))
                break;
              Cast = Parents[0].get<ExplicitCastExpr>();
              // One that keeps it a pointer to const, `static_cast<bool
              // const *>(pFlag)`, is the same pointer.
              if (Cast && Cast->getType()->isPointerType() &&
                  pointsToConst(Cast->getType()))
                Cast = nullptr;
              Up = Parents[0];
            }
            // Dereferenced, it is the flag, also bound to a reference, `bool
            // const &bAlias = *pFlag`, whose const can be cast away, and so
            // is an element of it, `pFlag[0]`.
            const auto UpParents = instantiatedParents(Up, Context);
            if (const auto *Deref = Cast || UpParents.empty()
                                        ? nullptr
                                        : UpParents[0].get<UnaryOperator>();
                Deref && Deref->getOpcode() == UO_Deref) {
              checkFlagUse(Deref, Flag, Context);
              continue;
            }
            if (const auto *Subscript =
                    Cast || UpParents.empty()
                        ? nullptr
                        : UpParents[0].get<ArraySubscriptExpr>();
                Subscript && Up.get<Expr>() &&
                Subscript->getBase()->IgnoreParenImpCasts() ==
                    Up.get<Expr>()->IgnoreParenImpCasts()) {
              checkFlagUse(Subscript, Flag, Context);
              continue;
            }
            if (!Cast) {
              // Copied to another local pointer, `bool const *pCopy =
              // pFlag`, or assigned to one, `pCopy = pFlag`, also as a
              // value of a conditional or the last of a comma, `pCopy =
              // bChoose ? pFlag : &bLocal`.
              for (int Depth = 0; Depth < 256; ++Depth) {
                const auto Parents = instantiatedParents(Up, Context);
                const Expr *Child = Up.get<Expr>();
                if (Parents.empty())
                  break;
                if (const auto *Conditional =
                        Parents[0].get<ConditionalOperator>();
                    Conditional && Conditional->getCond() != Child) {
                  Up = Parents[0];
                  continue;
                }
                if (const auto *Comma = Parents[0].get<BinaryOperator>();
                    Comma && Comma->getOpcode() == BO_Comma &&
                    Comma->getRHS() == Child) {
                  Up = Parents[0];
                  continue;
                }
                // Also a cast that keeps it a pointer, `static_cast<bool
                // const *>(pFlag)`.
                if (Parents[0].get<ParenExpr>() ||
                    Parents[0].get<ImplicitCastExpr>() ||
                    (Parents[0].get<ExplicitCastExpr>() &&
                     Parents[0]
                         .get<ExplicitCastExpr>()
                         ->getType()
                         ->isPointerType())) {
                  Up = Parents[0];
                  continue;
                }
                break;
              }
              const auto Parents = instantiatedParents(Up, Context);
              const VarDecl *Copy =
                  Parents.empty() ? nullptr : Parents[0].get<VarDecl>();
              if (const auto *Assign = Parents.empty()
                                           ? nullptr
                                           : Parents[0].get<BinaryOperator>();
                  Assign && Assign->getOpcode() == BO_Assign &&
                  Assign->getRHS() == Up.get<Expr>())
                if (const auto *Target = dyn_cast<DeclRefExpr>(
                        Assign->getLHS()->IgnoreParenImpCasts()))
                  Copy = dyn_cast<VarDecl>(Target->getDecl());
              // Also a reference to it, `bool const *&pAlias = pFlag`.
              if (Copy && Copy->hasLocalStorage() &&
                  Copy->getType().getNonReferenceType()->isPointerType() &&
                  Seen.insert(Copy).second)
                Aliases.push_back(Copy);
              continue;
            }
            if (!Cast->getType()->isPointerType() ||
                pointsToConst(Cast->getType()))
              continue;
            // Dereferenced, it is used like the flag; kept, it can change
            // it anywhere, like taking its address.
            const Expr *DerefChild = nullptr;
            if (const auto *Deref =
                    parentOf(Cast, Context, DerefChild).get<UnaryOperator>();
                Deref && Deref->getOpcode() == UO_Deref)
              checkFlagUse(Deref, Flag, Context);
            else
              Report(Cast->getBeginLoc());
          }
      }
  };
  if (const auto *Unary = Parent.get<UnaryOperator>()) {
    if (Unary->isIncrementDecrementOp())
      Report(Unary->getOperatorLoc());
    else if (Unary->getOpcode() == UO_AddrOf)
      CheckAddress(Unary, Unary->getOperatorLoc());
    return;
  }
  if (const auto *Call = Parent.get<CXXOperatorCallExpr>();
      Call && Call->getNumArgs() >= 1 && Call->getArg(0) == Child &&
      Call->isAssignmentOp()) {
    // Setting it, like `bFlag = true` of an atomic.
    if (Call->getOperator() != OO_Equal || Call->getNumArgs() != 2 ||
        !isConstantTrue(Call->getArg(1), Context))
      Report(Call->getOperatorLoc());
    else if (Call->getType()->isReferenceType() || Call->isGLValue())
      checkFlagUse(Call, Flag, Context);
    return;
  }
  // Another non-const member operator of it, like `++` of an atomic.
  if (const auto *Call = Parent.get<CXXOperatorCallExpr>();
      Call && Call->getNumArgs() >= 1 && Call->getArg(0) == Child) {
    if (const auto *Method =
            dyn_cast_or_null<CXXMethodDecl>(Call->getDirectCallee());
        !Method || (!hasConstObject(Method) && !Method->isStatic()))
      Report(Call->getOperatorLoc());
    return;
  }
  // A non-const member function of it, which can clear it, like
  // `bFlag.store(false)` of an atomic. Only storing `true`, like
  // `bFlag.store(true)` or `bFlag.exchange(true)`, sets it, also with
  // Malterlib's atomics, `bFlag.f_Store(true)` or `bFlag.f_Exchange(true)`.
  // Called on it, implicit or explicit object alike (receiverCallOf), or
  // named on it.
  const CMemberCall Call = receiverCallOf(Parent, Child, Context);
  const auto *Member = Parent.get<MemberExpr>();
  if (Call || Member) {
    const CXXMethodDecl *Method =
        Call ? Call->getMethodDecl()
             : dyn_cast<CXXMethodDecl>(Member->getMemberDecl());
    if (!Method || hasConstObject(Method) || Method->isStatic())
      return;
    if (Call && Method->getIdentifier() &&
        llvm::is_contained({StringRef("store"), StringRef("exchange"),
                            StringRef("f_Store"), StringRef("f_Exchange")},
                           identifierTextOf(Method)) &&
        Call->getNumArgs() >= 1 && isConstantTrue(Call->getArg(0), Context))
      return;
    // `compare_exchange_strong(Expected, true)` sets it or leaves it, and so
    // does `f_CompareExchangeStrong(Expected, true)`.
    if (Call && Method->getIdentifier() &&
        (identifierTextOf(Method).starts_with("compare_exchange") ||
         identifierTextOf(Method).starts_with("f_CompareExchange")) &&
        Call->getNumArgs() >= 2 && isConstantTrue(Call->getArg(1), Context))
      return;
    Report(Member ? Member->getMemberLoc() : Call->getExprLoc());
    return;
  }
  // Bound to a non-const reference member, like `CAlias{Flag}` or
  // `CAlias(Flag)`.
  if (Parent.get<InitListExpr>() || Parent.get<CXXParenListInitExpr>()) {
    if (bindsMutableReferenceMember(Parent.get<Expr>(), Child))
      Report(Use->getBeginLoc());
    return;
  }
  if (const auto *Call = Parent.get<CallExpr>()) {
    const FunctionDecl *Callee = Call->getDirectCallee();
    if (isAddressOfCall(Call)) {
      CheckAddress(Call, Call->getBeginLoc());
      return;
    }
    // The object of a member operator, like a lambda's call operator, is its
    // first argument.
    const unsigned Offset = argumentShift(Call, Callee);
    for (unsigned iArgument = Offset; iArgument < Call->getNumArgs();
         ++iArgument) {
      if (Call->getArg(iArgument) != Child)
        continue;
      if (!Callee || iArgument - Offset >= Callee->getNumParams()) {
        Report(Use->getBeginLoc());
        return;
      }
      const QualType Type = Callee->getParamDecl(iArgument - Offset)->getType();
      if (Type->isReferenceType() &&
          !Type.getNonReferenceType().isConstQualified())
        Report(Use->getBeginLoc());
      // What gives it back is the flag too, `fg_Const(m_bDestroyed)`, also
      // as a const reference that a cast can change.
      else if (Call->isGLValue() &&
               llvm::is_contained(returnedArguments(Call), Child))
        checkFlagUse(Call, Flag, Context);
      // Also a pointer to it that it gives back, through which it can be
      // changed, `*const_cast<bool *>(fg_Pointer(m_bStopping)) = false`.
      else if (const Expr *Mutable = mutableAddressOf(Call, Child, Context))
        Report(Mutable->getBeginLoc());
    }
    return;
  }
  if (const auto *Construct = Parent.get<CXXConstructExpr>()) {
    const CXXConstructorDecl *Constructor = Construct->getConstructor();
    for (unsigned iArgument = 0; iArgument < Construct->getNumArgs();
         ++iArgument) {
      if (Construct->getArg(iArgument) != Child)
        continue;
      const QualType Type = iArgument < Constructor->getNumParams()
                                ? Constructor->getParamDecl(iArgument)->getType()
                                : QualType();
      if (Type.isNull() || (Type->isReferenceType() &&
                            !Type.getNonReferenceType().isConstQualified()))
        Report(Use->getBeginLoc());
    }
    return;
  }
  // Through a cast to a non-const reference, `const_cast<bool &>(bAlias) =
  // false`.
  if (const auto *Cast = Parent.get<ExplicitCastExpr>()) {
    if (Cast->isGLValue() && !Cast->getType().isConstQualified())
      checkFlagUse(Cast, Flag, Context);
    return;
  }
  if (const auto *Variable = Parent.get<VarDecl>()) {
    if (!Variable->getType()->isReferenceType())
      return;
    if (!Variable->getType().getNonReferenceType().isConstQualified()) {
      Report(Use->getBeginLoc());
      return;
    }
    // A local const reference to it is the flag too where the const is cast
    // away. Each is followed once while the outermost use is, also one made
    // of itself, `bool const &bAlias = bFirst ? bFlag : bAlias;`, and ones
    // made of others many times.
    static thread_local llvm::SmallPtrSet<const VarDecl *, 8> *s_pFollowed =
        nullptr;
    std::optional<llvm::SmallPtrSet<const VarDecl *, 8>> Owned;
    if (!s_pFollowed)
      s_pFollowed = &Owned.emplace();
    const llvm::scope_exit Release([&] {
      if (Owned)
        s_pFollowed = nullptr;
    });
    if (!s_pFollowed->insert(Variable).second)
      return;
    if (const auto *Function =
            Variable->hasLocalStorage()
                ? dyn_cast_or_null<FunctionDecl>(
                      Variable->getParentFunctionOrMethod())
                : nullptr;
        Function && Function->getBody())
      for (const auto &Nodes : matchEach<DeclRefExpr>(
               declRefExpr(to(varDecl(equalsNode(Variable)))).bind("ref"),
               *Function->getBody(), Context))
        // Not where it doesn't run, `sizeof(...)`.
        if (const auto *Ref = Nodes.getNodeAs<DeclRefExpr>("ref");
            runsWhereItIs(Ref, Context))
          checkFlagUse(Ref, Flag, Context);
    return;
  }
  // Returned by a non-const reference, which the caller can change it
  // through, also as the value of a future.
  if (const QualType Type = returnedType(Parent, Use, Context);
      !Type.isNull() && (Type->isReferenceType() || Type->isPointerType()) &&
      !pointsToConst(Type))
    Report(Use->getBeginLoc());
}

/// Whether \p E, a value a pointer \p Alias to the collection \p Field is
/// pointed at, may still point to it: it refers to the pointer itself or to
/// the collection, like `bChoose ? pItems : &Local`.
static bool mayStillPointTo(const Stmt *E, const VarDecl *Alias,
                            const FieldDecl *Field, int Depth = 0) {
  if (stackNearlyExhausted())
    return withStack([&] { return mayStillPointTo(E, Alias, Field, Depth); });
  if (!E || isa<LambdaExpr>(E) || Depth > 8)
    return false;
  if (const auto *Ref = dyn_cast<DeclRefExpr>(E)) {
    if (Ref->getDecl() == Alias)
      return true;
    // Also a copy of it kept before, `auto *pSaved = pItems`.
    if (const auto *Saved = dyn_cast<VarDecl>(Ref->getDecl());
        Saved && Saved->hasLocalStorage() && Saved->getInit() &&
        (Saved->getType()->isPointerType() ||
         Saved->getType()->isReferenceType()))
      return mayStillPointTo(Saved->getInit(), Alias, Field, Depth + 1);
    return false;
  }
  if (const auto *Member = dyn_cast<MemberExpr>(E);
      Member && Member->getMemberDecl() == Field)
    return true;
  return llvm::any_of(keptChildren(E), [&](const Stmt *Child) {
    return mayStillPointTo(Child, Alias, Field, Depth + 1);
  });
}

/// Whether \p Ref, of a pointer, is what an assignment points elsewhere,
/// `pItems = &Local`.
static bool isRepointing(const DeclRefExpr *Ref, ASTContext &Context) {
  // Also through a reference to the pointer, `pAlias = nullptr` with `auto
  // *&pAlias = pItems`, or through a pointer to it, `*ppItems = nullptr`: what
  // is written is a pointer, not the collection.
  const Expr *Target = Ref;
  for (int Depth = 0; Depth < 8; ++Depth) {
    const Expr *Child = nullptr;
    const DynTypedNode Parent = parentOf(Target, Context, Child);
    if (const auto *Assignment = Parent.get<BinaryOperator>())
      return Assignment->isAssignmentOp() && Assignment->getLHS() == Child &&
             Target->getType()->isPointerType();
    const auto *Deref = Parent.get<UnaryOperator>();
    if (!Deref || Deref->getOpcode() != UO_Deref)
      return false;
    Target = Deref;
  }
  return false;
}

void ActorPhaseCheck::checkEntriesUse(const Expr *Use, const FieldDecl *Field,
                                      unsigned Phases, ASTContext &Context,
                                      int Depth, const Expr *Object) {
  if (stackNearlyExhausted())
    return withStack([&] { checkEntriesUse(Use, Field, Phases, Context, Depth, Object); });
  // Also an alias of it that isn't run, `if constexpr (false)
  // Items.f_Clear()`.
  if (!runsWhereItIs(Use, Context))
    return;
  // Past a chain of aliases longer than is followed, what is done with it
  // can't be told, so it may change it.
  if (Depth > 64) {
    checkChange(Use, Object, nullptr, Field, Phases, Context);
    return;
  }
  const Expr *Child = nullptr;
  DynTypedNode Parent = parentOf(Use, Context, Child);
  // The object whose collection it is; an alias of the collection keeps the
  // object of what it was made from.
  if (const auto *Member = dyn_cast<MemberExpr>(Use);
      Member && Member->getMemberDecl() == Field)
    Object = Member->getBase();
  // Reading a pointer to the collection, like `p` in `p->f_Clear()`, isn't
  // a use of it; what is done with what it points to is.
  if (const auto *Cast = Parent.get<ImplicitCastExpr>();
      Cast && Cast->getCastKind() == CK_LValueToRValue &&
      Cast->getType()->isPointerType())
    Parent = parentOf(Cast, Context, Child);
  // A pointer to it is still one through a cast, `static_cast<decltype(p)>(p)`,
  // or as either value of a conditional, `bMember ? pItems : &Local`.
  for (int Level = 0; Level < 8; ++Level) {
    if (const auto *Conditional = Parent.get<ConditionalOperator>();
        Conditional && Conditional->getType()->isPointerType() &&
        Child != Conditional->getCond()) {
      Parent = parentOf(Conditional, Context, Child);
      continue;
    }
    if (const auto *Cast = Parent.get<ExplicitCastExpr>();
        Cast && Cast->getType()->isPointerType() &&
        Child->getType()->isPointerType()) {
      Parent = parentOf(Cast, Context, Child);
      continue;
    }
    // Also moved by an offset, `p + 0`, which can only stay at it.
    if (const auto *Offset = Parent.get<BinaryOperator>();
        Offset && Offset->isAdditiveOp() &&
        Offset->getType()->isPointerType() && Child->getType()->isPointerType()) {
      Parent = parentOf(Offset, Context, Child);
      continue;
    }
    // Also the collection itself through a cast to a reference to it,
    // `const_cast<TCMap<int, int> &>(fg_Const(mp_Items))`.
    if (const auto *Cast = Parent.get<ExplicitCastExpr>();
        Cast && Cast->isGLValue() && Child->isGLValue() &&
        Context.hasSameUnqualifiedType(Cast->getType(), Child->getType())) {
      Parent = parentOf(Cast, Context, Child);
      continue;
    }
    break;
  }
  if (const auto *Unary = Parent.get<UnaryOperator>();
      Unary && Unary->getOpcode() == UO_Deref) {
    checkEntriesUse(Unary, Field, Phases, Context, Depth + 1, Object);
    return;
  }
  // So is indexing the pointer, `p[0]`.
  if (const auto *Subscript = Parent.get<ArraySubscriptExpr>();
      Subscript && Child->getType()->isPointerType()) {
    checkEntriesUse(Subscript, Field, Phases, Context, Depth + 1, Object);
    return;
  }

  // A member function: one that removes entries changes the collection, and
  // an iterator can remove the entry it is at. \p Call is null where it is
  // only named, and its arguments other than the object begin at
  // \p FirstArgument.
  // Of a member function called on it, implicit or explicit object alike,
  // its arguments past the object (CMemberCall).
  auto CheckMethod = [&](const CXXMethodDecl *Method, CMemberCall Call,
                         const Expr *Named) {
    if (hasConstObject(Method))
      return;
    const Expr *Change = Call ? static_cast<const Expr *>(Call) : Named;
    // Assigning by name, like `mp_Items.operator=({})`, replaces its entries,
    // and so can another operator that isn't const, `operator-=`, like when
    // it is used as an operator, but `operator[]` and `operator()` are
    // lookups.
    if (const OverloadedOperatorKind Operator = Method->getOverloadedOperator();
        Operator == OO_Equal ||
        (Operator != OO_None && Operator != OO_Subscript &&
         Operator != OO_Call && !isAddingOperator(Operator) &&
         !(isValueOperator(Operator) &&
           Method->getNumParams() ==
               (Method->isExplicitObjectMemberFunction() ? 2u : 1u)))) {
      checkChange(Change, Object, nullptr, Field, Phases, Context);
      return;
    }
    // Destroying it, `mp_Items.~TCMap()`, removes its entries.
    if (isa<CXXDestructorDecl>(Method)) {
      checkChange(Change, Object, nullptr, Field, Phases, Context);
      return;
    }
    if (!Method->getIdentifier())
      return;
    // Also one that calls one of its object that does, `f_GetArray(_Len)` of
    // `f_SetLen(_Len); return f_GetArray();`, also deeper.
    if (callsOwnMethod(Method, RemovingMethodList)) {
      checkChange(Change, Object,
                  Call && Call->getNumArgs() > 0 ? Call->getArg(0) : nullptr,
                  Field, Phases, Context);
      return;
    }
    if (Call && matchesNamePattern(identifierTextOf(Method), IteratorMethodList))
      checkIterator(Call, Field, Phases, Context, Object, 0);
  };
  if (const CMemberCall Called = receiverCallOf(Parent, Child, Context)) {
    if (const CXXMethodDecl *Method = Called->getMethodDecl())
      CheckMethod(Method, Called, Called.call());
    return;
  }
  if (const auto *Member = Parent.get<MemberExpr>()) {
    // A member function named, not called, `&mp_Items.f_Clear` of a bound
    // pointer, also of one that removes.
    if (const auto *Method = dyn_cast<CXXMethodDecl>(Member->getMemberDecl()))
      CheckMethod(Method, CMemberCall(), Member);
    return;
  }
  // Returning a non-const reference or pointer to it lets the caller change
  // it anywhere.
  if (Parent.get<ReturnStmt>() || Parent.get<CoreturnStmt>()) {
    const QualType Type = returnedType(Parent, Use, Context);
    if (!Type.isNull() && (Type->isReferenceType() || Type->isPointerType()) &&
        !pointsToConst(Type))
      checkChange(Use, Object, nullptr, Field, Phases, Context);
    return;
  }
  if (const auto *Call = Parent.get<CXXOperatorCallExpr>();
      Call && Call->getNumArgs() >= 1 && Call->getArg(0) == Child &&
      isa_and_nonnull<CXXMethodDecl>(Call->getDirectCallee())) {
    // A member operator of the collection: assigning replaces its entries,
    // lookups like `mp_Items[Key]`, adding, `mp_Items += Other`, making a new
    // value, `mp_Items - Other`, and const operators don't remove any, and
    // other ones can.
    // Not one that is given it to consume, `fg_Move(mp_Items) & _Other` of
    // `operator&(this Self &&_Self, ...)`, which can take its entries.
    const auto *Method = cast<CXXMethodDecl>(Call->getDirectCallee());
    const bool Consumes =
        Call->getArg(0)->isXValue() &&
        (Method->isExplicitObjectMemberFunction()
             ? !Method->getParamDecl(0)->getType()->isLValueReferenceType()
             : Method->getRefQualifier() == RQ_RValue);
    if (Call->getOperator() == OO_Equal ||
        (Call->getOperator() != OO_Subscript &&
         Call->getOperator() != OO_Call &&
         !isAddingOperator(Call->getOperator()) &&
         !(isValueOperator(Call->getOperator()) && Call->getNumArgs() == 2 &&
           !Consumes) &&
         !hasConstObject(Method)))
      checkChange(Call, Object, nullptr, Field, Phases, Context);
    return;
  }
  // The address of it, `std::addressof(mp_Items)`, is like `&mp_Items`.
  // Passed on to be changed: by a non-const reference, like to fg_Move or
  // fg_Swap, but not to what only makes a fresh key of it, like fg_RandomID.
  if (const auto *Call = Parent.get<CallExpr>(); Call && !isAddressOfCall(Call)) {
    const FunctionDecl *Callee = Call->getDirectCallee();
    if (Callee && Callee->getIdentifier() &&
        matchesNamePattern(identifierTextOf(Callee), FreshKeyFunctionList))
      return;
    // A free `begin(Container)`, like a loop over the collection uses, gives an
    // iterator.
    if (Callee && Callee->getIdentifier() &&
        matchesNamePattern(identifierTextOf(Callee), IteratorMethodList)) {
      checkIterator(Call, Field, Phases, Context, Object, 0);
      return;
    }
    // The object of a member operator, like a lambda's call operator, is its
    // first argument.
    const unsigned Offset = argumentShift(Call, Callee);
    for (unsigned iArgument = Offset; iArgument < Call->getNumArgs();
         ++iArgument) {
      if (Call->getArg(iArgument) != Child)
        continue;
      const QualType Type =
          Callee && iArgument - Offset < Callee->getNumParams()
              ? Callee->getParamDecl(iArgument - Offset)->getType()
              : QualType();
      // By a non-const reference, or a pointer to it, like an alias
      // `auto *pItems = &mp_Items` given on.
      if (Type.isNull() ||
          (Type->isReferenceType() &&
           !Type.getNonReferenceType().isConstQualified()) ||
          (Type->isPointerType() && !pointsToConst(Type) &&
           Child->getType()->isPointerType())) {
        checkChange(Call, Object, nullptr, Field, Phases, Context);
        continue;
      }
      // By a const reference to what the call gives back, `fg_Const(mp_Items)`
      // of `t_CType const &fg_Const(t_CType const &_Value)`, which can be
      // it: what is done with that is done with it, also where the const is
      // cast away, `const_cast<TCMap<int, int> &>(fg_Const(mp_Items))`.
      if (Type->isReferenceType() && Call->isGLValue() &&
          Context.hasSameUnqualifiedType(Call->getType(),
                                         Type.getNonReferenceType()))
        checkEntriesUse(Call, Field, Phases, Context, Depth + 1, Object);
      // Also a pointer to it that it gives back, which can change it,
      // `const_cast<TCMap<int, int> *>(fg_Pointer(mp_Items))->f_Clear()`.
      else if (const Expr *Mutable = mutableAddressOf(Call, Child, Context))
        checkChange(Mutable, Object, nullptr, Field, Phases, Context);
    }
    return;
  }
  // Bound to a non-const reference member, like `CAlias{mp_Items}` or
  // `CAlias(mp_Items)`.
  if (Parent.get<InitListExpr>() || Parent.get<CXXParenListInitExpr>()) {
    if (bindsMutableReferenceMember(Parent.get<Expr>(), Child)) {
      checkChange(Parent.get<Expr>(), Object, nullptr, Field, Phases, Context);
      return;
    }
    // A pointer to it that isn't to const put in an element or a member,
    // `{pItems}`, holds its value there. Of an element of a local array,
    // `decltype(pItems) Aliases[] = {pItems};`, each element of it read,
    // `Aliases[0]`, is an alias of it, as is the pointer; elsewhere, where
    // what holds it uses what it points to, by the shared forward walk
    // (storageUsesOf), it can change it, as the address put there,
    // `{&mp_Items}`, does.
    if (!Child->getType()->isPointerType() ||
        pointsToConst(Child->getType()))
      return;
    const auto *List = Parent.get<InitListExpr>();
    const auto *Array =
        List ? dyn_cast_or_null<VarDecl>(
                   instantiatedParents(*List, Context).empty()
                       ? nullptr
                       : instantiatedParents(*List, Context)[0].get<VarDecl>())
             : nullptr;
    const FunctionDecl *Enclosing = enclosingPhaseFunction(Use, Context);
    if (Array && Array->hasLocalStorage() && Array->getType()->isArrayType() &&
        Array->getInit() == List && Enclosing && Enclosing->getBody()) {
      unsigned Index = 0;
      while (Index < List->getNumInits() &&
             List->getInit(Index)->getSourceRange() != Child->getSourceRange())
        ++Index;
      for (const DeclRefExpr *Name : referencesTo(Enclosing, Array)) {
        const Expr *Decayed = nullptr;
        const auto *Element = dyn_cast_or_null<ArraySubscriptExpr>(
            parentOf(Name, Context, Decayed).get<ArraySubscriptExpr>());
        if (!Element || Element->getBase() != Decayed) {
          // The array used whole, given or kept, can change what each
          // element points to anywhere.
          const CStorageUses Uses = storageUsesOf(Name, 1, Context);
          if (Uses.bWritten || Uses.bGiven || Uses.bKept)
            checkChange(Child, Object, nullptr, Field, Phases, Context);
          continue;
        }
        // Not another element, by a constant index.
        if (const std::optional<llvm::APSInt> Constant =
                constantIntegerOf(Element->getIdx(), Context);
            Constant && *Constant != Index)
          continue;
        checkEntriesUse(Element, Field, Phases, Context, Depth + 1, Object);
      }
      return;
    }
    // The value put there, past the read of the pointer.
    llvm::ArrayRef<Expr *> Inits;
    if (List)
      Inits = llvm::ArrayRef(List->getInits(), List->getNumInits());
    else if (const auto *Parens = Parent.get<CXXParenListInitExpr>())
      Inits = Parens->getInitExprs();
    for (const Expr *Value : Inits)
      if (Value->getSourceRange() == Child->getSourceRange()) {
        const CStorageUses Uses = storageUsesOf(Value, 0, Context);
        if (Uses.bWritten || Uses.bGiven || Uses.bKept)
          checkChange(Child, Object, nullptr, Field, Phases, Context);
        break;
      }
    return;
  }
  if (const auto *Construct = Parent.get<CXXConstructExpr>()) {
    const CXXConstructorDecl *Constructor = Construct->getConstructor();
    for (unsigned iArgument = 0; iArgument < Construct->getNumArgs();
         ++iArgument) {
      if (Construct->getArg(iArgument) != Child ||
          iArgument >= Constructor->getNumParams())
        continue;
      const QualType Type = Constructor->getParamDecl(iArgument)->getType();
      // By a non-const reference, or a pointer to it, like an alias `auto
      // *pItems = &mp_Items` given on, like to a function.
      if ((Type->isReferenceType() &&
           !Type.getNonReferenceType().isConstQualified()) ||
          (Type->isPointerType() && !pointsToConst(Type) &&
           Child->getType()->isPointerType()))
        checkChange(Construct, Object, nullptr, Field, Phases, Context);
    }
    return;
  }
  // A non-const pointer or reference to the collection is an alias of it,
  // like the range of a loop over it, whose uses are checked the same way,
  // also a pointer it is assigned to, `pItems = pAlias`.
  const VarDecl *Alias = Parent.get<VarDecl>();
  // The assignment that made the alias, which isn't pointing it elsewhere.
  const Expr *Origin = nullptr;
  if (const auto *Binary = Parent.get<BinaryOperator>()) {
    // Also a member function called through a pointer to it, `(mp_Items.*
    // fClear)()`, which can be one that removes.
    // Not a pointer to it pointed elsewhere, `*ppItems = nullptr`, which
    // doesn't change the collection.
    const auto *Named = dyn_cast<MemberExpr>(Use);
    if (Binary->getLHS() == Child && Binary->isAssignmentOp() &&
        Child->getType()->isPointerType() &&
        !(Named && Named->getMemberDecl() == Field))
      return;
    if (Binary->getLHS() == Child &&
        (Binary->isAssignmentOp() || Binary->isPtrMemOp())) {
      checkChange(Binary, Object, nullptr, Field, Phases, Context);
      return;
    }
    if (Binary->getOpcode() != BO_Assign || Binary->getRHS() != Child ||
        !Child->getType()->isPointerType())
      return;
    const auto *Target =
        dyn_cast<DeclRefExpr>(Binary->getLHS()->IgnoreParenImpCasts());
    Alias = Target ? dyn_cast<VarDecl>(Target->getDecl()) : nullptr;
    Origin = Binary->getRHS();
    // A pointer to const kept in a local is followed, where its const can be
    // cast away, `q = p; const_cast<TCMap<int, int> *>(q)->f_Clear()`, but
    // not one kept elsewhere.
    if (pointsToConst(Child->getType()) &&
        (!Alias || !Alias->hasLocalStorage()))
      return;
    // Kept where it isn't followed, like in a member, it can be used
    // anywhere.
    if (!Alias || !Alias->hasLocalStorage()) {
      checkChange(Binary, Object, nullptr, Field, Phases, Context);
      return;
    }
  }
  const Expr *Unary = nullptr;
  if (const auto *AddressOf = Parent.get<UnaryOperator>();
      AddressOf && AddressOf->getOpcode() == UO_AddrOf)
    Unary = AddressOf;
  else if (const auto *Call = Parent.get<CallExpr>(); isAddressOfCall(Call))
    Unary = Call;
  if (Unary) {
    const Expr *AddressChild = nullptr;
    const DynTypedNode AddressParent = parentOf(Unary, Context, AddressChild);
    Alias = AddressParent.get<VarDecl>();
    // Also assigned to a local pointer, `pItems = &mp_Items`.
    if (const auto *Assign = AddressParent.get<BinaryOperator>();
        !Alias && Assign && Assign->getOpcode() == BO_Assign &&
        Assign->getRHS()->IgnoreParenImpCasts() == Unary)
      if (const auto *Target =
              dyn_cast<DeclRefExpr>(Assign->getLHS()->IgnoreParenImpCasts());
          Target && isa<VarDecl>(Target->getDecl()) &&
          cast<VarDecl>(Target->getDecl())->hasLocalStorage()) {
        Alias = cast<VarDecl>(Target->getDecl());
        Origin = Unary;
      }
    // Converted to a pointer to const, like given to `fg_Read(TCMap<int, int>
    // const *_pItems)`, it can't change it; kept in a local, it can where the
    // const is cast away, `const_cast<TCMap<int, int> *>(pItems)->f_Clear()`.
    if (!Alias && castToChangeable(Unary, Context)) {
      checkChange(Unary, Object, nullptr, Field, Phases, Context);
      return;
    }
    if (!Alias &&
        (pointsToConst(Unary->getType()) ||
         (AddressChild->getType()->isPointerType() &&
          pointsToConst(AddressChild->getType()))))
      return;
    if (!Alias) {
      checkChange(Unary, Object, nullptr, Field, Phases, Context);
      return;
    }
  }
  if (!Alias)
    return;
  const QualType Type = Alias->getType();
  if (!Type->isReferenceType() && !Type->isPointerType())
    return;
  // A const one changes it only where the const is cast away,
  // `const_cast<TCMap<int, int> &>(Alias).f_Clear()`.
  const bool Const = pointsToConst(Type);
  auto CastAwayConst = [&](const Expr *Ref) -> const Expr * {
    DynTypedNode Node = DynTypedNode::create(*Ref);
    // Of a pointer, also through what it points to, once,
    // `const_cast<TCMap<int, int> &>(*pAlias)` or `pAlias[0]`.
    bool Dereferenced = !Type->isPointerType();
    for (int Depth = 0; Depth < 256; ++Depth) {
      const auto Parents = instantiatedParents(Node, Context);
      if (Parents.empty())
        return nullptr;
      if (const auto *Cast = Parents[0].get<ExplicitCastExpr>();
          Cast && (isa<CXXConstCastExpr>(Cast) || isa<CStyleCastExpr>(Cast)))
        return (Cast->isGLValue() && !Cast->getType().isConstQualified()) ||
                       (Cast->getType()->isPointerType() &&
                        !pointsToConst(Cast->getType()))
                   ? Cast
                   : nullptr;
      // Also as either value of a conditional that designates it, `bChoose
      // ? Alias : Alias`, or the last of a comma.
      const Expr *Child = Node.get<Expr>();
      if (const auto *Deref = Parents[0].get<UnaryOperator>();
          !Dereferenced && Deref && Deref->getOpcode() == UO_Deref) {
        Dereferenced = true;
        Node = Parents[0];
        continue;
      }
      if (const auto *Subscript = Parents[0].get<ArraySubscriptExpr>();
          !Dereferenced && Subscript && Child &&
          Subscript->getBase()->IgnoreParenImpCasts() ==
              Child->IgnoreParenImpCasts()) {
        Dereferenced = true;
        Node = Parents[0];
        continue;
      }
      const auto *Conditional =
          Parents[0].get<AbstractConditionalOperator>();
      const auto *Comma = Parents[0].get<BinaryOperator>();
      if (!Parents[0].get<ParenExpr>() && !Parents[0].get<ImplicitCastExpr>() &&
          !(Conditional && Conditional->isGLValue() &&
            Conditional->getCond() != Child) &&
          !(Comma && Comma->getOpcode() == BO_Comma &&
            Comma->getRHS() == Child))
        return nullptr;
      Node = Parents[0];
    }
    return nullptr;
  };
  // Whether \p Ref, of a const alias, makes another alias of it: a local
  // reference or pointer, its address, or, of a pointer, an assignment.
  auto MakesAlias = [&](const DeclRefExpr *Ref) {
    const Expr *Child = nullptr;
    DynTypedNode Parent = parentOf(Ref, Context, Child);
    // A pointer is copied by its value, `auto const *p1 = p0`, also through
    // a cast that keeps it a pointer, `static_cast<bool const *>(p0)`.
    for (int Level = 0; Type->isPointerType() && Level < 8; ++Level) {
      const auto *Cast = Parent.get<CastExpr>();
      if (!Cast || !Cast->getType()->isPointerType())
        break;
      Parent = parentOf(Cast, Context, Child);
    }
    const auto *Local = Parent.get<VarDecl>();
    const auto *Address = Parent.get<UnaryOperator>();
    return (Local && Local->hasLocalStorage() &&
            (Local->getType()->isReferenceType() ||
             Local->getType()->isPointerType())) ||
           (Address && Address->getOpcode() == UO_AddrOf) ||
           (Type->isPointerType() && Parent.get<BinaryOperator>());
  };
  const FunctionDecl *Enclosing = enclosingPhaseFunction(Use, Context);
  if (!Enclosing || !Enclosing->getBody())
    return;
  // The uses of each alias are looked at once while a use of the collection
  // is, also of aliases assigned each other, `p0 = p1; p1 = p0;`, which would
  // otherwise be looked at once per path through them.
  using CExpanded = llvm::DenseSet<std::pair<const VarDecl *, const Expr *>>;
  static thread_local CExpanded *s_pExpanded = nullptr;
  std::optional<CExpanded> Owned;
  if (!s_pExpanded)
    s_pExpanded = &Owned.emplace();
  const llvm::scope_exit Release([&] {
    if (Owned)
      s_pExpanded = nullptr;
  });
  if (!s_pExpanded->insert({Alias, Origin}).second)
    return;
  for (const DeclRefExpr *Ref : referencesTo(Enclosing, Alias)) {
    // A copy of the collection that a lambda captured is its own, but a copy
    // of a pointer to it points to it too.
    if (!Type->isPointerType() && isCapturedByCopyAt(Ref))
      continue;
    // Pointing the pointer elsewhere doesn't change the collection, and its
    // uses after that, on every path, are of something else, also of a
    // pointer to const.
    if (isRepointing(Ref, Context))
      continue;
    if (Type->isPointerType()) {
      // Unless what it is pointed at may still be the collection, like
      // `p = bChoose ? p : &Local`.
      if (const Expr *Assigned = assignedOnEveryPathBefore(Ref, Alias, Context);
          Assigned && Assigned != Origin && !mayStillPointTo(Assigned, Alias, Field))
        continue;
    }
    if (Const) {
      if (const Expr *Cast = CastAwayConst(Ref))
        checkEntriesUse(Cast, Field, Phases, Context, Depth + 1, Object);
      // Also another const alias made of it, `auto const &Second = First`
      // or `auto const *pItems = &First`, where the const can be cast away.
      else if (MakesAlias(Ref))
        checkEntriesUse(Ref, Field, Phases, Context, Depth + 1, Object);
      continue;
    }
    checkEntriesUse(Ref, Field, Phases, Context, Depth + 1, Object);
  }
}

/// Whether \p Child is an argument of the call operator \p Call of a
/// function object, like a lambda, not its object.
static bool isGivenToFunctionObject(const CXXOperatorCallExpr *Call,
                                    const Expr *Child) {
  return Call->getOperator() == OO_Call && Call->getNumArgs() >= 1 &&
         Call->getArg(0)->IgnoreParenImpCasts() !=
             Child->IgnoreParenImpCasts();
}

/// Whether \p Call calls a function of the standard library, like
/// `std::distance`, which can't remove from a collection through an iterator.
/// Whether \p Call moves or forwards its argument, like `std::move(iEntry)`,
/// and gives it.
static bool isMove(const CallExpr *Call) {
  const StringRef Name = calleeName(Call);
  return Call->getNumArgs() == 1 && isMoveOrForwardFunction(Name);
}

/// Whether \p Call is of a function of the standard library that doesn't
/// call what it is given, like `std::distance`, unlike `std::invoke`.
static bool isStandardFunction(const CallExpr *Call) {
  const FunctionDecl *Callee = Call->getDirectCallee();
  if (!Callee || !Callee->isInStdNamespace())
    return false;
  // Not one that calls what it is given, like `std::invoke` or `std::async`,
  // also an algorithm given a function object.
  if (Callee->getIdentifier() &&
      llvm::is_contained({StringRef("invoke"), StringRef("invoke_r"),
                          StringRef("apply"), StringRef("bind"),
                          StringRef("bind_front"), StringRef("bind_back"),
                          StringRef("mem_fn"), StringRef("visit"),
                          StringRef("async"), StringRef("thread"),
                          StringRef("jthread"), StringRef("function")},
                         identifierTextOf(Callee)))
    return false;
  return llvm::none_of(Call->arguments(), [](const Expr *Argument) {
    const QualType Type = Argument->getType().getNonReferenceType();
    if (Type->isFunctionPointerType() || Type->isMemberFunctionPointerType())
      return true;
    const CXXRecordDecl *Record = Type->getAsCXXRecordDecl();
    if (!Record || !Record->hasDefinition())
      return false;
    if (Record->isLambda())
      return true;
    return llvm::any_of(Record->getDefinition()->methods(),
                        [](const CXXMethodDecl *Method) {
                          return Method->getOverloadedOperator() == OO_Call;
                        });
  });
}

/// Whether \p E, past implicit nodes and copies, is returned, to a caller
/// that can use it anywhere.
static bool isReturned(const Expr *E, ASTContext &Context) {
  DynTypedNode Node = DynTypedNode::create(*E);
  for (int Depth = 0; Depth < 16; ++Depth) {
    const auto Parents = instantiatedParents(Node, Context);
    if (Parents.empty())
      return false;
    const DynTypedNode &Parent = Parents[0];
    if (Parent.get<ReturnStmt>() || Parent.get<CoreturnStmt>())
      return true;
    const auto *Construct = Parent.get<CXXConstructExpr>();
    if (!(Construct && Construct->getNumArgs() == 1 &&
          Construct->getConstructor()->isCopyOrMoveConstructor()) &&
        !Parent.get<ImplicitCastExpr>() && !Parent.get<ParenExpr>() &&
        !Parent.get<CXXBindTemporaryExpr>() &&
        !Parent.get<MaterializeTemporaryExpr>() &&
        !Parent.get<ExprWithCleanups>())
      return false;
    Node = Parent;
  }
  return false;
}

void ActorPhaseCheck::checkIterator(const Expr *Iterator,
                                    const FieldDecl *Field, unsigned Phases,
                                    ASTContext &Context, const Expr *Object,
                                    int Depth) {
  if (stackNearlyExhausted())
    return withStack([&] { checkIterator(Iterator, Field, Phases, Context, Object, Depth); });
  // Past as many copies as the code can have, what is done with it can't be
  // told, so it may remove.
  if (Depth > 256) {
    checkChange(Iterator, Object, nullptr, Field, Phases, Context);
    return;
  }
  // Returned, the caller can remove the entry it is at anywhere.
  if (isReturned(Iterator, Context)) {
    checkChange(Iterator, Object, nullptr, Field, Phases, Context);
    return;
  }
  const Expr *Child = nullptr;
  const DynTypedNode Parent = parentOf(Iterator, Context, Child);
  // A removal through a temporary iterator, like
  // `mp_Items.f_GetIterator().f_Remove()`.
  // Called on it, implicit or explicit object alike (receiverCallOf), or
  // named on it.
  const CMemberCall Call = receiverCallOf(Parent, Child, Context);
  if (const auto *Member = Parent.get<MemberExpr>(); Call || Member) {
    const CXXMethodDecl *Method =
        Call ? Call->getMethodDecl()
             : dyn_cast<CXXMethodDecl>(Member->getMemberDecl());
    if (Method && Method->getIdentifier() &&
        matchesNamePattern(identifierTextOf(Method), RemovingMethodList)) {
      checkChange(Member ? static_cast<const Expr *>(Member) : Call.call(),
                  Object, nullptr, Field, Phases, Context);
      return;
    }
    // Another iterator of the same collection that it makes, like
    // `iEntry.f_GetIterator()`, which can remove entries too.
    const CXXRecordDecl *IteratorClass =
        Iterator->getType().getNonReferenceType()->getAsCXXRecordDecl();
    if (Method && Call && IteratorClass &&
        !Method->getReturnType()->isReferenceType()) {
      const CXXRecordDecl *Result =
          Method->getReturnType()->getAsCXXRecordDecl();
      if (Result &&
          Result->getCanonicalDecl() == IteratorClass->getCanonicalDecl())
        checkIterator(Call, Field, Phases, Context, Object, Depth + 1);
    }
    return;
  }
  if (const auto *Variable = Parent.get<VarDecl>()) {
    checkIteratorUses(Variable, Field, Phases, Context, Object, Depth);
    return;
  }
  // Either value of a conditional, `bA ? mp_Items.f_GetIterator(A) : ...`.
  if (const auto *Conditional = Parent.get<AbstractConditionalOperator>();
      Conditional && Conditional->getCond()->IgnoreParenImpCasts() !=
                         Child->IgnoreParenImpCasts()) {
    checkIterator(Conditional, Field, Phases, Context, Object, Depth + 1);
    return;
  }
  // A member function called through a pointer to it, `(iEntry.*fRemove)()`,
  // can be one that removes.
  if (const auto *Binary = Parent.get<BinaryOperator>();
      Binary && Binary->isPtrMemOp()) {
    checkChange(Binary, Object, nullptr, Field, Phases, Context);
    return;
  }
  // Assigned to a local, `iEntry = mp_Items.f_GetIterator()`.
  if (const auto *Assign = Parent.get<CXXOperatorCallExpr>();
      Assign && Assign->getOperator() == OO_Equal && Assign->getNumArgs() == 2 &&
      Assign->getArg(1)->IgnoreParenImpCasts() == Child->IgnoreParenImpCasts()) {
    if (const auto *Ref =
            dyn_cast<DeclRefExpr>(Assign->getArg(0)->IgnoreParenImpCasts()))
      if (const auto *Variable = dyn_cast<VarDecl>(Ref->getDecl()))
        checkIteratorUses(Variable, Field, Phases, Context, Object, Depth + 1,
                          Assign->getArg(1));
    return;
  }
  // Given to a function, which can remove the entry it is at; the operators
  // of the iterator only move it, and the standard algorithms, like
  // `std::distance`, have no collection to remove from.
  // Also given to a function object, `fRemove(mp_Items.f_GetIterator())`.
  if (const auto *Call = Parent.get<CallExpr>();
      Call && (!isa<CXXOperatorCallExpr>(Call) ||
               isGivenToFunctionObject(cast<CXXOperatorCallExpr>(Call),
                                       Child))) {
    // Moving it gives the iterator, `std::move(iEntry)`.
    if (isMove(Call))
      checkIterator(Call, Field, Phases, Context, Object, Depth + 1);
    else if (!isStandardFunction(Call))
      checkChange(Call, Object, nullptr, Field, Phases, Context);
  }
  // A copy of it, which can remove too.
  else if (const auto *Construct = Parent.get<CXXConstructExpr>();
           Construct && Construct->getNumArgs() == 1 &&
           Construct->getConstructor()->isCopyOrMoveConstructor())
    checkIterator(Construct, Field, Phases, Context, Object, Depth + 1);
  // Kept in an object, like `CHolder{mp_Items.f_GetIterator()}`, which can
  // remove the entry it is at through it.
  else if (Parent.get<InitListExpr>() || Parent.get<CXXParenListInitExpr>() ||
           Parent.get<CXXConstructExpr>())
    checkChange(Iterator, Object, nullptr, Field, Phases, Context);
}

llvm::ArrayRef<const DeclRefExpr *>
ActorPhaseCheck::referencesTo(const FunctionDecl *Function,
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
    Visit(Function->getBody());
  }
  auto Found = It->second.find(Variable);
  return Found == It->second.end() ? llvm::ArrayRef<const DeclRefExpr *>()
                                   : llvm::ArrayRef<const DeclRefExpr *>(
                                         Found->second);
}

void ActorPhaseCheck::checkIteratorUses(const VarDecl *Iterator,
                                        const FieldDecl *Field,
                                        unsigned Phases, ASTContext &Context,
                                        const Expr *Object, int Depth,
                                        const Expr *Origin) {
  if (stackNearlyExhausted())
    return withStack([&] { checkIteratorUses(Iterator, Field, Phases, Context, Object, Depth, Origin); });
  // Copies assigned to each other, like `iA = iB; iB = iA;`, have their uses
  // looked at once while a use of the collection is, however many there are.
  // Past as many copies as the code can have, what is done with it can't be
  // told, so it may remove.
  if (Depth > 256) {
    if (Origin)
      checkChange(Origin, Object, nullptr, Field, Phases, Context);
    return;
  }
  using CExpanded = llvm::DenseSet<std::pair<const VarDecl *, const Expr *>>;
  static thread_local CExpanded *s_pExpanded = nullptr;
  std::optional<CExpanded> Owned;
  if (!s_pExpanded)
    s_pExpanded = &Owned.emplace();
  const llvm::scope_exit Release([&] {
    if (Owned)
      s_pExpanded = nullptr;
  });
  if (!s_pExpanded->insert({Iterator, Origin}).second)
    return;
  // Found from its declaration, which a copy assigned to later, like
  // `decltype(iEntry) iCopy;`, has no initializer to find it from.
  const auto Declarations = instantiatedParents(*Iterator, Context);
  const auto *Declaration =
      Declarations.empty() ? nullptr : Declarations[0].get<DeclStmt>();
  const Stmt *Start = Declaration ? static_cast<const Stmt *>(Declaration)
                                  : Iterator->getInit();
  const FunctionDecl *Enclosing =
      Start ? enclosingPhaseFunction(Start, Context) : nullptr;
  if (!Enclosing || !Enclosing->getBody())
    return;
  // Not after it is made another iterator on every path, `iEntry =
  // m_Other.f_GetIterator()`, unless that is what made this one, or it is
  // given itself or a copy of itself, `iEntry = iEntry` or `iEntry = iCopy`
  // with `auto iCopy = iEntry`, which keep its entry, also as either value of
  // a conditional, `iEntry = bKeep ? iEntry : iOther`.
  TCRecursive<bool(const Expr *, int)> IsItself = [&](const Expr *Assigned,
                                                        int Level) {
    if (!Assigned || Level > 4)
      return false;
    const Expr *E = skipWrappers(Assigned)->IgnoreParenImpCasts();
    if (const auto *Conditional = dyn_cast<AbstractConditionalOperator>(E))
      return llvm::any_of(keptArms(Conditional), [&](const Expr *Arm) {
        return IsItself(Arm, Level + 1);
      });
    const auto *Ref = dyn_cast<DeclRefExpr>(E);
    const auto *Variable = Ref ? dyn_cast<VarDecl>(Ref->getDecl()) : nullptr;
    if (!Variable)
      return false;
    if (Variable == Iterator)
      return true;
    if (!Variable->hasLocalStorage() || isa<ParmVarDecl>(Variable) ||
        isChangedVariable(Variable))
      return false;
    return IsItself(Variable->getInit(), Level + 1);
  };
  auto IsElsewhere = [&](const Stmt *Use) {
    const Expr *Assigned = assignedOnEveryPathBefore(Use, Iterator, Context);
    return Assigned && Assigned != Origin && !IsItself(Assigned, 0);
  };
  // Also through a pointer to it, like `(*piEntry).f_Remove()`, and as
  // either value of a conditional, `(bChoose ? iEntry : iOther).f_Remove()`,
  // or the last of a comma.
  const auto IteratorRef = declRefExpr(to(varDecl(equalsNode(Iterator))));
  const auto IteratorObject = anyOf(
      IteratorRef,
      unaryOperator(hasOperatorName("*"),
                    hasUnaryOperand(ignoringParenImpCasts(IteratorRef))));
  for (const auto &Nodes : matchEach<CallExpr>(
           callExpr(
               isMemberCallExpr(),
               onMemberObject(ignoringParenImpCasts(anyOf(
                   IteratorObject,
                   conditionalOperator(anyOf(
                       hasTrueExpression(ignoringParenImpCasts(IteratorObject)),
                       hasFalseExpression(
                           ignoringParenImpCasts(IteratorObject)))),
                   binaryOperator(
                       hasOperatorName(","),
                       hasRHS(ignoringParenImpCasts(IteratorObject)))))))
               .bind("call"),
           *Enclosing->getBody(), Context)) {
    const CMemberCall Call = memberCallOf(Nodes.getNodeAs<CallExpr>("call"));
    const CXXMethodDecl *Method = Call->getMethodDecl();
    if (!runsWhereItIs(Call, Context) || IsElsewhere(Call))
      continue;
    if (Method && Method->getIdentifier() &&
        matchesNamePattern(identifierTextOf(Method), RemovingMethodList))
      checkChange(Call, Object, nullptr, Field, Phases, Context);
    // Another iterator made from it, `iEntry.f_GetIterator()`, is of the
    // same collection.
    else if (const CXXRecordDecl *Result =
                 Method && !Method->getReturnType()->isReferenceType()
                     ? Method->getReturnType()->getAsCXXRecordDecl()
                     : nullptr;
             Result && Iterator->getType()
                               .getNonReferenceType()
                               ->getAsCXXRecordDecl() &&
             Result->getCanonicalDecl() ==
                 Iterator->getType()
                     .getNonReferenceType()
                     ->getAsCXXRecordDecl()
                     ->getCanonicalDecl())
      checkIterator(Call, Field, Phases, Context, Object, Depth + 1);
  }
  // A copy of the iterator, like `auto iCopy = iEntry`, can remove too.
  for (const DeclRefExpr *Ref : referencesTo(Enclosing, Iterator)) {
    if (!runsWhereItIs(Ref, Context) || IsElsewhere(Ref))
      continue;
    const Expr *Child = nullptr;
    DynTypedNode Parent = parentOf(Ref, Context, Child);
    if (const auto *Cast = Parent.get<ImplicitCastExpr>())
      Parent = parentOf(Cast, Context, Child);
    if (isReturned(Ref, Context))
      checkChange(Ref, Object, nullptr, Field, Phases, Context);
    // A member function called through a pointer to it, `(iEntry.*fRemove)()`,
    // can be one that removes.
    else if (const auto *Binary = Parent.get<BinaryOperator>();
             Binary && Binary->isPtrMemOp())
      checkChange(Binary, Object, nullptr, Field, Phases, Context);
    else if (const auto *Construct = Parent.get<CXXConstructExpr>();
             Construct && Construct->getNumArgs() == 1 &&
             Construct->getConstructor()->isCopyOrMoveConstructor())
      checkIterator(Construct, Field, Phases, Context, Object, Depth + 1);
    // Kept in another object, `CHolder Holder(iEntry)`, which can remove the
    // entry it is at through it.
    else if (Parent.get<CXXConstructExpr>() || Parent.get<InitListExpr>() ||
             Parent.get<CXXParenListInitExpr>())
      checkChange(Ref, Object, nullptr, Field, Phases, Context);
    else if (const auto *Copy = Parent.get<VarDecl>(); Copy && Copy != Iterator)
      checkIteratorUses(Copy, Field, Phases, Context, Object, Depth + 1);
    // Assigned to another one, like `iCopy = iEntry`.
    else if (const auto *Assign = Parent.get<CXXOperatorCallExpr>();
             Assign && Assign->getOperator() == OO_Equal &&
             Assign->getNumArgs() == 2 && Assign->getArg(1) == Child) {
      const auto *Target =
          dyn_cast<DeclRefExpr>(Assign->getArg(0)->IgnoreParenImpCasts());
      const auto *Copy =
          Target ? dyn_cast<VarDecl>(Target->getDecl()) : nullptr;
      if (Copy && Copy != Iterator)
        checkIteratorUses(Copy, Field, Phases, Context, Object, Depth + 1,
                          Assign->getArg(1));
      else if (!Copy)
        checkChange(Assign, Object, nullptr, Field, Phases, Context);
    }
    // A pointer to it, `auto *piEntry = &iEntry`, removes through it.
    else if (const auto *Address = Parent.get<UnaryOperator>();
             Address && Address->getOpcode() == UO_AddrOf) {
      const Expr *AddressChild = nullptr;
      if (const auto *Alias =
              parentOf(Address, Context, AddressChild).get<VarDecl>())
        checkIteratorUses(Alias, Field, Phases, Context, Object, Depth + 1);
      else
        checkChange(Address, Object, nullptr, Field, Phases, Context);
    }
    else if (const auto *Call = Parent.get<CallExpr>();
             Call && (!isa<CXXOperatorCallExpr>(Call) ||
                      isGivenToFunctionObject(cast<CXXOperatorCallExpr>(Call),
                                              Child))) {
      // `std::addressof(iEntry)` gives a pointer to it, like `&iEntry`.
      const StringRef Name = calleeName(Call);
      if (isAddressOfCall(Call)) {
        const Expr *AddressChild = nullptr;
        if (const auto *Alias =
                parentOf(Call, Context, AddressChild).get<VarDecl>())
          checkIteratorUses(Alias, Field, Phases, Context, Object, Depth + 1);
        else
          checkChange(Call, Object, nullptr, Field, Phases, Context);
      } else if (isMove(Call))
        checkIterator(Call, Field, Phases, Context, Object, Depth + 1);
      // Exchanged, `std::exchange(iEntry, iOther)`, which returns it, or
      // gives it to what it replaces.
      else if (Call->getNumArgs() == 2 && (isExchangeFunction(Name))) {
        if (Call->getArg(0)->IgnoreParenImpCasts() ==
            Child->IgnoreParenImpCasts())
          checkIterator(Call, Field, Phases, Context, Object, Depth + 1);
        else if (const auto *TargetRef = dyn_cast<DeclRefExpr>(
                     Call->getArg(0)->IgnoreParenImpCasts());
                 TargetRef && isa<VarDecl>(TargetRef->getDecl()) &&
                 TargetRef->getDecl() != Iterator &&
                 cast<VarDecl>(TargetRef->getDecl())->hasLocalStorage())
          checkIteratorUses(cast<VarDecl>(TargetRef->getDecl()), Field,
                            Phases, Context, Object, Depth + 1);
        else
          checkChange(Call, Object, nullptr, Field, Phases, Context);
      }
      // Swapped with another, `std::swap(iEntry, iOther)`, which then is at
      // the entry.
      else if (const auto [Left, Right] = swappedArguments(Call); Left) {
        const Expr *Other =
            Left->IgnoreParenImpCasts() == Child->IgnoreParenImpCasts()
                ? Right
                : Left;
        const auto *OtherRef =
            dyn_cast<DeclRefExpr>(Other->IgnoreParenImpCasts());
        if (const auto *Swapped =
                OtherRef ? dyn_cast<VarDecl>(OtherRef->getDecl()) : nullptr;
            Swapped && Swapped != Iterator)
          checkIteratorUses(Swapped, Field, Phases, Context, Object,
                            Depth + 1);
        else
          checkChange(Call, Object, nullptr, Field, Phases, Context);
      } else if (!isStandardFunction(Call))
        checkChange(Call, Object, nullptr, Field, Phases, Context);
    }
    // Kept in an object, like `CHolder{iEntry}` or `CHolder(iEntry)`.
    else if (Parent.get<InitListExpr>() || Parent.get<CXXParenListInitExpr>())
      checkChange(Ref, Object, nullptr, Field, Phases, Context);
  }
}

/// Whether \p Site is in a lambda that can run after what makes it ends, like a
/// callback kept in a member, which can run after construction: of each lambda
/// around it, the innermost first, one that doesn't run only while the
/// function it is made in runs (closureRunsInCall), or a coroutine, which goes
/// on after it suspends; of one made in a member initializer of a constructor,
/// a default member initializer or the initializer of a variable that isn't a
/// local, one that isn't only called there (closureRunsInInitializer). Where
/// what a lambda is made in can't be told, it can run later.
static bool inDeferredLambda(const Stmt *Site, ASTContext &Context) {
  DynTypedNode Node = DynTypedNode::create(*Site);
  const Stmt *Child = Site;
  const LambdaExpr *Inner = nullptr;
  const CXXCtorInitializer *MemberInitializer = nullptr;
  for (int Depth = 0; Depth < 256; ++Depth) {
    const auto Parents = instantiatedParents(Node, Context);
    if (Parents.empty())
      return Inner != nullptr;
    Node = Parents[0];
    // From its body, also through its call operator, not what initializes
    // its captures, which runs where it is made.
    const LambdaExpr *Lambda = Node.get<LambdaExpr>();
    if (Lambda && Child != Lambda->getBody())
      Lambda = nullptr;
    const auto *Function = Node.get<FunctionDecl>();
    if (const auto *Operator = dyn_cast_or_null<CXXMethodDecl>(Function);
        Operator && Operator->getParent()->isLambda()) {
      Lambda = lambdaOfCallOperator(Operator, Context);
      // One made in an initializer, which the parents don't lead to.
      if (!Lambda)
        return (Inner && !closureRunsInCall(Operator, Inner, Context)) ||
               isa_and_nonnull<CoroutineBodyStmt>(Operator->getBody()) ||
               !closureRunsInInitializer(
                   Operator->getParent()->getLambdaContextDecl(),
                   Operator->getParent(), Context);
    }
    if (Lambda) {
      if (Inner &&
          !closureRunsInCall(Lambda->getCallOperator(), Inner, Context))
        return true;
      if (isa_and_nonnull<CoroutineBodyStmt>(
              Lambda->getCallOperator()->getBody()))
        return true;
      Inner = Lambda;
      Node = DynTypedNode::create(*Lambda);
      Child = Lambda;
      continue;
    }
    if (const auto *Initialized = Node.get<CXXCtorInitializer>())
      MemberInitializer = Initialized;
    if (Function && Child == Function->getBody())
      return Inner && !closureRunsInCall(Function, Inner, Context);
    if (Function)
      return Inner && !closureRunsInInitializer(MemberInitializer,
                                                Inner->getLambdaClass(),
                                                Context);
    if (Node.get<FieldDecl>() ||
        (Node.get<VarDecl>() && !Node.get<VarDecl>()->hasLocalStorage()))
      return Inner && !closureRunsInInitializer(Node.get<Decl>(),
                                                Inner->getLambdaClass(),
                                                Context);
    Child = Node.get<Stmt>();
  }
  return false;
}

/// Whether \p Class derives from \p Base, looking at each class once,
/// unlike `isDerivedFrom`, which goes through each path of bases repeated in
/// the hierarchy.
static bool derivesFrom(const CXXRecordDecl *Class, const CXXRecordDecl *Base) {
  if (!Class || !Class->hasDefinition())
    return false;
  const CXXRecordDecl *Target = Base->getCanonicalDecl();
  llvm::SmallPtrSet<const CXXRecordDecl *, 16> Visited;
  llvm::SmallVector<const CXXRecordDecl *, 16> Worklist{Class};
  while (!Worklist.empty()) {
    const CXXRecordDecl *Current = Worklist.pop_back_val();
    if (!Current || !Current->hasDefinition())
      continue;
    for (const CXXBaseSpecifier &Specifier : Current->bases()) {
      const CXXRecordDecl *Next = Specifier.getType()->getAsCXXRecordDecl();
      if (!Next)
        continue;
      if (Next->getCanonicalDecl() == Target)
        return true;
      if (Visited.insert(Next->getCanonicalDecl()).second)
        Worklist.push_back(Next);
    }
  }
  return false;
}

/// Whether \p Object is a part of `this` held by value, a member of it, of
/// such a member, or an element of an array of them, `m_State` or
/// `m_States[0].m_Inner`, which is made and destroyed with it.
static bool isHeldByThis(const Expr *Object) {
  bool Member = false;
  for (int Depth = 0; Object && Depth < 64; ++Depth) {
    const Expr *E = Object->IgnoreParenImpCasts();
    if (isa<CXXThisExpr>(E))
      return Member;
    if (const auto *Access = dyn_cast<MemberExpr>(E)) {
      const auto *Field = dyn_cast<FieldDecl>(Access->getMemberDecl());
      if (!Field || Field->getType()->isReferenceType())
        return false;
      if (Access->isArrow() &&
          !isa<CXXThisExpr>(Access->getBase()->IgnoreParenImpCasts()))
        return false;
      Member = true;
      Object = Access->getBase();
      continue;
    }
    if (const auto *Subscript = dyn_cast<ArraySubscriptExpr>(E);
        Subscript &&
        Subscript->getBase()->IgnoreParenImpCasts()->getType()->isArrayType()) {
      Object = Subscript->getBase()->IgnoreParenImpCasts();
      continue;
    }
    return false;
  }
  return false;
}

void ActorPhaseCheck::checkChange(const Expr *Site, const Expr *Object,
                                  const Expr *Key, const FieldDecl *Field,
                                  unsigned Phases, ASTContext &Context) {
  // Of a local object of its own, a copy like `auto Copy = mp_State`, whose
  // collections are its own, also captured by a lambda, `[&Copy] {
  // Copy.m_Items.f_Clear(); }`, or copied into one, `[Copy]`.
  for (const Expr *Root = Object; Root;) {
    Root = Root->IgnoreParenImpCasts();
    if (const auto *Member = dyn_cast<MemberExpr>(Root);
        Member && !Member->isArrow()) {
      Root = Member->getBase();
      continue;
    }
    if (const auto *Ref = dyn_cast<DeclRefExpr>(Root))
      if (const auto *Local = dyn_cast<VarDecl>(Ref->getDecl());
          Local && Local->hasLocalStorage() &&
          !Local->getType()->isReferenceType() &&
          !Local->getType()->isPointerType())
        return;
    break;
  }
  const FunctionDecl *Enclosing = enclosingPhaseFunction(Site, Context);
  // What a callback that can run later does, `TCFunction<void ()> fClear =
  // [this] { ... }`, isn't done while the object is made or destroyed.
  const bool Deferred = inDeferredLambda(Site, Context);
  // Outside of a function, in the initializer of a member or a variable, which
  // runs where the object or variable is made, outside of any phase, unless
  // it is a member of the actor's own class, made by its constructor.
  const NamedDecl *Where = diagnosticDecl(Enclosing);
  if (!Enclosing) {
    DynTypedNode Node = DynTypedNode::create(*Site);
    for (int Depth = 0; Depth < 256 && !Where; ++Depth) {
      const auto Parents = instantiatedParents(Node, Context);
      if (Parents.empty())
        return;
      Node = Parents[0];
      if (const auto *Member = Node.get<FieldDecl>()) {
        const auto *FieldClass = dyn_cast<CXXRecordDecl>(Field->getParent());
        if (!FieldClass)
          return;
        const auto *Class = dyn_cast<CXXRecordDecl>(Member->getParent());
        if (Class && isOwnActorObject(Object, &Context) && !Deferred &&
            (Class->getCanonicalDecl() == FieldClass->getCanonicalDecl() ||
             derivesFrom(Class, FieldClass) || isHeldByThis(Object)))
          return;
        Where = Member;
      } else if (const auto *Variable = Node.get<VarDecl>()) {
        Where = Variable;
      } else if (const auto *D = Node.get<Decl>()) {
        // Past a lambda, `m_fClear = [this] { ... }`, to what it is in.
        const auto *Record = dyn_cast<CXXRecordDecl>(D);
        if (const auto *Method = dyn_cast<CXXMethodDecl>(D))
          Record = Method->getParent();
        if (!Record || !Record->isLambda())
          return;
      }
    }
    if (!Where)
      return;
  }
  // Before any call of the actor can look the entries up, and after none can,
  // on the object being constructed or destroyed, also of a base of its
  // class, or of what it holds by value, `m_State.m_Items`, which are parts of
  // it.
  // None outside a function, a default member initializer.
  if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Enclosing);
      Method &&
      (isa<CXXConstructorDecl>(Method) || isa<CXXDestructorDecl>(Method)) &&
      isOwnActorObject(Object, &Context) && !Deferred) {
    const CXXRecordDecl *Class = Method->getParent();
    const auto *FieldClass = dyn_cast<CXXRecordDecl>(Field->getParent());
    if (!FieldClass ||
        Class->getCanonicalDecl() == FieldClass->getCanonicalDecl() ||
        derivesFrom(Class, FieldClass) || isHeldByThis(Object))
      return;
  }
  const unsigned EntryPhases = Phases & ~ActorPhase_Owner;
  const unsigned Current = contextPhases(Enclosing);
  if (Current && !(Current & ~EntryPhases) &&
      isOwnActorObject(Object, &Context))
    return;
  // The call that added the entry with a fresh key removes it by that key.
  if ((Phases & ActorPhase_Owner) &&
      isOwnEntryKey(Key, Field, Enclosing, FreshKeyFunctionList, Context,
                    Object))
    return;
  if (!Phases) {
    diag(Site->getBeginLoc(),
         "%0 is declared to never lose entries, but is changed here in %1; "
         "remove its entries only in its constructor or destructor")
        << Field << Where;
    return;
  }
  if (!EntryPhases) {
    diag(Site->getBeginLoc(),
         "%0 is declared to lose entries only by the calls that added them, "
         "but is changed here in %1; remove only the entry this call added, "
         "by its fresh key")
        << Field << Where;
    return;
  }
  diag(Site->getBeginLoc(),
       "%0 is declared to lose entries only in %1, but is changed here in %2; "
       "change it in a function of %select{that phase|those phases}3 "
       "(DMibActorPhase)%select{|, or remove only the entry this call added, "
       "by its fresh key}4")
      << Field << phaseNames(Phases) << Where
      << (llvm::popcount(EntryPhases) > 1)
      << ((Phases & ActorPhase_Owner) != 0);
}

} // namespace clang::tidy::malterlib
