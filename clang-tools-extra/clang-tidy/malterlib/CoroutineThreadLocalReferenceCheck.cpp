//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "CoroutineThreadLocalReferenceCheck.h"
#include "ActorAnnotations.h"
#include "CheckedAccess.h"
#include "HeldData.h"
#include "MalterlibOptions.h"
#include "OriginFlow.h"
#include "SourceOrder.h"
#include "ThreadLocalUtils.h"
#include "ValueFlow.h"
#include "clang/AST/ASTContext.h"
#include "clang/AST/ASTLambda.h"
#include "clang/AST/ExprCXX.h"
#include "clang/AST/ParentMapContext.h"
#include "clang/AST/StmtCXX.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"
#include "clang/Analysis/CFG.h"
#include "llvm/ADT/BitVector.h"
#include "llvm/ADT/MapVector.h"
#include "llvm/ADT/ScopeExit.h"
#include <deque>
#include <functional>
#include <map>
#include <tuple>

using namespace clang::ast_matchers;

namespace clang::tidy::malterlib {

CoroutineThreadLocalReferenceCheck::CoroutineThreadLocalReferenceCheck(
    StringRef Name, ClangTidyContext *Context)
    : MalterlibCheck(Name, Context),
      ThreadLocalFunctions(listOption("ThreadLocalFunctions", "")),
      ThreadLocalTypes(listOption("ThreadLocalTypes", "")),
      ThreadLocalScopeTypes(listOption("ThreadLocalScopeTypes", "")),
      ThreadLocalTemplates(listOption("ThreadLocalTemplates", "")),
      ThreadLocalHandlerTypes(listOption("ThreadLocalHandlerTypes", "")),
      ScopeExitHelpers(listOption("ScopeExitHelpers", "")) {
  splitOptionList(ThreadLocalFunctions, Lists.Functions);
  splitOptionList(ThreadLocalTypes, Lists.Types);
  splitOptionList(ThreadLocalScopeTypes, Lists.ScopeTypes);
  splitOptionList(ThreadLocalTemplates, Lists.Templates);
  splitOptionList(ThreadLocalHandlerTypes, Lists.HandlerTypes);
  splitOptionList(ScopeExitHelpers, Lists.ScopeExitHelpers);
}

void CoroutineThreadLocalReferenceCheck::storeCheckOptions(
    ClangTidyOptions::OptionMap &Opts) {
  Options.store(Opts, "ThreadLocalFunctions", ThreadLocalFunctions);
  Options.store(Opts, "ThreadLocalTypes", ThreadLocalTypes);
  Options.store(Opts, "ThreadLocalScopeTypes", ThreadLocalScopeTypes);
  Options.store(Opts, "ThreadLocalTemplates", ThreadLocalTemplates);
  Options.store(Opts, "ThreadLocalHandlerTypes", ThreadLocalHandlerTypes);
  Options.store(Opts, "ScopeExitHelpers", ScopeExitHelpers);
}

void CoroutineThreadLocalReferenceCheck::registerMatchers(MatchFinder *Finder) {
  registerFunctionBoundary(Finder);
  Finder->addMatcher(functionDecl(isDefinition()).bind("function"), this);
  Finder->addMatcher(lambdaExpr().bind("lambda"), this);
}

void CoroutineThreadLocalReferenceCheck::check(
    const MatchFinder::MatchResult &Result) {
  // Nothing in a translation unit with an error that stops it from compiling
  // (hasUncompilableErrors): no flow is built there, and what the errors leave
  // can't be relied on.
  if (hasUncompilableErrors(*Result.Context))
    return;
  if (Repeated.repeated(Result))
    return;
  ASTContext &Context = *Result.Context;
  const CThreadLocalData Data(Context, Lists);
  // A function still listed has no thread annotations (round 332); the
  // predicate outlives the scope that refers to it.
  const auto IsListed = [&](const FunctionDecl *Function) {
    return namedFunction(Function, Lists.Functions);
  };
  const CListedThreadLocalScope Listed(IsListed, Lists.Functions);
  // What a template is instantiated as, not the template, whose types and
  // calls its instantiations tell.
  auto ForEachChecked = [&](const FunctionDecl *Function, auto &&Check) {
    for (const FunctionDecl *Body :
         Instantiations.bodiesOf(Function, Context)) {
      std::optional<InstantiationScope> Scope;
      if (Body != Function)
        Scope.emplace(*this, Body);
      Check(Body);
    }
  };
  if (const auto *Function = Result.Nodes.getNodeAs<FunctionDecl>("function")) {
    ForEachChecked(Function, [&](const FunctionDecl *Instance) {
      if (!isLambdaCallOperator(Instance) && isCoroutine(Instance))
        checkFunction(Instance, nullptr, Data);
    });
    return;
  }
  const auto *Lambda = Result.Nodes.getNodeAs<LambdaExpr>("lambda");
  ForEachChecked(Lambda->getCallOperator(), [&](const FunctionDecl *Operator) {
    const LambdaExpr *Instance =
        Operator == Lambda->getCallOperator()
            ? Lambda
            : Instantiations.lambdaOf(Operator, Context);
    if (Instance && isCoroutine(Operator))
      checkFunction(Operator, Instance, Data);
  });
}

namespace {

/// The thread-local data of the lists of the options, to the shared flow
/// (COriginModel): what CThreadLocalData tells.
class CThreadLocalOrigins final : public COriginModel {
public:
  CThreadLocalOrigins(const CThreadLocalData &Data,
                      const CThreadLocalLists &Lists)
      : Data(Data), Lists(Lists) {}
  ASTContext &context() const override { return Data.context(); }
  const CProvenance &provenance() const override { return Data.provenance(); }
  // A pointer or a reference, also an array of them, not a class that holds
  // one, which the storage check is for.
  bool refers(QualType Type) const override {
    return forEachHeld(Type, [](const CHeld &Part) {
      switch (Part.Kind) {
      case EHeld::Pointer:
      case EHeld::Reference:
        return EVisit::Found;
      case EHeld::MemberPointer:
      case EHeld::BlockPointer:
      case EHeld::Record:
      case EHeld::Dependent:
      case EHeld::Opaque:
        return EVisit::Skip;
      }
      return EVisit::Skip;
    });
  }
  bool isType(QualType Type) const override { return Data.isType(Type); }
  bool isScopeType(QualType Type) const override {
    return Data.isScopeType(Type);
  }
  bool isHandler(const CXXRecordDecl *Record) const override {
    return Data.isHandler(Record);
  }
  const VarDecl *boundLocal(const VarDecl *Reference) const override {
    return Data.boundLocal(Reference);
  }
  bool boundToPart(const VarDecl *Reference) const override {
    return Data.boundToPart(Reference);
  }
  CCaptured capturedBy(const LambdaCapture &Capture,
                       const Expr *Init) const override {
    return Data.capturedBy(Capture, Init);
  }
  bool isDataAt(const Expr *E, unsigned Level) const override {
    return Data.isDataAt(E, Level);
  }
  bool isData(const Expr *E) const override { return Data.isData(E); }
  bool pointsTo(const Expr *E) const override { return Data.pointsTo(E); }
  EReach rootAt(const Expr *E, unsigned Level) const override {
    return Data.rootAt(E, Level);
  }
  bool givesData(const Expr *E) const override {
    return isThreadLocalData(Data.context(), E, Lists.Functions) ||
           Data.isRoot(E);
  }
  void setObjectCopied(bool Copied, const DeclContext *In) const override {
    Data.setObjectCopied(Copied, In);
  }

private:
  const CThreadLocalData &Data;
  const CThreadLocalLists &Lists;
};

} // namespace

void CoroutineThreadLocalReferenceCheck::checkFunction(
    const FunctionDecl *Function, const LambdaExpr *Lambda,
    const CThreadLocalData &Data) {
  ASTContext &Context = Data.context();
  const SourceManager &SM = Context.getSourceManager();
  const Stmt *Body = Function->getBody();
  if (!Body)
    return;
  const CEffectIndex &Index = sharedFlowCache().indexOf(Body, Context);
  // The flow of the thread-local data (runOriginFlow).
  const CThreadLocalOrigins Model(Data, Lists);
  COriginFlow Flow;
  runOriginFlow(Function, Lambda, Model, Flow);
  if (!Flow.Ran)
    return;
  const auto &Scopes = Flow.Scopes;
  const unsigned nScopes = Scopes.size();
  const auto &ScopesAlive = Flow.ScopesAlive;
  const auto &TemporariesAlive = Flow.TemporariesAlive;
  const auto &Variables = Flow.Variables;
  const auto &Loops = Flow.Loops;
  const auto &FirstUses = Flow.FirstUses;
  const bool TracksThis = Flow.TracksThis;
  const unsigned This = Flow.This;
  for (unsigned iScope = 0; iScope < nScopes; ++iScope) {
    if (!ScopesAlive.contains(iScope))
      continue;
    const COriginFlow::CScope &Scope = Scopes[iScope];
    if (Scope.ObjectCopy) {
      const SourceLocation Loc =
          reportLocation(Scope.ObjectCopy->getBeginLoc(), SM);
      if (Loc.isValid())
        diag(Loc, "the copy of the object the lambda captures keeps "
                  "thread-local data of the thread that made it and is alive "
                  "across a suspension; the coroutine can resume on another "
                  "thread; end its scope before the suspension");
      continue;
    }
    const SourceLocation Loc =
        reportLocation(Scope.Variable->getLocation(), SM);
    if (Loc.isValid())
      diag(Loc, "%0 keeps thread-local data of the thread that made it and "
                "is alive across a suspension; the coroutine can resume on "
                "another thread; end its scope before the suspension")
          << Scope.Variable;
  }
  // In the order of the source, not of the set, so that each compile
  // reports them alike.
  struct CAliveTemporary {
    SourceLocation Loc;
    const Expr *Made;
    const Stmt *Default;
  };
  llvm::SmallVector<CAliveTemporary, 4> Alive;
  for (const auto &[Made, Default] : TemporariesAlive) {
    const SourceLocation Loc = reportLocation(
        Default ? usedLocation(Default) : Index.locationOf(Made), SM);
    if (Loc.isValid())
      Alive.push_back({Loc, Made, Default});
  }
  llvm::sort(Alive, [&](const CAliveTemporary &Left,
                        const CAliveTemporary &Right) {
    if (isBeforeInSource(Left.Loc, Right.Loc, SM))
      return true;
    if (isBeforeInSource(Right.Loc, Left.Loc, SM))
      return false;
    if (Left.Made != Right.Made)
      return isBeforeInSource(Left.Made, Right.Made, Context);
    if (!Left.Default || !Right.Default)
      return !Left.Default && Right.Default;
    return isBeforeInSource(Left.Default, Right.Default, Context);
  });
  for (const CAliveTemporary &Temporary : Alive)
    diag(Temporary.Loc, "a temporary %0 keeps thread-local data of the thread "
                        "that made it and is alive across a suspension; the "
                        "coroutine can resume on another thread; end its "
                        "scope before the suspension")
        << Temporary.Made->getType().getUnqualifiedType();
  // The loops that go on over it, by their range or iterator, and those
  // over it with a suspension in them that can be reached, whatever their
  // iterators are.
  llvm::SmallPtrSet<const CXXForRangeStmt *, 2> ReportedLoops;
  auto ReportLoop = [&](const CXXForRangeStmt *For, SourceLocation Loc) {
    if (!ReportedLoops.insert(For).second)
      return;
    // At the range, or at Loc when the loop has none to point at.
    const Expr *Range = For->getRangeInit();
    const SourceLocation RangeLoc =
        Range ? reportLocation(Range->getBeginLoc(), SM) : SourceLocation();
    if (RangeLoc.isInvalid() && Loc.isInvalid())
      return;
    diag(RangeLoc.isValid() ? RangeLoc : Loc,
         "the loop goes on over thread-local data of the thread that ran "
         "before a suspension; the coroutine can resume on another "
         "thread; loop over a copy, or get it again after the suspension")
        << (Range ? Range->getSourceRange() : SourceRange());
  };
  for (const CXXForRangeStmt *For : Flow.SuspendingLoops)
    ReportLoop(For, SourceLocation());
  for (const auto &[Key, Use] : FirstUses) {
    const auto &[Loc, Name] = Use;
    if (TracksThis && Key == This) {
      diag(Loc, "the object refers to thread-local data of the thread that "
                "ran before the suspension; the coroutine can resume on "
                "another thread; get it again after the suspension");
      continue;
    }
    // What gives the data, used after a suspension in its expression.
    if (Key >= Variables.size()) {
      diag(Loc, "thread-local data gotten here is used after a suspension "
                "later in its expression; the coroutine can resume on "
                "another thread; get it after the suspension");
      continue;
    }
    const VarDecl *Variable = Variables[Key];
    if (const CXXForRangeStmt *For = Loops.lookup(Variable)) {
      ReportLoop(For, Loc);
      continue;
    }
    // By the name used, also of a reference to it or a structured binding.
    diag(Loc, "%0 refers to thread-local data of the thread that ran before "
              "the suspension; the coroutine can resume on another thread; "
              "get it again after the suspension")
        << (Name ? Name : Variable);
  }
}

} // namespace clang::tidy::malterlib
