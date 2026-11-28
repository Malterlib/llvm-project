//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "CoroutineReferenceParameterCheck.h"
#include "../utils/OptionsUtils.h"
#include "ActorAnnotations.h"
#include "CoroutineUtils.h"
#include "HeldData.h"
#include "NamingUtils.h"
#include "OriginFlow.h"
#include "RunsToCompletion.h"
#include "StorageModel.h"
#include "clang/AST/ASTContext.h"
#include "clang/AST/ASTLambda.h"
#include "clang/AST/DeclTemplate.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"

using namespace clang::ast_matchers;

namespace clang::tidy::malterlib {

CoroutineReferenceParameterCheck::CoroutineReferenceParameterCheck(
    StringRef Name, ClangTidyContext *Context)
    : MalterlibCheck(Name, Context),
      ViewTypes(utils::options::parseStringList(
          listOption("ViewTypes", CVocabulary::builtIn("ViewTypes")))),
      CheckPointers(boolOption("CheckPointers", true)) {}

void CoroutineReferenceParameterCheck::storeCheckOptions(
    ClangTidyOptions::OptionMap &Opts) {
  Options.store(Opts, "ViewTypes",
                utils::options::serializeStringList(ViewTypes));
  Options.store(Opts, "CheckPointers", CheckPointers);
}

void CoroutineReferenceParameterCheck::registerMatchers(MatchFinder *Finder) {
  Finder->addMatcher(functionDecl(isDefinition()).bind("function"), this);
  // Lambda call operators are reached through their expressions.
  Finder->addMatcher(lambdaExpr().bind("lambda"), this);
}

bool CoroutineReferenceParameterCheck::isViewType(
    QualType Type, const ASTContext &Context) const {
  return matchesTypeName(Type, ViewTypes, Context);
}

/// Whether \p Type points or refers to an object that coroutines may use like
/// `this`: of an actor, its internals, or a class that allows it.
static bool refersToSafeThisClass(QualType Type) {
  const QualType Pointee = Type->isReferenceType() || Type->isPointerType()
                               ? Type->getPointeeType()
                               : QualType();
  return !Pointee.isNull() &&
         isKnownSafeThisClass(Pointee->getAsCXXRecordDecl());
}

/// Whether \p Type points or refers to an object that coroutines may use like
/// `this`: of an actor, its internals, or a class that allows it.
static bool refersToSafeThisClass(QualType Type);

namespace {

/// What a coroutine borrows from its parameters declared `DMibStaticStorage`,
/// to the shared flow (COriginModel): such a parameter, a pointer or a
/// reference, and what it points or refers to and what is in that by
/// containment, its by-value members and the elements of its arrays, also
/// through a local reference or pointer to them, are never gone. What is
/// borrowed is a value obtained from them by leaving containment: a pointer
/// loaded from them, unless its member is declared so itself; what a
/// reference member of them refers to; what a call given them gives, when
/// that can refer to anything (an owner's entry, an iterator, a handle, a
/// view), unless it is declared to give a part of what it is given
/// (DMibReturnsPart) or what has static storage duration; a copy of a
/// record of them that can refer. It is borrowed from where it is
/// obtained: used after a suspension that came after that, it can be gone.
class CStaticBorrows final : public COriginModel {
public:
  CStaticBorrows(ASTContext &Context,
                 llvm::ArrayRef<const ParmVarDecl *> Parameters)
      : Context(Context), Data(Context, NoLists),
        Parameters(Parameters.begin(), Parameters.end()) {}
  ASTContext &context() const override { return Context; }
  const CProvenance &provenance() const override { return Data.provenance(); }
  // What can hold a borrowed value: a pointer or a reference, also an array
  // of them, or a record that holds one or can refer to anything.
  bool refers(QualType Type) const override {
    return forEachHeld(Type, [&](const CHeld &Part) {
      switch (Part.Kind) {
      case EHeld::Pointer:
      case EHeld::Reference:
        return EVisit::Found;
      case EHeld::Record:
        return isIteratorType(Part.Type) || canReferBack(Part.Type, Context)
                   ? EVisit::Found
                   : EVisit::Descend;
      case EHeld::MemberPointer:
      case EHeld::BlockPointer:
      case EHeld::Dependent:
      case EHeld::Opaque:
        return EVisit::Skip;
      }
      return EVisit::Skip;
    });
  }
  // Nothing is borrowed from the start, nor is a scope of the data.
  bool isType(QualType) const override { return false; }
  bool isScopeType(QualType) const override { return false; }
  bool isHandler(const CXXRecordDecl *) const override { return false; }
  const VarDecl *boundLocal(const VarDecl *Reference) const override {
    return Data.boundLocal(Reference);
  }
  CCaptured capturedBy(const LambdaCapture &Capture,
                       const Expr *Init) const override {
    return Data.capturedBy(Capture, Init);
  }
  bool isDataAt(const Expr *E, unsigned Level) const override {
    return rootAt(E, Level) == EReach::Root;
  }
  bool isData(const Expr *) const override { return false; }
  bool pointsTo(const Expr *) const override { return false; }
  EReach rootAt(const Expr *E, unsigned Level) const override {
    if (const ParmVarDecl *Parameter = borrowedBy(E)) {
      Origins.try_emplace(E, Parameter);
      return EReach::Root;
    }
    if (const auto *Call = dyn_cast<CallExpr>(E->IgnoreParens());
        Call && Call->getDirectCallee() &&
        staticStorage(Call->getDirectCallee()))
      return EReach::Stop;
    return EReach::Continue;
  }
  bool givesData(const Expr *E) const override {
    return rootAt(E, 0) == EReach::Root;
  }
  void setObjectCopied(bool, const DeclContext *) const override {}
  bool tracksRecords() const override { return true; }

  /// The parameter whose borrowed value \p E, which a flow made a root, is
  /// obtained from.
  const ParmVarDecl *originOf(const Expr *E) const { return Origins.lookup(E); }

private:
  /// The parameter declared so whose referent, or a part of it by
  /// containment, \p E designates, as a glvalue, or points to, as a pointer,
  /// on each way provenance has (reach): reached at the parameter where it
  /// points or refers to it, never past a pointer loaded on the way.
  const ParmVarDecl *containedIn(const Expr *E) const {
    if (!E)
      return nullptr;
    if (const auto It = Contained.find(E); It != Contained.end())
      return It->second;
    const ParmVarDecl *Found = nullptr;
    bool Other = false;
    bool Ended = false;
    const bool Complete = Data.provenance().reach(
        E, 0,
        [&](const Expr *At, unsigned AtLevel, bool) {
          const auto *Ref = dyn_cast<DeclRefExpr>(At->IgnoreParens());
          const auto *Parameter =
              Ref ? dyn_cast<ParmVarDecl>(Ref->getDecl()) : nullptr;
          if (!Parameter || !Parameters.contains(Parameter))
            return EReach::Continue;
          if (AtLevel != (Parameter->getType()->isPointerType() ? 1u : 0u) ||
              (Found && Found != Parameter))
            Other = true;
          Found = Parameter;
          return EReach::Root;
        },
        &Ended);
    const ParmVarDecl *Result = Complete && !Ended && !Other ? Found : nullptr;
    Contained[E] = Result;
    return Result;
  }
  /// Whether a value of \p Type can refer to anything.
  bool canRefer(QualType Type, bool GLValue) const {
    return GLValue || Type->isPointerType() || Type->isReferenceType() ||
           Type->isMemberPointerType() ||
           ((Type->isRecordType() || Type->isArrayType()) && refers(Type));
  }
  /// The parameter \p E obtains a value from by leaving containment.
  const ParmVarDecl *borrowedBy(const Expr *E) const {
    E = E->IgnoreParens();
    // A pointer loaded from it, not one declared so itself.
    if (const auto *Load = dyn_cast<ImplicitCastExpr>(E);
        Load && Load->getCastKind() == CK_LValueToRValue &&
        Load->getSubExpr()->getType()->isPointerType()) {
      const auto *Member =
          dyn_cast<MemberExpr>(Load->getSubExpr()->IgnoreParenImpCasts());
      if (Member && staticStorage(Member->getMemberDecl()))
        return nullptr;
      return containedIn(Load->getSubExpr());
    }
    // What a reference member of it refers to.
    if (const auto *Member = dyn_cast<MemberExpr>(E);
        Member && isa<FieldDecl>(Member->getMemberDecl()) &&
        Member->getMemberDecl()->getType()->isReferenceType())
      return containedIn(Member->getBase());
    // A copy of a record of it that can refer.
    if (const auto *Copy = dyn_cast<CXXConstructExpr>(E);
        Copy && Copy->getConstructor() &&
        Copy->getConstructor()->isCopyOrMoveConstructor() &&
        Copy->getNumArgs() >= 1 && refers(Copy->getType()))
      return containedIn(Copy->getArg(0));
    // What a call given it gives that can refer.
    const auto *Call = dyn_cast<CallExpr>(E);
    if (!Call || !canRefer(Call->getType(), Call->isGLValue()))
      return nullptr;
    if (const FunctionDecl *Callee = Call->getDirectCallee();
        Callee && staticStorage(Callee))
      return nullptr;
    if (!returnedParts(Call).empty())
      return nullptr;
    llvm::SmallVector<const Expr *, 4> Given(Call->arguments());
    if (const auto *Member = dyn_cast<CXXMemberCallExpr>(Call))
      Given.push_back(Member->getImplicitObjectArgument());
    for (const Expr *Argument : Given)
      if (const ParmVarDecl *Parameter = containedIn(Argument))
        return Parameter;
    return nullptr;
  }

  ASTContext &Context;
  const CThreadLocalLists NoLists;
  const CThreadLocalData Data;
  llvm::SmallPtrSet<const ParmVarDecl *, 2> Parameters;
  mutable llvm::DenseMap<const Expr *, const ParmVarDecl *> Contained;
  mutable llvm::DenseMap<const Expr *, const ParmVarDecl *> Origins;
};

} // namespace

/// Of each parameter of \p Function declared `DMibStaticStorage`, a
/// pointer or a reference, where a value borrowed from it (CStaticBorrows)
/// is first used after a suspension that came after it was obtained, in the
/// order of the source, by one flow of the function (runOriginFlow).
static llvm::DenseMap<const ParmVarDecl *, SourceLocation>
staticBorrowUses(const FunctionDecl *Function,
                 llvm::ArrayRef<const ParmVarDecl *> Parameters,
                 ASTContext &Context) {
  llvm::DenseMap<const ParmVarDecl *, SourceLocation> Uses;
  if (Parameters.empty())
    return Uses;
  const CStaticBorrows Model(Context, Parameters);
  COriginFlow Flow;
  runOriginFlow(Function, nullptr, Model, Flow);
  if (!Flow.Ran)
    return Uses;
  llvm::DenseMap<const VarDecl *, unsigned> Tracked;
  for (unsigned i = 0; i < Flow.Variables.size(); ++i)
    Tracked[Flow.Variables[i]] = i;
  // The parameters what a key refers to is borrowed from: of an expression
  // that gives it, that expression's, else what is in it; of a tracked
  // variable, what each value it is given is borrowed from.
  TCRecursive<void(const Stmt *, llvm::SmallPtrSetImpl<const ParmVarDecl *> &,
                   llvm::DenseSet<unsigned> &)>
      From = [&](const Stmt *S,
                 llvm::SmallPtrSetImpl<const ParmVarDecl *> &Into,
                 llvm::DenseSet<unsigned> &Seen) {
        if (!S)
          return;
        if (const auto *E = dyn_cast<Expr>(S))
          if (const ParmVarDecl *Parameter = Model.originOf(E)) {
            Into.insert(Parameter);
            return;
          }
        if (const auto *Ref = dyn_cast<DeclRefExpr>(S))
          if (const auto *Variable = dyn_cast<VarDecl>(Ref->getDecl()))
            if (const auto It = Tracked.find(Variable);
                It != Tracked.end() && Seen.insert(It->second).second)
              for (const Expr *Given : Flow.Definitions[It->second])
                From(Given, Into, Seen);
        for (const Stmt *Child : S->children())
          From(Child, Into, Seen);
      };
  const SourceManager &SM = Context.getSourceManager();
  for (const auto &[Key, Use] : Flow.FirstUses) {
    llvm::SmallPtrSet<const ParmVarDecl *, 2> Borrowed;
    llvm::DenseSet<unsigned> Seen;
    if (Key >= Flow.nTracked)
      From(Flow.KeyRoots[Key - Flow.nTracked], Borrowed, Seen);
    else if (Key < Flow.Variables.size() && Seen.insert(Key).second)
      for (const Expr *Given : Flow.Definitions[Key])
        From(Given, Borrowed, Seen);
    for (const ParmVarDecl *Parameter : Borrowed) {
      auto [It, Inserted] = Uses.try_emplace(Parameter, Use.first);
      if (!Inserted && SM.isBeforeInTranslationUnit(Use.first, It->second))
        It->second = Use.first;
    }
  }
  return Uses;
}

const Stmt *CoroutineReferenceParameterCheck::borrowedUse(
    const FunctionDecl *Function, const ParmVarDecl *Parameter,
    ASTContext &Context, CLifetimeUse *Found) const {
  const QualType Type = Parameter->getType();
  const bool Reference = Type->isReferenceType();
  const bool Pointer = Type->isPointerType() && !Type->isFunctionPointerType();
  if (!Reference && !(CheckPointers && Pointer) && !isViewType(Type, Context))
    return nullptr;
  // A pointer or reference to an actor, its internals or a class that allows
  // it is used like `this`, and a function doesn't go away.
  if (refersToSafeThisClass(Type) ||
      (Reference && Type->getPointeeType()->isFunctionType()))
    return nullptr;
  // A coroutine runs in its call until it first suspends, while the caller
  // still has the data.
  // Not to read only what is its own, of a view taken by value,
  // `Text.f_GetLen()`, which is in the frame.
  auto IsParameter = [&](const Stmt *S) {
    return isReferenceTo(S, Parameter) &&
           !readsOnlyOwnPart(S, Parameter, Parameter->getType(), Context);
  };
  // What a pointer or view parameter points to is the borrowed data.
  auto IsView = [&](QualType Type) { return isViewType(Type, Context); };
  BorrowRoots Roots{IsParameter, /*PointerValues=*/true, IsView};
  // A function that runs to completion is joined by its callers, which keep
  // what its parameters refer to until then: only its result can keep it
  // longer.
  Roots.Joined = isJoinedByCallers(Function);
  Roots.Decl = Parameter;
  // What it refers to where it is used, alive there when the frame holds a
  // keeper of it by value, a parameter or a local in scope (Rule K).
  Roots.AskKeepers = true;
  Roots.Found = Found;
  return firstUseAfterSuspension(Function, IsParameter, Context, &Roots);
}

void CoroutineReferenceParameterCheck::check(
    const MatchFinder::MatchResult &Result) {
  // Nothing in a translation unit with an error that stops it from compiling
  // (hasUncompilableErrors): no flow is built there, and what the errors leave
  // can't be relied on.
  if (hasUncompilableErrors(*Result.Context))
    return;
  if (Repeated.repeated(Result))
    return;
  const FunctionDecl *Function =
      Result.Nodes.getNodeAs<FunctionDecl>("function");
  if (Function && isLambdaCallOperator(Function))
    return;
  if (const auto *Lambda = Result.Nodes.getNodeAs<LambdaExpr>("lambda"))
    Function = Lambda->getCallOperator();
  if (!Function)
    return;
  // What a template is instantiated as, not the template, whose types and
  // calls its instantiations tell.
  for (const FunctionDecl *Body :
       Instantiations.bodiesOf(Function, *Result.Context)) {
    std::optional<InstantiationScope> Scope;
    if (Body != Function)
      Scope.emplace(*this, Body);
    checkFunction(Body, *Result.Context);
  }
}

/// The reports of the check that say the data a parameter refers to may be
/// gone (reportLifetime).
static constexpr llvm::StringLiteral ActorCallDataGone =
    "TCFuture coroutine %0 is a member function of actor %1 and takes %2, "
    "whose data can be gone when an actor call starts the coroutine, after "
    "the call returns; take the data by value";
static constexpr llvm::StringLiteral UsedAfterSuspension =
    "TCFuture coroutine %0 uses %1 after a suspension, but it takes it as %2, "
    "which refers to data the caller owns, which can be gone by then; use it "
    "only before the first suspension, take the data by value, or return a "
    "TCUnsafeFuture";
static constexpr llvm::StringLiteral UsedHere =
    "%0 is used here after a suspension, or in a way that keeps a reference "
    "to it";

void CoroutineReferenceParameterCheck::checkFunction(
    const FunctionDecl *Function, ASTContext &Context) {
  if (!isCoroutine(Function) || !isProtectedCoroutine(Function))
    return;
  // Each use of a parameter asks what it does to the storage again, through
  // the same names and places of the body: shared until the body is checked.
  const CStorageUsesScope SharedUses(Context);
  // Actor calls move the arguments of a member function of an actor into its
  // coroutine once, so it can't take references.
  const auto *Method = dyn_cast<CXXMethodDecl>(Function);
  const CXXRecordDecl *ActorClass =
      Method && !Method->isStatic() && !isLambdaCallOperator(Method) &&
              isActorCallClass(Method->getParent())
          ? Method->getParent()
          : nullptr;

  // The first use of \p Parameter in the body, other than in what isn't evaluated,
  // in the copies of the parameters into the frame, which every coroutine
  // makes, or to read only what is its own, `Text.f_GetLen()`. Assigning a
  // pointer, `_pValue = &m_Value`, doesn't use what it was given, and neither
  // does what reads it after it is assigned on every path.
  auto UsedIn = [&](const ParmVarDecl *Parameter) {
    const Stmt *Body = Function->getBody();
    if (const auto *Coroutine = dyn_cast_or_null<CoroutineBodyStmt>(Body))
      Body = Coroutine->getBody();
    const bool Value = !Parameter->getType()->isReferenceType();
    // Also through a cast to a reference to it, `static_cast<int
    // *&>(_pValue)`, and a local reference bound to it, `auto &pCursor =
    // _pValue`, which binding doesn't read.
    llvm::SmallPtrSet<const VarDecl *, 2> Aliases;
    auto Names = [&](const Expr *E) {
      E = E->IgnoreParenImpCasts();
      while (const auto *Cast = dyn_cast<ExplicitCastExpr>(E)) {
        if (!Cast->isGLValue())
          break;
        E = Cast->getSubExpr()->IgnoreParenImpCasts();
      }
      return dyn_cast<DeclRefExpr>(E);
    };
    auto IsParameter = [&](const Expr *E) {
      const DeclRefExpr *Ref = Names(E);
      return Ref && (Ref->getDecl() == Parameter ||
                     Aliases.contains(dyn_cast<VarDecl>(Ref->getDecl())));
    };
    {
      TCRecursive<void(const Stmt *)> FindAliases = [&](const Stmt *S) {
        if (!S)
          return;
        if (const auto *Declaration = dyn_cast<DeclStmt>(S))
          for (const Decl *D : Declaration->decls())
            if (const auto *Alias = dyn_cast<VarDecl>(D);
                Alias && Alias->hasLocalStorage() && Alias->getInit() &&
                Alias->getType()->isLValueReferenceType() &&
                !Alias->getType().getNonReferenceType().isConstQualified() &&
                IsParameter(Alias->getInit()))
              Aliases.insert(Alias);
        for (const Stmt *Child : keptChildren(S))
          FindAliases(Child);
      };
      FindAliases(Body);
    }
    // After a statement of the body that assigns it, `_pValue = &m_Value;`,
    // also as what an `if`, a `switch` or a `for` starts with, `if (_pValue =
    // mp_Items.f_FindEqual(1); _pValue)`, which every use after it is past,
    // unless a label lets a jump go back before it, it has that value: found
    // once, not for each use.
    const SourceManager &SM = Context.getSourceManager();
    SourceLocation AssignedBy;
    if (const auto *Block = dyn_cast_or_null<CompoundStmt>(Body);
        Block && Value) {
      TCRecursive<bool(const Stmt *)> HasLabel = [&](const Stmt *S) {
        return S &&
               (isa<LabelStmt>(S) || llvm::any_of(childrenOnce(S), HasLabel));
      };
      if (!HasLabel(Block))
        for (const Stmt *Statement : Block->body()) {
          if (const auto *If = dyn_cast<IfStmt>(Statement); If && If->getInit())
            Statement = If->getInit();
          else if (const auto *Switch = dyn_cast<SwitchStmt>(Statement);
                   Switch && Switch->getInit())
            Statement = Switch->getInit();
          else if (const auto *For = dyn_cast<ForStmt>(Statement);
                   For && For->getInit())
            Statement = For->getInit();
          const auto *Assign = dyn_cast<BinaryOperator>(Statement);
          if (Assign && Assign->getOpcode() == BO_Assign &&
              IsParameter(Assign->getLHS())) {
            AssignedBy = Assign->getEndLoc();
            break;
          }
        }
    }
    // A lambda that captures it by reference, `[&_pValue] { return *_pValue;
    // }`, reads it where it is called: not before the statement that assigns
    // it when each call is after it.
    auto RunsOnlyAfterAssigned = [&](const LambdaExpr *Lambda) {
      if (AssignedBy.isInvalid() ||
          llvm::none_of(Lambda->captures(), [&](const LambdaCapture &Capture) {
            return Capture.capturesVariable() &&
                   Capture.getCapturedVar() == Parameter &&
                   Capture.getCaptureKind() == LCK_ByRef;
          }))
        return false;
      const auto Consumers = closureConsumers(Lambda, Context, {});
      return !Consumers.empty() && isCalledInScope(Consumers) &&
             llvm::all_of(Consumers, [&](const ClosureConsumer &Consumer) {
               return SM.isBeforeInTranslationUnit(
                   AssignedBy, Consumer.Site->getBeginLoc());
             });
    };
    llvm::SmallVector<const Expr *, 4> Used;
    TCRecursive<void(const Stmt *)> Visit = [&](const Stmt *S) {
      if (!S || hasUnevaluatedOperands(S))
        return;
      if (AssignedBy.isValid() &&
          SM.isBeforeInTranslationUnit(AssignedBy, S->getBeginLoc()))
        return;
      if (const auto *Lambda = dyn_cast<LambdaExpr>(S);
          Lambda && RunsOnlyAfterAssigned(Lambda))
        return;
      if (const auto *Assign = dyn_cast<BinaryOperator>(S);
          Value && Assign && Assign->getOpcode() == BO_Assign &&
          IsParameter(Assign->getLHS()))
        return Visit(Assign->getRHS());
      // Binding a reference to it reads nothing.
      if (const auto *Declaration = dyn_cast<DeclStmt>(S);
          Declaration && llvm::all_of(Declaration->decls(), [&](const Decl *D) {
            return Aliases.contains(dyn_cast<VarDecl>(D));
          }))
        return;
      if (const auto *Ref = dyn_cast<DeclRefExpr>(S);
          Ref &&
          (Ref->getDecl() == Parameter ||
           Aliases.contains(dyn_cast<VarDecl>(Ref->getDecl()))) &&
          !readsOnlyOwnPart(Ref, Parameter, Parameter->getType(), Context)) {
        const Expr *Assigned =
            Value ? assignedValueAt(Parameter, Ref) : nullptr;
        if (!Assigned || Assigned == Parameter->getInit())
          Used.push_back(Ref);
      }
      for (const Stmt *Child : evaluatedChildren(S, Context))
        Visit(Child);
    };
    Visit(Body);
    return Used;
  };

  // Of the parameters declared DMibStaticStorage, by one flow of the
  // function, made when the first is asked.
  std::optional<llvm::DenseMap<const ParmVarDecl *, SourceLocation>> StaticUses;
  for (const ParmVarDecl *Parameter : Function->parameters()) {
    // The explicit object of a member function of an actor, `this CApp
    // &_Self`, is its object, like `this`, which the actor keeps.
    if (Parameter->isExplicitObjectParameter() && ActorClass)
      continue;
    const QualType Type = Parameter->getType();
    const bool Reference = Type->isReferenceType();
    const bool Pointer = Type->isPointerType() && !Type->isFunctionPointerType();
    if (!Reference && !(CheckPointers && Pointer) && !isViewType(Type, Context))
      continue;
    // Declared to point or refer to what is null or has static storage
    // duration (DMibStaticStorage), which is never gone, as
    // malterlib-actor-phase verifies; but of a member function of an actor, a
    // reference refers to the copy an actor call makes of what it is given.
    // Of a pointer, only what it points to: what is loaded from that is
    // followed (borrowedUse).
    // Of either, only what it points or refers to itself: what is reached
    // from that by leaving containment is followed (borrowedUse).
    const bool PastStatic = (Pointer || Reference) && staticStorage(Parameter);
    const SourceLocation Loc = reportLocation(
        Parameter->getIdentifier() ? Parameter->getLocation()
                                   : Parameter->getBeginLoc(),
        Context.getSourceManager());
    if (Loc.isInvalid())
      continue;
    if (Reference && ActorClass) {
      diag(Loc, "TCFuture coroutine %0 is a member function of actor %1 and "
                "takes %2; actor calls move the arguments into the coroutine "
                "once, so take it by value")
          << diagnosticDecl(Function) << diagnosticDecl(ActorClass)
          << diagnosticType(Type, Context);
      continue;
    }
    // A pointer or view of one, which an actor call copies into the coroutine
    // that it starts later, after what it points to can be gone, unless it is
    // to an actor or what allows it, which is used like `this`.
    // Not when a parameter held by value keeps it from the call on, a keeper
    // of what it refers to (Rule K in the context of the frame without its
    // locals, which are made when the coroutine starts).
    if (ActorClass && !refersToSafeThisClass(Type) && !PastStatic) {
      // Each use, in the context where it is (useContext), until one isn't
      // alive.
      for (const Expr *Used : UsedIn(Parameter)) {
        CLifetimeUse Of;
        Of.Use = Used;
        auto Arguments = [&](const MalterlibDiagnostic &Diag) {
          Diag << diagnosticDecl(Function) << diagnosticDecl(ActorClass)
               << diagnosticType(Type, Context);
        };
        if (reportLifetime(*this, Of, Context,
                           {Loc, ActorCallDataGone, Arguments}))
          break;
      }
      continue;
    }
    auto Arguments = [&](const MalterlibDiagnostic &Diag) {
      Diag << diagnosticDecl(Function) << Parameter
           << diagnosticType(Type, Context);
    };
    auto NoteArguments = [&](const MalterlibDiagnostic &Diag) {
      Diag << Parameter;
    };
    // Of one declared DMibStaticStorage, a value borrowed from it by leaving
    // containment, used after a suspension that came after it was obtained
    // (staticBorrowUses), unless the callers join it.
    if (PastStatic) {
      if (isJoinedByCallers(Function))
        continue;
      if (!StaticUses) {
        llvm::SmallVector<const ParmVarDecl *, 2> Static;
        for (const ParmVarDecl *Each : Function->parameters())
          if ((Each->getType()->isReferenceType() ||
               (Each->getType()->isPointerType() &&
                !Each->getType()->isFunctionPointerType())) &&
              staticStorage(Each))
            Static.push_back(Each);
        StaticUses = staticBorrowUses(Function, Static, Context);
      }
      const SourceLocation UseLoc = StaticUses->lookup(Parameter);
      if (UseLoc.isInvalid())
        continue;
      Arguments(diag(Loc, UsedAfterSuspension));
      NoteArguments(diag(UseLoc, UsedHere, DiagnosticIDs::Note));
      continue;
    }
    CLifetimeUse Found;
    const Stmt *Use = borrowedUse(Function, Parameter, Context, &Found);
    if (!Use)
      continue;
    if (Found.Use) {
      reportLifetime(*this, Found, Context,
                     {Loc, UsedAfterSuspension, Arguments, UsedHere,
                      NoteArguments});
      continue;
    }
    // What the result keeps, told in the context of the result
    // (resultUses), not of one use.
    Arguments(diag(Loc, UsedAfterSuspension));
    NoteArguments(diag(Use->getBeginLoc(), UsedHere, DiagnosticIDs::Note));
  }
}

} // namespace clang::tidy::malterlib
