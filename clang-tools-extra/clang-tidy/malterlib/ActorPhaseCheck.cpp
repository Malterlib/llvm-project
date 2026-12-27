//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "ActorPhaseCheck.h"
#include "../utils/ASTUtils.h"
#include "ASTSnapshot.h"
#include "ActorAnnotations.h"
#include "AnnotationVerifier.h"
#include "BodyQuestion.h"
#include "CalledPointers.h"
#include "CheckedAccess.h"
#include "CoroutineUtils.h"
#include "EndReads.h"
#include "FlowEntry.h"
#include "FlowLowering.h"
#include "LocalEntries.h"
#include "LocalHolder.h"
#include "UseClassifier.h"
#include "ValueFlow.h"
#include "clang/AST/ASTContext.h"
#include "clang/AST/ExprObjC.h"
#include "clang/AST/ParentMapContext.h"
#include "clang/AST/StmtCXX.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"
#include "clang/Basic/Builtins.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/ScopeExit.h"
#include "llvm/Support/Regex.h"
#include <set>

using namespace clang::ast_matchers;

namespace clang::tidy::malterlib {

ActorPhaseCheck::ActorPhaseCheck(StringRef Name, ClangTidyContext *Context)
    : MalterlibCheck(Name, Context),
      DebugExclusions(Options.get("DebugExclusions", "")),
      KeptConstParameters(boolOption("KeptConstParameters", false)),
      DebugNoNamedOwnObject(Options.get("DebugNoNamedOwnObject", "")),
      DebugPhaseRowsOption(
          StringRef(Options.get("DebugPhaseRows", "on")).trim().str()),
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
  Options.store(Opts, "KeptConstParameters", KeptConstParameters);
  Options.store(Opts, "DebugNoNamedOwnObject", DebugNoNamedOwnObject);
  Options.store(Opts, "DebugPhaseRows", DebugPhaseRowsOption);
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
  if (Kind == AnnotationReturnsPart || Kind == AnnotationKeepsGivenFunction ||
      Kind == AnnotationReturnsReachable ||
      Kind == AnnotationReturnsPartOrStatic)
    return Variable || Field;
  if (Kind == AnnotationNotGivenBack || Kind == AnnotationAdvancesWithin ||
      Kind == AnnotationResultHoldsCopyOfArgument ||
      Kind == AnnotationGivenFunctionRunsArgumentInPlace ||
      Kind == AnnotationRunsHeldFunctionsInPlace)
    return Variable || Field || Function;
  if (Kind == AnnotationEndReadsNothing)
    return !isa<CXXDestructorDecl>(D);
  // A function's result.
  if (Kind == AnnotationFreshStorage)
    return Parameter || Variable || Field;
  if (Kind == AnnotationReturnsThreadLocal ||
      Kind == AnnotationReturnsGivenThreadLocal)
    return Parameter || Variable || Field;
  // A `bool` member of a class that has one of the two words. (In a template
  // the type can be one that only an instantiation tells: that is asked too.)
  if (Kind == AnnotationTellsContentHeld) {
    if (!Field)
      return true;
    const auto *Member = cast<FieldDecl>(D);
    const auto *Class = dyn_cast<CXXRecordDecl>(Member->getParent());
    return !(keepsContentWithin(Class) || endRunsContent(Class)) ||
           !(Member->getType()->isBooleanType() ||
             Member->getType()->isDependentType());
  }
  if (Kind == AnnotationIntrusiveLink ||
      Kind == AnnotationIntrusiveCollection ||
      Kind == AnnotationKeepsContentWithin || Kind == AnnotationEndRunsContent)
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
  // A data member's pointee (ownedPartMember); a function's body
  // (unverifiedFunction).
  if (Kind == AnnotationOwnedPart || Kind == AnnotationOwnsLinked)
    return Parameter || Variable || Function;
  if (Kind == AnnotationUnverified || Kind == AnnotationReleasesOwned)
    return Parameter || Variable || Field;
  // A function.
  if (Kind == AnnotationNotCoroutine)
    return Parameter || Variable || Field;
  // A member function of the result a call gives.
  if (Kind == AnnotationWaitsForCompletion)
    return Parameter || Variable || Field;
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

/// Whether \p Type is a class with a member declared `DMibOwnActor`
/// (declaredOwnActor).
bool hasOwnActorMember(QualType Type) {
  const auto *Record = Type.isNull() ? nullptr : Type->getAsCXXRecordDecl();
  return Record && Record->hasDefinition() &&
         llvm::any_of(
             Record->getDefinition()->fields(),
             [](const FieldDecl *Field) { return declaredOwnActor(Field); });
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

namespace {
/// The annotations of \p Function, on it or on a parameter, that its callers
/// rely on (D26): what a call gives back of what it is given (DMibReturnsPart,
/// DMibReturnsReachable, DMibReturnsPartOrStatic, DMibForwardsArgument), what it
/// keeps
/// (DMibKeepsArgument, DMibKeepsGivenFunction) and what it does with a callable
/// it is given (the DMibRunsGivenFunction family;
/// DMibGivenFunctionRunsArgumentInPlace, which a call verifies its argument
/// by): a result designates its arguments only by declaration, and a pointer's
/// type carries none.
struct CReliedOn {
  llvm::StringLiteral Annotation;
  llvm::StringLiteral Name;
};
constexpr CReliedOn ReliedOn[] = {
    {AnnotationReturnsPart, "DMibReturnsPart"},
    {AnnotationReturnsReachable, "DMibReturnsReachable"},
    {AnnotationReturnsPartOrStatic, "DMibReturnsPartOrStatic"},
    {AnnotationForwardsArgument, "DMibForwardsArgument"},
    {AnnotationResultHoldsCopyOfArgument, "DMibResultHoldsCopyOfArgument"},
    {AnnotationKeepsArgument, "DMibKeepsArgument"},
    {AnnotationKeepsGivenFunction, "DMibKeepsGivenFunction"},
    {AnnotationRunsGivenFunction, "DMibRunsGivenFunction"},
    {AnnotationRunsGivenFunctionInPlace, "DMibRunsGivenFunctionInPlace"},
    {AnnotationGivenFunctionRunsArgumentInPlace,
     "DMibGivenFunctionRunsArgumentInPlace"},
    {AnnotationRunsHeldFunctionsInPlace, "DMibRunsHeldFunctionsInPlace"},
    {AnnotationRunsGivenFunctionBeforeCompletion,
     "DMibRunsGivenFunctionBeforeCompletion"},
    {AnnotationRunsGivenFunctionToCompletion,
     "DMibRunsGivenFunctionToCompletion"},
    {AnnotationReturnsGivenFunctionResult, "DMibReturnsGivenFunctionResult"}};

/// Where \p Function carries one of them: on itself (\p iParameter -1) or on
/// a parameter.
struct CReliedAt {
  const CReliedOn *On = nullptr;
  int iParameter = -1;
};

void reliedOnBy(const FunctionDecl *Function,
                llvm::SmallVectorImpl<CReliedAt> &Out) {
  auto Add = [&](const Decl *Declared, int iParameter) {
    for (const auto *Attribute : Declared->specific_attrs<AnnotateAttr>())
      for (const CReliedOn &Each : ReliedOn)
        if (Attribute->getAnnotation() == Each.Annotation &&
            llvm::none_of(Out, [&](const CReliedAt &Have) {
              return Have.On == &Each && Have.iParameter == iParameter;
            }))
          Out.push_back({&Each, iParameter});
  };
  for (const Decl *Each : Function->redecls()) {
    Add(Each, -1);
    unsigned i = 0;
    for (const ParmVarDecl *Parameter : cast<FunctionDecl>(Each)->parameters())
      Add(Parameter, static_cast<int>(i++));
  }
}

bool declaresAnnotation(const Decl *Declared, llvm::StringRef Annotation) {
  return Declared &&
         llvm::any_of(Declared->specific_attrs<AnnotateAttr>(),
                      [&](const AnnotateAttr *Attribute) {
                        return Attribute->getAnnotation() == Annotation;
                      });
}
} // namespace

namespace {
/// What a name of a function \p Ref is converted to: the parameter, variable,
/// member or member of an aggregate that receives it (null where it can't be
/// told), and whether it is converted at all (not a call by name, nor given to
/// a function declared DMibDropsAnnotation, the explicit drop).
struct CConversion {
  const Decl *Receiver = nullptr;
  bool bConverted = true;
};
CConversion conversionOf(const Expr *Ref, ASTContext &Context) {
  // Called by name: a call of a declared function, no conversion.
  DynTypedNode Node = DynTypedNode::create(*Ref);
  const Expr *Below = Ref;
  const Decl *Receiver = nullptr;
  for (int Depth = 0; Depth < 12; ++Depth) {
    const auto Parents = instantiatedParents(Node, Context);
    if (Parents.empty())
      return {nullptr, false};
    Node = Parents[0];
    // A lambda converted to a pointer to function: the call of its conversion
    // function is what is given on.
    if (const auto *Access = Node.get<MemberExpr>();
        Access && isa<CXXConversionDecl>(Access->getMemberDecl()) &&
        Access->getBase()->IgnoreImplicit() == Below->IgnoreImplicit()) {
      Below = Access;
      continue;
    }
    if (const auto *Conversion = Node.get<CXXMemberCallExpr>();
        Conversion &&
        isa_and_nonnull<CXXConversionDecl>(Conversion->getMethodDecl()) &&
        Conversion->getCallee()->IgnoreParenImpCasts() == Below) {
      Below = Conversion;
      continue;
    }
    // A designated initializer of a member: that member receives it.
    if (const auto *Designated = Node.get<DesignatedInitExpr>()) {
      if (Designated->size() == 1 && Designated->getDesignator(0)->isFieldDesignator())
        Receiver = Designated->getDesignator(0)->getFieldDecl();
      break;
    }
    if (const auto *Call = Node.get<CallExpr>()) {
      if (Call->getCallee()->IgnoreParenImpCasts() == Ref)
        return {nullptr, false};
      // The explicit drop, or a parameter that carries what it needs.
      const FunctionDecl *Callee = Call->getDirectCallee();
      if (Callee && dropsAnnotation(Callee))
        return {nullptr, false};
      const unsigned Offset = isa<CXXOperatorCallExpr>(Call) && Callee &&
                                      isa<CXXMethodDecl>(Callee) &&
                                      cast<CXXMethodDecl>(Callee)
                                          ->isImplicitObjectMemberFunction()
                                  ? 1
                                  : 0;
      for (unsigned k = Offset; Callee && k < Call->getNumArgs(); ++k)
        if (Call->getArg(k)->IgnoreParenImpCasts() == Below->IgnoreParenImpCasts() &&
            k - Offset < Callee->getNumParams())
          Receiver = Callee->getParamDecl(k - Offset);
      break;
    }
    if (const auto *Construct = Node.get<CXXConstructExpr>()) {
      const CXXConstructorDecl *Constructor = Construct->getConstructor();
      for (unsigned k = 0; k < Construct->getNumArgs(); ++k)
        if (Construct->getArg(k)->IgnoreParenImpCasts() ==
                Below->IgnoreParenImpCasts() &&
            k < Constructor->getNumParams())
          Receiver = Constructor->getParamDecl(k);
      // A copy of what is already held: the conversion was where it was
      // made.
      if (!Receiver)
        continue;
      break;
    }
    if (const auto *Declared = Node.get<VarDecl>()) {
      Receiver = Declared;
      break;
    }
    if (const auto *Declared = Node.get<FieldDecl>()) {
      Receiver = Declared;
      break;
    }
    if (const auto *Assign = Node.get<BinaryOperator>()) {
      if (Assign->isAssignmentOp() &&
          Assign->getRHS()->IgnoreParenImpCasts() == Below->IgnoreParenImpCasts()) {
        const Expr *To = Assign->getLHS()->IgnoreParenImpCasts();
        if (const auto *Member = dyn_cast<MemberExpr>(To))
          Receiver = Member->getMemberDecl();
        else if (const auto *Named = dyn_cast<DeclRefExpr>(To))
          Receiver = Named->getDecl();
      }
      break;
    }
    if (const auto *Initialized = Node.get<InitListExpr>()) {
      // A member of an aggregate: the receiving declaration is that member
      // (a table of functions: a member declared as a pointer with the
      // parameter annotations carries them).
      const InitListExpr *Form = Initialized->isSemanticForm()
                                     ? Initialized
                                     : Initialized->getSemanticForm();
      const RecordDecl *Record =
          Form ? Form->getType()->getAsRecordDecl() : nullptr;
      if (Form && Record && !Record->isUnion()) {
        const Expr *Initializer = Below->IgnoreParenImpCasts();
        auto Field = Record->field_begin();
        for (unsigned k = 0; k < Form->getNumInits() && Field != Record->field_end();
             ++k, ++Field) {
          while (Field != Record->field_end() && Field->isUnnamedBitField())
            ++Field;
          if (Field == Record->field_end())
            break;
          if (Form->getInit(k)->IgnoreParenImpCasts() == Initializer) {
            Receiver = *Field;
            break;
          }
        }
      }
      break;
    }
    const auto *Holder = Node.get<Expr>();
    if (!Holder ||
        !isa<ImplicitCastExpr, ParenExpr, MaterializeTemporaryExpr,
             CXXBindTemporaryExpr, ExprWithCleanups, UnaryOperator,
             CXXFunctionalCastExpr, CXXStaticCastExpr>(Holder))
      break;
    Below = Holder;
  }
  return {Receiver, true};
}
} // namespace

namespace {
/// Whether a pointer to \p Function formed at \p Site (the name of a function
/// or a lambda converted to a pointer) is converted to a declaration that
/// carries the DMibStaticStorage of each parameter that declares it (a pointer
/// whose own declarator declares the parameters so, a member of an aggregate
/// or one named by a designated initializer included), or given to a function
/// declared DMibDropsAnnotation, the explicit drop.
bool staticParametersCarried(const FunctionDecl *Function, const Expr *Site,
                             ASTContext &Context) {
  const Expr *Written = Site;
  while (Written) {
    Written = Written->IgnoreParenImpCasts();
    const auto *Address = dyn_cast<UnaryOperator>(Written);
    if (!Address || Address->getOpcode() != UO_AddrOf)
      break;
    Written = Address->getSubExpr();
  }
  if (!Function || !Written)
    return false;
  // The expression the conversion starts from: a name of the function, or
  // the lambda.
  const auto *Name = dyn_cast<DeclRefExpr>(Written);
  if (!(Name && Name->getDecl() == Function) && !isa<LambdaExpr>(Written))
    return false;
  const CConversion Conversion = conversionOf(Written, Context);
  if (!Conversion.bConverted)
    return true;
  const llvm::ArrayRef<const ParmVarDecl *> Declared =
      declaredPointerParameters(dyn_cast_or_null<ValueDecl>(Conversion.Receiver));
  for (unsigned i = 0; i < Function->getNumParams(); ++i)
    if ((staticStorageOfDeclaration(Function->getParamDecl(i)) ||
         staticStorageArray(Function->getParamDecl(i))) &&
        !(i < Declared.size() &&
          declaresAnnotation(Declared[i], AnnotationStaticStorage)))
      return false;
  return true;
}
} // namespace

/// How a parameter to const whose function keeps what it designates can be
/// declared so that its callers are judged by it: as it is
/// (DMibKeepsArgument), or another way where that declaration isn't read.
enum class EKeptAdvice { Declare, Template, Member, MemberByPointer, Lambda };

static EKeptAdvice keptAdviceOf(const ParmVarDecl *Parameter) {
  const auto *Function = dyn_cast_or_null<FunctionDecl>(
      Parameter ? Parameter->getDeclContext() : nullptr);
  if (!Function)
    return EKeptAdvice::Declare;
  const bool bPointer = Parameter->getType()->isPointerType();
  const auto *Method = dyn_cast<CXXMethodDecl>(Function);
  if (Method && Method->getParent()->isLambda())
    return bPointer ? EKeptAdvice::Declare : EKeptAdvice::Lambda;
  if (Method && Method->isImplicitObjectMemberFunction())
    return bPointer ? EKeptAdvice::MemberByPointer : EKeptAdvice::Member;
  const FunctionDecl *Pattern = Function->getTemplateInstantiationPattern();
  const unsigned iParameter = Parameter->getFunctionScopeIndex();
  return !bPointer && Pattern && iParameter < Pattern->getNumParams() &&
                 Pattern->getParamDecl(iParameter)->getType()->isDependentType()
             ? EKeptAdvice::Template
             : EKeptAdvice::Declare;
}

/// Whether \p Ref, a name of a function, is given, itself, its address or a
/// function object made of it, for a parameter declared
/// DMibGivenFunctionRunsArgumentInPlace.
static bool givenForDeclaredRunner(const Expr *Ref, ASTContext &Context) {
  const Expr *Given = Ref;
  for (int Depth = 0; Depth < 10; ++Depth) {
    const auto Parents =
        instantiatedParents(DynTypedNode::create(*Given), Context);
    const auto *Above = Parents.size() == 1 ? Parents[0].get<Expr>() : nullptr;
    if (!Above)
      return false;
    if (const auto *Call = dyn_cast<CallExpr>(Above)) {
      const FunctionDecl *Callee = Call->getDirectCallee();
      const unsigned Offset =
          isa<CXXOperatorCallExpr>(Call) &&
                  isa_and_nonnull<CXXMethodDecl>(Callee) &&
                  cast<CXXMethodDecl>(Callee)->isImplicitObjectMemberFunction()
              ? 1
              : 0;
      for (unsigned k = Offset; Callee && k < Call->getNumArgs(); ++k)
        if (Call->getArg(k) == Given)
          return givenFunctionRunsArgumentParameter(Callee, k - Offset);
      return false;
    }
    if (!isa<ImplicitCastExpr, ParenExpr, MaterializeTemporaryExpr,
             CXXBindTemporaryExpr, ExprWithCleanups, CXXConstructExpr,
             CXXFunctionalCastExpr, UnaryOperator>(Above))
      return false;
    Given = Above;
  }
  return false;
}

void ActorPhaseCheck::checkLostAtConversion(const DeclRefExpr *Ref,
                                            const FunctionDecl *Function,
                                            ASTContext &Context) {
  llvm::SmallVector<CReliedAt, 4> Relied;
  reliedOnBy(Function, Relied);
  if (Relied.empty() || isLambdaFunction(Function))
    return;
  const CConversion Conversion = conversionOf(Ref, Context);
  if (!Conversion.bConverted)
    return;
  const Decl *Receiver = Conversion.Receiver;
  // Not lost where the receiving declaration carries what the callers rely
  // on.
  // (D28: a function pointer's own declaration carries the parameter
  // annotations, parameter by parameter.)
  const llvm::ArrayRef<const ParmVarDecl *> Written =
      declaredPointerParameters(dyn_cast_or_null<ValueDecl>(Receiver));
  llvm::SmallVector<CReliedAt, 4> Lost;
  for (const CReliedAt &Each : Relied) {
    const bool bCarried =
        declaresAnnotation(Receiver, Each.On->Annotation) ||
        // (Given for a callable declared to run what it is given in place: that
        // it does is verified there, by this declaration.)
        (Each.iParameter >= 0 &&
         Each.On->Annotation == AnnotationRunsGivenFunctionInPlace &&
         givenForDeclaredRunner(Ref, Context)) ||
        (Each.iParameter >= 0 &&
         static_cast<size_t>(Each.iParameter) < Written.size() &&
         declaresAnnotation(Written[Each.iParameter], Each.On->Annotation));
    if (!bCarried)
      Lost.push_back(Each);
  }
  if (Lost.empty())
    return;
  diag(Ref->getBeginLoc(),
       "%0 is declared %1, which its callers rely on, but it is converted "
       "here to what carries no declaration (a pointer, a pointer to member, a "
       "type-erased callable), so a call through it is no longer judged as "
       "that declaration says; %select{call it directly|declare that parameter "
       "%1 in the pointer's own declaration, 'void (*p)(%1 T const &)'}2, or "
       "hand it on explicitly by a function declared DMibDropsAnnotation "
       "(fg_Unannotated) (names rule N1d)")
      << Function << Lost.front().On->Name
      // (The one of these that a call through a pointer reads.)
      << (Lost.front().iParameter >= 0 &&
          Lost.front().On->Annotation == AnnotationKeepsArgument);
}

void ActorPhaseCheck::registerMatchers(MatchFinder *Finder) {
  registerFunctionBoundary(Finder);
  // The translation unit itself: the flow engine runs at its end whether or
  // not anything in it is verified (its naming rule and its refusal warning
  // don't depend on a function; CONTRACTS.md §2.5.0 after the tenth audit).
  Finder->addMatcher(translationUnitDecl().bind("unit"), this);
  // The body of a class that keeps what it is given by a declared parameter
  // (keptMemberStores).
  if (KeptConstParameters)
    Finder->addMatcher(
        cxxMethodDecl(isDefinition(), unless(isImplicit())).bind("keeperBody"),
        this);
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
      explicitCastExpr(
          anyOf(cxxConstCastExpr(), cStyleCastExpr(), cxxFunctionalCastExpr()),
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
  Finder->addMatcher(functionDecl(isDefinition(), unless(cxxMethodDecl()))
                         .bind("listedFunction"),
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
  // `template struct TCGuard<CType>;` of a class that is instantiated already.
  Finder->addMatcher(classTemplateSpecializationDecl(unless(isDefinition()))
                         .bind("instantiatedAgain"),
                     this);
  // DMibReturnsPart on a lambda or its parameter: a misuse.
  Finder->addMatcher(lambdaExpr().bind("annotatedLambda"), this);
  // Swapping objects, `std::swap(mp_State, Other)`, assigns each of them, and
  // exchanging one, `std::exchange(mp_State, CState{})`, assigns the first.
  Finder->addMatcher(
      callExpr(
          argumentCountIs(2),
          callee(functionDecl(hasIdentifierName(lastNamesOf(vocabulary().SwapFunctions.names())))),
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
                   hasIdentifierName(lastNamesOf(vocabulary().ExchangeFunctions.names())))),
               unless(isInUnevaluatedContext()))
          .bind("exchange"),
      this);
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

/// Whether \p Call can give a part of the object it is called on, or of an
/// argument, by the declaration of its callee.
static bool declaredToGivePart(const CallExpr *Call) {
  const FunctionDecl *Callee = Call->getDirectCallee();
  if (!Callee)
    return false;
  if (canReturnPartOfObject(Callee))
    return true;
  for (unsigned i = 0; i < Callee->getNumParams(); ++i)
    if (canReturnPartOfParameter(Callee, i))
      return true;
  return false;
}

static bool derivesFrom(const CXXRecordDecl *Class, const CXXRecordDecl *Base);
static DynTypedNode parentOf(const Expr *E, ASTContext &Context,
                             const Expr *&Child);

namespace {
/// The flags of phases that an object of a class holds: in it, in its bases and
/// in the members it holds by value; the first of each type, and the first of
/// all.
struct CHeldFlags {
  const FieldDecl *First = nullptr;
  llvm::SmallDenseMap<const Type *, const FieldDecl *, 2> ByType;

  void add(const FieldDecl *Flag, const Type *Of) {
    if (!First)
      First = Flag;
    ByType.try_emplace(Of, Flag);
  }
};

/// What each class holds (heldFlags), by its canonical declaration: asked of a
/// complete class after the translation unit is parsed, when no class changes
/// any more.
struct CClassFlags {
  llvm::DenseMap<const CXXRecordDecl *, std::unique_ptr<CHeldFlags>> Of;
};
} // namespace

/// The canonical type of what \p Type is an array of, or of it, unqualified.
static const Type *unqualifiedElement(QualType Type, ASTContext &Context) {
  return Context.getBaseElementType(Type)
      .getCanonicalType()
      .getUnqualifiedType()
      .getTypePtr();
}

static const CHeldFlags &heldFlags(const CXXRecordDecl *Record,
                                   ASTContext &Context) {
  static const CHeldFlags None;
  if (!Record || !Record->hasDefinition())
    return None;
  Record = Record->getDefinition();
  auto &Of = astCache<CClassFlags>(Context).Of;
  const CXXRecordDecl *Key = Record->getCanonicalDecl();
  if (const auto It = Of.find(Key); It != Of.end())
    return *It->second;
  if (stackNearlyExhausted()) {
    const CHeldFlags *Found = nullptr;
    withStack([&] { Found = &heldFlags(Record, Context); });
    return *Found;
  }
  auto Held = std::make_unique<CHeldFlags>();
  auto Within = [&](QualType Type) {
    const CHeldFlags &Inner = heldFlags(
        Context.getBaseElementType(Type)->getAsCXXRecordDecl(), Context);
    if (!Inner.First)
      return;
    if (!Held->First)
      Held->First = Inner.First;
    for (const auto &[Type, Flag] : Inner.ByType)
      Held->ByType.try_emplace(Type, Flag);
  };
  for (const FieldDecl *Field : Record->fields()) {
    if (annotatedPhases(Field, AnnotationActorPhaseFlag))
      Held->add(Field, unqualifiedElement(Field->getType(), Context));
    Within(Field->getType());
  }
  for (const CXXBaseSpecifier &Base : Record->bases())
    Within(Base.getType());
  return *(Of[Key] = std::move(Held));
}

/// The flag of a phase that what \p Call is declared to give a part of
/// (declaredToGivePart, or the member \p Named) can be: any in the object and
/// in each argument declared so, by the types they are declared with and those
/// they are given with, whatever the type of the result is, as a part that
/// isn't named can be read as anything; one of the type of the result first.
/// Null when there is none.
static const ValueDecl *flagInPartGiven(const CallExpr *Call,
                                        const FieldDecl *Named,
                                        ASTContext &Context) {
  const FunctionDecl *Callee = Call->getDirectCallee();
  const QualType Result = Callee->getReturnType();
  // (What gives neither can't have its const cast away.)
  if (!Result->isPointerType() && !Result->isReferenceType())
    return nullptr;
  auto In = [&](QualType Object) -> const ValueDecl * {
    if (Object.isNull())
      return nullptr;
    if (Object->isPointerType() || Object->isReferenceType())
      Object = Object->getPointeeType();
    const CHeldFlags &Held = heldFlags(
        Context.getBaseElementType(Object)->getAsCXXRecordDecl(), Context);
    const auto It =
        Held.ByType.find(unqualifiedElement(Result->getPointeeType(), Context));
    return It != Held.ByType.end() ? It->second : Held.First;
  };
  if (Named)
    return In(Named->getType());
  if (const CMemberCall Member = memberCallOf(Call);
      Member && canReturnPartOfObject(Callee)) {
    const Expr *Object = Member->getImplicitObjectArgument();
    if (const ValueDecl *Flag =
            In(Object ? Object->IgnoreParenImpCasts()->getType() : QualType()))
      return Flag;
    if (const ValueDecl *Flag = In(Context.getCanonicalTagType(
            cast<CXXMethodDecl>(Callee)->getParent())))
      return Flag;
  }
  const unsigned Offset =
      isa<CXXOperatorCallExpr>(Call) && isa<CXXMethodDecl>(Callee) &&
              cast<CXXMethodDecl>(Callee)->isImplicitObjectMemberFunction()
          ? 1
          : 0;
  for (unsigned i = 0;
       i < Callee->getNumParams() && i + Offset < Call->getNumArgs(); ++i) {
    if (!canReturnPartOfParameter(Callee, i))
      continue;
    const Expr *Argument = Call->getArg(i + Offset)->IgnoreParenImpCasts();
    // The flag itself, given by its address.
    if (const auto *Address = dyn_cast<UnaryOperator>(Argument);
        Address && Address->getOpcode() == UO_AddrOf) {
      const Expr *Of = Address->getSubExpr()->IgnoreParenImpCasts();
      const ValueDecl *Given = nullptr;
      if (const auto *Member = dyn_cast<MemberExpr>(Of))
        Given = Member->getMemberDecl();
      else if (const auto *Ref = dyn_cast<DeclRefExpr>(Of))
        Given = Ref->getDecl();
      if (Given && annotatedPhases(Given, AnnotationActorPhaseFlag))
        return Given;
    }
    if (const ValueDecl *Flag = In(Argument->getType()))
      return Flag;
    if (const ValueDecl *Flag = In(Callee->getParamDecl(i)->getType()))
      return Flag;
  }
  return nullptr;
}

/// What is used of what \p Cast, a reference or a pointer that can change it,
/// designates: through casts, a dereference or an element, the expression that
/// is used, an lvalue, or a pointer that a member function is called through;
/// with \p bKept, a pointer that is kept, given or returned as one that can
/// change it. Null where it is only compared, tested, dropped or converted to
/// const.
/// A member that is named on the way isn't what is given: null too.
static const Expr *usedThrough(const Expr *Cast, bool &bKept,
                               ASTContext &Context) {
  const Expr *At = Cast;
  DynTypedNode Node = DynTypedNode::create(*Cast);
  for (int Depth = 0; Depth < 256; ++Depth) {
    const auto Parents = instantiatedParents(Node, Context);
    if (Parents.empty())
      return At;
    Node = Parents[0];
    if (Node.get<ParenExpr>() || Node.get<ExprWithCleanups>() ||
        Node.get<MaterializeTemporaryExpr>())
      continue;
    const bool bPointer = !At->isGLValue();
    if (const auto *Member = Node.get<MemberExpr>()) {
      // (A flag that is named is judged there.)
      return isa<FieldDecl>(Member->getMemberDecl()) ? nullptr : At;
    }
    if (const auto *Other = Node.get<CastExpr>()) {
      const QualType Type = Other->getType();
      // (What a reference is cast to, or read as, is what its use is judged
      // by.)
      if (!bPointer && Other->getCastKind() != CK_ArrayToPointerDecay)
        if (!isa<ExplicitCastExpr>(Other) || !Other->isGLValue())
          return At;
      if (Other->isGLValue()
              ? Type.isConstQualified()
              : Type->isBooleanType() || Type->isVoidType() ||
                    (Type->isPointerType() && pointsToConst(Type)))
        return nullptr;
      if (!Other->isGLValue() && !Type->isPointerType()) {
        bKept = true;
        return At;
      }
      At = Other;
      continue;
    }
    if (!bPointer)
      return At;
    if (const auto *Element = Node.get<ArraySubscriptExpr>()) {
      At = Element;
      continue;
    }
    if (const auto *Unary = Node.get<UnaryOperator>();
        Unary && Unary->getOpcode() == UO_Deref) {
      At = Unary;
      continue;
    }
    if (const auto *Binary = Node.get<BinaryOperator>();
        Binary && Binary->isComparisonOp())
      return nullptr;
    if (Node.get<CompoundStmt>())
      return nullptr;
    bKept = true;
    return At;
  }
  return At;
}

/// Where a pointer that the call \p Call gives back to what it is given,
/// `T const *fg_Pointer(DMibReturnsPart() T const &_Value)`, can change it: the
/// call, when it points to what isn't const, or where the const is cast away,
/// `const_cast<bool *>(fg_Pointer(Flag))`. Null when it can't.
static const Expr *mutableAddressOf(const CallExpr *Call, ASTContext &Context) {
  if (!Call->getType()->isPointerType())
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

/// Whether \p Field is declared `DMibSetInConstructor`, which is verified as
/// const would be: not `mutable`, nor a reference, whose referent isn't part
/// of the object. A member that is const itself the compiler verifies.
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
  // An instantiation of a template written with a dependent result that
  // makes it void: the declaration means nothing there, no misuse (written
  // void, it is one).
  if (Result->isVoidType())
    if (const FunctionDecl *Pattern =
            Function->getTemplateInstantiationPattern();
        Pattern && Pattern->getReturnType()->isDependentType())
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

/// Whether \p S, or what is in it, depends on a template's parameters.
static bool isDependent(const Stmt *S) {
  llvm::SmallVector<const Stmt *, 16> Work{S};
  while (!Work.empty()) {
    const Stmt *Each = Work.pop_back_val();
    if (!Each)
      continue;
    if (const auto *E = dyn_cast<Expr>(Each);
        E && E->isInstantiationDependent())
      return true;
    if (const auto *Declarations = dyn_cast<DeclStmt>(Each))
      for (const Decl *Declared : Declarations->decls())
        if (const auto *Value = dyn_cast<ValueDecl>(Declared);
            Value && Value->getType()->isInstantiationDependentType())
          return true;
    llvm::append_range(Work, Each->children());
  }
  return false;
}

// A list entry is a declaration (R363 (c), R386, R388): the body of a free
// function of one parameter that MoveFunctions or ForwardFunctions names is held
// to it where it is defined. Of a template, what doesn't depend on its
// parameters as it is written, and else each instantiation, of which the first
// that does more is reported, once for the template.
void ActorPhaseCheck::checkListedCast(const FunctionDecl *Function,
                                      ASTContext &Context) {
  if (!Function->hasBody() || isa<CXXMethodDecl>(Function))
    return;
  const FunctionDecl *Pattern = Function->getTemplateInstantiationPattern();
  const FunctionDecl *Written = (Pattern ? Pattern : Function)->getCanonicalDecl();
  const auto [It, Inserted] = ListedCasts.try_emplace(Written, false);
  if (Inserted)
    It->second =
        isListedMoveOrForward(Function) &&
        !Context.getSourceManager().isInSystemHeader(Written->getLocation());
  if (!It->second || Function->getNumParams() != 1)
    return;
  const QualType Type = Function->getReturnType();
  const bool ByValue = !Type->isReferenceType() && !Type->isPointerType() &&
                       !Type->isInstantiationDependentType() &&
                       !Type->isUndeducedType();
  const Stmt *Beyond = ByValue ? nullptr : beyondCast(Function);
  if (!ByValue && (!Beyond || (Function->isDependentContext() &&
                               isDependent(Beyond))))
    return;
  // Told once.
  It->second = false;
  std::string Instantiated;
  if (Pattern) {
    llvm::raw_string_ostream Stream(Instantiated);
    Function->getNameForDiagnostic(Stream, Context.getPrintingPolicy(),
                                   /*Qualified=*/true);
  }
  diag(ByValue ? (Pattern ? Pattern : Function)->getLocation()
               : Beyond->getBeginLoc(),
       "%0 is listed as a move or a forward (MoveFunctions, "
       "ForwardFunctions), which its callers take for a cast of its argument, "
       "but %select{its body does more here|it gives a value}1%select{| where "
       "it is instantiated as '%3'}2; only return the parameter through casts "
       "to a reference or a pointer, or take it off the list")
      << (Pattern ? Pattern : Function) << ByValue << (Pattern != nullptr)
      << Instantiated;
}

/// Whether \p Class says something of what its objects hold
/// (checkContentWords).
static bool hasContentWords(const CXXRecordDecl *Class) {
  return keepsContentWithin(Class) || endRunsContent(Class);
}

void ActorPhaseCheck::check(const MatchFinder::MatchResult &Result) {
  // The translation unit, for the flow engine at its end.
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
  if (const auto *Method = Result.Nodes.getNodeAs<CXXMethodDecl>("keeperBody")) {
    llvm::SmallVector<std::pair<const FieldDecl *, const Expr *>, 2> Stores;
    keptMemberStores(Method, Context, Stores);
    for (const auto &[Member, Stored] : Stores)
      diag(Stored->getExprLoc(),
           "%0 can refer to what %1 is given to keep only as long as the object "
           "lives (DMibKeepsArgument), but here it, a part of it, or what it "
           "holds is stored in a variable that outlives the object; keep it "
           "only in the object and in local variables")
          << Member << Method->getParent();
    llvm::SmallVector<CStoredBeside, 2> Beside;
    storesBesideNamed(Method, Context, Beside);
    for (const CStoredBeside &Each : Beside)
      diag(Each.Value->getExprLoc(),
           "%0 is declared to be kept in %1 (DMibKeepsArgumentIn), but here it is "
           "put into %2, a member that it doesn't name, so what gives %2 out isn't "
           "asked about it; name each member that it is kept in")
          << Each.Parameter << Each.Named << Each.Member;
    return;
  }
  if (const auto *Function =
          Result.Nodes.getNodeAs<FunctionDecl>("listedFunction")) {
    checkListedCast(Function, Context);
    return;
  }
  if (checkOwnActor(Result))
    return;
  if (const auto *Lambda = Result.Nodes.getNodeAs<LambdaExpr>("annotatedLambda")) {
    // (On a parameter it is a declaration like any other; on the call
    // operator its object is the closure, which no caller names.)
    if (const CXXMethodDecl *Operator = Lambda->getCallOperator();
        Operator && llvm::any_of(Operator->specific_attrs<AnnotateAttr>(),
                                 [](const AnnotateAttr *Attribute) {
                                   return Attribute->getAnnotation() ==
                                          AnnotationReturnsPart;
                                 }))
      diag(Lambda->getBeginLoc(),
           "a lambda is declared to return a part of the object it is called "
           "on (DMibReturnsPart), which on a lambda is a misuse: its object is "
           "the closure, which its callers don't give, so nothing is "
           "credited; declare the parameter whose part it returns instead");
    if (const CXXMethodDecl *Operator = Lambda->getCallOperator();
        Operator && llvm::any_of(Operator->specific_attrs<AnnotateAttr>(),
                                 [](const AnnotateAttr *Attribute) {
                                   return Attribute->getAnnotation() ==
                                          AnnotationReturnsReachable;
                                 }))
      diag(Lambda->getBeginLoc(),
           "a lambda is declared to return what is reachable from the object "
           "it is called on (DMibReturnsReachable), which on a lambda is a "
           "misuse: its object is the closure, which its callers don't give, "
           "so nothing is credited; declare the parameter it is reached from "
           "instead");
    if (const CXXMethodDecl *Operator = Lambda->getCallOperator();
        Operator && declaresAnnotation(Operator, AnnotationReturnsPartOrStatic))
      diag(Lambda->getBeginLoc(),
           "a lambda is declared to return a part of the object it is called on, "
           "or an object with static storage (DMibReturnsPartOrStatic), which on "
           "a lambda is a misuse: its object is the closure, which its callers "
           "don't give, so nothing is credited; declare the parameter whose part "
           "it returns instead");
    if (annotatedLambda(Lambda, AnnotationAdvancesWithin))
      diag(Lambda->getBeginLoc(),
           "a parameter of a lambda is declared DMibAdvancesWithin, which on "
           "a lambda is a misuse: its body isn't verified as a function's, so "
           "nothing is credited; declare a named function so instead");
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
      unlistedCollection(Field) &&
      // (A container that declares its element by annotation is one.)
      !(Field->getType()->getAsCXXRecordDecl() &&
        flow::localAnnotatedContainer(
            Field->getType()->getAsCXXRecordDecl())
            .first))
    if (const Decl *Written = writtenDeclaration(Field, Context);
        WrittenMisuses.insert({Written->getCanonicalDecl(), 41}).second)
      reportUnlisted(cast<NamedDecl>(Written), "DMibActorEntries", nullptr,
                     Field->getType());
  // The class rule (checkEntriesOfClass) of a class that declares a pointer
  // member of either kind that holds entries of a member: DMibActorEntriesOf
  // or DMibActorEntryCleared, not a misuse.
  if (const auto *Field = Result.Nodes.getNodeAs<FieldDecl>("annotatedField");
      Field && (entriesOfDeclaration(Field) || creditedEntryCleared(Field)))
    checkEntriesOfClass(dyn_cast_or_null<CXXRecordDecl>(namedClassOf(Field)));
  // (An explicit specialization is written, also a member's of an instantiated class.)
  const auto IsWritten = [](const FunctionDecl *Function) {
    return Function->getTemplateSpecializationKind() == TSK_ExplicitSpecialization ||
           !instantiatedDeclaration(Function);
  };
  // Two words of the entries that can't both be true: reported on each declaration that
  // writes one of them and has the other.
  bool bContradicts = false;
  if (const auto *Function =
          Result.Nodes.getNodeAs<FunctionDecl>("annotatedFunction");
      Function && IsWritten(Function) &&
      llvm::any_of(std::array<StringRef, 4>{
                       "malterlib-removes-entries", "malterlib-adds-entry",
                       "malterlib-keeps-entries", flow::AnnotationKeepsEntriesIf},
                   [&](StringRef Kind) { return writtenAnnotation(Function, Kind); })) {
    const auto [One, Other] = flow::localContradictingWords(Function);
    bContradicts = !One.empty();
    if (bContradicts && One == Other)
      diag(Function->getLocation(),
           "%0 is declared DMibKeepsEntriesIf with two conditions, which is a misuse: "
           "it credits nothing; give it one")
          << Function;
    else if (bContradicts)
      diag(Function->getLocation(),
           "%0 is declared both %1 and %2, which can't both be true, so neither is "
           "credited; keep the one that is true")
          << Function << One << Other;
  }
  // DMibKeepsEntriesIf: one condition, on the first declaration.
  if (const auto *Function =
          Result.Nodes.getNodeAs<FunctionDecl>("annotatedFunction");
      Function && !bContradicts &&
      writtenAnnotation(Function, flow::AnnotationKeepsEntriesIf) &&
      IsWritten(Function)) {
    const flow::EKeepsIfPlace Place = flow::localKeepsIfPlace(Function);
    if (llvm::any_of(Function->specific_attrs<AnnotateAttr>(),
                     [](const AnnotateAttr *Attribute) {
                       return Attribute->getAnnotation() ==
                                  flow::AnnotationKeepsEntriesIf &&
                              !flow::localHasOneCondition(Attribute);
                     }))
      diag(Function->getLocation(),
           "%0 is declared DMibKeepsEntriesIf without one condition, which is a "
           "misuse: it credits nothing; give it one constant condition, or "
           "declare the function DMibKeepsEntries")
          << Function;
    else if (Place == flow::EKeepsIfPlace::OtherCondition) {
      // (Where it is first declared it is right: said of the later one.)
      if (Function != Function->getFirstDecl())
        diag(Function->getLocation(),
             "%0 is declared DMibKeepsEntriesIf here with another condition than where "
             "it is first declared, so nothing is credited; give it one condition, there")
            << Function;
    } else if (Place == flow::EKeepsIfPlace::NotFirst)
      diag(Function->getLocation(),
           "%0 is declared DMibKeepsEntriesIf here, but not where it is first "
           "declared, so nothing is credited; declare it so there")
          << Function;
  }
  // DMibActorEntries on a static data member: the phases are an object's,
  // and a static member belongs to none.
  if (const auto *Static = Result.Nodes.getNodeAs<VarDecl>("annotatedVariable");
      Static && Static->isStaticDataMember() &&
      !instantiatedDeclaration(Static) &&
      writtenAnnotation(Static, AnnotationActorEntries))
    diag(Static->getLocation(),
         "%0 is a static member: DMibActorEntries needs a member of an object, "
         "whose phases it names; it credits nothing")
        << Static;
  for (const char *Id : {"annotatedParameter", "annotatedVariable",
                         "annotatedField", "annotatedFunction"})
    if (const auto *Declared = Result.Nodes.getNodeAs<DeclaratorDecl>(Id)) {
      const bool bInstantiated = instantiatedDeclaration(Declared);
      for (const auto *Attribute : Declared->specific_attrs<AnnotateAttr>())
        if (!Attribute->isInherited() &&
            (!bInstantiated ||
             Attribute->getAnnotation() == AnnotationTellsContentHeld) &&
            misplacedKind(Declared, Attribute->getAnnotation()) &&
            // DMibActorEntries is also on the receiving declaration of a
            // boundary (a parameter, a variable, a function's result).
            Attribute->getAnnotation() != AnnotationActorEntries) {
          diag(Declared->getLocation(),
               "%0 is declared with an annotation ('%1') on a declaration "
               "kind it isn't for: it credits nothing; see the annotation's "
               "documentation for where it is written")
              << Declared << Attribute->getAnnotation();
          break;
        }
    }
  // DMibEndReadsNothing: the destructor's own body is held to it, as of each
  // instantiation.
  if (const auto *Destructor = dyn_cast_or_null<CXXDestructorDecl>(
          Result.Nodes.getNodeAs<FunctionDecl>("annotatedFunction"))) {
    if (writtenAnnotation(Destructor, AnnotationEndReadsNothing) &&
        statedOnlyLater(Destructor, AnnotationEndReadsNothing))
      diag(Destructor->getLocation(),
           "%0 is declared to read nothing through what its object refers to "
           "(DMibEndReadsNothing) here, but not where it is first declared, so "
           "it credits nothing; declare it there")
          << Destructor;
    if (Destructor->doesThisDeclarationHaveABody() &&
        !Destructor->isDependentContext() && Destructor->isUserProvided() &&
        !writtenEndReads(Destructor) && !unverifiedFunction(Destructor)) {
      llvm::SmallVector<CEndRead, 4> Reads;
      readsAtEnd(Destructor, *Result.Context, Reads);
      for (const CEndRead &Each : Reads)
        if (Each.Member)
          diag(Each.At->getExprLoc(),
               "%0 is declared to read nothing through what its object refers "
               "to (DMibEndReadsNothing), but %1 is used here, by which it "
               "can; only %select{test it, compare it or |}2give it another "
               "value, or take the declaration away")
              << Destructor << Each.Member << Each.bOnlyWritten;
        else if (Each.bMadeAddress)
          diag(Each.At->getExprLoc(),
               "%0 is declared to read nothing through what its object refers "
               "to (DMibEndReadsNothing), but an address is made here of what "
               "isn't one, by which it can; keep what it refers to as a "
               "pointer, or take the declaration away")
              << Destructor;
        else
          diag(Each.At->getExprLoc(),
               "%0 is declared to read nothing through what its object refers "
               "to (DMibEndReadsNothing), but the object is given on here, by "
               "which it can; use only the members that refer to nothing, or "
               "take the declaration away")
              << Destructor;
    }
  }
  // DMibOwnsLinked only on a member of a class type held by value: the
  // intrusive collection itself, not a reference or pointer to one, nor a
  // scalar or an array.
  if (const auto *Field = Result.Nodes.getNodeAs<FieldDecl>("annotatedField");
      Field && !instantiatedDeclaration(Field) &&
      writtenAnnotation(Field, AnnotationOwnsLinked) &&
      !ownsLinkedCandidate(Field))
    diag(Field->getLocation(),
         "%0 is declared DMibOwnsLinked, but it is %1, not a collection held "
         "by value, which is a misuse: the annotation says what is linked in "
         "the member it is written on belongs to the object; it credits "
         "nothing")
        << Field << Field->getType();
  // DMibOwnedPart only on a pointer member (or an array of pointers): what a
  // member holds by value is a part already, and an owner is one by the
  // lists.
  if (const auto *Field = Result.Nodes.getNodeAs<FieldDecl>("annotatedField");
      Field && !instantiatedDeclaration(Field) &&
      writtenAnnotation(Field, AnnotationOwnedPart) &&
      !ownedPartCandidate(Field))
    diag(Field->getLocation(),
         "%0 is declared DMibOwnedPart, but it is %1, not a pointer or an "
         "array of pointers, which is a misuse: what a member holds by value "
         "is a part of the object already, and an owner is one by "
         "OwnerTypes; it credits nothing")
        << Field << Field->getType();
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
          std::pair{AnnotationReturnsPartOrStatic, "DMibReturnsPartOrStatic"},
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
    for (const CXXMethodDecl *Overridden :
         snapshotOf(Override->overridden_methods())) {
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
      Same = returnsPartOrStaticOfObject(Override) ==
             returnsPartOrStaticOfObject(Overridden);
      for (unsigned iParameter = 0;
           Same && iParameter < Override->getNumParams() &&
           iParameter < Overridden->getNumParams();
           ++iParameter)
        Same = returnsPartOrStaticOfParameter(Override, iParameter) ==
               returnsPartOrStaticOfParameter(Overridden, iParameter);
      if (!Same)
        diag(Override->getLocation(),
             "%0 isn't declared to return a part of what it is given, or an "
             "object with static storage (DMibReturnsPartOrStatic), as %1, which "
             "it overrides, is; declare them the same")
            << Override << Overridden;
    }
    // DMibNotCoroutine too, as a virtual call is credited by the function it
    // names.
    for (const CXXMethodDecl *Overridden :
         snapshotOf(Override->overridden_methods()))
      if (declaredNotCoroutine(Overridden) && !declaredNotCoroutine(Override))
        diag(Override->getLocation(),
             "%0 isn't declared to be no coroutine (DMibNotCoroutine) as %1, "
             "which it overrides, is; declare them the same")
            << Override << Overridden;
    // DMibNotGivenBack alike, on its parameters: a virtual call is judged by
    // the function it names.
    for (const CXXMethodDecl *Overridden :
         snapshotOf(Override->overridden_methods()))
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
    // DMibResultHoldsCopyOfArgument alike: a caller through the base judges by
    // it what the result holds.
    for (const CXXMethodDecl *Overridden :
         snapshotOf(Override->overridden_methods()))
      for (unsigned iParameter = 0;
           iParameter < Override->getNumParams() &&
           iParameter < Overridden->getNumParams();
           ++iParameter)
        if (resultHoldsCopyOfParameter(Override, iParameter) !=
            resultHoldsCopyOfParameter(Overridden, iParameter))
          diag(Override->getParamDecl(iParameter)->getLocation(),
               "%0 of %1 and the same parameter of %2, which it overrides, "
               "aren't both declared to be copied into the result "
               "(DMibResultHoldsCopyOfArgument), and a virtual call is judged "
               "by the function it names; declare them the same")
              << Override->getParamDecl(iParameter) << Override << Overridden;
    // And declared DMibStaticStorage, of its result and its parameters, as
    // what it overrides is, which a virtual call is credited by.
    for (const CXXMethodDecl *Overridden :
         snapshotOf(Override->overridden_methods())) {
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
           ++iParameter) {
        auto Static = [&](const FunctionDecl *Of) {
          return staticStorageOfDeclaration(Of->getParamDecl(iParameter)) ||
                 staticStorageArray(Of->getParamDecl(iParameter));
        };
        if (Static(Overridden) != Static(Override))
          diag(Override->getParamDecl(iParameter)->getLocation(),
               "%0 of %1 isn't declared to point to what has static storage "
               "duration (DMibStaticStorage) as the same parameter of %2, "
               "which it overrides, is; declare them the same")
              << Override->getParamDecl(iParameter) << Override << Overridden;
      }
    }
    for (const CXXMethodDecl *Overridden :
         snapshotOf(Override->overridden_methods()))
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
    if (KeptConstParameters && !Ref->isInstantiationDependent() &&
        !Unevaluated(Ref))
      checkLostAtConversion(Ref, Function, Context);
    // Its phases, as of any function (a pointer to a function with a
    // parameter declared DMibStaticStorage or DMibActorEntriesOf is the flow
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
          std::pair{AnnotationReturnsPartOrStatic, "DMibReturnsPartOrStatic"},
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
        staticStorageSlotReference(Declared) || staticStorageArray(Declared) ||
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
    // (`T *_Atomic` is as indeterminate as a pointer; `std::atomic<T *>` is
    // made null.)
    // (Nor are the elements of an array declared DMibStaticStorage.)
    const bool bArray = staticStorageArray(Declared);
    if (Type.isNull() ||
        !(Type->isPointerType() || Type->getAs<AtomicType>() || bArray) ||
        (!staticStorageStated(Declared) && !entriesOfName(Declared) &&
         !creditedEntryCleared(Declared)) ||
        (staticStorageStated(Declared) && staticStorageMisuse(Declared) &&
         !bArray))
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
  // What a precompiled header says another file instantiates, `extern
  // template`, was left out there: the compile that instantiates it judges it
  // all, also its member classes.
  if (const auto *Again =
          Result.Nodes.getNodeAs<ClassTemplateSpecializationDecl>(
              "instantiatedAgain");
      Again && Again->getTemplateSpecializationKind() ==
                   TSK_ExplicitInstantiationDefinition)
    if (const CXXRecordDecl *Defined = Again->getDefinition();
        Defined && Defined->isFromASTFile()) {
      llvm::SmallVector<const CXXRecordDecl *, 4> Classes{Defined};
      while (!Classes.empty()) {
        const CXXRecordDecl *Class = Classes.pop_back_val();
        if (hasContentWords(Class))
          ContentClasses.insert(Class);
        for (const Decl *Each : Class->decls())
          if (const auto *Inner = dyn_cast<CXXRecordDecl>(Each);
              Inner && Inner->isThisDeclarationADefinition() &&
              !Inner->isDependentContext())
            Classes.push_back(Inner);
      }
    }
  if (const auto *Declared =
          Result.Nodes.getNodeAs<NamedDecl>("annotatedKind")) {
    if (const auto *Class = dyn_cast<CXXRecordDecl>(Declared);
        Class && Class->isThisDeclarationADefinition() &&
        !Class->isDependentContext() && hasContentWords(Class))
      ContentClasses.insert(Class);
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
           AnnotationReturnsPartOrStatic,
           AnnotationReturnsThreadLocal, AnnotationReturnsGivenThreadLocal,
           AnnotationKeepsGivenFunction, AnnotationIntrusiveLink,
           AnnotationIntrusiveCollection, AnnotationKeepsContentWithin,
           AnnotationEndRunsContent, AnnotationTellsContentHeld},
          Name);
      const bool ClassForm = llvm::is_contained({AnnotationKeepsGivenFunction,
                                                 AnnotationIntrusiveLink,
                                                 AnnotationIntrusiveCollection,
                                                 AnnotationKeepsContentWithin,
                                                 AnnotationEndRunsContent},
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
    // A result annotation on a coroutine (by its body, never its result
    // type: coroutineByBody) is a misuse, credited nowhere: what its future
    // gives crosses a suspension before the caller sees it.
    // DMibStaticStorage is the one that applies (round 326). The one
    // routine, reported where it is written (coroutineMisuseAt, round 328).
    const FunctionDecl *Misused = coroutineMisuseAt(Function);
    // What isn't credited because the declaration doesn't tell that it is none.
    const bool Uncredited =
        !isLambdaFunction(Function) && uncreditedAsCoroutine(Function);
    const bool Coroutine = Misused != nullptr || Uncredited;
    // (A part that the result can't be is that misuse, whatever it is.)
    const bool NoPart = Uncredited && !resultCanBePart(Function);
    if (Uncredited)
      for (const auto &[Kind, Name, Number] :
           {std::tuple{AnnotationReturnsPart, "DMibReturnsPart", 46},
            std::tuple{AnnotationActorEntriesOf, "DMibActorEntriesOf", 47},
            std::tuple{AnnotationReturnsReachable, "DMibReturnsReachable", 48},
            std::tuple{AnnotationReturnsPartOrStatic, "DMibReturnsPartOrStatic",
                       70},
            std::tuple{AnnotationFreshStorage, "DMibFreshStorage", 49}})
        if (const NamedDecl *At = writtenAt(Function, std::nullopt, Kind);
            At &&
            !(NoPart && (Kind == AnnotationReturnsPart ||
                         Kind == AnnotationReturnsPartOrStatic)) &&
            Once(Written, Number))
          diag(At->getLocation(),
               "%0 is declared %1, but what it returns is a type with a "
               "promise, so by its declaration it may be a coroutine, and "
               "nothing is credited; declare it DMibNotCoroutine if it is "
               "none, else take %1 away")
              << diagnosticDecl(Written) << Name;
    // DMibNotCoroutine: held to where the body is; it says nothing of a
    // function whose result type has no promise (of a template, only one that
    // no instantiation gives one).
    if (Misused && declaredNotCoroutine(Function) && Once(Misused, 43)) {
      const FunctionDecl *Defined = Misused->getDefinition();
      diag((Defined ? Defined : Misused)->getLocation(),
           "%0 is declared to be no coroutine (DMibNotCoroutine), but its body "
           "is one (it has a co_await, co_yield or co_return): callers "
           "credit what it is declared by that; take the declaration away, or "
           "make it a function that only gives a future")
          << diagnosticDecl(Misused);
    } else if (writtenAnnotation(Written, AnnotationNotCoroutine)) {
      if (statedOnlyLater(Function, AnnotationNotCoroutine)) {
        if (Once(Written, 44))
          diag(Written->getLocation(),
               "%0 is declared to be no coroutine (DMibNotCoroutine) here, but "
               "not where it is first declared, so the calls that see only "
               "that declaration don't know it; declare it so there")
              << diagnosticDecl(Written);
      } else if (!promiseResult(Function) &&
                 !Written->getReturnType()->isDependentType() &&
                 !Written->getReturnType()->isUndeducedType() &&
                 Once(Written, 45))
        diag(Written->getLocation(),
             "%0 is declared to be no coroutine (DMibNotCoroutine), but it "
             "returns %1, for which there is no promise, so that it can't be "
             "one: the declaration says nothing; take it away")
            << diagnosticDecl(Written) << Written->getReturnType();
    }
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
    // DMibReturnsPartOrStatic(), by the same rules.
    if (statedOnlyLater(Function, AnnotationReturnsPartOrStatic) ||
        parameterStatedOnlyLater(Function, AnnotationReturnsPartOrStatic))
      diag(Function->getLocation(),
           "%0 or one of its parameters is declared to return a part of what it "
           "is given, or an object with static storage "
           "(DMibReturnsPartOrStatic), here, but not where %0 is first declared, "
           "so the calls that see only that declaration don't know it; declare "
           "it so there")
          << Function;
    if (!isLambdaFunction(Function) && (!Coroutine || NoPart) &&
        writtenAnnotation(Written, AnnotationReturnsPartOrStatic)) {
      if (!Method || Method->isStatic()) {
        if (Once(Written, 71))
          diag(Written->getLocation(),
               "%0 is declared to return a part of the object it is called on, or "
               "an object with static storage (DMibReturnsPartOrStatic), but it "
               "is called on no object; declare the parameter whose part it "
               "returns so instead")
              << Written;
      } else if (!resultCanBePart(Function) && Once(Written, 72))
        diag(Written->getLocation(),
             "%0 is declared to return a part of what it is given, or an object "
             "with static storage (DMibReturnsPartOrStatic), but it returns %1, "
             "%select{which can't refer to anything|an owner by value, a new "
             "object and neither}2")
            << Written << Function->getReturnType() << ownerResult(Function);
    }
    // DMibReturnsReachable() on a function names the object it is called
    // on: only of a non-static member function.
    if (!isLambdaFunction(Function) &&
        writtenAnnotation(Written, AnnotationReturnsReachable) &&
        (!Method || Method->isStatic()) && Once(Written, 42))
      diag(Written->getLocation(),
           "%0 is declared to return what is reachable from the object it is "
           "called on (DMibReturnsReachable), but it is called on no object; "
           "declare the parameter it is reached from so instead")
          << Written;
    // DMibReturnsPart on a function names the object it is called on: only
    // of a non-static member function, whose result can refer to it. ONE
    // set of rules for a plain declaration and an instantiation, decided on
    // what clang made (the instantiation's types), reported once at the
    // written declaration (round 361).
    if (!isLambdaFunction(Function) && (!Coroutine || NoPart) &&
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
    if (statedOnlyLater(Function, AnnotationUnverified))
      diag(Function->getLocation(),
           "%0 is declared so that its body isn't verified (DMibUnverified) "
           "here, but not where it is first declared, so it credits nothing "
           "and the body is verified; declare it so there")
          << Function;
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
  // What a function is given to compare by.
  if (const auto *Parameter =
          Result.Nodes.getNodeAs<ParmVarDecl>("annotatedParameter");
      Parameter && writtenAnnotation(Parameter, AnnotationEntryComparer))
    GivenComparers.insert(Parameter);
  if (const auto *Parameter =
          Result.Nodes.getNodeAs<ParmVarDecl>("annotatedParameter");
      Parameter &&
      writtenAnnotation(Parameter, AnnotationResultHoldsCopyOfArgument))
    if (const auto *Function =
            dyn_cast<FunctionDecl>(Parameter->getDeclContext());
        Function && !Function->isTemplated() &&
        keepsContentWithin(Function->getReturnType()->getAsCXXRecordDecl()))
      IntoContent.insert(Parameter);
  // DMibKeepsEntries where no body can be held to it: it credits nothing. (In a
  // template it is for the containers that this is instantiated with.)
  if (const auto *Parameter =
          Result.Nodes.getNodeAs<ParmVarDecl>("annotatedParameter");
      Parameter && writtenAnnotation(Parameter, "malterlib-keeps-entries") &&
      !Parameter->getType()->isDependentType() &&
      !flow::localWordCanHold(Parameter))
    if (const auto *Function =
            dyn_cast<FunctionDecl>(Parameter->getDeclContext());
        Function && !Function->getTemplateInstantiationPattern())
      diag(Parameter->getLocation(),
           "%0 is declared to keep the entries of the container it is given "
           "(DMibKeepsEntries), but %1 is no reference or pointer to a "
           "container, or to a class derived from one, so nothing holds the "
           "body of %2 to it, and no call is judged by it; declare it on the "
           "container's own parameter, or declare the class "
           "DMibEntryContainer(...)")
          << Parameter << Parameter->getType() << Function;
  // What a parameter is declared that isn't credited because the function may
  // be a coroutine by its declaration (uncreditedAsCoroutine).
  if (const auto *Parameter =
          Result.Nodes.getNodeAs<ParmVarDecl>("annotatedParameter"))
    if (const auto *Function =
            dyn_cast<FunctionDecl>(Parameter->getDeclContext());
        Function && uncreditedAsCoroutine(Function)) {
      const FunctionDecl *Written = Function->getTemplateInstantiationPattern();
      const unsigned Index = Parameter->getFunctionScopeIndex();
      const ParmVarDecl *WrittenParameter =
          Written && Index < Written->getNumParams()
              ? Written->getParamDecl(Index)
              : Parameter;
      for (const auto &[Kind, Name, Number] :
           {std::tuple{AnnotationReturnsPart, "DMibReturnsPart", 50},
            std::tuple{AnnotationNotGivenBack, "DMibNotGivenBack", 51},
            std::tuple{AnnotationReturnsReachable, "DMibReturnsReachable", 52},
            std::tuple{AnnotationReturnsPartOrStatic, "DMibReturnsPartOrStatic",
                       73},
            std::tuple{AnnotationAdvancesWithin, "DMibAdvancesWithin", 53},
            std::tuple{AnnotationResultHoldsCopyOfArgument,
                       "DMibResultHoldsCopyOfArgument", 54}})
        // (Of a closure's parameters only the part is credited at all. What
        // the result can't be or hold is that misuse, below.)
        if (const NamedDecl *At = writtenAt(Function, Index, Kind);
            At &&
            (!isLambdaFunction(Function) || Kind == AnnotationReturnsPart ||
             Kind == AnnotationReturnsPartOrStatic) &&
            !((Kind == AnnotationReturnsPart ||
               Kind == AnnotationReturnsPartOrStatic) &&
              !resultCanBePart(Function)) &&
            !(Kind == AnnotationResultHoldsCopyOfArgument &&
              !canReferBack(Function->getReturnType(), Context)) &&
            Once(WrittenParameter, Number))
          diag(At->getLocation(),
               "%0 is declared %1, but what %2 returns is a type with a "
               "promise, so by its declaration it may be a coroutine, and "
               "nothing is credited; declare %2 DMibNotCoroutine if it is "
               "none, else take %1 away")
              << At << Name << diagnosticDecl(Written ? Written : Function);
    }
  if (const auto *Parameter =
          Result.Nodes.getNodeAs<ParmVarDecl>("annotatedParameter");
      Parameter && writtenAnnotation(Parameter, AnnotationReturnsPart))
    if (const auto *Function =
            dyn_cast<FunctionDecl>(Parameter->getDeclContext())) {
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
      if (uncreditedAsCoroutine(Function) && resultCanBePart(Function))
        return;
      if (Written) {
        const QualType Type = Parameter->getType();
        // (A parameter by value whose written type names a template
        // parameter: the declaration is of every instantiation, a closure
        // moved into the result, `fg_GetLambdaExpression(DMibReturnsPart()
        // tf_CType _Type)`, is as declared, and an instantiation of a type
        // that carries nothing gives nothing back: no misuse of either kind
        // in any instantiation. Every other parameter's are decided on each
        // instantiation, round 338.)
        const QualType WrittenType = WrittenParameter->getType();
        const bool bByValueOfTemplate = WrittenType->isDependentType() &&
                                        !WrittenType->isPointerType() &&
                                        !WrittenType->isReferenceType();
        if (bByValueOfTemplate)
          return;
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
  // DMibReturnsPartOrStatic() on a parameter, by the same rules.
  if (const auto *Parameter =
          Result.Nodes.getNodeAs<ParmVarDecl>("annotatedParameter");
      Parameter && writtenAnnotation(Parameter, AnnotationReturnsPartOrStatic))
    if (const auto *Function =
            dyn_cast<FunctionDecl>(Parameter->getDeclContext());
        Function && !(uncreditedAsCoroutine(Function) &&
                      resultCanBePart(Function))) {
      const FunctionDecl *Written = Function->getTemplateInstantiationPattern();
      const unsigned Index = Parameter->getFunctionScopeIndex();
      const ParmVarDecl *WrittenParameter =
          Written && Index < Written->getNumParams()
              ? Written->getParamDecl(Index)
              : Parameter;
      const QualType Type = Parameter->getType();
      const QualType WrittenType = WrittenParameter->getType();
      const bool bReferable = Type->isPointerType() || Type->isReferenceType();
      // (Of a parameter by value of a template's own type nothing is told, in no
      // instantiation, as above.)
      if (Written && WrittenType->isDependentType() &&
          !WrittenType->isPointerType() && !WrittenType->isReferenceType())
        return;
      const FunctionDecl *Named = Written ? Written : Function;
      if (!Written &&
          parameterStatedOnlyLater(Function, AnnotationReturnsPartOrStatic))
        diag(Function->getLocation(),
             "%0 or one of its parameters is declared to return a part of what it "
             "is given, or an object with static storage "
             "(DMibReturnsPartOrStatic), here, but not where %0 is first "
             "declared, so the calls that see only that declaration don't know "
             "it; declare it so there")
            << Function;
      if (!bReferable && !Type->isDependentType() && !canReferBack(Type, Context)) {
        if (Once(WrittenParameter, 74))
          diag(WrittenParameter->getLocation(),
               "%0 is declared to be what %1 returns a part of, or an object with "
               "static storage (DMibReturnsPartOrStatic), but it is %2 by value, "
               "which what is returned can't be part of; take it by pointer or "
               "reference")
              << WrittenParameter << Named << Type;
      } else if (!resultCanBePart(Function) && Once(WrittenParameter, 75))
        diag(WrittenParameter->getLocation(),
             "%0 is declared to be what %1 returns a part of, or an object with "
             "static storage (DMibReturnsPartOrStatic), but %1 returns %2, "
             "%select{which can't refer to anything|an owner by value, a new "
             "object and neither}3")
            << WrittenParameter << Named << Function->getReturnType()
            << ownerResult(Function);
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
      if (writtenAnnotation(Parameter, AnnotationReturnsPartOrStatic) &&
          Once(WrittenParameter, 76))
        diag(WrittenParameter->getLocation(),
             "%0 is declared both to be what %1 returns a part of, or an object "
             "with static storage (DMibReturnsPartOrStatic), and not to be given "
             "back (DMibNotGivenBack), which is a misuse: neither is credited")
            << WrittenParameter << (Written ? Written : Function);
      if (!Written && parameterStatedOnlyLater(Function, AnnotationNotGivenBack))
        diag(Function->getLocation(),
             "%0 has a parameter declared not to be given back "
             "(DMibNotGivenBack) here, but not where %0 is first declared, so "
             "the calls that see only that declaration don't know it; declare "
             "it so there")
            << Function;
    }
  // DMibResultHoldsCopyOfArgument on a parameter: where the result can't hold a
  // copy of it, or none that refers to anything, or crosses a suspension.
  if (const auto *Parameter =
          Result.Nodes.getNodeAs<ParmVarDecl>("annotatedParameter");
      Parameter &&
      writtenAnnotation(Parameter, AnnotationResultHoldsCopyOfArgument))
    if (const auto *Function =
            dyn_cast<FunctionDecl>(Parameter->getDeclContext())) {
      const FunctionDecl *Written = Function->getTemplateInstantiationPattern();
      const unsigned Index = Parameter->getFunctionScopeIndex();
      const ParmVarDecl *WrittenParameter =
          Written && Index < Written->getNumParams()
              ? Written->getParamDecl(Index)
              : Parameter;
      // (Of an instantiation, whose types the written declaration can't tell,
      // it can mean nothing: 1.1.4.)
      const int Why = isLambdaFunction(Function)     ? 0
                      : coroutineMisuseAt(Function) ? 1
                      : !Written && !Function->getReturnType()->isDependentType() &&
                              !Function->getReturnType()->isUndeducedType() &&
                              !canReferBack(
                                  Function->getReturnType().getNonReferenceType(),
                                  Context)
                          ? 2
                          : -1;
      if (Why >= 0 && Once(WrittenParameter, 60))
        diag(WrittenParameter->getLocation(),
             "%0 is declared to be copied into the result "
             "(DMibResultHoldsCopyOfArgument), which on %select{a lambda, whose "
             "body isn't verified as a function's,|a coroutine, whose result "
             "crosses a suspension before the caller sees it,|a function whose "
             "result can't refer to anything}1 is a misuse: it credits nothing")
            << WrittenParameter << Why;
      else if (!Written && parameterStatedOnlyLater(
                               Function, AnnotationResultHoldsCopyOfArgument))
        diag(Function->getLocation(),
             "%0 has a parameter declared to be copied into the result "
             "(DMibResultHoldsCopyOfArgument) here, but not where %0 is first "
             "declared, so the calls that see only that declaration don't know "
             "it; declare it so there")
            << Function;
    }
  // DMibAdvancesWithin on a parameter (§4): only a reference or a pointer to
  // a pointer that isn't const, of a function that isn't a coroutine. Decided
  // on what clang made, reported once at the written parameter.
  if (const auto *Parameter =
          Result.Nodes.getNodeAs<ParmVarDecl>("annotatedParameter");
      Parameter && writtenAnnotation(Parameter, AnnotationAdvancesWithin))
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
        if (Once(WrittenParameter, 22))
          diag(WrittenParameter->getLocation(),
               "%0 is declared DMibAdvancesWithin, but %1 is a coroutine, on "
               "which that is a misuse: what it does to the pointer crosses a "
               "suspension before the caller sees it, so nothing is credited")
              << WrittenParameter << Misused;
      } else if (!advancesWithinType(Parameter->getType())) {
        if (Once(WrittenParameter, 23))
          diag(WrittenParameter->getLocation(),
               "%0 is declared DMibAdvancesWithin, but it is %1, not a "
               "reference or a pointer to a pointer that isn't const, which "
               "the annotation is for: it credits nothing")
              << WrittenParameter << Parameter->getType();
      }
    }
  // DMibKeepsArgumentIn on a parameter: each name is a member of the class of the
  // function or of a base of it, beside a word that says that it is kept.
  if (const auto *Parameter =
          Result.Nodes.getNodeAs<ParmVarDecl>("annotatedParameter");
      Parameter && writtenAnnotation(Parameter, AnnotationKeepsArgumentIn))
    if (const auto *Function =
            dyn_cast<FunctionDecl>(Parameter->getDeclContext());
        Function && !Function->isImplicit()) {
      const auto *Method = dyn_cast<CXXMethodDecl>(Function);
      const unsigned Index = Parameter->getFunctionScopeIndex();
      const FunctionDecl *Written = Function->getTemplateInstantiationPattern();
      const ParmVarDecl *At = Written && Index < Written->getNumParams()
                                  ? Written->getParamDecl(Index)
                                  : Parameter;
      llvm::SmallVector<StringRef, 2> Names;
      keptInNames(Function, Index, Names);
      if (!Method || Method->isStatic() || Method->getParent()->isLambda() ||
          Names.empty() || !keepsValueOf(Function, Index)) {
        if (Once(At, 24))
          diag(At->getLocation(),
               "%0 is declared to be kept in a member (DMibKeepsArgumentIn), "
               "but that is only for a parameter of a constructor or a member "
               "function, stated where it is first declared, that is declared "
               "to be kept: it credits nothing; the name of another parameter "
               "is not read yet")
              << At;
      } else if (!Method->getParent()->isDependentContext())
        for (const StringRef Name : Names)
          if (!memberNamed(Method->getParent(), Name) && Once(At, 25))
            diag(At->getLocation(),
                 "%0 is declared to be kept in '%1' (DMibKeepsArgumentIn), "
                 "which isn't a member of %2: it credits nothing"
                 "%select{|; the name of another parameter is not read yet}3")
                << At << Name << Method->getParent()
                << llvm::any_of(Method->parameters(),
                                [&](const ParmVarDecl *Each) {
                                  return Each->getName() == Name;
                                });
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
      // DMibStaticStorage where it is a misuse, credited nowhere (a
      // reference to an annotated slot is no misuse).
      if (staticStorageStated(Declared) && staticStorageMisuse(Declared) &&
          !staticStorageSlotReference(Declared) &&
          !staticStorageArray(Declared)) {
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
    // A C-style cast, or one written as a call, that casts const away, to a
    // reference or pointer.
    if (!isa<CXXConstCastExpr>(Cast)) {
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
    // A getter declared to give a member of its object,
    // `DMibReturnsPart(m_bStopping) bool const &f_Status() const`, or one
    // that isn't declared to give a part whose body can be seen and returns
    // only a member, also through a local reference to what it gives, `auto
    // const &Alias = f_Items();`.
    // Also what a pointer it gives points to, `*f_Items()`, and a local
    // pointer to it, `auto pItems = f_Items();`, what it holds there.
    const Expr *Source = Cast->getSubExpr()->IgnoreParenImpCasts();
    for (int Depth = 0; Depth < 8; ++Depth) {
      if (const auto *Deref = dyn_cast<UnaryOperator>(Source);
          Deref && Deref->getOpcode() == UO_Deref) {
        Source = Deref->getSubExpr()->IgnoreParenImpCasts();
        continue;
      }
      // Cast to another type first, `const_cast<bool *>(static_cast<bool const
      // *>(f_Get()))`.
      if (const auto *Other = dyn_cast<ExplicitCastExpr>(Source);
          Other && (Other->isGLValue() || Other->getType()->isPointerType())) {
        Source = Other->getSubExpr()->IgnoreParenImpCasts();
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
    const FieldDecl *Field =
        Getter ? returnsPartMember(Getter->getMethodDecl()) : nullptr;
    // What is declared to give a part, but not which, of its object or of what
    // it is given, can give each flag in it; also in a member named,
    // `DMibReturnsPart(m_State)`.
    const ValueDecl *Flag = Field;
    if (const auto *Call = dyn_cast<CallExpr>(Source);
        Call && (Field ? !annotatedPhases(Field, AnnotationActorPhaseFlag)
                       : declaredToGivePart(Call))) {
      Flag = flagInPartGiven(Call, Field, Context);
      if (!Flag)
        return;
    }
    // Of the body that runs (calledDefinition).
    const FunctionDecl *Definition =
        Getter && !Flag ? calledDefinition(Getter) : nullptr;
    const Stmt *Body = Definition ? Definition->getBody() : nullptr;
    // Each of its returns, also through a local reference to the member,
    // `bool const &Alias = m_bStopping; return Alias;`, gives the same one.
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
    if (!Flag)
      Flag = Other ? nullptr : Field;
    if (!Flag || !annotatedPhases(Flag, AnnotationActorPhaseFlag))
      return;
    // What is done through the cast is done with the member of the object
    // the getter is called on.
    bool bKept = false;
    const Expr *Through = usedThrough(Cast, bKept, Context);
    if (!Through)
      return;
    // A pointer kept or given that can change it, like its address cast so.
    if (bKept)
      diag(Cast->getBeginLoc(),
           "%0 is the flag of a phase, which is only ever set to true, so "
           "that what runs in the phase can rely on it staying set")
          << Flag;
    else
      checkFlagUse(Through, Flag, Context);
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
        (entriesOfDeclaration(Field) || staticStorageOfDeclaration(Field) ||
         staticStorageArray(Field));
    // Of a member a pointer is declared to be cleared with the entries of
    // (DMibActorEntryCleared): through a pointer to it that isn't to const,
    // entries can be removed where nothing sees it; a removal whose clearing
    // nothing verifies, reported where it is formed.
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
    // Also to const: a pointer to an annotated member formed (B), which the
    // flow engine's rows report.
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
         "with DMibActorEntries|a member whose entries %2 is declared to be "
         "cleared with (DMibActorEntryCleared)}1, is taken here, through which "
         "it can be changed anywhere; use the member directly, or take a "
         "pointer to const")
        << Field << (Flag ? 0 : Entries ? 1 : 2)
        << (Cleared ? entryClearedPointers(Field).front() : Field);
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
    if (!Field || !annotatedPhases(Field, AnnotationActorPhaseFlag) ||
        Unevaluated(Ref))
      return;
    checkFlagUse(Ref, Field, Context);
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
                                /*Pointee=*/Destroy->isArrow());
    }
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
    for (const FunctionDecl *Redeclaration : Method->redecls())
      if (std::optional<unsigned> Own =
              annotatedPhases(Redeclaration, AnnotationActorPhase))
        Phases = Phases.value_or(0) | *Own;
    if (!Phases)
      return;
    for (const CXXMethodDecl *Overridden :
         snapshotOf(Method->overridden_methods())) {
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
      !annotatedPhases(Decl, AnnotationActorPhaseFlag))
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
  if (annotatedPhases(Decl, AnnotationActorPhaseFlag))
    checkFlagUse(Member, Decl, Context);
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
  case EVerifyFinding::NotPart: {
    const auto *Function = cast<FunctionDecl>(Declared);
    // (Of DMibReturnsReachable(), alone or beside DMibReturnsPart() or
    // DMibReturnsPartOrStatic().)
    if (returnsReachable(Function)) {
      diag(Loc,
           "%0 is declared to return %select{what is reachable from|a "
           "part of, or what is reachable from,|a part of, or what is reachable "
           "from,}1 what it is given (%select{|DMibReturnsPart, "
           "|DMibReturnsPartOrStatic, }1DMibReturnsReachable), but what "
           "it returns here may not be; "
           "return only null, %select{|a part by containment of a source "
           "declared DMibReturnsPart(), |a part by containment of a source "
           "declared DMibReturnsPartOrStatic(), }1what has static storage, or "
           "what is reached through members and pointers from a source "
           "declared DMibReturnsReachable() (a parameter, or the object "
           "it is called on)")
          << diagnosticDecl(Function)
          << (returnsPart(Function) ? 1 : returnsPartOrStatic(Function) ? 2 : 0);
      return;
    }
    if (returnsPartOrStatic(Function)) {
      diag(Loc, "%0 is declared to return a part of what it is given, or an "
                "object with static storage (DMibReturnsPartOrStatic), but what "
                "it returns here may be neither; return only null, what it names "
                "(the parameter declared so, or the object it is called on), a "
                "part of that by containment, or what has static storage: not a "
                "thread's, an entry of a container that has it, or what a "
                "pointer that has it points to")
          << diagnosticDecl(Function);
      return;
    }
    diag(Loc, "%0 is declared to return a part of what it is given "
              "(DMibReturnsPart), but what it returns here may not be; return "
              "only null, what it names (the parameter declared so, or the "
              "object it is called on) or a part of that by containment")
        << diagnosticDecl(Function);
    return;
  }
  case EVerifyFinding::Unproven:
  case EVerifyFinding::Unfollowed:
    break;
  }
  const bool Unproven = Finding.Kind == EVerifyFinding::Unproven;
  const auto *Function = dyn_cast<FunctionDecl>(Declared);
  const QualType Type = Function ? Function->getReturnType()
                                 : cast<ValueDecl>(Declared)->getType();
  // A reference to an annotated slot (staticStorageSlotReference): bound only
  // to such a slot, given only what is static.
  if (staticStorageSlotReference(Declared)) {
    if (Unproven)
      diag(Loc, "%0 is declared to refer to a pointer that points to what "
                "has static storage duration (DMibStaticStorage), but what is "
                "given to it here may not be one; bind it only to a pointer "
                "declared so, and store in it only what a variable of static "
                "storage duration is, or null")
          << Declared;
    else
      diag(Loc, "%0 is declared to refer to a pointer that points to what "
                "has static storage duration (DMibStaticStorage), but is "
                "changed or given here where what it is set to can't be told")
          << Declared;
    return;
  }
  if (staticStorageOfDeclaration(Declared) || staticStorageArray(Declared)) {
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
          << Declared
          << (Type->isReferenceType() && !staticStorageArray(Declared));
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
  if (Unit) {
    if (hasUncompilableErrors(*Unit)) {
      if (!DebugExclusions.empty())
        llvm::outs() << "exclusion-engine not run: the translation unit has "
                        "errors\n";
    } else {
      runNewEngine(*Unit);
      checkBodyWords(*Unit);
      checkContentWords(*Unit);
      for (const Decl *Body : tooLargeForHolders(*Unit)) {
        auto Report = diag(
            Body->getLocation(),
            "%0 is too large to verify: what the results that it is given hold "
            "(DMibResultHoldsCopyOfArgument) is followed only to a limit, and "
            "what leaves beyond that isn't reported; divide it");
        if (const auto *Named = dyn_cast<NamedDecl>(Body))
          Report << Named;
        else
          Report << "this block";
      }
    }
  }
  // The lowering of each root of the main file (DebugPhaseRows: dump).
  if (Unit && DebugPhaseRowsOption == "dump") {
    const SourceManager &SM = Unit->getSourceManager();
    flow::CLoweringStats Stats;
    for (const flow::CRoot &Root : flow::rootsOf(*Unit)) {
      const Decl *Owner = Root.Function
                              ? static_cast<const Decl *>(Root.Function)
                          : Root.Block
                              ? static_cast<const Decl *>(Root.Block->getBlockDecl())
                              : static_cast<const Decl *>(Root.Variable);
      if (Root.Default || !Owner ||
          !SM.isInMainFile(SM.getExpansionLoc(Owner->getLocation())))
        continue;
      if (const std::unique_ptr<flow::CFunctionIR> IR =
              flow::lowerRoot(Root, *Unit, Stats))
        flow::dumpIR(*IR, llvm::outs(), SM);
    }
  }
  if (bOwnActorConstructors)
    for (const Expr *Given : OwnActorUnknownConstructs)
      diag(Given->getExprLoc(),
           "what is given here to a construction may be given to a parameter "
           "declared to be the actor its function works for (%0), but the "
           "class it constructs can't be told; construct it as its class")
          << OwnActorMacro;
  OwnActorUnknownConstructs.clear();
  GivenComparers.clear();
  ContentClasses.clear();
  IntoContent.clear();
  bOwnActorConstructors = false;
  Unit = nullptr;
}

static bool rootRemovesFrom(const Decl *Owner, const FieldDecl *Member,
                            ASTContext &Context);
static std::string diagnosticName(const NamedDecl *Named, ASTContext &Context);

/// The definitions of the call operators of \p Class and its bases, those that
/// their templates are instantiated as.
static void callOperatorsOf(const CXXRecordDecl *Class,
                            llvm::SmallVectorImpl<const FunctionDecl *> &Out) {
  auto Add = [&](const FunctionDecl *Each) {
    const FunctionDecl *Defined = nullptr;
    if (Each->getOverloadedOperator() == OO_Call && Each->hasBody(Defined) &&
        !Defined->isTemplated())
      Out.push_back(Defined);
  };
  llvm::SmallVector<const CXXRecordDecl *, 2> Work{Class};
  llvm::SmallPtrSet<const CXXRecordDecl *, 4> Seen;
  while (!Work.empty()) {
    const CXXRecordDecl *Of = Work.pop_back_val();
    if (!Of || !Of->hasDefinition() ||
        !Seen.insert(Of->getCanonicalDecl()).second)
      continue;
    Of = Of->getDefinition();
    for (const CXXBaseSpecifier &Base : Of->bases())
      Work.push_back(Base.getType()->getAsCXXRecordDecl());
    for (const Decl *Each : Of->decls())
      if (const auto *Template = dyn_cast<FunctionTemplateDecl>(Each)) {
        for (const FunctionDecl *Made : Template->specializations())
          Add(Made);
      } else if (const auto *Function = dyn_cast<FunctionDecl>(Each))
        Add(Function);
  }
}

/// \p Named as it is written, in quotes: of what a template is instantiated for
/// the name in the template, so that one place has one report.
static std::string writtenName(const NamedDecl *Named, ASTContext &Context) {
  if (const auto *Function = dyn_cast<FunctionDecl>(Named)) {
    if (const FunctionDecl *Pattern = Function->getTemplateInstantiationPattern())
      Named = Pattern;
  } else if (const auto *Variable = dyn_cast<VarDecl>(Named))
    if (const VarDecl *Pattern = Variable->getTemplateInstantiationPattern())
      Named = Pattern;
  // (The type it converts to as written, not by the parameters' numbers.)
  if (const auto *Conversion = dyn_cast<CXXConversionDecl>(Named))
    return "'operator " +
           Conversion->getConversionType().getAsString(
               Context.getPrintingPolicy()) +
           "'";
  return diagnosticName(Named, Context);
}

/// What \p Leaving says happens where it is reported.
static std::string leavingText(const flow::CLeaving &Leaving,
                               ASTContext &Context) {
  const std::string To =
      Leaving.To ? writtenName(Leaving.To, Context) : std::string();
  switch (Leaving.Way) {
  case flow::EBodyWay::Result:
    return "returned here";
  case flow::EBodyWay::ResultObject:
    return "held here by what is returned";
  case flow::EBodyWay::Parameter:
    if (const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(Leaving.To)) {
      const auto *Function =
          dyn_cast<FunctionDecl>(Parameter->getDeclContext());
      const unsigned iParameter = Parameter->getFunctionScopeIndex();
      // (A copy that the compiler makes: nobody can declare anything of it.)
      if (Function && !Function->isUserProvided() &&
          isa<CXXMethodDecl>(Function))
        return "kept here by a copy of what holds it";
      if (Function)
        return "given here to parameter " + std::to_string(iParameter + 1) +
               " of " + writtenName(Function, Context) +
               (keepsArgument(Function, iParameter)
                    ? ", which keeps it"
                    : ", which doesn't declare so");
    }
    if (const auto *Function = dyn_cast_or_null<FunctionDecl>(Leaving.To))
      return "given here as the object of " + writtenName(Function, Context) +
             ", which doesn't declare what it does with it";
    return "given here to what isn't told";
  case flow::EBodyWay::ThisObject:
    return To.empty() ? "kept here in the object the function is called on"
                      : "kept here in " + To;
  case flow::EBodyWay::OtherObject:
    return To.empty() ? "kept here in another object"
                      : "kept here in what " + To + " leads to";
  case flow::EBodyWay::Static:
    if (const auto *Variable = dyn_cast_or_null<VarDecl>(Leaving.To);
        Variable && Variable->getTLSKind() != VarDecl::TLS_None)
      return "kept here in " + To + ", which lasts as long as its thread";
    return To.empty() ? "kept here in what never ends"
                      : "kept here in " + To + ", which never ends";
  case flow::EBodyWay::Thrown:
    return "thrown here";
  case flow::EBodyWay::Frame:
    return "kept here in " + To + ", which can be read after it ended";
  case flow::EBodyWay::Untold:
    return "put here where it isn't followed";
  }
  llvm_unreachable("a way");
}

void ActorPhaseCheck::checkBodyWords(ASTContext &Context) {
  const SourceManager &SM = Context.getSourceManager();
  enum class EWord : unsigned { OnlyCompared, LinkedBeside, Comparer };
  struct CAsked {
    llvm::SmallVector<flow::CBodyQuestion, 2> Questions;
    llvm::SmallVector<EWord, 2> Words;
  };
  llvm::MapVector<const FunctionDecl *, CAsked> Bodies;
  auto Ask = [&](const FunctionDecl *Function, unsigned iParameter,
                 EWord Word) {
    const ParmVarDecl *Parameter = Function->getParamDecl(iParameter);
    const QualType Type = Parameter->getType();
    // (By address; with the option a parameter to const is asked already.)
    if ((!Type->isReferenceType() && !Type->isPointerType()) ||
        (KeptConstParameters &&
         flow::carries(Parameter, flow::EAnnotation::KeepsArgument)))
      return;
    CAsked &Of = Bodies[Function];
    if (llvm::any_of(Of.Questions, [&](const flow::CBodyQuestion &Each) {
          return Each.Subject.Of == Parameter;
        }))
      return;
    Of.Questions.push_back(
        Word == EWord::LinkedBeside
            ? flow::linkedBesideQuestion(Function, iParameter)
        : Word == EWord::Comparer
            ? flow::comparerQuestion(Function, iParameter)
            : flow::onlyComparedQuestion(Function, iParameter));
    Of.Words.push_back(Word);
  };
  auto Verified = [&](const FunctionDecl *Function) {
    return !Function->isInvalidDecl() && !Function->isTemplated() &&
           !SM.isInSystemHeader(Function->getLocation()) &&
           !unverifiedFunction(Function);
  };
  for (const FunctionDecl *Each : definitionsOf(Context)) {
    if (!Verified(Each))
      continue;
    for (unsigned i = 0; i < Each->getNumParams(); ++i)
      if (flow::parameterWord(Each, i, AnnotationOnlyCompared))
        Ask(Each, i, EWord::OnlyCompared);
      else if (flow::parameterWord(Each, i, AnnotationLinkedBeside))
        Ask(Each, i, EWord::LinkedBeside);
  }
  // The comparers: what is given to a parameter declared to be what the function
  // compares by (DMibGivenEntryComparer). Never told by the shape of a class: an
  // element can be called too (R353 (b)).
  for (const ParmVarDecl *Each : GivenComparers) {
    QualType Type = Each->getType().getNonReferenceType();
    if (Type->isPointerType())
      Type = Type->getPointeeType();
    llvm::SmallVector<const FunctionDecl *, 2> Operators;
    callOperatorsOf(Type->getAsCXXRecordDecl(), Operators);
    for (const FunctionDecl *Operator : Operators)
      if (Verified(Operator))
        for (unsigned i = 0; i < Operator->getNumParams(); ++i)
          Ask(Operator, i, EWord::Comparer);
  }
  if (Bodies.empty())
    return;
  // An engine of its own: what is asked here changes nothing of what the rules'
  // run says.
  flow::CFlowEngine Engine(Context, flow::keptArgumentRows(), {});
  Engine.CastAwayConst = &CastAwayConst;
  // (One place, one report, whatever a template is instantiated for.)
  std::set<std::pair<unsigned, std::string>> Said;
  for (auto &[Function, Asked] : Bodies) {
    llvm::SmallVector<flow::CLeaving, 4> Out;
    flow::CBodyQuestions Questions{Asked.Questions, Out};
    flow::CRefusedRoot Refused;
    const bool bAnalysed = Engine.leavesBody(Function, Questions, Refused);
    auto Says = [&](const ValueDecl *Of, SourceLocation Loc) {
      return Loc.isValid() &&
             Said.insert({SM.getExpansionLoc(Loc).getRawEncoding(),
                          Of->getNameAsString()})
                 .second;
    };
    for (size_t i = 0; i < Asked.Questions.size(); ++i) {
      const ValueDecl *Of = Asked.Questions[i].Subject.Of;
      const unsigned Word = static_cast<unsigned>(Asked.Words[i]);
      for (const flow::CLeaving &Each : Out) {
        if (Each.Of != Of)
          continue;
        SourceLocation Loc =
            Each.At ? findingLocation(Each.At, Context) : SourceLocation();
        if (Loc.isInvalid())
          Loc = reportLocation(Each.Anchor, SM);
        if (Says(Of, Loc))
          diag(Loc,
               "%0 of %1 is %select{declared to be only compared "
               "(DMibOnlyCompared)|declared to be an entry that another one is "
               "linked beside (DMibLinkedBeside)|given to a comparer of a "
               "container, which only compares it}2, but its address is %3; "
               "%select{compare it, or give it only to a parameter that is "
               "declared so or to const|keep it only in a link of the entry that "
               "is linked, or give it to a parameter declared so|only compare "
               "it}2")
              << Of << Function << Word << leavingText(Each, Context);
      }
      if (!bAnalysed && Says(Of, Of->getLocation()))
        diag(Of->getLocation(),
             "%0 of %1 is %select{declared to be only compared "
             "(DMibOnlyCompared)|declared to be an entry that another one is "
             "linked beside (DMibLinkedBeside)|given to a comparer of a "
             "container, which only compares it}2, but the body isn't analysed: "
             "%3; nothing holds it to that")
            << Of << Function << Word << Refused.Reason;
    }
  }
}

void ActorPhaseCheck::checkContentWords(ASTContext &Context) {
  // Also the instantiations that a compile makes of a precompiled header's
  // templates, of which its traversal reaches only the members, but not those
  // that another file makes, which checks them.
  // And the classes that the header has, of which only the member functions
  // that this compile defines are judged: the rest was with the header.
  llvm::SetVector<const CXXRecordDecl *> HeaderClasses;
  llvm::DenseSet<const FunctionDecl *> DefinedHere;
  if (const auto Made = madeHere(Context)) {
    for (const Decl *Each : *Made)
      if (const auto *Class = dyn_cast<CXXRecordDecl>(Each);
          Class && Class->isThisDeclarationADefinition() &&
          !Class->isDependentContext() && hasContentWords(Class) &&
          !isExternInstantiation(Class))
        ContentClasses.insert(Class);
    for (const FunctionDecl *Each : definitionsOf(Context)) {
      const auto *Method = dyn_cast<CXXMethodDecl>(Each);
      const CXXRecordDecl *Class =
          Method ? Method->getParent()->getDefinition() : nullptr;
      if (Class && Class->isFromASTFile() && hasContentWords(Class) &&
          !Class->isDependentContext() && !ContentClasses.contains(Class) &&
          !isExternInstantiation(Method)) {
        HeaderClasses.insert(Class);
        DefinedHere.insert(Method);
      }
    }
  }
  if (ContentClasses.empty() && HeaderClasses.empty() && IntoContent.empty())
    return;
  const SourceManager &SM = Context.getSourceManager();
  // An engine of its own: checkBodyWords.
  flow::CFlowEngine Engine(Context, flow::keptArgumentRows(), {});
  Engine.CastAwayConst = &CastAwayConst;
  // (One place, one report, whatever a template is instantiated for.)
  std::set<std::pair<unsigned, unsigned>> Said;
  auto Says = [&](SourceLocation Loc, unsigned Text) {
    return Loc.isValid() &&
           Said.insert({SM.getExpansionLoc(Loc).getRawEncoding(), Text}).second;
  };
  auto Verified = [&](const FunctionDecl *Function) {
    return !Function->isInvalidDecl() && !Function->isTemplated() &&
           !SM.isInSystemHeader(Function->getLocation()) &&
           !unverifiedFunction(Function);
  };
  auto Placed = [&](const flow::CLeaving &Each) {
    const SourceLocation Loc =
        Each.At ? findingLocation(Each.At, Context) : SourceLocation();
    return Loc.isInvalid() ? reportLocation(Each.Anchor, SM) : Loc;
  };
  auto NotAnalysed = [&](const FunctionDecl *Function, StringRef Words,
                         StringRef Reason) {
    if (Says(Function->getLocation(), 0))
      diag(Function->getLocation(),
           "the body of %0 isn't analysed: %1; nothing holds it to %2")
          << Function << Reason << Words;
  };
  for (const CXXRecordDecl *Class :
       llvm::concat<const CXXRecordDecl *const>(ContentClasses,
                                                HeaderClasses)) {
    const bool bOfHeader = HeaderClasses.contains(Class);
    // The definitions of its member functions, as they are instantiated.
    llvm::SmallVector<const CXXMethodDecl *, 8> Methods;
    auto Add = [&](const FunctionDecl *Each) {
      const FunctionDecl *Defined = nullptr;
      const auto *Method = dyn_cast<CXXMethodDecl>(Each);
      if (Method && !Method->isStatic() && Method->isUserProvided() &&
          Method->hasBody(Defined) && Verified(Defined) &&
          (!bOfHeader || DefinedHere.contains(Defined)))
        Methods.push_back(cast<CXXMethodDecl>(Defined));
    };
    llvm::SmallVector<const FieldDecl *, 1> Flags;
    for (const Decl *Each : Class->decls())
      if (const auto *Template = dyn_cast<FunctionTemplateDecl>(Each)) {
        for (const FunctionDecl *Made : Template->specializations())
          Add(Made);
      } else if (const auto *Function = dyn_cast<FunctionDecl>(Each))
        Add(Function);
      else if (const auto *Field = dyn_cast<FieldDecl>(Each);
               Field && tellsContentHeld(Field))
        Flags.push_back(Field);
    const bool bWithin = keepsContentWithin(Class);
    const bool bRuns = endRunsContent(Class);
    // The members that the destructor has to run.
    llvm::SmallVector<const FieldDecl *, 2> ToRun, Skipped;
    const CXXDestructorDecl *Destructor = Class->getDestructor();
    if (bRuns && Destructor && Destructor->isUserProvided())
      for (const FieldDecl *Field : Class->fields())
        if (flow::runAtEnd(Field, Context).value_or(false))
          ToRun.push_back(Field);
    for (const CXXMethodDecl *Method : Methods) {
      const bool bEnds = isa<CXXDestructorDecl>(Method);
      if (!bWithin && (bEnds ? ToRun.empty() : Flags.empty()))
        continue;
      // (The body is lowered once for all that is asked of it.)
      llvm::SmallVector<flow::CLeaving, 4> Out;
      llvm::SmallVector<flow::CTelling, 1> Tellings;
      flow::CRefusedRoot Refused;
      const bool bAnalysed = Engine.lowered(
          Method,
          [&](const flow::CFunctionIR &IR) {
            if (bWithin)
              flow::contentLeaves(IR, flow::contentWithinQuestion(Method),
                                  Context, /*Types=*/nullptr, Out);
            // What tells that something is held is set by what puts it there.
            if (!bEnds)
              for (const FieldDecl *Flag : Flags)
                Tellings.push_back(flow::tellingOf(IR, Flag, Context,
                                                   /*Types=*/nullptr));
            else
              for (const FieldDecl *Field : ToRun)
                if (flow::endsWithoutRunning(IR, Field, Context))
                  Skipped.push_back(Field);
          },
          Refused);
      if (!bAnalysed) {
        NotAnalysed(Method,
                    bWithin ? "DMibKeepsContentWithin" : "DMibEndRunsContent",
                    Refused.Reason);
        continue;
      }
      for (const flow::CLeaving &Each : Out)
        if (const SourceLocation Loc = Placed(Each); Says(Loc, 1))
          diag(Loc,
               "%0 is declared to keep what its objects hold within them "
               "(DMibKeepsContentWithin), but in %1 that, or an address of the "
               "object, is %2; keep it in the object, or only run it there")
              << Class << Method << leavingText(Each, Context);
      for (const auto &[Flag, Telling] : llvm::zip(Flags, Tellings))
        if ((Telling.bPutUntold || Telling.bToldEmpty) &&
            Says(Method->getLocation(), 2))
          diag(Method->getLocation(),
               "%0 is declared to tell whether its object holds what its end "
               "has to run (DMibTellsContentHeld), but %1 can "
               "%select{set it without putting anything into the object; set "
               "it only where something is put there|put something into the "
               "object without setting it; set it there, or take it from the "
               "object that it is moved out of}2")
              << Flag << Method << Telling.bPutUntold;
    }
    if (!bRuns || SM.isInSystemHeader(Class->getLocation()))
      continue;
    // Its end runs what it holds: the destructor's own body, or the ends of
    // members and bases that are declared so.
    const bool bWritten = Destructor && Destructor->isUserProvided();
    const FunctionDecl *Defined = nullptr;
    if (bWritten && (!Destructor->hasBody(Defined) || !Verified(Defined)))
      continue;
    // (Judged with the header, but where it hadn't the destructor's body.)
    if (bOfHeader && !(bWritten && DefinedHere.contains(Defined)))
      continue;
    bool bAny = false;
    for (const CXXBaseSpecifier &Base : Class->bases()) {
      const CXXRecordDecl *Of = Base.getType()->getAsCXXRecordDecl();
      if (endRunsContent(Of))
        bAny = true;
      else if (canReferBack(Base.getType(), Context) &&
               Says(Base.getBeginLoc(), 3))
        diag(Base.getBeginLoc(),
             "%0 is declared to run at its end what it still holds "
             "(DMibEndRunsContent), but its base %1 isn't declared so; declare it "
             "there too, if its end does")
            << Class << Base.getType();
    }
    for (const FieldDecl *Field : Class->fields()) {
      const std::optional<bool> Runs = flow::runAtEnd(Field, Context);
      const CXXRecordDecl *Of = Context.getBaseElementType(Field->getType())
                                    ->getAsCXXRecordDecl();
      bAny = bAny || (Of && endRunsContent(Of)) || Runs.value_or(true);
      if (!Runs) {
        if (Says(Field->getLocation(), 3))
          diag(Field->getLocation(),
               "%0 is declared to run at its end what it still holds "
               "(DMibEndRunsContent), but whether that is so of what %1 holds "
               "can't be told; hold it in a member that can be called, or in one "
               "whose class is declared so")
              << Class << Field;
        continue;
      }
      if (!*Runs)
        continue;
      if (!Defined) {
        if (Says(Field->getLocation(), 3))
          diag(Field->getLocation(),
               "%0 is declared to run at its end what it still holds "
               "(DMibEndRunsContent), but no destructor of it is written that "
               "runs %1, and the class of %1 isn't declared so")
              << Class << Field;
        continue;
      }
      if (llvm::is_contained(Skipped, Field) &&
          Says(Defined->getLocation(), 3))
        diag(Defined->getLocation(),
             "%0 is declared to run at its end what it still holds "
             "(DMibEndRunsContent), but %1 can return without having run %2; run "
             "it on every way, but where %2 is null, or where a member declared "
             "DMibTellsContentHeld says that nothing is held any more")
            << Class << Defined << Field;
    }
    if (!bAny && Says(Class->getLocation(), 3))
      diag(Class->getLocation(),
           "%0 is declared to run at its end what it still holds "
           "(DMibEndRunsContent), but it has no member that can be called")
          << Class;
  }
  for (const ParmVarDecl *Parameter : IntoContent) {
    const FunctionDecl *Defined = nullptr;
    const auto *Function = cast<FunctionDecl>(Parameter->getDeclContext());
    if (!Function->hasBody(Defined) || !Verified(Defined))
      continue;
    const flow::CBodyQuestion Question = flow::contentIntoResultQuestion(
        Defined, Parameter->getFunctionScopeIndex());
    llvm::SmallVector<flow::CLeaving, 4> Out;
    flow::CBodyQuestions Questions{Question, Out};
    flow::CRefusedRoot Refused;
    if (!Engine.leavesBody(Defined, Questions, Refused))
      NotAnalysed(Defined, "DMibResultHoldsCopyOfArgument", Refused.Reason);
    for (const flow::CLeaving &Each : Out)
      if (const SourceLocation Loc = Placed(Each); Says(Loc, 4))
        diag(Loc,
             "%0 of %1 is declared to be copied into the result "
             "(DMibResultHoldsCopyOfArgument), which keeps it within itself, but "
             "it is %2; put it only into the result")
            << Parameter << Defined << leavingText(Each, Context);
  }
}

/// The closure that \p Root, a function template's instantiation, is made for:
/// a template argument of it, or what one refers or points to. Null of any
/// other.
static const CXXRecordDecl *closureInstantiatedWith(const Decl *Root) {
  const auto *Function = dyn_cast_or_null<FunctionDecl>(Root);
  const TemplateArgumentList *Arguments =
      Function ? Function->getTemplateSpecializationArgs() : nullptr;
  if (!Arguments)
    return nullptr;
  for (const TemplateArgument &Each : Arguments->asArray()) {
    if (Each.getKind() != TemplateArgument::Type)
      continue;
    QualType Type = Each.getAsType().getNonReferenceType();
    if (Type->isPointerType())
      Type = Type->getPointeeType();
    if (const auto *Class = Type->getAsCXXRecordDecl();
        Class && Class->isLambda())
      return Class;
  }
  return nullptr;
}

void ActorPhaseCheck::runNewEngine(ASTContext &Context) {
  // The collection rule is judged locally on the value rules' pass
  // (CVerification::localUses), with DMibActorEntryCleared's removals.
  flow::CLocalEntriesConfig LocalEntries;
  LocalEntries.Lists = &PhaseLists;
  const llvm::ArrayRef<flow::CRow> Rules[] = {
      flow::staticStorageRows(),  flow::actorEntriesOfRows(),
      flow::returnsPartRows(),    flow::notGivenBackRows(),
      flow::advancesWithinRows(), flow::freshStorageRows(),
      flow::fixedMemberRows(),    flow::localEntriesRows(),
      flow::keptArgumentRows()};
  // (The axiom's row only with its option.)
  const size_t nRules = KeptConstParameters ? std::size(Rules)
                                            : std::size(Rules) - 1;
  CEngineRun Run = runFlowEngine(
      Context,
      llvm::ArrayRef<llvm::ArrayRef<flow::CRow>>(Rules, nRules),
      DebugExclusions,
      [](const flow::CRowFinding &Finding) {
        switch (Finding.Annotation) {
        case flow::EAnnotation::ActorEntriesOf:
          return verifiedEntriesOf(Finding.Declared) != nullptr;
        case flow::EAnnotation::ActorEntryCleared:
          return creditedEntryCleared(Finding.Declared) != nullptr;
        case flow::EAnnotation::ReturnsPart:
        case flow::EAnnotation::NotGivenBack:
        case flow::EAnnotation::AdvancesWithin:
        case flow::EAnnotation::FreshStorage:
        case flow::EAnnotation::SetInConstructor:
        case flow::EAnnotation::ConstMember:
          return flow::carries(Finding.Declared, Finding.Annotation);
        // A parameter the axiom is checked on, a local lent to a call that
        // gives it back, a temporary, or a member held by one that ends after
        // it.
        case flow::EAnnotation::KeepsArgument:
          return Finding.bTemporary ||
                 flow::carries(Finding.Declared, Finding.Annotation) ||
                 flow::constObjectSubject(
                     dyn_cast_or_null<FunctionDecl>(Finding.Declared)) ||
                 (Finding.Holder && isa<FieldDecl>(Finding.Declared)) ||
                 flow::shortLivedLocal(Finding.Declared);
        // The local rule: its findings carry their own text.
        case flow::EAnnotation::LocalEntries:
          return true;
        default:
          return staticStorageOfDeclaration(Finding.Declared) ||
                 staticStorageSlotReference(Finding.Declared) ||
                 staticStorageArray(Finding.Declared);
        }
      },
      // The phase rule's own test, asked by the entries rule (CONTRACTS.md
      // §2.3 (a)): once per root and member (the rows credit a removal by
      // the root's own fresh key per removal themselves,
      // CVerification::entriesFreshKey).
      [&Context,
       Cache = std::make_shared<
           llvm::DenseMap<std::pair<const Decl *, const FieldDecl *>, bool>>()](
          const Decl *Owner, const FieldDecl *Member) {
        const auto [It, bNew] = Cache->try_emplace({Owner, Member}, false);
        if (bNew)
          It->second = rootRemovesFrom(Owner, Member, Context);
        return It->second;
      },
      // The cast-away-const options, no keeps lists, the local rule's
      // configuration.
      &CastAwayConst, nullptr, &LocalEntries);
  // One defect, one report: a
  // hand-out that a removal of the same member is reached through, its view
  // put in the local whose pointer the removal loads, or its conversion the
  // value the removal is given, is a note of the removal's report.
  llvm::DenseMap<size_t, llvm::SmallVector<size_t, 1>> NotesOf;
  llvm::DenseSet<size_t> Noted;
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
    // (In a helper that a closure is given to, whose instantiation it is.)
    if (const CXXRecordDecl *Given =
            closureInstantiatedWith(Run.Findings[i].Root))
      diag(Given->getLocation(), "in the instantiation of %0 for this closure",
           DiagnosticIDs::Note)
          << diagnosticName(cast<NamedDecl>(Run.Findings[i].Root), Context);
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
  // The phase flags' rule for a holder of a phase flag moved out, made again
  // where it is, or ended by `delete`, wherever the phase rows reach it: the
  // texts of the flag rule's own reports of a holder
  // (checkFlagHolderAssignment).
  case EStaticKind::PhaseFlag:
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
    // The local rule: its text, complete.
    if (Each.Annotation == flow::EAnnotation::LocalEntries) {
      diag(Each.At, "%0") << Each.Text;
      return;
    }
    // The phase rows: the texts of a change.
    if (Each.Annotation == flow::EAnnotation::ActorEntries) {
      const auto *Field = dyn_cast_or_null<FieldDecl>(Each.Declared);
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
      // A hand-out judged as a change where it is made (R2's list): what
      // happened, then the rule (the ninth review's messages 3 to 5, 8;
      // MESSAGES.md's hand-out rows). Owner is no phase: it is named by its
      // own clause.
      if (Each.HandOut != flow::EHandOut::None) {
        std::string Format = "%0 ";
        switch (Each.HandOut) {
        case flow::EHandOut::None:
        case flow::EHandOut::Kept:
          Format += "is kept here in memory that outlives %2, through which "
                    "it can lose entries later";
          break;
        case flow::EHandOut::KeptInMember:
          Format += "is kept here in the member %1, through which it can "
                    "lose entries after %2 returns";
          break;
        case flow::EHandOut::KeptByObject:
          Format += Each.HandOutTo
                        ? "is kept here by the %1 constructed from it, which "
                          "can remove from it after %2 returns"
                        : "is kept here by the object constructed from it, "
                          "which can remove from it after %2 returns";
          break;
        case flow::EHandOut::PutInCaptured:
          Format += Each.HandOutTo
                        ? "is put here in %1, which a lambda captures by "
                          "reference and can use after this"
                        : "is put here in a local that a lambda captures by "
                          "reference and can use after this";
          break;
        case flow::EHandOut::Captured:
          Format += "is captured here by %1, which can run after %2 returns";
          break;
        case flow::EHandOut::Given:
          Format += Each.HandOutTo
                        ? "is given here by non-const reference or pointer "
                          "to %1, which may remove from it"
                        : "is given here by non-const reference or pointer to "
                          "a function that may remove from it";
          break;
        case flow::EHandOut::Returned:
          Format += "is returned here by non-const reference or pointer, so "
                    "the callers of %2 can remove from it anywhere";
          break;
        // A local whose address leaves.
        case flow::EHandOut::PutInEscaped:
          if (Each.HandOutVia) {
            std::string Via = diagnosticName(Each.HandOutVia, Context);
            std::string Escaped;
            for (const char C : Via)
              Escaped += C == '%' ? std::string("%%") : std::string(1, C);
            Format += "is put here in %1, whose address is given to " +
                      Escaped +
                      ", which can keep it, through which it can lose "
                      "entries later";
          } else if (Each.bLocalEscapes)
            Format += "is put here in %1, whose address is kept where the "
                      "check doesn't follow it, through which it can lose "
                      "entries later";
          else
            Format += "is put here in a member of the local %1, which the "
                      "check doesn't follow, through which it can lose "
                      "entries later";
          break;
        case flow::EHandOut::Converted:
          Format += Each.HandOutType.isNull()
                        ? "has its address converted here, through which it "
                          "can be changed anywhere"
                        : "has its address converted here to %1, through "
                          "which it can be changed anywhere";
          break;
        }
        std::string What;
        if (Each.HandOut == flow::EHandOut::Captured) {
          const SourceManager &SM = Context.getSourceManager();
          What = Each.bHandOutBlock ? "a block"
                 : Each.HandOutClosure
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
                    "here in %2 by this; use a pointer or reference to const";
        else if (!EntryPhases)
          Format += "; it is declared to lose entries only by the calls that "
                    "added them, but is changed here in %2 by this; use a "
                    "pointer or reference to const";
        else
          Format += "; it is declared to lose entries only in %3, but is "
                    "changed here in %2 by this; do this only in a function "
                    "of %select{that phase|those phases}4 (DMibActorPhase), "
                    "or use a pointer or reference to const";
        diag(Each.At, Format)
            << Field << What << WhereName << phaseNames(EntryPhases)
            << (llvm::popcount(EntryPhases) > 1);
        return;
      }
      // What else the change's text says.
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
             "%0 is declared to lose entries only in %1, but is changed "
             "here in %2" + Also +
                 "; a function of %select{that phase|those phases}3 "
                 "(DMibActorPhase) may change it only on its own object")
            << Field << phaseNames(EntryPhases) << WhereName
            << (llvm::popcount(EntryPhases) > 1);
      else if (Each.Detail == flow::EChangeDetail::FreshNotAdded &&
               !EntryPhases)
        diag(Each.At, "%0 is declared to lose entries only by the calls "
                      "that added them, but is changed here in %1; the key "
                      "was made here for it, but no entry was added with "
                      "that key in %1")
            << Field << WhereName;
      else if (Each.Detail == flow::EChangeDetail::FreshNotAdded)
        diag(Each.At,
             "%0 is declared to lose entries only in %1, but is changed "
             "here in %2; change it in a function of %select{that "
             "phase|those phases}3 (DMibActorPhase); the key was made here "
             "for it, but no entry was added with that key in %2")
            << Field << phaseNames(EntryPhases) << WhereName
            << (llvm::popcount(EntryPhases) > 1);
      else if (!*Phases)
        diag(Each.At, "%0 is declared to never lose entries, but is "
                      "changed here in %1" + Also +
                          "; remove its entries only in its constructor or "
                          "destructor")
            << Field << WhereName;
      else if (!EntryPhases)
        diag(Each.At, "%0 is declared to lose entries only by the calls "
                      "that added them, but is changed here in %1" + Also +
                          "; remove only the entry this call added, by its "
                          "fresh key")
            << Field << WhereName;
      else
        diag(Each.At,
             "%0 is declared to lose entries only in %1, but is changed "
             "here in %2" + Also +
                 "; change it in a function of %select{that phase|those "
                 "phases}3 (DMibActorPhase)%select{|, or remove only the "
                 "entry this call added, by its fresh key}4")
            << Field << phaseNames(EntryPhases) << WhereName
            << (llvm::popcount(EntryPhases) > 1)
            << ((*Phases & ActorPhase_Owner) != 0);
      return;
    }
    // The members that never change: the texts of the verification's
    // findings (reportVerificationAt).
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
    // The phase rows' hand-out to what isn't followed.
    if (Each.Annotation == flow::EAnnotation::ActorEntries) {
      // (Given to a call: the callee it is given to, a function or
      // constructor the call's written callee names; none through a
      // pointer.)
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
      // A handle of it kept in a member (H9 with H2).
      if (Each.HandOut == flow::EHandOut::KeptInMember && Each.HandOutTo) {
        diag(Each.At, "%0 is kept here in the member %1 by an iterator or "
                      "a view of it, and so is given away here where the "
                      "check can't follow it, so removals from it can't be "
                      "checked (DMibActorEntries); use it only through what "
                      "the check follows")
            << Each.Declared << diagnosticName(Each.HandOutTo, Context);
        return;
      }
      diag(Each.At, "%0 is given away here%select{|, to %2,}1 where the "
                    "check can't follow it, so removals from it can't be "
                    "checked (DMibActorEntries); use it only through what the "
                    "check follows")
          << Each.Declared << (To != nullptr)
          << (To ? diagnosticName(To, Context) : std::string());
      return;
    }
    // A removal from the member a pointer is declared to be cleared with
    // (DMibActorEntryCleared), without the clearing in its step.
    if (Each.Annotation == flow::EAnnotation::ActorEntryCleared &&
        Each.Kind == CEngineFinding::EKind::Unproven) {
      // (The phase rows: a pointer to the member formed, through which a
      // removal isn't followed.)
      const FieldDecl *Member = entryClearedDeclaration(Each.Declared);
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
    // The axiom (RULES §0) broken in the callee: what a parameter by
    // reference or pointer to const designates, kept.
    // Returned (Unproven): the answer is DMibReturnsPart() on the parameter.
    // A local lent to a call that gives it back (DMibReturnsPart(), a
    // forward), what designates it kept by the
    // caller: kept beyond its life.
    if (Each.Annotation == flow::EAnnotation::KeepsArgument) {
      // The object that a const member function is called on.
      if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Each.Declared)) {
        // (Named as it is written: of all that a template is instantiated for
        // one report.)
        const flow::EBodyWay Way =
            Each.Leaves ? Each.Leaves->Way : flow::EBodyWay::Untold;
        const unsigned How =
            Way == flow::EBodyWay::Result &&
                    (Method->getReturnType()->isReferenceType() ||
                     Method->getReturnType()->isPointerType())
                ? 0
            : Way == flow::EBodyWay::Result || Way == flow::EBodyWay::ResultObject
                ? 1
                : 2;
        diag(Each.At,
             "%0 is const, by which callers trust that the object it is called "
             "on isn't kept beyond the call, but %select{it, or a part of it, is "
             "returned here|its address, or that of a part of it, is held here "
             "by what is returned|its address, or that of a part of it, is %4}1; "
             "%select{declare %0 DMibReturnsPart() if the result is meant to "
             "refer to the object, or DMibReturnsReachable() if it refers to what "
             "that leads to|declare %0 DMibReturnsPart() if the result is meant "
             "to refer to the object, or DMibReturnsReachable() if it refers to "
             "what that leads to|keep it only in local variables, or don't "
             "declare %0 const}1%select{|; declare %2, which it overrides, the "
             "same}3")
            << writtenName(Method, Context) << How
            << (Method->size_overridden_methods()
                    ? writtenName(*Method->begin_overridden_methods(), Context)
                    : std::string())
            << (Method->size_overridden_methods() ? 1 : 0)
            << (How == 2 && Each.Leaves ? leavingText(*Each.Leaves, Context)
                                        : std::string());
        return;
      }
      const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(Each.Declared);
      // A temporary (R37, R184).
      if (Each.bTemporary) {
        const unsigned Kept =
            Each.Holder ? (Each.Holder->isImplicit() ? 3 : 2)
                        : (Each.Kind == EStaticKind::Unfollowed ? 1 : 0);
        diag(Each.At,
             "%select{a temporary made in this function ends with its full "
             "expression|the temporary %1 is bound to ends with %1|the "
             "temporary that a loop goes over ends with the loop}0, but a "
             "view of it is %select{returned here|kept here (stored where it "
             "can be read after that)|kept here in %3, which can be read after "
             "that|kept here as the range of the loop, which reads it after "
             "that (only from C++23 on does the temporary live to the loop's "
             "end)}2; keep it only in what ends no later, or give what is kept "
             "a variable of its own")
            << (!Each.Declared ? 0 : Each.Declared->isImplicit() ? 2 : 1)
            << Each.Declared << Kept << Each.Holder;
        return;
      }
      // What to declare a parameter that the result of its function refers to:
      // DMibReturnsPart() where the result is a pointer or a reference;
      // DMibKeepsArgument for a result by value, which is no part of it.
      auto GivesPart = [](const Decl *Of) {
        const auto *Function = dyn_cast_or_null<FunctionDecl>(Of);
        return Function && (Function->getReturnType()->isReferenceType() ||
                            Function->getReturnType()->isPointerType());
      };
      const bool bReturned = Each.Kind != EStaticKind::Unfollowed;
      const auto *ParameterOf =
          Parameter ? dyn_cast<Decl>(Parameter->getDeclContext()) : nullptr;
      // Of a function that declares a parameter to be copied into its result:
      // the result refers to something else that isn't declared.
      if (Parameter && Each.Holder && Each.Kind != EStaticKind::Unfollowed &&
          resultHoldsCopyOfParameter(
              dyn_cast<FunctionDecl>(Parameter->getDeclContext()),
              Parameter->getFunctionScopeIndex())) {
        diag(Each.At,
             "%0 is declared to be copied into the result "
             "(DMibResultHoldsCopyOfArgument), but the result refers to "
             "%select{%2|the object %2 is called on}1 here, which nothing "
             "declares; %select{declare %2 "
             "%select{DMibReturnsPart()|DMibKeepsArgument}3, or "
             "DMibResultHoldsCopyOfArgument if only its value is copied|take "
             "that object as a parameter declared DMibKeepsArgument}1")
            << Each.Declared << (isa<FunctionDecl>(Each.Holder) ? 1 : 0)
            << Each.Holder << (GivesPart(ParameterOf) ? 0 : 1);
        return;
      }
      // A local of the function: held by a local that outlives it, or a
      // view of it the function forms kept.
      if (Each.Holder && Each.Holder == Each.Declared)
        diag(Each.At, "what is kept here in %0 refers to a temporary, which "
                      "ends with this full expression, and %0 can be read "
                      "after that; keep the object in a variable that ends no "
                      "earlier than %0")
            << Each.Holder;
      else if (Each.bClosureCopy)
        diag(Each.At,
             "the closure's own copy of %0 ends with the closure, but "
             "what refers to it is %select{returned here|kept "
             "here%select{ (stored where it can be read after that, or "
             "captured by a closure that leaves)| in %3}2}1; keep it "
             "only in what ends no later than the closure")
            << Each.Declared
            << (Each.Kind == EStaticKind::Unproven && !Each.Holder ? 0 : 1)
            << (Each.Holder != nullptr)
            << (Each.Holder ? diagnosticName(Each.Holder, Context)
                            : std::string());
      else if (!flow::carries(Each.Declared,
                              flow::EAnnotation::KeepsArgument) &&
               Each.Holder)
        diag(Each.At, "%0 ends with its scope, but what refers to it is "
                      "kept here in %1, which is declared %select{in a scope "
                      "enclosing %0's and can be read after %0 ends|before "
                      "%0 and whose end, after %0's, can read it}2; keep "
                      "it only in what ends no later than %0")
            << Each.Declared << Each.Holder << (Each.bEndReads ? 1 : 0);
      else if (!flow::carries(Each.Declared,
                              flow::EAnnotation::KeepsArgument) &&
               Each.bLocalView)
        diag(Each.At, "%0 ends with its scope, but a view of it (its "
                      "address, a reference to it or to a part of it, a "
                      "closure that captures it) is %select{returned "
                      "here|kept here (stored where it can be read after %0 "
                      "ends, or captured by a closure that leaves)}1; keep "
                      "it only in what ends no later than %0")
            << Each.Declared << (Each.Kind == EStaticKind::Unfollowed ? 1 : 0);
      else if (!flow::carries(Each.Declared, flow::EAnnotation::KeepsArgument))
        diag(Each.At, "%0 ends with its scope, but what a call gives back "
                      "of it by its declaration (a parameter declared "
                      "DMibReturnsPart() or DMibForwardsArgument, a forward) "
                      "is "
                      "%select{returned here|kept here (stored where it can "
                      "be read after %0 ends, or captured by a closure that "
                      "leaves)}1; keep that result only in local variables, "
                      "or give the call what outlives the result")
            << Each.Declared << (Each.Kind == EStaticKind::Unfollowed ? 1 : 0);
      else if (Parameter && resultHoldsCopyOfParameter(
                                dyn_cast<FunctionDecl>(
                                    Parameter->getDeclContext()),
                                Parameter->getFunctionScopeIndex()))
        diag(Each.At, "%0 is declared to be copied into the result "
                      "(DMibResultHoldsCopyOfArgument), but what it designates "
                      "is itself %select{returned|kept}1 here, by its address "
                      "or a reference to it; copy or move its value, or "
                      "declare it %select{DMibReturnsPart()|"
                      "DMibKeepsArgument}2")
            << Each.Declared << (bReturned ? 0 : 1)
            << (bReturned && GivesPart(ParameterOf) ? 0 : 1);
      else if (Each.Kind == EStaticKind::Unfollowed) {
        const auto *Method = dyn_cast_or_null<CXXMethodDecl>(
            Parameter ? Parameter->getDeclContext() : nullptr);
        const CXXMethodDecl *Overridden =
            Method && Method->size_overridden_methods()
                ? *Method->begin_overridden_methods()
                : nullptr;
        diag(Each.At, "%0 is given by %select{reference|pointer}1 to const, "
                      "which callers trust not to be kept beyond the call, but "
                      "what it designates is kept here (stored where it can be "
                      "read after the call, given to a parameter declared "
                      "DMibKeepsArgument, or captured by a closure that "
                      "leaves); keep it only in local variables, or "
                      "%select{declare the parameter DMibKeepsArgument|keep a "
                      "copy of it, or take it by pointer and declare that "
                      "parameter DMibKeepsArgument (by reference to a type "
                      "that names a template parameter, the declaration says "
                      "only that what a copy of it refers to is kept)|in the "
                      "object it is called on or makes: take it by pointer "
                      "then and declare that parameter DMibKeepsArgument; no "
                      "declaration says that it is kept anywhere else|in the "
                      "object it is called on or makes, and declare the "
                      "parameter DMibKeepsArgument then; no declaration says "
                      "that it is kept anywhere else|take it by pointer and "
                      "declare that parameter DMibKeepsArgument}2%select{|; "
                      "declare the same parameter of %4, which it overrides, "
                      "too}3")
            << Each.Declared
            << (Parameter && Parameter->getType()->isPointerType() ? 1 : 0)
            << static_cast<unsigned>(keptAdviceOf(Parameter))
            << (Overridden ? 1 : 0)
            << (Overridden ? static_cast<const NamedDecl *>(Overridden)
                           : Each.Declared);
      } else
        diag(Each.At, "%0 is given by %select{reference|pointer}1 to const, "
                      "which callers trust not to be kept beyond the call, but "
                      "what it designates is returned here; declare it "
                      "DMibReturnsPart() if the result is meant to refer to "
                      "the argument")
            << Each.Declared
            << (Parameter && Parameter->getType()->isPointerType() ? 1 : 0);
      return;
    }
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
    if (Each.Annotation == flow::EAnnotation::FreshStorage) {
      diag(Each.At, "%0 is declared to give new storage (DMibFreshStorage), "
                    "but what it returns here may be a part of what it is "
                    "given or of the object it is called on; return only what "
                    "it obtains itself")
          << Each.Declared;
      return;
    }
    if (Each.Annotation == flow::EAnnotation::AdvancesWithin) {
      const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(Each.Declared);
      const auto *Function =
          Parameter ? dyn_cast<FunctionDecl>(Parameter->getDeclContext())
                    : nullptr;
      if (Each.Kind == EStaticKind::Unfollowed)
        diag(Each.At, "%0 is declared to be advanced within what it held "
                      "(DMibAdvancesWithin) by %1, but here it is given to "
                      "what isn't declared so, or kept where it can be "
                      "written through; give it only to parameters declared "
                      "DMibAdvancesWithin or by reference to const")
            << Each.Declared
            << (Function ? static_cast<const NamedDecl *>(Function)
                         : Each.Declared);
      else
        diag(Each.At, "%0 is declared DMibAdvancesWithin, but what is stored "
                      "into it here may not be within what it held when %1 "
                      "was called; store only null, a step of it (pointer "
                      "arithmetic), or a part of it by a function declared "
                      "to give one")
            << Each.Declared
            << (Function ? static_cast<const NamedDecl *>(Function)
                         : Each.Declared);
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
    if (Each.Replacing)
      diag(Each.Replacing->getLocation(),
           "%0 is declared only to replace what its object holds "
           "(DMibReplacesHeldValue), which says nothing of its result; declare "
           "it DMibReturnsPart() too if it gives a part of its object",
           DiagnosticIDs::Note)
          << diagnosticDecl(Each.Replacing);
    return;
  }
  case EStaticKind::PointerToFunction:
    // Of DMibStaticStorage, a pointer whose own declarator declares the
    // parameters so carries the declaration (D28): not formed to be called
    // with what isn't verified; nor one given to a function declared
    // DMibDropsAnnotation, the explicit drop.
    if (Each.Annotation == flow::EAnnotation::StaticStorage &&
        staticParametersCarried(dyn_cast_or_null<FunctionDecl>(Each.Declared),
                                dyn_cast_or_null<Expr>(Each.Site), Context))
      return;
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
    // (A lambda converted to a pointer whose own declarator declares the
    // static parameters, or given to the explicit drop.)
    if (Each.Annotation == flow::EAnnotation::StaticStorage &&
        staticParametersCarried(dyn_cast_or_null<FunctionDecl>(Each.Declared),
                                dyn_cast_or_null<Expr>(Each.Site), Context))
      return;
    diag(Each.At, "a pointer to the lambda's call operator, which has a "
                  "parameter declared %0, can call it with what isn't "
                  "verified; call the lambda directly")
        << flow::annotationName(Each.Annotation);
    return;
  case EStaticKind::NoValue: {
    // KeptConstParameters: a local whose address or view a value given to a
    // parameter declared DMibKeepsArgument carries (by the parameter's
    // instantiated type).
    if (Each.Annotation == flow::EAnnotation::KeepsArgument) {
      if (Each.Holder && isa_and_nonnull<FieldDecl>(Each.Declared))
        diag(Each.At,
             "%0 ends before %1 when their object is destroyed, "
             "since it is made after it, but what refers to it "
             "is kept here in %1, whose destructor can read it; "
             "%select{declare %1 after %0|%1 is a base, which is made "
             "before every member: move %0 to a base declared before "
             "it, or make both members, %0 first|%1 is in a base, which "
             "is made before: declare the destructor of the base "
             "DMibEndReadsNothing if it reads nothing through it, or move "
             "%0 to a base declared before that one}2, or keep in it only "
             "what ends no earlier than it")
            << Each.Declared << Each.Holder
            << (!isa<FieldDecl>(Each.Holder) ? 1
                : namedClassOf(cast<FieldDecl>(Each.Holder)) ==
                        namedClassOf(cast<FieldDecl>(Each.Declared))
                    ? 0
                    : 2);
      else if (Each.Holder)
        diag(Each.At, "%0 ends with its scope, but what refers to it is "
                      "kept here in %1, which is declared %select{in a scope "
                      "enclosing %0's and can be read after %0 ends|before "
                      "%0 and whose end, after %0's, can read it}2; keep "
                      "it only in what ends no later than %0")
            << Each.Declared << Each.Holder << (Each.bEndReads ? 1 : 0);
      else
        diag(Each.At, "%0 ends with its scope, but what is kept here refers "
                      "to it (given to a parameter declared "
                      "DMibKeepsArgument, or an object that keeps it); keep "
                      "there only what outlives what keeps it")
            << Each.Declared;
      return;
    }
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
    // The "no value" text, of a read (CONTRACTS.md §2.5).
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
    const llvm::SmallVector<flow::EAnnotation, 4> Rules = Each.Rules;
    if (Each.Declared)
      diag(Each.At, "%0 is not analysed by the malterlib checks because it "
                    "uses %1; nothing in it is verified or credited (%2)")
          << diagnosticDecl(Each.Declared) << Each.Reason
          << ruleNames(Rules);
    else
      diag(Each.At, "this is not analysed by the malterlib checks because it "
                    "uses %0; nothing in it is verified or credited (%1)")
          << Each.Reason << ruleNames(Rules);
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
  // (Also a pointer in an anonymous struct or union of it, whose own
  // implicit operations are no code of their own: NY9.)
  const FieldDecl *Annotated = nullptr;
  llvm::SmallVector<const RecordDecl *, 2> Records{Record};
  while (!Records.empty() && !Annotated)
    for (const FieldDecl *Field : Records.pop_back_val()->fields()) {
      if (Field->isAnonymousStructOrUnion()) {
        if (const RecordDecl *Anonymous = Field->getType()->getAsRecordDecl())
          Records.push_back(Anonymous);
        continue;
      }
      if (entriesOfDeclaration(Field) || creditedEntryCleared(Field)) {
        Annotated = Field;
        break;
      }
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
  // (Decided on each instantiation only: a template's pattern says nothing,
  // also when nothing instantiates it.)
  if (Declared->isTemplated())
    return;
  const EEntryClearedMisuse Misuse = entryClearedMisuse(Declared, Context);
  // Once, at the written declaration (of an instantiated member, its
  // pattern's).
  const Decl *Written = writtenDeclaration(Declared, Context);
  // (Declared cleared with a further member: that one is judged by nothing.)
  if (const std::optional<StringRef> Further = furtherEntryClearedName(Written);
      Further &&
      WrittenMisuses.insert({Written->getCanonicalDecl(), 43}).second)
    diag(Written->getLocation(),
         "%0 is declared to be cleared with the entries of both '%1' and '%2' "
         "(%3), but only the first is judged: a removal from '%2' isn't "
         "reported; declare a pointer of its own for each")
        << cast<NamedDecl>(Written) << *entryClearedName(Written) << *Further
        << flow::annotationName(flow::EAnnotation::ActorEntryCleared);
  // (A class listed as both: which one its removals are isn't told.)
  if (const FieldDecl *Of = creditedEntryCleared(Declared)) {
    if (listedAsStableAndBuffer(Of->getType(), Context) &&
        WrittenMisuses.insert({Written->getCanonicalDecl(), 44}).second)
      diag(Written->getLocation(),
           "%0 is declared to be cleared with the entry of %1 it points to "
           "(%2), but the options file lists the class of %1, %3, both as "
           "node-stable (NodeStableContainers) and as a buffer (OwnerTypes); "
           "it is taken for a buffer, whose removals and insertions can move "
           "every entry")
          << cast<NamedDecl>(Written) << Of
          << flow::annotationName(flow::EAnnotation::ActorEntryCleared)
          << Of->getType();
    return;
  }
  if (Misuse == EEntryClearedMisuse::None)
    return;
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
             "one meaning|that member is a reference, and what removes entries "
             "from the collection it names doesn't know this pointer}3; it "
             "credits nothing")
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
  case EEntryClearedMisuse::Reference:
    Report(7);
    return;
  }
}

void ActorPhaseCheck::checkFlagHolderAssignment(const Expr *Assignment,
                                                const Expr *Target,
                                                ASTContext &Context,
                                                bool Pointee) {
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
  // (Replacing what it holds of annotated collections: the phase rows'
  // sinks 3 to 6.)
  // (The one answer per class first, flow::holdsPhaseFlag.)
  if (!flow::holdsPhaseFlag(Type))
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
  // (An owner of OwnerTypes assigned ends what it owned whatever it is given,
  // `mp_pUnique = nullptr`, as its clearing function does.)
  const CXXRecordDecl *Assignee = Type->getAsCXXRecordDecl();
  const bool bOwnerReset = Assignee && !ownedType(Assignee).isNull();
  const auto *Overwritten =
      llvm::find_if_not(Flags, [&](const FieldDecl *Flag) {
        return !bOwnerReset && Assigned && setsFlag(Assigned, Flag, Context);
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
    // Whether what \p S calls can set the flag before it is written back: every
    // function that is written can, as no declaration says that it doesn't. A
    // closure written in this body, and what the compiler makes, are followed,
    // each once: they can by a use of the flag other than to read its value.
    // Also what constructs, `Set{this}`, and destroys temporaries, and the
    // default arguments it evaluates. A virtual function that isn't final can
    // be overridden by one that does.
    llvm::SmallPtrSet<const FunctionDecl *, 8> Followed;
    llvm::DenseMap<const Expr *, bool> Defaults;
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
      if (isLambdaFunction(Callee)
              ? flow::outermostDefinition(Definition) !=
                    flow::outermostDefinition(bodyFunctionOf(Binary, Context))
              : Callee->isUserProvided())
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
    // Whether only what is called beside the flag keeps it from staying set.
    bool bCalledBeside = false;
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
      if (!Or || Or->getOpcode() != BO_LOr)
        return false;
      if (KeepsSet(Or->getLHS()) && !suspendsIn(Or->getRHS(), Context) &&
          !startedPhases(Or->getRHS(), Context, /*ThisForeign=*/false,
                         /*bFollowsCallees=*/false)) {
        if (!MayWriteFlag(Or->getRHS()))
          return true;
        bCalledBeside = true;
      }
      return KeepsSet(Or->getRHS());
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
      if (bCalledBeside)
        diag(Binary->getOperatorLoc(),
             "%0 is the flag of a phase, which is only ever set to true, so "
             "that what runs in the phase can rely on it staying set, but what "
             "is called beside it here can set it before it is assigned what "
             "it was; add it with '|=', set the flag to true in an 'if', or "
             "make the call before")
            << Flag;
      else if (!Literal || !Literal->getValue())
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
      // What gives it back is the flag too, `fg_Const(m_bDestroyed)`, also as
      // a const reference that a cast can change: by its declaration, or by
      // its body where it can be seen. Also a pointer to it that it gives back,
      // through which it can be changed, `*const_cast<bool *>(fg_Pointer(
      // m_bStopping)) = false`.
      else if (keptPointerArgument(Call) != Child &&
               !resultRefersToParameter(Callee, iArgument - Offset) &&
               !returnsPartOrStaticOfParameter(Callee, iArgument - Offset) &&
               !llvm::is_contained(
                   returnedArguments(Call, /*Addressed=*/!Call->isGLValue()),
                   Child))
        continue;
      else if (Call->isGLValue())
        checkFlagUse(Call, Flag, Context);
      else if (const Expr *Mutable = mutableAddressOf(Call, Context))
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


CListLists ActorPhaseCheck::lists() const {
  return {RemovingMethodList, IteratorMethodList, ElementAccessMethodList,
          NodeStableContainerList, FreshKeyFunctionList};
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

/// Whether the phase rule lets code in \p Enclosing (the function a removal
/// is in, past the lambdas it is in; \p bDeferred: in a callback that can run
/// later) remove from \p Field, declared to lose entries in \p Phases, on the
/// actor's own object: a constructor or destructor of its class (or of one
/// derived from it), not deferred, or a function of only those phases. Also
/// asked by the flow engine's entries rule (CONTRACTS.md §2.3, after the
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

/// Of the flow engine's root \p Owner (a function, a lambda's call operator,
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

} // namespace clang::tidy::malterlib
