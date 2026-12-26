//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "CoroutineLambdaCallCheck.h"
#include "../utils/OptionsUtils.h"
#include "ASTSnapshot.h"
#include "ActorAnnotations.h"
#include "AnnotationVerifier.h"
#include "CoroutineUtils.h"
#include "ExprEffects.h"
#include "FlowLowering.h"
#include "NamingUtils.h"
#include "RunsToCompletion.h"
#include "StorageModel.h"
#include "clang/AST/ASTLambda.h"
#include "clang/AST/DeclObjC.h"
#include "clang/AST/ExprCXX.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"

using namespace clang::ast_matchers;

namespace clang::tidy::malterlib {

CoroutineLambdaCallCheck::CoroutineLambdaCallCheck(StringRef Name,
                                                   ClangTidyContext *Context)
    : MalterlibCheck(Name, Context),
      SafeCallees(utils::options::parseStringList(
          listOption("SafeCallees", CVocabulary::builtIn("SafeCallees")))),
      FutureTypes(listOption("FutureTypes", "")),
      DebugExclusions(Options.get("DebugExclusions", "")) {
  splitOptionList(FutureTypes, FutureTypeList);
}

void CoroutineLambdaCallCheck::storeCheckOptions(
    ClangTidyOptions::OptionMap &Opts) {
  Options.store(Opts, "SafeCallees",
                utils::options::serializeStringList(SafeCallees));
  Options.store(Opts, "FutureTypes", FutureTypes);
  Options.store(Opts, "DebugExclusions", DebugExclusions);
}

CKeepsOptions
CoroutineLambdaCallCheck::keepsOptions(llvm::SmallVectorImpl<StringRef> &Safe) {
  // A name vouches only on the SHARED list (round 341: the keeper is
  // credited by several checks, none of which sees this check's own
  // additions) and on this check's own effective list (round 343: a removal
  // here stops it vouching). The other crediting checks' own edits aren't
  // seen.
  const llvm::ArrayRef<StringRef> Shared = vocabulary().SafeCallees.names();
  for (const StringRef Name : Shared)
    if (llvm::is_contained(SafeCallees, Name))
      Safe.push_back(Name);
  return CKeepsOptions{Safe, FutureTypeList, Shared};
}

namespace {
/// The parameter declarations beside DMibRunsGivenFunctionInPlace of what is
/// run in place, with their macros.
constexpr std::pair<llvm::StringLiteral, llvm::StringLiteral> InPlaceDemands[] =
    {{AnnotationGivenFunctionRunsArgumentInPlace,
      "DMibGivenFunctionRunsArgumentInPlace"},
     {AnnotationRunsHeldFunctionsInPlace, "DMibRunsHeldFunctionsInPlace"}};

/// Whether \p Function has a parameter declared
/// DMibGivenFunctionRunsArgumentInPlace; the annotated parameters are told
/// first, of every call of a translation unit.
bool demandsRunnerInPlace(const FunctionDecl *Function) {
  if (!Function ||
      llvm::none_of(Function->parameters(), [](const ParmVarDecl *Parameter) {
        return Parameter->hasAttr<AnnotateAttr>();
      }))
    return false;
  for (unsigned i = 0; i < Function->getNumParams(); ++i)
    if (givenFunctionRunsArgumentParameter(Function, i))
      return true;
  return false;
}

/// Matches a call or a construction of a function with a parameter declared
/// DMibGivenFunctionRunsArgumentInPlace, whose argument is verified.
AST_MATCHER(CallExpr, callsDemandingRunner) {
  return demandsRunnerInPlace(Node.getDirectCallee());
}
AST_MATCHER(CXXConstructExpr, constructsDemandingRunner) {
  return demandsRunnerInPlace(Node.getConstructor());
}
} // namespace

void CoroutineLambdaCallCheck::registerMatchers(MatchFinder *Finder) {
  registerFunctionBoundary(Finder);
  // Whether it is evaluated is told in `check`, for a lambda coroutine,
  // since telling it walks the parents.
  Finder->addMatcher(
      cxxOperatorCallExpr(hasOverloadedOperatorName("()")).bind("call"), this);
  Finder->addMatcher(lambdaExpr().bind("lambda"),
                     this);
  // What is declared to keep the callable it is given
  // (DMibKeepsGivenFunction): its body where it is seen, and its overrides.
  // Also a constructor or an operator of a class declared so.
  Finder->addMatcher(
      functionDecl(isDefinition(),
                   anyOf(hasAttr(attr::Annotate),
                         hasAnyParameter(hasAttr(attr::Annotate)),
                         cxxMethodDecl(ofClass(hasAttr(attr::Annotate)))))
          .bind("keeps"),
      this);
  // Each declaration declared so itself, whose callable parameter is told by
  // it (keptFunctionParameters).
  Finder->addMatcher(
      functionDecl(hasAttr(attr::Annotate)).bind("keepsDeclaration"), this);
  // Each declaration with an annotated parameter, for the object operand
  // declared so (keptObjectOperand).
  Finder->addMatcher(functionDecl(hasAnyParameter(hasAttr(attr::Annotate)))
                         .bind("keepsParameterDeclaration"),
                     this);
  Finder->addMatcher(cxxMethodDecl(isOverride()).bind("keepsOverride"), this);
  // Each argument given for a callable declared to run what it is given in
  // place.
  Finder->addMatcher(callExpr(callsDemandingRunner()).bind("givesRunner"),
                     this);
  Finder->addMatcher(
      cxxConstructExpr(constructsDemandingRunner()).bind("givesRunner"), this);
  // The translation unit, for the flow engine at its end.
  Finder->addMatcher(translationUnitDecl().bind("unit"), this);
}

/// The first use after a suspension of the captures of the lambda whose call
/// operator is \p Operator, when it is a protected coroutine whose closure
/// they live in or refer through. A lambda without captures has no state to
/// dangle, and neither has one with an explicit object parameter taken by
/// value, `this auto Self`, whose copy of the closure lives in the coroutine
/// frame.
static const Stmt *danglingCaptureUse(const CXXMethodDecl *Operator,
                                      ASTContext &Context,
                                      CLifetimeUse *Found = nullptr) {
  if (Operator->getParent()->captures().empty() ||
      !isProtectedCoroutine(Operator) ||
      (Operator->isExplicitObjectMemberFunction() &&
       !Operator->getParamDecl(0)->getType()->isReferenceType()))
    return nullptr;
  // Each use of a capture asks what it does to the storage again, through
  // the same names and places of the body: shared until it is checked.
  const CStorageUsesScope SharedUses(Context);
  return firstCaptureUseAfterSuspension(Operator, Context, Found);
}

/// Where the result of the lambda of the call operator \p Operator refers to
/// what it captured by copy, which lives in its closure (copyInResult): the
/// copies it captures by copy, the copy of the closure an explicit object
/// parameter taken by value is, `[Value = 1](this auto Self)`, which the
/// frame holds, and the copy of the object of `[*this]`.
static const Stmt *capturedAddressInResult(const CXXMethodDecl *Operator) {
  const CXXRecordDecl *Closure = Operator->getParent();
  if (!Operator->getBody())
    return nullptr;
  llvm::SmallPtrSet<const ValueDecl *, 4> Copies;
  for (const LambdaCapture &Capture : Closure->captures())
    if (Capture.capturesVariable() && Capture.getCaptureKind() == LCK_ByCopy)
      Copies.insert(Capture.getCapturedVar());
  if (Operator->isExplicitObjectMemberFunction() &&
      !Operator->getParamDecl(0)->getType()->isReferenceType())
    Copies.insert(Operator->getParamDecl(0));
  const bool CopiesThis =
      llvm::any_of(Closure->captures(), [](const LambdaCapture &Capture) {
        return Capture.capturesThis() &&
               Capture.getCaptureKind() == LCK_StarThis;
      });
  if (Copies.empty() && !CopiesThis)
    return nullptr;
  ASTContext &Context = Operator->getASTContext();
  return copyInResult(Operator, [&](const Expr *At) {
    const CEffects &Effects = effectsOf(At, Context);
    if (Effects.Statement == EStatement::This)
      return CopiesThis;
    return Effects.Statement == EStatement::Name &&
           Copies.contains(cast<DeclRefExpr>(At)->getDecl());
  });
}

/// The call operator of \p Operators that the direct call \p Site runs: the
/// callee of a call, `Lambda.operator()<false>()`, or the member a call
/// operator named explicitly is, or null when it calls something else, like a
/// function wrapper made from the closure.
static const CXXMethodDecl *
invokedOperatorOf(const Expr *Site,
                  llvm::ArrayRef<const CXXMethodDecl *> Operators) {
  const Decl *Called = nullptr;
  if (const auto *Call = dyn_cast<CallExpr>(Site))
    Called = Call->getCalleeDecl();
  else if (const auto *Member = dyn_cast<MemberExpr>(Site))
    Called = Member->getMemberDecl();
  if (!Called)
    return nullptr;
  for (const CXXMethodDecl *Operator : Operators)
    if (Operator->getCanonicalDecl() == Called->getCanonicalDecl())
      return Operator;
  return nullptr;
}

/// The reports of the check that say the captures dangle where they are
/// used (reportLifetime).
static constexpr llvm::StringLiteral CalledDirectly =
    "a lambda coroutine that uses its captures after a suspension is called "
    "directly; the captures dangle when the closure is a temporary, so run it "
    "through fg_CallSafe, g_Dispatch, 'self /' or an actor functor";
static constexpr llvm::StringLiteral GivenToCaller =
    "the closure of a lambda coroutine that uses its captures after a "
    "suspension is given to %0, which can call it directly; give it only to "
    "fg_CallSafe, g_Dispatch, 'self /', an actor functor or another function "
    "that keeps it alive while it runs";
/// The report of a result that refers to a temporary of the coroutine's body
/// (temporaryInResult), whoever runs it.
static constexpr llvm::StringLiteral TemporaryInResult =
    "a lambda coroutine returns what refers to a temporary of its body, which "
    "is gone once it returns; return a copy";
static constexpr llvm::StringLiteral CaptureUsedHere =
    "a capture is used here after a suspension, or in a way that keeps a "
    "reference to it";

void CoroutineLambdaCallCheck::reportCaptureUse(
    const Stmt *Use, const CLifetimeUse &Found, SourceLocation Loc,
    StringRef Message,
    llvm::function_ref<void(const MalterlibDiagnostic &)> Arguments,
    ASTContext &Context) {
  if (Found.Use) {
    reportLifetime(*this, Found, Context,
                   {Loc, Message, Arguments, CaptureUsedHere});
    return;
  }
  // What the result keeps, told in the context of the result (resultUses),
  // not of one use.
  {
    const MalterlibDiagnostic Warning = diag(Loc, Message);
    if (Arguments)
      Arguments(Warning);
  }
  diag(Use->getBeginLoc(), CaptureUsedHere, DiagnosticIDs::Note);
}

void CoroutineLambdaCallCheck::checkGivenRunner(const Expr *Site,
                                                ASTContext &Context) {
  const auto *Call = dyn_cast<CallExpr>(Site);
  const auto *Construct = dyn_cast<CXXConstructExpr>(Site);
  const FunctionDecl *Callee =
      Call ? Call->getDirectCallee() : Construct->getConstructor();
  const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
  // (Of an operator written as one, the object is the first argument.)
  const unsigned Offset = Call && isa<CXXOperatorCallExpr>(Call) && Method &&
                                  Method->isImplicitObjectMemberFunction()
                              ? 1
                              : 0;
  const unsigned nArguments =
      Call ? Call->getNumArgs() : Construct->getNumArgs();
  for (unsigned i = 0; i < Callee->getNumParams() && i + Offset < nArguments;
       ++i) {
    if (!givenFunctionRunsArgumentParameter(Callee, i))
      continue;
    const Expr *Given = Call ? Call->getArg(i + Offset) : Construct->getArg(i);
    const flow::CGivenRunner Runner =
        flow::givenFunctionRunsItsArgument(Given, Context);
    if (Runner.bRunsInPlace)
      continue;
    const SourceLocation At = isa<CXXDefaultArgExpr>(Given)
                                  ? Site->getBeginLoc()
                                  : Given->getBeginLoc();
    diag(
        At,
        "%0 of %1 is declared to be a callable that runs what it is given only "
        "before it returns (DMibGivenFunctionRunsArgumentInPlace), but what is "
        "given for it here isn't known to: it can keep a callable it is given "
        "or call it later; give a closure that only calls it, or gives it on "
        "to a parameter declared DMibRunsGivenFunctionInPlace, or a function "
        "that declares its own parameter so")
        << Callee->getParamDecl(i) << diagnosticDecl(Callee);
    if (Runner.Keeps && Runner.Keeps->getLocation().isValid())
      diag(Runner.Keeps->getLocation(), "what decides it is declared here",
           DiagnosticIDs::Note);
  }
}

void CoroutineLambdaCallCheck::checkHeldFunctions(const FunctionDecl *Function,
                                                  ASTContext &Context) {
  if (Function->isDependentContext() || unverifiedFunction(Function))
    return;
  for (const ParmVarDecl *Parameter : Function->parameters())
    if (runsHeldFunctionsParameter(Function,
                                   Parameter->getFunctionScopeIndex()))
      for (const Expr *Kept :
           flow::heldFunctionsKeptBy(Parameter, Function, Context))
        diag(Kept->getBeginLoc(),
             "%0 is declared to run the callables %1 holds only before it "
             "returns and to keep none (DMibRunsHeldFunctionsInPlace), but one "
             "can be kept here or called after it returns; only call or test "
             "an element, or give the container on to a parameter declared so")
            << diagnosticDecl(Function) << Parameter;
}

void CoroutineLambdaCallCheck::check(const MatchFinder::MatchResult &Result) {
  if (Result.Nodes.getNodeAs<TranslationUnitDecl>("unit")) {
    Unit = Result.Context;
    return;
  }
  // Nothing in a translation unit with an error that stops it from compiling
  // (hasUncompilableErrors): no flow is built there, and what the errors leave
  // can't be relied on. Also not the verification of what is declared to keep
  // the callable it is given, nor of its overrides.
  if (hasUncompilableErrors(*Result.Context))
    return;
  // On a lambda or its parameter, a misuse, credited nowhere.
  if (const auto *Lambda = Result.Nodes.getNodeAs<LambdaExpr>("lambda");
      Lambda && annotatedLambda(Lambda, AnnotationRunsGivenFunctionInPlace))
    diag(Lambda->getBeginLoc(),
         "a lambda or one of its parameters is declared to call the callable "
         "it is given only before it returns (DMibRunsGivenFunctionInPlace), "
         "which on a lambda is a misuse: its body isn't verified as a "
         "function's, so nothing is credited; declare a named function so "
         "instead");
  for (const auto &[Kind, Macro] : InPlaceDemands)
    if (const auto *Lambda = Result.Nodes.getNodeAs<LambdaExpr>("lambda");
        Lambda && annotatedLambda(Lambda, Kind))
      diag(Lambda->getBeginLoc(),
           "a parameter of a lambda is declared %0, which on a lambda is a "
           "misuse: it is neither verified nor credited; declare a named "
           "function so instead")
          << Macro;
  if (const auto *Lambda = Result.Nodes.getNodeAs<LambdaExpr>("lambda");
      Lambda && annotatedLambda(Lambda, AnnotationKeepsGivenFunction))
    diag(Lambda->getBeginLoc(),
         "a lambda or one of its parameters is declared to keep the callable "
         "it is given (DMibKeepsGivenFunction), which on a lambda is a misuse: "
         "its body isn't verified as a function's, so nothing is credited; "
         "declare a named function so instead");
  if (const auto *Function =
          Result.Nodes.getNodeAs<FunctionDecl>("keepsParameterDeclaration")) {
    // DMibRunsGivenFunctionInPlace on a parameter (CONTRACTS.md §4, §2.3
    // "Usability on real actors"): of a coroutine, which returns at its first
    // suspension; together with what keeps or runs the function's callables
    // otherwise; stated on a later declaration only. Each once, at the
    // written declaration.
    // Of a function that may be one, by its declaration, neither is credited,
    // nor what a container holds (uncreditedAsCoroutine), decided on an
    // instantiation and reported where it is written. (The same text of each
    // instantiation: said once.)
    const bool Uncredited =
        !isLambdaFunction(Function) && uncreditedAsCoroutine(Function);
    if (Uncredited) {
      const FunctionDecl *Pattern = Function->getTemplateInstantiationPattern();
      for (const ParmVarDecl *Parameter : Function->parameters())
        for (const auto &[Kind, Name] :
             {std::pair{AnnotationRunsGivenFunctionInPlace,
                        "DMibRunsGivenFunctionInPlace"},
              std::pair{AnnotationRunsHeldFunctionsInPlace,
                        "DMibRunsHeldFunctionsInPlace"}}) {
          if (const NamedDecl *At =
                  writtenAt(Function, Parameter->getFunctionScopeIndex(), Kind))
            diag(At->getLocation(),
                 "%0 is declared %1, but what %2 returns is a type with a "
                 "promise, so by its declaration it may be a coroutine, and "
                 "nothing is credited; declare %2 DMibNotCoroutine if it is "
                 "none, else take %1 away")
                << At << Name << diagnosticDecl(Pattern ? Pattern : Function);
        }
    }
    if (!isLambdaFunction(Function) && !Function->isTemplateInstantiation())
      for (const ParmVarDecl *Parameter : Function->parameters()) {
        if (!llvm::any_of(Parameter->specific_attrs<AnnotateAttr>(),
                          [](const AnnotateAttr *Attribute) {
                            return Attribute->getAnnotation() ==
                                   AnnotationRunsGivenFunctionInPlace;
                          }))
          continue;
        if (coroutineByBody(Function))
          diag(Parameter->getLocation(),
               "%0 is declared to be called by %1 only before it returns "
               "(DMibRunsGivenFunctionInPlace), but %1 is a coroutine, on "
               "which that is a misuse: it returns at its first suspension, "
               "before what it calls after it; nothing is credited")
              << Parameter << diagnosticDecl(Function);
        else if (statedAnnotation(Function, std::nullopt,
                                  AnnotationKeepsGivenFunction) ||
                 statedAnnotation(Function, std::nullopt,
                                  AnnotationRunsGivenFunction) ||
                 llvm::any_of(
                     Function->parameters(), [](const ParmVarDecl *Other) {
                       return llvm::any_of(
                           Other->specific_attrs<AnnotateAttr>(),
                           [](const AnnotateAttr *Attribute) {
                             return Attribute->getAnnotation() ==
                                    AnnotationKeepsGivenFunction;
                           });
                     }))
          diag(Parameter->getLocation(),
               "%0 is declared to be called by %1 only before it returns "
               "(DMibRunsGivenFunctionInPlace), but %1 is also declared to "
               "keep or run what it is given otherwise "
               "(DMibKeepsGivenFunction, DMibRunsGivenFunction), which is a "
               "misuse: neither is credited; declare one")
              << Parameter << diagnosticDecl(Function);
        else if (Function != Function->getFirstDecl() && !Uncredited &&
                 !runsInPlaceParameter(Function,
                                       Parameter->getFunctionScopeIndex()))
          diag(Parameter->getLocation(),
               "%0 is declared to be called by %1 only before it returns "
               "(DMibRunsGivenFunctionInPlace) here, but not where %1 is "
               "first declared, so the calls that see only that declaration "
               "don't know it; declare it so there")
              << Parameter << diagnosticDecl(Function);
      }
    // The two declarations beside it: of a coroutine that would run what a
    // container holds; stated on a later declaration only.
    if (!isLambdaFunction(Function) && !Function->isTemplateInstantiation())
      for (const ParmVarDecl *Parameter : Function->parameters())
        for (const auto &[Kind, Macro] : InPlaceDemands) {
          if (llvm::none_of(Parameter->specific_attrs<AnnotateAttr>(),
                            [Kind = Kind](const AnnotateAttr *Attribute) {
                              return Attribute->getAnnotation() == Kind;
                            }))
            continue;
          const unsigned Index = Parameter->getFunctionScopeIndex();
          const bool bHeld = Kind == AnnotationRunsHeldFunctionsInPlace;
          if (bHeld && coroutineByBody(Function))
            diag(Parameter->getLocation(),
                 "%0 is declared %1, but %2 is a coroutine, on which that is a "
                 "misuse: it returns at its first suspension, before what it "
                 "calls after it; nothing is credited")
                << Parameter << Macro << diagnosticDecl(Function);
          else if (Function != Function->getFirstDecl() &&
                   !(bHeld && Uncredited) &&
                   !(bHeld
                         ? runsHeldFunctionsParameter(Function, Index)
                         : givenFunctionRunsArgumentParameter(Function, Index)))
            diag(Parameter->getLocation(),
                 "%0 is declared %1 here, but not where %2 is first declared, "
                 "so the calls that see only that declaration don't know it; "
                 "declare it so there")
                << Parameter << Macro << diagnosticDecl(Function);
        }
    // On an operator's object operand, a misuse that keeps nothing (round
    // 339).
    if (!isLambdaFunction(Function))
      if (const ParmVarDecl *Operand = keptObjectOperand(Function))
        diag(Operand->getLocation(),
             "%0 is declared to be the callable %1 keeps "
             "(DMibKeepsGivenFunction), but it is the object operand of %1, "
             "which is a misuse: it keeps nothing; declare the parameter it "
             "keeps so instead")
            << Operand << diagnosticDecl(Function);
    return;
  }
  if (const auto *Function =
          Result.Nodes.getNodeAs<FunctionDecl>("keepsDeclaration")) {
    // On the function, it names its one parameter that can hold a callable;
    // with none or several, it names none: put it on the parameter.
    // Of an instantiation, named as written (round 339).
    const FunctionDecl *Written =
        Function->getTemplateInstantiationPattern()
            ? Function->getTemplateInstantiationPattern()
            : Function;
    if (const std::optional<unsigned> Count =
            misplacedKeepsGivenFunction(Function))
      diag(Function->getLocation(),
           "%0 is declared to keep the callable it is given "
           "(DMibKeepsGivenFunction), but has %select{no parameter|%2 "
           "parameters}1 that can hold a callable, so which one it keeps "
           "isn't told; declare the parameter it keeps so instead")
          << Written << (*Count != 0) << *Count;
    return;
  }
  if (const auto *Function = Result.Nodes.getNodeAs<FunctionDecl>("keeps")) {
    checkHeldFunctions(Function, *Result.Context);
    // With no body of its own to verify, a misuse credited nowhere
    // (bodilessMisuse, round 334).
    if (bodilessMisuse(Function, AnnotationKeepsGivenFunction)) {
      diag(Function->getLocation(),
           "%0 is declared DMibKeepsGivenFunction, but has no body of its own "
           "to verify, being defaulted or deleted, which is a misuse: it "
           "credits nothing")
          << Function;
      return;
    }
    // Stated on a later declaration alone, which the calls that see only the
    // first don't know: credited nowhere, and its body isn't verified.
    if (statedOnlyLater(Function, AnnotationKeepsGivenFunction))
      diag(Function->getLocation(),
           "%0 is declared to keep the callable it is given "
           "(DMibKeepsGivenFunction) here, but not where it is first declared, "
           "so the calls that see only that declaration don't know it; "
           "declare it so there")
          << Function;
    if (parameterStatedOnlyLater(Function, AnnotationKeepsGivenFunction))
      diag(Function->getLocation(),
           "a parameter of %0 is declared to be the callable it keeps "
           "(DMibKeepsGivenFunction) here, but not where %0 is first declared, "
           "so the calls that see only that declaration don't know it; "
           "declare it so there")
          << Function;
    // Its body is verified by the flow engine (runNewEngine).
    return;
  }
  if (const auto *Override =
          Result.Nodes.getNodeAs<CXXMethodDecl>("keepsOverride")) {
    // Alike, down to which parameter it keeps (keptFunctionParameters).
    auto Kept = [](const CXXMethodDecl *Method) {
      llvm::SmallVector<unsigned, 2> Indices;
      for (const ParmVarDecl *Parameter : keptFunctionParameters(Method))
        Indices.push_back(Parameter->getFunctionScopeIndex());
      return Indices;
    };
    for (const CXXMethodDecl *Overridden :
         snapshotOf(Override->overridden_methods()))
      for (unsigned i = 0; i < Override->getNumParams() &&
                           i < Overridden->getNumParams();
           ++i)
        if (runsInPlaceParameter(Override, i) !=
            runsInPlaceParameter(Overridden, i))
          diag(Override->getLocation(),
               "%0 of %1 isn't declared to be called only before it returns "
               "(DMibRunsGivenFunctionInPlace) as the same parameter of %2, "
               "which it overrides, is; declare them the same")
              << Override->getParamDecl(i) << Override << Overridden;
    // (A demand or a promise of the one a call resolves to is the other's.)
    for (const CXXMethodDecl *Overridden :
         snapshotOf(Override->overridden_methods()))
      for (unsigned i = 0;
           i < Override->getNumParams() && i < Overridden->getNumParams(); ++i)
        for (const auto &[Kind, Macro] : InPlaceDemands) {
          const bool bHeld = Kind == AnnotationRunsHeldFunctionsInPlace;
          auto Declared = [&](const CXXMethodDecl *Method) {
            return bHeld ? runsHeldFunctionsParameter(Method, i)
                         : givenFunctionRunsArgumentParameter(Method, i);
          };
          if (Declared(Override) != Declared(Overridden))
            diag(
                Override->getLocation(),
                "%0 of %1 isn't declared %2 as the same parameter of %3, which "
                "it overrides, is, or the other way around; declare them the "
                "same")
                << Override->getParamDecl(i) << Override << Macro << Overridden;
        }
    for (const CXXMethodDecl *Overridden :
         snapshotOf(Override->overridden_methods()))
      if (keepsGivenFunction(Overridden) != keepsGivenFunction(Override) ||
          Kept(Overridden) != Kept(Override))
        diag(Override->getLocation(),
             "%0 isn't declared to keep the callable it is given "
             "(DMibKeepsGivenFunction) as %1, which it overrides, is; declare "
             "them the same")
            << Override << Overridden;
    return;
  }
  if (Repeated.repeated(Result))
    return;
  const SourceManager &SM = *Result.SourceManager;
  // What a template is instantiated as, not the template, whose types and
  // calls its instantiations tell.
  for (const auto &[Id, Node] : Result.Nodes.getMap())
    if (isInTemplatePattern(Node, *Result.Context))
      return;
  if (const auto *Site = Result.Nodes.getNodeAs<Expr>("givesRunner")) {
    if (!isInUnevaluatedOperand(DynTypedNode::create(*Site), *Result.Context) &&
        !isInDiscardedBranch(DynTypedNode::create(*Site), *Result.Context))
      checkGivenRunner(Site, *Result.Context);
    return;
  }
  if (const auto *Call = Result.Nodes.getNodeAs<CXXOperatorCallExpr>("call")) {
    const auto *Operator =
        dyn_cast_or_null<CXXMethodDecl>(Call->getDirectCallee());
    // Not one that never runs, in a branch an `if constexpr` discards or a
    // constant condition never takes.
    if (!Operator || !isLambdaCallOperator(Operator) ||
        !isCoroutine(Operator) ||
        isInUnevaluatedOperand(DynTypedNode::create(*Call), *Result.Context) ||
        isInDiscardedBranch(DynTypedNode::create(*Call), *Result.Context) ||
        isInNeverTakenBranch(DynTypedNode::create(*Call), *Result.Context))
      return;
    // Only a temporary closure, or one in a local variable, is the call's
    // own. A call of a copy that a lambda around captured is reported where
    // that lambda captures it. So is one given as a parameter,
    // `_fFunction(1)`, or one held elsewhere, in a member,
    // `State.m_Function()`, or through a pointer, `(*pFunction)()`, like a
    // function wrapper holds it, where it is given.
    const Expr *Closure = Call->getArg(0)->IgnoreParenImpCasts();
    if (const auto *Ref = dyn_cast<DeclRefExpr>(Closure)) {
      const auto *Variable = dyn_cast<VarDecl>(Ref->getDecl());
      if (!Variable || Ref->refersToEnclosingVariableOrCapture() ||
          isa<ParmVarDecl>(Variable) || !Variable->hasLocalStorage())
        return;
    } else if (!Closure->isPRValue() &&
               !isa<MaterializeTemporaryExpr>(Closure))
      return;
    CLifetimeUse Found;
    const Stmt *Use = danglingCaptureUse(Operator, *Result.Context, &Found);
    // One that takes its closure by value, `this auto Self`, keeps the
    // captures in its frame, but not for what its result refers to.
    if (!Use && Operator->isExplicitObjectMemberFunction() &&
        !Operator->getParamDecl(0)->getType()->isReferenceType() &&
        isProtectedCoroutine(Operator))
      // The call operator called, of a generic one the specialization, which
      // tells what its helpers return.
      if (capturedAddressInResult(Operator)) {
        const SourceLocation Loc =
            reportLocationIn(Call->getBeginLoc(), Call->getEndLoc(), SM);
        if (Loc.isValid())
          diag(Loc, "a lambda coroutine returns what refers to its captures, "
                    "which are gone once its frame is; return a copy");
        return;
      }
    if (!Use)
      return;
    // A temporary closure whose call code that runs to completion awaits in
    // its full expression lives until it is joined there, which is never
    // aborted, as coroutine-reference-capture tells of the same full
    // expression (joinOf): what the coroutine reads of its captures while it
    // runs is there; what it keeps of them past the use can outlive it.
    if (!isa<DeclRefExpr>(Closure) && Found.Used == EUsed::Designated &&
        inRunsToCompletionContext(Call, *Result.Context, /*AfterSwitch=*/true))
      if (const std::optional<RunsToCompletionJoin> Join =
              joinOf(Call, *Result.Context);
          Join && !Join->Guard)
        return;
    const SourceLocation Loc = reportLocationIn(Call->getBeginLoc(), Call->getEndLoc(), SM);
    if (Loc.isInvalid())
      return;
    reportCaptureUse(Use, Found, Loc, CalledDirectly, {}, *Result.Context);
    return;
  }

  // Other uses of the closure, which can call it directly or keep it too
  // short.
  const auto *Lambda = Result.Nodes.getNodeAs<LambdaExpr>("lambda");
  // Its call operator, or of a generic lambda, each specialization of it.
  const llvm::SmallVector<const CXXMethodDecl *, 2> Operators =
      runningOperators(Lambda);
  // What the result keeps of the captures, like `co_return &Value`, also
  // through a local, `auto *pValue = &Value; co_return pValue;`, or a view
  // made of it, outlives the closure also when what runs it keeps it alive
  // while it runs.
  auto ResultUseOf = [&](const CXXMethodDecl *Operator) -> const Stmt * {
    return isProtectedCoroutine(Operator) ? capturedAddressInResult(Operator)
                                          : nullptr;
  };
  // What the result refers to of a temporary of the body is gone when the
  // coroutine returns, however it is run; once, of the first specialization
  // that returns one, where the lambda is made: not in what isn't evaluated
  // or never runs, which is asked only of one that returns such a temporary.
  for (const CXXMethodDecl *Operator : Operators)
    if (const Expr *Temporary = isProtectedCoroutine(Operator)
                                    ? temporaryInResult(Operator)
                                    : nullptr) {
      if (!isInUnevaluatedOperand(DynTypedNode::create(*Lambda),
                                  *Result.Context) &&
          !isInDiscardedBranch(DynTypedNode::create(*Lambda), *Result.Context) &&
          !isInNeverTakenBranch(DynTypedNode::create(*Lambda), *Result.Context))
        diag(Temporary->getBeginLoc(), TemporaryInResult);
      break;
    }
  // Of any specialization, for a consumer that can call any of them.
  const Stmt *AnyUse = nullptr;
  CLifetimeUse AnyFound;
  for (const CXXMethodDecl *Operator : Operators)
    if ((AnyUse = danglingCaptureUse(Operator, *Result.Context, &AnyFound)))
      break;
  const Stmt *AnyResultUse = nullptr;
  for (const CXXMethodDecl *Operator : Operators)
    if ((AnyResultUse = ResultUseOf(Operator)))
      break;
  if ((!AnyUse && !AnyResultUse) ||
      isInUnevaluatedOperand(DynTypedNode::create(*Lambda), *Result.Context) ||
      isInDiscardedBranch(DynTypedNode::create(*Lambda), *Result.Context) ||
      isInNeverTakenBranch(DynTypedNode::create(*Lambda), *Result.Context))
    return;
  llvm::SmallVector<ClosureConsumer, 2> Consumers =
      closureConsumers(Lambda, *Result.Context, SafeCallees);
  giveUnlistedCallSafe(Consumers, SafeCallees);
  for (const ClosureConsumer &Consumer : Consumers) {
    // Not where it doesn't run, `if constexpr (false) fFunction();`.
    if (const DynTypedNode Site = DynTypedNode::create(*Consumer.Site);
        isInUnevaluatedOperand(Site, *Result.Context) ||
        isInDiscardedBranch(Site, *Result.Context) ||
        isInNeverTakenBranch(Site, *Result.Context))
      continue;
    // A call of a call operator of the lambda, `fTask.operator()<false>()`,
    // runs the specialization it names; what else it is given to can run any.
    const CXXMethodDecl *Invoked =
        Consumer.Use == ClosureUse::DirectCall
            ? invokedOperatorOf(Consumer.Site, Operators)
            : nullptr;
    CLifetimeUse Found = AnyFound;
    const Stmt *Use =
        Invoked ? danglingCaptureUse(Invoked, *Result.Context, &Found) : AnyUse;
    const Stmt *ResultUse = Invoked ? ResultUseOf(Invoked) : AnyResultUse;
    const bool InResult = ResultUse;
    // A direct call through a dependent type, in a template, an explicit
    // call of the call operator, or a call through a function wrapper, like
    // `fFunction()` of a `TCFunction` made from it, which the matcher of calls
    // of the lambda's call operator doesn't see.
    const auto *OperatorCall = dyn_cast<CXXOperatorCallExpr>(Consumer.Site);
    const auto *CallOperator =
        OperatorCall
            ? dyn_cast_or_null<CXXMethodDecl>(OperatorCall->getDirectCallee())
            : nullptr;
    if (Consumer.Use == ClosureUse::DirectCall && Use &&
        !(CallOperator && isLambdaCallOperator(CallOperator))) {
      const SourceLocation Loc =
          reportLocationIn(Consumer.Site->getBeginLoc(),
                         Consumer.Site->getEndLoc(), SM);
      if (Loc.isInvalid())
        continue;
      reportCaptureUse(Use, Found, Loc, CalledDirectly, {}, *Result.Context);
      continue;
    }
    // One that takes its closure by value, called directly other than by the
    // call operator matcher, like `Task.operator()()`, keeps the captures in
    // its frame, but not for what its result refers to.
    const CXXMethodDecl *LambdaOperator = Lambda->getCallOperator();
    if (Consumer.Use == ClosureUse::DirectCall && !Use && InResult &&
        !(CallOperator && isLambdaCallOperator(CallOperator)) &&
        LambdaOperator->isExplicitObjectMemberFunction() &&
        !LambdaOperator->getParamDecl(0)->getType()->isReferenceType()) {
      const SourceLocation Loc = reportLocationIn(
          Consumer.Site->getBeginLoc(), Consumer.Site->getEndLoc(), SM);
      if (Loc.isValid())
        diag(Loc, "a lambda coroutine returns what refers to its captures, "
                  "which are gone once its frame is; return a copy");
      continue;
    }
    if (InResult && (Consumer.Use == ClosureUse::SafeCallee ||
                     Consumer.Use == ClosureUse::CallSafe)) {
      Use = ResultUse;
      const SourceLocation Loc = reportLocationIn(
          Consumer.Site->getBeginLoc(), Consumer.Site->getEndLoc(), SM);
      if (Loc.isInvalid())
        continue;
      diag(Loc, "a lambda coroutine returns what refers to its captures, "
                "which are gone once what it is given to has run it; return "
                "a copy");
      diag(Use->getBeginLoc(), CaptureUsedHere, DiagnosticIDs::Note);
      continue;
    }
    if (Consumer.Use != ClosureUse::Escape || !Use)
      continue;
    const SourceLocation Loc =
        reportLocationIn(Consumer.Site->getBeginLoc(),
                         Consumer.Site->getEndLoc(), SM);
    if (Loc.isInvalid())
      continue;
    auto Arguments = [&](const MalterlibDiagnostic &Diag) {
      Diag << Consumer.Target;
    };
    reportCaptureUse(Use, Found, Loc, GivenToCaller, Arguments,
                     *Result.Context);
  }
}

void CoroutineLambdaCallCheck::onEndOfTranslationUnit() {
  // Nothing in a translation unit with an error that stops it from compiling
  // (CONTRACTS.md §5.6).
  if (Unit && hasUncompilableErrors(*Unit)) {
    if (!DebugExclusions.empty())
      llvm::outs() << "exclusion-engine not run: the translation unit has "
                      "errors\n";
  } else if (Unit)
    runNewEngine(*Unit);
  Unit = nullptr;
}

void CoroutineLambdaCallCheck::runNewEngine(ASTContext &Context) {
  llvm::SmallVector<StringRef, 16> Safe;
  const CKeepsOptions Keeps = keepsOptions(Safe);
  const llvm::ArrayRef<flow::CRow> Rules[] = {flow::keepsGivenFunctionRows(),
                                              flow::runsInPlaceRows()};
  CEngineRun Run = runFlowEngine(
      Context, Rules, DebugExclusions,
      [](const flow::CRowFinding &Finding) {
        return flow::carries(Finding.Declared, Finding.Annotation);
      },
      {}, nullptr, &Keeps);
  // Of a parameter, the function that keeps it.
  auto FunctionOf = [](const NamedDecl *Parameter) -> const NamedDecl * {
    if (const auto *Method =
            dyn_cast_or_null<ObjCMethodDecl>(Parameter->getDeclContext()))
      return Method;
    const auto *Function =
        dyn_cast_or_null<FunctionDecl>(Parameter->getDeclContext());
    return Function ? diagnosticDecl(Function) : Parameter;
  };
  auto Report = [&](const CEngineFinding &Each) {
    switch (Each.Kind) {
    case CEngineFinding::EKind::Refused:
      if (Each.Declared)
        diag(Each.At, "%0 is not analysed by the malterlib checks because it "
                      "uses %1; nothing in it is verified or credited (%2)")
            << diagnosticDecl(Each.Declared) << Each.Reason
            << ruleNames(Each.Rules);
      else
        diag(Each.At, "this is not analysed by the malterlib checks because "
                      "it uses %0; nothing in it is verified or credited (%1)")
            << Each.Reason << ruleNames(Each.Rules);
      if (Each.Construct.isValid())
        diag(Each.Construct, "%0 is written here", DiagnosticIDs::Note)
            << Each.Reason;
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
    case CEngineFinding::EKind::Unfollowed:
      // Of a coroutine, the kept parameter taken by reference (round 329).
      diag(Each.At, "%0 is declared to keep the callable it is given "
                    "(DMibKeepsGivenFunction), but it is a coroutine that "
                    "takes %1 by reference, which can be gone when it "
                    "resumes; take it by value, so that it lives in the "
                    "coroutine frame")
          << FunctionOf(Each.Declared) << Each.Declared;
      return;
    case CEngineFinding::EKind::Unproven:
    case CEngineFinding::EKind::NoValue:
    case CEngineFinding::EKind::PointerToFunction:
    case CEngineFinding::EKind::PointerToMember:
    case CEngineFinding::EKind::PointerToLambda:
      break;
    }
    if (Each.Annotation == flow::EAnnotation::RunsGivenFunctionInPlace) {
      diag(Each.At, "%0 is declared to call the callable it is given only "
                    "before it returns (DMibRunsGivenFunctionInPlace), but %1 "
                    "can be kept here or called after it returns; only call "
                    "it, or give it on to a parameter declared so")
          << FunctionOf(Each.Declared) << Each.Declared;
      return;
    }
    diag(Each.At, "%0 is declared to keep the callable it is given "
                  "(DMibKeepsGivenFunction), but %1 can be let go here while "
                  "what it started still runs; give it on only to what keeps "
                  "it, or hold it by value in a coroutine frame and await what "
                  "it starts there")
        << FunctionOf(Each.Declared) << Each.Declared;
  };
  for (const CEngineFinding &Each : Run.Findings)
    Report(Each);
}

} // namespace clang::tidy::malterlib
