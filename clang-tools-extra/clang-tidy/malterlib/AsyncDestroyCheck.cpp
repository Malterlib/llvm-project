//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "AsyncDestroyCheck.h"
#include "ASTSnapshot.h"
#include "ActorAnnotations.h"
#include "CheckedAccess.h"
#include "CoroutineUtils.h"
#include "NamingUtils.h"
#include "OncePerTypeVisitor.h"
#include "RunsToCompletion.h"
#include "StorageModel.h"
#include "Summaries.h"
#include "ValueFlow.h"
#include "clang/AST/ASTContext.h"
#include "clang/AST/ASTLambda.h"
#include "clang/AST/ParentMapContext.h"
#include "clang/AST/RecursiveASTVisitor.h"
#include "clang/AST/StmtCXX.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"
#include "clang/Analysis/CFG.h"
#include "clang/Basic/Builtins.h"
#include "clang/Lex/Lexer.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/ScopeExit.h"
#include "llvm/ADT/SmallPtrSet.h"

using namespace clang::ast_matchers;

namespace clang::tidy::malterlib {

/// What \p E takes the address of: `Value` of `&Value`, also of
/// `std::addressof(Value)` or `__builtin_addressof(Value)`. Null otherwise.
static const Expr *addressedBy(const Expr *E) {
  E = E->IgnoreParenImpCasts();
  if (const auto *Unary = dyn_cast<UnaryOperator>(E);
      Unary && Unary->getOpcode() == UO_AddrOf)
    return Unary->getSubExpr();
  if (const auto *Call = dyn_cast<CallExpr>(E);
      Call && Call->getNumArgs() == 1 &&
      (Call->getBuiltinCallee() == Builtin::BIaddressof ||
       Call->getBuiltinCallee() == Builtin::BI__addressof ||
       Call->getBuiltinCallee() == Builtin::BI__builtin_addressof))
    return Call->getArg(0);
  return nullptr;
}

/// \p E past what only gives it on: parentheses, implicit nodes, a
/// construction or a conversion from it alone, `FUnitVoidFutureFunction(
/// [...] { ... })`, and a move or a forward of it.
static const Expr *peelGivenOn(const Expr *E) {
  for (int Depth = 0; E && Depth < 32; ++Depth) {
    E = E->IgnoreParens();
    if (const auto *Cleanups = dyn_cast<ExprWithCleanups>(E))
      E = Cleanups->getSubExpr();
    else if (const auto *Temporary = dyn_cast<MaterializeTemporaryExpr>(E))
      E = Temporary->getSubExpr();
    else if (const auto *Bind = dyn_cast<CXXBindTemporaryExpr>(E))
      E = Bind->getSubExpr();
    else if (const auto *Cast = dyn_cast<ImplicitCastExpr>(E))
      E = Cast->getSubExpr();
    else if (const auto *Functional = dyn_cast<CXXFunctionalCastExpr>(E))
      E = Functional->getSubExpr();
    else if (const auto *Construct = dyn_cast<CXXConstructExpr>(E);
             Construct && Construct->getNumArgs() >= 1 &&
             llvm::all_of(llvm::drop_begin(Construct->arguments()),
                          [](const Expr *Argument) {
                            return isa<CXXDefaultArgExpr>(Argument);
                          }))
      E = Construct->getArg(0);
    else if (const auto *Call = dyn_cast<CallExpr>(E);
             Call && Call->getNumArgs() == 1 &&
             (isMoveFunction(calleeName(Call)) ||
              isForwardFunction(calleeName(Call))))
      E = Call->getArg(0);
    else
      return E;
  }
  return E;
}

/// The lambda written in \p E, past what only gives it on (peelGivenOn);
/// null of anything else.
static const LambdaExpr *lambdaWrittenIn(const Expr *E) {
  return dyn_cast_or_null<LambdaExpr>(peelGivenOn(E));
}

/// What \p E designates of the frame of the function it is in: a parameter
/// or a local, also through a member of one and a local reference bound to
/// one; with \p This set and null, the object of a member function, `*this`
/// or a member of it. Null of anything else.
static const VarDecl *frameDesignated(const Expr *E, bool &This) {
  for (int Depth = 0; E && Depth < 32; ++Depth) {
    E = E->IgnoreParenImpCasts();
    if (const auto *Cleanups = dyn_cast<ExprWithCleanups>(E)) {
      E = Cleanups->getSubExpr();
      continue;
    }
    if (const auto *Deref = dyn_cast<UnaryOperator>(E);
        Deref && Deref->getOpcode() == UO_Deref &&
        isa<CXXThisExpr>(Deref->getSubExpr()->IgnoreParenImpCasts())) {
      This = true;
      return nullptr;
    }
    if (const auto *Member = dyn_cast<MemberExpr>(E)) {
      if (Member->isArrow()) {
        This = isa<CXXThisExpr>(Member->getBase()->IgnoreParenImpCasts());
        return nullptr;
      }
      E = Member->getBase();
      continue;
    }
    const auto *Ref = dyn_cast<DeclRefExpr>(E);
    const auto *Variable = Ref ? dyn_cast<VarDecl>(Ref->getDecl()) : nullptr;
    if (!Variable || !Variable->hasLocalStorage())
      return nullptr;
    if (Variable->getType()->isReferenceType() &&
        !isa<ParmVarDecl>(Variable) && Variable->getInit()) {
      E = Variable->getInit();
      continue;
    }
    return Variable;
  }
  return nullptr;
}

/// \p Variable as frameDesignated tells it: a local reference as what it is
/// bound to.
static const VarDecl *frameDesignatedVariable(const VarDecl *Variable,
                                              bool &This) {
  if (Variable && Variable->getType()->isReferenceType() &&
      !isa<ParmVarDecl>(Variable) && Variable->hasLocalStorage() &&
      Variable->getInit())
    return frameDesignated(Variable->getInit(), This);
  return Variable;
}

/// The parameter of \p Function that \p Variable is; null of another.
static const ParmVarDecl *parameterOf(const VarDecl *Variable,
                                      const FunctionDecl *Function) {
  const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(Variable);
  return Parameter && Parameter->getDeclContext() == Function ? Parameter
                                                              : nullptr;
}

/// \p Text quoted, as the reports print names.
static std::string quoted(StringRef Text) {
  return ("'" + Text + "'").str();
}

/// \p Function as it is written, to name it: of an instantiation, what it
/// is instantiated from.
static const FunctionDecl *writtenFunction(const FunctionDecl *Function) {
  if (const FunctionDecl *Pattern = Function->getTemplateInstantiationPattern())
    return Pattern;
  return Function;
}

namespace {
/// What a capture of the cleanup lambda written in a return of a function
/// declared `DMibReturnsAsyncDestroy` is to that function (V2 of the
/// design): a value of its own; what a parameter declared
/// `DMibReadAtScopeEnd` refers to, by reference or by a copied address; the
/// rest of its frame or its object, which the guard can't use when the scope
/// ends; what a pointer parameter points to, which can't be declared so; or
/// a copy of its parameter declared `DMibRunsAtScopeEnd`.
enum class EWrapperCapture { Value, Read, Frame, Pointee, CleanupCopy };
struct CWrapperCapture {
  const LambdaCapture *Capture = nullptr;
  /// The variable of the closure: the captured one, or an init capture's.
  const VarDecl *Captured = nullptr;
  EWrapperCapture Role = EWrapperCapture::Value;
  /// Of Read and Pointee, the parameter.
  const ParmVarDecl *Parameter = nullptr;
  /// Of Frame, what it designates, as printed.
  std::string Designated;
};
} // namespace

/// The captures of \p Cleanup, written in a return of \p Function, declared
/// so (\p Declared), each as CWrapperCapture tells.
static llvm::SmallVector<CWrapperCapture, 4>
classifyWrapperCaptures(const LambdaExpr *Cleanup,
                        const FunctionDecl *Function,
                        const CAsyncDestroyFunction &Declared) {
  llvm::SmallVector<CWrapperCapture, 4> Captures;
  for (const LambdaCapture &Capture : Cleanup->captures()) {
    CWrapperCapture Each;
    Each.Capture = &Capture;
    bool This = false;
    const VarDecl *Designated = nullptr;
    // Whether Designated is a pointer parameter, of what it points to.
    bool Pointee = false;
    if (Capture.capturesThis()) {
      // `[*this]` is a copy.
      This = Capture.getCaptureKind() != LCK_StarThis;
    } else if (Capture.capturesVariable()) {
      const auto *Variable = dyn_cast<VarDecl>(Capture.getCapturedVar());
      Each.Captured = Variable;
      const Expr *Init = Variable && Variable->isInitCapture()
                             ? Variable->getInit()
                             : nullptr;
      if (!Variable) {
      } else if (Capture.getCaptureKind() == LCK_ByRef) {
        Designated = Init ? frameDesignated(Init, This)
                          : frameDesignatedVariable(Variable, This);
      } else {
        // An address copied: of the frame, `[pActor = &_Actor]`, also
        // through an unchanged local pointer made of one, `[pActor]`.
        const Expr *Source = Init;
        if (!Source && Variable->getType()->isPointerType() &&
            Variable->hasLocalStorage() && !isa<ParmVarDecl>(Variable) &&
            Variable->getInit() && !isChangedVariable(Variable))
          Source = Variable->getInit();
        if (Source && Variable->getType()->isPointerType())
          if (const Expr *Addressed = addressedBy(Source->IgnoreImplicit()))
            Designated = frameDesignated(Addressed, This);
      }
      // Else what the slot analysis tells what it is bound to, or a copied
      // pointer points to, is, however that is written:
      // `[pActor = fg_AddressOf(Copy)]`, a pointer local assigned after it is
      // declared, `[&Actor = *_pActor]`; what a pointer parameter points to
      // is reported as such.
      if (Variable && !Designated && !This &&
          (Capture.getCaptureKind() == LCK_ByRef ||
           Variable->getType()->isPointerType()))
        if (const Expr *Of = captureInitOf(Cleanup, Capture))
          for (const CSlot &Place :
               designatedPlaces(Of, Function->getASTContext())) {
            if (Place.Place == EPlace::This) {
              This = true;
              break;
            }
            if (Place.Variable &&
                Place.Variable->getParentFunctionOrMethod() == Function) {
              Designated = Place.Variable;
              Pointee = Place.Place == EPlace::Referent &&
                        Place.Variable->getType()->isPointerType();
              break;
            }
          }
      if (Variable && Capture.getCaptureKind() != LCK_ByRef) {
        // A copy of the function's cleanup, as its declarations make it,
        // not the table's (TableCleanup).
        if (!Designated && !This && Declared.Cleanup &&
            !Declared.TableCleanup) {
          const Expr *From = Init ? peelGivenOn(Init) : nullptr;
          const auto *Ref = dyn_cast_or_null<DeclRefExpr>(From);
          const VarDecl *Copied =
              Init ? (Ref ? dyn_cast<VarDecl>(Ref->getDecl()) : nullptr)
                   : Variable;
          if (const ParmVarDecl *Parameter = parameterOf(Copied, Function);
              Parameter &&
              Parameter->getFunctionScopeIndex() == *Declared.Cleanup)
            Each.Role = EWrapperCapture::CleanupCopy;
        }
      }
    }
    if (This) {
      if (!Declared.Object) {
        Each.Role = EWrapperCapture::Frame;
        Each.Designated = quoted("*this");
      }
    } else if (Designated) {
      if (const ParmVarDecl *Parameter = parameterOf(Designated, Function)) {
        if (Pointee) {
          Each.Role = EWrapperCapture::Pointee;
          Each.Parameter = Parameter;
        } else if (llvm::is_contained(Declared.ReadAtScopeEnd,
                                      Parameter->getFunctionScopeIndex())) {
          Each.Role = EWrapperCapture::Read;
          Each.Parameter = Parameter;
        } else {
          Each.Role = EWrapperCapture::Frame;
          Each.Designated = quoted(identifierTextOf(Parameter));
        }
      } else if (Designated->getParentFunctionOrMethod() == Function) {
        Each.Role = EWrapperCapture::Frame;
        Each.Designated = Designated->getIdentifier()
                              ? quoted(identifierTextOf(Designated))
                              : std::string("a local");
      }
    }
    Captures.push_back(std::move(Each));
  }
  return Captures;
}

/// Of \p Cleanup, written in a return of \p Function, declared so, the
/// captures checkCleanup reads (CWrapperCaptures).
static AsyncDestroyCheck::CWrapperCaptures
wrapperCaptures(const LambdaExpr *Cleanup, const FunctionDecl *Function,
                const CAsyncDestroyFunction &Declared) {
  AsyncDestroyCheck::CWrapperCaptures Wrapper;
  Wrapper.Function = Function;
  for (const CWrapperCapture &Each :
       classifyWrapperCaptures(Cleanup, Function, Declared)) {
    if (!Each.Captured)
      continue;
    if (Each.Role == EWrapperCapture::Read)
      Wrapper.Read[Each.Captured] = Each.Parameter;
    else if (Each.Role == EWrapperCapture::Frame ||
             Each.Role == EWrapperCapture::Pointee)
      Wrapper.Frame.insert(Each.Captured);
  }
  return Wrapper;
}

namespace {
/// Whether \p Node calls one of the functions that register a cleanup through
/// an unchanged local pointer to it, `auto fDestroy = &fg_AsyncDestroy<
/// CResource &>; fDestroy(Resource)`, also through copies of that.
AST_MATCHER(CallExpr, callsAsyncDestroyIndirectly) {
  if (Node.getDirectCallee())
    return false;
  return bool(asyncDestroyOf(functionCalledBy(&Node)));
}

/// Whether \p Node is a function that returns an async destroy
/// (asyncDestroyOf).
AST_MATCHER(FunctionDecl, returnsAsyncDestroy) {
  return bool(asyncDestroyOf(&Node));
}
} // namespace

/// The annotations of an async destroy (AnnotationReturnsAsyncDestroy), with
/// the names of their macros.
static constexpr std::pair<StringRef, StringRef> AsyncDestroyAnnotations[] = {
    {AnnotationReturnsAsyncDestroy, MacroReturnsAsyncDestroy},
    {AnnotationReadAtScopeEnd, MacroReadAtScopeEnd},
    {AnnotationRunsAtScopeEnd, MacroRunsAtScopeEnd}};

/// The annotation of an async destroy written on \p D itself, not inherited
/// from another declaration of it; null of none.
static const AnnotateAttr *writtenAsyncDestroyAnnotation(const Decl *D,
                                                         StringRef Kind) {
  for (const auto *Attribute : D->specific_attrs<AnnotateAttr>())
    if (Attribute->getAnnotation() == Kind && !Attribute->isInherited())
      return Attribute;
  return nullptr;
}

/// Whether one of the annotations of an async destroy is written on \p D.
static bool hasAsyncDestroyAnnotation(const Decl *D) {
  if (!D->hasAttrs())
    return false;
  return llvm::any_of(AsyncDestroyAnnotations, [&](const auto &Annotation) {
    return writtenAsyncDestroyAnnotation(D, Annotation.first) != nullptr;
  });
}

namespace {
/// Whether one of the annotations of an async destroy is written on \p Node
/// or one of its parameters, or it is declared so (asyncDestroyOf).
AST_MATCHER(FunctionDecl, declaresAsyncDestroy) {
  auto Written = [](const FunctionDecl *Function) {
    return hasAsyncDestroyAnnotation(Function) ||
           llvm::any_of(Function->parameters(),
                        [](const ParmVarDecl *Parameter) {
                          return hasAsyncDestroyAnnotation(Parameter);
                        });
  };
  if (Written(&Node) || asyncDestroyOf(&Node).Declared)
    return true;
  // An override of one declared so, which must be declared the same.
  if (const auto *Method = dyn_cast<CXXMethodDecl>(&Node);
      Method && Method->size_overridden_methods() != 0)
    return llvm::any_of(snapshotOf(Method->overridden_methods()),
                        [&](const CXXMethodDecl *Overridden) {
                          return Written(Overridden) ||
                                 asyncDestroyOf(Overridden).Declared;
                        });
  return false;
}

/// Whether one of the annotations of an async destroy is written on \p Node,
/// which isn't a function or a parameter.
AST_MATCHER(Decl, otherAsyncDestroyAnnotation) {
  return !isa<FunctionDecl, ParmVarDecl>(Node) &&
         hasAsyncDestroyAnnotation(&Node);
}

/// Whether \p Node's call operator or one of its parameters is annotated as
/// an async destroy.
AST_MATCHER(LambdaExpr, lambdaAsyncDestroyAnnotation) {
  return llvm::any_of(AsyncDestroyAnnotations, [&](const auto &Annotation) {
    return annotatedLambda(&Node, Annotation.first);
  });
}
} // namespace

void AsyncDestroyCheck::registerMatchers(MatchFinder *Finder) {
  registerFunctionBoundary(Finder);
  Finder->addMatcher(
      callExpr(callee(functionDecl(returnsAsyncDestroy())),
               unless(isInUnevaluatedContext()))
          .bind("destroy"),
      this);
  // Also through a local pointer to one, `auto fDestroy =
  // &fg_AsyncDestroy<CResource &>; fDestroy(Resource)`, also dereferenced,
  // `(*fDestroy)(Resource)`, and through copies of it.
  Finder->addMatcher(
      callExpr(callsAsyncDestroyIndirectly(), unless(isInUnevaluatedContext()))
          .bind("destroy"),
      this);
  // Each kind of node by itself, which the finder tries only on nodes of that
  // kind, not on every expression.
  Finder->addMatcher(cxxOperatorCallExpr(hasOverloadedOperatorName("/"),
                                         unless(isInUnevaluatedContext()))
                         .bind("divide"),
                     this);
  Finder->addMatcher(
      binaryOperator(hasOperatorName("/"), unless(isInUnevaluatedContext()))
          .bind("divide"),
      this);
  // Also called by name, `g_OnScopeExit.operator/(...)`.
  Finder->addMatcher(
      callExpr(isMemberCallExpr(), callee(cxxMethodDecl(hasOverloadedOperatorName("/"))),
                        unless(isInUnevaluatedContext()))
          .bind("divide"),
      this);
  // And the functions that make the same guards, `fg_OnScopeExit([&] { ...
  // })`, also the shared one, `fg_OnScopeExitShared(...)`.
  Finder->addMatcher(
      callExpr(callee(functionDecl(
                   hasIdentifierName({"fg_OnScopeExit", "fg_OnScopeExitShared"}))),
               argumentCountIs(1), unless(isInUnevaluatedContext()))
          .bind("scopeExit"),
      this);
  // The declarations of functions that return an async destroy and their
  // parameters: their misuses, and the bodies of those declared so. Also
  // where the annotations are written on what they aren't for.
  Finder->addMatcher(functionDecl(declaresAsyncDestroy()).bind("declared"),
                     this);
  Finder->addMatcher(decl(otherAsyncDestroyAnnotation()).bind("otherDeclared"),
                     this);
  Finder->addMatcher(
      lambdaExpr(lambdaAsyncDestroyAnnotation()).bind("lambdaDeclared"), this);
}

namespace {
using VariableSet = llvm::SmallPtrSet<const VarDecl *, 4>;
AST_MATCHER_P(VarDecl, isOneOf, VariableSet, Variables) {
  return Variables.contains(&Node);
}
AST_MATCHER_P(Expr, satisfies, std::function<bool(const Expr *)>, Predicate) {
  return Predicate(&Node);
}

/// The expressions that \p E can be, also either of a conditional,
/// `bChoose ? Guard : Other`, the last of a comma, and what a cast to a
/// reference refers to, `static_cast<CAsyncDestroy &>(Guard)`. Each once,
/// which keeps it linear in the size of \p E.
static llvm::SmallVector<const Expr *, 2> alternativesOf(const Expr *E) {
  llvm::SmallVector<const Expr *, 2> Alternatives;
  llvm::SmallVector<const Expr *, 4> Pending{E};
  llvm::SmallPtrSet<const Expr *, 4> Seen;
  while (!Pending.empty()) {
    const Expr *Current = Pending.pop_back_val()->IgnoreParenImpCasts();
    if (!Seen.insert(Current).second)
      continue;
    if (const auto *Cast = dyn_cast<ExplicitCastExpr>(Current);
        Cast && Cast->isGLValue()) {
      Pending.push_back(Cast->getSubExpr());
    } else if (const auto *Conditional =
                   dyn_cast<AbstractConditionalOperator>(Current)) {
      for (const Expr *Arm : keptArms(Conditional))
        Pending.push_back(Arm);
    } else if (const auto *Comma = dyn_cast<BinaryOperator>(Current);
               Comma && Comma->getOpcode() == BO_Comma) {
      Pending.push_back(Comma->getRHS());
    } else {
      Alternatives.push_back(Current);
    }
  }
  return Alternatives;
}
} // namespace

void AsyncDestroyCheck::check(const MatchFinder::MatchResult &Result) {
  // Nothing in a translation unit with an error that stops it from compiling
  // (hasUncompilableErrors): no flow is built there, and what the errors leave
  // can't be relied on.
  if (hasUncompilableErrors(*Result.Context))
    return;
  if (Repeated.repeated(Result))
    return;
  // The declarations of the annotations, also of a template, at the
  // declaration as written.
  if (const auto *Function = Result.Nodes.getNodeAs<FunctionDecl>("declared")) {
    judgeAsyncDestroyDeclaration(Function, *Result.Context);
    return;
  }
  if (const auto *Lambda = Result.Nodes.getNodeAs<LambdaExpr>("lambdaDeclared")) {
    for (const auto &[Kind, Macro] : AsyncDestroyAnnotations)
      if (annotatedLambda(Lambda, Kind))
        diag(Lambda->getBeginLoc(),
             "a lambda or one of its parameters is declared %0, which on a "
             "lambda is a misuse: its body isn't verified as a function's, so "
             "nothing is credited; declare a named function so instead")
            << Macro;
    return;
  }
  if (const auto *Other = Result.Nodes.getNodeAs<Decl>("otherDeclared")) {
    for (const auto &[Kind, Macro] : AsyncDestroyAnnotations)
      if (writtenAsyncDestroyAnnotation(Other, Kind)) {
        const SourceLocation Loc = reportLocation(
            Other->getLocation(), Result.Context->getSourceManager());
        if (Loc.isValid())
          diag(Loc, "%0 is written on a declaration it isn't for, which is a "
                    "misuse: it credits nothing; write it on a function or "
                    "its parameter as its documentation says")
              << Macro;
      }
    return;
  }
  // What a template is instantiated as, not the template, whose types and
  // calls its instantiations tell.
  for (const auto &[Id, Node] : Result.Nodes.getMap())
    if (isInTemplatePattern(Node, *Result.Context))
      return;
  // Not in a branch of an `if constexpr` that is discarded, which doesn't run,
  // nor in one that a constant condition never takes, `if (false)`.
  auto NeverRuns = [&](const Expr *E) {
    return isInDiscardedBranch(DynTypedNode::create(*E), *Result.Context) ||
           isInNeverTakenBranch(DynTypedNode::create(*E), *Result.Context);
  };
  if (const auto *Call = Result.Nodes.getNodeAs<CallExpr>("destroy")) {
    if (!NeverRuns(Call))
      checkAsyncDestroy(Call, *Result.Context);
    return;
  }
  if (const auto *Made = Result.Nodes.getNodeAs<CallExpr>("scopeExit")) {
    if (!NeverRuns(Made))
      checkScopeExit(Made, nullptr, Made->getArg(0), *Result.Context);
    return;
  }
  const auto *Divide = Result.Nodes.getNodeAs<Expr>("divide");
  if (NeverRuns(Divide))
    return;
  if (const auto *Operator = dyn_cast<CXXOperatorCallExpr>(Divide)) {
    if (Operator->getNumArgs() == 2)
      checkScopeExit(Divide, Operator->getArg(0), Operator->getArg(1),
                     *Result.Context);
  } else if (const auto *Binary = dyn_cast<BinaryOperator>(Divide)) {
    checkScopeExit(Divide, Binary->getLHS(), Binary->getRHS(),
                   *Result.Context);
  } else if (const CMemberCall Named = memberCallOf(Divide);
             Named && Named->getNumArgs() == 1) {
    checkScopeExit(Divide, Named->getImplicitObjectArgument(),
                   Named->getArg(0), *Result.Context);
  }
}

/// The first parent of \p Node that is not an implicit or wrapping
/// expression around it.
static DynTypedNode outerParent(DynTypedNode Node, ASTContext &Context) {
  for (;;) {
    const auto Parents = instantiatedParents(Node, Context);
    if (Parents.empty())
      return {};
    const DynTypedNode &Parent = Parents[0];
    const auto *E = Parent.get<Expr>();
    if (E && (isa<ExprWithCleanups, MaterializeTemporaryExpr,
                  CXXBindTemporaryExpr, ImplicitCastExpr, ParenExpr,
                  OpaqueValueExpr>(E) ||
              (isa<CXXConstructExpr>(E) &&
               !isa<CXXTemporaryObjectExpr>(E) &&
               cast<CXXConstructExpr>(E)->getNumArgs() == 1))) {
      Node = Parent;
      continue;
    }
    // Also the last of a comma, `(fg_Prepare(), fg_AsyncDestroy(...))`, and
    // either value of a conditional, `bChoose ? fg_AsyncDestroy(A) :
    // fg_AsyncDestroy(B)`, which is where the value goes.
    const auto *Child = Node.get<Expr>();
    if (const auto *Comma = dyn_cast_or_null<BinaryOperator>(E);
        Comma && Comma->getOpcode() == BO_Comma && Child &&
        Comma->getRHS()->IgnoreParens() == Child->IgnoreParens()) {
      Node = Parent;
      continue;
    }
    if (const auto *Conditional = dyn_cast_or_null<ConditionalOperator>(E);
        Conditional && Child && Conditional->getCond() != Child) {
      Node = Parent;
      continue;
    }
    return Parent;
  }
}

/// The function or lambda \p Node is in.
static const FunctionDecl *enclosingFunction(DynTypedNode Node,
                                             ASTContext &Context) {
  for (;;) {
    const auto Parents = instantiatedParents(Node, Context);
    if (Parents.empty())
      return nullptr;
    Node = Parents[0];
    if (const auto *Lambda = Node.get<LambdaExpr>())
      return Lambda->getCallOperator();
    // A block's code is its own place, of no function (round 350).
    if (Node.get<BlockDecl>())
      return nullptr;
    if (const auto *Function = Node.get<FunctionDecl>())
      return Function;
  }
}

/// Whether \p Move, a move of the result of `fg_AsyncDestroy`, is what a
/// `co_await` awaits, directly or through `f_Wrap()`.
static bool isAwaitedCleanup(const Expr *Move, ASTContext &Context) {
  DynTypedNode Node = DynTypedNode::create(*Move);
  for (;;) {
    const auto Parents = instantiatedParents(Node, Context);
    if (Parents.empty())
      return false;
    const DynTypedNode &Parent = Parents[0];
    // Also parenthesized, `co_await (fg_Move(Cleanup))`.
    auto Same = [&](const Expr *Operand) {
      const auto *Child = Node.get<Expr>();
      return Operand && Child &&
             Child->IgnoreParens() == Operand->IgnoreParens();
    };
    if (const auto *Await = Parent.get<CoroutineSuspendExpr>())
      return Same(Await->getOperand()) || Same(Await->getCommonExpr());
    const auto *E = Parent.get<Expr>();
    if (!E)
      return false;
    // Only wrappers of the moved result, and calls of `f_Wrap()` on it.
    if (const auto *Member = dyn_cast<MemberExpr>(E)) {
      if (!Member->getMemberDecl()->getIdentifier() ||
          identifierTextOf(Member->getMemberDecl()) != "f_Wrap")
        return false;
    } else if (const CMemberCall Call = memberCallOf(E);
               Call && Call->isExplicitObject()) {
      // With an explicit object, the call is above the object itself.
      if (!Call->getMethodDecl()->getIdentifier() ||
          identifierTextOf(Call->getMethodDecl()) != "f_Wrap" ||
          !Same(Call->getImplicitObjectArgument()))
        return false;
    } else if (!isa<ImplicitCastExpr, ParenExpr, MaterializeTemporaryExpr,
                    CXXBindTemporaryExpr, ExprWithCleanups,
                    CXXMemberCallExpr, OpaqueValueExpr>(E) &&
               !(isa<CXXConstructExpr>(E) &&
                 cast<CXXConstructExpr>(E)->getNumArgs() == 1)) {
      return false;
    }
    Node = Parent;
  }
}

const AsyncDestroyCheck::CFunctionIndex &
AsyncDestroyCheck::indexOf(const FunctionDecl *Function) {
  auto [It, Inserted] = Indices.try_emplace(Function);
  if (!Inserted)
    return It->second;
  CFunctionIndex &Index = It->second;
  // Each statement once (forEachStmtOnce), also what a co_return shares
  // between its operand and its promise call.
  forEachStmtOnce(Function->getBody(), [&](const Stmt *S) {
    if (const auto *Declaration = dyn_cast<DeclStmt>(S))
      for (const Decl *D : Declaration->decls())
        if (const auto *Local = dyn_cast<VarDecl>(D)) {
          if (Local->getType()->isReferenceType() && Local->getInit())
            Index.References.push_back(Local);
          // Also one pointed later, `CCleanup *pCleanup; pCleanup = ...`.
          else if (Local->getType()->isPointerType())
            Index.Pointers.push_back(Local);
        }
    if (const auto *Ref = dyn_cast<DeclRefExpr>(S))
      Index.Named.insert(Ref->getDecl());
    return EWalk::Descend;
  });
  return Index;
}

/// The function type \p Call calls: of the function it names, else of what
/// it calls through, a pointer, a reference or a pointer to a member
/// function; null where it can't be told.
static QualType calledTypeOf(const CallExpr *Call) {
  if (const auto *Callee =
          dyn_cast_or_null<FunctionDecl>(Call->getCalleeDecl()))
    return Callee->getType();
  const Expr *Callee = Call->getCallee();
  if (!Callee)
    return QualType();
  // Of a pointer to a member function, `(_Object.*_pRun)()`, the type of the
  // member.
  if (Callee->getType()->isSpecificPlaceholderType(BuiltinType::BoundMember))
    return Expr::findBoundMemberType(Callee);
  if (const auto *Pointer = Callee->getType()->getAs<PointerType>())
    return Pointer->getPointeeType();
  return Callee->getType().getNonReferenceType();
}

/// Whether what has the function type \p Called lets it throw, by its
/// exception specification: no specification that says it can't, also one
/// that isn't worked out yet; what can't be told can.
static bool mayThrow(QualType Called) {
  const auto *Prototype =
      Called.isNull() ? nullptr : Called->getAs<FunctionProtoType>();
  return !Prototype ||
         isUnresolvedExceptionSpec(Prototype->getExceptionSpecType()) ||
         !Prototype->isNothrow();
}

/// Whether \p S, a statement of a coroutine's flow, can end its frame
/// there, which destroys its locals in the reverse order of their
/// declarations and with them the guard of `fg_AsyncDestroy`, which runs its
/// cleanup: a suspension, where the coroutine can be destroyed, not an await
/// that doesn't suspend (isSuspension), `co_await g_CaptureExceptions`, whose
/// calls are told each as calls; and what can throw (mayThrow), a `throw`, a
/// call, a construction or an allocation that can.
static bool mayEndFrame(const Stmt *S) {
  if (isa<CoroutineSuspendExpr>(S))
    return isSuspension(S);
  if (isa<CXXThrowExpr, CXXNewExpr>(S))
    return true;
  if (const auto *Call = dyn_cast<CallExpr>(S))
    return !Call->getBuiltinCallee() && mayThrow(calledTypeOf(Call));
  if (const auto *Construct = dyn_cast<CXXConstructExpr>(S))
    return !Construct->getConstructor()->isTrivial() &&
           mayThrow(Construct->getConstructor()->getType());
  return false;
}

namespace {
/// How the guard of `fg_AsyncDestroy` is finished before its end
/// (finishingAt): run early, `co_await fg_Move(Cleanup)`, which runs the
/// cleanup there with what it reads then, as its end would; or cleared,
/// `Cleanup.f_Clear()`, after which it runs nothing.
enum class EFinish { Run, Clear };
} // namespace

/// Where the guard of `fg_AsyncDestroy` is run early or cancelled by the
/// name \p Named of it or of a reference to it, as it is evaluated: moved,
/// `co_await fg_Move(Cleanup)`, cast to an rvalue reference, or the object
/// of a member function called, `Cleanup.f_Clear()`: that move, cast or
/// call; null where it isn't. \p Kind, when given, is set to how (EFinish):
/// a move or a cast runs it, a member function clears it.
static const Stmt *finishingAt(const DeclRefExpr *Named, ASTContext &Context,
                               EFinish *Kind = nullptr) {
  DynTypedNode Node = DynTypedNode::create(*Named);
  for (int Depth = 0; Depth < 16; ++Depth) {
    const auto Parents = instantiatedParents(Node, Context);
    if (Parents.empty())
      return nullptr;
    const DynTypedNode &Parent = Parents[0];
    if (Parent.get<ImplicitCastExpr>() || Parent.get<ParenExpr>()) {
      Node = Parent;
      continue;
    }
    if (Kind)
      *Kind = EFinish::Run;
    if (const auto *Move = Parent.get<CallExpr>();
        Move && Move->getNumArgs() == 1 && isMoveFunction(calleeName(Move)))
      return Move;
    if (const auto *Cast = Parent.get<ExplicitCastExpr>();
        Cast && Cast->getTypeAsWritten()->isRValueReferenceType())
      return Cast;
    if (const auto *Member = Parent.get<MemberExpr>()) {
      if (Kind)
        *Kind = EFinish::Clear;
      const auto Outer = instantiatedParents(Parent, Context);
      const auto *Called =
          Outer.empty() ? nullptr : Outer[0].get<CXXMemberCallExpr>();
      return Called ? static_cast<const Stmt *>(Called) : Member;
    }
    return nullptr;
  }
  return nullptr;
}

/// Where the guard whose names are \p Aliases is run early or cleared in
/// \p Function (finishingAt), each with how (EFinish): by a name of it or of
/// a reference to it, and the calls in it of a local closure that captures
/// it by reference, each way through each body of which finishes it, which
/// run it where one of those runs it.
static llvm::DenseMap<const Stmt *, EFinish>
guardFinishing(const FunctionDecl *Function,
               llvm::ArrayRef<const VarDecl *> Aliases, ASTContext &Context) {
  CFlowCache &Cache = sharedFlowCache();
  const Stmt *Body = Function->getBody();
  // A run where one place both runs and clears it.
  auto Add = [](llvm::DenseMap<const Stmt *, EFinish> &To, const Stmt *At,
                EFinish Kind) {
    auto [It, Inserted] = To.try_emplace(At, Kind);
    if (!Inserted && Kind == EFinish::Run)
      It->second = EFinish::Run;
  };
  // Where the guard is finished in \p Owner's body \p In, by a name of it or
  // of a reference to it.
  auto FinishingIn = [&](const Decl *Owner, const Stmt *In) {
    llvm::DenseMap<const Stmt *, EFinish> Finishing;
    for (const VarDecl *Alias : Aliases)
      for (const DeclRefExpr *Named : Cache.namesIn(Owner, In, Alias, Context)) {
        EFinish Kind = EFinish::Run;
        if (const Stmt *At = finishingAt(Named, Context, &Kind))
          Add(Finishing, At, Kind);
      }
    return Finishing;
  };
  llvm::DenseMap<const Stmt *, EFinish> Finishing = FinishingIn(Function, Body);
  forEachRunning(Function, Body, Body, Context, [&](const Stmt *S) {
    const auto *Closure = dyn_cast<LambdaExpr>(S);
    if (!Closure ||
        llvm::none_of(Closure->captures(), [&](const LambdaCapture &Capture) {
          return Capture.capturesVariable() &&
                 Capture.getCaptureKind() == LCK_ByRef &&
                 llvm::is_contained(Aliases, Capture.getCapturedVar());
        }))
      return;
    const llvm::SmallVector<const CXXMethodDecl *, 2> Bodies =
        runningOperators(Closure);
    EFinish Kind = EFinish::Clear;
    if (Bodies.empty() ||
        !llvm::all_of(Bodies, [&](const CXXMethodDecl *Operator) {
          const llvm::DenseMap<const Stmt *, EFinish> Inside =
              FinishingIn(Operator, Operator->getBody());
          for (const auto &[At, Each] : Inside)
            if (Each == EFinish::Run)
              Kind = EFinish::Run;
          return !Inside.empty() &&
                 passesOnEachWay(
                     Operator, Operator->getBody(),
                     [&](const CFlowEvent &Event) {
                       return Event.Kind == EEvent::Statement &&
                              Inside.contains(Event.Statement);
                     },
                     Context);
        }))
      return;
    for (const CClosureSite &Site :
         Cache.closureUses(Function, Body, Closure, Context).Calls)
      if (Site.Owner == Function && Site.Use.Parent)
        Add(Finishing, Site.Use.Parent, Kind);
  });
  return Finishing;
}

/// Reports where a pointer that the cleanup \p Callable of an async destroy
/// named \p Name captures by reference, and whose pointee the cleanup uses
/// when it runs, is pointed at a local of \p Function declared after the
/// guard \p Guard, which is destroyed before the guard runs the cleanup. The
/// pointer is each slot a by-reference capture designates (designatedSlots),
/// past local references; what it holds where the cleanup can run is asked
/// of the slot analysis (localSlotDefinitionsReaching), which tells every
/// definition of
/// it, an assignment, also through what designates it, a swap, an exchange, a
/// setter or a local closure that assigns it where it runs: each definition
/// that points it at such a local, made where the guard isn't finished on
/// each way, that reaches where the cleanup can run, the end of the guard or
/// where the frame can end before it (mayEndFrame), past no definition that
/// points it elsewhere and no place that finishes the guard: a name of it or
/// of one of \p Aliases moved, cast to an rvalue reference or called a member
/// function of (finishingAt), also in a local closure called, each way
/// through whose body does that (passesOnEachWay). Unless what it is pointed
/// at is alive where the cleanup keeps it (Rule K, reportLifetime).
static void checkRetargets(MalterlibCheck &Check, const Expr *Callable,
                           const FunctionDecl *Function, const VarDecl *Guard,
                           llvm::ArrayRef<const VarDecl *> Aliases,
                           StringRef Name, ASTContext &Context) {
  const LambdaExpr *Cleanup = Callable ? cleanupLambdaOf(Callable) : nullptr;
  const Stmt *Body = Function->getBody();
  if (!Cleanup || !Body)
    return;
  CFlowCache &Cache = sharedFlowCache();
  const llvm::SmallVector<const CXXMethodDecl *, 2> Operators =
      runningOperators(Cleanup);
  // Whether a body of the cleanup that runs uses what \p Captured points to
  // (storageUsesOf), not only the pointer, `pValue = nullptr`, where a way
  // from its start passes no name of it that only gives it another value,
  // `pValue = &g_Value; co_return *pValue;`.
  auto PointeeUsed = [&](const VarDecl *Captured) {
    return llvm::any_of(Operators, [&](const CXXMethodDecl *Operator) {
      const Stmt *Code = Operator->getBody();
      if (!Code)
        return false;
      const llvm::ArrayRef<const DeclRefExpr *> Names =
          Cache.namesIn(Operator, Code, Captured, Context);
      llvm::DenseSet<const Stmt *> Replaced;
      for (const DeclRefExpr *Named : Names) {
        const CStorageUses Uses = storageUsesOf(Named, 0, Context);
        if (Uses.bWritten && !Uses.bRead)
          Replaced.insert(Named);
      }
      return llvm::any_of(Names, [&](const DeclRefExpr *Named) {
        return !storageUsesOf(Named, 1, Context).none() &&
               (Replaced.empty() ||
                !passesOnEachWay(
                    Operator, Code,
                    [&](const CFlowEvent &Event) {
                      return Event.Kind == EEvent::Statement &&
                             Replaced.contains(Event.Statement);
                    },
                    Context, Named));
      });
    });
  };
  llvm::SmallVector<const VarDecl *, 4> Pointers;
  for (const auto [Capture, Init] :
       llvm::zip(Cleanup->captures(), captureInitsOf(Cleanup))) {
    const auto *Captured = capturedVariableOf(Capture);
    if (!Captured || !Init || Capture.getCaptureKind() != LCK_ByRef ||
        !Captured->getType().getNonReferenceType()->isPointerType() ||
        !PointeeUsed(Captured))
      continue;
    for (const CSlot &Slot : designatedSlots(Init, Context))
      if (Slot.Path.empty() && !Slot.Element &&
          Slot.Variable->getType()->isPointerType() &&
          !llvm::is_contained(Pointers, Slot.Variable))
        Pointers.push_back(Slot.Variable);
  }
  if (Pointers.empty())
    return;
  // Run early or cleared alike: either way the cleanup no longer runs where
  // the later local is gone.
  const llvm::DenseMap<const Stmt *, EFinish> Finishing =
      guardFinishing(Function, Aliases, Context);
  const SourceManager &SM = Context.getSourceManager();
  // The local declared after the guard that what \p Definition gives the
  // pointer points to (pointedAtRootsOf): a local or a parameter held by
  // value, also a temporary a local reference extends, as that local, or
  // the local owner what an owner owns is reached through, not past what it
  // only refers to; of several, the one declared last. None of what can't be
  // told.
  llvm::DenseMap<const Expr *, const VarDecl *> Lates;
  auto LateOf = [&](const CSlotDefinition &Definition) -> const VarDecl * {
    const Expr *Value = Definition.Value.Value;
    if (!Definition.Known || !Value ||
        Definition.Value.Kind == CSlotValue::EKind::Given)
      return nullptr;
    auto [It, Inserted] = Lates.try_emplace(Value, nullptr);
    if (!Inserted)
      return It->second;
    const VarDecl *Latest = nullptr;
    for (const CStorageRoot &Root : pointedAtRootsOf(Value, Context).Roots) {
      if (Root.Kind != ERootKind::Frame &&
          !(Root.Kind == ERootKind::Owned && !Root.bPastBorrowed))
        continue;
      const auto *Pointee = dyn_cast_or_null<VarDecl>(Root.Variable);
      if (Pointee && Pointee->hasLocalStorage() &&
          SM.isBeforeInTranslationUnit(Guard->getLocation(),
                                       Pointee->getLocation()) &&
          (!Latest || SM.isBeforeInTranslationUnit(Latest->getLocation(),
                                                   Pointee->getLocation())))
        Latest = Pointee;
    }
    return Lates[Value] = Latest;
  };
  auto GuardEnds = [&](const CFlowEvent &Event) {
    return Event.Variable == Guard &&
           (Event.Kind == EEvent::AutomaticDestructor ||
            Event.Kind == EEvent::LifetimeEnds);
  };
  for (const VarDecl *Pointer : Pointers) {
    const auto Found = localSlotDefinitionsReaching(
        Function, CSlot{Pointer, {}, false},
        [&](const CSlotDefinition &Definition) {
          return Definition.Known && !LateOf(Definition);
        },
        [&](const CFlowEvent &Event) {
          return GuardEnds(Event) || (Event.Kind == EEvent::Statement &&
                                      Finishing.contains(Event.Statement));
        },
        [&](const CFlowEvent &Event) {
          return GuardEnds(Event) ||
                 (Event.Kind == EEvent::Statement &&
                  !Finishing.contains(Event.Statement) &&
                  mayEndFrame(Event.Statement));
        },
        Context);
    if (!Found)
      continue;
    for (const CSlotDefinitionAt &Each : *Found) {
      const VarDecl *Late = LateOf(Each.Definition);
      const Stmt *At = Each.Target
                           ? keptDerivationOf(Each.Target, {}, Context)
                           : Each.Element;
      if (!Late || !At)
        continue;
      CLifetimeUse Retarget;
      Retarget.Use = Each.Definition.Value.Value;
      Retarget.Used = EUsed::Pointee;
      Retarget.KeptIn.Kind = CKeptAt::EKind::Capture;
      Retarget.KeptIn.Closure = Cleanup;
      auto Arguments = [&](const MalterlibDiagnostic &Diag) {
        Diag << Pointer << Name << Late;
      };
      reportLifetime(Check, Retarget, Context,
                     {reportLocation(At->getBeginLoc(), SM),
                      "%0, which the cleanup of '%1' uses, is pointed at %2, "
                      "which is destroyed before the cleanup runs; point it "
                      "at what is declared before the result of '%1'",
                      Arguments});
    }
  }
}

void AsyncDestroyCheck::checkAsyncDestroy(const CallExpr *Call,
                                          ASTContext &Context) {
  const SourceManager &SM = Context.getSourceManager();
  DynTypedNode Parent = outerParent(DynTypedNode::create(*Call), Context);
  const auto *Await = Parent.get<CoroutineSuspendExpr>();
  const CAsyncDestroyFunction Destroy = asyncDestroyOf(functionCalledBy(Call));
  if (!Destroy)
    return;
  // Of one declared to return a future that gives the awaiter, the future is
  // awaited first, `co_await co_await Launches.f_Init()`: the awaiter is
  // where that await goes.
  if (Destroy.Future && Await) {
    Parent = outerParent(DynTypedNode::create(*Await), Context);
    Await = Parent.get<CoroutineSuspendExpr>();
  }
  const StringRef Name = Destroy.Name;
  // The callable the guard runs when the scope ends.
  const Expr *Callable = Destroy.cleanupOf(Call);

  // A function that returns the awaiter leaves the awaiting to its caller,
  // also through a local it is kept in that is only returned, `auto Awaiter
  // = fg_AsyncDestroyByValue(...); return Awaiter;`.
  auto OnlyReturned = [&](const VarDecl *Local) {
    const FunctionDecl *Function =
        enclosingFunction(DynTypedNode::create(*Call), Context);
    if (!Local || !Local->hasLocalStorage() ||
        Local->getType()->isReferenceType() || !Function ||
        !Function->getBody())
      return false;
    bool Returns = false;
    for (const auto &Nodes : matchEach<DeclRefExpr>(
             declRefExpr(to(varDecl(equalsNode(Local)))).bind("use"),
             *Function->getBody(), Context)) {
      DynTypedNode Node =
          DynTypedNode::create(*Nodes.getNodeAs<DeclRefExpr>("use"));
      for (int Depth = 0;; ++Depth) {
        const auto Parents = instantiatedParents(Node, Context);
        if (Parents.empty() || Depth > 8)
          return false;
        if (Parents[0].get<ReturnStmt>()) {
          Returns = true;
          break;
        }
        const auto *Move = Parents[0].get<CallExpr>();
        if (!Parents[0].get<ImplicitCastExpr>() &&
            !Parents[0].get<ParenExpr>() &&
            !Parents[0].get<CXXConstructExpr>() &&
            !Parents[0].get<MaterializeTemporaryExpr>() &&
            !(Move && Move->getNumArgs() == 1 &&
              (isMoveFunction(calleeName(Move)))))
          return false;
        Node = Parents[0];
      }
    }
    return Returns;
  };
  const bool Returned = Parent.get<ReturnStmt>() || Parent.get<CoreturnStmt>() ||
                        OnlyReturned(Parent.get<VarDecl>());
  // An awaiter that refers to the function it is given until it is awaited,
  // like the `TCAsyncDestroyAwaiter<FDestroy &, FDestroy>` of
  // `fg_AsyncDestroy`, unlike `fg_AsyncDestroyByValue`, which keeps a copy, is
  // returned as it is, not converted to one that keeps a copy: a temporary or
  // a local of the function that returns it is gone by then.
  const auto *Awaiter = dyn_cast_or_null<ClassTemplateSpecializationDecl>(
      Call->getType()->getAsCXXRecordDecl());
  const FunctionDecl *Returning =
      Returned ? enclosingFunction(DynTypedNode::create(*Call), Context)
               : nullptr;
  // What the awaiter refers to until it is awaited, when its type says it
  // refers to something: the cleanup, and of one declared so, also what its
  // guard reads when the scope ends.
  llvm::SmallVector<const Expr *, 2> HeldUntilAwaited;
  if (Callable)
    HeldUntilAwaited.push_back(Callable);
  if (Destroy.Declared && !Destroy.Future)
    for (const unsigned iArgument : Destroy.ReadAtScopeEnd)
      if (iArgument < Call->getNumArgs())
        HeldUntilAwaited.push_back(Call->getArg(iArgument));
  bool Gone = false;
  if (Returning && Awaiter &&
      Awaiter->getTemplateArgs().size() >= 1 &&
      Awaiter->getTemplateArgs()[0].getKind() == TemplateArgument::Type &&
      Awaiter->getTemplateArgs()[0].getAsType()->isReferenceType() &&
      (Context.hasSameUnqualifiedType(Returning->getReturnType(),
                                      Call->getType()) ||
       // Or the value of the future a coroutine returns, `co_return
       // fg_AsyncDestroy(Cleanup)` of a `TCFuture<CAwaiter>`.
       (!futureValueType(Returning->getReturnType()).isNull() &&
        Context.hasSameUnqualifiedType(
            futureValueType(Returning->getReturnType()), Call->getType()))))
  for (const Expr *Held : HeldUntilAwaited) {
    const Expr *Callable = Held;
    const Expr *Value = Callable->IgnoreParenImpCasts();
    // Moved, `fg_Move(Cleanup)`, it is still the local.
    for (int Depth = 0; Depth < 4; ++Depth) {
      const auto *Move = dyn_cast<CallExpr>(Value);
      if (!Move || Move->getNumArgs() != 1 ||
          (!isMoveFunction(calleeName(Move)) &&
           !isForwardFunction(calleeName(Move))))
        break;
      Value = Move->getArg(0)->IgnoreParenImpCasts();
    }
    if (isa<MaterializeTemporaryExpr, LambdaExpr, CXXBindTemporaryExpr>(
            Value) ||
        isa<MaterializeTemporaryExpr>(Callable->IgnoreParens()))
      Gone = true;
    else {
      // Also through a local reference to it, `auto &Alias = Cleanup`, or
      // an unchanged local pointer to it, `*pCleanup` with `auto *pCleanup =
      // &Cleanup`, and either value of a conditional, `bChoose ? Cleanup :
      // Other`.
      // Each value once, also one that a chain of conditionals reaches in
      // many ways, `auto &r1 = bChoose ? r0 : r0`, which would take
      // exponential time.
      llvm::SmallPtrSet<const Expr *, 16> Followed;
      TCRecursive<void(const Expr *, int)> Follow = [&](const Expr *Value,
                                                          int Level) {
        const VarDecl *Local = nullptr;
        for (int Depth = 0; Depth < 64 && Value; ++Depth) {
          Value = Value->IgnoreParenImpCasts();
          if (!Followed.insert(Value).second)
            return;
          if (const auto *Cleanups = dyn_cast<ExprWithCleanups>(Value))
            Value = Cleanups->getSubExpr()->IgnoreParenImpCasts();
          // The last of a comma, `(fg_Prepare(), Cleanup)`, and what the
          // address of a dereference is, `*&Cleanup`.
          if (const auto *Comma = dyn_cast<BinaryOperator>(Value);
              Comma && Comma->getOpcode() == BO_Comma) {
            Value = Comma->getRHS();
            continue;
          }
          if (const auto *Deref = dyn_cast<UnaryOperator>(Value);
              Deref && Deref->getOpcode() == UO_Deref)
            if (const auto *Address = dyn_cast<UnaryOperator>(
                    Deref->getSubExpr()->IgnoreParenImpCasts());
                Address && Address->getOpcode() == UO_AddrOf) {
              Value = Address->getSubExpr();
              continue;
            }
          // Also cast to a reference to it, `static_cast<decltype(Cleanup)
          // &&>(Cleanup)`, which is it.
          while (const auto *Cast = dyn_cast<ExplicitCastExpr>(Value)) {
            if (!Cast->isGLValue())
              break;
            Value = Cast->getSubExpr()->IgnoreParenImpCasts();
          }
          // A temporary that a local reference extends, `auto &&fCleanup =
          // []() -> TCFuture<void> { ... }`, goes with the local.
          if (Depth > 0 &&
              isa<MaterializeTemporaryExpr, LambdaExpr, CXXBindTemporaryExpr>(
                  Value)) {
            Gone = true;
            break;
          }
          if (const auto *Conditional = dyn_cast<ConditionalOperator>(Value)) {
            // Only the one a constant condition chooses, `true ? g_fCleanup :
            // fCleanup`.
            bool Chosen = false;
            if (!Conditional->getCond()->isValueDependent() &&
                foldsCondition(Conditional->getCond(), Chosen, Context)) {
              Value = Chosen ? Conditional->getTrueExpr()
                             : Conditional->getFalseExpr();
              continue;
            }
            // Deeper than is looked into, it can be gone.
            if (Level >= 256) {
              Gone = true;
              return;
            }
            for (const Expr *Arm : keptArms(Conditional))
              Follow(Arm, Level + 1);
            return;
          }
          if (const auto *Deref = dyn_cast<UnaryOperator>(Value);
              Deref && Deref->getOpcode() == UO_Deref) {
            const auto *Pointer = dyn_cast<DeclRefExpr>(
                Deref->getSubExpr()->IgnoreParenImpCasts());
            const auto *PointerLocal =
                Pointer ? dyn_cast<VarDecl>(Pointer->getDecl()) : nullptr;
            const auto *Address =
                PointerLocal && PointerLocal->hasLocalStorage() &&
                        !isa<ParmVarDecl>(PointerLocal) &&
                        PointerLocal->getInit() &&
                        !isChangedVariable(PointerLocal)
                    ? dyn_cast<UnaryOperator>(
                          PointerLocal->getInit()->IgnoreParenImpCasts())
                    : nullptr;
            Local = nullptr;
            Value = Address && Address->getOpcode() == UO_AddrOf
                        ? Address->getSubExpr()
                        : nullptr;
            continue;
          }
          const auto *Ref = dyn_cast<DeclRefExpr>(Value);
          Local = Ref ? dyn_cast<VarDecl>(Ref->getDecl()) : nullptr;
          if (!Local || !Local->hasLocalStorage() || isa<ParmVarDecl>(Local) ||
              !Local->getType()->isReferenceType() || !Local->getInit())
            break;
          Value = Local->getInit();
          Local = nullptr;
        }
        if (Local && Local->hasLocalStorage() &&
            !Local->getType()->isReferenceType())
          Gone = true;
      };
      Follow(Value, 0);
    }
  }
  if (Gone) {
    const SourceLocation Loc = reportLocation(Call->getBeginLoc(), SM);
    if (Loc.isValid())
      diag(Loc, "'%0' refers to its cleanup function until it is co_awaited, "
                "but the function it is returned from destroys that first; "
                "use fg_AsyncDestroyByValue")
          << Name;
  } else if (Returned) {
    // The cleanup function is checked below.
  } else if (!Await) {
    const SourceLocation Loc = reportLocation(Call->getBeginLoc(), SM);
    if (Loc.isValid())
      diag(Loc, "'%0' schedules the cleanup when it is co_awaited; co_await "
                "it and keep the result in a named variable")
          << Name;
  } else {
    // What the guard reads when the scope ends is a local of the function
    // that awaits it (N2).
    if (Destroy.Declared && !Destroy.ReadAtScopeEnd.empty())
      if (const FunctionDecl *Function =
              enclosingFunction(DynTypedNode::create(*Call), Context))
        checkHeldArguments(Call, Destroy, Function, Context);
    // The cleanup runs when the result goes out of scope, so a temporary
    // runs it at the end of the statement.
    const DynTypedNode AwaitNode = DynTypedNode::create(*Await);
    DynTypedNode Holder = outerParent(AwaitNode, Context);
    // Either branch of a conditional that initializes it, like `auto
    // Cleanup = bLeft ? co_await fg_AsyncDestroy(Left) : co_await
    // fg_AsyncDestroy(Right)`.
    // Also the last of a comma, `auto Cleanup = (fg_Prepare(), co_await
    // fg_AsyncDestroy(...))`.
    for (DynTypedNode Branch = AwaitNode;;) {
      const auto *Conditional = Holder.get<AbstractConditionalOperator>();
      const auto *Comma = Holder.get<BinaryOperator>();
      const Expr *Inner = Branch.get<Expr>();
      if (!(Conditional && Conditional->getCond() != Inner) &&
          !(Comma && Comma->getOpcode() == BO_Comma && Inner &&
            Comma->getRHS()->IgnoreParens() == Inner->IgnoreParens()))
        break;
      Branch = Holder;
      Holder = outerParent(Holder, Context);
    }
    // An element of a local array or aggregate it initializes, like
    // `CAsyncDestroy Guards[] = {co_await fg_AsyncDestroy(...)}`, also with
    // parentheses, `CHolder Holder(co_await fg_AsyncDestroy(...))`, which
    // lives as long as it.
    for (int Depth = 0; Depth < 8 && (Holder.get<InitListExpr>() ||
                                      Holder.get<CXXParenListInitExpr>());
         ++Depth)
      Holder = outerParent(Holder, Context);
    const auto *Variable = Holder.get<VarDecl>();
    if (!Variable || !Variable->hasLocalStorage()) {
      const SourceLocation Loc = reportLocation(Await->getBeginLoc(), SM);
      if (Loc.isValid())
        diag(Loc, "the result of co_awaiting '%0' is not kept in a named "
                  "variable, so the cleanup runs at the end of the statement "
                  "instead of at the end of the scope")
            << Name;
    } else if (const FunctionDecl *Function =
                   enclosingFunction(DynTypedNode::create(*Call), Context);
               Function && Function->getBody()) {
      // Moving the result elsewhere runs the cleanup after the locals it
      // refers to are gone.
      // Also forwarded, swapped or exchanged, or cast to an rvalue, like
      // `static_cast<CCleanup &&>(Cleanup)`.
      const auto MovingFunction = hasIdentifierName([] {
        const CVocabulary &Names = vocabulary();
        std::vector<std::string> Moving;
        for (const CNameList *List :
             {&Names.MoveOrForwardFunctions, &Names.SwapFunctions,
              &Names.ExchangeFunctions})
          llvm::append_range(Moving, lastNamesOf(List->names()));
        return Moving;
      }());
      // Also through local references to it, `auto &Alias = Cleanup`, also
      // of references to those, and either of a conditional, `auto &Alias =
      // bChoose ? Cleanup : Other`.
      const CFunctionIndex &Index = indexOf(Function);
      const llvm::SmallVector<const VarDecl *, 8> &References = Index.References;
      VariableSet Aliases{Variable};
      // From each variable to those that are made of it, each found once,
      // also in an order of declarations that is the opposite of how they
      // are made of each other.
      llvm::DenseMap<const VarDecl *, llvm::SmallVector<const VarDecl *, 2>>
          MadeOf;
      auto Spread = [&](const VariableSet &Seeds, VariableSet &Found) {
        llvm::SmallVector<const VarDecl *, 8> Worklist(Seeds.begin(),
                                                       Seeds.end());
        while (!Worklist.empty())
          for (const VarDecl *Made : MadeOf.lookup(Worklist.pop_back_val()))
            if (Found.insert(Made).second)
              Worklist.push_back(Made);
      };
      for (const VarDecl *Reference : References)
        for (const Expr *Init : alternativesOf(Reference->getInit()))
          if (const auto *Ref = dyn_cast<DeclRefExpr>(Init))
            if (const auto *Initial = dyn_cast<VarDecl>(Ref->getDecl()))
              MadeOf[Initial].push_back(Reference);
      Spread(VariableSet{Variable}, Aliases);
      // And through a pointer to it, `fg_Move(*pCleanup)` with `auto
      // *pCleanup = &Cleanup`, also a copy of one, `auto *pCopy = pCleanup`.
      // Also one pointed at it after, `pCleanup = &Cleanup`.
      const llvm::SmallVector<const VarDecl *, 8> &PointerLocals =
          Index.Pointers;
      llvm::DenseMap<const VarDecl *, llvm::SmallVector<const Expr *, 2>>
          PointerValues;
      for (const VarDecl *Pointer : PointerLocals)
        if (Pointer->getInit())
          PointerValues[Pointer].push_back(Pointer->getInit());
      if (!PointerLocals.empty()) {
        const VariableSet IsPointerLocal(PointerLocals.begin(),
                                         PointerLocals.end());
        TCRecursive<void(const Stmt *)> Assigned = [&](const Stmt *S) {
          if (!S)
            return;
          if (const auto *Assign = dyn_cast<BinaryOperator>(S);
              Assign && Assign->getOpcode() == BO_Assign)
            if (const auto *Target = dyn_cast<DeclRefExpr>(
                    Assign->getLHS()->IgnoreParenImpCasts()))
              if (const auto *Pointer = dyn_cast<VarDecl>(Target->getDecl());
                  Pointer && IsPointerLocal.contains(Pointer))
                PointerValues[Pointer].push_back(Assign->getRHS());
          for (const Stmt *Child : keptChildren(S))
            Assigned(Child);
        };
        Assigned(Function->getBody());
      }
      // A pointer to it, or one given another such pointer.
      VariableSet PointerAliases;
      MadeOf.clear();
      for (const VarDecl *Pointer : PointerLocals)
        for (const Expr *Value : PointerValues.lookup(Pointer)) {
          const Expr *Init = Value->IgnoreParenImpCasts();
          bool Addressed = false;
          if (const auto *Address = dyn_cast<UnaryOperator>(Init);
              Address && Address->getOpcode() == UO_AddrOf) {
            Init = Address->getSubExpr()->IgnoreParenImpCasts();
            Addressed = true;
          }
          const auto *Target = dyn_cast<DeclRefExpr>(Init);
          const auto *Of =
              Target ? dyn_cast<VarDecl>(Target->getDecl()) : nullptr;
          if (!Of)
            continue;
          if (!Addressed)
            MadeOf[Of].push_back(Pointer);
          else if (Aliases.contains(Of))
            PointerAliases.insert(Pointer);
        }
      Spread(VariableSet(PointerAliases), PointerAliases);
      // Whether what has type \p Type is the guard or holds it, by value, as
      // a member, also of a member, or a base, or an element of an array.
      const QualType GuardType = Await->getType()
                                     .getNonReferenceType()
                                     .getCanonicalType()
                                     .getUnqualifiedType();
      // Each type once, as many members can have the same type, which would
      // take a time that grows exponentially with how deep they nest. One that
      // is being decided, which a type can't hold by value, holds none.
      llvm::DenseMap<const Type *, bool> Holds;
      TCRecursive<bool(QualType)> HoldsGuard = [&](QualType Type) {
        Type = QualType(Type->getBaseElementTypeUnsafe(), 0)
                   .getCanonicalType()
                   .getUnqualifiedType();
        if (Type == GuardType)
          return true;
        const CXXRecordDecl *Record = Type->getAsCXXRecordDecl();
        if (!Record || !Record->hasDefinition())
          return false;
        if (auto [It, Inserted] = Holds.try_emplace(Type.getTypePtr(), false);
            !Inserted)
          return It->second;
        Record = Record->getDefinition();
        const bool Held =
            llvm::any_of(Record->fields(),
                         [&](const FieldDecl *Field) {
                           return !Field->getType()->isReferenceType() &&
                                  HoldsGuard(Field->getType());
                         }) ||
            llvm::any_of(Record->bases(), [&](const CXXBaseSpecifier &Base) {
              return HoldsGuard(Base.getType());
            });
        Holds[Type.getTypePtr()] = Held;
        return Held;
      };
      // Also an element of an array of guards, `fg_Move(Guards[0])`.
      const auto IsGuard = ignoringParenImpCasts(
          anyOf(declRefExpr(to(varDecl(isOneOf(Aliases)))),
                arraySubscriptExpr(hasBase(ignoringParenImpCasts(
                    declRefExpr(to(varDecl(isOneOf(Aliases))))))),
                // Or a member of an aggregate that holds it,
                // `fg_Move(Holder.m_Guard)`, not another one beside it,
                // `fg_Move(Holder.m_Result)`.
                memberExpr(hasObjectExpression(ignoringParenImpCasts(
                               declRefExpr(to(varDecl(isOneOf(Aliases)))))),
                           satisfies([&](const Expr *Member) {
                             return HoldsGuard(Member->getType());
                           })),
                unaryOperator(hasOperatorName("*"),
                              hasUnaryOperand(ignoringParenImpCasts(declRefExpr(
                                  to(varDecl(isOneOf(PointerAliases)))))))));
      // Also either of a conditional, `fg_Move(bChoose ? Cleanup : Other)`.
      const StatementMatcher Guard = expr(IsGuard);
      const auto IsVariable = expr(satisfies([&](const Expr *E) {
        return llvm::any_of(alternativesOf(E), [&](const Expr *Alternative) {
          return !match(Guard, *Alternative, Context).empty();
        });
      }));
      // Only when it is named after it is made, which most results aren't.
      const bool Named =
          llvm::any_of(Aliases,
                       [&](const VarDecl *Alias) {
                         return Index.Named.contains(Alias);
                       }) ||
          llvm::any_of(PointerAliases, [&](const VarDecl *Alias) {
            return Index.Named.contains(Alias);
          });
      const auto Moves =
          !Named
              ? llvm::SmallVector<BoundNodes, 4>()
              : matchEach<Expr>(
                    expr(
                        anyOf(
                            callExpr(anyOf(callee(functionDecl(MovingFunction)),
                                           callee(unresolvedLookupExpr(
                                               hasAnyDeclaration(
                                                   ast_matchers::namedDecl(
                                                       MovingFunction))))),
                                     hasAnyArgument(IsVariable)),
                            explicitCastExpr(hasSourceExpression(IsVariable))),
                        unless(isInUnevaluatedContext()))
                        .bind("move"),
                    *Function->getBody(), Context);
      for (const auto &Move : Moves) {
        // `co_await fg_Move(Cleanup)` runs the cleanup early, on purpose, and
        // so does `co_await fg_Move(Cleanup).f_Wrap()`. Awaiting something
        // the cleanup is passed to does not.
        const auto *MoveExpr = Move.getNodeAs<Expr>("move");
        // Also a cast to an rvalue reference awaited, `co_await
        // static_cast<CGuard &&>(Cleanup)`.
        if (const auto *Cast = dyn_cast<ExplicitCastExpr>(MoveExpr);
            Cast && (!Cast->getTypeAsWritten()->isRValueReferenceType() ||
                     isAwaitedCleanup(Cast, Context)))
          continue;
        // Bound to a local reference, `auto &&Alias = fg_Move(Cleanup)`,
        // which moves nothing.
        {
          DynTypedNode Node = DynTypedNode::create(*MoveExpr);
          bool Bound = false;
          for (int Depth = 0; Depth < 8; ++Depth) {
            const auto Parents = instantiatedParents(Node, Context);
            if (Parents.empty())
              break;
            if (const auto *Alias = Parents[0].get<VarDecl>()) {
              Bound = Alias->getType()->isReferenceType();
              break;
            }
            if (!Parents[0].get<ImplicitCastExpr>() &&
                !Parents[0].get<ParenExpr>() &&
                !Parents[0].get<ExprWithCleanups>() &&
                !Parents[0].get<MaterializeTemporaryExpr>())
              break;
            Node = Parents[0];
          }
          if (Bound)
            continue;
        }
        // Forwarded as an lvalue, `fg_Forward<CGuard &>(Cleanup)`, moves
        // nothing.
        if (const auto *Forward = dyn_cast<CallExpr>(MoveExpr);
            Forward && (isForwardFunction(calleeName(Forward))) &&
            Forward->isLValue())
          continue;
        // Also forwarded as an rvalue, `co_await fg_Forward<CGuard>(Cleanup)`,
        // which is the same.
        if (const auto *MoveCall = dyn_cast<CallExpr>(MoveExpr);
            MoveCall &&
            (isMoveFunction(calleeName(MoveCall)) ||
             ((isForwardFunction(calleeName(MoveCall))) &&
              MoveCall->isXValue())) &&
            isAwaitedCleanup(MoveCall, Context))
          continue;
        const SourceLocation Loc = reportLocation(MoveExpr->getBeginLoc(), SM);
        if (Loc.isValid())
          diag(Loc, "the result of '%0' is moved, so the cleanup can run "
                    "after the locals it refers to are gone; keep it in "
                    "its variable")
              << Name;
      }
      // Returning the result moves it implicitly.
      const auto Returns =
          !Named ? llvm::SmallVector<BoundNodes, 4>()
                 : matchEach<Stmt>(
                       stmt(anyOf(returnStmt(), coreturnStmt())).bind("return"),
                       *Function->getBody(), Context);
      for (const auto &Return : Returns) {
        const Stmt *S = Return.getNodeAs<Stmt>("return");
        const Expr *Value = nullptr;
        if (const auto *Plain = dyn_cast<ReturnStmt>(S))
          Value = Plain->getRetValue();
        else
          Value = cast<CoreturnStmt>(S)->getOperand();
        const auto *Ref =
            Value ? dyn_cast<DeclRefExpr>(skipWrappers(Value)) : nullptr;
        if (!Ref || Ref->getDecl() != Variable)
          continue;
        const SourceLocation Loc = reportLocation(Ref->getBeginLoc(), SM);
        if (Loc.isValid())
          diag(Loc, "the result of '%0' is returned, so the cleanup can run "
                    "after the locals it refers to are gone; keep it in "
                    "its variable")
              << Name;
      }
      // A pointer the cleanup reads, pointed later at a local that is
      // destroyed before it runs.
      checkRetargets(*this, Callable, Function, Variable,
                     llvm::SmallVector<const VarDecl *, 4>(Aliases.begin(),
                                                           Aliases.end()),
                     Name, Context);
      // A local the guard reads when the scope ends, replaced while it lives
      // (N1).
      if (Destroy.Declared &&
          (!Destroy.ReadAtScopeEnd.empty() || Destroy.Object))
        checkReplacements(Call, Destroy, Function, Variable,
                          llvm::SmallVector<const VarDecl *, 4>(
                              Aliases.begin(), Aliases.end()),
                          Context);
    }
  }

  // Also one a factory makes, `fg_AsyncDestroy(fMakeCleanup())`.
  if (Callable) {
    if (const LambdaExpr *Cleanup = cleanupLambdaOf(Callable)) {
      // Of a cleanup written in a return of a function declared so, what its
      // captures designate of that function: what it reads at scope end, or
      // the rest of its frame (wrapperCaptures).
      std::optional<CWrapperCaptures> Wrapper;
      if (Returning && lambdaWrittenIn(Callable) == Cleanup)
        if (const CAsyncDestroyFunction Declared = asyncDestroyOf(Returning);
            Declared.Declared)
          Wrapper = wrapperCaptures(Cleanup, Returning, Declared);
      // What its call operator is instantiated as, of a generic one.
      const CXXMethodDecl *Pattern = Cleanup->getCallOperator();
      for (const FunctionDecl *Operator :
           sharedInstantiationIndex().bodiesOf(Pattern, Context)) {
        std::optional<InstantiationScope> Scope;
        if (Operator != Pattern)
          Scope.emplace(*this, Operator);
        checkCleanup(Cleanup, Operator, Name, Context,
                     Wrapper ? &*Wrapper : nullptr);
      }
    }
  }
}

namespace {

// Of ofThis: what is returned, whether as a pointer, and its AST.
using COfThisKey = std::tuple<const Expr *, unsigned, const ASTContext *>;
static bool ofThisUncached(const COfThisKey &Key);

/// Whether \p Value, which a member function returns, is of its object,
/// `this`, also through members, `&m_Value`, and the arrays in it, `m_Data`,
/// as a pointer to it when \p Pointer, or what another getter of the object
/// gives so, `return fp_GetStr();`. Each once for each way it is met at:
/// getters that each return the one before more than once would be looked
/// at again through each path to them; one that returns itself isn't by
/// that while it is told, and one whose recursion doesn't settle is.
static bool ofThis(const Expr *Value, bool Pointer, const ASTContext &Context) {
  if (!Value)
    return false;
  struct COfThis {
    TCSummaries<COfThisKey, bool> Decided{&ofThisUncached, false, true};
  };
  return astCache<COfThis>(Context).Decided.get(
      {Value, Pointer ? 1u : 0u, &Context});
}

static bool ofThisUncached(const COfThisKey &Key) {
  const Expr *Value = std::get<0>(Key);
  const bool Pointer = std::get<1>(Key) != 0;
  const ASTContext &Context = *std::get<2>(Key);
  Value = Value->IgnoreParens();
  // Not a pointer it holds, `return m_pValue;`, which points
  // elsewhere.
  if (const auto *Cast = dyn_cast<CastExpr>(Value)) {
    switch (Cast->getCastKind()) {
    case CK_ArrayToPointerDecay:
      return Pointer && ofThis(Cast->getSubExpr(), false, Context);
    case CK_NoOp:
    case CK_DerivedToBase:
    case CK_UncheckedDerivedToBase:
      return ofThis(Cast->getSubExpr(), Pointer, Context);
    default:
      return false;
    }
  }
  if (isa<CXXThisExpr>(Value))
    return Pointer;
  // Also what another getter of the object gives, `return fp_GetStr();`,
  // also of an object in it, `return m_Imp.f_GetStr();`, but not a
  // virtual one, which an override can replace.
  if (const CMemberCall Forwarded = memberCallOf(Value);
      Forwarded && Forwarded->getMethodDecl() &&
      Forwarded->getImplicitObjectArgument() && Forwarded->memberExpr() &&
      ofThis(Forwarded->getImplicitObjectArgument(),
             Forwarded->memberExpr()->isArrow(), Context) &&
      !Forwarded->getMethodDecl()->isVirtual() &&
      (Pointer ? Forwarded->getType()->isPointerType()
               : Forwarded->isGLValue()))
    return llvm::any_of(
        returnedValues(Forwarded->getMethodDecl()),
        [&](const Expr *Inner) { return ofThis(Inner, Pointer, Context); });
  if (const auto *Address = dyn_cast<UnaryOperator>(Value);
      Address && Pointer && Address->getOpcode() == UO_AddrOf)
    return ofThis(Address->getSubExpr(), false, Context);
  if (const auto *Deref = dyn_cast<UnaryOperator>(Value);
      Deref && !Pointer && Deref->getOpcode() == UO_Deref)
    return ofThis(Deref->getSubExpr(), true, Context);
  if (const auto *Member = dyn_cast<MemberExpr>(Value); Member && !Pointer)
    return ofThis(Member->getBase(), Member->isArrow(), Context);
  if (const auto *Subscript = dyn_cast<ArraySubscriptExpr>(Value);
      Subscript && !Pointer)
    return ofThis(Subscript->getBase(), true, Context);
  if (const auto *Conditional = dyn_cast<AbstractConditionalOperator>(Value))
    return llvm::any_of(keptArms(Conditional), [&](const Expr *Arm) {
      return ofThis(Arm, Pointer, Context);
    });
  return false;
}

/// What refers to the storage of the variables a cleanup captures by
/// reference: the captured variables, references bound to them or to their
/// members and elements, like `auto &Sub = Captured.m_Value`, and pointers to
/// them, like `auto *pCaptured = &Captured` and copies of such pointers. What
/// a captured pointer points to is not in the captured storage, so neither
/// `auto *pCopy = pCaptured` nor `auto &Pointee = *pCaptured` refers to it.
///
/// A pointer the cleanup captures by copy that points to what is gone after
/// its first suspension, as what it captures by reference is (captureAlive),
/// the address of a local, `[pValue = &Value]`, or a copy of a local pointer
/// to one, `[pValue]`, points into the storage from the start.
///
/// References can't be rebound, so they are found once. Pointers can be
/// assigned, so whether one points into the storage is followed along the
/// control flow, in a bit per pointer that may.
class CleanupStorage : public OncePerTypeVisitor<CleanupStorage> {
public:
  /// Of \p Wrapper, the captures that designate what its function reads at
  /// scope end are the storage, whatever their life; those that designate
  /// the rest of its frame are reported at the capture instead.
  explicit CleanupStorage(
      const LambdaExpr *Cleanup,
      const AsyncDestroyCheck::CWrapperCaptures *Wrapper = nullptr) {
    for (const LambdaCapture &Capture : Cleanup->captures()) {
      if (!Capture.capturesVariable())
        continue;
      const ValueDecl *Captured = Capture.getCapturedVar();
      const bool ByReference = Capture.getCaptureKind() == LCK_ByRef;
      if (Wrapper && Wrapper->Frame.contains(Captured))
        continue;
      const bool Read = Wrapper && Wrapper->Read.count(Captured);
      // What it refers to: by reference, the variable; a copied pointer,
      // what it points to (captureRoots).
      if ((!ByReference && !Captured->getType()->isPointerType()) ||
          (!Read && captureAlive(Cleanup, Capture,
                                 Cleanup->getCallOperator()->getASTContext(),
                                 /*EachUse=*/false)))
        continue;
      if (ByReference) {
        Storage.insert(Captured);
      } else if (Pointers.try_emplace(Captured, Pointers.size()).second) {
        Copied.insert(Captured);
        Initial.push_back(Pointers.find(Captured)->second);
      }
    }
  }

  bool empty() const { return Storage.empty() && Initial.empty(); }

  /// The pointers that may point into the storage, by their bits.
  llvm::DenseMap<const ValueDecl *, unsigned> Pointers;
  /// The pointers the cleanup captures by copy that point into the storage
  /// where it starts, and their bits.
  llvm::SmallPtrSet<const ValueDecl *, 2> Copied;
  llvm::SmallVector<unsigned, 2> Initial;
  /// The captured variables and the references bound into them. A reference
  /// bound through a pointer, like `auto &Value = *pValue`, is added when the
  /// control flow reaches it with the pointer pointing into the storage.
  llvm::SmallPtrSet<const ValueDecl *, 8> Storage;
  /// The references that may be bound into the storage.
  llvm::SmallPtrSet<const ValueDecl *, 8> MaybeStorage;

  // Pointers that are initialized or assigned to point into the storage at
  // some point, and references that may be bound into it, in source order.
  bool VisitVarDecl(VarDecl *Variable) {
    if (!Variable->getInit())
      return true;
    const Expr *Init = withoutCleanups(Variable->getInit());
    if (Variable->getType()->isReferenceType() && isInStorage(Init, nullptr))
      MaybeStorage.insert(Variable);
    else if (Variable->getType()->isPointerType() &&
             pointsIntoStorage(Init, nullptr))
      Pointers.try_emplace(Variable, Pointers.size());
    return true;
  }

  /// Adds the references \p Declaration binds into the storage, with the
  /// pointers that point into it in \p Bits.
  void bindReferences(const DeclStmt *Declaration,
                      const llvm::BitVector &Bits) {
    for (const Decl *D : Declaration->decls()) {
      const auto *Variable = dyn_cast<VarDecl>(D);
      if (Variable && MaybeStorage.contains(Variable) &&
          isInStorage(withoutCleanups(Variable->getInit()), &Bits))
        Storage.insert(Variable);
    }
  }
  bool VisitBinaryOperator(BinaryOperator *Binary) {
    if (pointsIntoStorage(Binary->getRHS(), nullptr))
      for (const DeclRefExpr *Ref : assignedPointers(Binary))
        Pointers.try_emplace(aliasedPointer(Ref->getDecl()), Pointers.size());
    return true;
  }

  /// The local pointers \p Binary can assign, if it is an assignment of
  /// them: one, or either of a conditional, `(bFirst ? pFirst : pSecond) =
  /// ...`, which assigns only one of them.
  static llvm::SmallVector<const DeclRefExpr *, 2>
  assignedPointers(const BinaryOperator *Binary) {
    llvm::SmallVector<const DeclRefExpr *, 2> Pointers;
    if (Binary->getOpcode() != BO_Assign)
      return Pointers;
    for (const DeclRefExpr *Ref : assignedVariables(Binary->getLHS()))
      if (const auto *Variable =
              dyn_cast<VarDecl>(aliasedPointer(Ref->getDecl()));
          Variable && Variable->getType()->isPointerType())
        Pointers.push_back(Ref);
    return Pointers;
  }

  /// The local pointer that \p Declaration is, also through references to
  /// it, `int *&pAlias = pValue`, which can't be rebound.
  static const ValueDecl *aliasedPointer(const ValueDecl *Declaration) {
    for (int Depth = 0; Depth < 8; ++Depth) {
      const auto *Variable = dyn_cast_or_null<VarDecl>(Declaration);
      if (!Variable || !Variable->getType()->isReferenceType() ||
          !Variable->getType()->getPointeeType()->isPointerType() ||
          !Variable->getInit())
        break;
      const auto *Bound =
          dyn_cast<DeclRefExpr>(Variable->getInit()->IgnoreParenImpCasts());
      if (!Bound)
        break;
      Declaration = Bound->getDecl();
    }
    return Declaration;
  }

  static const Expr *withoutCleanups(const Expr *E) {
    if (const auto *Cleanups = dyn_cast<ExprWithCleanups>(E))
      return Cleanups->getSubExpr();
    return E;
  }

  /// Whether the object \p E designates is in the storage. \p Bits says
  /// which pointers point into the storage, or null for any that may.
  bool isInStorage(const Expr *E, const llvm::BitVector *Bits) const {
    if (stackNearlyExhausted())
      return withStack([&] { return isInStorage(E, Bits); });
    E = E->IgnoreParens();
    if (const auto *Cast = dyn_cast<CastExpr>(E);
        Cast && (Cast->getCastKind() == CK_NoOp ||
                 Cast->getCastKind() == CK_DerivedToBase ||
                 Cast->getCastKind() == CK_UncheckedDerivedToBase ||
                 Cast->getCastKind() == CK_LValueBitCast))
      return isInStorage(Cast->getSubExpr(), Bits);
    if (const auto *Ref = dyn_cast<DeclRefExpr>(E))
      return Storage.contains(Ref->getDecl()) ||
             (!Bits && MaybeStorage.contains(Ref->getDecl()));
    if (const auto *Member = dyn_cast<MemberExpr>(E))
      return Member->isArrow() ? pointsIntoStorage(Member->getBase(), Bits)
                               : isInStorage(Member->getBase(), Bits);
    // Binding a reference to `fg_Move(Captured)` doesn't move the object.
    if (const auto *Call = dyn_cast<CallExpr>(E);
        Call && Call->getNumArgs() == 1 &&
        asCallTo(Call, vocabulary().MoveOrForwardFunctions.names()))
      return isInStorage(Call->getArg(0), Bits);
    if (const auto *Unary = dyn_cast<UnaryOperator>(E);
        Unary && Unary->getOpcode() == UO_Deref)
      return pointsIntoStorage(Unary->getSubExpr(), Bits);
    if (const auto *Subscript = dyn_cast<ArraySubscriptExpr>(E))
      return pointsIntoStorage(Subscript->getBase(), Bits);
    // Either arm of `bChoose ? Value : Local`.
    if (const auto *Conditional = dyn_cast<AbstractConditionalOperator>(E))
      return llvm::any_of(keptArms(Conditional), [&](const Expr *Arm) {
        return isInStorage(Arm, Bits);
      });
    // What overloaded operators give, like `Captured[0]` or `*Captured` of a
    // container or an optional, is taken to be in the object.
    if (const auto *Call = dyn_cast<CXXOperatorCallExpr>(E);
        Call && Call->getNumArgs() >= 1 &&
        (Call->getOperator() == OO_Subscript ||
         Call->getOperator() == OO_Star || Call->getOperator() == OO_Arrow))
      return isInStorage(Call->getArg(0), Bits);
    // Also what a getter gives by reference, `Name.f_Get()`.
    if (const CMemberCall Call = memberCallOf(E))
      return getsFromStorage(Call, Bits);
    return false;
  }

  /// Whether the visible member function \p Call calls can give back what is
  /// in its object, `char const *f_GetStr() const { return m_Data; }` or
  /// `CValue const &f_Get() const { return m_Value; }`, on any of its
  /// returns, when \p Call is of what is in the storage.
  bool getsFromStorage(CMemberCall Call, const llvm::BitVector *Bits) const {
    const CXXMethodDecl *Method = Call->getMethodDecl();
    const auto *Callee =
        Call->memberExpr();
    if (!Method || !Callee || Method->isExplicitObjectMemberFunction())
      return false;
    // Of its object, `this`, also through members, `&m_Value`, and the arrays
    // in it, `m_Data` (ofThis).
    auto OfThis = [&](const Expr *Value, bool Pointer) {
      return ofThis(Value, Pointer, Method->getASTContext());
    };
    const QualType Returned = Method->getReturnType();
    const bool Pointer = Returned->isPointerType();
    if (!Pointer && !Returned->isReferenceType())
      return false;
    for (const Expr *Value : returnedValues(Method))
      if (OfThis(Value, Pointer))
        return Callee->isArrow()
                   ? pointsIntoStorage(Call->getImplicitObjectArgument(), Bits)
                   : isInStorage(Call->getImplicitObjectArgument(), Bits);
    return false;
  }

  /// Whether the pointer value \p E points into the storage.
  bool pointsIntoStorage(const Expr *E, const llvm::BitVector *Bits) const {
    if (stackNearlyExhausted())
      return withStack([&] { return pointsIntoStorage(E, Bits); });
    E = withoutCleanups(E)->IgnoreParens();
    if (const auto *Cast = dyn_cast<CastExpr>(E)) {
      switch (Cast->getCastKind()) {
      case CK_ArrayToPointerDecay:
        return isInStorage(Cast->getSubExpr(), Bits);
      case CK_LValueToRValue: {
        const auto *Ref =
            dyn_cast<DeclRefExpr>(Cast->getSubExpr()->IgnoreParens());
        if (!Ref)
          return false;
        // Also the value of a pointer it captures by reference, `[&pValue]`,
        // that points to a local of the function it is in, unchanged, `int
        // *pValue = &Value`, which is gone like what it captures.
        if (const auto *Captured = dyn_cast<VarDecl>(Ref->getDecl());
            Captured && Storage.contains(Captured) &&
            Captured->getType()->isPointerType() && Captured->getInit() &&
            !isChangedVariable(Captured))
          if (const Expr *Addressed = addressedBy(
                  withoutCleanups(Captured->getInit())->IgnoreParenImpCasts()))
            if (const auto *Local =
                    dyn_cast<DeclRefExpr>(Addressed->IgnoreParenImpCasts());
                Local && isa<VarDecl>(Local->getDecl()) &&
                cast<VarDecl>(Local->getDecl())->hasLocalStorage() &&
                !cast<VarDecl>(Local->getDecl())->getType()->isReferenceType())
              return true;
        auto It = Pointers.find(aliasedPointer(Ref->getDecl()));
        return It != Pointers.end() && (!Bits || Bits->test(It->second));
      }
      case CK_NoOp:
      case CK_BitCast:
      case CK_DerivedToBase:
      case CK_UncheckedDerivedToBase:
        return pointsIntoStorage(Cast->getSubExpr(), Bits);
      default:
        return false;
      }
    }
    if (const Expr *Addressed = addressedBy(E))
      return isInStorage(Addressed, Bits);
    if (const auto *Call = dyn_cast<CXXOperatorCallExpr>(E);
        Call && Call->getNumArgs() >= 1 && Call->getOperator() == OO_Arrow)
      return isInStorage(Call->getArg(0), Bits);
    // Pointer arithmetic stays in the same object, like `Values + 1`.
    if (const auto *Binary = dyn_cast<BinaryOperator>(E);
        Binary && Binary->isAdditiveOp()) {
      if (Binary->getLHS()->getType()->isPointerType())
        return pointsIntoStorage(Binary->getLHS(), Bits);
      if (Binary->getRHS()->getType()->isPointerType())
        return pointsIntoStorage(Binary->getRHS(), Bits);
    }
    // Either arm of `bFlag ? &Value : &Local`.
    if (const auto *Conditional = dyn_cast<AbstractConditionalOperator>(E))
      return llvm::any_of(keptArms(Conditional), [&](const Expr *Arm) {
        return pointsIntoStorage(Arm, Bits);
      });
    // What a getter gives, `Name.f_GetStr()`, and an argument a function
    // gives back, `fg_Identity(pValue)`.
    if (const CMemberCall Call = memberCallOf(E))
      return getsFromStorage(Call, Bits);
    if (const auto *Call = dyn_cast<CallExpr>(E))
      if (const Expr *Given = returnedArgument(Call))
        return pointsIntoStorage(Given, Bits);
    return false;
  }
};

/// Finds the references to local pointers that assign them, which don't
/// use what they point to.
class AssignedPointerFinder : public OncePerTypeVisitor<AssignedPointerFinder> {
public:
  llvm::SmallPtrSet<const Expr *, 8> Assigned;

  bool VisitBinaryOperator(BinaryOperator *Binary) {
    for (const DeclRefExpr *Ref : CleanupStorage::assignedPointers(Binary))
      Assigned.insert(Ref);
    return true;
  }
};

} // namespace

void AsyncDestroyCheck::checkCleanup(const LambdaExpr *Cleanup,
                                     const FunctionDecl *Function,
                                     StringRef Name, ASTContext &Context,
                                     const CWrapperCaptures *Wrapper) {
  CleanupStorage Storage(Cleanup, Wrapper);
  if (Storage.empty())
    return;
  // In code that runs to completion, the cleanup ends before the coroutine
  // does, while its parameters are there, and before an early await of its
  // guard, while the locals declared before the guard are: those outlive the
  // cleanup, like the reference capture check tells.
  if (inRunsToCompletionContext(Cleanup, Context, /*AfterSwitch=*/true)) {
    const std::optional<RunsToCompletionJoin> Join =
        lambdaJoin(Cleanup, Context, nullptr);
    // What a capture designates, alive until the join (CKeptAt::Joined).
    CKeptAt Joined;
    Joined.Kind = CKeptAt::EKind::Joined;
    Joined.Closure = Cleanup;
    Joined.Join = Join ? &*Join : nullptr;
    Joined.Site = Cleanup;
    const CStorageUse UntilJoin =
        Join ? keptContext(Joined, Context) : CStorageUse{};
    llvm::SmallVector<const ValueDecl *, 8> Outliving;
    for (const LambdaCapture &Capture : Cleanup->captures()) {
      const ValueDecl *Variable =
          Capture.capturesVariable() ? Capture.getCapturedVar() : nullptr;
      if (!Variable || !Storage.Storage.contains(Variable))
        continue;
      const Expr *Init = captureInitOf(Cleanup, Capture);
      if ((isa<ParmVarDecl>(Variable) &&
           outlivesEnclosing(Variable, Cleanup)) ||
          (Join && Init && aliveAtUse(Init, 0, UntilJoin, Context)))
        Outliving.push_back(Variable);
    }
    for (const ValueDecl *Variable : Outliving)
      Storage.Storage.erase(Variable);
    // Nor what a pointer it copies points to, alive until the join.
    if (Join)
      for (const LambdaCapture &Capture : Cleanup->captures()) {
        const ValueDecl *Variable =
            Capture.capturesVariable() ? Capture.getCapturedVar() : nullptr;
        const Expr *Init = Variable && Storage.Copied.contains(Variable)
                               ? captureInitOf(Cleanup, Capture)
                               : nullptr;
        // A level down of the pointer, of a pointer value its pointee.
        if (Init && aliveAtUse(Init, Init->isGLValue() ? 1 : 0, UntilJoin,
                               Context))
          llvm::erase(Storage.Initial, Storage.Pointers.lookup(Variable));
      }
    if (Storage.empty())
      return;
  }
  // A pointer copied from one that is only found later in the source, like in
  // a loop, is found by going over the body until nothing new is.
  for (size_t nFound = SIZE_MAX;
       nFound != Storage.Pointers.size() + Storage.MaybeStorage.size();) {
    nFound = Storage.Pointers.size() + Storage.MaybeStorage.size();
    Storage.TraverseStmt(Function->getBody());
  }
  AssignedPointerFinder Assignments;
  Assignments.TraverseStmt(Function->getBody());

  Stmt *Body = Function->getBody();
  if (!Body)
    return;
  if (auto *CoroutineBody = dyn_cast<CoroutineBodyStmt>(Body))
    Body = CoroutineBody->getBody();
  CFG::BuildOptions Options;
  Options.setAllAlwaysAdd();
  const std::unique_ptr<CFG> Graph =
      buildGraph(Function, Body, Context, Options);
  // Exceptions can reach handlers after a suspension (addExceptionEdges).
  if (Graph)
    addExceptionEdges(*Graph, Context);
  // Not accepted when its control flow can't be built, like through a long
  // chain of conditionals in default arguments that destroy temporaries.
  if (!Graph) {
    const SourceLocation Loc =
        reportLocation(Cleanup->getBeginLoc(), Context.getSourceManager());
    if (Loc.isValid())
      diag(Loc, "the control flow of the cleanup is too complex to analyze, "
                "so whether it uses what is gone when it runs can't be told; "
                "split up what makes it complex");
    return;
  }
  // Blocks that can't run, like `if (false)` branches, don't change the state.
  const llvm::BitVector Reachable = reachableBlocks(*Graph);
  const auto SuspendPoints = suspendPoints(Body);

  // The references are valid until the first suspension of the cleanup, so
  // whatever it needs after it is copied or moved into locals first. Follow
  // the control flow, so a use in a later iteration of a loop that suspends
  // counts too, and so does a pointer assigned to point into the storage
  // after it was declared.
  // Of each pointer, whether it can point into the storage, and whether it
  // can on a path that has suspended, which is what is gone: not one that
  // points elsewhere where it suspends, `if (_bAsync) { pText = &Copy;
  // co_await fg_Work(); }`, merged with one that points into it where it
  // doesn't.
  struct CState {
    bool Suspended = false;
    llvm::BitVector Pointers;
    llvm::BitVector Stale;

    bool operator!=(const CState &Other) const {
      return Suspended != Other.Suspended || Pointers != Other.Pointers ||
             Stale != Other.Stale;
    }
    void merge(const CState &Other) {
      Suspended |= Other.Suspended;
      Pointers |= Other.Pointers;
      Stale |= Other.Stale;
    }
    void set(unsigned Index, bool Into) {
      Pointers[Index] = Into;
      Stale[Index] = Into && Suspended;
    }
  };
  // A lambda copies the pointers it captures when it is made, so each copy
  // has a bit of its own, which a call of the lambda uses.
  llvm::DenseMap<std::pair<const LambdaExpr *, const ValueDecl *>, unsigned>
      LambdaCopies;
  for (const auto &Nodes : matchEach<LambdaExpr>(
           lambdaExpr().bind("lambda"), *Function->getBody(), Context)) {
    const auto *Inner = Nodes.getNodeAs<LambdaExpr>("lambda");
    for (const LambdaCapture &Capture : Inner->captures()) {
      if (!Capture.capturesVariable())
        continue;
      // A copy of a pointer, or an init capture, like `[pValue = &Value]` or
      // `[&Sub = Value.m_Sub]`, which is initialized where the lambda is made.
      const auto *Variable = dyn_cast<VarDecl>(Capture.getCapturedVar());
      const bool InitCapture = Variable && Variable->isInitCapture() &&
                               Variable->getInit() &&
                               (Variable->getType()->isPointerType() ||
                                Variable->getType()->isReferenceType());
      if (InitCapture ||
          (Capture.getCaptureKind() == LCK_ByCopy &&
           Storage.Pointers.count(
               CleanupStorage::aliasedPointer(Capture.getCapturedVar()))))
        LambdaCopies.try_emplace({Inner, Capture.getCapturedVar()},
                                 Storage.Pointers.size() + LambdaCopies.size());
    }
  }
  const unsigned nPointers = Storage.Pointers.size() + LambdaCopies.size();
  auto Empty = [&] {
    return CState{false, llvm::BitVector(nPointers),
                  llvm::BitVector(nPointers)};
  };
  // Also, in \p Thrown, each state an exception thrown in the block carries
  // to each handler dispatch it reaches: before and after each element in the
  // block of that dispatch's own `try` (inDispatchTry), of nested ones that
  // share the block apart.
  using CThrown = llvm::SmallDenseMap<const CFGBlock *, CState, 2>;
  auto Transfer = [&](const CFGBlock *Block, CState State, auto &&OnUse,
                      CThrown *Thrown = nullptr) {
    llvm::SmallVector<const CFGBlock *, 2> Dispatches;
    if (Thrown)
      for (const CFGBlock::AdjacentBlock &Successor : Block->succs())
        if (const CFGBlock *To = Successor.getReachableBlock();
            To && isHandlerDispatch(To))
          Dispatches.push_back(To);
    llvm::SmallVector<const CFGBlock *, 2> Into;
    auto Carry = [&] {
      for (const CFGBlock *Dispatch : Into)
        Thrown->try_emplace(Dispatch, Empty()).first->second.merge(State);
    };
    for (const CFGElement &Element : *Block) {
      const std::optional<CFGStmt> Statement = Element.getAs<CFGStmt>();
      Carry();
      Into.clear();
      for (const CFGBlock *Dispatch : Dispatches)
        if (inDispatchTry(Dispatch, Element, Context))
          Into.push_back(Dispatch);
      Carry();
      if (!Statement)
        continue;
      const Stmt *S = Statement->getStmt();
      // Not one that only names a static member, `Digest.mc_Size`, which
      // doesn't need the object.
      auto NamesStatic = [&](const DeclRefExpr *Ref) {
        DynTypedNode Node = DynTypedNode::create(*Ref);
        for (int Depth = 0; Depth < 8; ++Depth) {
          const auto Parents = instantiatedParents(Node, Context);
          if (Parents.empty())
            return false;
          if (Parents[0].get<ImplicitCastExpr>() ||
              Parents[0].get<ParenExpr>()) {
            Node = Parents[0];
            continue;
          }
          const auto *Member = Parents[0].get<MemberExpr>();
          if (!Member)
            return false;
          const ValueDecl *Named = Member->getMemberDecl();
          const auto *Method = dyn_cast<CXXMethodDecl>(Named);
          return (isa<VarDecl>(Named) &&
                  cast<VarDecl>(Named)->isStaticDataMember()) ||
                 (Method && Method->isStatic()) || isa<EnumConstantDecl>(Named);
        }
        return false;
      };
      if (const auto *Ref = dyn_cast<DeclRefExpr>(S);
          Ref && State.Suspended && !NamesStatic(Ref)) {
        auto It = Storage.Pointers.find(
            CleanupStorage::aliasedPointer(Ref->getDecl()));
        if (Storage.Storage.contains(Ref->getDecl()) ||
            (It != Storage.Pointers.end() && State.Stale.test(It->second) &&
             !Assignments.Assigned.contains(Ref)))
          OnUse(Ref->getBeginLoc(), Ref->getDecl(), Ref);
      }
      // A lambda that captures the storage by reference and is called after
      // the suspension, like `fRead()` or `fRead.operator()()` with `auto
      // fRead = [&Value] { ... }`, uses it then, also through the local
      // lambdas it captures, which it can call, `[&fRead] { return fRead();
      // }`.
      llvm::SmallPtrSet<const LambdaExpr *, 4> Checked;
      TCRecursive<void(const LambdaExpr *)> CheckInvoked =
          [&](const LambdaExpr *Invoked) {
            if (!Invoked || !Checked.insert(Invoked).second)
              return;
            const auto CaptureInits = captureInitsOf(Invoked);
            auto Init = CaptureInits.begin();
            for (const LambdaCapture &Capture : Invoked->captures()) {
              const Expr *CaptureInit = *Init++;
              if (!Capture.capturesVariable())
                continue;
              auto Copy =
                  LambdaCopies.find({Invoked, Capture.getCapturedVar()});
              const auto *Variable =
                  dyn_cast<VarDecl>(Capture.getCapturedVar());
              if (Variable && Variable->isInitCapture()) {
                if (Copy != LambdaCopies.end() &&
                    State.Stale.test(Copy->second))
                  OnUse(Capture.getLocation(), Variable, nullptr);
                continue;
              }
              if (Variable && Variable->hasLocalStorage() &&
                  Variable->getInit())
                CheckInvoked(dyn_cast<LambdaExpr>(
                    CleanupStorage::withoutCleanups(Variable->getInit())
                        ->IgnoreParenImpCasts()));
              const auto *Captured = dyn_cast_or_null<DeclRefExpr>(
                  CaptureInit ? CaptureInit->IgnoreParenImpCasts() : nullptr);
              if (!Captured)
                continue;
              // A reference to the storage, a copy of a pointer into it, or a
              // reference to such a pointer, which points where it does now:
              // used where the lambda's body uses what it captures, in the
              // context there (reportLifetime).
              auto Pointer = Storage.Pointers.find(
                  CleanupStorage::aliasedPointer(Captured->getDecl()));
              if ((Capture.getCaptureKind() == LCK_ByRef &&
                   (Storage.Storage.contains(Captured->getDecl()) ||
                    (Pointer != Storage.Pointers.end() &&
                     State.Stale.test(Pointer->second)))) ||
                  (Copy != LambdaCopies.end() &&
                   State.Stale.test(Copy->second)))
                forEachStmtOnce(Invoked->getBody(), [&](const Stmt *Each) {
                  if (const auto *Ref = dyn_cast<DeclRefExpr>(Each);
                      Ref && Ref->getDecl() == Capture.getCapturedVar())
                    OnUse(Captured->getBeginLoc(), Captured->getDecl(), Ref);
                  return EWalk::Descend;
                });
            }
          };
      if (const auto *Call = dyn_cast<CallExpr>(S); Call && State.Suspended)
        CheckInvoked(calledLambda(Call));
      // What a call or subscript after the suspension uses that is evaluated
      // before it, the object of a member function, `Value.f_Read(co_await
      // fg_Work())`, what is given by reference or pointed to by a pointer
      // given, `fg_Read(&Value, co_await fg_Work())`, and the array or
      // pointer indexed, `Values[(co_await fg_Work(), 0)]`.
      if (State.Suspended) {
        llvm::SmallVector<const Expr *, 4> Early;
        llvm::SmallVector<const DeclRefExpr *, 2> EarlyPointers;
        if (const CMemberCall Member = memberCallOf(S))
          Early.push_back(Member->getImplicitObjectArgument());
        else if (const auto *Subscript = dyn_cast<ArraySubscriptExpr>(S))
          Early.push_back(Subscript->getBase());
        // Also of a constructor, `CRead{Value, co_await fg_Work()}`, and
        // through a pointer to a function.
        const auto *Call = dyn_cast<CallExpr>(S);
        const auto *Construct = dyn_cast<CXXConstructExpr>(S);
        if (Call || Construct) {
          const auto *Called = cast<Expr>(S);
          const unsigned nArguments =
              Call ? Call->getNumArgs() : Construct->getNumArgs();
          auto ArgumentAt = [&](unsigned iArgument) {
            return Call ? Call->getArg(iArgument)
                        : Construct->getArg(iArgument);
          };
          const auto *Method =
              Call ? dyn_cast_or_null<CXXMethodDecl>(Call->getDirectCallee())
                   : nullptr;
          if (isa_and_nonnull<CXXOperatorCallExpr>(Call) && Method &&
              !Method->isExplicitObjectMemberFunction() && nArguments >= 1)
            Early.push_back(Call->getArg(0));
          for (unsigned iArgument = 0; iArgument < nArguments; ++iArgument) {
            const std::optional<QualType> Parameter =
                argumentParameterType(Called, iArgument);
            if (!Parameter)
              continue;
            const QualType Type = *Parameter;
            const Expr *Argument = ArgumentAt(iArgument);
            if (Type->isReferenceType()) {
              Early.push_back(Argument);
              continue;
            }
            if (!Type->isPointerType())
              continue;
            // Also cast, `static_cast<int const *>(&Value)`.
            Argument = Argument->IgnoreParenCasts();
            if (const Expr *Addressed = addressedBy(Argument))
              Early.push_back(Addressed);
            else if (const auto *Ref = dyn_cast<DeclRefExpr>(Argument))
              EarlyPointers.push_back(Ref);
          }
        }
        // A pointer is read before, and what it points to used after.
        for (const DeclRefExpr *Ref : EarlyPointers) {
          auto It = Storage.Pointers.find(
              CleanupStorage::aliasedPointer(Ref->getDecl()));
          if (It != Storage.Pointers.end() && State.Stale.test(It->second) &&
              !Assignments.Assigned.contains(Ref))
            OnUse(Ref->getBeginLoc(), Ref->getDecl(), Ref);
        }
        // Also each that a conditional can choose, `_bFirst ? First :
        // Second`, or the one a constant condition chooses.
        llvm::SmallVector<const Expr *, 8> Used(Early.begin(), Early.end());
        for (size_t Index = 0; Index < Used.size() && Index < 256; ++Index) {
          const Expr *E = Used[Index];
          if (!E)
            continue;
          // Also through what a pointer to it points to, `(&Value)[0]` or
          // `(*pValue)`.
          E = E->IgnoreParenImpCasts();
          for (int Depth = 0; Depth < 16; ++Depth)
            if (const auto *Member = dyn_cast<MemberExpr>(E);
                Member && !Member->isArrow())
              E = Member->getBase()->IgnoreParenImpCasts();
            else if (const auto *Unary = dyn_cast<UnaryOperator>(E);
                     Unary && (Unary->getOpcode() == UO_Deref ||
                               Unary->getOpcode() == UO_AddrOf))
              E = Unary->getSubExpr()->IgnoreParenImpCasts();
            else if (const auto *Subscript = dyn_cast<ArraySubscriptExpr>(E))
              E = Subscript->getBase()->IgnoreParenImpCasts();
            else
              break;
          if (const auto *Member = dyn_cast<MemberExpr>(E))
            E = Member->getBase()->IgnoreParenImpCasts();
          if (const auto *Conditional =
                  dyn_cast<AbstractConditionalOperator>(E)) {
            const auto *Binary = dyn_cast<BinaryConditionalOperator>(E);
            const Expr *True =
                Binary ? Binary->getCommon() : Conditional->getTrueExpr();
            bool Chosen = false;
            if (!Conditional->getCond()->isValueDependent() &&
                foldsCondition(Conditional->getCond(), Chosen, Context))
              Used.push_back(Chosen ? True : Conditional->getFalseExpr());
            else
              Used.append({True, Conditional->getFalseExpr()});
            continue;
          }
          const auto *Ref = dyn_cast<DeclRefExpr>(E);
          if (!Ref)
            continue;
          auto It = Storage.Pointers.find(
              CleanupStorage::aliasedPointer(Ref->getDecl()));
          if (Storage.Storage.contains(Ref->getDecl()) ||
              (It != Storage.Pointers.end() && State.Stale.test(It->second) &&
               !Assignments.Assigned.contains(Ref)))
            OnUse(Ref->getBeginLoc(), Ref->getDecl(), Ref);
        }
      }
      if (const auto *Made = dyn_cast<LambdaExpr>(S)) {
        for (const auto &[Key, Index] : LambdaCopies) {
          if (Key.first != Made)
            continue;
          const auto *Variable = dyn_cast<VarDecl>(Key.second);
          if (Variable && Variable->isInitCapture()) {
            State.set(Index,
                      Variable->getType()->isReferenceType()
                          ? Storage.isInStorage(CleanupStorage::withoutCleanups(
                                                    Variable->getInit()),
                                                &State.Pointers)
                          : Storage.pointsIntoStorage(Variable->getInit(),
                                                      &State.Pointers));
          } else {
            // A copy is gone where what it copies is.
            const unsigned Copied = Storage.Pointers.lookup(
                CleanupStorage::aliasedPointer(Key.second));
            State.Pointers[Index] = State.Pointers.test(Copied);
            State.Stale[Index] = State.Stale.test(Copied);
          }
        }
      }
      if (const auto *Declaration = dyn_cast<DeclStmt>(S)) {
        // A reference bound points where it is bound, gone if that is.
        const llvm::BitVector Before = State.Pointers;
        Storage.bindReferences(Declaration, State.Pointers);
        for (unsigned Index = 0; Index < nPointers; ++Index)
          if (State.Pointers[Index] != Before[Index])
            State.Stale[Index] = State.Pointers[Index] && State.Suspended;
        for (const Decl *D : Declaration->decls()) {
          const auto *Variable = dyn_cast<VarDecl>(D);
          auto It = Variable ? Storage.Pointers.find(Variable)
                             : Storage.Pointers.end();
          if (It != Storage.Pointers.end())
            State.set(It->second,
                      Variable->getInit() &&
                          Storage.pointsIntoStorage(Variable->getInit(),
                                                    &State.Pointers));
        }
      } else if (const auto *Binary = dyn_cast<BinaryOperator>(S)) {
        // Either of a conditional may be assigned, and keep what it held.
        const llvm::SmallVector<const DeclRefExpr *, 2> Assigned =
            CleanupStorage::assignedPointers(Binary);
        const bool Into =
            !Assigned.empty() &&
            Storage.pointsIntoStorage(Binary->getRHS(), &State.Pointers);
        for (const DeclRefExpr *Ref : Assigned)
          if (auto It = Storage.Pointers.find(
                  CleanupStorage::aliasedPointer(Ref->getDecl()));
              It != Storage.Pointers.end()) {
            // Either of a conditional keeps what it was, also gone.
            const bool Kept = Assigned.size() > 1;
            const bool Stale = Kept && State.Stale[It->second];
            State.set(It->second, Into || (Kept && State.Pointers[It->second]));
            State.Stale[It->second] = State.Stale[It->second] || Stale;
          }
      }
      if (isSuspension(S) || SuspendPoints.contains(S)) {
        State.Suspended = true;
        State.Stale |= State.Pointers;
      }
    }
    Carry();
    return State;
  };
  llvm::DenseMap<const CFGBlock *, CState> StateAtEnd;
  // Of the blocks with a handler after them, the states that exceptions
  // thrown in them carry to each dispatch.
  llvm::DenseMap<std::pair<const CFGBlock *, const CFGBlock *>, CState>
      StateThrown;
  auto Entry = [&](const CFGBlock *Block) {
    CState State = Empty();
    // Where the cleanup starts, the pointers it copies that point into the
    // storage.
    if (Block == &Graph->getEntry())
      for (const unsigned Index : Storage.Initial)
        State.Pointers.set(Index);
    for (const CFGBlock::AdjacentBlock &Predecessor : Block->preds()) {
      if (const CFGBlock *Pred = Predecessor.getReachableBlock()) {
        if (!isHandlerDispatch(Block)) {
          if (auto It = StateAtEnd.find(Pred); It != StateAtEnd.end())
            State.merge(It->second);
        } else if (auto It = StateThrown.find({Pred, Block});
                   It != StateThrown.end())
          State.merge(It->second);
      }
    }
    return State;
  };
  // Bits and references bound into the storage are only ever added, so this
  // ends.
  const llvm::SmallVector<const CFGBlock *, 16> Order = forwardOrder(*Graph);
  for (bool Changed = true; Changed;) {
    const size_t nBound = Storage.Storage.size();
    Changed = false;
    for (const CFGBlock *Block : Order) {
      if (!Reachable.test(Block->getBlockID()))
        continue;
      const bool Throws = llvm::any_of(
          Block->succs(), [](const CFGBlock::AdjacentBlock &Successor) {
            return isHandlerDispatch(Successor.getReachableBlock());
          });
      CThrown Thrown;
      const CState End = Transfer(
          Block, Entry(Block),
          [](SourceLocation, const ValueDecl *, const Expr *) {},
          Throws ? &Thrown : nullptr);
      auto MergeInto = [&](CState &Into, const CState &Value, bool Inserted) {
        CState Merged = Into;
        Merged.merge(Value);
        if (Inserted || Merged != Into) {
          Into = Merged;
          Changed = true;
        }
      };
      {
        auto [It, Inserted] = StateAtEnd.try_emplace(Block, Empty());
        MergeInto(It->second, End, Inserted);
      }
      for (const auto &[Dispatch, Value] : Thrown) {
        auto [It, Inserted] =
            StateThrown.try_emplace({Block, Dispatch}, Empty());
        MergeInto(It->second, Value, Inserted);
      }
    }
    if (Storage.Storage.size() != nBound)
      Changed = true;
  }

  const SourceManager &SM = Context.getSourceManager();
  llvm::SmallPtrSet<const ValueDecl *, 4> Reported;
  for (const CFGBlock *Block : *Graph) {
    if (!Reachable.test(Block->getBlockID()))
      continue;
    Transfer(Block, Entry(Block),
             [&](SourceLocation UseLoc, const ValueDecl *Used,
                 const Expr *Use) {
               // Not where what the use uses is alive by what the cleanup
               // holds there (Rule K, reportLifetime).
               if (Reported.contains(Used))
                 return;
               CLifetimeUse Of;
               Of.Use = Use;
               // What a function declared to return an async destroy
               // declares it reads at scope end, used after the cleanup's
               // first suspension (B3).
               if (const ParmVarDecl *Parameter =
                       Wrapper ? Wrapper->Read.lookup(Used) : nullptr) {
                 auto Arguments = [&](const MalterlibDiagnostic &Diag) {
                   Diag << Parameter << MacroReadAtScopeEnd
                        << writtenFunction(Wrapper->Function);
                 };
                 if (reportLifetime(
                         *this, Of, Context,
                         {reportLocation(UseLoc, SM),
                          "%0 is declared %1, but the cleanup of %2 uses it "
                          "after its first suspension, when what it refers "
                          "to can be gone; use it before the cleanup first "
                          "suspends",
                          Arguments}))
                   Reported.insert(Used);
                 return;
               }
               auto Arguments = [&](const MalterlibDiagnostic &Diag) {
                 Diag << Name << Used;
               };
               if (reportLifetime(
                       *this, Of, Context,
                       {reportLocation(UseLoc, SM),
                        "the cleanup function of '%0' uses %1, "
                        "which it captures by reference, after its first "
                        "suspension, where the reference is gone; copy or "
                        "move it into a local before the suspension",
                        Arguments}))
                 Reported.insert(Used);
             });
  }
}

namespace {

/// Finds calls of member functions named `f_Destroy`.
class DestroyFinder : public OncePerTypeVisitor<DestroyFinder> {
public:
  explicit DestroyFinder(const ASTContext &Context) : Context(Context) {}

  const Expr *Found = nullptr;
  const ASTContext &Context;

  // Not a branch of an `if constexpr` that is discarded, nor one that a
  // constant condition never takes, `if (false)`, unless a jump can reach it.
  bool TraverseIfStmt(IfStmt *If) {
    if (If->isConstexpr() && !If->getCond()->isValueDependent())
      if (const std::optional<Stmt *> Case = nondiscardedCaseOf(If)) {
        return TraverseStmt(If->getInit()) &&
               TraverseStmt(If->getConditionVariableDeclStmt()) &&
               TraverseStmt(If->getCond()) && TraverseStmt(*Case);
      }
    bool Taken = false;
    if (!If->isConstexpr() && !If->isConsteval() &&
        !If->getConditionVariable() && !If->getCond()->isValueDependent() &&
        foldsCondition(If->getCond(), Taken, Context) &&
        !hasJumpTarget(Taken ? If->getElse() : If->getThen()))
      return TraverseStmt(If->getInit()) && TraverseStmt(If->getCond()) &&
             TraverseStmt(Taken ? If->getThen() : If->getElse());
    return RecursiveASTVisitor::TraverseIfStmt(If);
  }

  // Nor what comes after what always leaves, `if constexpr (!c_bNeedsDestroy)
  // return;`, unless a jump can reach it.
  bool TraverseCompoundStmt(CompoundStmt *Compound) {
    bool Left = false;
    for (Stmt *Statement : Compound->body()) {
      if (Left && !hasJumpTarget(Statement))
        continue;
      Left = false;
      if (!TraverseStmt(Statement))
        return false;
      Left = alwaysLeaves(Statement, Context);
    }
    return true;
  }

  // Not what isn't evaluated, `sizeof(Resource.f_Destroy())`.
  bool TraverseUnaryExprOrTypeTraitExpr(UnaryExprOrTypeTraitExpr *) {
    return true;
  }
  bool TraverseCXXNoexceptExpr(CXXNoexceptExpr *) { return true; }
  bool TraverseCXXTypeidExpr(CXXTypeidExpr *Typeid) {
    return !Typeid->isPotentiallyEvaluated() ||
           RecursiveASTVisitor::TraverseCXXTypeidExpr(Typeid);
  }
  // Nor a requirement, `requires { Resource.f_Destroy(); }`, which only
  // tells whether it is well-formed.
  bool TraverseRequiresExpr(RequiresExpr *) { return true; }
  // Nor what is in a type, `decltype(Resource.f_Destroy())`.
  bool TraverseDecltypeTypeLoc(DecltypeTypeLoc, bool = true) { return true; }
  bool TraverseTypeOfExprTypeLoc(TypeOfExprTypeLoc, bool = true) {
    return true;
  }
  // Nor a lambda that is made but not called where it is, whose body runs
  // only when it is called.
  bool TraverseLambdaExpr(LambdaExpr *Lambda) {
    for (Expr *Init : Lambda->capture_inits())
      if (!TraverseStmt(Init))
        return false;
    return true;
  }
  // One that is called runs its body, also held in a local, `fDestroy()`,
  // or called through its call operator by name, `[&] { ... }.operator()()`,
  // each once.
  // Also one a scope exit made in it runs, `auto Inner = g_OnScopeExit / [&]
  // { ... };`, where the scope ends.
  bool TraverseCXXOperatorCallExpr(CXXOperatorCallExpr *Call) {
    if (Call->getOperator() == OO_Call && Call->getNumArgs() >= 1)
      if (!traverseCalled(calledLambda(Call->getArg(0))))
        return false;
    if (Call->getOperator() == OO_Slash && Call->getNumArgs() == 2 &&
        isScopeExitHelper(skipWrappers(Call->getArg(0)), /*AlsoActor=*/false))
      if (!traverseCalled(asLambda(Call->getArg(1))))
        return false;
    return RecursiveASTVisitor::TraverseCXXOperatorCallExpr(Call);
  }
  // Nor the value of a conditional that a constant condition doesn't choose,
  // `t_bOwnCallback ? fg_Move(_Callback).f_Destroy() : TCFuture<int>{}`.
  bool TraverseConditionalOperator(ConditionalOperator *Conditional) {
    bool Taken = false;
    if (!Conditional->getCond()->isValueDependent() &&
        foldsCondition(Conditional->getCond(), Taken, Context))
      return TraverseStmt(Conditional->getCond()) &&
             TraverseStmt(Taken ? Conditional->getTrueExpr()
                                : Conditional->getFalseExpr());
    return RecursiveASTVisitor::TraverseConditionalOperator(Conditional);
  }
  // Also a member function whose body can be seen, `Subscription.
  // f_TryDestroy()` of `fg_Move(m_Callback).f_Destroy();`, but not a virtual
  // one, which an override can replace, nor an `f_Destroy` that returns
  // nothing, which is synchronous whatever it starts, each once.
  bool TraverseCXXMemberCallExpr(CXXMemberCallExpr *Call) {
    return traverseMemberCall(memberCallOf(Call)) &&
           RecursiveASTVisitor::TraverseCXXMemberCallExpr(Call);
  }
  bool traverseMemberCall(CMemberCall Call) {
    if (const CXXMethodDecl *Method = Call->getMethodDecl();
        Method && Method->getOverloadedOperator() == OO_Call &&
        Call->getImplicitObjectArgument())
      if (!traverseCalled(calledLambda(Call->getImplicitObjectArgument())))
        return false;
    if (const CXXMethodDecl *Method = Call->getMethodDecl();
        Method && Method->getOverloadedOperator() == OO_None &&
        !(Method->getIdentifier() && identifierTextOf(Method) == "f_Destroy") &&
        !callsOverride(Call))
      if (!traverseFunction(Method))
        return false;
    return true;
  }
  // Also one `std::invoke` or `fg_CallSafe` calls, `std::invoke([&] { ... })`,
  // and a function
  // whose body can be seen, which tears down what it is given,
  // `fg_DestroySubscription(Resource)` of `return _Resource.f_Destroy();`,
  // also a static member function, `CSubscription::fs_Destroy(Callback)`,
  // each once.
  bool TraverseCallExpr(CallExpr *Call) {
    // A member call with an explicit object, as one with an implicit one.
    if (const CMemberCall Member = memberCallOf(Call);
        Member && !traverseMemberCall(Member))
      return false;
    if (isStdInvoke(Call)) {
      if (!traverseCalled(calledLambda(Call->getArg(0))))
        return false;
    } else if (calleeName(Call) == "fg_OnScopeExit" &&
               Call->getNumArgs() >= 1) {
      if (!traverseCalled(asLambda(Call->getArg(0))))
        return false;
    } else if (calleeName(Call) == "fg_CallSafe" && Call->getNumArgs() >= 1) {
      // Also what `fg_CallSafe` calls right away, `fg_CallSafe([...]() ->
      // TCFuture<int> { co_await fg_Move(Actor).f_Destroy(); ... })`.
      if (!traverseCalled(asLambda(Call->getArg(0))))
        return false;
    } else if (const FunctionDecl *Callee = Call->getDirectCallee();
               Callee && (!isa<CXXMethodDecl>(Callee) ||
                          cast<CXXMethodDecl>(Callee)->isStatic()))
      if (!traverseFunction(Callee))
        return false;
    return RecursiveASTVisitor::TraverseCallExpr(Call);
  }
  bool traverseCalled(const LambdaExpr *Lambda) {
    if (!Lambda || !Called.insert(Lambda).second)
      return true;
    return TraverseStmt(Lambda->getBody());
  }
  bool traverseFunction(const FunctionDecl *Function) {
    const FunctionDecl *Definition = Function->getDefinition();
    if (!Definition || !Definition->getBody() ||
        !CalledFunctions.insert(Definition).second ||
        CalledFunctions.size() > 64)
      return true;
    return TraverseStmt(Definition->getBody());
  }
  llvm::SmallPtrSet<const LambdaExpr *, 4> Called;
  llvm::SmallPtrSet<const FunctionDecl *, 4> CalledFunctions;

  // A synchronous `f_Destroy` that returns nothing is not asynchronous
  // teardown.
  bool visitMemberCall(CMemberCall Call) {
    const CXXMethodDecl *Method = Call->getMethodDecl();
    // Also through a pointer to it, `(Resource.*fDestroy)()` with an
    // unchanged local `auto fDestroy = &CResource::f_Destroy`.
    if (!Method)
      if (const auto *Through =
              dyn_cast<BinaryOperator>(Call->getCallee()->IgnoreParens());
          Through && Through->isPtrMemOp()) {
        const Expr *Pointer = Through->getRHS()->IgnoreParenImpCasts();
        for (int Depth = 0; Depth < 8; ++Depth) {
          const auto *Ref = dyn_cast<DeclRefExpr>(Pointer);
          const auto *Local = Ref ? dyn_cast<VarDecl>(Ref->getDecl()) : nullptr;
          if (!Local || !Local->hasLocalStorage() || isa<ParmVarDecl>(Local) ||
              !Local->getInit() || isChangedVariable(Local))
            break;
          Pointer = Local->getInit()->IgnoreParenImpCasts();
        }
        if (const auto *Address = dyn_cast<UnaryOperator>(Pointer);
            Address && Address->getOpcode() == UO_AddrOf)
          if (const auto *Named = dyn_cast<DeclRefExpr>(
                  Address->getSubExpr()->IgnoreParenImpCasts()))
            Method = dyn_cast<CXXMethodDecl>(Named->getDecl());
      }
    if (Method && Method->getIdentifier() && identifierTextOf(Method) == "f_Destroy" &&
        !Call->getType()->isVoidType())
      Found = Call;
    return !Found;
  }
  // Each call, also as a member call in each of its forms (CMemberCall).
  bool VisitCallExpr(CallExpr *Call) {
    if (!visitCall(Call))
      return false;
    const CMemberCall Member = memberCallOf(Call);
    return !Member || visitMemberCall(Member);
  }
  // Also one with an explicit object parameter, `f_Destroy(this CResource
  // &&_Self)`, called as `fg_Move(Resource).f_Destroy()`.
  bool visitCall(CallExpr *Call) {
    if (const auto *Method =
            dyn_cast_or_null<CXXMethodDecl>(Call->getDirectCallee());
        Method && Method->isExplicitObjectMemberFunction() &&
        Method->getIdentifier() && identifierTextOf(Method) == "f_Destroy" &&
        !Call->getType()->isVoidType())
      Found = Call;
    return !Found;
  }
};

} // namespace

void AsyncDestroyCheck::checkScopeExit(const Expr *Divide, const Expr *Left,
                                       const Expr *Right,
                                       ASTContext &Context) {
  // Without a helper, made by `fg_OnScopeExit`.
  if (Left && !isScopeExitHelper(skipWrappers(Left), /*AlsoActor=*/false))
    return;
  // Also kept in a local before, `g_OnScopeExit / fg_Move(fCleanup)`.
  const LambdaExpr *Lambda = asLambda(Right);
  if (!Lambda)
    return;
  DestroyFinder Finder(Context);
  for (const FunctionDecl *Body : sharedInstantiationIndex().bodiesOf(
           Lambda->getCallOperator(), Context))
    Finder.TraverseStmt(Body->getBody());
  if (!Finder.Found)
    return;
  // Only a coroutine can await the asynchronous teardown.
  const FunctionDecl *Function =
      enclosingFunction(DynTypedNode::create(*Divide), Context);
  if (!Function || !isCoroutine(Function))
    return;
  const SourceLocation Loc =
      reportLocation(Divide->getBeginLoc(), Context.getSourceManager());
  if (Loc.isInvalid())
    return;
  // What makes the guard: the helper, also the shared one,
  // `g_OnScopeExitShared`, or the function.
  StringRef Used = "g_OnScopeExit";
  if (Left) {
    const CXXRecordDecl *Helper = skipWrappers(Left)
                                      ->getType()
                                      .getNonReferenceType()
                                      ->getAsCXXRecordDecl();
    if (Helper && Helper->getIdentifier() &&
        identifierTextOf(Helper).contains("Shared"))
      Used = "g_OnScopeExitShared";
  } else if (const auto *Call = dyn_cast<CallExpr>(Divide);
             Call && Call->getDirectCallee() &&
             Call->getDirectCallee()->getIdentifier())
    Used = identifierTextOf(Call->getDirectCallee());
  else
    Used = "fg_OnScopeExit";
  diag(Loc, "the teardown of an actor or functor in a coroutine uses "
            "'fg_AsyncDestroy' instead of '%0'")
      << Used;
}

void AsyncDestroyCheck::judgeAsyncDestroyDeclaration(const FunctionDecl *Function,
                                                     ASTContext &Context) {
  // On a lambda or its parameters, reported at the lambda.
  if (isLambdaFunction(Function))
    return;
  const SourceManager &SM = Context.getSourceManager();
  const FunctionDecl *Pattern = Function->getTemplateInstantiationPattern();
  const bool Instantiated = Pattern &&
                            Function->getTemplateSpecializationKind() !=
                                TSK_ExplicitSpecialization;
  const bool Stated = statedAnnotation(Function, std::nullopt,
                                       AnnotationReturnsAsyncDestroy) != nullptr;
  if (Instantiated) {
    // The result of a template, `auto` or dependent where it is written, is
    // told by its instantiation, reported at the written declaration once.
    const FunctionDecl *Written = Pattern;
    const QualType WrittenResult = Written->getReturnType();
    if (Stated &&
        (WrittenResult->isDependentType() ||
         WrittenResult->isUndeducedType()) &&
        asyncDestroyMisuse(Function) == EAsyncDestroyMisuse::Result &&
        ReportedResults.insert(Written).second) {
      const SourceLocation Loc = reportLocation(Written->getLocation(), SM);
      if (Loc.isValid())
        diag(Loc, "%0 is declared to return an async destroy (%1), but it "
                  "returns %2, which can't be awaited for a guard; it "
                  "credits nothing")
            << Written << MacroReturnsAsyncDestroy
            << Function->getReturnType();
    }
  } else if (!Function->isDependentContext() || Pattern == nullptr) {
    // The rows of the declaration as written (§3.6), on the function.
    if (writtenAsyncDestroyAnnotation(Function,
                                      AnnotationReturnsAsyncDestroy)) {
      const SourceLocation Loc = reportLocation(Function->getLocation(), SM);
      if (Loc.isValid()) {
        if (bodilessMisuse(Function, AnnotationReturnsAsyncDestroy))
          diag(Loc, "%0 is declared %1, but has no body of its own to "
                    "verify, being defaulted or deleted, which is a misuse: "
                    "it credits nothing")
              << Function << MacroReturnsAsyncDestroy;
        else if (statedOnlyLater(Function, AnnotationReturnsAsyncDestroy))
          diag(Loc, "%0 is declared %1 here, but not where it is first "
                    "declared, so the calls that see only that declaration "
                    "don't know it; declare it so there")
              << Function << MacroReturnsAsyncDestroy;
        else
          switch (asyncDestroyMisuse(Function)) {
          case EAsyncDestroyMisuse::None:
            break;
          case EAsyncDestroyMisuse::Kind:
            diag(Loc, "%0 is declared %1, which on a constructor, a "
                      "destructor, a conversion or an operator is a misuse: "
                      "it credits nothing; declare a named function so "
                      "instead")
                << Function << MacroReturnsAsyncDestroy;
            break;
          case EAsyncDestroyMisuse::Result:
            if (ReportedResults.insert(Function).second)
              diag(Loc, "%0 is declared to return an async destroy (%1), but "
                        "it returns %2, which can't be awaited for a guard; "
                        "it credits nothing")
                  << Function << MacroReturnsAsyncDestroy
                  << Function->getReturnType();
            break;
          case EAsyncDestroyMisuse::SeveralCleanups:
            diag(Loc, "%0 declares several parameters %1, which is a misuse: "
                      "a guard runs one cleanup; it credits nothing")
                << Function << MacroRunsAtScopeEnd;
            break;
          }
      }
    }
    // On each parameter.
    for (const ParmVarDecl *Parameter : Function->parameters())
      for (const bool Read : {true, false}) {
        const StringRef Kind =
            Read ? AnnotationReadAtScopeEnd : AnnotationRunsAtScopeEnd;
        const StringRef Macro = Read ? MacroReadAtScopeEnd : MacroRunsAtScopeEnd;
        if (!writtenAsyncDestroyAnnotation(Parameter, Kind))
          continue;
        const SourceLocation Loc =
            reportLocation(Parameter->getLocation(), SM);
        if (Loc.isInvalid())
          continue;
        const unsigned iParameter = Parameter->getFunctionScopeIndex();
        if (statedOnlyLater(Function, iParameter, Kind)) {
          diag(Loc, "%0 is declared %1 here, but not where %2 is first "
                    "declared, so the calls that see only that declaration "
                    "don't know it; declare it so there")
              << Parameter << Macro << Function;
          continue;
        }
        switch (asyncDestroyParameterMisuse(Function, iParameter, Read)) {
        case EAsyncDestroyParameterMisuse::None:
          break;
        case EAsyncDestroyParameterMisuse::NotDeclared:
          diag(Loc, "%0 is declared %1, but %2 isn't declared to return an "
                    "async destroy (%3), so nothing %select{runs|reads}4 it "
                    "when a scope ends; it credits nothing")
              << Parameter << Macro << Function << MacroReturnsAsyncDestroy
              << Read;
          break;
        case EAsyncDestroyParameterMisuse::Pointer:
          diag(Loc, "%0 is declared %1, but it is a pointer; take what it "
                    "points to by reference")
              << Parameter << Macro;
          break;
        case EAsyncDestroyParameterMisuse::ByValue:
          diag(Loc, "%0 is declared %1, but it is a parameter by value, a "
                    "copy of its own that the caller can't change; take it "
                    "by reference, or remove the annotation")
              << Parameter << Macro;
          break;
        case EAsyncDestroyParameterMisuse::RValue:
          diag(Loc, "%0 is declared %1, but it is a parameter by rvalue "
                    "reference, which the caller gives away; take it by "
                    "reference, or remove the annotation")
              << Parameter << Macro;
          break;
        case EAsyncDestroyParameterMisuse::NotCallable:
          diag(Loc, "%0 is declared %1, but its type can't hold a callable, "
                    "so it can't be the cleanup; declare the parameter of "
                    "the cleanup so instead")
              << Parameter << Macro;
          break;
        }
      }
    // An override carries what each function it overrides carries, at the
    // same parameters, and nothing more.
    if (const auto *Method = dyn_cast<CXXMethodDecl>(Function);
        Method && Method == Method->getFirstDecl())
      for (const CXXMethodDecl *Overridden :
           snapshotOf(Method->overridden_methods())) {
        auto Differs = [&](std::optional<unsigned> iParameter,
                           StringRef Kind) {
          return (statedAnnotation(Method, iParameter, Kind) != nullptr) !=
                 (statedAnnotation(Overridden, iParameter, Kind) != nullptr);
        };
        bool Report = Differs(std::nullopt, AnnotationReturnsAsyncDestroy);
        for (unsigned iParameter = 0;
             !Report && iParameter < Method->getNumParams() &&
             iParameter < Overridden->getNumParams();
             ++iParameter)
          Report = Differs(iParameter, AnnotationReadAtScopeEnd) ||
                   Differs(iParameter, AnnotationRunsAtScopeEnd);
        const SourceLocation Loc = reportLocation(Method->getLocation(), SM);
        if (Report && Loc.isValid())
          diag(Loc, "%0 and %1, which it overrides, aren't declared the same "
                    "(%2, %3, %4), so the calls through one of them aren't "
                    "checked as calls of the other; declare them the same")
              << Method << Overridden << MacroReturnsAsyncDestroy
              << MacroReadAtScopeEnd << MacroRunsAtScopeEnd;
      }
  }
  // The body of a definition declared so, as it is instantiated.
  if (!Function->isDependentContext() &&
      Function->doesThisDeclarationHaveABody())
    verifyAsyncDestroyBody(Function, Context);
}

void AsyncDestroyCheck::verifyAsyncDestroyBody(const FunctionDecl *Function,
                                               ASTContext &Context) {
  const CAsyncDestroyFunction Declared = asyncDestroyOf(Function);
  if (!Declared.Declared)
    return;
  const Stmt *Body = Function->getBody();
  if (const auto *Coroutine = dyn_cast_or_null<CoroutineBodyStmt>(Body))
    Body = Coroutine->getBody();
  if (!Body)
    return;
  // Its returns, not those of a lambda or a block in it, each with what it
  // gives.
  llvm::SmallVector<std::pair<const Stmt *, const Expr *>, 4> Returns;
  llvm::SmallVector<const Stmt *, 32> Work{Body};
  while (!Work.empty()) {
    const Stmt *S = Work.pop_back_val();
    if (!S || isa<LambdaExpr, BlockExpr>(S))
      continue;
    if (const auto *Return = dyn_cast<ReturnStmt>(S))
      Returns.push_back({Return, Return->getRetValue()});
    else if (const auto *Return = dyn_cast<CoreturnStmt>(S))
      Returns.push_back({Return, Return->getOperand()});
    for (const Stmt *Child : childrenOnce(S))
      Work.push_back(Child);
  }
  const SourceManager &SM = Context.getSourceManager();
  for (const auto &[Return, Value] : Returns) {
    if (Value && verifyReturned(Value, Function, Declared, Context))
      continue;
    const SourceLocation Loc = reportLocation(Return->getBeginLoc(), SM);
    if (Loc.isValid())
      diag(Loc, "%0 is declared to return an async destroy (%1), but what it "
                "returns here may not be one; return what a function "
                "declared so gives")
          << writtenFunction(Function) << MacroReturnsAsyncDestroy;
  }
}

bool AsyncDestroyCheck::verifyReturned(const Expr *Value,
                                       const FunctionDecl *Function,
                                       const CAsyncDestroyFunction &Declared,
                                       ASTContext &Context, int Depth) {
  if (!Value || Depth > 8)
    return false;
  const Expr *E = peelGivenOn(Value);
  // Each value of a conditional.
  if (const auto *Conditional = dyn_cast<AbstractConditionalOperator>(E)) {
    bool Each = true;
    for (const Expr *Arm : keptArms(Conditional))
      Each = verifyReturned(Arm, Function, Declared, Context, Depth + 1) &&
             Each;
    return Each;
  }
  // A local only made and returned, `auto Awaiter = ...; return Awaiter;`.
  if (const auto *Ref = dyn_cast<DeclRefExpr>(E)) {
    const auto *Local = dyn_cast<VarDecl>(Ref->getDecl());
    return Local && Local->hasLocalStorage() && !isa<ParmVarDecl>(Local) &&
           !Local->getType()->isReferenceType() && Local->getInit() &&
           !isChangedVariable(Local) &&
           verifyReturned(Local->getInit(), Function, Declared, Context,
                          Depth + 1);
  }
  // V1: a call of a function that returns an async destroy.
  const auto *Call = dyn_cast<CallExpr>(E);
  if (!Call)
    return false;
  const CAsyncDestroyFunction Inner = asyncDestroyOf(functionCalledBy(Call));
  if (!Inner || Inner.Future)
    return false;
  // An awaiter that refers to what it is given until it is awaited: a local
  // or a by-value parameter given there is the report of that
  // (checkAsyncDestroy).
  const auto *Awaiter = dyn_cast_or_null<ClassTemplateSpecializationDecl>(
      Call->getType()->getAsCXXRecordDecl());
  const bool HeldUntilAwaited =
      Awaiter && Awaiter->getTemplateArgs().size() >= 1 &&
      Awaiter->getTemplateArgs()[0].getKind() == TemplateArgument::Type &&
      Awaiter->getTemplateArgs()[0].getAsType()->isReferenceType();
  const SourceManager &SM = Context.getSourceManager();
  // What its guard reads: the function's own parameter declared so, or its
  // object of the object form.
  for (const unsigned iArgument : Inner.ReadAtScopeEnd) {
    if (iArgument >= Call->getNumArgs())
      continue;
    const Expr *Argument = Call->getArg(iArgument);
    bool This = false;
    const VarDecl *Designated = frameDesignated(Argument, This);
    // The parameter as it is, also through a cast to its own type,
    // `static_cast<TCActor<CActor> &>(_Actor)`.
    const auto *Ref =
        dyn_cast<DeclRefExpr>(Argument->IgnoreParenNoopCasts(Context));
    if (const ParmVarDecl *Parameter =
            parameterOf(Ref ? dyn_cast<VarDecl>(Ref->getDecl()) : nullptr,
                        Function);
        Parameter && llvm::is_contained(Declared.ReadAtScopeEnd,
                                        Parameter->getFunctionScopeIndex()))
      continue;
    if (This && Declared.Object && !Designated)
      continue;
    if (HeldUntilAwaited && Designated &&
        !Designated->getType()->isReferenceType())
      continue;
    const SourceLocation Loc = reportLocation(Argument->getBeginLoc(), SM);
    if (Loc.isInvalid())
      continue;
    std::string What = "what is given here";
    if (This)
      What = quoted("*this");
    else if (Designated && Designated->getIdentifier())
      What = quoted(identifierTextOf(Designated));
    diag(Loc, "%0 is declared to return an async destroy (%1), but its "
              "cleanup uses %2 when the scope ends, which isn't declared %3; "
              "declare it so, or give the cleanup a copy")
        << writtenFunction(Function) << MacroReturnsAsyncDestroy << What
        << MacroReadAtScopeEnd;
  }
  // Its cleanup: the function's own, passed on, or a lambda written there. Of
  // the table's cleanup of a listed name (TableCleanup), which its
  // declarations don't make one, also anything else.
  if (Inner.Cleanup && *Inner.Cleanup < Call->getNumArgs()) {
    const Expr *Argument = peelGivenOn(Call->getArg(*Inner.Cleanup));
    const auto *Ref = dyn_cast_or_null<DeclRefExpr>(Argument);
    const ParmVarDecl *Parameter = parameterOf(
        Ref ? dyn_cast<VarDecl>(Ref->getDecl()) : nullptr, Function);
    if (Parameter && Declared.Cleanup &&
        Parameter->getFunctionScopeIndex() == *Declared.Cleanup)
      return true;
    const auto *Lambda = dyn_cast_or_null<LambdaExpr>(Argument);
    if (!Lambda)
      return Inner.TableCleanup;
    verifyCleanupLambda(Lambda, Function, Declared, Context);
  }
  return true;
}

void AsyncDestroyCheck::verifyCleanupLambda(
    const LambdaExpr *Cleanup, const FunctionDecl *Function,
    const CAsyncDestroyFunction &Declared, ASTContext &Context) {
  const SourceManager &SM = Context.getSourceManager();
  for (const CWrapperCapture &Each :
       classifyWrapperCaptures(Cleanup, Function, Declared)) {
    if (Each.Role == EWrapperCapture::Frame) {
      const SourceLocation Loc =
          reportLocation(Each.Capture->getLocation(), SM);
      if (Loc.isValid())
        diag(Loc, "%0 is declared to return an async destroy (%1), but its "
                  "cleanup uses %2 when the scope ends, which isn't declared "
                  "%3; declare it so, or give the cleanup a copy")
            << writtenFunction(Function) << MacroReturnsAsyncDestroy
            << Each.Designated << MacroReadAtScopeEnd;
      continue;
    }
    if (Each.Role == EWrapperCapture::Pointee) {
      const SourceLocation Loc =
          reportLocation(Each.Capture->getLocation(), SM);
      if (Loc.isValid())
        diag(Loc, "%0 is declared to return an async destroy (%1), but its "
                  "cleanup uses what %2 points to when the scope ends, and a "
                  "pointer parameter can't be declared %3; take what it points "
                  "to by reference, declared so, or give the cleanup a copy")
            << writtenFunction(Function) << MacroReturnsAsyncDestroy
            << Each.Parameter << MacroReadAtScopeEnd;
      continue;
    }
    if (Each.Role != EWrapperCapture::CleanupCopy || !Each.Captured)
      continue;
    // B4: the copy of the function's cleanup is called before the lambda
    // first suspends, on each way through each of its bodies.
    const ParmVarDecl *Parameter =
        Function->getParamDecl(*Declared.Cleanup);
    const CXXMethodDecl *Pattern = Cleanup->getCallOperator();
    for (const FunctionDecl *Operator :
         sharedInstantiationIndex().bodiesOf(Pattern, Context)) {
      const Stmt *Body = Operator->getBody();
      if (const auto *Coroutine = dyn_cast_or_null<CoroutineBodyStmt>(Body))
        Body = Coroutine->getBody();
      if (!Body)
        continue;
      CFG::BuildOptions Options;
      Options.setAllAlwaysAdd();
      const std::unique_ptr<CFG> Graph =
          buildGraph(Operator, Body, Context, Options);
      if (!Graph)
        continue;
      addExceptionEdges(*Graph, Context);
      const llvm::BitVector Reachable = reachableBlocks(*Graph);
      const auto SuspendPoints = suspendPoints(Body);
      // Whether \p E is the copy, past what only gives it on.
      auto IsCopy = [&](const Expr *E) {
        const auto *Ref = dyn_cast_or_null<DeclRefExpr>(peelGivenOn(E));
        return Ref && Ref->getDecl() == Each.Captured;
      };
      // Whether \p S calls the copy: directly, through its call operator by
      // name, or by what runs what it is given, `fg_CallSafe`,
      // `std::invoke`; or calls a lambda where it is, not a coroutine, each
      // way through each body of which calls it, `[&] { return fDestroy();
      // }()`.
      TCRecursive<bool(const Stmt *, int)> CallsAt =
          [&](const Stmt *S, int Depth) -> bool {
        const auto *Call = dyn_cast<CallExpr>(S);
        if (!Call)
          return false;
        if (const auto *Operator = dyn_cast<CXXOperatorCallExpr>(Call);
            Operator && Operator->getOperator() == OO_Call &&
            Operator->getNumArgs() >= 1) {
          if (IsCopy(Operator->getArg(0)))
            return true;
        } else if (const auto *Member = dyn_cast<CXXMemberCallExpr>(Call)) {
          if (Member->getMethodDecl() &&
              Member->getMethodDecl()->getOverloadedOperator() == OO_Call &&
              IsCopy(Member->getImplicitObjectArgument()))
            return true;
        } else if (Call->getNumArgs() >= 1 &&
                   (isStdInvoke(Call) || calleeName(Call) == "fg_CallSafe" ||
                    (Call->getDirectCallee() &&
                     runsGivenFunction(Call->getDirectCallee()))) &&
                   IsCopy(Call->getArg(0))) {
          return true;
        }
        const LambdaExpr *Lambda = calledLambda(Call);
        if (!Lambda || Depth > 4)
          return false;
        const llvm::SmallVector<const CXXMethodDecl *, 2> Bodies =
            runningOperators(Lambda);
        return !Bodies.empty() &&
               llvm::all_of(Bodies, [&](const CXXMethodDecl *Inner) {
                 return Inner->getBody() && !isCoroutine(Inner) &&
                        passesOnEachWay(
                            Inner, Inner->getBody(),
                            [&](const CFlowEvent &Event) {
                              return Event.Kind == EEvent::Statement &&
                                     Event.Statement &&
                                     CallsAt(Event.Statement, Depth + 1);
                            },
                            Context);
               });
      };
      auto Calls = [&](const Stmt *S) { return CallsAt(S, 0); };
      // The ways, by what they have done: nothing yet, called it first,
      // suspended first, called it after suspending.
      enum : unsigned { Before = 1, Called = 2, Late = 4, LateCalled = 8 };
      llvm::DenseMap<const CFGBlock *, unsigned> AtEnd;
      llvm::SmallPtrSet<const Stmt *, 2> LateCalls;
      auto EntryOf = [&](const CFGBlock *Block) {
        unsigned State = Block == &Graph->getEntry() ? unsigned(Before) : 0u;
        for (const CFGBlock::AdjacentBlock &Predecessor : Block->preds())
          if (const CFGBlock *Pred = Predecessor.getReachableBlock())
            State |= AtEnd.lookup(Pred);
        return State;
      };
      auto Transfer = [&](const CFGBlock *Block, unsigned State) {
        for (const CFGElement &Element : *Block) {
          const std::optional<CFGStmt> Statement = Element.getAs<CFGStmt>();
          if (!Statement)
            continue;
          const Stmt *S = Statement->getStmt();
          if (Calls(S)) {
            if (State & (Late | LateCalled))
              LateCalls.insert(S);
            unsigned Next = 0;
            if (State & (Before | Called))
              Next |= Called;
            if (State & (Late | LateCalled))
              Next |= LateCalled;
            State = Next;
          }
          if (isSuspension(S) || SuspendPoints.contains(S)) {
            unsigned Next = State & (Called | LateCalled);
            if (State & (Before | Late))
              Next |= Late;
            State = Next;
          }
        }
        return State;
      };
      const llvm::SmallVector<const CFGBlock *, 16> Order =
          forwardOrder(*Graph);
      for (bool Changed = true; Changed;) {
        Changed = false;
        for (const CFGBlock *Block : Order) {
          if (!Reachable.test(Block->getBlockID()))
            continue;
          const unsigned End = Transfer(Block, EntryOf(Block));
          unsigned &Slot = AtEnd[Block];
          if ((Slot | End) != Slot) {
            Slot |= End;
            Changed = true;
          }
        }
      }
      auto Report = [&](SourceLocation At) {
        const SourceLocation Loc = reportLocation(At, SM);
        if (Loc.isValid())
          diag(Loc, "%0 is declared %1, but the cleanup of %2 calls it after "
                    "its own first suspension, when what it refers to can be "
                    "gone; call it before the cleanup first suspends")
              << Parameter << MacroRunsAtScopeEnd
              << writtenFunction(Function);
      };
      for (const Stmt *Late : LateCalls)
        Report(Late->getBeginLoc());
      // A way that ends without calling it at all.
      if (LateCalls.empty() && (EntryOf(&Graph->getExit()) & (Before | Late)))
        Report(Each.Capture->getLocation());
    }
  }
}

/// Why \p Argument, given where the guard reads it when the scope ends, isn't
/// a local of the function \p Function the call is in (N2), as the report's
/// selection: a member, a parameter by reference, a temporary, reached
/// through a pointer, a reference or an element, a static or global
/// variable, a structured binding or a capture; none when it is one, with
/// \p Local set to it.
static std::optional<unsigned> heldArgumentMisuse(const Expr *Argument,
                                                  const FunctionDecl *Function,
                                                  const VarDecl **Local) {
  enum : unsigned {
    Member,
    ReferenceParameter,
    Temporary,
    Through,
    Static,
    Capture
  };
  const Expr *E = Argument;
  for (int Depth = 0; E && Depth < 32; ++Depth) {
    E = E->IgnoreParens();
    if (isa<MaterializeTemporaryExpr, CXXBindTemporaryExpr>(E) ||
        E->isPRValue())
      return Temporary;
    if (const auto *Cast = dyn_cast<ImplicitCastExpr>(E)) {
      switch (Cast->getCastKind()) {
      case CK_NoOp:
      case CK_DerivedToBase:
      case CK_UncheckedDerivedToBase:
        E = Cast->getSubExpr();
        continue;
      default:
        return Through;
      }
    }
    if (const auto *MemberAccess = dyn_cast<MemberExpr>(E)) {
      if (!MemberAccess->isArrow())
        return Member;
      return isa<CXXThisExpr>(MemberAccess->getBase()->IgnoreParenImpCasts())
                 ? Member
                 : Through;
    }
    const auto *Ref = dyn_cast<DeclRefExpr>(E);
    if (!Ref)
      return Through;
    if (isa<BindingDecl>(Ref->getDecl()))
      return Capture;
    const auto *Variable = dyn_cast<VarDecl>(Ref->getDecl());
    if (!Variable)
      return Through;
    if (Ref->refersToEnclosingVariableOrCapture() || Variable->isInitCapture())
      return Capture;
    if (!Variable->hasLocalStorage())
      return Static;
    if (const auto *Parameter = dyn_cast<ParmVarDecl>(Variable)) {
      if (Parameter->getDeclContext() != Function)
        return Capture;
      if (Parameter->getType()->isReferenceType())
        return ReferenceParameter;
      *Local = Parameter;
      return std::nullopt;
    }
    if (Variable->getParentFunctionOrMethod() != Function)
      return Capture;
    // A local reference folded onto what it is bound to, judged as that:
    // `auto &Alias = mp_Actor;` as the member.
    if (Variable->getType()->isReferenceType()) {
      if (!Variable->getInit())
        return Through;
      E = Variable->getInit();
      if (const auto *Cleanups = dyn_cast<ExprWithCleanups>(E))
        E = Cleanups->getSubExpr();
      continue;
    }
    *Local = Variable;
    return std::nullopt;
  }
  return Through;
}

void AsyncDestroyCheck::checkHeldArguments(const CallExpr *Call,
                                           const CAsyncDestroyFunction &Destroy,
                                           const FunctionDecl *Function,
                                           ASTContext &Context) {
  const SourceManager &SM = Context.getSourceManager();
  const FunctionDecl *Callee = Destroy.Function;
  for (const unsigned iArgument : Destroy.ReadAtScopeEnd) {
    if (iArgument >= Call->getNumArgs() || iArgument >= Callee->getNumParams())
      continue;
    const Expr *Argument = Call->getArg(iArgument);
    const VarDecl *Local = nullptr;
    const std::optional<unsigned> Misuse =
        heldArgumentMisuse(Argument, Function, &Local);
    if (!Misuse)
      continue;
    const SourceLocation Loc = reportLocation(Argument->getBeginLoc(), SM);
    if (Loc.isInvalid())
      continue;
    StringRef Text = Lexer::getSourceText(
        CharSourceRange::getTokenRange(Argument->getSourceRange()), SM,
        Context.getLangOpts());
    diag(Loc, "'%0' reads what is given to %1 when the scope of its result "
              "ends, but %2 is %select{a member|a parameter by reference|a "
              "temporary|reached through a pointer, a reference or an "
              "element|a static or global variable|a structured binding or a "
              "capture}3, which can change or end before then where this "
              "function can't see it; give a local declared before the result")
        << Destroy.Name << Callee->getParamDecl(iArgument)
        << (Text.empty() ? std::string("the argument") : quoted(Text))
        << *Misuse;
  }
}

namespace {
/// The kinds of replacing a local (N1's closed list), as the report selects.
enum class EReplacement : unsigned { Assigned, Swapped, Exchanged, Remade };
} // namespace

/// Which of \p Held \p Target designates as a whole (designatedSlots), also
/// through local references and pointers, or with \p Pointer, \p Target a
/// pointer, points to (pointedSlots), however that is written; of a
/// reference parameter among them, a lambda's bound to one of them
/// (replacementOf), what it refers to (designatedPlaces). Null of none.
static const VarDecl *designatedHeld(const Expr *Target,
                                     llvm::ArrayRef<const VarDecl *> Held,
                                     ASTContext &Context,
                                     bool Pointer = false) {
  if (!Target)
    return nullptr;
  for (const CSlot &Slot : Pointer ? pointedSlots(Target, Context)
                                   : designatedSlots(Target, Context))
    if (Slot.Path.empty() && !Slot.Element && Slot.Place == EPlace::Variable &&
        llvm::is_contained(Held, Slot.Variable))
      return Slot.Variable;
  if (llvm::any_of(Held, [](const VarDecl *Each) {
        return isa<ParmVarDecl>(Each) && Each->getType()->isReferenceType();
      }))
    for (const CSlot &Slot : designatedPlaces(Target, Context))
      if (Slot.Path.empty() && !Slot.Element &&
          Slot.Place == EPlace::Referent && llvm::is_contained(Held, Slot.Variable))
        return Slot.Variable;
  return nullptr;
}

/// Whether \p S replaces one of \p Held (N1's closed list): an assignment of
/// it, built in or an assignment operator, also compound, by an operator or
/// by name; a swap of it (SwapFunctions, a member `f_Swap`); an exchange of
/// it, the first argument of ExchangeFunctions; a placement `new` into it or
/// an explicit destructor call of it. Also a call of a lambda, called where
/// it is or through `fg_CallSafe`, a function that runs what it is given or
/// `std::invoke`, in whose body one is, of what it captures by reference or
/// of its reference parameter the call gives it, `[](TCActor<> &_Actor) {
/// _Actor = ...; }(Actor)`. Through what designates it (designatedHeld).
/// With which and how.
using CReplacement = std::optional<std::pair<const VarDecl *, EReplacement>>;
static CReplacement replacementOf(const Stmt *S,
                                  llvm::ArrayRef<const VarDecl *> Held,
                                  ASTContext &Context, int Depth = 0);

/// Whether the body of \p Lambda, run where it is, replaces one of \p Held
/// (replacementOf): what it captures by reference, and, called by \p Call,
/// what the call gives its reference parameters, `[](TCActor<> &_Actor) {
/// _Actor = ...; }(Actor)`. Without \p Call, run by what holds it, a scope
/// exit where it ends, only what it captures.
static CReplacement replacementInLambda(const LambdaExpr *Lambda,
                                        const CallExpr *Call,
                                        llvm::ArrayRef<const VarDecl *> Held,
                                        ASTContext &Context, int Depth) {
  if (!Lambda || Depth > 4)
    return std::nullopt;
  // The arguments the call gives its parameters, after the closure: of a
  // call operator called by name, from the first.
  const unsigned Shift = Call && isa<CXXMemberCallExpr>(Call) ? 0 : 1;
  for (const CXXMethodDecl *Operator : runningOperators(Lambda)) {
    // Its body sees them by what it captures by reference and by its
    // reference parameters given one of them, as what each is given.
    llvm::SmallVector<const VarDecl *, 4> Seen(Held.begin(), Held.end());
    llvm::DenseMap<const VarDecl *, const VarDecl *> Given;
    for (const ParmVarDecl *Parameter : Operator->parameters()) {
      const unsigned iArgument = Parameter->getFunctionScopeIndex() + Shift;
      if (!Call || !Parameter->getType()->isReferenceType() ||
          iArgument >= Call->getNumArgs())
        continue;
      if (const VarDecl *Local =
              designatedHeld(Call->getArg(iArgument), Held, Context)) {
        Seen.push_back(Parameter);
        Given[Parameter] = Local;
      }
    }
    CReplacement Found;
    forEachStmtOnce(Operator->getBody(), [&](const Stmt *Inner) {
      if (Found)
        return EWalk::Stop;
      Found = replacementOf(Inner, Seen, Context, Depth + 1);
      return Found ? EWalk::Stop : EWalk::Descend;
    });
    if (Found) {
      if (const VarDecl *Local = Given.lookup(Found->first))
        Found->first = Local;
      return Found;
    }
  }
  return std::nullopt;
}

static CReplacement replacementOf(const Stmt *S,
                                  llvm::ArrayRef<const VarDecl *> Held,
                                  ASTContext &Context, int Depth) {
  using CFound = CReplacement;
  auto Of = [&](const Expr *Target, EReplacement Kind) -> CFound {
    if (const VarDecl *Local = designatedHeld(Target, Held, Context))
      return std::make_pair(Local, Kind);
    return std::nullopt;
  };
  if (const auto *Binary = dyn_cast<BinaryOperator>(S))
    return Binary->isAssignmentOp()
               ? Of(Binary->getLHS(), EReplacement::Assigned)
               : CFound();
  if (const auto *Operator = dyn_cast<CXXOperatorCallExpr>(S)) {
    if (Operator->isAssignmentOp() && Operator->getNumArgs() >= 1)
      return Of(Operator->getArg(0), EReplacement::Assigned);
  }
  // A placement `new` into what a placement argument points to, `&Actor`, a
  // pointer local made of it or a cast of it.
  if (const auto *New = dyn_cast<CXXNewExpr>(S)) {
    for (const Expr *Placement : New->placement_arguments())
      if (Placement->getType()->isPointerType())
        if (const VarDecl *Local = designatedHeld(Placement, Held, Context,
                                                  /*Pointer=*/true))
          return std::make_pair(Local, EReplacement::Remade);
    return std::nullopt;
  }
  const auto *Call = dyn_cast<CallExpr>(S);
  if (!Call)
    return std::nullopt;
  if (const auto *Member = dyn_cast<CXXMemberCallExpr>(Call)) {
    const CXXMethodDecl *Method = Member->getMethodDecl();
    if (Method && (isa<CXXDestructorDecl>(Method)))
      return Of(Member->getImplicitObjectArgument(), EReplacement::Remade);
    if (Method && Method->isOverloadedOperator() &&
        BinaryOperator::isAssignmentOp(
            BinaryOperator::getOverloadedOpcode(
                Method->getOverloadedOperator())))
      return Of(Member->getImplicitObjectArgument(), EReplacement::Assigned);
    if (Method && Method->getIdentifier() &&
        identifierTextOf(Method) == "f_Swap") {
      if (CFound Found =
              Of(Member->getImplicitObjectArgument(), EReplacement::Swapped))
        return Found;
      for (const Expr *Argument : Call->arguments())
        if (CFound Found = Of(Argument, EReplacement::Swapped))
          return Found;
      return std::nullopt;
    }
  }
  const StringRef Name = calleeName(Call);
  if (!Name.empty() && vocabulary().SwapFunctions.contains(Name)) {
    for (const Expr *Argument : Call->arguments())
      if (CFound Found = Of(Argument, EReplacement::Swapped))
        return Found;
    return std::nullopt;
  }
  if (!Name.empty() && vocabulary().ExchangeFunctions.contains(Name))
    return Call->getNumArgs() >= 1
               ? Of(Call->getArg(0), EReplacement::Exchanged)
               : CFound();
  // A lambda that runs here, whose body replaces it.
  const LambdaExpr *Lambda = calledLambda(Call);
  if (!Lambda && Call->getNumArgs() >= 1 &&
      (isStdInvoke(Call) || Name == "fg_CallSafe" ||
       (Call->getDirectCallee() && runsGivenFunction(Call->getDirectCallee()))))
    Lambda = asLambda(Call->getArg(0));
  return replacementInLambda(Lambda, Call, Held, Context, Depth);
}

void AsyncDestroyCheck::checkReplacements(const CallExpr *Call,
                                          const CAsyncDestroyFunction &Destroy,
                                          const FunctionDecl *Function,
                                          const VarDecl *Guard,
                                          llvm::ArrayRef<const VarDecl *> Aliases,
                                          ASTContext &Context) {
  // The locals the guard reads when the scope ends: the arguments of what it
  // reads that are locals of the function (N2 reports the rest), and the
  // object of the object form.
  llvm::SmallVector<const VarDecl *, 2> Held;
  for (const unsigned iArgument : Destroy.ReadAtScopeEnd)
    if (iArgument < Call->getNumArgs()) {
      const VarDecl *Local = nullptr;
      if (!heldArgumentMisuse(Call->getArg(iArgument), Function, &Local) &&
          Local && !llvm::is_contained(Held, Local))
        Held.push_back(Local);
    }
  if (Destroy.Object)
    if (const auto *Member = dyn_cast<CXXMemberCallExpr>(Call))
      if (const Expr *Object = Member->getImplicitObjectArgument()) {
        const VarDecl *Local = nullptr;
        if (!heldArgumentMisuse(Object, Function, &Local) && Local &&
            !llvm::is_contained(Held, Local))
          Held.push_back(Local);
      }
  if (Held.empty() || !Function->getBody())
    return;
  const CFG *Graph =
      sharedFlowCache().graphOf(Function, Function->getBody(), Context);
  if (!Graph)
    return;
  const llvm::DenseMap<const Stmt *, EFinish> Finishing =
      guardFinishing(Function, Aliases, Context);
  // Of each element, whether it replaces one of them, told once.
  llvm::DenseMap<const Stmt *,
                 std::optional<std::pair<const VarDecl *, EReplacement>>>
      Replacements;
  auto ReplacementAt = [&](const Stmt *S) {
    if (auto It = Replacements.find(S); It != Replacements.end())
      return It->second;
    auto Found = replacementOf(S, Held, Context);
    Replacements[S] = Found;
    return Found;
  };
  // Along each way: whether the guard lives, the replacements made while it
  // lives that no end of it has met yet, and the scope exits that may be
  // armed (updateArmedCleanups).
  struct CState {
    bool Live = false;
    llvm::SmallVector<const Stmt *, 2> Pending;
    llvm::SmallPtrSet<const VarDecl *, 2> Armed;
    void merge(const CState &Other) {
      Live |= Other.Live;
      for (const Stmt *Each : Other.Pending)
        if (!llvm::is_contained(Pending, Each))
          Pending.push_back(Each);
      Armed.insert(Other.Armed.begin(), Other.Armed.end());
    }
    bool operator!=(const CState &Other) const {
      if (Live != Other.Live || Pending.size() != Other.Pending.size() ||
          Armed != Other.Armed)
        return true;
      return llvm::any_of(Pending, [&](const Stmt *Each) {
        return !llvm::is_contained(Other.Pending, Each);
      });
    }
  };
  // A lambda a scope exit runs here, where it ends, is called early or is a
  // discarded temporary, whose body runs as one called where it is
  // (replacementInLambda): a replacement in it, by its body, reported at the
  // lambda.
  llvm::DenseMap<const Stmt *, const LambdaExpr *> RunBodies;
  // The body of \p Lambda, run, where it replaces one of them; null else.
  auto Replacing = [&](const LambdaExpr *Lambda) -> const Stmt * {
    if (!Lambda)
      return nullptr;
    const Stmt *Body = Lambda->getBody();
    if (!Replacements.count(Body)) {
      Replacements[Body] =
          replacementInLambda(Lambda, nullptr, Held, Context, 0);
      RunBodies[Body] = Lambda;
    }
    return Replacements[Body] ? Body : nullptr;
  };
  auto RunLambda = [&](const LambdaExpr *Lambda, CState &State) {
    if (!State.Live)
      return;
    if (const Stmt *Body = Replacing(Lambda);
        Body && !llvm::is_contained(State.Pending, Body))
      State.Pending.push_back(Body);
  };
  const SourceManager &SM = Context.getSourceManager();
  llvm::SmallPtrSet<const Stmt *, 2> Reported;
  llvm::DenseMap<const CFGBlock *, CState> AtEnd;
  auto EntryOf = [&](const CFGBlock *Block) {
    CState State;
    for (const CFGBlock::AdjacentBlock &Predecessor : Block->preds())
      if (const CFGBlock *Pred = Predecessor.getReachableBlock())
        if (auto It = AtEnd.find(Pred); It != AtEnd.end())
          State.merge(It->second);
    return State;
  };
  auto Transfer = [&](const CFGBlock *Block, CState State,
                      llvm::SmallPtrSetImpl<const Stmt *> *Ends) {
    for (const CFGElement &Element : *Block) {
      const CFlowEvent Event = eventOf(Element);
      // The guard's end: its destructor, or the end of its life.
      if (Event.Variable == Guard &&
          (Event.Kind == EEvent::AutomaticDestructor ||
           Event.Kind == EEvent::LifetimeEnds)) {
        if (Ends)
          Ends->insert(State.Pending.begin(), State.Pending.end());
        State.Live = false;
        State.Pending.clear();
        continue;
      }
      // A later local's end that runs a scope exit armed there, `auto Reset
      // = g_OnScopeExit / [&] { ... };`, before the guard's own end.
      if (Event.Kind == EEvent::AutomaticDestructor && Event.Variable) {
        if (State.Armed.erase(Event.Variable))
          RunLambda(scopeExitLambda(Event.Variable), State);
        continue;
      }
      if (Event.Kind != EEvent::Statement || !Event.Statement)
        continue;
      const Stmt *S = Event.Statement;
      // The scope exits armed or run early here, `Reset()`, and one that is a
      // discarded temporary, which runs at once.
      updateArmedCleanups(S, State.Armed,
                          [&](const LambdaExpr *Lambda, const VarDecl *) {
                            RunLambda(Lambda, State);
                          });
      if (const auto *Lambda = dyn_cast<LambdaExpr>(S);
          Lambda && isTemporaryScopeExitLambda(Lambda, Context))
        RunLambda(Lambda, State);
      // Made: a guard of its own from here.
      if (const auto *Declaration = dyn_cast<DeclStmt>(S);
          Declaration && llvm::is_contained(Declaration->decls(), Guard)) {
        State.Live = true;
        State.Pending.clear();
        continue;
      }
      // Run early, which reads what it holds there, as its end does; or
      // cleared, after which it reads nothing.
      if (const auto It = Finishing.find(S); It != Finishing.end()) {
        if (It->second == EFinish::Run && Ends)
          Ends->insert(State.Pending.begin(), State.Pending.end());
        State.Live = false;
        State.Pending.clear();
        continue;
      }
      // Where the frame can end, and the guard runs with it, after the scope
      // exits declared after it that may be armed, which its end runs first.
      if (State.Live && Ends && mayEndFrame(S)) {
        Ends->insert(State.Pending.begin(), State.Pending.end());
        for (const VarDecl *Exit : State.Armed)
          if (SM.isBeforeInTranslationUnit(Guard->getLocation(),
                                           Exit->getLocation()))
            if (const Stmt *Body = Replacing(scopeExitLambda(Exit)))
              Ends->insert(Body);
      }
      if (State.Live && ReplacementAt(S) &&
          !llvm::is_contained(State.Pending, S))
        State.Pending.push_back(S);
    }
    return State;
  };
  const llvm::SmallVector<const CFGBlock *, 16> Order = forwardOrder(*Graph);
  const llvm::BitVector Reachable = reachableBlocks(*Graph);
  for (bool Changed = true; Changed;) {
    Changed = false;
    for (const CFGBlock *Block : Order) {
      if (!Reachable.test(Block->getBlockID()))
        continue;
      CState End = Transfer(Block, EntryOf(Block), nullptr);
      auto [It, Inserted] = AtEnd.try_emplace(Block);
      CState Merged = It->second;
      Merged.merge(End);
      if (Inserted || Merged != It->second) {
        // Looked up again: making the state can't add blocks, but keep no
        // reference across the merge.
        AtEnd[Block] = std::move(Merged);
        Changed = true;
      }
    }
  }
  llvm::SmallPtrSet<const Stmt *, 4> Ends;
  for (const CFGBlock *Block : Order)
    if (Reachable.test(Block->getBlockID()))
      Transfer(Block, EntryOf(Block), &Ends);
  for (const Stmt *Site : Ends) {
    const auto Found = ReplacementAt(Site);
    if (!Found)
      continue;
    const LambdaExpr *Run = RunBodies.lookup(Site);
    const SourceLocation Loc =
        reportLocation(Run ? Run->getBeginLoc() : Site->getBeginLoc(), SM);
    if (Loc.isValid())
      diag(Loc, "%0, which the guard of '%1' reads when the scope ends, is "
                "%select{assigned|swapped|exchanged|remade}2 here while the "
                "guard lives, so the cleanup acts on what it holds then, not "
                "on what it was given; change it only after the guard is run "
                "or cleared")
          << Found->first << Destroy.Name << unsigned(Found->second);
  }
}

} // namespace clang::tidy::malterlib
