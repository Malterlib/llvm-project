//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "ActorPhaseCheck.h"
#include "AnnotationVerifier.h"
#include "CheckedAccess.h"
#include "../utils/ASTUtils.h"
#include "ActorAnnotations.h"
#include "CoroutineUtils.h"
#include "FlowEntry.h"
#include "UseClassifier.h"
#include "ValueFlow.h"
#include <set>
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
      EngineOption(Options.get("Engine", "")),
      NewEngineRules(Options.get("NewEngineRules",
                                 flow::DefaultNewEngineRules)),
      Engines(EngineOption, NewEngineRules,
              {flow::EAnnotation::StaticStorage,
               flow::EAnnotation::ActorEntriesOf,
               flow::EAnnotation::ReturnsPart, flow::EAnnotation::NotGivenBack,
               flow::EAnnotation::SetInConstructor,
               flow::EAnnotation::ConstMember}),
      DebugExclusions(Options.get("DebugExclusions", "")),
      DebugNoNamedOwnObject(Options.get("DebugNoNamedOwnObject", "")),
      RemovingMethods(listOption("RemovingMethods",
                                 CVocabulary::builtIn("RemovingMethods"))),
      IteratorMethods(listOption("IteratorMethods", BuiltInIteratorMethods)),
      FreshKeyFunctions(listOption("FreshKeyFunctions", "")),
      NodeStableContainers(
          listOption("NodeStableContainers", BuiltInNodeStableContainers)) {
  CastAwayConst = castAwayConstOptions(*this);
  if (DebugNoNamedOwnObject == "list")
    setNamedOwnObject(true, true);
  else if (!DebugNoNamedOwnObject.empty() && DebugNoNamedOwnObject != "false")
    setNamedOwnObject(false);
  // The transitional options `Engine`, `NewEngineRules` and `DebugExclusions`
  // are not documented, on purpose: they go with the old engine. A value
  // that names nothing is reported.
  engineOptionsDiag(Engines.BadEngine, Engines.NoOldEngine,
                    Engines.UnknownRules);
  splitOptionList(NodeStableContainers, NodeStableContainerList);
  splitOptionList(RemovingMethods, RemovingMethodList);
  splitOptionList(IteratorMethods, IteratorMethodList);
  splitOptionList(BuiltInElementAccessMethods, ElementAccessMethodList);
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
  Options.store(Opts, "Engine", EngineOption);
  Options.store(Opts, "NewEngineRules", NewEngineRules);
  Options.store(Opts, "DebugExclusions", DebugExclusions);
  Options.store(Opts, "DebugNoNamedOwnObject", DebugNoNamedOwnObject);
  Options.store(Opts, "RemovingMethods", RemovingMethods);
  Options.store(Opts, "IteratorMethods", IteratorMethods);
  Options.store(Opts, "FreshKeyFunctions", FreshKeyFunctions);
  Options.store(Opts, "NodeStableContainers", NodeStableContainers);
}

/// Whether \p D is what clang made of a template's declaration in an
/// instantiation, not one written: of a function, a parameter, a member, a
/// variable, also inside an instantiated function or class.
static bool instantiatedDeclaration(const Decl *D) {
  for (const Decl *At = D; At;) {
    if (const auto *Function = dyn_cast<FunctionDecl>(At);
        Function && Function->getTemplateInstantiationPattern())
      return true;
    if (const auto *Variable = dyn_cast<VarDecl>(At);
        Variable && Variable->getTemplateInstantiationPattern())
      return true;
    if (const auto *Record = dyn_cast<CXXRecordDecl>(At)) {
      if (Record->getTemplateInstantiationPattern())
        return true;
      if (const auto *Specialization =
              dyn_cast<ClassTemplateSpecializationDecl>(Record);
          Specialization && !Specialization->isExplicitSpecialization())
        return true;
    }
    const DeclContext *Context = At->getDeclContext();
    At = Context ? dyn_cast<Decl>(Context) : nullptr;
  }
  return false;
}

/// Whether the annotation \p Kind of this work on \p D is on a declaration
/// kind it isn't for, by the one table (round 351, PROOF-AUDIT), of the
/// kinds no other rule reports: DMibSetInConstructor is for members only,
/// DMibReturnsPart for parameters and functions, DMibNotGivenBack for
/// parameters only, DMibKeepsGivenFunction for
/// functions, parameters and classes, the thread annotations for functions
/// only, the intrusive ones for classes only.
static bool misplacedKind(const Decl *D, StringRef Kind) {
  const bool Parameter = isa<ParmVarDecl>(D);
  const bool Variable = isa<VarDecl>(D) && !Parameter;
  const bool Field = isa<FieldDecl>(D);
  const bool Function = isa<FunctionDecl>(D);
  if (Kind == AnnotationSetInConstructor)
    return Parameter || Variable || Function;
  if (Kind == AnnotationReturnsPart || Kind == AnnotationKeepsGivenFunction)
    return Variable || Field;
  if (Kind == AnnotationNotGivenBack)
    return Variable || Field || Function;
  if (Kind == AnnotationReturnsThreadLocal ||
      Kind == AnnotationReturnsGivenThreadLocal)
    return Parameter || Variable || Field;
  if (Kind == AnnotationIntrusiveLink || Kind == AnnotationIntrusiveCollection)
    return Parameter || Variable || Field || Function;
  if (Kind == AnnotationRemovesNoEntries)
    return Parameter || Variable || Field;
  // A collection of the actor, a non-static data member: not a static
  // member, a variable or a local, which aren't the actor's.
  if (Kind == AnnotationActorEntries)
    return Parameter || Variable || Function;
  // A parameter or a data member (a static one is its own misuse,
  // ownActorMisuse).
  if (Kind == AnnotationOwnActor)
    return Function ||
           (Variable && !cast<VarDecl>(D)->isStaticDataMember());
  return false;
}

namespace {
/// Where DMibRemovesNoEntries on a function is a misuse, credited nowhere,
/// the closed list (removesNoEntriesMisuse).
enum class ERemovesNoEntriesMisuse {
  None,
  /// A free or static function, called on no object.
  NoObject,
  /// A const member function, which changes no object anyway.
  Const,
  /// A virtual function that isn't final: a call runs an override whose body
  /// isn't the one verified.
  Virtual,
  /// A name of RemovingMethods, which makes every call a removal.
  Removing
};
} // namespace

/// Of DMibRemovesNoEntries written on \p Function: the misuse it is (the
/// closed list, ERemovesNoEntriesMisuse), or None.
static ERemovesNoEntriesMisuse
removesNoEntriesMisuse(const FunctionDecl *Function,
                       llvm::ArrayRef<StringRef> Removing) {
  const auto *Method = dyn_cast<CXXMethodDecl>(Function);
  if (!Method || Method->isStatic() || !Method->isImplicitObjectMemberFunction())
    return ERemovesNoEntriesMisuse::NoObject;
  if (Method->isConst())
    return ERemovesNoEntriesMisuse::Const;
  if (Method->isVirtual() && !Method->hasAttr<FinalAttr>() &&
      !Method->getParent()->hasAttr<FinalAttr>())
    return ERemovesNoEntriesMisuse::Virtual;
  if (Method->getIdentifier() &&
      matchesNamePattern(identifierTextOf(Method), Removing))
    return ERemovesNoEntriesMisuse::Removing;
  return ERemovesNoEntriesMisuse::None;
}

/// Whether a call of \p Method is declared harmless: DMibRemovesNoEntries as
/// the declaration rules count it (statedAnnotation: on its first
/// declaration; not of a defaulted or deleted one) and not a misuse there
/// (removesNoEntriesMisuse). Its body is verified where it is seen
/// (verifyRemovesNoEntries).
static bool declaredRemovesNoEntries(const FunctionDecl *Method,
                                     llvm::ArrayRef<StringRef> Removing) {
  return Method &&
         statedAnnotation(Method, std::nullopt, AnnotationRemovesNoEntries) &&
         removesNoEntriesMisuse(Method, Removing) ==
             ERemovesNoEntriesMisuse::None;
}

/// Whether \p Ref, naming \p Function, is only where a call of it is made
/// that the argument binder sees (round 355): the callee of a direct call,
/// also with operator syntax, or the member function of a call form the
/// binder models, an actor call `Actor(&C::f, ...)`, `Actor.f_Call(&C::f,
/// ...)` or `Actor.f_Bind<&C::f>(...)` (actorCallTarget). The check
/// malterlib-cast-away-const asks the same in CCastAwayConstAnalysis::
/// namedOnlyForCall, which also takes `(*f)(...)` and `(&f)(...)` as calls;
/// this one, which the frozen old engine shares, doesn't.
static bool formedOnlyForCall(const DeclRefExpr *Ref,
                              const FunctionDecl *Function,
                              ASTContext &Context) {
  DynTypedNode Node = DynTypedNode::create(*Ref);
  for (int Depth = 0; Depth < 8; ++Depth) {
    const DynTypedNodeList Parents = Context.getParents(Node);
    if (Parents.empty())
      return false;
    for (const DynTypedNode &Parent : Parents)
      if (const auto *Call = Parent.get<CallExpr>()) {
        if (Call->getCallee()->IgnoreParenImpCasts() == Ref)
          return true;
        unsigned iFirst = 0;
        if (const FunctionDecl *Target = actorCallTarget(Call, iFirst);
            Target &&
            Target->getCanonicalDecl() == Function->getCanonicalDecl())
          return true;
        return false;
      }
    Node = Parents[0];
    // Past what keeps naming it: decay, parentheses, `&`, the template
    // argument of f_Bind.
    if (const auto *E = Node.get<Expr>()) {
      if (!isa<ImplicitCastExpr, ParenExpr, UnaryOperator, MemberExpr,
               SubstNonTypeTemplateParmExpr, MaterializeTemporaryExpr>(E))
        return false;
    } else if (!Node.get<TemplateArgumentLoc>() &&
               !Node.get<TemplateArgument>())
      return false;
  }
  return false;
}

void ActorPhaseCheck::registerMatchers(MatchFinder *Finder) {
  registerFunctionBoundary(Finder);
  // The translation unit itself: the new engine runs at its end whether or
  // not anything in it is verified (its naming rule and its refusal warning
  // don't depend on a function; CONTRACTS.md §2.5.0 after the tenth audit).
  Finder->addMatcher(translationUnitDecl().bind("unit"), this);
  // What refers to an annotated function, and to an annotated field. Whether
  // it is evaluated is told in `check`, after what it refers to is known to be
  // annotated, since most references aren't, and telling it walks the parents.
  Finder->addMatcher(declRefExpr(to(functionDecl())).bind("functionRef"), this);
  // A capture-less lambda converted to a function pointer (round 355).
  Finder->addMatcher(cxxMemberCallExpr(callee(cxxConversionDecl(
                                           ofClass(cxxRecordDecl(isLambda())))))
                         .bind("lambdaPointer"),
                     this);
  Finder->addMatcher(cxxMethodDecl(isOverride()).bind("overrideMethod"), this);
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
  Finder->addMatcher(varDecl(isExceptionVariable(), hasAttr(attr::Annotate))
                         .bind("annotatedParameter"),
                     this);
  Finder->addMatcher(varDecl(hasAttr(attr::Annotate), unless(parmVarDecl()),
                             unless(isExceptionVariable()))
                         .bind("annotatedVariable"),
                     this);
  Finder->addMatcher(functionDecl(hasAttr(attr::Annotate)).bind("annotatedFunction"),
                     this);
  // An annotation of this work on a structured binding: a misuse.
  Finder->addMatcher(
      bindingDecl(hasAttr(attr::Annotate)).bind("annotatedBinding"), this);
  // One on a declaration kind it isn't for, a type alias, an enumeration, a
  // class where it has no class form: a misuse (round 349).
  Finder->addMatcher(
      typedefNameDecl(hasAttr(attr::Annotate)).bind("annotatedKind"), this);
  Finder->addMatcher(enumDecl(hasAttr(attr::Annotate)).bind("annotatedKind"),
                     this);
  Finder->addMatcher(
      cxxRecordDecl(hasAttr(attr::Annotate), unless(isImplicit()))
          .bind("annotatedKind"),
      this);
  // DMibReturnsPart on a lambda or its parameter: a misuse.
  Finder->addMatcher(lambdaExpr().bind("annotatedLambda"), this);
  // The bodies the verification of the annotations reads (verifyAnnotations):
  // each function with a body, member with a default initializer and
  // variable outside a function with an initializer, once, as written.
  Finder->addMatcher(functionDecl(isDefinition()).bind("verifyRoot"), this);
  Finder->addMatcher(fieldDecl(hasInClassInitializer(expr())).bind("verifyRoot"),
                     this);
  Finder->addMatcher(
      varDecl(hasGlobalStorage(), hasInitializer(expr())).bind("verifyRoot"),
      this);
  Finder->addMatcher(parmVarDecl(hasDefaultArgument()).bind("verifyRoot"),
                     this);
  // An Objective-C method definition, a root like a function (round 341).
  Finder->addMatcher(objcMethodDecl(isDefinition()).bind("verifyRoot"), this);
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
          callee(functionDecl(hasIdentifierName(namesOf(vocabulary().SwapFunctions.names())))),
          unless(isInUnevaluatedContext()))
          .bind("swap"),
      this);
  // Also `std::ranges::swap(mp_State, Other)`, a call of the object that
  // customizes it.
  Finder->addMatcher(
      cxxOperatorCallExpr(hasOverloadedOperatorName("()"), argumentCountIs(3),
                          hasArgument(0, ignoringParenImpCasts(declRefExpr(
                                             to(varDecl(hasIdentifierName({"swap"})))))),
                          unless(isInUnevaluatedContext()))
          .bind("swap"),
      this);
  Finder->addMatcher(
      callExpr(argumentCountIs(2),
               callee(functionDecl(
                   hasIdentifierName(namesOf(vocabulary().ExchangeFunctions.names())))),
               unless(isInUnevaluatedContext()))
          .bind("exchange"),
      this);
  // Clearing a pointer that owns an object holding annotated collections,
  // like `mp_pState.f_Clear()` of a `TCUniquePointer<CState>`, destroys them,
  // and detaching it, `mp_pState.f_Detach()`, gives them to what can. So does
  // making a new one in its place, `mp_State.f_CreateNew()` of a
  // `TCOptional<CState>`, which destroys the one it holds first.
  Finder->addMatcher(
      callExpr(isMemberCallExpr(), callee(cxxMethodDecl(hasIdentifierName({
                            "f_Clear", "clear", "reset", "f_Reset", "f_Detach",
                            "release", "f_CreateNew", "emplace"}))),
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
  Finder->addMatcher(callExpr(callee(functionDecl(hasIdentifierName({
                                  "::std::construct_at", "::std::destroy_at",
                                  "memset", "memcpy", "memmove", "bzero",
                                  "__builtin_memset", "__builtin_memcpy",
                                  "__builtin_memmove", "fg_MemClear",
                                  "fg_MemCopy", "fg_MemMove"}))),
                              unless(isInUnevaluatedContext()))
                         .bind("placement"),
                     this);
  // A view of the representation of an object that holds a collection,
  // `reinterpret_cast<unsigned char *>(&mp_State)`, `(uintptr_t)this`.
  Finder->addMatcher(castExpr(anyOf(hasCastKind(CK_BitCast),
                                    hasCastKind(CK_PointerToIntegral)),
                              unless(isInUnevaluatedContext()))
                         .bind("representation"),
                     this);
  // An override restricted to phases, which callers of what it overrides
  // don't know about.
  Finder->addMatcher(cxxMethodDecl(isOverride()).bind("override"), this);
  // `DMibOwnActor` (checkOwnActor): what is given to a parameter declared so,
  // at a call, a construction (also one reached through `using Base::Base`)
  // or through `fg_Construct` and `fg_ConstructObject`, by the class they
  // construct; what is stored into a member declared so, by a constructor's
  // initializer, an aggregate's initialization or any use that changes it
  // (the `member` matcher above).
  const auto Declared = parmVarDecl(hasAttr(attr::Annotate));
  Finder->addMatcher(callExpr(callee(functionDecl(hasAnyParameter(Declared))),
                              unless(isInUnevaluatedContext()))
                         .bind("ownActorCall"),
                     this);
  Finder->addMatcher(
      cxxConstructExpr(hasDeclaration(cxxConstructorDecl(
                           anyOf(hasAnyParameter(Declared),
                                 isInheritingConstructor()))),
                       unless(isInUnevaluatedContext()))
          .bind("ownActorCall"),
      this);
  Finder->addMatcher(
      callExpr(callee(functionDecl(hasIdentifierName(
                   {"::NMib::fg_Construct", "::NMib::fg_ConstructObject"}))),
               unless(isInUnevaluatedContext()))
          .bind("ownActorConstruct"),
      this);
  Finder->addMatcher(
      cxxCtorInitializer(forField(fieldDecl(hasAttr(attr::Annotate))))
          .bind("ownActorInit"),
      this);
  Finder->addMatcher(
      initListExpr(unless(isInUnevaluatedContext())).bind("ownActorList"),
      this);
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
    else if (Node.get<BlockDecl>())
      // A return of a block, its own place (round 350).
      return QualType();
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


/// Whether \p Field is declared `DMibSetInConstructor`, which is verified as
/// const would be: not `mutable`, nor a reference, whose referent isn't part
/// of the object. A member that is const itself the compiler verifies.
/// Of a member the phase rule's walk of what removes from a collection follows
/// only to record its removals for the pointers declared
/// `DMibActorEntryCleared` of it (it isn't declared `DMibActorEntries`): no
/// phase is judged (checkChange).
static constexpr unsigned ActorPhase_ClearedOnly = 1u << 30;

/// The phases the walk of what removes from \p Declared judges: its
/// `DMibActorEntries(...)`; of a member a pointer of its class is declared
/// `DMibActorEntryCleared` of and that isn't declared so,
/// ActorPhase_ClearedOnly; none otherwise.
static std::optional<unsigned> walkedPhases(const Decl *Declared) {
  if (std::optional<unsigned> Phases =
          annotatedPhases(Declared, AnnotationActorEntries))
    return Phases;
  if (const auto *Field = dyn_cast_or_null<FieldDecl>(Declared);
      Field && !entryClearedPointers(Field).empty())
    return ActorPhase_ClearedOnly;
  return std::nullopt;
}

static bool isFixedField(const FieldDecl *Field) {
  return !Field->isMutable() && !Field->getType()->isReferenceType() &&
         setInConstructorOfDeclaration(Field);
}

/// Whether \p E can't be answered: absent, dependent on a template's
/// parameters, as in a pattern, or without a type; no check of what is
/// annotated, nor a prover it asks, looks at it.
static bool unanswerable(const Expr *E) {
  return !E || E->isInstantiationDependent() || E->getType().isNull();
}

/// Whether \p D is declared \p Kind on one of its own declarations, written
/// there, not inherited.
static bool writtenAnnotation(const Decl *D, StringRef Kind) {
  return llvm::any_of(D->specific_attrs<AnnotateAttr>(),
                      [&](const AnnotateAttr *Attribute) {
                        return Attribute->getAnnotation() == Kind &&
                               !Attribute->isInherited();
                      });
}

/// Whether what \p Function returns can be part of what it is given
/// (DMibReturnsPart): a pointer, a reference, a view or an iterator; of a
/// future, what it gives; never a declared owner by value, a new object
/// (round 331).
static bool resultCanBePart(const FunctionDecl *Function) {
  const QualType Result = Function->getReturnType();
  const ASTContext &Context = Function->getASTContext();
  if (Result->isDependentType() || Result->isUndeducedType() ||
      Result->isPointerType() || Result->isReferenceType())
    return true;
  if (isDeclaredOwnerType(Result, Context))
    return false;
  if (const auto *Future = dyn_cast_or_null<ClassTemplateSpecializationDecl>(
          Result->getAsCXXRecordDecl());
      Future && Future->getTemplateArgs().size() >= 1 &&
      Future->getTemplateArgs()[0].getKind() == TemplateArgument::Type) {
    const QualType Given = Future->getTemplateArgs()[0].getAsType();
    if (Given->isPointerType() || Given->isReferenceType() ||
        (!isDeclaredOwnerType(Given, Context) && canReferBack(Given, Context)))
      return true;
  }
  return !Result->isVoidType() && canReferBack(Result, Context);
}

/// Whether \p Function returns a declared owner by value, also as what its
/// future gives (resultCanBePart, round 331).
static bool ownerResult(const FunctionDecl *Function) {
  const QualType Result = Function->getReturnType();
  const ASTContext &Context = Function->getASTContext();
  if (isDeclaredOwnerType(Result, Context))
    return true;
  const auto *Future = dyn_cast_or_null<ClassTemplateSpecializationDecl>(
      Result->getAsCXXRecordDecl());
  return Future && Future->getTemplateArgs().size() >= 1 &&
         Future->getTemplateArgs()[0].getKind() == TemplateArgument::Type &&
         isDeclaredOwnerType(Future->getTemplateArgs()[0].getAsType(), Context);
}

/// `DMibOwnActor`: whether \p Given, what is given to a parameter or stored
/// into a member declared so, is the own object of the code it is in, or
/// what that object holds by value (isOwnActorObject), or null; a default
/// argument or member initializer by
/// what it is. What can't be answered (a template's pattern) is told in its
/// instantiations.
static bool givenOwnActor(const Expr *Given, ASTContext &Context) {
  if (const auto *Default = dyn_cast_or_null<CXXDefaultArgExpr>(Given))
    Given = Default->getExpr();
  else if (const auto *Init = dyn_cast_or_null<CXXDefaultInitExpr>(Given))
    Given = Init->getExpr();
  if (unanswerable(Given))
    return true;
  // One value in braces, `m_pThis{_pThis}`.
  if (const auto *List = dyn_cast<InitListExpr>(Given->IgnoreImplicit());
      List && List->getNumInits() == 1)
    Given = List->getInit(0);
  // The predicate the calls of a static or free function of a phase are
  // verified by (isOwnActorObject), which asks provenOwnObject.
  return isOwnActorObject(Given, &Context) ||
         nullPointerConstantOf(Given, Context,
                               Expr::NPC_ValueDependentIsNotNull);
}

/// Whether \p E is in the framework's own construction of what
/// `fg_Construct` or `fg_ConstructObject` constructs (NMib::fg_ConstructObject,
/// a member of NMib::TCConstruct): its arguments are what those calls were
/// given, verified there (checkOwnActor).
static bool inConstructMachinery(const Expr *E, ASTContext &Context) {
  DynTypedNode Node = DynTypedNode::create(*E);
  for (int Depth = 0; Depth < 256; ++Depth) {
    const auto Parents = instantiatedParents(Node, Context);
    if (Parents.empty())
      return false;
    Node = Parents[0];
    if (Node.get<LambdaExpr>())
      return false;
    if (const auto *Function = Node.get<FunctionDecl>()) {
      const auto *Method = dyn_cast<CXXMethodDecl>(Function);
      return Function->getQualifiedNameAsString() == "NMib::fg_ConstructObject" ||
             (Method && Method->getParent()->getQualifiedNameAsString() ==
                            "NMib::TCConstruct");
    }
  }
  return false;
}

void ActorPhaseCheck::checkOwnActorArguments(
    const FunctionDecl *Callee, llvm::ArrayRef<const Expr *> Arguments,
    unsigned Offset, ASTContext &Context) {
  // A constructor reached through `using Base::Base` by the base's.
  Callee = functionThatRuns(Callee);
  if (!Callee)
    return;
  for (const ParmVarDecl *Parameter : Callee->parameters()) {
    const unsigned k = Parameter->getFunctionScopeIndex() + Offset;
    if (k >= Arguments.size() || !declaredOwnActor(Parameter) ||
        givenOwnActor(Arguments[k], Context))
      continue;
    const auto *Default = dyn_cast<CXXDefaultArgExpr>(Arguments[k]);
    diag(Default ? Default->getUsedLocation() : Arguments[k]->getExprLoc(),
         "%0 is declared to be the actor its function works for (%1), but what "
         "is given to it here may not be the own object of the code that gives "
         "it; give it only `this`, what is proven to be it, or null")
        << Parameter << OwnActorMacro;
  }
}

void ActorPhaseCheck::checkOwnActorStored(const Expr *Stored,
                                          const FieldDecl *Field,
                                          ASTContext &Context) {
  if (!Stored || !Field || !declaredOwnActor(Field) ||
      givenOwnActor(Stored, Context))
    return;
  diag(Stored->getExprLoc(),
       "%0 is declared to point to the actor its object works for (%1), but "
       "what is stored into it here may not be the own object of the code "
       "that stores it; store only `this`, what is proven to be it, or null")
      << Field << OwnActorMacro;
}

bool ActorPhaseCheck::checkOwnActor(const MatchFinder::MatchResult &Result) {
  ASTContext &Context = *Result.Context;
  const auto &Nodes = Result.Nodes;
  // At a call or a construction: each argument of a parameter declared so.
  if (const auto *Call = Nodes.getNodeAs<CallExpr>("ownActorCall")) {
    const auto *Callee = Call->getDirectCallee();
    const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
    const unsigned Offset = isa<CXXOperatorCallExpr>(Call) && Method &&
                                    Method->isImplicitObjectMemberFunction()
                                ? 1
                                : 0;
    if (Callee && !inConstructMachinery(Call, Context))
      checkOwnActorArguments(
          Callee, llvm::ArrayRef(Call->getArgs(), Call->getNumArgs()), Offset,
          Context);
    return true;
  }
  if (const auto *Construct =
          Nodes.getNodeAs<CXXConstructExpr>("ownActorCall")) {
    if (!inConstructMachinery(Construct, Context))
      checkOwnActorArguments(
          Construct->getConstructor(),
          llvm::ArrayRef(Construct->getArgs(), Construct->getNumArgs()), 0,
          Context);
    return true;
  }
  // `fg_Construct(...)` of the class what it gives converts to, and
  // `fg_ConstructObject<T>(Allocator, ...)` of T: each constructor of the
  // class the arguments fit, by its parameters declared so.
  if (const auto *Call = Nodes.getNodeAs<CallExpr>("ownActorConstruct")) {
    const auto *Callee = Call->getDirectCallee();
    if (!Callee || inConstructMachinery(Call, Context))
      return true;
    const bool bObject = Callee->getName() == "fg_ConstructObject";
    const CXXRecordDecl *Class = nullptr;
    // `fg_Construct<T>(...)`: the class is the first argument of the
    // `TCConstruct<T, ...>` it gives (void without one).
    const auto *Made = dyn_cast_or_null<ClassTemplateSpecializationDecl>(
        Call->getType()->getAsCXXRecordDecl());
    if (!bObject && Made && Made->getTemplateArgs().size() >= 1 &&
        Made->getTemplateArgs()[0].getKind() == TemplateArgument::Type &&
        !Made->getTemplateArgs()[0].getAsType()->isVoidType())
      Class = Made->getTemplateArgs()[0].getAsType()->getAsCXXRecordDecl();
    else if (!bObject)
      Class = constructedByConstruct(Call, Context);
    else if (const TemplateArgumentList *Arguments =
                 Callee->getTemplateSpecializationArgs();
             Arguments && Arguments->size() >= 1 &&
             Arguments->get(0).getKind() == TemplateArgument::Type)
      Class = Arguments->get(0).getAsType()->getAsCXXRecordDecl();
    const unsigned Offset = bObject ? 1 : 0;
    const llvm::ArrayRef<const Expr *> Given(Call->getArgs(),
                                             Call->getNumArgs());
    if (Given.size() < Offset)
      return true;
    const unsigned nGiven = Given.size() - Offset;
    if (!Class || !Class->hasDefinition()) {
      // Which constructor runs can't be told: what points to an actor and
      // isn't proven to be the own one, reported if the translation unit
      // declares a constructor with a parameter declared so.
      for (const Expr *Each : Given.drop_front(Offset))
        if (!unanswerable(Each) &&
            Each->getType()->isPointerType() &&
            isActorClass(Each->getType()->getPointeeType()->getAsCXXRecordDecl()) &&
            !givenOwnActor(Each, Context))
          OwnActorUnknownConstructs.push_back(Each);
      return true;
    }
    for (const CXXConstructorDecl *Constructor :
         Class->getDefinition()->ctors())
      if (nGiven <= Constructor->getNumParams() &&
          nGiven >= Constructor->getMinRequiredArguments())
        checkOwnActorArguments(Constructor, Given.drop_front(Offset), 0,
                               Context);
    return true;
  }
  // A constructor's initializer of a member declared so (one made from its
  // default initializer is told at the member).
  if (const auto *Init = Nodes.getNodeAs<CXXCtorInitializer>("ownActorInit")) {
    if (Init->getInit() && !isa<CXXDefaultInitExpr>(Init->getInit()))
      checkOwnActorStored(Init->getInit(), Init->getMember(), Context);
    return true;
  }
  // An aggregate's initialization, by its semantic form: each member declared
  // so, after the bases.
  if (const auto *List = Nodes.getNodeAs<InitListExpr>("ownActorList")) {
    const InitListExpr *Semantic =
        List->isSemanticForm() ? List : List->getSemanticForm();
    const auto *Record =
        Semantic && !unanswerable(Semantic)
            ? Semantic->getType()->getAsCXXRecordDecl()
            : nullptr;
    if (!Record || !Record->hasDefinition() || Semantic != List)
      return true;
    if (Record->isUnion()) {
      if (const FieldDecl *Field = Semantic->getInitializedFieldInUnion();
          Field && Semantic->getNumInits() == 1)
        checkOwnActorStored(Semantic->getInit(0), Field, Context);
      return true;
    }
    unsigned Index = Record->getNumBases();
    for (const FieldDecl *Field : Record->fields()) {
      if (Field->isUnnamedBitField())
        continue;
      if (Index >= Semantic->getNumInits())
        break;
      const Expr *Init = Semantic->getInit(Index++);
      if (!isa<ImplicitValueInitExpr, CXXDefaultInitExpr>(Init))
        checkOwnActorStored(Init, Field, Context);
    }
    return true;
  }
  // Any use of a member declared so that changes it: an assignment is a
  // store, anything else can't be told. Of a pointer only: a reference can't
  // be bound again, so what a use changes through it is the actor it refers
  // to, and its one store is its initializer (told above).
  if (const auto *Member = Nodes.getNodeAs<MemberExpr>("member")) {
    const auto *Field = dyn_cast<FieldDecl>(Member->getMemberDecl());
    if (Field && declaredOwnActor(Field) &&
        !Field->getType()->isReferenceType() && !unanswerable(Member)) {
      CUseClassifier Classifier(Context);
      CUseClassifier::CUse Use{Context};
      if (const Stmt *Change = Classifier.changeOf(Member, false, Use)) {
        const auto *Assign = dyn_cast<BinaryOperator>(Change);
        if (Assign && Assign->getOpcode() == BO_Assign &&
            Assign->getLHS()->IgnoreParenImpCasts() == Member)
          checkOwnActorStored(Assign->getRHS(), Field, Context);
        else if (const auto *Call = dyn_cast<CXXOperatorCallExpr>(Change);
                 Call && Call->getOperator() == OO_Equal &&
                 Call->getNumArgs() == 2 &&
                 Call->getArg(0)->IgnoreParenImpCasts() == Member)
          checkOwnActorStored(Call->getArg(1), Field, Context);
        else
          diag(Member->getExprLoc(),
               "%0 is declared to point to the actor its object works for "
               "(%1), but is changed here where what it is set to can't be "
               "told")
              << Field << OwnActorMacro;
      }
    }
    return false;
  }
  // A pointer formed to a function with a parameter declared so: a call
  // through it isn't verified.
  if (const auto *Ref = Nodes.getNodeAs<DeclRefExpr>("functionRef")) {
    const auto *Function = cast<FunctionDecl>(Ref->getDecl());
    const ParmVarDecl *Declared = nullptr;
    for (const ParmVarDecl *Parameter : Function->parameters())
      if (!Declared && declaredOwnActor(Parameter))
        Declared = Parameter;
    if (!Declared || Ref->isInstantiationDependent())
      return false;
    const DynTypedNode Self = DynTypedNode::create(*Ref);
    DynTypedNode Node = Self;
    bool bCalled = false;
    for (int Depth = 0; Depth < 8; ++Depth) {
      const auto Parents = instantiatedParents(Node, Context);
      if (Parents.empty())
        break;
      if (const auto *Call = Parents[0].get<CallExpr>()) {
        bCalled = Call->getCallee()->IgnoreParenImpCasts() == Ref;
        break;
      }
      if (!Parents[0].get<ImplicitCastExpr>() && !Parents[0].get<ParenExpr>())
        break;
      Node = Parents[0];
    }
    if (!bCalled)
      diag(Ref->getBeginLoc(),
           "a pointer to %0 is formed, whose parameter %1 is declared to be "
           "the actor its function works for (%2): a call through it isn't "
           "verified; call it by its name")
          << Function << Declared << OwnActorMacro;
    return false;
  }
  // Its misuses, at each declaration it is written on (not of an
  // instantiation): the closed list (ownActorMisuse).
  for (const char *Id : {"annotatedField", "annotatedParameter",
                         "annotatedVariable"})
    if (const auto *Declared = Nodes.getNodeAs<DeclaratorDecl>(Id);
        Declared && !instantiatedDeclaration(Declared) &&
        writtenAnnotation(Declared, AnnotationOwnActor)) {
      const std::optional<EOwnActorMisuse> Misuse = ownActorMisuse(Declared);
      if (!Misuse)
        continue;
      const auto *Parameter = dyn_cast<ParmVarDecl>(Declared);
      if (*Misuse == EOwnActorMisuse::None) {
        if (Parameter && isa<CXXConstructorDecl>(Parameter->getDeclContext()))
          bOwnActorConstructors = true;
        // A member's default initializer is a store where it is used.
        if (const auto *Field = dyn_cast<FieldDecl>(Declared);
            Field && Field->hasInClassInitializer())
          checkOwnActorStored(Field->getInClassInitializer(), Field, Context);
        continue;
      }
      static constexpr const char *Why[] = {
          "",
          "what isn't a pointer or a reference",
          "a static data member, which no object owns,",
          "only a later declaration of its function, which the calls that see "
          "the first don't verify,",
          "a parameter of a lambda, whose calls through what holds it aren't "
          "verified,",
          "a parameter of a function that overrides one whose parameter isn't "
          "declared alike, which the calls through that one don't verify,"};
      diag(Declared->getLocation(),
           "%0 is declared to be the actor its function or object works for "
           "(%1), which on %2 is a misuse: it credits nothing")
          << Declared << OwnActorMacro << Why[static_cast<unsigned>(*Misuse)];
    }
  return false;
}

void ActorPhaseCheck::check(const MatchFinder::MatchResult &Result) {
  // The translation unit, for the new engine at its end.
  if (Result.Nodes.getNodeAs<TranslationUnitDecl>("unit")) {
    Unit = Result.Context;
    return;
  }
  // Nothing in a translation unit with an error that stops it from compiling
  // (hasUncompilableErrors): no flow is built there, and what the errors leave
  // can't be relied on.
  if (hasUncompilableErrors(*Result.Context))
    return;
  if (Repeated.repeated(Result))
    return;
  ASTContext &Context = *Result.Context;
  if (checkOwnActor(Result))
    return;
  if (const auto *Lambda = Result.Nodes.getNodeAs<LambdaExpr>("annotatedLambda")) {
    if (annotatedLambda(Lambda, AnnotationReturnsPart))
      diag(Lambda->getBeginLoc(),
           "a lambda or one of its parameters is declared to return a part of "
           "what it is given (DMibReturnsPart), which on a lambda is a misuse: "
           "its body isn't verified as a function's, so nothing is credited; "
           "declare a named function so instead");
    if (annotatedLambda(Lambda, AnnotationNotGivenBack))
      diag(Lambda->getBeginLoc(),
           "a parameter of a lambda is declared not to be given back "
           "(DMibNotGivenBack), which on a lambda is a misuse: its body isn't "
           "verified as a function's, so nothing is credited; declare a named "
           "function so instead");
    return;
  }
  // The verification of the annotations, one body at a time: of a template
  // each instantiation, never its pattern (isVerifiedRoot).
  if (const auto *Root = Result.Nodes.getNodeAs<Decl>("verifyRoot")) {
    Unit = &Context;
    // Only the lists of the rules the old engine still decides (or, under
    // `both`, compares): every finding of a list is one of its rules'
    // (engineRuleOf), dropped when all of them are the new engine's.
    auto Old = [&](std::initializer_list<flow::EAnnotation> Rules) {
      return llvm::any_of(Rules, [&](flow::EAnnotation Rule) {
        return Engines.of(Rule) != flow::EEngine::New;
      });
    };
    CVerifyLists Lists;
    Lists.bA = Old({flow::EAnnotation::SetInConstructor,
                    flow::EAnnotation::ConstMember});
    Lists.bB = Old({flow::EAnnotation::StaticStorage,
                    flow::EAnnotation::ActorEntriesOf});
    Lists.bE = Old({flow::EAnnotation::ReturnsPart});
    verifyAnnotations(Root, Context, [&](const CVerifyFinding &Finding) {
      // `DMibStaticStorage` and `DMibActorEntriesOf` by the engine the
      // options name for the rule.
      if (const std::optional<flow::EAnnotation> Rule = engineRuleOf(Finding);
          Rule && Engines.of(*Rule) != flow::EEngine::Old) {
        OldStatic.push_back(
            {findingLocation(Finding.At, Context), Finding.Declared,
             Finding.Kind == EVerifyFinding::Unfollowed
                 ? EStaticKind::Unfollowed
             : Finding.Kind == EVerifyFinding::Fixed ||
                     Finding.Kind == EVerifyFinding::ConstCast
                 ? EStaticKind::Changed
             : Finding.Kind == EVerifyFinding::FixedHolder
                 ? EStaticKind::HolderChanged
                 : EStaticKind::Unproven,
             *Rule});
        OldStatic.back().Where = Finding.Where;
        OldStatic.back().WhereKind = Finding.WhereKind;
        if (Engines.of(*Rule) == flow::EEngine::New)
          return;
      }
      reportVerification(Finding, Context);
    }, Lists);
    return;
  }
  // An annotation of this work on a declaration kind it isn't for, by the one
  // table (misplacedKind, round 351), of the declarations kinds that no other
  // rule here reports for it: once, at the written declaration, a template's
  // pattern too.
  // DMibActorEntryCleared where it is a misuse (entryClearedMisuse), on any
  // kind of declaration.
  for (const char *Bound :
       {"annotatedField", "annotatedParameter", "annotatedVariable",
        "annotatedFunction", "annotatedKind", "annotatedBinding"})
    if (const auto *Declared = Result.Nodes.getNodeAs<Decl>(Bound);
        Declared && entryClearedName(Declared))
      checkEntryClearedDeclaration(Declared, Context);
  for (const char *Id : {"annotatedParameter", "annotatedVariable",
                         "annotatedField", "annotatedFunction"})
    if (const auto *Declared = Result.Nodes.getNodeAs<DeclaratorDecl>(Id);
        Declared && !instantiatedDeclaration(Declared))
      for (const auto *Attribute : Declared->specific_attrs<AnnotateAttr>())
        if (!Attribute->isInherited() &&
            misplacedKind(Declared, Attribute->getAnnotation())) {
          diag(Declared->getLocation(),
               "%0 is declared with an annotation ('%1') on a declaration "
               "kind it isn't for: it credits nothing; see the annotation's "
               "documentation for where it is written")
              << Declared << Attribute->getAnnotation();
          break;
        }
  // A phase annotation written twice on one declaration with different
  // phases: only the first is read.
  for (const char *Id : {"annotatedField", "annotatedFunction"})
    if (const auto *Declared = Result.Nodes.getNodeAs<DeclaratorDecl>(Id);
        Declared && !instantiatedDeclaration(Declared))
      for (const StringRef Kind :
           {AnnotationActorEntries, AnnotationActorPhase,
            AnnotationActorPhaseEntry, AnnotationActorPhaseFlag,
            AnnotationActorPhaseGuard}) {
        if (const auto Twice = twicePhaseMisuse(Declared, Kind)) {
          diag(Declared->getLocation(),
               "%0 is declared %1 twice with different phases (%2 and %3), "
               "which is a misuse: only the first is read; declare it once")
              << Declared << *phaseAnnotationMacro(Kind)
              << phaseNames(Twice->first) << phaseNames(Twice->second);
          break;
        }
      }
  // A name in a phase annotation that names no phase, which the phases it is
  // read as leave out: once, at the written declaration.
  for (const char *Id : {"annotatedParameter", "annotatedVariable",
                         "annotatedField", "annotatedFunction"})
    if (const auto *Declared = Result.Nodes.getNodeAs<DeclaratorDecl>(Id);
        Declared && !instantiatedDeclaration(Declared))
      for (const auto *Attribute : Declared->specific_attrs<AnnotateAttr>())
        if (const std::optional<StringRef> Macro =
                phaseAnnotationMacro(Attribute->getAnnotation());
            Macro && !Attribute->isInherited())
          for (const StringRef Name : unknownPhaseNames(Attribute))
            diag(Declared->getLocation(),
                 "%0 is declared %1 with '%2', which names no phase and is a "
                 "misuse: the name is ignored, so nothing it was meant to say "
                 "is verified or credited; name Destroy, StopApp or Owner")
                << Declared << *Macro << Name;
  // What a template's own declaration tells, a function with no body of its
  // own to verify (`= delete`, `= default`), reported on the pattern once,
  // whether or not it is instantiated (bodilessMisuse, round 351); every
  // other rule by what the template is instantiated as.
  if (const auto *Function =
          Result.Nodes.getNodeAs<FunctionDecl>("annotatedFunction");
      Function && Function->isTemplated())
    for (const auto &[Kind, Name] :
         {std::pair{AnnotationReturnsPart, "DMibReturnsPart"},
          std::pair{AnnotationStaticStorage, "DMibStaticStorage"},
          std::pair{AnnotationActorEntriesOf, "DMibActorEntriesOf"},
          std::pair{AnnotationRemovesNoEntries, RemovesNoEntriesMacro.data()}})
      if (bodilessMisuse(Function, Kind))
        diag(Function->getLocation(),
             "%0 is declared %1, but has no body of its own to verify, being "
             "defaulted or deleted, which is a misuse: it credits nothing")
            << Function << Name;
  // DMibNotGivenBack on a parameter of a template's pattern stated on a later
  // declaration alone (a member of a class template annotated only on its
  // definition outside the class: what is instantiated from it has the
  // parameters of the first declaration), reported on the pattern once,
  // whether or not it is instantiated.
  if (const auto *Parameter =
          Result.Nodes.getNodeAs<ParmVarDecl>("annotatedParameter");
      Parameter && writtenAnnotation(Parameter, AnnotationNotGivenBack))
    if (const auto *Function =
            dyn_cast<FunctionDecl>(Parameter->getDeclContext());
        Function && Function->isTemplated() && !isLambdaFunction(Function) &&
        parameterStatedOnlyLater(Function, AnnotationNotGivenBack) &&
        WrittenMisuses.insert({Function->getCanonicalDecl(), 22}).second)
      diag(Function->getLocation(),
           "%0 has a parameter declared not to be given back "
           "(DMibNotGivenBack) here, but not where %0 is first declared, so "
           "the calls that see only that declaration don't know it; declare "
           "it so there")
          << Function;
  // What a template is instantiated as, not the template, whose types and
  // calls its instantiations tell.
  // A member initializer has no parent of its own: by its initializer.
  for (const auto &[Id, Node] : Result.Nodes.getMap()) {
    if (isInTemplatePattern(Node, Context))
      return;
    if (const auto *Initializer = Node.get<CXXCtorInitializer>();
        Initializer &&
        (unanswerable(Initializer->getInit()) ||
         isInTemplatePattern(DynTypedNode::create(*Initializer->getInit()),
                             Context)))
      return;
    if (const auto *E = Node.get<Expr>(); E && unanswerable(E))
      return;
  }
  auto Unevaluated = [&](const Stmt *S) {
    return !runsWhereItIs(S, Context);
  };
  // An override takes what the functions it overrides are given, by a
  // virtual call verified against the one it names: its parameters are
  // declared `DMibActorEntriesOf` as theirs are (S5).
  if (const auto *Override =
          Result.Nodes.getNodeAs<CXXMethodDecl>("overrideMethod")) {
    // DMibReturnsPart alike, on itself and its parameters.
    for (const CXXMethodDecl *Overridden : Override->overridden_methods()) {
      bool Same = returnsPartOfObject(Override) ==
                      returnsPartOfObject(Overridden) &&
                  returnsPartMember(Override) == returnsPartMember(Overridden);
      for (unsigned iParameter = 0;
           Same && iParameter < Override->getNumParams() &&
           iParameter < Overridden->getNumParams();
           ++iParameter)
        Same = returnsPartOfParameter(Override, iParameter) ==
               returnsPartOfParameter(Overridden, iParameter);
      if (!Same)
        diag(Override->getLocation(),
             "%0 isn't declared to return a part of what it is given "
             "(DMibReturnsPart) as %1, which it overrides, is; declare them "
             "the same")
            << Override << Overridden;
    }
    // DMibNotGivenBack alike, on its parameters: a virtual call is judged by
    // the function it names.
    for (const CXXMethodDecl *Overridden : Override->overridden_methods())
      for (unsigned iParameter = 0;
           iParameter < Override->getNumParams() &&
           iParameter < Overridden->getNumParams();
           ++iParameter)
        if (notGivenBackParameter(Override, iParameter) !=
            notGivenBackParameter(Overridden, iParameter))
          diag(Override->getParamDecl(iParameter)->getLocation(),
               "%0 of %1 isn't declared not to be given back "
               "(DMibNotGivenBack) as the same parameter of %2, which it "
               "overrides, is; declare them the same")
              << Override->getParamDecl(iParameter) << Override << Overridden;
    // And declared DMibStaticStorage, of its result and its parameters, as
    // what it overrides is, which a virtual call is credited by.
    for (const CXXMethodDecl *Overridden : Override->overridden_methods()) {
      // Of its result, an entry of the same member as what it overrides
      // gives, which a virtual call is credited by.
      if (entriesOfName(Override).has_value() !=
              entriesOfName(Overridden).has_value() ||
          entriesOfDeclaration(Override) != entriesOfDeclaration(Overridden))
        diag(Override->getLocation(),
             "%0 isn't declared to give an entry (DMibActorEntriesOf) of the "
             "same member as %1, which it overrides, is; declare them the "
             "same")
            << Override << Overridden;
      if (staticStorageOfDeclaration(Overridden) !=
          staticStorageOfDeclaration(Override))
        diag(Override->getLocation(),
             "%0 isn't declared to give what has static storage duration "
             "(DMibStaticStorage) as %1, which it overrides, is; declare them "
             "the same")
            << Override << Overridden;
      for (unsigned iParameter = 0;
           iParameter < Override->getNumParams() &&
           iParameter < Overridden->getNumParams();
           ++iParameter)
        if (staticStorageOfDeclaration(Overridden->getParamDecl(iParameter)) !=
            staticStorageOfDeclaration(Override->getParamDecl(iParameter)))
          diag(Override->getParamDecl(iParameter)->getLocation(),
               "%0 of %1 isn't declared to point to what has static storage "
               "duration (DMibStaticStorage) as the same parameter of %2, "
               "which it overrides, is; declare them the same")
              << Override->getParamDecl(iParameter) << Override << Overridden;
    }
    for (const CXXMethodDecl *Overridden : Override->overridden_methods())
      for (unsigned iParameter = 0;
           iParameter < Override->getNumParams() &&
           iParameter < Overridden->getNumParams();
           ++iParameter) {
        const ParmVarDecl *Own = Override->getParamDecl(iParameter);
        // The same member resolved, not only the same name: a derived class's
        // own member of that name is another one.
        const ParmVarDecl *Theirs = Overridden->getParamDecl(iParameter);
        if (entriesOfName(Own).has_value() ==
                entriesOfName(Theirs).has_value() &&
            entriesOfDeclaration(Own) == entriesOfDeclaration(Theirs))
          continue;
        diag(Own->getLocation(),
             "%0 of %1 isn't declared to hold entries (DMibActorEntriesOf) as "
             "the same parameter of %2, which it overrides, is; declare them "
             "the same")
            << Own << Override << Overridden;
      }
    return;
  }
  // A capture-less lambda whose call operator has a parameter whose
  // arguments list B verifies, converted to a function pointer: calls
  // through it can't be verified, reported where it is converted (round
  // 355).
  if (const auto *Conversion =
          Result.Nodes.getNodeAs<CXXMemberCallExpr>("lambdaPointer")) {
    const CXXRecordDecl *Closure = Conversion->getRecordDecl();
    const CXXMethodDecl *Operator =
        Closure ? Closure->getLambdaCallOperator() : nullptr;
    const ParmVarDecl *Verified = nullptr;
    for (const ParmVarDecl *Parameter :
         Operator ? Operator->parameters() : llvm::ArrayRef<ParmVarDecl *>())
      if (verifiedParameterAnnotation(Parameter)) {
        Verified = Parameter;
        break;
      }
    if (Verified && !Unevaluated(Conversion)) {
      const SourceLocation Loc =
          reportLocation(Conversion->getBeginLoc(), Context.getSourceManager());
      // By the engine the options name for the rule.
      const flow::EAnnotation Rule = creditedEntriesOf(Verified)
                                         ? flow::EAnnotation::ActorEntriesOf
                                         : flow::EAnnotation::StaticStorage;
      if (Loc.isValid() && Engines.of(Rule) != flow::EEngine::Old) {
        OldStatic.push_back(
            {Loc, Closure ? Closure->getLambdaCallOperator() : nullptr,
             EStaticKind::PointerToLambda, Rule});
        if (Engines.of(Rule) == flow::EEngine::Both)
          reportStatic(OldStatic.back(), Context);
      } else if (Loc.isValid())
        diag(Loc, "a pointer to the lambda's call operator, which has a "
                  "parameter declared %0, can call it with what isn't "
                  "verified; call the lambda directly")
            << verifiedParameterAnnotationName(Verified);
    }
    return;
  }
  if (const auto *Ref = Result.Nodes.getNodeAs<DeclRefExpr>("functionRef")) {
    const auto *Function = cast<FunctionDecl>(Ref->getDecl());
    // A pointer to a function with a parameter whose arguments list B
    // verifies (verifiedParameterAnnotation, the one list, round 355): a
    // function, a member function, also through a forwarding helper, can be
    // called through it with what isn't verified (S5). Reported where it is
    // written, but as the callee of a direct call (also with operator syntax,
    // `*this << e`, round 350) and in a call form the argument binder models
    // (an actor call, `Actor(&C::f, ...)`, `Actor.f_Bind<&C::f>(...)`,
    // actorCallTarget), whose arguments are verified at the call.
    const ParmVarDecl *Verified = nullptr;
    for (const ParmVarDecl *Parameter : Function->parameters())
      if (verifiedParameterAnnotation(Parameter)) {
        Verified = Parameter;
        break;
      }
    if (Verified && !Unevaluated(Ref) &&
        !formedOnlyForCall(Ref, Function, Context)) {
      const SourceLocation Loc =
          reportLocation(Ref->getBeginLoc(), Context.getSourceManager());
      const flow::EAnnotation Rule = creditedEntriesOf(Verified)
                                         ? flow::EAnnotation::ActorEntriesOf
                                         : flow::EAnnotation::StaticStorage;
      if (Loc.isValid()) {
        if (Engines.of(Rule) != flow::EEngine::Old) {
          // By the engine the options name for the rule.
          OldStatic.push_back(
              {Loc, Function, EStaticKind::PointerToFunction, Rule});
          if (Engines.of(Rule) == flow::EEngine::Both)
            reportStatic(OldStatic.back(), Context);
        } else if (creditedEntriesOf(Verified))
          diag(Loc,
               "a pointer to %0, which has a parameter declared to hold "
               "entries of a member (DMibActorEntriesOf), can call it with "
               "what isn't verified to be one; call it directly")
              << Function;
        else
          diag(Loc, "a pointer to %0, which has a parameter declared to point "
                    "to what has static storage duration (DMibStaticStorage), "
                    "can call it with what isn't verified to be so; call it "
                    "directly")
              << Function;
      }
    }
    // Also of such an assignment, its phases, as of any function.
    if (std::optional<unsigned> Phases =
            annotatedPhases(Function, AnnotationActorPhase);
        Phases && !Unevaluated(Ref))
      checkPhaseUse(Ref, Function, *Phases & ~ActorPhase_Owner, Context);
    return;
  }
  // Where an annotation can't be: DMibActorEntriesOf on a variable, or on a
  // function that isn't a non-static member function (whose result it is
  // about); and DMibStaticStorage stated on a later declaration alone.
  auto OnlyLater = [&](const Decl *Declared, const Decl *First) {
    // Not a parameter of what the compiler declares, like the constructor
    // `using Base::Base` inherits, which is judged as the base's (round 326).
    if (const auto *Function =
            dyn_cast<FunctionDecl>(Declared->getDeclContext());
        Function && Function->isImplicit())
      return false;
    return First != Declared &&
           llvm::any_of(Declared->specific_attrs<AnnotateAttr>(),
                        [](const AnnotateAttr *Attribute) {
                          return Attribute->getAnnotation() ==
                                     AnnotationStaticStorage &&
                                 !Attribute->isInherited();
                        }) &&
           !staticStorageStated(First);
  };
  // A verified annotation of a function with no body of its own to verify,
  // defaulted or deleted, on it or a parameter: a misuse credited nowhere,
  // reported at the function (bodilessMisuse, round 334).
  auto ReportBodiless = [&](const FunctionDecl *Function) {
    for (const auto &[Kind, Name] :
         {std::pair{AnnotationReturnsPart, "DMibReturnsPart"},
          std::pair{AnnotationStaticStorage, "DMibStaticStorage"},
          std::pair{AnnotationActorEntriesOf, "DMibActorEntriesOf"},
          std::pair{AnnotationRemovesNoEntries, RemovesNoEntriesMacro.data()}})
      if (bodilessMisuse(Function, Kind))
        diag(Function->getLocation(),
             "%0 is declared %1, but has no body of its own to verify, being "
             "defaulted or deleted, which is a misuse: it credits nothing")
            << Function << Name;
  };
  // DMibStaticStorage where it is a misuse (staticStorageMisuse), credited
  // nowhere: reported where it is written, not where it is inherited or
  // instantiated.
  // Every declaration misuse rule is decided on the instantiation when the
  // written declaration is a template's, whose types can be dependent, and
  // reported once at the written declaration (round 338).
  auto Once = [&](const Decl *Written, unsigned Kind) {
    return WrittenMisuses.insert({Written->getCanonicalDecl(), Kind}).second;
  };
  auto ReportStaticMisuse = [&](const DeclaratorDecl *Declared,
                                const DeclaratorDecl *Written) {
    if (!staticStorageStated(Declared) || !staticStorageMisuse(Declared) ||
        llvm::none_of(Declared->specific_attrs<AnnotateAttr>(),
                      [](const AnnotateAttr *Attribute) {
                        return Attribute->getAnnotation() ==
                                   AnnotationStaticStorage &&
                               !Attribute->isInherited();
                      }) ||
        !Once(Written, 0))
      return;
    Declared = Written;
    if (staticStorageOnActorReference(Declared))
      diag(Declared->getLocation(),
           "%0 is declared to point to what has static storage duration "
           "(DMibStaticStorage), but it is a reference parameter of a member "
           "function of an actor, which an actor call binds to the copy it "
           "makes, so it credits nothing here; take a pointer instead")
          << Declared;
    else
      diag(Declared->getLocation(),
           "%0 is declared to point to what has static storage duration "
           "(DMibStaticStorage), but the annotation is only for a pointer or "
           "a reference to the static data, not a reference to a pointer, a "
           "view or another value, a catch parameter or a union member; it "
           "credits nothing here")
          << Declared;
  };
  // A declaration of pointer type declared DMibStaticStorage or
  // DMibActorEntriesOf is given a value, by the declaration alone (rounds
  // 331, 332): a local by an initializer; a non-static member by a default
  // member initializer. An indeterminate pointer isn't what the annotation
  // says.
  auto ReportNotGiven = [&](const DeclaratorDecl *Declared) {
    const QualType Type = Declared->getType();
    // Not where the annotation is a misuse, credited nowhere.
    if (Type.isNull() || !Type->isPointerType() ||
        (!staticStorageStated(Declared) && !entriesOfName(Declared) &&
         !creditedEntryCleared(Declared)) ||
        (staticStorageStated(Declared) && staticStorageMisuse(Declared)))
      return;
    const unsigned Which = staticStorageStated(Declared) ? 0 : 1;
    const llvm::StringRef Name =
        staticStorageStated(Declared) ? "DMibStaticStorage"
        : entriesOfName(Declared)
            ? "DMibActorEntriesOf"
            : flow::annotationName(flow::EAnnotation::ActorEntryCleared);
    if (const auto *Variable = dyn_cast<VarDecl>(Declared)) {
      if (Variable->hasLocalStorage() && !isa<ParmVarDecl>(Variable) &&
          !Variable->getInit() && !Variable->isInitCapture())
        diag(Variable->getLocation(),
             "%0 is declared to point to %select{what has static storage "
             "duration|an entry}1 (%2), "
             "but is given no value, so it holds an indeterminate pointer; "
             "give it a value where it is declared, null is enough")
            << Variable << Which << Name;
      return;
    }
    // Of a member the declaration alone tells (round 332): a default member
    // initializer, whatever its constructors do; of a class template on
    // each instantiation, where its type is told.
    const auto *Field = dyn_cast<FieldDecl>(Declared);
    if (!Field || Field->hasInClassInitializer() ||
        Field->getParent()->isUnion() || Field->getParent()->isLambda())
      return;
    diag(Field->getLocation(),
         "%0 is declared to point to %select{what has static storage "
         "duration|an entry}1 (%2), but "
         "has no default member initializer, so it can hold an indeterminate "
         "pointer; give it one, null is enough")
        << Field << Which << Name;
  };
  // An annotation of this work written on a structured binding is a misuse
  // reported at the binding and credited nowhere (round 340).
  if (const auto *Declared =
          Result.Nodes.getNodeAs<NamedDecl>("annotatedKind")) {
    // Of an instantiation the written declaration is reported.
    if (const auto *Record = dyn_cast<CXXRecordDecl>(Declared);
        Record &&
        (Record->getTemplateInstantiationPattern() ||
         isa<ClassTemplateSpecializationDecl>(Record)) &&
        !isa<ClassTemplatePartialSpecializationDecl>(Record) &&
        Record->getTemplateSpecializationKind() != TSK_ExplicitSpecialization)
      return;
    const bool Class = isa<CXXRecordDecl>(Declared);
    for (const auto *Attribute : Declared->specific_attrs<AnnotateAttr>()) {
      if (Attribute->isInherited())
        continue;
      const StringRef Name = Attribute->getAnnotation();
      // The annotations of this work, and the ones with a class form.
      const bool Ours = llvm::is_contained(
          {AnnotationSetInConstructor, AnnotationActorEntriesOf,
           AnnotationStaticStorage, AnnotationReturnsPart,
           AnnotationReturnsThreadLocal, AnnotationReturnsGivenThreadLocal,
           AnnotationKeepsGivenFunction, AnnotationIntrusiveLink,
           AnnotationIntrusiveCollection, AnnotationRemovesNoEntries},
          Name);
      const bool ClassForm = llvm::is_contained({AnnotationKeepsGivenFunction,
                                                 AnnotationIntrusiveLink,
                                                 AnnotationIntrusiveCollection},
                                                Name);
      if (!Ours || (Class && ClassForm))
        continue;
      diag(Declared->getLocation(),
           "%0 is declared with an annotation ('%1') on a declaration kind "
           "it isn't for (a type alias, an enumeration, or a class where it "
           "has no class form): it credits nothing; annotate the member, "
           "parameter, variable or function instead")
          << Declared << Name;
      break;
    }
    return;
  }
  if (const auto *Binding =
          Result.Nodes.getNodeAs<BindingDecl>("annotatedBinding")) {
    for (const auto *Attribute : Binding->specific_attrs<AnnotateAttr>())
      if (Attribute->getAnnotation().starts_with("malterlib-")) {
        diag(Binding->getLocation(),
             "%0 is a structured binding declared with an annotation "
             "('%1'), which on a binding is a misuse: a binding names a part "
             "of what it decomposes and isn't verified as a declaration, so "
             "it credits nothing; annotate the member it names instead")
            << Binding << Attribute->getAnnotation();
        break;
      }
    return;
  }
  if (const auto *Variable =
          Result.Nodes.getNodeAs<VarDecl>("annotatedVariable")) {
    const VarDecl *Written = Variable->getTemplateInstantiationPattern();
    if (!Written || Written->isTemplated())
      ReportStaticMisuse(Variable, Written ? Written : Variable);
    ReportNotGiven(Variable);
    if (entriesOfName(Variable))
      diag(Variable->getLocation(),
           "%0 is declared to hold entries (DMibActorEntriesOf), but only a "
           "member, a parameter of a member function or the result of a "
           "member function can be")
          << Variable;
    if (OnlyLater(Variable, Variable->getFirstDecl()))
      diag(Variable->getLocation(),
           "%0 is declared to point to what has static storage duration "
           "(DMibStaticStorage) here, but not where it is first declared; "
           "declare it so there")
          << Variable;
    return;
  }
  if (const auto *Function =
          Result.Nodes.getNodeAs<FunctionDecl>("annotatedFunction")) {
    const auto *Method = dyn_cast<CXXMethodDecl>(Function);
    // The written declaration, and whether this is an instantiation of it,
    // on which the rules its types decide are decided (round 338).
    const FunctionDecl *Written =
        Function->getTemplateInstantiationPattern()
            ? Function->getTemplateInstantiationPattern()
            : Function;
    ReportStaticMisuse(Function, Written);
    ReportBodiless(Function);
    // A result annotation on a coroutine by its result type
    // (coroutineResult) is a misuse, credited nowhere: what its future gives
    // crosses a suspension before the caller sees it. DMibStaticStorage is
    // the one that applies (round 326).
    // Of a template whose result type is dependent, decided on the
    // instantiation (round 327).
    // The one routine, decided on the instantiation, reported where it is
    // written (coroutineMisuseAt, round 328).
    const FunctionDecl *Misused = coroutineMisuseAt(Function);
    const bool Coroutine = Misused != nullptr;
    if (Misused && !isLambdaFunction(Function))
      for (const auto &[Kind, Which] : {std::pair{AnnotationReturnsPart, 0},
                                        std::pair{AnnotationActorEntriesOf, 1}})
        if (writtenAnnotation(Misused, Kind))
          diag(Misused->getLocation(),
               "%0 is a coroutine declared %select{to return a part of what "
               "it is given (DMibReturnsPart)|to give an entry "
               "(DMibActorEntriesOf)}1, which on a coroutine is a misuse: "
               "what its future gives crosses a suspension before the caller "
               "sees it, so nothing is credited")
              << Misused << Which;
    // Stated on a later declaration alone, on the function or a parameter:
    // what sees only the first doesn't know it.
    if (statedOnlyLater(Function, AnnotationReturnsPart) ||
        parameterStatedOnlyLater(Function, AnnotationReturnsPart))
      diag(Function->getLocation(),
           "%0 or one of its parameters is declared to return a part of what "
           "it is given (DMibReturnsPart) here, but not where %0 is first "
           "declared, so the calls that see only that declaration don't know "
           "it; declare it so there")
          << Function;
    // DMibReturnsPart on a function names the object it is called on: only
    // of a non-static member function, whose result can refer to it. ONE
    // set of rules for a plain declaration and an instantiation, decided on
    // what clang made (the instantiation's types), reported once at the
    // written declaration (round 361).
    if (!isLambdaFunction(Function) && !Coroutine &&
        writtenAnnotation(Written, AnnotationReturnsPart)) {
      if (!Method || Method->isStatic()) {
        if (Once(Written, 7))
          diag(Written->getLocation(),
               "%0 is declared to return a part of the object it is called "
               "on (DMibReturnsPart), but it is called on no object; declare "
               "the parameter whose part it returns so instead")
              << Written;
      } else if (!resultCanBePart(Function)) {
        if (Once(Written, 1))
          diag(Written->getLocation(),
               "%0 is declared to return a part of what it is given "
               "(DMibReturnsPart), but it returns %1, %select{which can't "
               "refer to anything|an owner by value, a new object and not a "
               "part}2")
              << Written << Function->getReturnType() << ownerResult(Function);
      } else if (returnsPartOfObjectSlotMisuse(Function)) {
        if (Once(Written, 2))
          diag(Written->getLocation(),
               "%0 is declared to return a part of %select{the object it is "
               "called on|its member '%2'}1 (DMibReturnsPart), which is a "
               "pointer, iterator, view or handle, but it returns %3, what is "
               "reached by loading from it, never a part of it, so it credits "
               "nothing")
              << Written
              << (returnsPartName(Function) &&
                  !returnsPartName(Function)->empty())
              << returnsPartName(Function).value_or("")
              << Function->getReturnType();
      } else if (const std::optional<StringRef> Name =
                     returnsPartName(Function);
                 Name && !Name->empty() && !returnsPartMember(Function)) {
        if (returnsPartNamed(Function)) {
          if (Once(Written, 6))
            diag(
                Written->getLocation(),
                "%0 is declared to return a part of its member '%1' "
                "(DMibReturnsPart), but that is a reference, mutable or static "
                "member, which isn't a part of the object by containment; it "
                "credits nothing")
                << Written << *Name;
        } else if (Once(Written, 8))
          diag(Written->getLocation(),
               "%0 is declared to return a part of its member '%1' "
               "(DMibReturnsPart), but %2 has no one non-static data member "
               "named so")
              << Written << *Name << Method->getParent();
      }
    }
    if (entriesOfName(Function) && Method &&
        Method->isImplicitObjectMemberFunction() &&
        entriesOfDeclaration(Function))
      checkEntriesOfDeclaration(Function, Context);
    // A name that member lookup in its class doesn't resolve to one
    // non-static data member, also on the result of a member function, of
    // an instantiation as of a plain declaration, once at the written one
    // (round 361).
    else if (entriesOfName(Function) && Method && !Coroutine &&
             Method->isImplicitObjectMemberFunction()) {
      if (Once(Written, 9))
        diag(Written->getLocation(),
             "%0 is declared to give entries of '%1' (DMibActorEntriesOf), "
             "but %2 has no one non-static data member named so")
            << Written << *entriesOfName(Function) << Method->getParent();
    }
    if (entriesOfName(Function) &&
        (!Method || !Method->isImplicitObjectMemberFunction()) &&
        Once(Written, 10))
      diag(Written->getLocation(),
           "%0 is declared to give an entry (DMibActorEntriesOf), but only a "
           "non-static member function without an explicit object parameter "
           "can be, of a member of the object it is called on")
          << Written;
    // A phase annotation is read from the first declaration: one written on
    // a later one alone, or differently there, is a misuse (not of an
    // instantiation, whose declarations are its pattern's).
    if (!isTemplateInstantiation(Function->getTemplateSpecializationKind()))
      for (const auto &[Kind, Name] :
           {std::pair{AnnotationActorPhase, "DMibActorPhase"},
            std::pair{AnnotationActorPhaseEntry, "DMibActorPhaseEntry"},
            std::pair{AnnotationActorPhaseGuard, "DMibActorPhaseGuard"}})
        if (const auto Misuse = laterPhaseMisuse(Function, Kind))
          diag(Function->getLocation(),
               "%0 is declared %1(%2) here, but %select{not where it is first "
               "declared|%1(%4) where it is first declared}3, which every "
               "caller sees and its phases are read from; declare it so "
               "there, the same on every declaration")
              << Function << Name << phaseNames(Misuse->first)
              << Misuse->second.has_value()
              << phaseNames(Misuse->second.value_or(0));
    // DMibRemovesNoEntries: where it is a misuse, once at the written
    // declaration; stated on a later declaration alone; and its body
    // verified where it is seen (verifyRemovesNoEntries).
    if (!isLambdaFunction(Function) &&
        writtenAnnotation(Written, AnnotationRemovesNoEntries))
      if (const ERemovesNoEntriesMisuse Misuse =
              removesNoEntriesMisuse(Function, RemovingMethodList);
          Misuse != ERemovesNoEntriesMisuse::None &&
          Once(Written, 30 + static_cast<unsigned>(Misuse)))
        diag(Written->getLocation(),
             "%0 is declared to remove no entry of its object and to give no "
             "non-const view of it away (%1), but %select{|it is called on no "
             "object|it is a const member function, which can't change its "
             "object anyway|it is virtual, and a call of it can run an "
             "override whose body isn't the one verified|its name is one of "
             "RemovingMethods, which makes every call of it a removal}2, "
             "which is a misuse: it credits nothing")
            << Written << RemovesNoEntriesMacro
            << static_cast<unsigned>(Misuse);
    // DMibActorPhaseEntry outside the framework's entry functions
    // (phaseEntryMisuse), credited nowhere.
    if (writtenAnnotation(Written, AnnotationActorPhaseEntry) &&
        phaseEntryMisuse(Function) && Once(Written, 40))
      diag(Written->getLocation(),
           "%0 is declared DMibActorPhaseEntry, which only the framework's "
           "function that begins a phase is: a member function of the class "
           "that holds the phase's flag (DMibActorPhaseFlag); here it is a "
           "misuse: it credits nothing; declare it DMibActorPhase to run in "
           "the phase")
          << Written;
    if (statedOnlyLater(Function, AnnotationRemovesNoEntries))
      diag(Function->getLocation(),
           "%0 is declared to remove no entry of its object (%1) here, but "
           "not where it is first declared, so the calls that see only that "
           "declaration don't know it and it credits nothing; declare it so "
           "there")
          << Function << RemovesNoEntriesMacro;
    if (Function->doesThisDeclarationHaveABody())
      verifyRemovesNoEntries(Function);
    if (statedOnlyLater(Function, AnnotationStaticStorage))
      diag(Function->getLocation(),
           "%0 is declared to give what has static storage duration "
           "(DMibStaticStorage) here, but not where it is first declared; "
           "declare it so there")
          << Function;
    if (statedOnlyLater(Function, AnnotationActorEntriesOf))
      diag(Function->getLocation(),
           "%0 is declared to give an entry (DMibActorEntriesOf) here, but "
           "not where it is first declared, so the calls that see only that "
           "declaration don't know it and it credits nothing; declare it so "
           "there")
          << Function;
    return;
  }
  // A member or parameter declared `DMibActorEntriesOf` names a member of its
  // class, and a member's in-class initializer gives it an entry of that.
  // DMibReturnsPart on a parameter: of a pointer, a reference, a view or an
  // iterator, which what is returned can be part of, of a function whose
  // result can refer to it.
  if (const auto *Parameter =
          Result.Nodes.getNodeAs<ParmVarDecl>("annotatedParameter"))
    if (const auto *Function =
            dyn_cast<FunctionDecl>(Parameter->getDeclContext()))
      ReportBodiless(Function);
  if (const auto *Parameter =
          Result.Nodes.getNodeAs<ParmVarDecl>("annotatedParameter");
      Parameter && writtenAnnotation(Parameter, AnnotationReturnsPart))
    if (const auto *Function =
            dyn_cast<FunctionDecl>(Parameter->getDeclContext());
        Function && !isLambdaFunction(Function)) {
      // The written declaration: on an instantiation the rules its types
      // decide, reported once at the written parameter (round 338).
      const FunctionDecl *Written = Function->getTemplateInstantiationPattern();
      const unsigned Index = Parameter->getFunctionScopeIndex();
      const ParmVarDecl *WrittenParameter =
          Written && Index < Written->getNumParams()
              ? Written->getParamDecl(Index)
              : Parameter;
      // The one routine (coroutineMisuseAt, round 328).
      if (const FunctionDecl *Misused = coroutineMisuseAt(Function)) {
        diag(Parameter->getLocation(),
             "%0 is declared to be what %1 returns a part of "
             "(DMibReturnsPart), but %1 is a coroutine, on which that is a "
             "misuse: what its future gives crosses a suspension before the "
             "caller sees it, so nothing is credited")
            << Parameter << Misused;
        return;
      }
      if (Written) {
        const QualType Type = Parameter->getType();
        if (!Type->isPointerType() && !Type->isReferenceType() &&
            !Type->isDependentType() && !canReferBack(Type, Context)) {
          if (Once(WrittenParameter, 3))
            diag(WrittenParameter->getLocation(),
                 "%0 is declared to be what %1 returns a part of "
                 "(DMibReturnsPart), but it is %2 by value, which what is "
                 "returned can't be part of; take it by pointer or reference")
                << WrittenParameter << Written << Type;
        } else if (!resultCanBePart(Function)) {
          if (Once(WrittenParameter, 4))
            diag(WrittenParameter->getLocation(),
                 "%0 is declared to be what %1 returns a part of "
                 "(DMibReturnsPart), but %1 returns %2, %select{which can't "
                 "refer to anything|an owner by value, a new object and not a "
                 "part}3")
                << WrittenParameter << Written << Function->getReturnType()
                << ownerResult(Function);
        }
        // Of a slot it refers or points to, what it gives is told by the
        // one classification (returnsLoadedPart, round 344), no misuse.
        return;
      }
      if (parameterStatedOnlyLater(Function, AnnotationReturnsPart))
        diag(Function->getLocation(),
             "%0 or one of its parameters is declared to return a part of "
             "what it is given (DMibReturnsPart) here, but not where %0 is "
             "first declared, so the calls that see only that declaration "
             "don't know it; declare it so there")
            << Function;
      const QualType Type = Parameter->getType();
      // A member is named only on a member function, of its object.
      for (const auto *Attribute : Parameter->specific_attrs<AnnotateAttr>())
        if (Attribute->getAnnotation() == AnnotationReturnsPart)
          for (const Expr *Argument : Attribute->args())
            if (const std::optional<StringRef> Text = literalTextOf(Argument);
                Text && !Text->trim().empty())
              diag(Parameter->getLocation(),
                   "%0 is declared to be what %1 returns a part of its member "
                   "'%2' (DMibReturnsPart), but only a member function names "
                   "a member, of the object it is called on; declare it on the "
                   "function")
                  << Parameter << Function << Text->trim();
      if (!Type->isPointerType() && !Type->isReferenceType() &&
          !Type->isDependentType() && !canReferBack(Type, Context)) {
        if (Once(Parameter, 3))
          diag(Parameter->getLocation(),
               "%0 is declared to be what %1 returns a part of "
               "(DMibReturnsPart), but it is %2 by value, which what is "
               "returned can't be part of; take it by pointer or reference")
              << Parameter << Function << Type;
      } else if (!resultCanBePart(Function)) {
        if (Once(Parameter, 4))
          diag(Parameter->getLocation(),
               "%0 is declared to be what %1 returns a part of "
               "(DMibReturnsPart), but %1 returns %2, %select{which can't "
               "refer to anything|an owner by value, a new object and not a "
               "part}3")
              << Parameter << Function << Function->getReturnType()
              << ownerResult(Function);
      }
    }
  // DMibNotGivenBack on a parameter (CONTRACTS.md §4, §2.3 "Usability on
  // real actors"): of a coroutine; together with DMibReturnsPart; stated on
  // a later declaration alone. Decided on what clang made, reported once at
  // the written parameter.
  if (const auto *Parameter =
          Result.Nodes.getNodeAs<ParmVarDecl>("annotatedParameter");
      Parameter && writtenAnnotation(Parameter, AnnotationNotGivenBack))
    if (const auto *Function =
            dyn_cast<FunctionDecl>(Parameter->getDeclContext());
        Function && !isLambdaFunction(Function)) {
      const FunctionDecl *Written = Function->getTemplateInstantiationPattern();
      const unsigned Index = Parameter->getFunctionScopeIndex();
      const ParmVarDecl *WrittenParameter =
          Written && Index < Written->getNumParams()
              ? Written->getParamDecl(Index)
              : Parameter;
      if (const FunctionDecl *Misused = coroutineMisuseAt(Function)) {
        if (Once(WrittenParameter, 20))
          diag(WrittenParameter->getLocation(),
               "%0 is declared not to be given back by %1 (DMibNotGivenBack), "
               "but %1 is a coroutine, on which that is a misuse: what its "
               "future gives crosses a suspension before the caller sees it, "
               "so nothing is credited")
              << WrittenParameter << Misused;
      } else if (writtenAnnotation(Parameter, AnnotationReturnsPart) &&
                 Once(WrittenParameter, 21))
        diag(WrittenParameter->getLocation(),
             "%0 is declared both to be what %1 returns a part of "
             "(DMibReturnsPart) and not to be given back (DMibNotGivenBack), "
             "which is a misuse: neither is credited")
            << WrittenParameter << (Written ? Written : Function);
      if (!Written && parameterStatedOnlyLater(Function, AnnotationNotGivenBack))
        diag(Function->getLocation(),
             "%0 has a parameter declared not to be given back "
             "(DMibNotGivenBack) here, but not where %0 is first declared, so "
             "the calls that see only that declaration don't know it; declare "
             "it so there")
            << Function;
    }
  for (const char *Bound : {"annotatedField", "annotatedParameter"})
    if (const auto *Declared = Result.Nodes.getNodeAs<DeclaratorDecl>(Bound);
        Declared &&
        // Not a parameter of what the compiler declares, like the
        // constructor `using Base::Base` inherits (round 326).
        !(isa<FunctionDecl>(Declared->getDeclContext()) &&
          cast<FunctionDecl>(Declared->getDeclContext())->isImplicit())) {
      if (isa<FieldDecl>(Declared))
        ReportNotGiven(Declared);
      // DMibStaticStorage where it is a misuse, credited nowhere.
      if (staticStorageStated(Declared) && staticStorageMisuse(Declared)) {
        if (staticStorageOnActorReference(Declared))
          diag(Declared->getLocation(),
               "%0 is declared to point to what has static storage duration "
               "(DMibStaticStorage), but it is a reference parameter of a "
               "member function of an actor, which an actor call binds to the "
               "copy it makes, so it credits nothing here; take a pointer "
               "instead")
              << Declared;
        else
          diag(Declared->getLocation(),
               "%0 is declared to point to what has static storage duration "
               "(DMibStaticStorage), but the annotation is only for a pointer "
               "or a reference to the static data, not a reference to a "
               "pointer, a view or another value, a catch parameter or a union "
               "member; it credits nothing here")
              << Declared;
      }
      // DMibStaticStorage stated on a later declaration alone credits
      // nothing: calls that see only the first aren't verified.
      // Written there, not inherited, as ReportStaticMisuse (round 333).
      if (llvm::any_of(Declared->specific_attrs<AnnotateAttr>(),
                       [](const AnnotateAttr *Attribute) {
                         return Attribute->getAnnotation() ==
                                    AnnotationStaticStorage &&
                                !Attribute->isInherited();
                       }) &&
          !staticStorageStated(Declared))
        diag(Declared->getLocation(),
             "%0 is declared to point to what has static storage duration "
             "(DMibStaticStorage) here, but not where it is first declared, "
             "so what sees only that declaration isn't verified and nothing "
             "is credited; declare it so there")
            << Declared;
      // DMibActorEntriesOf on a parameter stated on a later declaration
      // alone: the calls that see only the first aren't verified, and it
      // credits nothing (statedOnlyLater).
      if (const auto *Parameter = dyn_cast<ParmVarDecl>(Declared))
        if (const auto *Function =
                dyn_cast<FunctionDecl>(Parameter->getDeclContext());
            Function &&
            statedOnlyLater(Function, Parameter->getFunctionScopeIndex(),
                            AnnotationActorEntriesOf))
          diag(Parameter->getLocation(),
               "%0 is declared to hold entries (DMibActorEntriesOf) here, "
               "but not where %1 is first declared, so the calls that see "
               "only that declaration aren't verified; declare it so there")
              << Parameter << Function;
      const std::optional<StringRef> Name = entriesOfName(Declared);
      if (!Name)
        return;
      if (!entriesOfDeclaration(Declared)) {
        const DeclContext *Class = Declared->getDeclContext();
        if (const auto *Method = dyn_cast<CXXMethodDecl>(Class))
          Class = Method->getParent();
        if (const auto *Record = dyn_cast<CXXRecordDecl>(Class))
          diag(Declared->getLocation(),
               "%0 is declared to hold entries of '%1' (DMibActorEntriesOf), "
               "but %2 has no one non-static data member named so")
              << Declared << *Name << Record;
        else
          diag(Declared->getLocation(),
               "%0 is declared to hold entries of '%1' (DMibActorEntriesOf), "
               "but only a member, or a parameter of a member function, can "
               "be")
              << Declared << *Name;
        return;
      }
      checkEntriesOfDeclaration(Declared, Context);
      if (const auto *Field = dyn_cast<FieldDecl>(Declared))
        checkEntriesOfClass(dyn_cast<CXXRecordDecl>(Field->getParent()));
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
                 walkedPhases(Field))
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
    // Also of a member declared `DMibSetInConstructor`, and of one declared
    // `DMibActorEntriesOf`, through which what isn't verified can be put in
    // it (S5).
    const bool Fixed = !Flag && !Entries && isFixedField(Field);
    const bool EntriesOfField =
        !Flag && !Entries && !Field->getType()->isReferenceType() &&
        (entriesOfDeclaration(Field) || staticStorageOfDeclaration(Field));
    // Of a member a pointer is declared to be cleared with the entries of
    // (DMibActorEntryCleared): through a pointer to it that isn't to const,
    // entries can be removed where nothing sees it; a removal no verified
    // code carries, reported where it is formed (CRemovals).
    const bool Cleared = !entryClearedPointers(Field).empty();
    if ((!Flag && !Entries && !Fixed && !EntriesOfField && !Cleared) ||
        Unevaluated(Ref))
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
    if (Cleared && !Pointer->getPointeeType().isConstQualified()) {
      const FunctionDecl *Enclosing = enclosingPhaseFunction(Ref, Context);
      if (!(Enclosing && Enclosing->isDependentContext())) {
        llvm::SmallVector<const FieldDecl *, 1> &Members =
            ClearedRemovals.Sites[Ref];
        if (!llvm::is_contained(Members, Field))
          Members.push_back(Field);
      }
    }
    if (!Flag && !Entries && !Fixed && !EntriesOfField)
      return;
    // Also to const: a pointer to an annotated member formed (B).
    if (EntriesOfField) {
      const flow::EAnnotation Rule = entriesOfDeclaration(Field)
                                         ? flow::EAnnotation::ActorEntriesOf
                                         : flow::EAnnotation::StaticStorage;
      if (Engines.of(Rule) != flow::EEngine::Old) {
        // By the engine the options name for the rule.
        OldStatic.push_back(
            {reportLocation(Ref->getBeginLoc(), Context.getSourceManager()),
             Field, EStaticKind::PointerToMember, Rule});
        if (Engines.of(Rule) == flow::EEngine::Both)
          reportStatic(OldStatic.back(), Context);
      } else if (entriesOfDeclaration(Field))
        diag(Ref->getBeginLoc(),
             "a pointer to %0, a member declared to hold entries of %1 "
             "(DMibActorEntriesOf), is taken here, through which what isn't "
             "one can be put in it or its slots given away; use the member "
             "directly")
            << Field << entriesOfDeclaration(Field);
      else
        diag(Ref->getBeginLoc(),
             "a pointer to %0, a member declared to point to what has static "
             "storage duration (DMibStaticStorage), is taken here, through "
             "which what may not be can be put in it or its slot given away; "
             "use the member directly")
            << Field;
      return;
    }
    // Of a member declared `DMibSetInConstructor`, as of a const member: a
    // pointer to const isn't followed. One that isn't const, in a constructor
    // or the destructor of its class applied right away to the object it
    // makes or ends, `this->*&CApp::m_Value = 1`, is a use of the member
    // there; any other is reported.
    if (Fixed) {
      if (Pointer->getPointeeType().isConstQualified())
        return;
      // Applied right away to `this` in a constructor or the destructor of
      // its class, which may change it.
      if (const auto *Applied = Held.get<BinaryOperator>();
          Applied && Applied->isPtrMemOp() && Applied->getRHS() == Converted)
        if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(
                bodyFunctionOf(Applied, Context));
            Method && isa<CXXConstructorDecl, CXXDestructorDecl>(Method) &&
            Method->getParent()->getCanonicalDecl() == madeClassOf(Field)) {
          const Expr *Object = Applied->getLHS()->IgnoreParenImpCasts();
          if (const auto *Deref = dyn_cast<UnaryOperator>(Object);
              Deref && Deref->getOpcode() == UO_Deref)
            Object = Deref->getSubExpr()->IgnoreParenImpCasts();
          if (isa<CXXThisExpr>(Object))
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
    if (!Field ||
        (!annotatedPhases(Field, AnnotationActorPhaseFlag) &&
         !walkedPhases(Field)) ||
        Unevaluated(Ref))
      return;
    if (annotatedPhases(Field, AnnotationActorPhaseFlag))
      checkFlagUse(Ref, Field, Context);
    else if (std::optional<unsigned> Phases =
                 walkedPhases(Field))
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
      if (!(Member && !walkedPhases(Member->getMemberDecl())) &&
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
                    *walkedPhases(Collection),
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
    // Of what the object designates, also through `->`,
    // `mp_pInternal->~CInternal()`.
    if (const Expr *Object = Destroy->getImplicitObjectArgument()) {
      checkFlagHolderAssignment(Destroy, Object, Context,
                                /*Pointee=*/Destroy->isArrow(),
                                /*Destroys=*/true);
    }
    return;
  }
  if (const auto *Cast = Result.Nodes.getNodeAs<CastExpr>("representation")) {
    checkRepresentationCast(Cast, Context);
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
    // `std::destroy_at` destroys the object; the others make it again or
    // write its bytes.
    const auto *Call = dyn_cast<CallExpr>(Placement);
    const bool Destroys = Call && Call->getDirectCallee() &&
                          isNamedAs(Call->getDirectCallee(), "::std::destroy_at");
    if (Unary && Unary->getOpcode() == UO_AddrOf)
      checkFlagHolderAssignment(Placement, Unary->getSubExpr(), Context,
                                /*Pointee=*/false, Destroys);
    // Given by reference, `fg_MemClear(mp_State)`.
    else if (Address && Address->IgnoreParenImpCasts()->isGLValue() &&
             Address->IgnoreParenImpCasts()->getType()->isRecordType())
      checkFlagHolderAssignment(Placement, Address->IgnoreParenImpCasts(),
                                Context);
    return;
  }
  if (const auto *Swap = Result.Nodes.getNodeAs<CallExpr>("swap")) {
    if (const auto [Left, Right] = swappedArguments(Swap); Left) {
      checkFlagHolderAssignment(Swap, Left, Context);
      checkFlagHolderAssignment(Swap, Right, Context);
    }
    return;
  }
  if (const auto *Exchange = Result.Nodes.getNodeAs<CallExpr>("exchange")) {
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
  // Only a member that is annotated, which most aren't.
  if (!(isa<CXXMethodDecl>(Decl) &&
        annotatedPhases(Decl, AnnotationActorPhase)) &&
      !annotatedPhases(Decl, AnnotationActorPhaseFlag) &&
      !(isa<FieldDecl>(Decl) && walkedPhases(Decl)))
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
            walkedPhases(Field))
      checkEntriesUse(Member, Field, *Phases, Context, 0, nullptr);
  }
}

void ActorPhaseCheck::reportVerification(const CVerifyFinding &Finding,
                                          ASTContext &Context) {
  // Never dropped for lack of a location (findingLocation, round 340).
  reportVerificationAt(Finding, findingLocation(Finding.At, Context), Context);
}

void ActorPhaseCheck::reportVerificationAt(const CVerifyFinding &Finding,
                                            SourceLocation Loc,
                                            ASTContext &Context) {
  if (Loc.isInvalid())
    return;
  const NamedDecl *Declared = Finding.Declared;
  switch (Finding.Kind) {
  case EVerifyFinding::Fixed: {
    const auto *Field = cast<FieldDecl>(Declared);
    const NamedDecl *Where =
        Finding.Where ? Finding.Where : diagnosticDecl(madeClassOf(Field));
    diag(Loc, "%0 is declared to change only while its object is made "
              "(DMibSetInConstructor), but is changed here in %select{|a "
              "lambda in |the initializer of }1%2, or given where it can be; "
              "change it only in a constructor or the destructor of %3, of "
              "the object it makes or ends, and use it elsewhere as if it "
              "were const")
        << Field << Finding.WhereKind << Where
        << diagnosticDecl(madeClassOf(Field));
    return;
  }
  case EVerifyFinding::FixedHolder: {
    const auto *Field = cast<FieldDecl>(Declared);
    const NamedDecl *Where =
        Finding.Where ? Finding.Where : diagnosticDecl(madeClassOf(Field));
    diag(Loc, "%0 is declared to change only while its object is made "
              "(DMibSetInConstructor), but is changed here in %select{|a "
              "lambda in |the initializer of }1%2, where what holds it is "
              "replaced or moved from by its defaulted operation, a swap or "
              "an exchange; change it only in a constructor or the "
              "destructor of %3")
        << Field << Finding.WhereKind << Where
        << diagnosticDecl(madeClassOf(Field));
    return;
  }
  case EVerifyFinding::ConstCast: {
    const auto *Field = cast<FieldDecl>(Declared);
    const NamedDecl *Where =
        Finding.Where ? Finding.Where : diagnosticDecl(madeClassOf(Field));
    diag(Loc,
         "%0 is const, which coroutines rely on to keep what they look "
         "up in it across suspensions, but its const is cast away and it "
         "is changed here in %select{|a lambda in |the initializer of }1%2")
        << Field << Finding.WhereKind << Where;
    return;
  }
  case EVerifyFinding::NotPart:
    diag(Loc, "%0 is declared to return a part of what it is given "
              "(DMibReturnsPart), but what it returns here may not be; return "
              "only null, what it names (the parameter declared so, or the "
              "object it is called on) or a part of that by containment")
        << diagnosticDecl(cast<FunctionDecl>(Declared));
    return;
  case EVerifyFinding::Unproven:
  case EVerifyFinding::Unfollowed:
    break;
  }
  const bool Unproven = Finding.Kind == EVerifyFinding::Unproven;
  const auto *Function = dyn_cast<FunctionDecl>(Declared);
  const QualType Type = Function ? Function->getReturnType()
                                 : cast<ValueDecl>(Declared)->getType();
  if (staticStorageOfDeclaration(Declared)) {
    if (Function)
      diag(Loc, "%0 is declared to give what has static storage duration "
                "(DMibStaticStorage), but what it returns here may not; "
                "return only what a variable of static storage duration is, "
                "or null")
          << diagnosticDecl(Function);
    else if (Unproven)
      diag(Loc, "%0 is declared to %select{point|refer}1 to what has static "
                "storage duration (DMibStaticStorage), but what is given to it "
                "here may not; give it only what a variable of static storage "
                "duration is, or null")
          << Declared << Type->isReferenceType();
    else
      diag(Loc, "%0 is declared to point to what has static storage duration "
                "(DMibStaticStorage), but is changed or given here where what "
                "it is set to can't be told")
          << Declared;
    return;
  }
  // A pointer cleared with its entry (DMibActorEntryCleared), verified as
  // one declared DMibActorEntriesOf.
  if (const FieldDecl *Cleared = creditedEntryCleared(Declared)) {
    if (Unproven)
      diag(Loc, "%0 is declared to point to an entry of %1 and to be cleared "
                "with it (%2), but what is given to it here may not be one, "
                "or was looked up before a suspension, during which %1 can "
                "have lost it; give it only an entry of %1 looked up since "
                "the last suspension, or null")
          << Declared << Cleared
          << flow::annotationName(flow::EAnnotation::ActorEntryCleared);
    else
      diag(Loc, "%0 is declared to point to an entry of %1 and to be cleared "
                "with it (%2), but is changed or given here where what is put "
                "in it can't be told; put in it only entries of %1, or null")
          << Declared << Cleared
          << flow::annotationName(flow::EAnnotation::ActorEntryCleared);
    return;
  }
  const bool Points = Type->isPointerType() ||
                      (Type->isReferenceType() &&
                       entriesOfShape(Type, entriesOfDeclaration(Declared),
                                      Context) == EEntriesOfShape::Points);
  if (Unproven)
    diag(Loc, "%0 is declared to %select{hold entries|point to an entry}1 of "
              "%2 (DMibActorEntriesOf), but what is given to it here may not "
              "be one; give it only an entry of %2, or null")
        << (Function ? diagnosticDecl(Function) : Declared) << Points
        << entriesOfDeclaration(Declared);
  else
    diag(Loc, "%0 is declared to %select{hold entries|point to an entry}1 of "
              "%2 (DMibActorEntriesOf), but is changed or given here where "
              "what is put in it can't be told; put in it only entries of %2, "
              "or null")
        << Declared << Points << entriesOfDeclaration(Declared);
}

bool ActorPhaseCheck::isStaticFinding(const CVerifyFinding &Finding) {
  return (Finding.Kind == EVerifyFinding::Unproven ||
          Finding.Kind == EVerifyFinding::Unfollowed) &&
         Finding.Declared && staticStorageOfDeclaration(Finding.Declared);
}

std::optional<flow::EAnnotation>
ActorPhaseCheck::engineRuleOf(const CVerifyFinding &Finding) {
  if (Finding.Kind == EVerifyFinding::NotPart)
    return flow::EAnnotation::ReturnsPart;
  if (Finding.Kind == EVerifyFinding::Fixed ||
      Finding.Kind == EVerifyFinding::FixedHolder)
    return flow::EAnnotation::SetInConstructor;
  if (Finding.Kind == EVerifyFinding::ConstCast)
    return flow::EAnnotation::ConstMember;
  if (isStaticFinding(Finding))
    return flow::EAnnotation::StaticStorage;
  if ((Finding.Kind == EVerifyFinding::Unproven ||
       Finding.Kind == EVerifyFinding::Unfollowed) &&
      Finding.Declared && creditedEntriesOf(Finding.Declared))
    return flow::EAnnotation::ActorEntriesOf;
  return std::nullopt;
}

/// The rules of this check the new engine has rows of.
static const flow::EAnnotation NewEngineAnnotations[] = {
    flow::EAnnotation::StaticStorage,    flow::EAnnotation::ActorEntriesOf,
    flow::EAnnotation::ReturnsPart,      flow::EAnnotation::NotGivenBack,
    flow::EAnnotation::SetInConstructor, flow::EAnnotation::ConstMember,
    flow::EAnnotation::ActorEntryCleared};

void ActorPhaseCheck::onEndOfTranslationUnit() {
  // Nothing in a translation unit with an error that stops it from compiling
  // (CONTRACTS.md §5.6).
  const bool bNew = Engines.anyNew(NewEngineAnnotations);
  if (bNew && Unit && hasUncompilableErrors(*Unit)) {
    if (!DebugExclusions.empty())
      llvm::outs() << "exclusion-engine not run: the translation unit has "
                      "errors\n";
  } else if (bNew && Unit)
    runNewEngine(*Unit);
  OldStatic.clear();
  ClearedRemovals.Sites.clear();
  ClearedRemovals.Met.clear();
  OwnerRemovals.clear();
  if (bOwnActorConstructors)
    for (const Expr *Given : OwnActorUnknownConstructs)
      diag(Given->getExprLoc(),
           "what is given here to a construction may be given to a parameter "
           "declared to be the actor its function works for (%0), but the "
           "class it constructs can't be told; construct it as its class")
          << OwnActorMacro;
  OwnActorUnknownConstructs.clear();
  bOwnActorConstructors = false;
  Unit = nullptr;
}

static bool rootRemovesFrom(const Decl *Owner, const FieldDecl *Member,
                            ASTContext &Context);

void ActorPhaseCheck::runNewEngine(ASTContext &Context) {
  // The rules the new engine decides (CEngineSelection): with `Engine` given
  // all alike; otherwise each by `NewEngineRules`, which names no rule `both`.
  llvm::SmallVector<llvm::ArrayRef<flow::CRow>, 4> Rules;
  flow::EEngine Engine = flow::EEngine::New;
  for (llvm::ArrayRef<flow::CRow> Rule :
       {flow::staticStorageRows(), flow::actorEntriesOfRows(),
        flow::returnsPartRows(), flow::notGivenBackRows(),
        flow::fixedMemberRows(), flow::entryClearedRows()})
    if (const flow::EEngine Of = Engines.of(Rule.front().Annotation);
        Of != flow::EEngine::Old) {
      Rules.push_back(Rule);
      if (Of == flow::EEngine::Both)
        Engine = flow::EEngine::Both;
    }
  CEngineRun Run = runFlowEngine(
      Context, Rules, Engine, DebugExclusions,
      [](const flow::CRowFinding &Finding) {
        switch (Finding.Annotation) {
        case flow::EAnnotation::ActorEntriesOf:
          return verifiedEntriesOf(Finding.Declared) != nullptr;
        case flow::EAnnotation::ActorEntryCleared:
          return creditedEntryCleared(Finding.Declared) != nullptr;
        case flow::EAnnotation::ReturnsPart:
        case flow::EAnnotation::NotGivenBack:
        case flow::EAnnotation::SetInConstructor:
        case flow::EAnnotation::ConstMember:
          return flow::carries(Finding.Declared, Finding.Annotation);
        default:
          return staticStorageOfDeclaration(Finding.Declared);
        }
      },
      // The phase rule's own test, asked by the entries rule (CONTRACTS.md
      // §2.3 (a)): once per root and member. Also a function that removes
      // from the member by its own fresh key (OwnerRemovals).
      [&Context, this,
       Cache = std::make_shared<llvm::DenseMap<
           std::pair<const Decl *, const FieldDecl *>, bool>>()](
          const Decl *Owner, const FieldDecl *Member) {
        const auto [It, bNew] = Cache->try_emplace({Owner, Member}, false);
        if (bNew) {
          const Stmt *Body = Owner ? Owner->getBody() : nullptr;
          It->second =
              rootRemovesFrom(Owner, Member, Context) ||
              (Body && OwnerRemovals.contains(
                           {enclosingPhaseFunction(Body, Context), Member}));
        }
        return It->second;
      },
      &CastAwayConst, nullptr, &ClearedRemovals);
  // A removal no verified root has an instruction of (code the engine
  // refused, or a removal it doesn't lower as a call or a construction, like
  // a pointer to the member formed): nothing verified that the pointers are
  // cleared there.
  if (Engines.of(flow::EAnnotation::ActorEntryCleared) != flow::EEngine::Old &&
      Run.bRan) {
    std::vector<std::pair<SourceLocation, const FieldDecl *>> Unmet;
    for (const auto &[Site, Members] : ClearedRemovals.Sites)
      if (!ClearedRemovals.Met.contains(Site))
        for (const FieldDecl *Member : Members)
          Unmet.push_back({Site->getBeginLoc(), Member});
    llvm::sort(Unmet, [&](const auto &A, const auto &B) {
      return Context.getSourceManager().isBeforeInTranslationUnit(A.first,
                                                                  B.first);
    });
    for (const auto &[At, Member] : Unmet)
      for (const FieldDecl *Pointer : entryClearedPointers(Member))
        diag(At, "%0 can lose an entry here in a way that isn't followed, so "
                 "nothing verifies that %1, declared to be cleared with the "
                 "entry it points to (%2), is cleared in the same synchronous "
                 "step; remove the entry by a call on %0 itself")
            << Member << Pointer
            << flow::annotationName(flow::EAnnotation::ActorEntryCleared);
  }
  if (Engine == flow::EEngine::New) {
    for (const CStaticFinding &Each : Run.Findings)
      reportStatic(Each, Context);
    return;
  }
  // `both`: of the rules both engines decide, every difference, as its own
  // report with both verdicts; a finding of a rule without an old engine is
  // the new engine's own.
  std::vector<CStaticFinding> Compared;
  for (const CStaticFinding &Each : Run.Findings)
    if (comparedFinding(Each, Engines))
      Compared.push_back(Each);
    else
      reportStatic(Each, Context);
  engineDifferences(
      OldStatic, Compared, Context.getSourceManager(),
      [&](const CStaticFinding &Each, bool bOld) {
        if (bOld)
          diag(Each.At, "engine difference (%2): the old engine reports %0 "
                        "here (%1), the new engine doesn't")
              << Each.Declared << staticKindName(Each.Kind)
              << flow::annotationName(Each.Annotation);
        else
          diag(Each.At, "engine difference (%2): the new engine reports %0 "
                        "here (%1), the old engine doesn't")
              << Each.Declared << staticKindName(Each.Kind)
              << (Each.Kind == EStaticKind::Refused
                      ? ruleNames(Each.Rules)
                      : flow::annotationName(Each.Annotation).str());
      });
}

const char *ActorPhaseCheck::staticKindName(EStaticKind Kind) {
  return engineFindingKindName(Kind);
}

void ActorPhaseCheck::reportStatic(const CStaticFinding &Each,
                                   ASTContext &Context) {
  switch (Each.Kind) {
  case EStaticKind::Changed:
  case EStaticKind::HolderChanged: {
    // The members that never change: the old engine's texts.
    CVerifyFinding Finding;
    Finding.Kind = Each.Kind == EStaticKind::HolderChanged
                       ? EVerifyFinding::FixedHolder
                   : Each.Annotation == flow::EAnnotation::ConstMember
                       ? EVerifyFinding::ConstCast
                       : EVerifyFinding::Fixed;
    Finding.Declared = Each.Declared;
    Finding.Where = Each.Where;
    Finding.WhereKind = Each.WhereKind;
    reportVerificationAt(Finding, Each.At, Context);
    return;
  }
  case EStaticKind::Unproven:
  case EStaticKind::Unfollowed: {
    // A removal from the member a pointer is declared to be cleared with
    // (DMibActorEntryCleared), without the clearing in its step.
    if (Each.Annotation == flow::EAnnotation::ActorEntryCleared) {
      diag(Each.At, "%0 loses an entry here in %select{|a lambda in |the "
                    "initializer of }1%2, but %3, declared to be cleared with "
                    "the entry it points to (%4), isn't cleared in the same "
                    "synchronous step; before any suspension or call, set it "
                    "to null, or set it to null where it is the removed "
                    "entry")
          << entryClearedDeclaration(Each.Declared) << Each.WhereKind
          << Each.Where << Each.Declared
          << flow::annotationName(flow::EAnnotation::ActorEntryCleared);
      return;
    }
    // Of the parameter declared so: at a return of its function (Unproven),
    // or at a write the caller can read after the call (Unfollowed: a store,
    // or a call that can store what it is given).
    if (Each.Annotation == flow::EAnnotation::NotGivenBack) {
      const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(Each.Declared);
      const auto *Function =
          Parameter ? dyn_cast<FunctionDecl>(Parameter->getDeclContext())
                    : nullptr;
      if (Each.Kind == EStaticKind::Unfollowed)
        diag(Each.At, "%0 is declared not to give back what %1 is given "
                      "(DMibNotGivenBack), but here it may store that "
                      "argument, a part of it, or what is reached through it "
                      "where it can be read after the call; keep it only in "
                      "local variables, or give it only to parameters declared "
                      "so")
            << (Function ? static_cast<const NamedDecl *>(Function)
                         : Each.Declared)
            << Each.Declared;
      else
        diag(Each.At, "%0 is declared not to give back what %1 is given "
                      "(DMibNotGivenBack), but what it returns here may be "
                      "that argument, a part of it, or what is reached through "
                      "it; return only what the function finds or makes "
                      "itself")
            << (Function ? static_cast<const NamedDecl *>(Function)
                         : Each.Declared)
            << Each.Declared;
      return;
    }
    CVerifyFinding Finding;
    Finding.Kind = Each.Annotation == flow::EAnnotation::ReturnsPart
                       ? EVerifyFinding::NotPart
                   : Each.Kind == EStaticKind::Unfollowed
                       ? EVerifyFinding::Unfollowed
                       : EVerifyFinding::Unproven;
    Finding.Declared = Each.Declared;
    reportVerificationAt(Finding, Each.At, Context);
    return;
  }
  case EStaticKind::PointerToFunction:
    if (Each.Annotation == flow::EAnnotation::ActorEntriesOf)
      diag(Each.At, "a pointer to %0, which has a parameter declared to hold "
                    "entries of a member (DMibActorEntriesOf), can call it "
                    "with what isn't verified to be one; call it directly")
          << Each.Declared;
    else
      diag(Each.At, "a pointer to %0, which has a parameter declared to point "
                    "to what has static storage duration (DMibStaticStorage), "
                    "can call it with what isn't verified to be so; call it "
                    "directly")
          << Each.Declared;
    return;
  case EStaticKind::PointerToMember:
    if (const FieldDecl *Cleared = creditedEntryCleared(Each.Declared))
      diag(Each.At, "a pointer to %0, a member declared to point to an entry "
                    "of %1 and to be cleared with it (%2), is taken here, "
                    "through which what isn't one can be put in it; use the "
                    "member directly")
          << Each.Declared << Cleared
          << flow::annotationName(flow::EAnnotation::ActorEntryCleared);
    else if (Each.Annotation == flow::EAnnotation::ActorEntriesOf)
      diag(Each.At, "a pointer to %0, a member declared to hold entries of %1 "
                    "(DMibActorEntriesOf), is taken here, through which what "
                    "isn't one can be put in it or its slots given away; use "
                    "the member directly")
          << Each.Declared << entriesOfDeclaration(Each.Declared);
    else
      diag(Each.At, "a pointer to %0, a member declared to point to what has "
                    "static storage duration (DMibStaticStorage), is taken "
                    "here, through which what may not be can be put in it or "
                    "its slot given away; use the member directly")
          << Each.Declared;
    return;
  case EStaticKind::PointerToLambda:
    diag(Each.At, "a pointer to the lambda's call operator, which has a "
                  "parameter declared %0, can call it with what isn't "
                  "verified; call the lambda directly")
        << flow::annotationName(Each.Annotation);
    return;
  case EStaticKind::NoValue: {
    if (Each.Annotation == flow::EAnnotation::ActorEntriesOf) {
      const auto *Value = dyn_cast_or_null<ValueDecl>(Each.Declared);
      diag(Each.At, "%0 is declared to %select{hold entries|point to an "
                    "entry}1 of %2 (DMibActorEntriesOf), but is read here "
                    "before it is given its value; give it its value before "
                    "it is used")
          << Each.Declared
          << (Value && (Value->getType()->isPointerType() ||
                        Value->getType()->isReferenceType()))
          << entriesOfDeclaration(Each.Declared);
      return;
    }
    // The old engine's "no value" text, of a read (CONTRACTS.md §2.5).
    const auto *Value = dyn_cast_or_null<ValueDecl>(Each.Declared);
    diag(Each.At, "%0 is declared to %select{point|refer}1 to what has static "
                  "storage duration (DMibStaticStorage), but is read here "
                  "before it is given its value, so it holds an indeterminate "
                  "%select{pointer|reference}1; give it its value before it is "
                  "used")
        << Each.Declared
        << (Value && Value->getType()->isReferenceType());
    return;
  }
  case EStaticKind::Refused:
    if (Each.Declared)
      diag(Each.At, "%0 is not analysed by the malterlib checks because it "
                    "uses %1; nothing in it is verified or credited (%2)")
          << diagnosticDecl(Each.Declared) << Each.Reason
          << ruleNames(Each.Rules);
    else
      diag(Each.At, "this is not analysed by the malterlib checks because it "
                    "uses %0; nothing in it is verified or credited (%1)")
          << Each.Reason << ruleNames(Each.Rules);
    // The construct, where the warning isn't.
    if (Each.Construct.isValid())
      diag(Each.Construct, "%0 is written here", DiagnosticIDs::Note)
          << Each.Reason;
    // The functions it refuses, when there are several.
    if (!Each.Others.empty()) {
      if (Each.Declared)
        diag(Each.Declared->getLocation(),
             "%0 is not analysed because it uses that construct",
             DiagnosticIDs::Note)
            << diagnosticDecl(Each.Declared);
      for (const NamedDecl *Other : Each.Others)
        diag(Other->getLocation(),
             "%0 is not analysed because it uses that construct",
             DiagnosticIDs::Note)
            << diagnosticDecl(Other);
    }
    return;
  }
}

void ActorPhaseCheck::checkPhaseUse(const Expr *Use,
                                    const FunctionDecl *Function,
                                    unsigned Phases, ASTContext &Context) {
  if (unanswerable(Use))
    return;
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

/// Whether \p Record is an actor (`CActor` or a class derived from it), not
/// only an actor's pimpl struct (`CActorInternal`), each class once.
static bool derivesFromActor(const CXXRecordDecl *Record) {
  llvm::SmallVector<const CXXRecordDecl *, 8> Work{Record};
  llvm::SmallPtrSet<const CXXRecordDecl *, 16> Visited;
  while (!Work.empty()) {
    const CXXRecordDecl *Current = Work.pop_back_val();
    if (!Current || !Current->hasDefinition() ||
        !Visited.insert(Current->getCanonicalDecl()).second)
      continue;
    if (Current->getIdentifier() && Current->getName() == "CActor")
      return true;
    for (const CXXBaseSpecifier &Base : Current->getDefinition()->bases())
      Work.push_back(Base.getType()->getAsCXXRecordDecl());
  }
  return false;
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
    // But not through a handle to an actor, which is of another object; a
    // pimpl struct, which derives from CActorInternal, is the actor's own
    // state, whose collections replacing its owner ends.
    if (const QualType Owned = ownedType(Record); !Owned.isNull()) {
      if (const CXXRecordDecl *OwnedRecord = Owned->getAsCXXRecordDecl();
          OwnedRecord && !derivesFromActor(OwnedRecord))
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
        return walkedPhases(Field).has_value();
      },
      Held);
}


static bool isConstantTrue(const Expr *Value, const ASTContext &Context);
static bool setsFlag(const Expr *Made, const FieldDecl *Flag,
                     const ASTContext &Context, int Depth = 0);

void ActorPhaseCheck::checkEntriesOfClass(const CXXRecordDecl *Record) {
  if (!Record || !Record->hasDefinition() || Record->isDependentContext() ||
      Record->isLambda())
    return;
  Record = Record->getDefinition();
  if (!EntriesOfClassesChecked.insert(Record).second)
    return;
  const FieldDecl *Annotated = nullptr;
  for (const FieldDecl *Field : Record->fields())
    if (entriesOfDeclaration(Field) || creditedEntryCleared(Field)) {
      Annotated = Field;
      break;
    }
  if (!Annotated)
    return;
  const SourceManager &SM = Record->getASTContext().getSourceManager();
  bool ReportedAtClass = false;
  // Each of the four, declared (user-declared or already implicitly) or
  // implicit to come: deleted or user-provided with a body of its own, else
  // reported, at the defaulted declaration or definition, or at the class.
  // Every declared one of each kind (round 326), not the first only.
  auto Report = [&](SourceLocation At, unsigned Kind) {
    const SourceLocation Loc = reportLocation(At, SM);
    if (Loc.isInvalid())
      return;
    diag(Loc, "%0 declares %1, a member declared to hold entries of %2 "
              "(%4), but its %select{copy constructor|move "
              "constructor|copy assignment|move assignment}3 has no body of "
              "its own, so a copy holds the source's entries; delete it or "
              "write it")
        << Record << Annotated
        << (entriesOfDeclaration(Annotated) ? entriesOfDeclaration(Annotated)
                                            : creditedEntryCleared(Annotated))
        << Kind
        << (entriesOfDeclaration(Annotated)
                ? llvm::StringRef("DMibActorEntriesOf")
                : flow::annotationName(flow::EAnnotation::ActorEntryCleared));
    // Of the implicit ones, the first, once for the class.
    if (At == Record->getLocation())
      ReportedAtClass = true;
  };
  for (unsigned Kind = 0; Kind < 4; ++Kind) {
    bool AnyDeclared = false;
    for (const CXXMethodDecl *Method : Record->methods()) {
      const auto *Constructor = dyn_cast<CXXConstructorDecl>(Method);
      if (!((Kind == 0 && Constructor && Constructor->isCopyConstructor()) ||
            (Kind == 1 && Constructor && Constructor->isMoveConstructor()) ||
            (Kind == 2 && Method->isCopyAssignmentOperator()) ||
            (Kind == 3 && Method->isMoveAssignmentOperator())))
        continue;
      AnyDeclared = true;
      if (Method->isDeleted() || (Method->isImplicit() && ReportedAtClass))
        continue;
      const FunctionDecl *Definition = Method->getDefinition();
      // Of a member of a class template, also an out-of-line `= default` of
      // the pattern not instantiated (round 336).
      if (!Definition || !Definition->isDefaulted())
        if (const FunctionDecl *Pattern =
                Method->getInstantiatedFromMemberFunction())
          for (const FunctionDecl *Each : Pattern->redecls())
            if (Each->isDefaulted())
              Definition = Each;
      const bool Defaulted = Method->isImplicit() ||
                             Method->isExplicitlyDefaulted() ||
                             (Definition && Definition->isDefaulted());
      if (!Defaulted)
        continue;
      Report(Method->isImplicit() ? Record->getLocation()
                                  : (Definition && Definition->isDefaulted()
                                         ? Definition->getLocation()
                                         : Method->getLocation()),
             Kind);
    }
    if (AnyDeclared)
      continue;
    const bool UserMove = Record->hasUserDeclaredMoveConstructor() ||
                          Record->hasUserDeclaredMoveAssignment();
    bool Implicit = false;
    switch (Kind) {
    case 0:
      Implicit = Record->needsImplicitCopyConstructor() && !UserMove &&
                 !Record->defaultedCopyConstructorIsDeleted();
      break;
    case 1:
      Implicit = Record->needsImplicitMoveConstructor() &&
                 !Record->defaultedMoveConstructorIsDeleted();
      break;
    case 2:
      Implicit = Record->needsImplicitCopyAssignment() &&
                 !implicitAssignmentDeleted(Record, false);
      break;
    case 3:
      Implicit = Record->needsImplicitMoveAssignment() &&
                 !implicitAssignmentDeleted(Record, true);
      break;
    }
    if (Implicit && !ReportedAtClass)
      Report(Record->getLocation(), Kind);
  }
}

void ActorPhaseCheck::checkEntriesOfDeclaration(const DeclaratorDecl *Declared,
                                                ASTContext &Context) {
  const FieldDecl *Of = entriesOfDeclaration(Declared);
  if (!Of)
    return;
  const SourceLocation Loc = Declared->getLocation();
  // The one question every credit asks too (entriesOfMisuse): a misuse
  // reported here credits nothing.
  switch (entriesOfMisuse(Declared, Context)) {
  case EEntriesOfMisuse::None:
  case EEntriesOfMisuse::Unresolved:
    return;
  // What credits nothing: a member that isn't declared to own its entries.
  case EEntriesOfMisuse::NotOwner:
    diag(Loc, "%0 is declared to hold entries of %1 (DMibActorEntriesOf), "
              "but %1 isn't declared to own entries (DMibActorEntries), so "
              "nothing is kept by it; declare %1 so, or remove the "
              "annotation")
        << Declared << Of;
    return;
  // A parameter names a member of the object its function is called on: of
  // one with an implicit object alone. (Of a result, reported where the
  // function is.)
  case EEntriesOfMisuse::NoImplicitObject:
    if (isa<ParmVarDecl>(Declared))
      diag(Loc, "%0 is declared to hold entries of %1 (DMibActorEntriesOf), "
                "but its function has no implicit object whose member %1 "
                "could be; annotate only a parameter of a non-static member "
                "function without an explicit object parameter")
          << Declared << Of;
    return;
  // A parameter that holds a collection by value has a copy, whose elements
  // are its own.
  case EEntriesOfMisuse::CollectionResult:
    diag(Loc, "%0 is declared to give entries of %1 (DMibActorEntriesOf), "
              "but its result is a collection, which is a misuse: a "
              "collection is annotated as a member only, so it credits "
              "nothing")
        << Declared << Of;
    return;
  case EEntriesOfMisuse::ByValue:
    diag(Loc, "%0 is declared to hold entries of %1 (DMibActorEntriesOf), "
              "but a parameter that takes a collection by value has a copy "
              "of its own; take it by reference")
        << Declared << Of;
    return;
  // A pointer or a reference to an entry, a collection of pointers to
  // entries, or one threaded through them that isn't itself declared to own
  // what it holds (S1).
  case EEntriesOfMisuse::Invalid:
  case EEntriesOfMisuse::Owns:
    diag(Loc, "%0 is declared to hold entries of %1 (DMibActorEntriesOf), "
              "but %select{its type neither points to an element of %1 nor "
              "holds pointers to them or is threaded through them|it holds "
              "elements of %1 by value, which are its own, not entries of "
              "%1}2")
        << Declared << Of
        << (entriesOfMisuse(Declared, Context) == EEntriesOfMisuse::Owns);
    return;
  // The pointer form on a collection with a const member that gives a
  // non-const slot (round 361).
  case EEntriesOfMisuse::ConstSlot: {
    const CXXMethodDecl *Slot = constSlotMember(
        Declared->getType().getNonReferenceType()->getAsCXXRecordDecl(),
        Of->getType(), Context);
    diag(Loc, "%0 is declared to hold entries of %1 (DMibActorEntriesOf), "
              "but its class has a const member function, %2, that gives a "
              "slot through which a pointer that isn't an entry can be put "
              "in, so it credits nothing; give a pointer to const from it "
              "(`T *const &`)")
        << Declared << Of << Slot;
    return;
  }
  // A pointer form of a member that loses entries in normal operation.
  case EEntriesOfMisuse::OwnerLoses:
    diag(Loc, "%0 is declared to hold entries of %1 (DMibActorEntriesOf), "
              "but %1 loses entries in normal operation, by the calls that "
              "added them (Owner), which leaves a pointer to one dangling, "
              "so it credits nothing; only an intrusive collection whose "
              "links unlink themselves can hold such entries")
        << Declared << Of;
    return;
  // The intrusive form only of a collection declared so (round 336).
  case EEntriesOfMisuse::NoLink:
    diag(Loc, "%0 is declared to hold entries of %1 (DMibActorEntriesOf) as "
              "an intrusive collection, but its class isn't declared "
              "DMibIntrusiveCollection, so it may own copies of its own; it "
              "credits nothing")
        << Declared << Of;
    return;
  }
}

void ActorPhaseCheck::checkEntryClearedDeclaration(const Decl *Declared,
                                                   ASTContext &Context) {
  const EEntryClearedMisuse Misuse = entryClearedMisuse(Declared, Context);
  if (Misuse == EEntryClearedMisuse::None)
    return;
  // Once, at the written declaration (of an instantiated member, its
  // pattern's).
  const Decl *Written = Declared;
  if (const auto *Field = dyn_cast<FieldDecl>(Declared))
    if (const FieldDecl *Pattern =
            Context.getInstantiatedFromUnnamedFieldDecl(
                const_cast<FieldDecl *>(Field)))
      Written = Pattern;
  if (const auto *Field = dyn_cast<FieldDecl>(Written);
      Field && isa<CXXRecordDecl>(Field->getParent()))
    if (const CXXRecordDecl *Pattern =
            cast<CXXRecordDecl>(Field->getParent())
                ->getTemplateInstantiationPattern())
      for (const FieldDecl *Each : Pattern->fields())
        if (Each->getDeclName() == Field->getDeclName())
          Written = Each;
  if (!WrittenMisuses.insert({Written->getCanonicalDecl(), 40}).second)
    return;
  const auto *Named = dyn_cast<NamedDecl>(Written);
  if (!Named)
    return;
  const StringRef Member = entryClearedName(Declared).value_or("");
  auto Report = [&](unsigned Why) {
    diag(Written->getLocation(),
             "%0 is declared to be cleared with the entry of '%1' it points to "
             "(%2), but %select{only a pointer member can be|it is a static "
             "data member, which no object holds|it is mutable, so a const "
             "member function can point it elsewhere unseen|it isn't a "
             "pointer (a reference can't be cleared)|its class declares no "
             "one non-static data member named so|its type doesn't point to "
             "an element of that member|it is also declared "
             "DMibActorEntriesOf or DMibStaticStorage, and a declaration has "
             "one meaning}3; it credits nothing")
        << Named << Member
        << flow::annotationName(flow::EAnnotation::ActorEntryCleared) << Why;
  };
  switch (Misuse) {
  case EEntryClearedMisuse::None:
    return;
  case EEntryClearedMisuse::NotMember:
    Report(0);
    return;
  case EEntryClearedMisuse::Static:
    Report(1);
    return;
  case EEntryClearedMisuse::Mutable:
    Report(2);
    return;
  case EEntryClearedMisuse::NotPointer:
    Report(3);
    return;
  case EEntryClearedMisuse::Unresolved:
    Report(4);
    return;
  case EEntryClearedMisuse::NotCollection:
    Report(5);
    return;
  case EEntryClearedMisuse::WithEntriesOf:
    Report(6);
    return;
  }
}

void ActorPhaseCheck::checkFlagHolderAssignment(const Expr *Assignment,
                                                const Expr *Target,
                                                ASTContext &Context,
                                                bool Pointee, bool Destroys) {
  if (unanswerable(Target))
    return;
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
  const QualType Type = Pointee && Target->getType()->isPointerType()
                            ? Target->getType()->getPointeeType()
                            : Target->getType().getNonReferenceType();
  // Assigning an object that holds an annotated collection replaces it, and
  // with it its entries.
  if (const auto *Member = dyn_cast<MemberExpr>(Target->IgnoreParenImpCasts());
      !Member || !walkedPhases(Member->getMemberDecl()))
  {
    llvm::SmallVector<const FieldDecl *, 4> Collections;
    heldCollections(Type, Collections);
    // What ends as a whole with everything it holds: the object destroyed;
    // what an owning pointer owns, which whatever is done with the pointer
    // (cleared, reset, assigned, swapped, given up) ends, keeps or hands over
    // whole.
    const auto *Record = Type->getAsCXXRecordDecl();
    const bool Owner = Record && Record->hasDefinition() &&
                       !ownedType(Record->getDefinition()).isNull();
    const QualType Whole = Destroys || Owner ? Type : QualType();
    for (const FieldDecl *Collection : Collections)
      checkChange(Assignment, Target, nullptr, Collection,
                  *walkedPhases(Collection), Context, /*Kept=*/false,
                  /*Receiver=*/nullptr, Whole);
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
  if (unanswerable(Use))
    return;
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
                            const FieldDecl *Field,
                            llvm::SmallPtrSetImpl<const VarDecl *> &Seen) {
  if (stackNearlyExhausted())
    return withStack([&] { return mayStillPointTo(E, Alias, Field, Seen); });
  if (!E || isa<LambdaExpr>(E))
    return false;
  if (const auto *Ref = dyn_cast<DeclRefExpr>(E)) {
    if (Ref->getDecl() == Alias)
      return true;
    // Also a copy of it kept before, `auto *pSaved = pItems`, each looked at
    // once (round 361: an any-search, bounded by what it has seen, not by a
    // depth whose cut-off said "no").
    if (const auto *Saved = dyn_cast<VarDecl>(Ref->getDecl());
        Saved && Saved->hasLocalStorage() && Saved->getInit() &&
        (Saved->getType()->isPointerType() ||
         Saved->getType()->isReferenceType()) &&
        Seen.insert(Saved).second)
      return mayStillPointTo(Saved->getInit(), Alias, Field, Seen);
    return false;
  }
  if (const auto *Member = dyn_cast<MemberExpr>(E);
      Member && Member->getMemberDecl() == Field)
    return true;
  return llvm::any_of(keptChildren(E), [&](const Stmt *Child) {
    return mayStillPointTo(Child, Alias, Field, Seen);
  });
}

static bool mayStillPointTo(const Stmt *E, const VarDecl *Alias,
                            const FieldDecl *Field) {
  llvm::SmallPtrSet<const VarDecl *, 8> Seen;
  return mayStillPointTo(E, Alias, Field, Seen);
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

/// The function whose body declares \p Variable, where its uses are: of a
/// local of a lambda, the lambda's call operator, of a generic lambda the
/// instantiation's, whose body holds the variable, not the outer function's,
/// which holds the generic lambda's pattern. \p Fallback where it is none, a
/// block's.
static const FunctionDecl *declaringFunction(const ValueDecl *Variable,
                                             const FunctionDecl *Fallback) {
  if (const auto *Function = dyn_cast_or_null<FunctionDecl>(
          Variable ? Variable->getParentFunctionOrMethod() : nullptr);
      Function && Function->getBody())
    return Function;
  return Fallback;
}

static bool derivesFrom(const CXXRecordDecl *Class, const CXXRecordDecl *Base);

/// The member initializer of a constructor whose initializer is \p Child,
/// where \p Parent, the parent the AST gives it, is that constructor.
static const CXXCtorInitializer *memberInitializerOf(const DynTypedNode &Parent,
                                                     const Expr *Child) {
  const auto *Constructor = Parent.get<CXXConstructorDecl>();
  if (!Constructor || !Child)
    return nullptr;
  for (const CXXCtorInitializer *Init : Constructor->inits())
    if (Init->getInit() &&
        Init->getInit()->IgnoreImplicit()->IgnoreParens() ==
            Child->IgnoreImplicit()->IgnoreParens())
      return Init;
  return nullptr;
}

/// Whether \p Record is the collection class \p Collection, or a class one of
/// them derives from, like `TCMap` of a `TCSet`.
static bool collectionClass(const CXXRecordDecl *Record,
                            const CXXRecordDecl *Collection) {
  if (!Record || !Collection)
    return false;
  return Record->getCanonicalDecl() == Collection->getCanonicalDecl() ||
         derivesFrom(Record, Collection) || derivesFrom(Collection, Record);
}

/// Whether \p Type is a reference or pointer through which the collection
/// class \p Collection can be changed.
static bool changeableCollection(QualType Type,
                                 const CXXRecordDecl *Collection) {
  if (!Type->isReferenceType() && !Type->isPointerType())
    return false;
  const QualType Pointee = Type->getPointeeType();
  return !Pointee.isConstQualified() &&
         collectionClass(Pointee->getAsCXXRecordDecl(), Collection);
}

/// Whether an object of \p Type is a view of the collection class
/// \p Collection: it holds, in itself, the members it holds by value or its
/// bases, a reference or pointer through which the collection can be changed,
/// like the `TCMap &mp_Map` of `TCMap::CEntries`, or an iterator's pointer.
static bool viewOf(QualType Type, const CXXRecordDecl *Collection) {
  llvm::SmallVector<QualType, 8> Work{
      QualType(Type.getNonReferenceType()->getBaseElementTypeUnsafe(), 0)};
  llvm::SmallPtrSet<const CXXRecordDecl *, 16> Visited;
  while (!Work.empty()) {
    const auto *Record = Work.pop_back_val()->getAsCXXRecordDecl();
    if (!Record || !Record->hasDefinition() ||
        !Visited.insert(Record->getDefinition()).second)
      continue;
    Record = Record->getDefinition();
    // The collection itself by value isn't a view of it, but a copy.
    if (collectionClass(Record, Collection))
      continue;
    for (const FieldDecl *Member : Record->fields()) {
      const QualType Held = Member->getType();
      if (changeableCollection(Held, Collection))
        return true;
      if (!Held->isReferenceType() && !Held->isPointerType())
        Work.push_back(QualType(Held->getBaseElementTypeUnsafe(), 0));
    }
    for (const CXXBaseSpecifier &Base : Record->bases())
      Work.push_back(Base.getType());
  }
  return false;
}

/// Whether \p Type is a class that the collection class \p Collection holds
/// by value, in a member, a member of one, or a base: a part of it.
static bool heldPart(QualType Type, const CXXRecordDecl *Collection) {
  const auto *Target = Type->getAsCXXRecordDecl();
  if (!Target)
    return false;
  llvm::SmallVector<const CXXRecordDecl *, 8> Work{Collection};
  llvm::SmallPtrSet<const CXXRecordDecl *, 16> Visited;
  while (!Work.empty()) {
    const CXXRecordDecl *Record = Work.pop_back_val();
    if (!Record || !Record->hasDefinition() ||
        !Visited.insert(Record->getDefinition()).second)
      continue;
    Record = Record->getDefinition();
    for (const FieldDecl *Member : Record->fields()) {
      const QualType Held = Member->getType();
      if (Held->isReferenceType() || Held->isPointerType())
        continue;
      const auto *Part = Held->getBaseElementTypeUnsafe()->getAsCXXRecordDecl();
      if (!Part)
        continue;
      if (Part->getCanonicalDecl() == Target->getCanonicalDecl())
        return true;
      Work.push_back(Part);
    }
    for (const CXXBaseSpecifier &Base : Record->bases())
      if (const CXXRecordDecl *Inherited = Base.getType()->getAsCXXRecordDecl())
        Work.push_back(Inherited);
  }
  return false;
}

namespace {
/// What the result of a member function of a collection is to it.
enum class EResultKind {
  /// The collection itself, by a reference or pointer that can change it.
  Collection,
  /// A view of it (viewOf), by value or by reference.
  View,
  /// What can refer to it but isn't followed: a pointer to a view.
  Unfollowed,
  /// What can't refer to it.
  Other
};
} // namespace

/// What the result of \p Function is to the collection class \p Collection.
static EResultKind resultKindOf(const FunctionDecl *Function,
                                const CXXRecordDecl *Collection) {
  const QualType Result = Function->getReturnType();
  if (Result->isDependentType() || Result->isUndeducedType())
    return EResultKind::Unfollowed;
  if (changeableCollection(Result, Collection))
    return EResultKind::Collection;
  // A pointer to a view, or a reference or pointer through which a part of
  // it can be changed, a member it holds by value (heldPart).
  if ((Result->isPointerType() &&
       viewOf(Result->getPointeeType(), Collection)) ||
      ((Result->isPointerType() || Result->isReferenceType()) &&
       !Result->getPointeeType().isConstQualified() &&
       heldPart(Result->getPointeeType(), Collection)))
    return EResultKind::Unfollowed;
  if (Result->isPointerType())
    return EResultKind::Other;
  return viewOf(Result, Collection) ? EResultKind::View : EResultKind::Other;
}

namespace {
/// What provenHarmless proves of a body, from the best to the worst.
enum class EHarmless {
  /// Neither removes nor gives away.
  Harmless,
  /// Removes (a removing name, an assignment, a move or the destructor of
  /// self or a part of it), and gives nothing away.
  Removes,
  /// Gives self away where nothing follows it, or does what isn't on the
  /// list.
  Unproven
};

EHarmless worse(EHarmless Left, EHarmless Right) {
  return static_cast<int>(Left) > static_cast<int>(Right) ? Left : Right;
}
} // namespace

static EHarmless provenHarmless(const FunctionDecl *Function, int Self,
                                bool Whole, const CXXRecordDecl *Collection,
                                llvm::ArrayRef<StringRef> Removing);

namespace {
/// Of provenHarmless: a function, its self (-1 for `this`, else the index of
/// a parameter), whether self is the whole collection, the collection class
/// and the removing names.
using CHarmlessKey =
    std::tuple<const Decl *, int, int, const Decl *, const StringRef *>;
/// Of provenHarmless: what is decided, what is being decided, and what was
/// proven while something was assumed, which is kept only once what was
/// assumed is proven too.
struct CHarmless {
  llvm::DenseMap<CHarmlessKey, EHarmless> Decided;
  llvm::DenseSet<CHarmlessKey> Deciding;
  llvm::SmallVector<std::pair<CHarmlessKey, EHarmless>, 16> Pending;
};
} // namespace

/// What the body of \p Function, whose self is `this` (\p Self -1) or its
/// parameter \p Self, does with the collection \p Collection: self is the
/// collection itself, or a view of it (\p Whole), or one of its parts, the
/// members it holds by value (the walk of callsOwnMethod, extended).
///
/// The collection itself, or a view, is followed strictly. Each use is one of
/// the closed list: a read of a value; a write of a value of its own (a count,
/// a link); a call on it of a member function that is const and not of a
/// view, or itself proven; a comparison; given by reference to const or
/// copied (not a view); given by a non-const reference or pointer to a
/// function whose body is proven the same with that parameter as self; a
/// local reference or pointer to it, whose uses are its uses; a member it
/// holds by value, a part; a reference or pointer member to the collection,
/// which is the collection. Anything else (returned, stored, captured, given
/// to what has no body, an operand of another kind) is Unproven.
///
/// A part is the collection's own implementation, which keeps pointers among
/// its parts and the nodes it links: it is followed for what removes, a
/// removing name called on it, an assignment, a move or a destruction of it,
/// given to `delete`; a call on it of a member function, or given to a
/// function by a non-const reference or pointer, is the same question of that
/// function's body, and Unproven where there is none. Its other uses are
/// harmless.
///
/// Through a pointer or reference to the collection reached from a part, the
/// collection itself again.
static EHarmless provenHarmlessUncached(const FunctionDecl *Function, int Self,
                                        bool Whole,
                                        const CXXRecordDecl *Collection,
                                        llvm::ArrayRef<StringRef> Removing) {
  const FunctionDecl *Definition = nullptr;
  if (!Function->hasBody(Definition) || !Definition ||
      !Definition->getBody() || Definition->isDependentContext())
    return EHarmless::Unproven;
  ASTContext &Context = Definition->getASTContext();
  const ParmVarDecl *SelfParameter = nullptr;
  if (Self >= 0) {
    if (static_cast<unsigned>(Self) >= Definition->getNumParams())
      return EHarmless::Unproven;
    SelfParameter = Definition->getParamDecl(Self);
  }
  // Where self is named: `this`, or the parameter, and the locals bound to
  // it, each with what names it.
  llvm::SmallVector<const Expr *, 32> This;
  llvm::DenseMap<const ValueDecl *, llvm::SmallVector<const Expr *, 4>> Named;
  int Steps = 0;
  TCRecursive<void(const Stmt *)> Collect = [&](const Stmt *S) {
    if (!S || ++Steps > 65536)
      return;
    if (isa<CXXThisExpr>(S))
      This.push_back(cast<Expr>(S));
    else if (const auto *Ref = dyn_cast<DeclRefExpr>(S))
      Named[Ref->getDecl()].push_back(Ref);
    // Not in what never runs, `if constexpr (false) f_Clear();`.
    for (const Stmt *Child : evaluatedChildren(S, Context))
      Collect(Child);
  };
  Collect(Definition->getBody());
  if (const auto *Constructor = dyn_cast<CXXConstructorDecl>(Definition))
    for (const CXXCtorInitializer *Init : Constructor->inits())
      if (Init->isWritten())
        Collect(Init->getInit());
  if (Steps > 65536)
    return EHarmless::Unproven;
  // Each root with whether it names the whole collection.
  llvm::SmallVector<std::pair<const Expr *, bool>, 32> Roots;
  llvm::SmallPtrSet<const ValueDecl *, 8> SelfVariables;
  auto AddVariable = [&](const ValueDecl *Variable, bool WholeVariable) {
    if (!SelfVariables.insert(Variable).second)
      return;
    if (const auto It = Named.find(Variable); It != Named.end())
      for (const Expr *Ref : It->second)
        Roots.push_back({Ref, WholeVariable});
  };
  if (SelfParameter)
    AddVariable(SelfParameter, Whole);
  else
    for (const Expr *Ref : This)
      Roots.push_back({Ref, Whole});

  auto Proven = [](bool Harmless) {
    return Harmless ? EHarmless::Harmless : EHarmless::Unproven;
  };
  // A call of \p Method on self (\p Object, a pointer to it with \p Pointer).
  auto HarmlessCall = [&](const CXXMethodDecl *Method, const Expr *Object,
                          bool Pointer, bool OfWhole) {
    if (!Method)
      return EHarmless::Unproven;
    if (isa<CXXDestructorDecl>(Method) ||
        Method->getOverloadedOperator() == OO_Equal ||
        (Method->getIdentifier() &&
         matchesNamePattern(identifierTextOf(Method), Removing)))
      return EHarmless::Removes;
    if (Method->isVirtual() && !Method->hasAttr<FinalAttr>() &&
        !Method->getParent()->hasAttr<FinalAttr>())
      return EHarmless::Unproven;
    // Declared harmless, verified where its body is seen.
    if (declaredRemovesNoEntries(Method, Removing))
      return EHarmless::Harmless;
    const QualType ObjectType =
        Pointer ? Object->getType()->getPointeeType() : Object->getType();
    if (hasConstObject(Method) && !viewOf(ObjectType, Collection))
      return EHarmless::Harmless;
    return provenHarmless(Method, -1, OfWhole, Collection, Removing);
  };
  // Self (\p Pointer: a pointer to it) given as the parameter \p iParameter
  // of \p Callee.
  auto HarmlessArgument = [&](const FunctionDecl *Callee, unsigned iParameter,
                              const Expr *Given, bool Pointer, bool OfWhole) {
    if (!Callee || iParameter >= Callee->getNumParams())
      return EHarmless::Unproven;
    const QualType Type = Callee->getParamDecl(iParameter)->getType();
    if (Type->isLValueReferenceType() &&
        Type.getNonReferenceType().isConstQualified())
      return Proven(!viewOf(Given->getType(), Collection));
    if (Type->isPointerType() && Pointer && pointsToConst(Type))
      return Proven(!viewOf(Type->getPointeeType(), Collection));
    if (Type->isReferenceType() || (Type->isPointerType() && Pointer))
      return provenHarmless(Callee, static_cast<int>(iParameter), OfWhole,
                            Collection, Removing);
    return EHarmless::Unproven;
  };

  // The use \p Root of self: up through what is still self, to what is done
  // with it.
  auto Classify = [&](const Expr *Root, bool OfWhole) -> EHarmless {
    const Expr *Child = Root;
    // Whether Child's value is a pointer to self.
    bool Pointer = isa<CXXThisExpr>(Root);
    const auto *RootVariable =
        isa<DeclRefExpr>(Root)
            ? dyn_cast<VarDecl>(cast<DeclRefExpr>(Root)->getDecl())
            : nullptr;
    // What a part does that isn't a removal is its own implementation's.
    const EHarmless Otherwise = EHarmless::Unproven;
    auto Kept = [&]() { return OfWhole ? Otherwise : EHarmless::Harmless; };
    for (int Level = 0; Level < 256; ++Level) {
      const auto Parents =
          instantiatedParents(DynTypedNode::create(*Child), Context);
      if (Parents.empty())
        return Kept();
      const DynTypedNode &Parent = Parents[0];
      if (Parent.get<ParenExpr>() || Parent.get<MaterializeTemporaryExpr>() ||
          Parent.get<CXXBindTemporaryExpr>() || Parent.get<FullExpr>()) {
        Child = Parent.get<Expr>();
        continue;
      }
      if (const auto *Cast = Parent.get<ImplicitCastExpr>()) {
        switch (Cast->getCastKind()) {
        case CK_NoOp:
        case CK_DerivedToBase:
        case CK_UncheckedDerivedToBase:
        case CK_BaseToDerived:
          Child = Cast;
          continue;
        case CK_ArrayToPointerDecay:
          Child = Cast;
          Pointer = true;
          continue;
        case CK_LValueToRValue:
          // A pointer to self read: the variable that is one, or a member
          // pointing to the collection, which is the collection again.
          if (Child == Root && RootVariable &&
              RootVariable->getType()->isPointerType()) {
            Child = Cast;
            Pointer = true;
            continue;
          }
          if (changeableCollection(Child->getType(), Collection)) {
            Child = Cast;
            Pointer = true;
            OfWhole = true;
            continue;
          }
          // A value read.
          return EHarmless::Harmless;
        case CK_ToVoid:
        case CK_PointerToBoolean:
          return EHarmless::Harmless;
        default:
          return Kept();
        }
      }
      if (const auto *Cast = Parent.get<ExplicitCastExpr>()) {
        if (Cast->getCastKind() == CK_ToVoid)
          return EHarmless::Harmless;
        Child = Cast;
        Pointer = Cast->getType()->isPointerType();
        continue;
      }
      if (const auto *Member = Parent.get<MemberExpr>()) {
        const ValueDecl *Named = Member->getMemberDecl();
        if (const auto *Part = dyn_cast<FieldDecl>(Named)) {
          // What a reference member refers to is self only when it is the
          // collection, which is then the whole again.
          if (Part->getType()->isReferenceType()) {
            if (!changeableCollection(Part->getType(), Collection))
              return EHarmless::Harmless;
            OfWhole = true;
          } else
            OfWhole = false;
          Child = Member;
          Pointer = false;
          continue;
        }
        if (const auto *Method = dyn_cast<CXXMethodDecl>(Named)) {
          // A static one, called through it, only evaluates it.
          if (Method->isStatic())
            return EHarmless::Harmless;
          const auto Calls =
              instantiatedParents(DynTypedNode::create(*Member), Context);
          const auto *Call = Calls.empty() ? nullptr : Calls[0].get<CallExpr>();
          if (!Call || Call->getCallee()->IgnoreParens() != Member)
            return Kept();
          // What it gives back is its own value, judged by the proof of the
          // function (a part returned by reference isn't proven).
          return HarmlessCall(Method, Child, Member->isArrow(), OfWhole);
        }
        // A static member or an enumerator, not of the object.
        return EHarmless::Harmless;
      }
      if (const auto *Unary = Parent.get<UnaryOperator>()) {
        switch (Unary->getOpcode()) {
        case UO_AddrOf:
          Child = Unary;
          Pointer = true;
          continue;
        case UO_Deref:
          if (!Pointer)
            return EHarmless::Harmless;
          Child = Unary;
          Pointer = false;
          continue;
        default:
          // An increment of a value of its own, or an operator on a value.
          return EHarmless::Harmless;
        }
      }
      if (const auto *Subscript = Parent.get<ArraySubscriptExpr>()) {
        if (Subscript->getBase()->IgnoreParenImpCasts() !=
            Child->IgnoreParenImpCasts())
          return EHarmless::Harmless;
        Child = Subscript;
        Pointer = false;
        continue;
      }
      if (const auto *Binary = Parent.get<BinaryOperator>()) {
        if (Binary->isAssignmentOp())
          return Binary->getLHS()->IgnoreParenImpCasts() ==
                         Child->IgnoreParenImpCasts()
                     ? EHarmless::Harmless
                     : Kept();
        if (Binary->isComparisonOp() || Binary->isLogicalOp())
          return EHarmless::Harmless;
        if (Binary->getOpcode() == BO_Comma) {
          if (Binary->getLHS()->IgnoreParenImpCasts() ==
              Child->IgnoreParenImpCasts())
            return EHarmless::Harmless;
          Child = Binary;
          continue;
        }
        if (Binary->isAdditiveOp() && Pointer) {
          Child = Binary;
          continue;
        }
        return Kept();
      }
      if (const auto *Call = Parent.get<CallExpr>()) {
        const FunctionDecl *Callee = Call->getDirectCallee();
        // Moved or forwarded, it is given back.
        if (Call->getNumArgs() == 1 && Callee && Callee->getIdentifier() &&
            isMoveOrForwardFunction(identifierTextOf(Callee))) {
          Child = Call;
          continue;
        }
        const unsigned Offset = argumentShift(Call, Callee);
        for (unsigned iArgument = 0; iArgument < Call->getNumArgs();
             ++iArgument) {
          if (Call->getArg(iArgument) != Child)
            continue;
          // The object of a member operator, or the explicit object.
          if (iArgument < Offset)
            return HarmlessCall(dyn_cast_or_null<CXXMethodDecl>(Callee), Child,
                                false, OfWhole);
          return HarmlessArgument(Callee, iArgument - Offset, Child, Pointer,
                                  OfWhole);
        }
        return Kept();
      }
      if (const auto *Construct = Parent.get<CXXConstructExpr>()) {
        const CXXConstructorDecl *Constructor = Construct->getConstructor();
        for (unsigned iArgument = 0; iArgument < Construct->getNumArgs();
             ++iArgument) {
          if (Construct->getArg(iArgument) != Child)
            continue;
          // Copied, not a view; moved from, which takes what it holds.
          if (Constructor->isCopyConstructor())
            return Proven(!viewOf(Child->getType(), Collection));
          if (Constructor->isMoveConstructor())
            return EHarmless::Removes;
          return HarmlessArgument(Constructor, iArgument, Child, Pointer,
                                  OfWhole);
        }
        return Kept();
      }
      if (const auto *Variable = Parent.get<VarDecl>()) {
        const QualType Type = Variable->getType();
        if (!Type->isReferenceType() && !Type->isPointerType())
          return Kept();
        if (!pointsToConst(Type))
          AddVariable(Variable, OfWhole);
        return EHarmless::Harmless;
      }
      // Given to `delete`, or made again where it is.
      if (Parent.get<CXXDeleteExpr>() || Parent.get<CXXNewExpr>())
        return EHarmless::Removes;
      if (Parent.get<ReturnStmt>()) {
        const QualType Result = Definition->getReturnType();
        return (Result->isReferenceType() || Result->isPointerType()) &&
                       pointsToConst(Result) &&
                       !viewOf(Result->getPointeeType(), Collection)
                   ? EHarmless::Harmless
                   : Kept();
      }
      if (const auto *Init = Parent.get<CXXCtorInitializer>()) {
        const FieldDecl *Initialized = Init->getMember();
        return Initialized &&
                       (Initialized->getType()->isReferenceType() ||
                        Initialized->getType()->isPointerType()) &&
                       pointsToConst(Initialized->getType()) &&
                       !viewOf(Initialized->getType()->getPointeeType(),
                               Collection)
                   ? EHarmless::Harmless
                   : Kept();
      }
      // A statement that only evaluates it, like a condition.
      if (Parent.get<Stmt>() && !Parent.get<Expr>())
        return EHarmless::Harmless;
      // Captured, a conditional, a list: kept where nothing follows it.
      return Kept();
    }
    return Kept();
  };
  EHarmless Result = EHarmless::Harmless;
  for (size_t iRoot = 0; iRoot < Roots.size(); ++iRoot) {
    Result = worse(Result, Classify(Roots[iRoot].first, Roots[iRoot].second));
    if (Result == EHarmless::Unproven) {
      break;
    }
  }
  return Result;
}

static EHarmless provenHarmless(const FunctionDecl *Function, int Self,
                                bool Whole, const CXXRecordDecl *Collection,
                                llvm::ArrayRef<StringRef> Removing) {
  if (!Function || !Collection)
    return EHarmless::Unproven;
  if (stackNearlyExhausted())
    return withStack([&] {
      return provenHarmless(Function, Self, Whole, Collection, Removing);
    });
  CHarmless &State = astCache<CHarmless>(Function->getASTContext());
  const CHarmlessKey Key{Function->getCanonicalDecl(), Self, Whole ? 1 : 0,
                         Collection->getCanonicalDecl(), Removing.data()};
  if (const auto It = State.Decided.find(Key); It != State.Decided.end())
    return It->second;
  // A function that reaches itself back adds nothing while it is decided: a
  // removal or a giving away is somewhere in a body of the cycle, which is
  // walked.
  if (State.Deciding.contains(Key))
    return EHarmless::Harmless;
  State.Deciding.insert(Key);
  const size_t PendingBefore = State.Pending.size();
  const EHarmless Proven =
      provenHarmlessUncached(Function, Self, Whole, Collection, Removing);
  State.Deciding.erase(Key);
  if (Proven == EHarmless::Unproven) {
    // What was decided assuming this is harmless is not decided.
    State.Pending.resize(PendingBefore);
    State.Decided[Key] = Proven;
    return Proven;
  }
  if (State.Deciding.empty()) {
    for (const auto &[Each, Decided] : State.Pending)
      State.Decided[Each] = Decided;
    State.Pending.clear();
    State.Decided[Key] = Proven;
  } else
    State.Pending.push_back({Key, Proven});
  return Proven;
}

void ActorPhaseCheck::verifyRemovesNoEntries(const FunctionDecl *Function) {
  if (!statedAnnotation(Function, std::nullopt, AnnotationRemovesNoEntries) ||
      removesNoEntriesMisuse(Function, RemovingMethodList) !=
          ERemovesNoEntriesMisuse::None ||
      Function->isDependentContext())
    return;
  const auto *Method = cast<CXXMethodDecl>(Function);
  // The same proof as of a call that sees the body (provenHarmless), of its
  // object as the whole collection of its class.
  const EHarmless Proven = provenHarmless(Method, -1, /*Whole=*/true,
                                          Method->getParent(),
                                          RemovingMethodList);
  if (Proven == EHarmless::Harmless)
    return;
  const FunctionDecl *Written = Function->getTemplateInstantiationPattern()
                                    ? Function->getTemplateInstantiationPattern()
                                    : Function;
  if (!WrittenMisuses.insert({Written->getCanonicalDecl(), 35}).second)
    return;
  diag(Written->getLocation(),
       "%0 is declared to remove no entry of its object and to give no "
       "non-const view of it away (%1), but its body %select{removes from it "
       "(a removing member function called on it or on a part of it, an "
       "assignment, a move or a destruction of it or of a part)|can't be "
       "proven not to: it gives the object, a part of it or a view of it "
       "away where the check can't follow it, or uses it in a way the closed "
       "list doesn't decide}2; change the body, or remove the annotation")
      << Written << RemovesNoEntriesMacro
      << (Proven == EHarmless::Removes ? 0 : 1);
}

/// Whether \p Member, a data member of a collection named from outside it,
/// is only read: through the members it holds by value and parentheses, its
/// value loaded, bound to a reference to const, a const member function
/// called on it, or of a const type. Anything else (assigned, incremented,
/// its address taken, given by a non-const reference) can change it.
static bool readOnlyUse(const MemberExpr *Member, ASTContext &Context) {
  const Expr *Child = Member;
  for (int Level = 0; Level < 64; ++Level) {
    if (Child->getType().isConstQualified())
      return true;
    const auto Parents = instantiatedParents(DynTypedNode::create(*Child), Context);
    if (Parents.empty())
      return false;
    const DynTypedNode &Parent = Parents[0];
    if (const auto *Paren = Parent.get<ParenExpr>()) {
      Child = Paren;
      continue;
    }
    if (const auto *Inner = Parent.get<MemberExpr>()) {
      if (!Inner->isArrow() && isa<FieldDecl>(Inner->getMemberDecl())) {
        Child = Inner;
        continue;
      }
      // A const member function called on it.
      const auto *Method = dyn_cast<CXXMethodDecl>(Inner->getMemberDecl());
      return Method && !Inner->isArrow() && hasConstObject(Method);
    }
    if (const auto *Cast = Parent.get<ImplicitCastExpr>())
      return Cast->getCastKind() == CK_LValueToRValue ||
             (Cast->getCastKind() == CK_NoOp &&
              Cast->getType().isConstQualified());
    if (const auto *Variable = Parent.get<VarDecl>())
      return Variable->getType()->isReferenceType() &&
             Variable->getType().getNonReferenceType().isConstQualified();
    return false;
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
    // Of a collection that can move its elements (movesElements).
    if (movesElements(Method, Field, Context)) {
      checkChange(Change, Object, nullptr, Field, Phases, Context);
      return;
    }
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
    // `operator[]` and `operator()` are lookups.
    if (Method->getOverloadedOperator() != OO_None)
      return;
    // Also one that calls one of its object that does, `f_GetArray(_Len)` of
    // `f_SetLen(_Len); return f_GetArray();`, also deeper.
    if (Method->getIdentifier() &&
        callsOwnMethod(Method, RemovingMethodList)) {
      checkChange(Change, Object,
                  Call && Call->getNumArgs() > 0 ? Call->getArg(0) : nullptr,
                  Field, Phases, Context);
      return;
    }
    // The rest by the closed list: iterator-making, a view of it, itself,
    // proven harmless, or reported.
    classifyCall(Method, Call, Named, /*OnView=*/false, Field, Phases, Context,
                 Object, Depth);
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
    // One of its own data members, named from outside its member functions,
    // `mp_List.mp_pFirst = nullptr`: its implementation, changed where it
    // isn't only read (readOnlyUse).
    else if (const auto *Data = dyn_cast<FieldDecl>(Member->getMemberDecl());
             Data && !readOnlyUse(Member, Context))
      checkChange(Member, Object, nullptr, Field, Phases, Context);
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
         !hasConstObject(Method)) ||
        // Adding to one that can move its elements (movesElements).
        movesElements(Method, Field, Context))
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
      checkChange(Parent.get<Expr>(), Object, nullptr, Field, Phases, Context,
                  /*Kept=*/true);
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
    const FunctionDecl *Enclosing = declaringFunction(Array, enclosingPhaseFunction(Use, Context));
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
            checkChange(Child, Object, nullptr, Field, Phases, Context,
                        /*Kept=*/true);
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
          checkChange(Child, Object, nullptr, Field, Phases, Context,
                      /*Kept=*/true);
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
      // Kept by the object it makes, which can outlive where it is made.
      if ((Type->isReferenceType() &&
           !Type.getNonReferenceType().isConstQualified()) ||
          (Type->isPointerType() && !pointsToConst(Type) &&
           Child->getType()->isPointerType()))
        checkChange(Construct, Object, nullptr, Field, Phases, Context,
                    /*Kept=*/true);
    }
    return;
  }
  // Bound to a non-const reference member, by a constructor's member
  // initializer, `mr_Items(mp_Items)`, or a default member initializer,
  // `TCMap<int, int> &mr_Items = mp_Items;`: kept where it outlives the
  // constructor.
  {
    const ValueDecl *Member = nullptr;
    if (const auto *Init = memberInitializerOf(Parent, Child))
      Member = Init->getMember();
    else
      Member = Parent.get<FieldDecl>();
    if (Member) {
      if (Member->getType()->isReferenceType() &&
          !Member->getType().getNonReferenceType().isConstQualified())
        checkChange(Use, Object, nullptr, Field, Phases, Context,
                    /*Kept=*/true, Member);
      return;
    }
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
      const auto *Receiver =
          dyn_cast<MemberExpr>(Binary->getLHS()->IgnoreParenImpCasts());
      checkChange(Binary, Object, nullptr, Field, Phases, Context,
                  /*Kept=*/true,
                  Receiver ? Receiver->getMemberDecl() : nullptr);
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
      // Given to a function, a change where it is given; anywhere else, a
      // member, a member's initializer, an object it makes, kept.
      const ValueDecl *Receiver = nullptr;
      if (const auto *Init = memberInitializerOf(AddressParent, AddressChild))
        Receiver = Init->getMember();
      else if (const auto *Initialized = AddressParent.get<FieldDecl>())
        Receiver = Initialized;
      else if (const auto *Assign = AddressParent.get<BinaryOperator>())
        if (const auto *Target =
                dyn_cast<MemberExpr>(Assign->getLHS()->IgnoreParenImpCasts()))
          Receiver = Target->getMemberDecl();
      const auto *Given = AddressParent.get<CallExpr>();
      checkChange(Unary, Object, nullptr, Field, Phases, Context,
                  /*Kept=*/!Given || isa<CXXOperatorCallExpr>(Given),
                  Receiver);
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
  const FunctionDecl *Enclosing = declaringFunction(Alias, enclosingPhaseFunction(Use, Context));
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
      declaringFunction(Iterator, Start ? enclosingPhaseFunction(Start, Context) : nullptr);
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

void ActorPhaseCheck::classifyCall(const CXXMethodDecl *Method,
                                   CMemberCall Call, const Expr *Named,
                                   bool OnView, const FieldDecl *Field,
                                   unsigned Phases, ASTContext &Context,
                                   const Expr *Object, int Depth) {
  const Expr *Site = Call ? static_cast<const Expr *>(Call.call()) : Named;
  const bool Removing =
      Method->getIdentifier() &&
      matchesNamePattern(identifierTextOf(Method), RemovingMethodList);
  if (Removing || (OnView && Method->getIdentifier() &&
                   callsOwnMethod(Method, RemovingMethodList))) {
    checkChange(Site, Object, nullptr, Field, Phases, Context);
    return;
  }
  if (Method->getIdentifier() &&
      matchesNamePattern(identifierTextOf(Method), IteratorMethodList)) {
    if (Call)
      checkIterator(Call, Field, Phases, Context, Object, 0);
    else
      reportGivenAway(Site, Field, Method, Context);
    return;
  }
  // The class whose object the function is called on (a view's class) or a
  // class the collection derives from, which the collection is.
  const CXXRecordDecl *Collection =
      Field->getType()->getBaseElementTypeUnsafe()->getAsCXXRecordDecl();
  if (!Collection)
    return;
  // Of a view, ending it doesn't change the collection.
  if (OnView && isa<CXXDestructorDecl>(Method))
    return;
  switch (resultKindOf(Method, Collection)) {
  case EResultKind::Collection:
    if (Call)
      checkEntriesUse(Call, Field, Phases, Context, Depth + 1, Object);
    else
      reportGivenAway(Site, Field, Method, Context);
    return;
  case EResultKind::View:
    if (Call)
      checkView(Call, Field, Phases, Context, Object, Depth + 1);
    else
      reportGivenAway(Site, Field, Method, Context);
    return;
  case EResultKind::Unfollowed:
    reportGivenAway(Site, Field, Method, Context);
    return;
  case EResultKind::Other:
    // Given a callable, like its own visitors `f_ForEach`, which can remove
    // through what it is given, between or after the calls; or virtual,
    // whose overrider the body doesn't show.
    if ((Method->isVirtual() && !Method->hasAttr<FinalAttr>() &&
         !Method->getParent()->hasAttr<FinalAttr>()) ||
        (Call && llvm::any_of(Call->arguments(), [](const Expr *Argument) {
           const QualType Type = Argument->getType().getNonReferenceType();
           if (Type->isFunctionPointerType() || Type->isFunctionType() ||
               Type->isMemberFunctionPointerType())
             return true;
           const CXXRecordDecl *Record = Type->getAsCXXRecordDecl();
           return Record && Record->hasDefinition() &&
                  (Record->isLambda() ||
                   llvm::any_of(Record->getDefinition()->methods(),
                                [](const CXXMethodDecl *Each) {
                                  return Each->getOverloadedOperator() ==
                                         OO_Call;
                                }));
         }))) {
      reportGivenAway(Site, Field, Method, Context);
      return;
    }
    // Declared harmless (DMibRemovesNoEntries), also where no body is seen:
    // its body is verified where it is (verifyRemovesNoEntries).
    if (declaredRemovesNoEntries(Method, RemovingMethodList))
      return;
    switch (provenHarmless(Method, -1, /*Whole=*/true, Collection,
                           RemovingMethodList)) {
    case EHarmless::Harmless:
      return;
    case EHarmless::Removes:
      checkChange(Site, Object, nullptr, Field, Phases, Context);
      return;
    case EHarmless::Unproven:
      reportGivenAway(Site, Field, Method, Context);
      return;
    }
    return;
  }
}

/// Whether \p Cast is given, through parentheses and casts, as the address
/// of a call that writes the bytes of what it is given or makes an object
/// there (the "placement" matcher's list), which reports it where it is
/// called.
static bool givenToPlacement(const Expr *Cast, ASTContext &Context) {
  const Expr *Child = Cast;
  for (int Level = 0; Level < 16; ++Level) {
    const auto Parents = instantiatedParents(DynTypedNode::create(*Child), Context);
    if (Parents.empty())
      return false;
    if (const auto *Outer = Parents[0].get<Expr>();
        Outer && isa<ParenExpr, CastExpr>(Outer)) {
      Child = Outer;
      continue;
    }
    if (const auto *New = Parents[0].get<CXXNewExpr>())
      return New->getNumPlacementArgs() >= 1 && New->getPlacementArg(0) == Child;
    const auto *Call = Parents[0].get<CallExpr>();
    const FunctionDecl *Callee = Call ? Call->getDirectCallee() : nullptr;
    if (!Callee || Call->getNumArgs() == 0 || Call->getArg(0) != Child)
      return false;
    const std::string Name = Callee->getQualifiedNameAsString();
    return llvm::is_contained(
        {StringRef("std::construct_at"), StringRef("std::destroy_at"),
         StringRef("memset"), StringRef("memcpy"), StringRef("memmove"),
         StringRef("bzero"), StringRef("__builtin_memset"),
         StringRef("__builtin_memcpy"), StringRef("__builtin_memmove")},
        StringRef(Name)) ||
        (Callee->getIdentifier() &&
         llvm::is_contained({StringRef("fg_MemClear"), StringRef("fg_MemCopy"),
                             StringRef("fg_MemMove")},
                            Callee->getName()));
  }
  return false;
}

void ActorPhaseCheck::checkRepresentationCast(const CastExpr *Cast,
                                              ASTContext &Context) {
  if (!runsWhereItIs(Cast, Context))
    return;
  const QualType To = Cast->getType();
  // Through a pointer to const it can't write.
  if (To->isPointerType() && To->getPointeeType().isConstQualified())
    return;
  // Of the address of an object, `&mp_State`, or the actor's, `this`; the
  // innermost cast of a chain, `static_cast<char *>(static_cast<void *>(
  // &mp_State))`, is the one formed here.
  const Expr *Operand = Cast->getSubExpr()->IgnoreParens();
  const Expr *Object = nullptr;
  QualType Held;
  if (const auto *Address = dyn_cast<UnaryOperator>(Operand);
      Address && Address->getOpcode() == UO_AddrOf) {
    Object = Address->getSubExpr();
    Held = Object->getType();
  } else if (isa<CXXThisExpr>(Operand)) {
    Object = Operand;
    Held = Operand->getType()->getPointeeType();
  } else
    return;
  const CXXRecordDecl *From = Held->getAsCXXRecordDecl();
  if (!From || !From->hasDefinition())
    return;
  // The same object seen as a class it derives from or that derives from it,
  // which the walk follows.
  if (To->isPointerType())
    if (const CXXRecordDecl *Into = To->getPointeeType()->getAsCXXRecordDecl();
        Into && (Into->getCanonicalDecl() == From->getCanonicalDecl() ||
                 derivesFrom(Into, From) || derivesFrom(From, Into)))
      return;
  // Given to what writes its bytes or makes an object there, reported where
  // it is called.
  if (givenToPlacement(Cast, Context))
    return;
  llvm::SmallVector<const FieldDecl *, 4> Collections;
  heldCollections(Held, Collections);
  for (const FieldDecl *Collection : Collections)
    if (const std::optional<unsigned> Phases = walkedPhases(Collection))
      checkChange(Cast, Object, nullptr, Collection, *Phases, Context);
}

bool ActorPhaseCheck::movesElements(const CXXMethodDecl *Method,
                                    const FieldDecl *Field,
                                    ASTContext &Context) const {
  if (hasConstObject(Method) || Method->isStatic() ||
      isa<CXXDestructorDecl>(Method))
    return false;
  // A declared owner of its elements in a buffer on the heap (the buffer
  // kinds of OwnerTypes, isBufferOwningType), whose entries the entries rule
  // credits: not of NodeStableContainers. A class of neither list has no
  // entries credited, so only its removals matter.
  const QualType Collection(Field->getType()->getBaseElementTypeUnsafe(), 0);
  if (!Collection->getAsCXXRecordDecl() ||
      !isBufferOwningType(Collection, Context) ||
      matchesTypeName(Collection, NodeStableContainerList, Context))
    return false;
  // Element access: `operator[]`, `operator()`, a value made of it.
  switch (const OverloadedOperatorKind Operator =
              Method->getOverloadedOperator()) {
  case OO_None:
    break;
  case OO_Subscript:
  case OO_Call:
    return false;
  default:
    return !(isValueOperator(Operator) &&
             Method->getNumParams() ==
                 (Method->isExplicitObjectMemberFunction() ? 2u : 1u));
  }
  // Element access and iteration by name; the iterators are followed.
  if (Method->getIdentifier() &&
      (matchesNamePattern(identifierTextOf(Method), IteratorMethodList) ||
       matchesNamePattern(identifierTextOf(Method),
                          ElementAccessMethodList)))
    return false;
  return true;
}

void ActorPhaseCheck::reportGivenAway(const Expr *Site, const FieldDecl *Field,
                                      const NamedDecl *To,
                                      ASTContext &Context) {
  // Not in a template's pattern, which isn't compiled itself: each of its
  // instantiations is checked.
  if (const FunctionDecl *Enclosing = bodyFunctionOf(Site, Context);
      Enclosing && Enclosing->isDependentContext())
    return;
  if (!runsWhereItIs(Site, Context))
    return;
  diag(Site->getBeginLoc(),
       "%0 is given away here%select{|, to %2,}1 where the check can't follow "
       "it, so removals from it can't be checked (DMibActorEntries); use it "
       "only through what the check follows")
      << Field << (To != nullptr) << To;
}

void ActorPhaseCheck::checkView(const Expr *View, const FieldDecl *Field,
                                unsigned Phases, ASTContext &Context,
                                const Expr *Object, int Depth) {
  if (stackNearlyExhausted())
    return withStack(
        [&] { checkView(View, Field, Phases, Context, Object, Depth); });
  if (!runsWhereItIs(View, Context))
    return;
  if (Depth > 256) {
    reportGivenAway(View, Field, nullptr, Context);
    return;
  }
  // Returned, the caller can remove through it anywhere.
  if (isReturned(View, Context)) {
    checkChange(View, Object, nullptr, Field, Phases, Context);
    return;
  }
  const CXXRecordDecl *Collection =
      Field->getType()->getBaseElementTypeUnsafe()->getAsCXXRecordDecl();
  const Expr *Child = nullptr;
  const DynTypedNode Parent = parentOf(View, Context, Child);
  // A member function called on it, or named on it; a member of it read.
  const CMemberCall Call = receiverCallOf(Parent, Child, Context);
  if (const auto *Member = Parent.get<MemberExpr>(); Call || Member) {
    const ValueDecl *Named =
        Call ? Call->getMethodDecl() : Member->getMemberDecl();
    if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Named)) {
      if (movesElements(Method, Field, Context)) {
        checkChange(Call ? static_cast<const Expr *>(Call.call()) : Member,
                    Object, nullptr, Field, Phases, Context);
        return;
      }
      classifyCall(Method, Call, Call ? nullptr : Member, /*OnView=*/true,
                   Field, Phases, Context, Object, Depth);
      return;
    }
    // Its reference or pointer to the collection is the collection.
    if (const auto *Held = dyn_cast_or_null<FieldDecl>(Named); Held && Member) {
      if (changeableCollection(Held->getType(), Collection))
        checkEntriesUse(Member, Field, Phases, Context, Depth + 1, Object);
      else if (viewOf(Held->getType(), Collection))
        checkView(Member, Field, Phases, Context, Object, Depth + 1);
    }
    return;
  }
  // Kept in a local, whose uses are its uses.
  if (const auto *Variable = Parent.get<VarDecl>()) {
    const auto Declarations = instantiatedParents(*Variable, Context);
    const auto *Declaration =
        Declarations.empty() ? nullptr : Declarations[0].get<DeclStmt>();
    const FunctionDecl *Enclosing =
        declaringFunction(Variable, Declaration ? enclosingPhaseFunction(Declaration, Context) : nullptr);
    if (!Variable->hasLocalStorage() || !Enclosing || !Enclosing->getBody()) {
      reportGivenAway(View, Field, nullptr, Context);
      return;
    }
    using CExpanded = llvm::DenseSet<const VarDecl *>;
    static thread_local CExpanded *s_pExpanded = nullptr;
    std::optional<CExpanded> Owned;
    if (!s_pExpanded)
      s_pExpanded = &Owned.emplace();
    const llvm::scope_exit Release([&] {
      if (Owned)
        s_pExpanded = nullptr;
    });
    if (!s_pExpanded->insert(Variable).second)
      return;
    // The range of a range-based `for`: the loop only makes its begin
    // iterator, whose uses are the loop's and what its variable is bound to
    // (checkIteratorUses), and its end, which it compares with.
    if (Declaration)
      for (const DynTypedNode &Up : instantiatedParents(*Declaration, Context))
        if (const auto *Loop = Up.get<CXXForRangeStmt>();
            Loop && Loop->getRangeStmt() == Declaration) {
          if (const auto *Begin =
                  Loop->getBeginStmt() && Loop->getBeginStmt()->isSingleDecl()
                      ? dyn_cast<VarDecl>(Loop->getBeginStmt()->getSingleDecl())
                      : nullptr) {
            checkIteratorUses(Begin, Field, Phases, Context, Object, Depth + 1,
                              View);
            // A loop variable that is the iterator itself (what `*` of it
            // gives is of its class): its uses too.
            const auto *IteratorClass =
                Begin->getType().getNonReferenceType()->getAsCXXRecordDecl();
            const VarDecl *Element = Loop->getLoopVariable();
            const auto *ElementClass =
                Element ? Element->getType().getNonReferenceType()
                              ->getAsCXXRecordDecl()
                        : nullptr;
            if (IteratorClass && ElementClass &&
                IteratorClass->getCanonicalDecl() ==
                    ElementClass->getCanonicalDecl())
              checkIteratorUses(Element, Field, Phases, Context, Object,
                                Depth + 1, View);
          } else
            reportGivenAway(View, Field, nullptr, Context);
          return;
        }
    for (const DeclRefExpr *Ref : referencesTo(Enclosing, Variable))
      checkView(Ref, Field, Phases, Context, Object, Depth + 1);
    return;
  }
  // Either value of a conditional.
  if (const auto *Conditional = Parent.get<AbstractConditionalOperator>()) {
    if (Conditional->getCond()->IgnoreParenImpCasts() ==
        Child->IgnoreParenImpCasts())
      return;
    checkView(Conditional, Field, Phases, Context, Object, Depth + 1);
    return;
  }
  // Assigned to a local, `Entries = mp_Items.f_Entries()`.
  if (const auto *Assign = Parent.get<CXXOperatorCallExpr>();
      Assign && Assign->getOperator() == OO_Equal && Assign->getNumArgs() == 2 &&
      Assign->getArg(1)->IgnoreParenImpCasts() == Child->IgnoreParenImpCasts()) {
    const auto *Target =
        dyn_cast<DeclRefExpr>(Assign->getArg(0)->IgnoreParenImpCasts());
    const auto *Copy = Target ? dyn_cast<VarDecl>(Target->getDecl()) : nullptr;
    if (Copy && Copy->hasLocalStorage())
      if (const FunctionDecl *Enclosing =
              enclosingPhaseFunction(Assign, Context);
          Enclosing && Enclosing->getBody()) {
        for (const DeclRefExpr *Ref : referencesTo(Enclosing, Copy))
          if (Ref != Target)
            checkView(Ref, Field, Phases, Context, Object, Depth + 1);
        return;
      }
    reportGivenAway(Assign, Field, nullptr, Context);
    return;
  }
  // Given to a function: moved, it is given back; else the function can
  // remove through it, as through an iterator.
  if (const auto *Given = Parent.get<CallExpr>()) {
    if (isMove(Given))
      checkView(Given, Field, Phases, Context, Object, Depth + 1);
    else
      checkChange(Given, Object, nullptr, Field, Phases, Context);
    return;
  }
  // A copy of it, which is a view too.
  if (const auto *Construct = Parent.get<CXXConstructExpr>()) {
    if (Construct->getNumArgs() == 1 &&
        Construct->getConstructor()->isCopyOrMoveConstructor())
      checkView(Construct, Field, Phases, Context, Object, Depth + 1);
    else
      checkChange(Construct, Object, nullptr, Field, Phases, Context);
    return;
  }
  // Only evaluated, as a statement.
  if (Parent.get<Stmt>() && !Parent.get<Expr>())
    return;
  // Kept in an object, `CHolder{mp_Items.f_Entries()}`, or anything else.
  reportGivenAway(View, Field, nullptr, Context);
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
    // An Objective-C block's code, which can run after what makes it ends
    // (round 350).
    if (closureOfCode(Node, Child) && Node.get<BlockDecl>())
      return true;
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

/// Whether the phase rule lets code in \p Enclosing (the function a removal
/// is in, past the lambdas it is in; \p bDeferred: in a callback that can run
/// later) remove from \p Field, declared to lose entries in \p Phases, on the
/// actor's own object: a constructor or destructor of its class (or of one
/// derived from it), not deferred, or a function of only those phases. Also
/// asked by the new engine's entries rule (CONTRACTS.md §2.3, after the
/// re-audit of the refinements).
static bool removalsAllowedIn(const FunctionDecl *Enclosing, bool bDeferred,
                              const FieldDecl *Field, unsigned Phases) {
  if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Enclosing);
      Method &&
      (isa<CXXConstructorDecl>(Method) || isa<CXXDestructorDecl>(Method)) &&
      !bDeferred) {
    const CXXRecordDecl *Class = Method->getParent();
    const auto *FieldClass = dyn_cast<CXXRecordDecl>(Field->getParent());
    if (FieldClass &&
        (Class->getCanonicalDecl() == FieldClass->getCanonicalDecl() ||
         derivesFrom(Class, FieldClass)))
      return true;
  }
  const unsigned EntryPhases = Phases & ~ActorPhase_Owner;
  const unsigned Current = contextPhases(Enclosing);
  return Current && !(Current & ~EntryPhases);
}

/// Of the new engine's root \p Owner (a function, a lambda's call operator,
/// a block, a member's default initializer), whether the phase rule lets it
/// remove from \p Member on the actor's own object: removalsAllowedIn of the
/// function its body is in and whether that body can run later, as
/// checkChange asks them of a removal written there.
static bool rootRemovesFrom(const Decl *Owner, const FieldDecl *Member,
                            ASTContext &Context) {
  const std::optional<unsigned> Phases =
      annotatedPhases(Member, AnnotationActorEntries);
  if (!Owner || !Phases)
    return false;
  // A default member initializer runs where the object is made: of the
  // class's own members (or a derived class's), as checkChange has it.
  if (const auto *Initialized = dyn_cast<FieldDecl>(Owner)) {
    const auto *Class = dyn_cast<CXXRecordDecl>(Initialized->getParent());
    const auto *FieldClass = dyn_cast<CXXRecordDecl>(Member->getParent());
    return Class && FieldClass &&
           (Class->getCanonicalDecl() == FieldClass->getCanonicalDecl() ||
            derivesFrom(Class, FieldClass));
  }
  const Stmt *Body = Owner->getBody();
  if (!Body)
    return false;
  return removalsAllowedIn(enclosingPhaseFunction(Body, Context),
                           inDeferredLambda(Body, Context), Member, *Phases);
}

void ActorPhaseCheck::checkChange(const Expr *Site, const Expr *Object,
                                  const Expr *Key, const FieldDecl *Field,
                                  unsigned Phases, ASTContext &Context,
                                  bool Kept, const ValueDecl *Receiver,
                                  QualType Whole) {
  // Kept in a member declared to lose entries in the same phases, whose uses
  // are checked as its own in every unit.
  if (Kept && Receiver &&
      annotatedPhases(Receiver, AnnotationActorEntries) == Phases)
    return;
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
             derivesFrom(Class, FieldClass) || isHeldByThis(Object))) {
          // A view kept by a default member initializer outlives it.
          if (Kept)
            reportGivenAway(Site, Field, nullptr, Context);
          return;
        }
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
    const auto *FieldClass = dyn_cast<CXXRecordDecl>(Field->getParent());
    if (!FieldClass || isHeldByThis(Object)) {
      // A view kept where it outlives the constructor or destructor.
      if (Kept)
        reportGivenAway(Site, Field, nullptr, Context);
      return;
    }
  }
  // A removal the pointers declared DMibActorEntryCleared of the member must
  // be cleared in (the new engine's rows of that annotation verify each,
  // CRemovals): wherever it is but in the constructor or destructor of its
  // class acting on its own object, also in a function of the member's
  // phases or by a fresh key; once, of the code that runs (not a template's
  // pattern, which isn't lowered). Not where the object that holds both the
  // member and its pointers ends as a whole (Whole), which ends the pointers
  // with the entries; where it holds the member but not a pointer, which
  // outlives the entries, it is one.
  const llvm::ArrayRef<const FieldDecl *> Pointers = entryClearedPointers(Field);
  const bool EndsWithPointers =
      !Whole.isNull() && llvm::all_of(Pointers, [&](const FieldDecl *Pointer) {
        llvm::SmallVector<const FieldDecl *, 1> Held;
        heldFields(
            Whole, [&](const FieldDecl *Each) { return Each == Pointer; },
            Held);
        return !Held.empty();
      });
  if (!Pointers.empty() && !EndsWithPointers &&
      !(removalsAllowedIn(Enclosing, Deferred, Field, ActorPhase_ClearedOnly) &&
        isOwnActorObject(Object, &Context)) &&
      !(Enclosing && Enclosing->isDependentContext())) {
    llvm::SmallVector<const FieldDecl *, 1> &Members =
        ClearedRemovals.Sites[Site];
    if (!llvm::is_contained(Members, Field))
      Members.push_back(Field);
  }
  if (Phases & ActorPhase_ClearedOnly)
    return;
  // The constructor or destructor of its class, or a function of its phases
  // (removalsAllowedIn).
  const unsigned EntryPhases = Phases & ~ActorPhase_Owner;
  if (removalsAllowedIn(Enclosing, Deferred, Field, Phases) &&
      isOwnActorObject(Object, &Context)) {
    // Of a constructor or destructor, a view kept outlives it; in a function
    // of the phases, the phases only begin, so later uses are in them too.
    if (Kept && isa_and_nonnull<CXXConstructorDecl, CXXDestructorDecl>(
                    Enclosing) &&
        !Deferred)
      reportGivenAway(Site, Field, nullptr, Context);
    return;
  }
  // The call that added the entry with a fresh key removes it by that key.
  if ((Phases & ActorPhase_Owner) &&
      isOwnEntryKey(Key, Field, Enclosing, FreshKeyFunctionList, Context,
                    Object)) {
    OwnerRemovals.insert({Enclosing, Field});
    return;
  }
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
