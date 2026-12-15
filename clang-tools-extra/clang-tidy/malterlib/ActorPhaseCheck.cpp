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
#include "clang/AST/ExprObjC.h"
#include "clang/Basic/Builtins.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/ScopeExit.h"
#include "llvm/Support/Regex.h"

using namespace clang::ast_matchers;

namespace clang::tidy::malterlib {

ActorPhaseCheck::ActorPhaseCheck(StringRef Name, ClangTidyContext *Context)
    : MalterlibCheck(Name, Context),
      DebugExclusions(Options.get("DebugExclusions", "")),
      DebugNoNamedOwnObject(Options.get("DebugNoNamedOwnObject", "")),
      DebugPhaseRowsOption(Options.get("DebugPhaseRows", "on")),
      DebugPhaseRows(DebugPhaseRowsOption == "dump"      ? "union"
                     : DebugPhaseRowsOption == "reasons" ? "on"
                                                         : DebugPhaseRowsOption),
      DebugBodilessHolders(Options.get("DebugBodilessHolders", "")),
      PhaseWorkBudget(Options.get<uint64_t>("PhaseWorkBudget", 250000000)),
      PhasePlaceBudget(Options.get<uint64_t>("PhasePlaceBudget", 300000)),
      RemovingMethods(listOption("RemovingMethods",
                                 CVocabulary::builtIn("RemovingMethods"))),
      IteratorMethods(listOption("IteratorMethods", BuiltInIteratorMethods)),
      FreshKeyFunctions(listOption("FreshKeyFunctions", "")),
      NodeStableContainers(
          listOption("NodeStableContainers", BuiltInNodeStableContainers)),
      NodeStableContainerNames(nodeStableNames(NodeStableContainers)) {
  CastAwayConst = castAwayConstOptions(*this);
  if (DebugNoNamedOwnObject == "list")
    setNamedOwnObject(true, true);
  else if (!DebugNoNamedOwnObject.empty() && DebugNoNamedOwnObject != "false")
    setNamedOwnObject(false);
  splitOptionList(NodeStableContainerNames, NodeStableContainerList);
  splitOptionList(RemovingMethods, RemovingMethodList);
  splitOptionList(IteratorMethods, IteratorMethodList);
  splitOptionList(BuiltInElementAccessMethods, ElementAccessMethodList);
  splitOptionList(FreshKeyFunctions, FreshKeyFunctionList);
  PhaseLists = lists();
  PhaseLists.bAnyBodilessHolder = DebugBodilessHolders == "any";
  PhaseLists.WorkBudget = PhaseWorkBudget;
  PhaseLists.PlaceBudget = PhasePlaceBudget;
}

/// Whether the address \p Address, through parentheses and casts, is cast
/// to a pointer that can change what it points to, also after a cast that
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
  Options.store(Opts, "DebugExclusions", DebugExclusions);
  Options.store(Opts, "DebugNoNamedOwnObject", DebugNoNamedOwnObject);
  Options.store(Opts, "DebugPhaseRows", DebugPhaseRowsOption);
  Options.store(Opts, "DebugBodilessHolders", DebugBodilessHolders);
  Options.store(Opts, "PhaseWorkBudget", PhaseWorkBudget);
  Options.store(Opts, "PhasePlaceBudget", PhasePlaceBudget);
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

/// Whether the code that runs for a call of \p Function (functionThatRuns)
/// has a parameter declared `DMibOwnActor` (declaredOwnActor): the only calls
/// and constructions whose arguments checkOwnActorArguments verifies.
static bool hasOwnActorParameter(const FunctionDecl *Function) {
  Function = functionThatRuns(Function);
  return Function && llvm::any_of(Function->parameters(),
                                  [](const ParmVarDecl *Parameter) {
                                    return declaredOwnActor(Parameter);
                                  });
}

static bool holdsWalkedType(QualType Type, const ASTContext &Context);

namespace {
/// Whether \p Function has a parameter with an annotation of any kind.
bool hasAnnotatedParameter(const FunctionDecl *Function) {
  return llvm::any_of(Function->parameters(), [](const ParmVarDecl *Parameter) {
    return Parameter->hasAttr<AnnotateAttr>();
  });
}

/// Matches a call of a function with a parameter declared `DMibOwnActor`
/// (hasOwnActorParameter), in one test of the call: of every call of a
/// translation unit.
AST_MATCHER(CallExpr, callsOwnActorParameter) {
  const FunctionDecl *Callee = Node.getDirectCallee();
  return Callee && hasAnnotatedParameter(Callee) &&
         hasOwnActorParameter(Callee);
}

/// The same of a construction, also through `using Base::Base`.
AST_MATCHER(CXXConstructExpr, constructsOwnActorParameter) {
  const CXXConstructorDecl *Constructor = Node.getConstructor();
  return Constructor &&
         (hasAnnotatedParameter(Constructor) ||
          Constructor->isInheritingConstructor()) &&
         hasOwnActorParameter(Constructor);
}

/// Matches a call of a function of ConstructionFunctions
/// (isConstructionFunction: `NMib::fg_Construct`, `std::construct_at`,
/// `std::make_unique`, ...), which construct with what they are given in code
/// of their own.
AST_MATCHER(CallExpr, callsConstruct) {
  return isConstructionFunction(Node.getDirectCallee());
}

/// What a cast of a kind makes of what it is given, for the representation
/// rule (checkRepresentationCast).
enum class ERepresentation {
  /// Not of an address or an object, or nothing through which an object can
  /// be written: a number, a null, a member pointer, a test, discarded, a
  /// conversion by a function, code not instantiated.
  None,
  /// The same address or value, as the same object or one of a related
  /// class, which the phase rule's walk follows.
  Same,
  /// The address's bits as another object pointer, an integer or another
  /// type: a view of the representation of what it points to.
  View,
  /// An object itself, a glvalue, as another type (`reinterpret_cast<T &>`):
  /// a view of its representation.
  ObjectView
};

/// The closed list of clang's cast kinds (OperationKinds.def), whatever the
/// class of the cast expression: implicit, C-style, functional, named
/// (static, dynamic, reinterpret, const, address space), Objective-C bridged,
/// or `__builtin_bit_cast` (BuiltinBitCastExpr). A `dynamic_cast` is decided
/// by what it casts to, \p To: to `void *` it gives the untyped address of the
/// most derived object, a view; to a class, the same object.
ERepresentation representationOf(CastKind Kind, QualType To) {
  switch (Kind) {
  case CK_Dynamic:
    return !To.isNull() && To->isPointerType() &&
                   To->getPointeeType()->isVoidType()
               ? ERepresentation::View
               : ERepresentation::Same;
  case CK_BitCast:
  case CK_LValueToRValueBitCast:
  case CK_PointerToIntegral:
  case CK_AddressSpaceConversion:
  case CK_ToUnion:
  case CK_CPointerToObjCPointerCast:
  case CK_BlockPointerToObjCPointerCast:
  case CK_AnyPointerToBlockPointerCast:
    return ERepresentation::View;
  case CK_LValueBitCast:
  case CK_ObjCObjectLValueCast:
    return ERepresentation::ObjectView;
  case CK_NoOp:
  case CK_LValueToRValue:
  case CK_DerivedToBase:
  case CK_UncheckedDerivedToBase:
  case CK_BaseToDerived:
  case CK_ArrayToPointerDecay:
  case CK_AtomicToNonAtomic:
  case CK_NonAtomicToAtomic:
  case CK_ARCProduceObject:
  case CK_ARCConsumeObject:
  case CK_ARCReclaimReturnedObject:
  case CK_ARCExtendBlockObject:
  case CK_CopyAndAutoreleaseBlockObject:
    return ERepresentation::Same;
  case CK_Dependent:
  case CK_FunctionToPointerDecay:
  case CK_NullToPointer:
  case CK_NullToMemberPointer:
  case CK_BaseToDerivedMemberPointer:
  case CK_DerivedToBaseMemberPointer:
  case CK_MemberPointerToBoolean:
  case CK_ReinterpretMemberPointer:
  case CK_UserDefinedConversion:
  case CK_ConstructorConversion:
  case CK_IntegralToPointer:
  case CK_PointerToBoolean:
  case CK_ToVoid:
  case CK_MatrixCast:
  case CK_VectorSplat:
  case CK_IntegralCast:
  case CK_IntegralToBoolean:
  case CK_IntegralToFloating:
  case CK_FloatingToFixedPoint:
  case CK_FixedPointToFloating:
  case CK_FixedPointCast:
  case CK_FixedPointToIntegral:
  case CK_IntegralToFixedPoint:
  case CK_FixedPointToBoolean:
  case CK_FloatingToIntegral:
  case CK_FloatingToBoolean:
  case CK_BooleanToSignedIntegral:
  case CK_FloatingCast:
  case CK_FloatingRealToComplex:
  case CK_FloatingComplexToReal:
  case CK_FloatingComplexToBoolean:
  case CK_FloatingComplexCast:
  case CK_FloatingComplexToIntegralComplex:
  case CK_IntegralRealToComplex:
  case CK_IntegralComplexToReal:
  case CK_IntegralComplexToBoolean:
  case CK_IntegralComplexCast:
  case CK_IntegralComplexToFloatingComplex:
  case CK_BuiltinFnToFnPtr:
  case CK_ZeroToOCLOpaqueType:
  case CK_IntToOCLSampler:
  case CK_HLSLVectorTruncation:
  case CK_HLSLMatrixTruncation:
  case CK_HLSLArrayRValue:
  case CK_HLSLElementwiseCast:
  case CK_HLSLAggregateSplatCast:
    return ERepresentation::None;
  }
  return ERepresentation::None;
}

/// Whether \p Call is the standard library's bit cast, `std::bit_cast`,
/// the builtin's form at its call.
bool isStandardBitCast(const CallExpr *Call) {
  const FunctionDecl *Callee = Call ? Call->getDirectCallee() : nullptr;
  return Callee && Call->getNumArgs() == 1 && Callee->isInStdNamespace() &&
         Callee->getIdentifier() && Callee->getName() == "bit_cast";
}

/// Matches what may designate an object that holds annotated collections or
/// phase flags (holdsWalkedType): a glvalue of class type, `mp_State`,
/// `mp_States[1]`, `*pState`, `this->*pm`, a call giving one by reference;
/// not one that only passes another on (parentheses, a cast, a temporary),
/// nor a local reference, an alias whose initializer's walk follows it; or
/// `this`, but not as the object of a member it names. One test, of every
/// such expression of a translation unit.
AST_MATCHER(Expr, mayDesignateHolder) {
  if (Node.getType().isNull())
    return false;
  const ASTContext &Context = Finder->getASTContext();
  if (const auto *This = dyn_cast<CXXThisExpr>(&Node))
    return !This->isImplicit() &&
           holdsWalkedType(This->getType()->getPointeeType(), Context);
  if (!Node.isGLValue() ||
      !Node.getType()->getBaseElementTypeUnsafe()->isRecordType() ||
      isa<ParenExpr, CastExpr, MaterializeTemporaryExpr, CXXBindTemporaryExpr,
          ExprWithCleanups, OpaqueValueExpr>(Node))
    return false;
  if (const auto *Ref = dyn_cast<DeclRefExpr>(&Node))
    if (const auto *Local = dyn_cast<VarDecl>(Ref->getDecl());
        Local && Local->hasLocalStorage() && !isa<ParmVarDecl>(Local) &&
        Local->getType()->isReferenceType())
      return false;
  // A move or forward function passes on what it is given, which the walk of
  // that follows through it, `fg_Move(mp_State)`.
  if (const auto *Call = dyn_cast<CallExpr>(&Node);
      Call && Call->getNumArgs() == 1 &&
      isMoveOrForwardFunction(calleeName(Call)))
    return false;
  return holdsWalkedType(Node.getType(), Context);
}

namespace {
/// Of each type, whether an object of it holds a phase flag
/// (flow::phaseHeldFlags), of the translation unit.
struct CFlagHolderTypes {
  llvm::DenseMap<const Type *, bool> Holds;
};
} // namespace

/// Whether an object of \p Type (or what it points to, with \p bPointee)
/// holds a phase flag, once per type of the translation unit.
static bool holdsPhaseFlag(QualType Type, bool bPointee,
                           const ASTContext &Context) {
  if (Type.isNull())
    return false;
  Type = Type.getNonReferenceType();
  if (bPointee) {
    if (!Type->isPointerType())
      return false;
    Type = Type->getPointeeType();
  }
  Type = Type.getCanonicalType().getUnqualifiedType();
  if (Type->isDependentType() ||
      !Type->getBaseElementTypeUnsafe()->isRecordType())
    return false;
  auto [It, bNew] = astCache<CFlagHolderTypes>(Context).Holds.try_emplace(
      Type.getTypePtr(), false);
  if (bNew) {
    llvm::SmallVector<const FieldDecl *, 1> Flags;
    flow::phaseHeldFlags(Type, Flags, /*bFirst=*/true);
    It->second = !Flags.empty();
  }
  return It->second;
}

/// (Assignment 84) A sink of a holder of a phase flag, where the phase rows
/// judge one (flow::CVerification::entriesFlag; the same sinks the scoping
/// of their roots finds, rootMayChangeFixed): an argument of a type that
/// holds a phase flag bound to a parameter of rvalue-reference type, a `new`
/// with a placement of such a type, a placement function given a pointer to
/// one, a `delete` of one. Only whether a translation unit has one is read:
/// the phase rows run there.
AST_MATCHER(Expr, phaseFlagSink) {
  const ASTContext &Context = Finder->getASTContext();
  if (const auto *Delete = dyn_cast<CXXDeleteExpr>(&Node))
    return holdsPhaseFlag(Delete->getDestroyedType(), false, Context);
  if (const auto *New = dyn_cast<CXXNewExpr>(&Node))
    return New->getNumPlacementArgs() >= 1 &&
           (holdsPhaseFlag(New->getAllocatedType(), false, Context) ||
            holdsPhaseFlag(
                New->getPlacementArg(0)->IgnoreParenCasts()->getType(), true,
                Context));
  const FunctionDecl *Callee = nullptr;
  llvm::ArrayRef<const Expr *> Arguments;
  unsigned Shift = 0;
  if (const auto *Construct = dyn_cast<CXXConstructExpr>(&Node)) {
    Callee = Construct->getConstructor();
    Arguments = llvm::ArrayRef<const Expr *>(Construct->getArgs(),
                                             Construct->getNumArgs());
  } else if (const auto *Call = dyn_cast<CallExpr>(&Node)) {
    Callee = Call->getDirectCallee();
    Arguments = llvm::ArrayRef<const Expr *>(Call->getArgs(), Call->getNumArgs());
    // (The type first: placementOfCallee prints the callee's name.)
    if (Callee && !Arguments.empty() &&
        holdsPhaseFlag(Arguments[0]->IgnoreParenCasts()->getType(), true,
                       Context) &&
        placementOfCallee(Callee) != EPlacement::None)
      return true;
    if (isa<CXXOperatorCallExpr>(Call) && Callee &&
        isa<CXXMethodDecl>(Callee) &&
        cast<CXXMethodDecl>(Callee)->isImplicitObjectMemberFunction())
      Shift = 1;
  }
  if (!Callee)
    return false;
  for (unsigned i = Shift; i < Arguments.size(); ++i)
    if (i - Shift < Callee->getNumParams() &&
        Callee->getParamDecl(i - Shift)->getType()->isRValueReferenceType() &&
        holdsPhaseFlag(Arguments[i]->getType(), false, Context))
      return true;
  return false;
}

/// Whether \p Type is a class with a member declared `DMibOwnActor`
/// (declaredOwnActor).
bool hasOwnActorMember(QualType Type) {
  const auto *Record = Type.isNull() ? nullptr : Type->getAsCXXRecordDecl();
  return Record && Record->hasDefinition() &&
         llvm::any_of(Record->getDefinition()->fields(),
                      [](const FieldDecl *Field) {
                        return declaredOwnActor(Field);
                      });
}

/// Matches the semantic form of an initializer list of a class with a member
/// declared `DMibOwnActor`, or a parenthesized aggregate initialization of
/// one (C++20): the aggregate initializations checkOwnActor verifies.
AST_MATCHER(InitListExpr, initializesOwnActorMember) {
  return Node.isSemanticForm() && hasOwnActorMember(Node.getType());
}
AST_MATCHER(Expr, parenInitializesOwnActorMember) {
  return isa<CXXParenListInitExpr>(Node) && hasOwnActorMember(Node.getType());
}
} // namespace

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
  // A call of a function that unlinks an entry it is given from whatever list
  // holds it (EntryUnlinkingMethods), by the function's name; its entry and
  // class are told at the end of the unit (checkEntryUnlinking).
  {
    std::vector<std::string> Unlinking;
    for (StringRef Entry : vocabulary().EntryUnlinkingMethods.names())
      Unlinking.push_back(
          Entry.split('=').first.trim().rsplit("::").second.empty()
              ? Entry.split('=').first.trim().str()
              : Entry.split('=').first.trim().rsplit("::").second.str());
    // (Not with the phase rows, DebugPhaseRows `on`: their sink 7.)
    if (!Unlinking.empty() && DebugPhaseRows != "on")
      Finder->addMatcher(
          callExpr(isMemberCallExpr(),
                   callee(cxxMethodDecl(hasIdentifierName(Unlinking))),
                   unless(isInUnevaluatedContext()))
              .bind("unlinking"),
          this);
  }
  // Clearing a pointer that owns an object holding annotated collections,
  // like `mp_pState.f_Clear()` of a `TCUniquePointer<CState>`, destroys them,
  // and detaching it, `mp_pState.f_Detach()`, gives them to what can. So does
  // making a new one in its place, `mp_State.f_CreateNew()` of a
  // `TCOptional<CState>`, which destroys the one it holds first.
  {
    std::vector<std::string> Names(holderReplacingNames().begin(),
                                   holderReplacingNames().end());
    Finder->addMatcher(
        callExpr(isMemberCallExpr(),
                 callee(cxxMethodDecl(hasIdentifierName(Names))),
                 unless(isInUnevaluatedContext()))
            .bind("clearOwner"),
        this);
  }
  // Destroying an object that holds them, `mp_State.~CState()`.
  Finder->addMatcher(callExpr(isMemberCallExpr(), callee(cxxDestructorDecl()),
                                       unless(isInUnevaluatedContext()))
                         .bind("destroy"),
                     this);
  // An object that holds annotated collections or phase flags (a holder, the
  // actor through `this`), where it is named: its address is walked as the
  // collection's own aliases are, to what writes its bytes, makes an object
  // there or ends it, and to a view of its representation (holderSink).
  // By the kinds of expression that can (not every expression, whose count
  // the matcher would cost on).
  // (Not with the phase rows, DebugPhaseRows `on`: their holders' sinks 3 to
  // 6, and the phase flags a holder holds, entriesFlag.)
  if (DebugPhaseRows != "on") {
    const auto Origin = allOf(mayDesignateHolder(),
                              unless(isInUnevaluatedContext()));
    Finder->addMatcher(declRefExpr(Origin).bind("holderOrigin"), this);
    Finder->addMatcher(memberExpr(Origin).bind("holderOrigin"), this);
    Finder->addMatcher(arraySubscriptExpr(Origin).bind("holderOrigin"), this);
    Finder->addMatcher(unaryOperator(Origin).bind("holderOrigin"), this);
    Finder->addMatcher(binaryOperator(Origin).bind("holderOrigin"), this);
    Finder->addMatcher(conditionalOperator(Origin).bind("holderOrigin"), this);
    Finder->addMatcher(binaryConditionalOperator(Origin).bind("holderOrigin"),
                       this);
    Finder->addMatcher(callExpr(Origin).bind("holderOrigin"), this);
    Finder->addMatcher(cxxThisExpr(Origin).bind("holderOrigin"), this);
  }
  // (Assignment 84) A sink of a holder of a phase flag: the phase rows run in
  // the translation unit (bPhaseFlagSinks).
  {
    const auto FlagSink =
        allOf(phaseFlagSink(), unless(isInUnevaluatedContext()));
    Finder->addMatcher(cxxDeleteExpr(FlagSink).bind("flagSink"), this);
    Finder->addMatcher(cxxNewExpr(FlagSink).bind("flagSink"), this);
    Finder->addMatcher(callExpr(FlagSink).bind("flagSink"), this);
    Finder->addMatcher(cxxConstructExpr(FlagSink).bind("flagSink"), this);
  }
  // An override restricted to phases, which callers of what it overrides
  // don't know about.
  Finder->addMatcher(cxxMethodDecl(isOverride()).bind("override"), this);
  // `DMibOwnActor` (checkOwnActor): what is given to a parameter declared so,
  // at a call, a construction (also one reached through `using Base::Base`)
  // or through `fg_Construct` and `fg_ConstructObject`, by the class they
  // construct; what is stored into a member declared so, by a constructor's
  // initializer, an aggregate's initialization or any use that changes it
  // (the `member` matcher above). Only of a function or a class that has a
  // parameter or a member declared so (callsOwnActorParameter,
  // constructsOwnActorParameter, initializesOwnActorMember), and of the two
  // construction functions (callsConstruct), each one test of the call,
  // construction or list, which every one of a translation unit is asked,
  // before whether it is evaluated, which walks the parents.
  Finder->addMatcher(
      callExpr(callsOwnActorParameter(), unless(isInUnevaluatedContext()))
          .bind("ownActorCall"),
      this);
  Finder->addMatcher(cxxConstructExpr(constructsOwnActorParameter(),
                                      unless(isInUnevaluatedContext()))
                         .bind("ownActorCall"),
                     this);
  Finder->addMatcher(
      callExpr(callsConstruct(), unless(isInUnevaluatedContext()))
          .bind("ownActorConstruct"),
      this);
  Finder->addMatcher(
      cxxCtorInitializer(forField(fieldDecl(hasAttr(attr::Annotate))))
          .bind("ownActorInit"),
      this);
  Finder->addMatcher(initListExpr(initializesOwnActorMember(),
                                  unless(isInUnevaluatedContext()))
                         .bind("ownActorList"),
                     this);
  Finder->addMatcher(expr(parenInitializesOwnActorMember(),
                          unless(isInUnevaluatedContext()))
                         .bind("ownActorParenList"),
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

/// The declaration \p Declared is written as: of a member of an instantiated
/// class, the member of its pattern; else itself.
static const Decl *writtenDeclaration(const Decl *Declared,
                                      ASTContext &Context) {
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
  return Written;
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

void ActorPhaseCheck::checkOwnActorAggregate(
    const CXXRecordDecl *Record, llvm::ArrayRef<const Expr *> Inits,
    const FieldDecl *UnionField, ASTContext &Context) {
  if (!Record || !Record->hasDefinition())
    return;
  Record = Record->getDefinition();
  if (Record->isUnion()) {
    if (UnionField && Inits.size() == 1)
      checkOwnActorStored(Inits[0], UnionField, Context);
    return;
  }
  unsigned Index = Record->getNumBases();
  for (const FieldDecl *Field : Record->fields()) {
    if (Field->isUnnamedBitField())
      continue;
    if (Index >= Inits.size())
      break;
    const Expr *Init = Inits[Index++];
    if (!isa<ImplicitValueInitExpr, CXXDefaultInitExpr>(Init))
      checkOwnActorStored(Init, Field, Context);
  }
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
    if (!Callee)
      return true;
    // Whether it is the framework's own construction, which walks the
    // parents: asked only where something would be verified.
    std::optional<bool> bMachinery;
    auto InMachinery = [&] {
      if (!bMachinery)
        bMachinery = inConstructMachinery(Call, Context);
      return *bMachinery;
    };
    // The class it constructs and the arguments it gives the constructor,
    // by its entry of ConstructionFunctions.
    const std::optional<CConstruction> Construction =
        constructionOf(Call, Context);
    if (!Construction)
      return true;
    const CXXRecordDecl *Class = Construction->Class;
    const unsigned Offset = Construction->Offset;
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
            !InMachinery() && !givenOwnActor(Each, Context))
          OwnActorUnknownConstructs.push_back(Each);
      return true;
    }
    // An aggregate, initialized by what is given in parentheses (C++20), by
    // its members declared so.
    if (Class->getDefinition()->isAggregate()) {
      if (hasOwnActorMember(Context.getCanonicalTagType(Class)) && !InMachinery())
        checkOwnActorAggregate(Class, Given.drop_front(Offset), nullptr,
                               Context);
      return true;
    }
    auto Fits = [&](const CXXConstructorDecl *Constructor) {
      return nGiven <= Constructor->getNumParams() &&
             nGiven >= Constructor->getMinRequiredArguments();
    };
    // Only a class with a constructor the arguments fit that has a parameter
    // declared so.
    if (llvm::none_of(Class->getDefinition()->ctors(),
                      [&](const CXXConstructorDecl *Constructor) {
                        return Fits(Constructor) &&
                               hasOwnActorParameter(Constructor);
                      }) ||
        InMachinery())
      return true;
    for (const CXXConstructorDecl *Constructor :
         Class->getDefinition()->ctors())
      if (Fits(Constructor))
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
  // An aggregate's initialization (checkOwnActorAggregate): by braces, its
  // semantic form, or by parentheses (C++20), `CAgg Agg(p)`, `CAgg(p)`,
  // `new CAgg(p)`, each member declared so, after the bases. Not in the
  // framework's own construction, which is verified where it is given.
  if (const auto *List = Nodes.getNodeAs<InitListExpr>("ownActorList")) {
    const InitListExpr *Semantic =
        List->isSemanticForm() ? List : List->getSemanticForm();
    if (!Semantic || Semantic != List || unanswerable(Semantic))
      return true;
    checkOwnActorAggregate(
        Semantic->getType()->getAsCXXRecordDecl(),
        llvm::ArrayRef<const Expr *>(Semantic->getInits(),
                                     Semantic->getNumInits()),
        Semantic->getInitializedFieldInUnion(), Context);
    return true;
  }
  if (const auto *List =
          Nodes.getNodeAs<CXXParenListInitExpr>("ownActorParenList")) {
    if (unanswerable(List) || inConstructMachinery(List, Context))
      return true;
    const llvm::ArrayRef<Expr *> Inits = List->getInitExprs();
    checkOwnActorAggregate(
        List->getType()->getAsCXXRecordDecl(),
        llvm::ArrayRef<const Expr *>(Inits.data(), Inits.size()),
        List->getInitializedFieldInUnion(), Context);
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
  // DMibActorEntries on a member of a class that isn't a listed container
  // (unlistedCollection): decided on each instantiation, once at the written
  // declaration.
  if (const auto *Field = Result.Nodes.getNodeAs<FieldDecl>("annotatedField");
      Field && writtenAnnotation(Field, AnnotationActorEntries) &&
      unlistedCollection(Field))
    if (const Decl *Written = writtenDeclaration(Field, Context);
        WrittenMisuses.insert({Written->getCanonicalDecl(), 41}).second)
      reportUnlisted(cast<NamedDecl>(Written), "DMibActorEntries", nullptr,
                     Field->getType());
  // The members whose removals are judged or recorded (walkedPhases): an
  // annotated one, or the member a pointer is declared to be cleared with.
  // (Not with the phase rows, DebugPhaseRows `on`: only the walk reads them.)
  if (const auto *Field = Result.Nodes.getNodeAs<FieldDecl>("annotatedField");
      Field && !Field->getType()->isDependentType() && DebugPhaseRows != "on")
    for (const FieldDecl *Walked : {Field, creditedEntryCleared(Field)})
      if (Walked && !Walked->getType()->isDependentType() &&
          walkedPhases(Walked) && !llvm::is_contained(WalkedMembers, Walked))
        WalkedMembers.push_back(Walked);
  // The class rule (checkEntriesOfClass) of a class that declares a pointer
  // member of either kind that holds entries of a member: DMibActorEntriesOf
  // or DMibActorEntryCleared, not a misuse.
  if (const auto *Field = Result.Nodes.getNodeAs<FieldDecl>("annotatedField");
      Field && (entriesOfDeclaration(Field) || creditedEntryCleared(Field)))
    checkEntriesOfClass(dyn_cast<CXXRecordDecl>(Field->getParent()));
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
          std::pair{AnnotationActorEntriesOf, "DMibActorEntriesOf"}})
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
  if (const auto *Ref = Result.Nodes.getNodeAs<DeclRefExpr>("functionRef")) {
    const auto *Function = cast<FunctionDecl>(Ref->getDecl());
    // Its phases, as of any function (a pointer to a function with a
    // parameter declared DMibStaticStorage or DMibActorEntriesOf is the new
    // engine's rows').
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
          std::pair{AnnotationActorEntriesOf, "DMibActorEntriesOf"}})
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
           AnnotationIntrusiveCollection},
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
    // Also to const: a pointer to an annotated member formed (B), which the
    // new engine's rows report.
    if (EntriesOfField)
      return;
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
    if (replacesHeld(Clear->getMethodDecl(), Record))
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
  if (Result.Nodes.getNodeAs<Expr>("flagSink")) {
    bPhaseFlagSinks = true;
    return;
  }
  if (const auto *Origin = Result.Nodes.getNodeAs<Expr>("holderOrigin")) {
    QualType Type = Origin->getType();
    if (isa<CXXThisExpr>(Origin))
      Type = Type->getPointeeType();
    checkEntriesUse(Origin, CWalked::holder(Origin, Type), 0, Context, 0,
                    nullptr);
    return;
  }
  if (const auto *Unlinking = Result.Nodes.getNodeAs<CallExpr>("unlinking")) {
    UnlinkingCalls.push_back(Unlinking);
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

void ActorPhaseCheck::onEndOfTranslationUnit() {
  // Nothing in a translation unit with an error that stops it from compiling
  // (CONTRACTS.md §5.6).
  // Before the new engine, which verifies the cleared pointers of the
  // removals they record.
  // (Not with the phase rows reporting, DebugPhaseRows: on: their sink 7.)
  if (Unit && DebugPhaseRows != "on")
    for (const CallExpr *Call : UnlinkingCalls)
      checkEntryUnlinking(Call, *Unit);
  UnlinkingCalls.clear();
  WalkedMembers.clear();
  if (Unit && hasUncompilableErrors(*Unit)) {
    if (!DebugExclusions.empty())
      llvm::outs() << "exclusion-engine not run: the translation unit has "
                      "errors\n";
  } else if (Unit)
    runNewEngine(*Unit);
  // The lowering of each root of the main file, with what each call does to
  // a listed container (DebugPhaseRows: dump).
  if (Unit && DebugPhaseRowsOption == "dump") {
    const SourceManager &SM = Unit->getSourceManager();
    flow::CLoweringStats Stats;
    Stats.Lists = &PhaseLists;
    for (const flow::CRoot &Root : flow::rootsOf(*Unit)) {
      const Decl *Owner = Root.Function
                              ? static_cast<const Decl *>(Root.Function)
                              : static_cast<const Decl *>(Root.Variable);
      if (Root.Default || !Owner ||
          !SM.isInMainFile(SM.getExpansionLoc(Owner->getLocation())))
        continue;
      if (const std::unique_ptr<flow::CFunctionIR> IR =
              flow::lowerRoot(Root, *Unit, Stats))
        flow::dumpIR(*IR, llvm::outs(), SM);
    }
  }
  ClearedRemovals.Sites.clear();
  ClearedRemovals.Met.clear();
  OwnerRemovals.clear();
  WalkReports.clear();
  if (bOwnActorConstructors)
    for (const Expr *Given : OwnActorUnknownConstructs)
      diag(Given->getExprLoc(),
           "what is given here to a construction may be given to a parameter "
           "declared to be the actor its function works for (%0), but the "
           "class it constructs can't be told; construct it as its class")
          << OwnActorMacro;
  OwnActorUnknownConstructs.clear();
  bOwnActorConstructors = false;
  bPhaseFlagSinks = false;
  Unit = nullptr;
}

static bool rootRemovesFrom(const Decl *Owner, const FieldDecl *Member,
                            ASTContext &Context);
static std::string diagnosticName(const NamedDecl *Named, ASTContext &Context);

void ActorPhaseCheck::runNewEngine(ASTContext &Context) {
  const bool bPhaseRows = DebugPhaseRows == "on" ||
                          DebugPhaseRows == "both" ||
                          DebugPhaseRows == "union";
  // The walk's removal events: without the phase rows, and in the `union`
  // mode with the rows' own (the cleared pointers are verified at the
  // removals either finds).
  const bool bWalkEvents = !bPhaseRows || DebugPhaseRows == "union";
  const llvm::ArrayRef<flow::CRow> Rules[] = {
      flow::staticStorageRows(), flow::actorEntriesOfRows(),
      flow::returnsPartRows(),   flow::notGivenBackRows(),
      flow::fixedMemberRows(),   flow::entryClearedRows(),
      flow::actorEntriesRows()};
  CEngineRun Run = runFlowEngine(
      Context,
      llvm::ArrayRef<llvm::ArrayRef<flow::CRow>>(Rules).drop_back(
          bPhaseRows ? 0 : 1),
      DebugExclusions,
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
        // The phase rows' members: declared DMibActorEntries, or named only
        // by a pointer declared DMibActorEntryCleared (of which only its
        // being given away is reported).
        // (Of a holder of a phase flag moved out, made again or ended: the
        // flag, declared DMibActorPhaseFlag; Assignment 84.)
        case flow::EAnnotation::ActorEntries:
          return Finding.Kind == flow::CRowFinding::EKind::PhaseFlag
                     ? flow::phaseFlagMember(Finding.Declared)
                     : flow::entriesFollowed(Finding.Declared);
        default:
          return staticStorageOfDeclaration(Finding.Declared);
        }
      },
      // The phase rule's own test, asked by the entries rule (CONTRACTS.md
      // §2.3 (a)): once per root and member. Also, without the phase rows, a
      // function that removes from the member by its own fresh key
      // (OwnerRemovals, the walk's record); the rows credit such a removal
      // per removal themselves (CVerification::entriesFreshKey).
      [&Context, this, bPhaseRows,
       Cache = std::make_shared<
           llvm::DenseMap<std::pair<const Decl *, const FieldDecl *>, bool>>()](
          const Decl *Owner, const FieldDecl *Member) {
        const auto [It, bNew] = Cache->try_emplace({Owner, Member}, false);
        if (bNew) {
          const Stmt *Body = Owner ? Owner->getBody() : nullptr;
          It->second =
              rootRemovesFrom(Owner, Member, Context) ||
              (!bPhaseRows && Body &&
               OwnerRemovals.contains(
                   {enclosingPhaseFunction(Body, Context), Member}));
        }
        return It->second;
      },
      // With the phase rows, their removals are the events the cleared
      // pointers are verified against (Assignment 61 item 3): the walk's
      // record isn't used, but in the `union` mode, where both are.
      &CastAwayConst, nullptr, bWalkEvents ? &ClearedRemovals : nullptr,
      bPhaseRows ? &PhaseLists : nullptr,
      // The `union` mode: the entries rule's credits also see the removals
      // the walk accepts by the call's own fresh key (OwnerRemovals), the
      // rows' fresh keys aside: a credit holds only where neither engine
      // finds a removal.
      DebugPhaseRows == "union"
          ? std::function<bool(const Decl *, const FieldDecl *)>(
                [this](const Decl *Owner, const FieldDecl *Member) {
                  const Stmt *Body = Owner ? Owner->getBody() : nullptr;
                  return Body && Unit &&
                         OwnerRemovals.contains(
                             {enclosingPhaseFunction(Body, *Unit), Member});
                })
          : std::function<bool(const Decl *, const FieldDecl *)>(),
      // The debug modes `dump` and `reasons`: each silent outcome of the
      // phase rows' judgements (Assignment 75), listed below.
      DebugPhaseRowsOption == "dump" || DebugPhaseRowsOption == "reasons"
          ? std::function<void(const flow::CSilence &)>(
                [this](const flow::CSilence &Silence) {
                  Silences.push_back(Silence);
                })
          : std::function<void(const flow::CSilence &)>(),
      // (Assignment 84) With the phase rows: where the unit has a sink of a
      // holder of a phase flag, they run, annotated collections or not.
      bPhaseRows && bPhaseFlagSinks);
  // (The debug modes `dump` and `reasons`: each root's silent outcomes, by
  // reason, with the instruction's position: its block and index in the
  // root's IR, and its source.)
  if (!Silences.empty()) {
    const SourceManager &SM = Context.getSourceManager();
    std::set<std::string> Lines;
    for (const flow::CSilence &Each : Silences) {
      std::string Root = "?";
      if (const auto *Named = dyn_cast_or_null<NamedDecl>(Each.Root))
        Root = Named->getQualifiedNameAsString();
      std::string Where = "-";
      if (const auto *At = static_cast<const Stmt *>(Each.At))
        Where = SM.getExpansionLoc(At->getBeginLoc()).printToString(SM);
      Lines.insert("silent-reason " + Where + " " +
                   flow::silentName(Each.Reason).str() + " b" +
                   std::to_string(Each.Block) + "." +
                   std::to_string(Each.Index) + " " + Root);
    }
    for (const std::string &Line : Lines)
      llvm::outs() << Line << "\n";
    Silences.clear();
  }
  // A removal no verified root has an instruction of (code the engine
  // refused, or a removal it doesn't lower as a call or a construction, like
  // a pointer to the member formed): nothing verified that the pointers are
  // cleared there.
  if (Run.bRan && bWalkEvents) {
    std::vector<std::tuple<SourceLocation, const FieldDecl *, const Stmt *>>
        Unmet;
    for (const auto &[Site, Members] : ClearedRemovals.Sites)
      if (!ClearedRemovals.Met.contains(Site))
        for (const FieldDecl *Member : Members)
          Unmet.push_back({Site->getBeginLoc(), Member, Site});
    llvm::sort(Unmet, [&](const auto &A, const auto &B) {
      return Context.getSourceManager().isBeforeInTranslationUnit(
          std::get<0>(A), std::get<0>(B));
    });
    for (const auto &[At, Member, Site] : Unmet) {
      recordWalkReport(Member, At, EWalkKind::Cleared, Site);
      for (const FieldDecl *Pointer : entryClearedPointers(Member))
        diag(At, "%0 can lose an entry here in a way that isn't followed, so "
                 "nothing verifies that %1, declared to be cleared with the "
                 "entry it points to (%2), is cleared in the same synchronous "
                 "step; remove the entry by a call on %0 itself")
            << Member << Pointer
            << flow::annotationName(flow::EAnnotation::ActorEntryCleared);
    }
  }
  // One defect, one report (the ninth review's message 7; the rows alone): a
  // hand-out that a removal of the same member is reached through, its view
  // put in the local whose pointer the removal loads, or its conversion the
  // value the removal is given, is a note of the removal's report.
  llvm::DenseMap<size_t, llvm::SmallVector<size_t, 1>> NotesOf;
  llvm::DenseSet<size_t> Noted;
  if (DebugPhaseRows == "on")
    for (size_t i = 0; i < Run.Findings.size(); ++i) {
      const CStaticFinding &HandOut = Run.Findings[i];
      if (HandOut.Annotation != flow::EAnnotation::ActorEntries ||
          HandOut.Kind != EStaticKind::Changed ||
          HandOut.HandOut == flow::EHandOut::None ||
          (!HandOut.ThroughLocal && !HandOut.ThroughValue))
        continue;
      for (size_t j = 0; j < Run.Findings.size(); ++j) {
        const CStaticFinding &Removal = Run.Findings[j];
        if (j == i || Removal.Annotation != HandOut.Annotation ||
            Removal.Kind != EStaticKind::Changed ||
            Removal.HandOut != flow::EHandOut::None ||
            Removal.Declared != HandOut.Declared ||
            !((HandOut.ThroughLocal &&
               HandOut.ThroughLocal == Removal.ThroughLocal) ||
              (HandOut.ThroughValue &&
               HandOut.ThroughValue == Removal.ThroughValue)))
          continue;
        NotesOf[j].push_back(i);
        Noted.insert(i);
        break;
      }
    }
  for (size_t i = 0; i < Run.Findings.size(); ++i) {
    if (Noted.contains(i))
      continue;
    reportStatic(Run.Findings[i], Context);
    if (const auto It = NotesOf.find(i); It != NotesOf.end())
      for (const size_t Note : It->second) {
        const CStaticFinding &HandOut = Run.Findings[Note];
        diag(HandOut.At,
             "%0 %select{is put here in %2|has its address converted "
             "here}1, through which it loses entries there",
             DiagnosticIDs::Note)
            << HandOut.Declared
            << (HandOut.HandOut == flow::EHandOut::Converted)
            << (HandOut.HandOutTo ? diagnosticName(HandOut.HandOutTo, Context)
                                  : std::string());
      }
  }
}

/// \p Named as a diagnostic names it, quoted, with each lambda in its
/// template arguments named by its line, never by a path (the ninth review's
/// message 6): `'f_BatchMap<(the lambda at line 61)>'`.
static std::string diagnosticName(const NamedDecl *Named,
                                  ASTContext &Context) {
  std::string Name;
  llvm::raw_string_ostream Stream(Name);
  Named->getNameForDiagnostic(Stream, Context.getPrintingPolicy(),
                              /*Qualified=*/false);
  static const llvm::Regex Lambda("\\(lambda at [^()]*:([0-9]+):[0-9]+\\)");
  llvm::SmallVector<llvm::StringRef, 2> Matches;
  std::string Rest = Name, Result;
  while (Lambda.match(Rest, &Matches)) {
    const size_t At = Matches[0].data() - Rest.data();
    Result += Rest.substr(0, At) + "(the lambda at line " + Matches[1].str() +
              ")";
    Rest = Rest.substr(At + Matches[0].size());
  }
  return "'" + Result + Rest + "'";
}

void ActorPhaseCheck::reportStatic(const CStaticFinding &Each,
                                   ASTContext &Context) {
  switch (Each.Kind) {
  // (Assignment 84) The phase flags' rule for a holder of a phase flag moved
  // out, made again where it is, or ended by `delete`, wherever the phase
  // rows reach it: the texts the holder walk had (checkMovedOut,
  // checkFlagHolderAssignment). Only with DebugPhaseRows `on`; in the other
  // modes the walk reports them.
  case EStaticKind::PhaseFlag:
    if (DebugPhaseRows != "on")
      return;
    if (Each.bFlagMovedOut)
      diag(Each.At,
           "moving the object out takes %0, the flag of a phase, which is "
           "only ever set to true, so that what runs in the phase can rely on "
           "it staying set")
          << Each.Declared;
    else
      diag(Each.At,
           "assigning the object overwrites %0, the flag of a phase, which is "
           "only ever set to true, so that what runs in the phase can rely on "
           "it staying set")
          << Each.Declared;
    return;
  case EStaticKind::Changed:
  case EStaticKind::HolderChanged: {
    // The phase rows (DebugPhaseRows): the walk's texts of a change
    // (checkChange), prefixed in the mode that reports both.
    if (Each.Annotation == flow::EAnnotation::ActorEntries) {
      const auto *Field = dyn_cast_or_null<FieldDecl>(Each.Declared);
      // (The `union` mode: the walk's report of the member on that line
      // stands alone.)
      if (DebugPhaseRows == "union" &&
          walkReported(Field, Each.At, EWalkKind::Changed, Each.Site))
        return;
      const std::optional<unsigned> Phases =
          Field ? annotatedPhases(Field, AnnotationActorEntries)
                : std::nullopt;
      if (!Phases)
        return;
      // (fixedWhere names every root kind; never a null declaration in the
      // text: the member's class.)
      assert(Each.Where && "a phase rows finding names where it is");
      const NamedDecl *Where = Each.Where ? Each.Where : Field->getParent();
      const std::string WhereName = diagnosticName(Where, Context);
      const unsigned EntryPhases = *Phases & ~ActorPhase_Owner;
      const StringRef Prefix =
          DebugPhaseRows == "both" ? "phase rows: " : "";
      // A hand-out judged as a change where it is made (R2's list): what
      // happened, then the rule (the ninth review's messages 3 to 5, 8;
      // MESSAGES.md's hand-out rows). Owner is no phase: it is named by its
      // own clause.
      if (Each.HandOut != flow::EHandOut::None) {
        std::string Format = "%0%1 ";
        switch (Each.HandOut) {
        case flow::EHandOut::None:
        case flow::EHandOut::Kept:
          Format += "is kept here in memory that outlives %3, through which "
                    "it can lose entries later";
          break;
        case flow::EHandOut::KeptInMember:
          Format += "is kept here in the member %2, through which it can "
                    "lose entries after %3 returns";
          break;
        case flow::EHandOut::KeptByObject:
          Format += Each.HandOutTo
                        ? "is kept here by the %2 constructed from it, which "
                          "can remove from it after %3 returns"
                        : "is kept here by the object constructed from it, "
                          "which can remove from it after %3 returns";
          break;
        case flow::EHandOut::PutInCaptured:
          Format += Each.HandOutTo
                        ? "is put here in %2, which a lambda captures by "
                          "reference and can use after this"
                        : "is put here in a local that a lambda captures by "
                          "reference and can use after this";
          break;
        case flow::EHandOut::Captured:
          Format += "is captured here by %2, which can run after %3 returns";
          break;
        case flow::EHandOut::Given:
          Format += Each.HandOutTo
                        ? "is given here by non-const reference or pointer "
                          "to %2, which may remove from it"
                        : "is given here by non-const reference or pointer to "
                          "a function that may remove from it";
          break;
        case flow::EHandOut::Returned:
          Format += "is returned here by non-const reference or pointer, so "
                    "the callers of %3 can remove from it anywhere";
          break;
        // (Assignment 83, T1 and T7) A local whose address leaves.
        case flow::EHandOut::PutInEscaped:
          if (Each.HandOutVia) {
            std::string Via = diagnosticName(Each.HandOutVia, Context);
            std::string Escaped;
            for (const char C : Via)
              Escaped += C == '%' ? std::string("%%") : std::string(1, C);
            Format += "is put here in %2, whose address is given to " +
                      Escaped +
                      ", which can keep it, through which it can lose "
                      "entries later";
          } else if (Each.bLocalEscapes)
            Format += "is put here in %2, whose address is kept where the "
                      "check doesn't follow it, through which it can lose "
                      "entries later";
          else
            Format += "is put here in a member of the local %2, which the "
                      "check doesn't follow, through which it can lose "
                      "entries later";
          break;
        case flow::EHandOut::Converted:
          Format += Each.HandOutType.isNull()
                        ? "has its address converted here, through which it "
                          "can be changed anywhere"
                        : "has its address converted here to %2, through "
                          "which it can be changed anywhere";
          break;
        }
        std::string What;
        if (Each.HandOut == flow::EHandOut::Captured) {
          const SourceManager &SM = Context.getSourceManager();
          What = Each.HandOutClosure
                     ? "the lambda at line " +
                           std::to_string(SM.getExpansionLineNumber(
                               Each.HandOutClosure->getLocation()))
                     : "a lambda";
        } else if (Each.HandOut == flow::EHandOut::Converted &&
                   !Each.HandOutType.isNull())
          What = "'" +
                 Each.HandOutType.getAsString(Context.getPrintingPolicy()) +
                 "'";
        else if (Each.HandOutTo)
          What = diagnosticName(Each.HandOutTo, Context);
        if (!*Phases)
          Format += "; it is declared to never lose entries, but is changed "
                    "here in %3 by this; use a pointer or reference to const";
        else if (!EntryPhases)
          Format += "; it is declared to lose entries only by the calls that "
                    "added them, but is changed here in %3 by this; use a "
                    "pointer or reference to const";
        else
          Format += "; it is declared to lose entries only in %4, but is "
                    "changed here in %3 by this; do this only in a function "
                    "of %select{that phase|those phases}5 (DMibActorPhase), "
                    "or use a pointer or reference to const";
        diag(Each.At, Format)
            << Prefix << Field << What << WhereName << phaseNames(EntryPhases)
            << (llvm::popcount(EntryPhases) > 1);
        return;
      }
      // (Assignment 83, T4 to T6) What else the change's text says.
      std::string Also;
      if (Each.Detail == flow::EChangeDetail::Holder && Each.Holder)
        Also = Each.bHolderOwner
                   ? ", where the owner " +
                         diagnosticName(Each.Holder, Context) +
                         ", which may hold the last reference to it, is "
                         "cleared or replaced"
                   : ", where " + diagnosticName(Each.Holder, Context) +
                         ", which holds it, is replaced or ended";
      else if (Each.Detail == flow::EChangeDetail::OtherObject)
        Also = ", on another object than the one " + WhereName +
               " runs on";
      std::string Escaped;
      for (const char C : Also)
        Escaped += C == '%' ? std::string("%%") : std::string(1, C);
      Also = Escaped;
      if (Each.Detail == flow::EChangeDetail::OtherObject && *Phases &&
          (*Phases & ~ActorPhase_Owner))
        diag(Each.At,
             "%0%1 is declared to lose entries only in %2, but is changed "
             "here in %3" + Also +
                 "; a function of %select{that phase|those phases}4 "
                 "(DMibActorPhase) may change it only on its own object")
            << Prefix << Field << phaseNames(EntryPhases) << WhereName
            << (llvm::popcount(EntryPhases) > 1);
      else if (Each.Detail == flow::EChangeDetail::FreshNotAdded &&
               !EntryPhases)
        diag(Each.At, "%0%1 is declared to lose entries only by the calls "
                      "that added them, but is changed here in %2; the key "
                      "was made here for it, but no entry was added with "
                      "that key in %2")
            << Prefix << Field << WhereName;
      else if (Each.Detail == flow::EChangeDetail::FreshNotAdded)
        diag(Each.At,
             "%0%1 is declared to lose entries only in %2, but is changed "
             "here in %3; change it in a function of %select{that "
             "phase|those phases}4 (DMibActorPhase); the key was made here "
             "for it, but no entry was added with that key in %3")
            << Prefix << Field << phaseNames(EntryPhases) << WhereName
            << (llvm::popcount(EntryPhases) > 1);
      else if (!*Phases)
        diag(Each.At, "%0%1 is declared to never lose entries, but is "
                      "changed here in %2" + Also +
                          "; remove its entries only in its constructor or "
                          "destructor")
            << Prefix << Field << WhereName;
      else if (!EntryPhases)
        diag(Each.At, "%0%1 is declared to lose entries only by the calls "
                      "that added them, but is changed here in %2" + Also +
                          "; remove only the entry this call added, by its "
                          "fresh key")
            << Prefix << Field << WhereName;
      else
        diag(Each.At,
             "%0%1 is declared to lose entries only in %2, but is changed "
             "here in %3" + Also +
                 "; change it in a function of %select{that phase|those "
                 "phases}4 (DMibActorPhase)%select{|, or remove only the "
                 "entry this call added, by its fresh key}5")
            << Prefix << Field << phaseNames(EntryPhases) << WhereName
            << (llvm::popcount(EntryPhases) > 1)
            << ((*Phases & ActorPhase_Owner) != 0);
      return;
    }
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
    // The phase rows' hand-out to what isn't followed (DebugPhaseRows): the
    // walk's text (reportGivenAway).
    if (Each.Annotation == flow::EAnnotation::ActorEntries) {
      if (DebugPhaseRows == "union" &&
          walkReported(dyn_cast_or_null<FieldDecl>(Each.Declared), Each.At,
                       EWalkKind::GivenAway, Each.Site))
        return;
      // (Given to a call: the callee it is given to, as the walk's text names
      // it (the ninth review's message 1): a function or constructor the
      // call's written callee names; none through a pointer.)
      const NamedDecl *To = nullptr;
      if (const auto *Call = dyn_cast_or_null<CallExpr>(Each.Site)) {
        if (const Expr *Callee = Call->getCallee();
            Callee && Callee->getBeginLoc().isValid() &&
            !Callee->IgnoreImplicit()->getBeginLoc().isMacroID())
          To = dyn_cast_or_null<NamedDecl>(Call->getCalleeDecl());
      } else if (const auto *Construct =
                     dyn_cast_or_null<CXXConstructExpr>(Each.Site))
        To = Construct->getConstructor();
      // (An Objective-C message send: its method, by its selector.)
      else if (const auto *Message = dyn_cast_or_null<ObjCMessageExpr>(Each.Site))
        To = Message->getMethodDecl();
      // (Assignment 83, T2) A handle of it kept in a member (H9 with H2).
      if (Each.HandOut == flow::EHandOut::KeptInMember && Each.HandOutTo) {
        diag(Each.At, "%0%1 is kept here in the member %2 by an iterator or "
                      "a view of it, and so is given away here where the "
                      "check can't follow it, so removals from it can't be "
                      "checked (DMibActorEntries); use it only through what "
                      "the check follows")
            << StringRef(DebugPhaseRows == "both" ? "phase rows: " : "")
            << Each.Declared << diagnosticName(Each.HandOutTo, Context);
        return;
      }
      diag(Each.At, "%0%1 is given away here%select{|, to %3,}2 where the "
                    "check can't follow it, so removals from it can't be "
                    "checked (DMibActorEntries); use it only through what the "
                    "check follows")
          << StringRef(DebugPhaseRows == "both" ? "phase rows: " : "")
          << Each.Declared << (To != nullptr)
          << (To ? diagnosticName(To, Context) : std::string());
      return;
    }
    // A removal from the member a pointer is declared to be cleared with
    // (DMibActorEntryCleared), without the clearing in its step.
    if (Each.Annotation == flow::EAnnotation::ActorEntryCleared &&
        Each.Kind == CEngineFinding::EKind::Unproven) {
      // (The phase rows: a pointer to the member formed, through which a
      // removal isn't followed. In the `union` mode the walk's report of a
      // removal it found there that nothing verified stands alone.)
      const FieldDecl *Member = entryClearedDeclaration(Each.Declared);
      if (DebugPhaseRows == "union" &&
          walkReported(Member, Each.At, EWalkKind::Cleared, Each.Site))
        return;
      diag(Each.At, "%0 can lose an entry here in a way that isn't followed, "
                    "so nothing verifies that %1, declared to be cleared with "
                    "the entry it points to (%2), is cleared in the same "
                    "synchronous step; remove the entry by a call on %0 itself")
          << Member << Each.Declared
          << flow::annotationName(flow::EAnnotation::ActorEntryCleared);
      return;
    }
    if (Each.Annotation == flow::EAnnotation::ActorEntryCleared) {
      assert(Each.Where && "a cleared pointer's finding names where it is");
      diag(Each.At, "%0 loses an entry here in %select{|a lambda in |the "
                    "initializer of }1%2, but %3, declared to be cleared with "
                    "the entry it points to (%4), isn't cleared in the same "
                    "synchronous step; before any suspension or call, set it "
                    "to null, or set it to null where it is the removed "
                    "entry")
          << entryClearedDeclaration(Each.Declared) << Each.WhereKind
          << (Each.Where ? Each.Where
                         : static_cast<const NamedDecl *>(
                               entryClearedDeclaration(Each.Declared)))
          << Each.Declared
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
  case EStaticKind::Refused: {
    // (The `union` mode: a root the walk's rules refuse too is reported as
    // without the phase rows, the walk's refusal alone; one only the rows
    // refuse names them.)
    llvm::SmallVector<flow::EAnnotation, 4> Rules = Each.Rules;
    if (DebugPhaseRows == "union" &&
        llvm::any_of(Rules, [](flow::EAnnotation Rule) {
          return Rule != flow::EAnnotation::ActorEntries;
        }))
      llvm::erase(Rules, flow::EAnnotation::ActorEntries);
    if (Each.Declared)
      diag(Each.At, "%0 is not analysed by the malterlib checks because it "
                    "uses %1; nothing in it is verified or credited (%2)")
          << diagnosticDecl(Each.Declared) << Each.Reason
          << ruleNames(Rules);
    else
      diag(Each.At, "this is not analysed by the malterlib checks because it "
                    "uses %0; nothing in it is verified or credited (%1)")
          << Each.Reason << ruleNames(Rules);
    // (The phase rule's own refusals: what to do, as actor-phase.rst section
    // 6 says for each reason; the ninth review's message 10.)
    if (llvm::is_contained(Rules, flow::EAnnotation::ActorEntries)) {
      const StringRef Reason = Each.Reason;
      const char *Advice =
          Reason.starts_with("code whose solve exceeds the phase rule's work")
              ? "split the function, or raise the option PhaseWorkBudget"
          : Reason.starts_with("code whose solve exceeds the phase rule's "
                               "place")
              ? "split the function, or raise the option PhasePlaceBudget"
          : Reason.starts_with("a call of a function whose summary exceeds")
              ? "split the callee, or raise the options PhaseWorkBudget and "
                "PhasePlaceBudget"
          : Reason.starts_with("a chain of pointers longer than the solver")
              ? "reach the holder through a local pointer, or through fewer "
                "pointers"
          : Reason.starts_with("an object made or set by code that keeps a "
                               "view")
              ? "give the place a name, a named member of a named class"
              : nullptr;
      if (Advice)
        diag(Each.At, "to have it analysed, %0", DiagnosticIDs::Note)
            << Advice;
    }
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

/// The flags of phases an object of \p Type holds, each of them, or with
/// \p First only the first: the one definition the phase rows' holder
/// judgement shares (flow::phaseHeldFlags).
static void heldPhaseFlags(QualType Type,
                           llvm::SmallVectorImpl<const FieldDecl *> &Flags,
                           bool First = false) {
  flow::phaseHeldFlags(Type, Flags, First);
}

static const FieldDecl *heldPhaseFlag(QualType Type) {
  llvm::SmallVector<const FieldDecl *, 1> Flags;
  heldPhaseFlags(Type, Flags, /*First=*/true);
  return Flags.empty() ? nullptr : Flags.front();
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


namespace {
/// Of each type, whether an object of it holds annotated collections or
/// phase flags (holdsWalkedType), of the translation unit.
struct CHolderTypes {
  llvm::DenseMap<const Type *, bool> Holds;
};
} // namespace

/// Whether an object of \p Type holds annotated collections or phase flags
/// (heldCollections, heldPhaseFlag), once per type of the translation unit.
static bool holdsWalkedType(QualType Type, const ASTContext &Context) {
  Type = Type.getCanonicalType().getUnqualifiedType();
  if (Type->isDependentType() ||
      !Type->getBaseElementTypeUnsafe()->isRecordType())
    return false;
  auto [It, bNew] =
      astCache<CHolderTypes>(Context).Holds.try_emplace(Type.getTypePtr(),
                                                        false);
  if (bNew) {
    llvm::SmallVector<const FieldDecl *, 4> Collections;
    heldCollections(Type, Collections);
    It->second = !Collections.empty() || heldPhaseFlag(Type);
  }
  return It->second;
}

/// Whether \p Method, a const member function of an owning pointer of
/// OwnerTypes (ownedType), gives what it owns by pointer or reference:
/// `f_Get`, `operator->`, `operator*`.
static bool givesOwned(const CXXMethodDecl *Method) {
  const QualType Owned = ownedType(Method->getParent());
  // One that gives it up, `f_Detach()`, is itself what ends or hands it over.
  if (Owned.isNull() || !Method->isConst())
    return false;
  const QualType Result = Method->getReturnType();
  if (!Result->isPointerType() && !Result->isReferenceType())
    return false;
  return Result->getPointeeType().getCanonicalType().getUnqualifiedType() ==
         Owned.getCanonicalType().getUnqualifiedType();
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
  // A Member of a class that isn't a listed container.
  case EEntriesOfMisuse::Unlisted:
    if (const Decl *Written = writtenDeclaration(Declared, Context);
        WrittenMisuses.insert({Written->getCanonicalDecl(), 42}).second)
      reportUnlisted(cast<NamedDecl>(Written),
                     ("DMibActorEntriesOf(" + Of->getName() + ")").str(), Of,
                     Of->getType());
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

void ActorPhaseCheck::reportUnlisted(const NamedDecl *Written,
                                     StringRef Annotation,
                                     const FieldDecl *Member, QualType Type) {
  diag(Written->getLocation(),
       "%0 is declared %1, but %select{its type|the type of %3}2, %4, is not "
       "a container the options file lists, which is a misuse: it credits "
       "nothing; annotate the container members inside it, or list the class "
       "(NodeStableContainers / OwnerTypes) if its functions keep the lists' "
       "promises")
      << Written << Annotation << (Member != nullptr)
      << (Member ? static_cast<const NamedDecl *>(Member) : Written)
      << Type;
}

void ActorPhaseCheck::checkEntryClearedDeclaration(const Decl *Declared,
                                                   ASTContext &Context) {
  const EEntryClearedMisuse Misuse = entryClearedMisuse(Declared, Context);
  if (Misuse == EEntryClearedMisuse::None)
    return;
  // Once, at the written declaration (of an instantiated member, its
  // pattern's).
  const Decl *Written = writtenDeclaration(Declared, Context);
  if (!WrittenMisuses.insert({Written->getCanonicalDecl(), 40}).second)
    return;
  const auto *Named = dyn_cast<NamedDecl>(Written);
  if (!Named)
    return;
  const StringRef Member = entryClearedName(Declared).value_or("");
  if (Misuse == EEntryClearedMisuse::Unlisted) {
    reportUnlisted(Named,
                   (flow::annotationName(flow::EAnnotation::ActorEntryCleared) +
                    "(" + Member + ")")
                       .str(),
                   entryClearedDeclaration(Declared),
                   entryClearedDeclaration(Declared)->getType());
    return;
  }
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
  case EEntryClearedMisuse::Unlisted:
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
                                                bool Pointee, bool Destroys,
                                                bool bWalk) {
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
  // with it its entries: the walk's (with DebugPhaseRows `on`, the phase rows'
  // sinks 3 to 6).
  if (const auto *Member = dyn_cast<MemberExpr>(Target->IgnoreParenImpCasts());
      DebugPhaseRows != "on" &&
      (!Member || !walkedPhases(Member->getMemberDecl())))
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
  // (The holder walk's placement or `delete`: with DebugPhaseRows `on` the
  // phase rows report the flags it holds, Assignment 84.)
  if (bWalk && DebugPhaseRows == "on")
    return;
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

/// Whether \p Member, a data member of a collection named from outside it,
/// is only read: through the members it holds by value and parentheses, its
/// value loaded or discarded, bound to a reference to const, a const member
/// function called on it, or of a const type. Anything else (assigned, incremented,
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
    // Discarded, `(void)mp_List.m_nCount`.
    if (const auto *Cast = Parent.get<ExplicitCastExpr>())
      return Cast->getCastKind() == CK_ToVoid;
    if (const auto *Variable = Parent.get<VarDecl>())
      return Variable->getType()->isReferenceType() &&
             Variable->getType().getNonReferenceType().isConstQualified();
    return false;
  }
  return false;
}

void ActorPhaseCheck::checkDataMember(const MemberExpr *Member,
                                      const FieldDecl *Data,
                                      const CWalked &Walked, unsigned Phases,
                                      ASTContext &Context, int Depth,
                                      const Expr *Object) {
  // Named from outside its member functions, `mp_List.mp_pFirst = nullptr`:
  // its implementation, changed where it isn't only read (readOnlyUse).
  if (!readOnlyUse(Member, Context)) {
    checkChange(Member, Object, nullptr, Walked, Phases, Context);
    return;
  }
  // A pointer or reference member to what isn't const (not a function), only
  // read: to the collection itself, the collection again; to anything else, a
  // node it links or another object, what is changed through it can't be
  // followed. Loaded, compared or pointed elsewhere, it changes nothing.
  const QualType Type = Data->getType();
  if ((Type->isReferenceType() || Type->isPointerType()) &&
      !Type->getPointeeType()->isFunctionType() && !pointsToConst(Type))
    checkEntriesUse(Member,
                    changeableCollection(Type, Walked.record())
                        ? Walked
                        : Walked.of(Type->getPointeeType(),
                                    /*Unfollowable=*/true),
                    Phases, Context, Depth + 1, Object);
}

void ActorPhaseCheck::checkEntriesUse(const Expr *Use, const CWalked &Walked,
                                      unsigned Phases, ASTContext &Context,
                                      int Depth, const Expr *Object) {
  if (stackNearlyExhausted())
    return withStack([&] { checkEntriesUse(Use, Walked, Phases, Context, Depth, Object); });
  // The phase rows follow the collections and the holders instead
  // (DebugPhaseRows: on): the walk doesn't run (the rows credit a removal by
  // the root's own fresh key per removal themselves, and judge the phase
  // flags a holder holds, Assignment 84).
  if (Depth == 0 && DebugPhaseRows == "on")
    return;
  // Also an alias of it that isn't run, `if constexpr (false)
  // Items.f_Clear()`.
  if (!runsWhereItIs(Use, Context))
    return;
  // Past a chain of aliases longer than is followed, what is done with it
  // can't be told, so it may change it.
  if (Depth > 64) {
    checkChange(Use, Object, nullptr, Walked, Phases, Context);
    return;
  }
  // Of a holder (CWalked::Holder): what it reaches that writes its bytes,
  // makes an object there or ends it, or views its representation.
  if (Walked.Holder && holderSink(Use, Walked, Context))
    return;
  const Expr *Child = nullptr;
  DynTypedNode Parent = parentOf(Use, Context, Child);
  // The object whose collection it is; an alias of the collection keeps the
  // object of what it was made from.
  if (const auto *Member = dyn_cast<MemberExpr>(Use);
      Member && Member->getMemberDecl() == Walked.Field)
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
      if (Walked.Holder && holderSink(Conditional, Walked, Context))
        return;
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
      if (Walked.Holder && holderSink(Offset, Walked, Context))
        return;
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
  // A pointer to it given to `delete`, which ends it, or cast to an integer,
  // `reinterpret_cast<umint>(pItems)`, through which it can be changed
  // where it isn't followed.
  if (Parent.get<CXXDeleteExpr>()) {
    checkChange(Parent.get<Expr>(), Object, nullptr, Walked, Phases, Context);
    return;
  }
  if (const auto *Cast = Parent.get<ExplicitCastExpr>();
      Cast && Child->getType()->isPointerType() &&
      Cast->getType()->isIntegralOrEnumerationType() &&
      !Cast->getType()->isBooleanType()) {
    checkChange(Cast, Object, nullptr, Walked, Phases, Context,
                /*Kept=*/true);
    return;
  }
  if (const auto *Unary = Parent.get<UnaryOperator>();
      Unary && Unary->getOpcode() == UO_Deref) {
    checkEntriesUse(Unary, Walked, Phases, Context, Depth + 1, Object);
    return;
  }
  // So is indexing the pointer, `p[0]`.
  if (const auto *Subscript = Parent.get<ArraySubscriptExpr>();
      Subscript && Child->getType()->isPointerType()) {
    checkEntriesUse(Subscript, Walked, Phases, Context, Depth + 1, Object);
    return;
  }

  // A member function called on it, implicit or explicit object alike
  // (CMemberCall), or only named: what the lists say it does
  // (listEffectOf), done (followEffect).
  auto CheckMethod = [&](const CXXMethodDecl *Method, CMemberCall Call,
                         const Expr *Named) {
    followEffect(listEffectOf(listUse(Method, Call, EListReceiver::Collection,
                                      Walked),
                              lists(), Context),
                 Call, Named, Method, Walked, Phases, Context, Object, Depth);
  };
  // Of a holder, only an owning pointer's accessor of what it owns,
  // `mp_pState.f_Get()`, `*mp_pState` or `mp_pState->`, gives it on (what
  // its members do is their own walk's).
  if (Walked.Holder) {
    const CMemberCall Called = receiverCallOf(Parent, Child, Context);
    const auto *Operator = Parent.get<CXXOperatorCallExpr>();
    const CallExpr *Accessor =
        Called ? Called.call()
               : (Operator && Operator->getNumArgs() >= 1 &&
                          Operator->getArg(0) == Child
                      ? Operator
                      : nullptr);
    const auto *Method =
        Accessor ? dyn_cast_or_null<CXXMethodDecl>(Accessor->getDirectCallee())
                 : nullptr;
    if (Method && givesOwned(Method)) {
      checkEntriesUse(Accessor, Walked, Phases, Context, Depth + 1, Object);
      return;
    }
    if (Accessor || Parent.get<MemberExpr>())
      return;
  }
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
    else if (const auto *Data = dyn_cast<FieldDecl>(Member->getMemberDecl()))
      checkDataMember(Member, Data, Walked, Phases, Context, Depth, Object);
    return;
  }
  // Returning a non-const reference or pointer to it lets the caller change
  // it anywhere.
  if (Parent.get<ReturnStmt>() || Parent.get<CoreturnStmt>()) {
    const QualType Type = returnedType(Parent, Use, Context);
    if (!Type.isNull() && (Type->isReferenceType() || Type->isPointerType()) &&
        !pointsToConst(Type))
      checkChange(Use, Object, nullptr, Walked, Phases, Context);
    return;
  }
  if (const auto *Call = Parent.get<CXXOperatorCallExpr>();
      Call && Call->getNumArgs() >= 1 && Call->getArg(0) == Child &&
      isa_and_nonnull<CXXMethodDecl>(Call->getDirectCallee())) {
    // A member operator of the collection: what the lists say it does
    // (listEffectOf: assigning, consuming, moving the elements of a buffer
    // owner and the operators that aren't lookups, additions or value
    // operators change it).
    CheckMethod(cast<CXXMethodDecl>(Call->getDirectCallee()),
                CMemberCall::of(Call, /*Operators=*/true), nullptr);
    return;
  }
  // The address of it, `std::addressof(mp_Items)`, is like `&mp_Items`.
  // Passed on to be changed: by a non-const reference, like to fg_Move or
  // fg_Swap, but not to what only makes a fresh key of it, like fg_RandomID.
  if (const auto *Call = Parent.get<CallExpr>(); Call && !isAddressOfCall(Call)) {
    const FunctionDecl *Callee = Call->getDirectCallee();
    // Of a holder, a function given its address that gives back a pointer to
    // its class may give back the address, `std::to_address(pState)`,
    // `std::launder(pState)`: followed; what else a function does with it is
    // its own body's.
    if (Walked.Holder) {
      // A move or forward function gives it back, `fg_Move(mp_State)`, as
      // what is moved out where it is bound (holderSink).
      if (Call->getNumArgs() == 1 && isMoveOrForwardFunction(calleeName(Call))) {
        checkEntriesUse(Call, Walked, Phases, Context, Depth + 1, Object);
        return;
      }
      if (Child->getType()->isPointerType() && Call->getType()->isPointerType() &&
          Context.hasSameUnqualifiedType(Call->getType()->getPointeeType(),
                                         Child->getType()->getPointeeType()))
        checkEntriesUse(Call, Walked, Phases, Context, Depth + 1, Object);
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
      // What the lists say of a function given it (listEffectOf): a fresh
      // key made of it, which only reads it; a free `begin(Container)`, like
      // a loop over the collection uses, which gives an iterator; a listed
      // container's copy, `Out = mp_Items`; else what the parameter's
      // declaration says, below.
      CListUse Use = listUse(Callee, CMemberCall(), EListReceiver::Collection,
                             Walked);
      Use.Operand = EListOperand::Argument;
      Use.iParameter = iArgument - Offset;
      Use.Given = Child;
      switch (listEffectOf(Use, lists(), Context).Effect) {
      case EListEffect::Lookup:
        return;
      case EListEffect::MakesIterator:
        checkIterator(Call, Walked, Phases, Context, Object, 0);
        return;
      case EListEffect::Copies:
        continue;
      case EListEffect::UnlinksEntry:
      case EListEffect::NotListed:
      case EListEffect::Consumes:
      case EListEffect::ConstObject:
      case EListEffect::MovesElements:
      case EListEffect::Removes:
      case EListEffect::Adds:
      case EListEffect::MakesValue:
      case EListEffect::IsCollection:
      case EListEffect::MakesView:
      case EListEffect::GivesUnfollowed:
      case EListEffect::Virtual:
      case EListEffect::GivenCallable:
      case EListEffect::ElementAccess:
      case EListEffect::Harmless:
        break;
      }
      // By a non-const reference, or a pointer to it, like an alias
      // `auto *pItems = &mp_Items` given on.
      if (Type.isNull() ||
          (Type->isReferenceType() &&
           !Type.getNonReferenceType().isConstQualified()) ||
          (Type->isPointerType() && !pointsToConst(Type) &&
           Child->getType()->isPointerType())) {
        checkChange(Call, Object, nullptr, Walked, Phases, Context);
        continue;
      }
      // By a const reference to what the call gives back, `fg_Const(mp_Items)`
      // of `t_CType const &fg_Const(t_CType const &_Value)`, which can be
      // it: what is done with that is done with it, also where the const is
      // cast away, `const_cast<TCMap<int, int> &>(fg_Const(mp_Items))`.
      if (Type->isReferenceType() && Call->isGLValue() &&
          Context.hasSameUnqualifiedType(Call->getType(),
                                         Type.getNonReferenceType()))
        checkEntriesUse(Call, Walked, Phases, Context, Depth + 1, Object);
      // Also a pointer to it that it gives back, which can change it,
      // `const_cast<TCMap<int, int> *>(fg_Pointer(mp_Items))->f_Clear()`.
      else if (const Expr *Mutable = mutableAddressOf(Call, Child, Context))
        checkChange(Mutable, Object, nullptr, Walked, Phases, Context);
    }
    return;
  }
  // Bound to a non-const reference member, like `CAlias{mp_Items}` or
  // `CAlias(mp_Items)`.
  if (Parent.get<InitListExpr>() || Parent.get<CXXParenListInitExpr>()) {
    if (bindsMutableReferenceMember(Parent.get<Expr>(), Child)) {
      checkChange(Parent.get<Expr>(), Object, nullptr, Walked, Phases, Context,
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
            checkChange(Child, Object, nullptr, Walked, Phases, Context,
                        /*Kept=*/true);
          continue;
        }
        // Not another element, by a constant index.
        if (const std::optional<llvm::APSInt> Constant =
                constantIntegerOf(Element->getIdx(), Context);
            Constant && *Constant != Index)
          continue;
        checkEntriesUse(Element, Walked, Phases, Context, Depth + 1, Object);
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
          checkChange(Child, Object, nullptr, Walked, Phases, Context,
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
      // Copied by a listed container's constructor, `auto Copy = mp_Items`
      // (listEffectOf).
      CListUse Use = listUse(Constructor, CMemberCall(),
                             EListReceiver::Collection, Walked);
      Use.Operand = EListOperand::Argument;
      Use.iParameter = iArgument;
      Use.Given = Child;
      if (listEffectOf(Use, lists(), Context).Effect == EListEffect::Copies)
        continue;
      // By a non-const reference, or a pointer to it, like an alias `auto
      // *pItems = &mp_Items` given on, like to a function.
      // Kept by the object it makes, which can outlive where it is made.
      if ((Type->isReferenceType() &&
           !Type.getNonReferenceType().isConstQualified()) ||
          (Type->isPointerType() && !pointsToConst(Type) &&
           Child->getType()->isPointerType()))
        checkChange(Construct, Object, nullptr, Walked, Phases, Context,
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
        checkChange(Use, Object, nullptr, Walked, Phases, Context,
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
        !(Named && Named->getMemberDecl() == Walked.Field))
      return;
    if (Binary->getLHS() == Child &&
        (Binary->isAssignmentOp() || Binary->isPtrMemOp())) {
      checkChange(Binary, Object, nullptr, Walked, Phases, Context);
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
      checkChange(Binary, Object, nullptr, Walked, Phases, Context,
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
  // Of a holder, its address is followed as a value of its own, like an alias
  // of it.
  if (Unary && Walked.Holder) {
    checkEntriesUse(Unary, Walked, Phases, Context, Depth + 1, Object);
    return;
  }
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
      checkChange(Unary, Object, nullptr, Walked, Phases, Context);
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
      checkChange(Unary, Object, nullptr, Walked, Phases, Context,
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
          Assigned && Assigned != Origin && !mayStillPointTo(Assigned, Alias, Walked.Field))
        continue;
    }
    if (Const) {
      if (const Expr *Cast = CastAwayConst(Ref))
        checkEntriesUse(Cast, Walked, Phases, Context, Depth + 1, Object);
      // Also another const alias made of it, `auto const &Second = First`
      // or `auto const *pItems = &First`, where the const can be cast away.
      else if (MakesAlias(Ref))
        checkEntriesUse(Ref, Walked, Phases, Context, Depth + 1, Object);
      continue;
    }
    checkEntriesUse(Ref, Walked, Phases, Context, Depth + 1, Object);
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
                                    const CWalked &Walked, unsigned Phases,
                                    ASTContext &Context, const Expr *Object,
                                    int Depth) {
  if (stackNearlyExhausted())
    return withStack([&] { checkIterator(Iterator, Walked, Phases, Context, Object, Depth); });
  // Past as many copies as the code can have, what is done with it can't be
  // told, so it may remove.
  if (Depth > 256) {
    checkChange(Iterator, Object, nullptr, Walked, Phases, Context);
    return;
  }
  // Returned, the caller can remove the entry it is at anywhere.
  if (isReturned(Iterator, Context)) {
    checkChange(Iterator, Object, nullptr, Walked, Phases, Context);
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
    if (Method)
      followIteratorEffect(Method, Call,
                           Member ? static_cast<const Expr *>(Member)
                                  : Call.call(),
                           Iterator->getType()
                               .getNonReferenceType()
                               ->getAsCXXRecordDecl(),
                           Walked, Phases, Context, Object, Depth);
    return;
  }
  if (const auto *Variable = Parent.get<VarDecl>()) {
    checkIteratorUses(Variable, Walked, Phases, Context, Object, Depth);
    return;
  }
  // Either value of a conditional, `bA ? mp_Items.f_GetIterator(A) : ...`.
  if (const auto *Conditional = Parent.get<AbstractConditionalOperator>();
      Conditional && Conditional->getCond()->IgnoreParenImpCasts() !=
                         Child->IgnoreParenImpCasts()) {
    checkIterator(Conditional, Walked, Phases, Context, Object, Depth + 1);
    return;
  }
  // A member function called through a pointer to it, `(iEntry.*fRemove)()`,
  // can be one that removes.
  if (const auto *Binary = Parent.get<BinaryOperator>();
      Binary && Binary->isPtrMemOp()) {
    checkChange(Binary, Object, nullptr, Walked, Phases, Context);
    return;
  }
  // Assigned to a local, `iEntry = mp_Items.f_GetIterator()`.
  if (const auto *Assign = Parent.get<CXXOperatorCallExpr>();
      Assign && Assign->getOperator() == OO_Equal && Assign->getNumArgs() == 2 &&
      Assign->getArg(1)->IgnoreParenImpCasts() == Child->IgnoreParenImpCasts()) {
    if (const auto *Ref =
            dyn_cast<DeclRefExpr>(Assign->getArg(0)->IgnoreParenImpCasts()))
      if (const auto *Variable = dyn_cast<VarDecl>(Ref->getDecl()))
        checkIteratorUses(Variable, Walked, Phases, Context, Object, Depth + 1,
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
      checkIterator(Call, Walked, Phases, Context, Object, Depth + 1);
    else if (!standardCallsNothing(Call))
      checkChange(Call, Object, nullptr, Walked, Phases, Context);
  }
  // A copy of it, which can remove too.
  else if (const auto *Construct = Parent.get<CXXConstructExpr>();
           Construct && Construct->getNumArgs() == 1 &&
           Construct->getConstructor()->isCopyOrMoveConstructor())
    checkIterator(Construct, Walked, Phases, Context, Object, Depth + 1);
  // Kept in an object, like `CHolder{mp_Items.f_GetIterator()}`, which can
  // remove the entry it is at through it.
  else if (Parent.get<InitListExpr>() || Parent.get<CXXParenListInitExpr>() ||
           Parent.get<CXXConstructExpr>())
    checkChange(Iterator, Object, nullptr, Walked, Phases, Context);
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
                                        const CWalked &Walked,
                                        unsigned Phases, ASTContext &Context,
                                        const Expr *Object, int Depth,
                                        const Expr *Origin) {
  if (stackNearlyExhausted())
    return withStack([&] { checkIteratorUses(Iterator, Walked, Phases, Context, Object, Depth, Origin); });
  // Copies assigned to each other, like `iA = iB; iB = iA;`, have their uses
  // looked at once while a use of the collection is, however many there are.
  // Past as many copies as the code can have, what is done with it can't be
  // told, so it may remove.
  if (Depth > 256) {
    if (Origin)
      checkChange(Origin, Object, nullptr, Walked, Phases, Context);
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
    if (Method)
      followIteratorEffect(
          Method, Call, Call.call(),
          Iterator->getType().getNonReferenceType()->getAsCXXRecordDecl(),
          Walked, Phases, Context, Object, Depth);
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
      checkChange(Ref, Object, nullptr, Walked, Phases, Context);
    // A member function called through a pointer to it, `(iEntry.*fRemove)()`,
    // can be one that removes.
    else if (const auto *Binary = Parent.get<BinaryOperator>();
             Binary && Binary->isPtrMemOp())
      checkChange(Binary, Object, nullptr, Walked, Phases, Context);
    else if (const auto *Construct = Parent.get<CXXConstructExpr>();
             Construct && Construct->getNumArgs() == 1 &&
             Construct->getConstructor()->isCopyOrMoveConstructor())
      checkIterator(Construct, Walked, Phases, Context, Object, Depth + 1);
    // Kept in another object, `CHolder Holder(iEntry)`, which can remove the
    // entry it is at through it.
    else if (Parent.get<CXXConstructExpr>() || Parent.get<InitListExpr>() ||
             Parent.get<CXXParenListInitExpr>())
      checkChange(Ref, Object, nullptr, Walked, Phases, Context);
    else if (const auto *Copy = Parent.get<VarDecl>(); Copy && Copy != Iterator)
      checkIteratorUses(Copy, Walked, Phases, Context, Object, Depth + 1);
    // Assigned to another one, like `iCopy = iEntry`.
    else if (const auto *Assign = Parent.get<CXXOperatorCallExpr>();
             Assign && Assign->getOperator() == OO_Equal &&
             Assign->getNumArgs() == 2 && Assign->getArg(1) == Child) {
      const auto *Target =
          dyn_cast<DeclRefExpr>(Assign->getArg(0)->IgnoreParenImpCasts());
      const auto *Copy =
          Target ? dyn_cast<VarDecl>(Target->getDecl()) : nullptr;
      if (Copy && Copy != Iterator)
        checkIteratorUses(Copy, Walked, Phases, Context, Object, Depth + 1,
                          Assign->getArg(1));
      else if (!Copy)
        checkChange(Assign, Object, nullptr, Walked, Phases, Context);
    }
    // A pointer to it, `auto *piEntry = &iEntry`, removes through it.
    else if (const auto *Address = Parent.get<UnaryOperator>();
             Address && Address->getOpcode() == UO_AddrOf) {
      const Expr *AddressChild = nullptr;
      if (const auto *Alias =
              parentOf(Address, Context, AddressChild).get<VarDecl>())
        checkIteratorUses(Alias, Walked, Phases, Context, Object, Depth + 1);
      else
        checkChange(Address, Object, nullptr, Walked, Phases, Context);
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
          checkIteratorUses(Alias, Walked, Phases, Context, Object, Depth + 1);
        else
          checkChange(Call, Object, nullptr, Walked, Phases, Context);
      } else if (isMove(Call))
        checkIterator(Call, Walked, Phases, Context, Object, Depth + 1);
      // Exchanged, `std::exchange(iEntry, iOther)`, which returns it, or
      // gives it to what it replaces.
      else if (Call->getNumArgs() == 2 && (isExchangeFunction(Name))) {
        if (Call->getArg(0)->IgnoreParenImpCasts() ==
            Child->IgnoreParenImpCasts())
          checkIterator(Call, Walked, Phases, Context, Object, Depth + 1);
        else if (const auto *TargetRef = dyn_cast<DeclRefExpr>(
                     Call->getArg(0)->IgnoreParenImpCasts());
                 TargetRef && isa<VarDecl>(TargetRef->getDecl()) &&
                 TargetRef->getDecl() != Iterator &&
                 cast<VarDecl>(TargetRef->getDecl())->hasLocalStorage())
          checkIteratorUses(cast<VarDecl>(TargetRef->getDecl()), Walked,
                            Phases, Context, Object, Depth + 1);
        else
          checkChange(Call, Object, nullptr, Walked, Phases, Context);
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
          checkIteratorUses(Swapped, Walked, Phases, Context, Object,
                            Depth + 1);
        else
          checkChange(Call, Object, nullptr, Walked, Phases, Context);
      } else if (!standardCallsNothing(Call))
        checkChange(Call, Object, nullptr, Walked, Phases, Context);
    }
    // Kept in an object, like `CHolder{iEntry}` or `CHolder(iEntry)`.
    else if (Parent.get<InitListExpr>() || Parent.get<CXXParenListInitExpr>())
      checkChange(Ref, Object, nullptr, Walked, Phases, Context);
  }
}

/// The list an entry given as \p Entry is obtained from, in the same
/// expression or through unchanged locals made from it: the object of the
/// member call that gives it, `mp_List.f_GetFirst()`, `&mp_List.f_GetLast()`,
/// also through an iterator of it, `*It` of `auto It =
/// mp_List.f_GetIterator()`; past `&`, `*`, parentheses and casts. Null where
/// that can't be told, a parameter, a member.
static const Expr *entrySourceOf(const Expr *Entry, ASTContext &Context) {
  const Expr *E = Entry;
  for (int Depth = 0; E && Depth < 32; ++Depth) {
    E = E->IgnoreParenImpCasts();
    if (const auto *Cleanups = dyn_cast<ExprWithCleanups>(E)) {
      E = Cleanups->getSubExpr();
      continue;
    }
    if (const auto *Temporary = dyn_cast<MaterializeTemporaryExpr>(E)) {
      E = Temporary->getSubExpr();
      continue;
    }
    if (const auto *Unary = dyn_cast<UnaryOperator>(E);
        Unary && (Unary->getOpcode() == UO_AddrOf ||
                  Unary->getOpcode() == UO_Deref)) {
      E = Unary->getSubExpr();
      continue;
    }
    if (const auto *Ref = dyn_cast<DeclRefExpr>(E)) {
      const auto *Local = dyn_cast<VarDecl>(Ref->getDecl());
      if (!Local || !Local->hasLocalStorage() || isa<ParmVarDecl>(Local))
        return nullptr;
      E = Local->getType()->isReferenceType() ? Local->getInit()
                                              : assignedValueAt(Local, Ref);
      continue;
    }
    // A member call or an operator of an iterator, `It.f_GetCurrent()`,
    // `*It`: of what its object is from; of the list, the list.
    const auto *Call = dyn_cast<CallExpr>(E);
    const CMemberCall Member = memberCallOf(Call, /*Operators=*/true);
    if (!Member || !Member->getImplicitObjectArgument())
      return nullptr;
    const Expr *Object = Member->getImplicitObjectArgument();
    QualType Type = Object->getType().getNonReferenceType();
    if (Member->isArrow() && Type->isPointerType())
      Type = Type->getPointeeType();
    if (isListedContainer(Type, Context))
      return Object;
    E = Object;
  }
  return nullptr;
}

void ActorPhaseCheck::checkEntryUnlinking(const CallExpr *Call,
                                          ASTContext &Context) {
  const CMemberCall Member = memberCallOf(Call);
  const CXXMethodDecl *Method = Member ? Member->getMethodDecl() : nullptr;
  if (!Method)
    return;
  // The parameter the lists say is given the entry it unlinks from whatever
  // list holds it (listEffectOf: EntryUnlinkingMethods).
  const ParmVarDecl *Parameter = nullptr;
  for (unsigned iParameter = 0; !Parameter && iParameter < Method->getNumParams();
       ++iParameter) {
    CListUse Use;
    Use.Callee = Method;
    Use.Call = Member;
    Use.Operand = EListOperand::Argument;
    Use.iParameter = iParameter;
    const CListEffect Effect = listEffectOf(Use, lists(), Context);
    switch (Effect.Effect) {
    case EListEffect::UnlinksEntry:
      Parameter = Effect.Parameter;
      break;
    case EListEffect::Consumes:
    case EListEffect::ConstObject:
    case EListEffect::MovesElements:
    case EListEffect::Removes:
    case EListEffect::Lookup:
    case EListEffect::Adds:
    case EListEffect::MakesValue:
    case EListEffect::MakesIterator:
    case EListEffect::IsCollection:
    case EListEffect::MakesView:
    case EListEffect::GivesUnfollowed:
    case EListEffect::Virtual:
    case EListEffect::GivenCallable:
    case EListEffect::NotListed:
    case EListEffect::ElementAccess:
    case EListEffect::Harmless:
    case EListEffect::Copies:
      break;
    }
  }
  if (!Parameter || !runsWhereItIs(Call, Context))
    return;
  if (const FunctionDecl *Enclosing = bodyFunctionOf(Call, Context);
      Enclosing && Enclosing->isDependentContext())
    return;
  const Expr *Entry = Member.parameterArgument(Parameter);
  const Expr *Receiver = Member->getImplicitObjectArgument();
  if (!Entry || !Receiver)
    return;
  // Obtained from the receiving list itself: moved within it, which removes
  // nothing, `mp_List.f_InsertAfter(&mp_List.f_GetFirst(), ...)`.
  const Expr *Source = entrySourceOf(Entry, Context);
  if (Source && utils::areStatementsIdentical(Source->IgnoreParenImpCasts(),
                                               Receiver->IgnoreParenImpCasts(),
                                               Context))
    return;
  // Of a known list: a removal from it if it is a walked member; else from a
  // list whose entries aren't judged.
  if (Source) {
    const auto *Named = dyn_cast<MemberExpr>(Source->IgnoreParenImpCasts());
    const auto *Field =
        Named ? dyn_cast<FieldDecl>(Named->getMemberDecl()) : nullptr;
    if (Field && llvm::is_contained(WalkedMembers, Field))
      checkChange(Call, Named->getBase(), nullptr, Field,
                  *walkedPhases(Field), Context);
    return;
  }
  // Else by type, as the entry can come from anywhere (a parameter, a
  // member): every walked member of the receiving list's class, which can
  // hold an entry of its element type, on an object that can't be told (the
  // own one in a function of its phases).
  // (Not the receiving list itself, a member of the own object: an entry
  // that was in it is moved within it, which removes nothing; Assignment 76,
  // U5: an entry unlinked into the same list is a move.)
  const FieldDecl *Itself = nullptr;
  if (const auto *Named = dyn_cast<MemberExpr>(Receiver->IgnoreParenImpCasts());
      Named && isa<CXXThisExpr>(Named->getBase()->IgnoreParenImpCasts()))
    Itself = dyn_cast<FieldDecl>(Named->getMemberDecl());
  const CXXRecordDecl *Class = Method->getParent()->getCanonicalDecl();
  for (const FieldDecl *Field : WalkedMembers) {
    const auto *Of = Field->getType()->getBaseElementTypeUnsafe()
                         ->getAsCXXRecordDecl();
    if (Of && Of->getCanonicalDecl() == Class &&
        (!Itself || Itself->getCanonicalDecl() != Field->getCanonicalDecl()))
      checkChange(Call, nullptr, nullptr, Field, *walkedPhases(Field),
                  Context);
  }
}

void ActorPhaseCheck::followEffect(const CListEffect &Effect, CMemberCall Call,
                                   const Expr *Named, const NamedDecl *Method,
                                   const CWalked &Walked, unsigned Phases,
                                   ASTContext &Context, const Expr *Object,
                                   int Depth) {
  const Expr *Site = Call ? static_cast<const Expr *>(Call.call()) : Named;
  switch (Effect.Effect) {
  // A change of it where it is called.
  case EListEffect::Consumes:
  case EListEffect::MovesElements:
  case EListEffect::Removes:
    checkChange(Site, Object, Effect.Key, Walked, Phases, Context);
    return;
  // What it gives followed; only named, what it would give is given away.
  case EListEffect::MakesIterator:
    if (Call)
      checkIterator(Call, Walked, Phases, Context, Object, 0);
    else
      reportGivenAway(Site, Walked, Method, Context);
    return;
  case EListEffect::IsCollection:
    if (Call)
      checkEntriesUse(Call, Walked, Phases, Context, Depth + 1, Object);
    else
      reportGivenAway(Site, Walked, Method, Context);
    return;
  case EListEffect::MakesView:
    if (Call)
      checkView(Call, Walked, Phases, Context, Object, Depth + 1);
    else
      reportGivenAway(Site, Walked, Method, Context);
    return;
  // What isn't followed: given away where it is called.
  case EListEffect::GivesUnfollowed:
  case EListEffect::Virtual:
  case EListEffect::GivenCallable:
  case EListEffect::NotListed:
    reportGivenAway(Site, Walked, Method, Context);
    return;
  // Nothing: it reads, looks up, adds or makes a value; the lists' trust.
  case EListEffect::ConstObject:
  case EListEffect::Lookup:
  case EListEffect::Adds:
  case EListEffect::MakesValue:
  case EListEffect::ElementAccess:
  case EListEffect::Harmless:
  // Of an argument only (the walk's argument paths ask for them).
  case EListEffect::UnlinksEntry:
  case EListEffect::Copies:
    return;
  }
}

void ActorPhaseCheck::followIteratorEffect(
    const CXXMethodDecl *Method, CMemberCall Call, const Expr *Site,
    const CXXRecordDecl *IteratorClass, const CWalked &Walked,
    unsigned Phases, ASTContext &Context, const Expr *Object, int Depth) {
  CListUse Use = listUse(Method, Call, EListReceiver::Iterator, Walked);
  Use.IteratorClass = IteratorClass;
  switch (listEffectOf(Use, lists(), Context).Effect) {
  // A removal through it, `iEntry.f_Remove()`.
  case EListEffect::Removes:
    checkChange(Site, Object, nullptr, Walked, Phases, Context);
    return;
  // Another iterator of the same collection that it makes, like
  // `iEntry.f_GetIterator()`, which can remove entries too.
  case EListEffect::MakesIterator:
    checkIterator(Call, Walked, Phases, Context, Object, Depth + 1);
    return;
  case EListEffect::Consumes:
  case EListEffect::ConstObject:
  case EListEffect::MovesElements:
  case EListEffect::Lookup:
  case EListEffect::Adds:
  case EListEffect::MakesValue:
  case EListEffect::IsCollection:
  case EListEffect::MakesView:
  case EListEffect::GivesUnfollowed:
  case EListEffect::Virtual:
  case EListEffect::GivenCallable:
  case EListEffect::NotListed:
  case EListEffect::ElementAccess:
  case EListEffect::Harmless:
  case EListEffect::UnlinksEntry:
  case EListEffect::Copies:
    return;
  }
}

CListUse ActorPhaseCheck::listUse(const FunctionDecl *Callee, CMemberCall Call,
                                  EListReceiver Receiver,
                                  const CWalked &Walked) const {
  CListUse Use;
  Use.Callee = Callee;
  Use.Call = Call;
  Use.Receiver = Receiver;
  Use.Collection = Walked.Collection;
  Use.bUnfollowable = Walked.bUnfollowable;
  return Use;
}

CListLists ActorPhaseCheck::lists() const {
  return {RemovingMethodList, IteratorMethodList, ElementAccessMethodList,
          NodeStableContainerList, FreshKeyFunctionList};
}

/// What \p Parent does with \p Child, given as its first argument or its
/// placement address (EPlacement).
static EPlacement placementOf(const DynTypedNode &Parent, const Expr *Child) {
  if (const auto *New = Parent.get<CXXNewExpr>())
    return New->getNumPlacementArgs() >= 1 && New->getPlacementArg(0) == Child
               ? EPlacement::Ends
               : EPlacement::None;
  const auto *Call = Parent.get<CallExpr>();
  const FunctionDecl *Callee = Call ? Call->getDirectCallee() : nullptr;
  if (!Callee || Call->getNumArgs() == 0 || Call->getArg(0) != Child)
    return EPlacement::None;
  return placementOfCallee(Callee);
}

/// The type, as declared for the call, of the parameter \p Parent (a call or a
/// construction) binds \p Child to, its argument; none of another node, and of
/// a move or forward function, which gives it back (followed).
static QualType boundParameterType(const DynTypedNode &Parent,
                                   const Expr *Child) {
  if (const auto *Construct = Parent.get<CXXConstructExpr>()) {
    const CXXConstructorDecl *Constructor = Construct->getConstructor();
    for (unsigned iArgument = 0; iArgument < Construct->getNumArgs() &&
                                 iArgument < Constructor->getNumParams();
         ++iArgument)
      if (Construct->getArg(iArgument) == Child)
        return Constructor->getParamDecl(iArgument)->getType();
    return {};
  }
  const auto *Call = Parent.get<CallExpr>();
  const FunctionDecl *Callee = Call ? Call->getDirectCallee() : nullptr;
  if (!Callee || (Call->getNumArgs() == 1 &&
                  isMoveOrForwardFunction(calleeName(Call))))
    return {};
  const unsigned Offset = argumentShift(Call, Callee);
  for (unsigned iArgument = Offset; iArgument < Call->getNumArgs();
       ++iArgument)
    if (Call->getArg(iArgument) == Child &&
        iArgument - Offset < Callee->getNumParams())
      return Callee->getParamDecl(iArgument - Offset)->getType();
  return {};
}

void ActorPhaseCheck::checkMovedOut(const Expr *Site, const Expr *Moved,
                                    const CWalked &Walked,
                                    ASTContext &Context) {
  if (!runsWhereItIs(Site, Context))
    return;
  // What a defaulted move does is the move that calls it.
  if (const FunctionDecl *Enclosing = enclosingPhaseFunction(Site, Context);
      Enclosing && Enclosing->isDefaulted())
    return;
  // Not what an rvalue-reference parameter refers to, or a part of it held by
  // value: given to be moved from, `void return_value(CState &&_Value)`,
  // where the caller's binding of it is the move, judged there.
  for (const Expr *Root = Walked.Holder; Root;) {
    Root = Root->IgnoreParenImpCasts();
    if (const auto *Member = dyn_cast<MemberExpr>(Root);
        Member && !Member->isArrow()) {
      Root = Member->getBase();
      continue;
    }
    if (const auto *Ref = dyn_cast<DeclRefExpr>(Root);
        Ref && isa<ParmVarDecl>(Ref->getDecl()) &&
        Ref->getDecl()->getType()->isRValueReferenceType())
      return;
    break;
  }
  // Of the object moved, as it is bound: its collections, also those it owns.
  const QualType Type = Moved->getType().getNonReferenceType();
  llvm::SmallVector<const FieldDecl *, 4> Collections;
  heldCollections(Type, Collections);
  for (const FieldDecl *Collection : Collections)
    if (const std::optional<unsigned> Phases = walkedPhases(Collection))
      checkChange(Site, Walked.Holder, nullptr, Collection, *Phases, Context);
  // (With DebugPhaseRows `on` the phase rows report a held flag moved out,
  // Assignment 84.)
  if (DebugPhaseRows == "on")
    return;
  if (const FieldDecl *Flag = heldPhaseFlag(Type))
    diag(Site->getBeginLoc(),
         "moving the object out takes %0, the flag of a phase, which is only "
         "ever set to true, so that what runs in the phase can rely on it "
         "staying set")
        << Flag;
}

bool ActorPhaseCheck::holderSink(const Expr *Given, const CWalked &Walked,
                                 ASTContext &Context) {
  const Expr *Child = Given;
  for (int Level = 0; Level < 64; ++Level) {
    const auto Parents =
        instantiatedParents(DynTypedNode::create(*Child), Context);
    if (Parents.empty())
      return false;
    const DynTypedNode &Parent = Parents[0];
    // Also a temporary holding the address, bound to a reference parameter,
    // `std::bit_cast<uintptr>(&mp_State)`.
    if (Parent.get<ParenExpr>() || Parent.get<MaterializeTemporaryExpr>()) {
      Child = Parent.get<Expr>();
      continue;
    }
    if (const auto *Cast = Parent.get<CastExpr>()) {
      const ERepresentation Kind =
          representationOf(Cast->getCastKind(), Cast->getType());
      switch (Kind) {
      case ERepresentation::None:
        return false;
      case ERepresentation::Same:
        Child = Cast;
        continue;
      case ERepresentation::View:
      case ERepresentation::ObjectView:
        // Given on to what writes its bytes or makes an object there, which
        // is reported where it is called, not the cast.
        if (const auto Above =
                instantiatedParents(DynTypedNode::create(*Cast), Context);
            !Above.empty() && placementOf(Above[0], Cast) != EPlacement::None) {
          Child = Cast;
          continue;
        }
        if (checkRepresentationCast(Cast, Cast->getType(), Child,
                                    Kind == ERepresentation::ObjectView,
                                    Walked, Context))
          return true;
        Child = Cast;
        continue;
      }
    }
    // `std::bit_cast`, the builtin's form at its call.
    if (const auto *Call = Parent.get<CallExpr>();
        Call && isStandardBitCast(Call) && Call->getArg(0) == Child)
      return checkRepresentationCast(Call, Call->getType(), Child,
                                     /*ObjectView=*/false, Walked, Context);
    const bool Pointer = Walked.Holder->getType()->isPointerType() &&
                         !Walked.Holder->isGLValue();
    if (const EPlacement Placement = placementOf(Parent, Child);
        Placement != EPlacement::None) {
      checkFlagHolderAssignment(Parent.get<Expr>(), Walked.Holder, Context,
                                /*Pointee=*/Pointer,
                                /*Destroys=*/Placement == EPlacement::Ends,
                                /*bWalk=*/true);
      return true;
    }
    // Ended by `delete`.
    if (const auto *Delete = Parent.get<CXXDeleteExpr>()) {
      checkFlagHolderAssignment(Delete, Walked.Holder, Context,
                                /*Pointee=*/Pointer, /*Destroys=*/true,
                                /*bWalk=*/true);
      return true;
    }
    // Moved out: an rvalue of it bound to a parameter of rvalue-reference
    // type, by the callee's declaration (consumesGiven), of a move
    // constructor, a move assignment or any function, `CState Moved =
    // fg_Move(mp_State)`, `fg_Take(static_cast<CState &&>(*pState))`.
    if (!Child->getType()->isPointerType() &&
        consumesGiven(boundParameterType(Parent, Child), Child)) {
      checkMovedOut(Parent.get<Expr>(), Child, Walked, Context);
      return true;
    }
    return false;
  }
  return false;
}

bool ActorPhaseCheck::checkRepresentationCast(const Expr *Site, QualType To,
                                              const Expr *Operand,
                                              bool ObjectView,
                                              const CWalked &Walked,
                                              ASTContext &Context) {
  // Through a pointer or reference to const it can't write.
  if ((To->isPointerType() && To->getPointeeType().isConstQualified()) ||
      (ObjectView && To.isConstQualified()))
    return false;
  // The object the cast sees: of an address what it points to, or the object
  // itself reinterpreted; also as the holder the walk began at.
  const QualType Seen = ObjectView || !Operand->getType()->isPointerType()
                            ? Operand->getType()
                            : Operand->getType()->getPointeeType();
  // The same object seen as a class it derives from or that derives from it,
  // which the walk follows.
  const QualType Into = To->isPointerType() ? To->getPointeeType()
                        : ObjectView        ? To
                                            : QualType();
  const CXXRecordDecl *IntoClass = Into.isNull() ? nullptr
                                                 : Into->getAsCXXRecordDecl();
  for (const QualType Type : {Seen, Walked.Collection})
    if (const CXXRecordDecl *From = Type->getAsCXXRecordDecl();
        From && IntoClass &&
        (IntoClass->getCanonicalDecl() == From->getCanonicalDecl() ||
         derivesFrom(IntoClass, From) || derivesFrom(From, IntoClass)))
      return false;
  llvm::SmallVector<const FieldDecl *, 4> Collections;
  heldCollections(Walked.Collection, Collections);
  if (!runsWhereItIs(Site, Context))
    return true;
  for (const FieldDecl *Collection : Collections)
    if (const std::optional<unsigned> Phases = walkedPhases(Collection))
      checkChange(Site, Walked.Holder, nullptr, Collection, *Phases, Context);
  return true;
}

void ActorPhaseCheck::reportGivenAway(const Expr *Site, const CWalked &Walked,
                                      const NamedDecl *To,
                                      ASTContext &Context) {
  // Not in a template's pattern, which isn't compiled itself: each of its
  // instantiations is checked.
  if (const FunctionDecl *Enclosing = bodyFunctionOf(Site, Context);
      Enclosing && Enclosing->isDependentContext())
    return;
  if (!runsWhereItIs(Site, Context) || Walked.Holder)
    return;
  // The phase rows report instead (DebugPhaseRows: on).
  if (DebugPhaseRows == "on")
    return;
  recordWalkReport(Walked.Field, Site->getBeginLoc(), EWalkKind::GivenAway,
                   Site);
  diag(Site->getBeginLoc(),
       "%0 is given away here%select{|, to %2,}1 where the check can't follow "
       "it, so removals from it can't be checked (DMibActorEntries); use it "
       "only through what the check follows")
      << Walked.Field << (To != nullptr) << To;
}

void ActorPhaseCheck::checkView(const Expr *View, const CWalked &Walked,
                                unsigned Phases, ASTContext &Context,
                                const Expr *Object, int Depth) {
  if (stackNearlyExhausted())
    return withStack(
        [&] { checkView(View, Walked, Phases, Context, Object, Depth); });
  if (!runsWhereItIs(View, Context))
    return;
  if (Depth > 256) {
    reportGivenAway(View, Walked, nullptr, Context);
    return;
  }
  // Returned, the caller can remove through it anywhere.
  if (isReturned(View, Context)) {
    checkChange(View, Object, nullptr, Walked, Phases, Context);
    return;
  }
  const CXXRecordDecl *Collection = Walked.record();
  const Expr *Child = nullptr;
  const DynTypedNode Parent = parentOf(View, Context, Child);
  // A member function called on it, or named on it; a member of it read.
  const CMemberCall Call = receiverCallOf(Parent, Child, Context);
  if (const auto *Member = Parent.get<MemberExpr>(); Call || Member) {
    const ValueDecl *Named =
        Call ? Call->getMethodDecl() : Member->getMemberDecl();
    // What the lists say it does on a view (listEffectOf).
    if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Named)) {
      followEffect(listEffectOf(listUse(Method, Call, EListReceiver::View,
                                        Walked),
                                lists(), Context),
                   Call, Call ? nullptr : Member, Method, Walked, Phases,
                   Context, Object, Depth);
      return;
    }
    // Its reference or pointer to the collection is the collection.
    if (const auto *Held = dyn_cast_or_null<FieldDecl>(Named); Held && Member) {
      if (changeableCollection(Held->getType(), Collection))
        checkEntriesUse(Member, Walked, Phases, Context, Depth + 1, Object);
      else if (viewOf(Held->getType(), Collection))
        checkView(Member, Walked, Phases, Context, Object, Depth + 1);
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
      reportGivenAway(View, Walked, nullptr, Context);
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
            checkIteratorUses(Begin, Walked, Phases, Context, Object, Depth + 1,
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
              checkIteratorUses(Element, Walked, Phases, Context, Object,
                                Depth + 1, View);
          } else
            reportGivenAway(View, Walked, nullptr, Context);
          return;
        }
    for (const DeclRefExpr *Ref : referencesTo(Enclosing, Variable))
      checkView(Ref, Walked, Phases, Context, Object, Depth + 1);
    return;
  }
  // Either value of a conditional.
  if (const auto *Conditional = Parent.get<AbstractConditionalOperator>()) {
    if (Conditional->getCond()->IgnoreParenImpCasts() ==
        Child->IgnoreParenImpCasts())
      return;
    checkView(Conditional, Walked, Phases, Context, Object, Depth + 1);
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
            checkView(Ref, Walked, Phases, Context, Object, Depth + 1);
        return;
      }
    reportGivenAway(Assign, Walked, nullptr, Context);
    return;
  }
  // Given to a function: moved, it is given back; else the function can
  // remove through it, as through an iterator.
  if (const auto *Given = Parent.get<CallExpr>()) {
    if (isMove(Given))
      checkView(Given, Walked, Phases, Context, Object, Depth + 1);
    else
      checkChange(Given, Object, nullptr, Walked, Phases, Context);
    return;
  }
  // A copy of it, which is a view too.
  if (const auto *Construct = Parent.get<CXXConstructExpr>()) {
    if (Construct->getNumArgs() == 1 &&
        Construct->getConstructor()->isCopyOrMoveConstructor())
      checkView(Construct, Walked, Phases, Context, Object, Depth + 1);
    else
      checkChange(Construct, Object, nullptr, Walked, Phases, Context);
    return;
  }
  // Only evaluated, as a statement.
  if (Parent.get<Stmt>() && !Parent.get<Expr>())
    return;
  // Kept in an object, `CHolder{mp_Items.f_Entries()}`, or anything else.
  reportGivenAway(View, Walked, nullptr, Context);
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
                                  const Expr *Key, const CWalked &Walked,
                                  unsigned Phases, ASTContext &Context,
                                  bool Kept, const ValueDecl *Receiver,
                                  QualType Whole) {
  // Of a holder, only what holderSink finds is a change.
  if (Walked.Holder)
    return;
  // Through a pointer or reference member that isn't to the collection
  // itself: what is changed through it can't be followed.
  if (Walked.bUnfollowable) {
    reportGivenAway(Site, Walked, nullptr, Context);
    return;
  }
  const FieldDecl *Field = Walked.Field;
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
  // The phase rows report the changes instead (DebugPhaseRows: on); the
  // walk keeps its records above (the cleared pointers, the fresh keys).
  const bool bRowsReport = DebugPhaseRows == "on";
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
  if (bRowsReport)
    return;
  recordWalkReport(Field, Site->getBeginLoc(), EWalkKind::Changed, Site);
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
      << Field << phaseNames(EntryPhases) << Where
      << (llvm::popcount(EntryPhases) > 1)
      << ((Phases & ActorPhase_Owner) != 0);
}

/// The innermost function declaration whose body \p Site is in (a lambda's
/// call operator in its body), as written (an instantiation's pattern);
/// null: none (\p Site null, or in no function's body).
static const Decl *innermostFunction(const Stmt *Site, ASTContext &Context) {
  const FunctionDecl *Function = Site ? bodyFunctionOf(Site, Context) : nullptr;
  if (!Function)
    return nullptr;
  if (const FunctionDecl *Pattern = Function->getTemplateInstantiationPattern())
    Function = Pattern;
  return Function->getCanonicalDecl();
}

void ActorPhaseCheck::recordWalkReport(const FieldDecl *Field,
                                       SourceLocation At, EWalkKind Kind,
                                       const Stmt *Site) {
  if (DebugPhaseRows != "union" || !Field || !Unit || At.isInvalid())
    return;
  const SourceManager &SM = Unit->getSourceManager();
  const SourceLocation Loc = SM.getExpansionLoc(At);
  WalkReports.insert({static_cast<unsigned>(Kind), Field->getCanonicalDecl(),
                      SM.getFileID(Loc).getHashValue(),
                      SM.getExpansionLineNumber(Loc),
                      innermostFunction(Site, *Unit)});
}

bool ActorPhaseCheck::walkReported(const FieldDecl *Field,
                                   SourceLocation At, EWalkKind Kind,
                                   const Stmt *Site) const {
  if (!Field || !Unit || At.isInvalid())
    return false;
  const SourceManager &SM = Unit->getSourceManager();
  const SourceLocation Loc = SM.getExpansionLoc(At);
  return WalkReports.count({static_cast<unsigned>(Kind), Field->getCanonicalDecl(),
                            SM.getFileID(Loc).getHashValue(),
                            SM.getExpansionLineNumber(Loc),
                            innermostFunction(Site, *Unit)}) != 0;
}

} // namespace clang::tidy::malterlib
