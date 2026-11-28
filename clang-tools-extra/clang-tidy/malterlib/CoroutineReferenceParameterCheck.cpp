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
/// reference member of them refers to; a copy of a record of them that can
/// refer. Calls and constructions are boundaries decided by the declaration,
/// never by a body (callBoundary): what one given them, a part of them or a
/// borrowed value gives is borrowed when its type can refer (an owner's
/// entry, an iterator, a handle, a view, a record holding one), also of a
/// callee declared DMibReturnsPart, whose part can be an owner's entry; not
/// of one declared DMibStaticStorage on its result. It is borrowed from where
/// it is obtained: used after a suspension that came after that, it can be
/// gone; it may live only in a tracked local, stored anywhere else it is an
/// escape (reportsEscapes).
class CStaticBorrows final : public COriginModel {
public:
  CStaticBorrows(ASTContext &Context,
                 llvm::ArrayRef<const ParmVarDecl *> Parameters)
      : Context(Context), Data(Context, NoLists),
        Parameters(Parameters.begin(), Parameters.end()) {}
  ASTContext &context() const override { return Context; }
  const CProvenance &provenance() const override { return Data.provenance(); }
  // What can hold a borrowed value: a pointer, a reference or a view, also in
  // an array or a record, not only in an owner, which keeps what it owns
  // (holdsBorrowed); of a future, what it gives.
  // Refined by declarations (round 324): a pointer, reference or view member
  // declared DMibStaticStorage can't carry a borrowed value, since what is
  // stored into it is verified static (list B); so a record can refer only
  // when it holds, by containment, a pointer, reference, view or iterator
  // member not declared so; a pointer to a function, which points to code,
  // never.
  bool refers(QualType Type) const override {
    llvm::SmallPtrSet<const RecordDecl *, 8> Seen;
    return refersIn(Type, Seen);
  }
  bool refersIn(QualType Type,
                llvm::SmallPtrSetImpl<const RecordDecl *> &Seen) const {
    if (Type.isNull())
      return false;
    Type = Type.getCanonicalType();
    if (Type->isDependentType())
      return true;
    // A future is the plumbing of what it gives, which is judged where it is
    // awaited (rootAt of the co_await).
    if (!futureValueType(Type).isNull())
      return false;
    if (Type->isFunctionPointerType() || Type->isFunctionReferenceType() ||
        Type->isMemberFunctionPointerType())
      return false;
    if (Type->isPointerType() || Type->isReferenceType() ||
        Type->isMemberPointerType() || Type->isBlockPointerType())
      return true;
    if (const ArrayType *Array = Context.getAsArrayType(Type))
      return refersIn(Array->getElementType(), Seen);
    const auto *Record = Type->getAsCXXRecordDecl();
    if (!Record)
      return false;
    // An owner keeps what it owns (holdsBorrowed); a view or an iterator
    // refers by what it is.
    const EOwnerKind Kind = ownerKindOf(Type, Context);
    if (Kind != EOwnerKind::None && Kind != EOwnerKind::Weak)
      return false;
    if (isDefaultViewType(Type, Context) || isIteratorType(Type))
      return true;
    if (!Record->hasDefinition())
      return true;
    Record = Record->getDefinition();
    if (!Seen.insert(Record).second)
      return false;
    for (const CXXBaseSpecifier &Base : Record->bases())
      if (refersIn(Base.getType(), Seen))
        return true;
    // Not a member declared DMibStaticStorage, nor one of a class declared
    // DMibIntrusiveLink, the links of an intrusive collection (trusted).
    for (const FieldDecl *Field : Record->fields()) {
      const CXXRecordDecl *Class =
          Context.getBaseElementType(Field->getType())->getAsCXXRecordDecl();
      if (!staticStorage(Field) && !(Class && intrusiveLink(Class)) &&
          refersIn(Field->getType(), Seen))
        return true;
    }
    return false;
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
    // What an awaited call given the referent gives, as the call would be
    // judged by what its future gives (the actor call form too, `co_await
    // mp_Backend(&CBackend::fp_Get, _pDescription)`): borrowed when it can
    // refer, obtained where it resumes.
    if (const auto *Await = dyn_cast<CoawaitExpr>(E->IgnoreParens()))
      if (const CallExpr *Call = awaitedCall(Await->getOperand());
          Call && refers(futureValueType(Call->getType())))
        if (const ParmVarDecl *Parameter = givenToCall(Call)) {
          Origins.try_emplace(E, Parameter);
          return EReach::Root;
        }
    if (const ParmVarDecl *Parameter = borrowedBy(E)) {
      Origins.try_emplace(E, Parameter);
      return EReach::Root;
    }
    // A call is never followed into: a boundary (callBoundary).
    if (isa<CXXConstructExpr>(E->IgnoreParens()) ||
        (isa<CallExpr>(E->IgnoreParens()) &&
         !givesItsArgument(cast<CallExpr>(E->IgnoreParens()))))
      return EReach::Stop;
    return EReach::Continue;
  }
  std::optional<bool> callBoundary(const Expr *E) const override {
    E = E->IgnoreParens();
    if (const auto *Call = dyn_cast<CallExpr>(E)) {
      if (givesItsArgument(Call))
        return std::nullopt;
      if (const FunctionDecl *Callee = Call->getDirectCallee();
          Callee && staticStorage(Callee))
        return false;
      // The plumbing of an await gives nothing of its own: what the awaited
      // call gives is obtained where it resumes (rootAt of the co_await).
      if (const auto *Method =
              dyn_cast_or_null<CXXMethodDecl>(Call->getDirectCallee());
          Method && Method->getIdentifier() &&
          (Method->getName() == "await_resume" ||
           Method->getName() == "await_transform"))
        return false;
      if (const FunctionDecl *Callee = Call->getDirectCallee();
          Callee && Callee->getOverloadedOperator() == OO_Coawait)
        return false;
      return canRefer(Call->getType(), Call->isGLValue());
    }
    if (const auto *Construct = dyn_cast<CXXConstructExpr>(E))
      return refers(Construct->getType());
    return std::nullopt;
  }
  bool carries(const Expr *E) const override {
    return canRefer(E->getType(), E->isGLValue());
  }
  bool reportsEscapes() const override { return true; }
  bool givesThrough(const Expr *E) const override {
    const auto *Call = dyn_cast<CallExpr>(E);
    if (!Call || givesItsArgument(Call))
      return false;
    llvm::SmallVector<const Expr *, 4> Given(Call->arguments());
    if (const auto *Member = dyn_cast<CXXMemberCallExpr>(Call))
      Given.push_back(Member->getImplicitObjectArgument());
    for (const Expr *Argument : Given)
      if (const ParmVarDecl *Parameter = givenReferent(Argument)) {
        Origins.try_emplace(E, Parameter);
        return true;
      }
    return false;
  }
  bool copies(const Expr *E) const override {
    const QualType Type = E->getType();
    if (!(Type->isRecordType() || Type->isArrayType()) || !refers(Type))
      return false;
    const ParmVarDecl *Parameter = containedIn(E);
    if (Parameter)
      Origins.try_emplace(E, Parameter);
    return Parameter;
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
  const ParmVarDecl *containedIn(const Expr *E, unsigned Level = 0) const {
    if (!E)
      return nullptr;
    if (const auto It = Contained.find({E, Level}); It != Contained.end())
      return It->second;
    const ParmVarDecl *Found = nullptr;
    bool Other = false;
    bool Ended = false;
    const bool Complete = Data.provenance().reach(
        E, Level,
        [&](const Expr *At, unsigned AtLevel, bool) {
          // Never through a call, a boundary, nor by its body.
          if (const auto *Call = dyn_cast<CallExpr>(At->IgnoreParens());
              (Call && !givesItsArgument(Call)) ||
              isa<CXXConstructExpr>(At->IgnoreParens())) {
            Other = true;
            return EReach::Stop;
          }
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
    Contained[{E, Level}] = Result;
    return Result;
  }
  /// Whether a value of \p Type can refer to anything.
  bool canRefer(QualType Type, bool GLValue) const {
    return GLValue || Type->isPointerType() || Type->isReferenceType() ||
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
    // A construction given it that can refer, a copy of a record of it
    // too, `CView View(*_pHolder)`.
    if (const auto *Construct = dyn_cast<CXXConstructExpr>(E)) {
      if (!refers(Construct->getType()))
        return nullptr;
      for (const Expr *Argument : Construct->arguments())
        if (const ParmVarDecl *Parameter = givenReferent(Argument))
          return Parameter;
      return nullptr;
    }
    // What a call given it gives that can refer, also of a callee declared
    // DMibReturnsPart; not of one declared DMibStaticStorage on its result.
    const auto *Call = dyn_cast<CallExpr>(E);
    if (!Call || givesItsArgument(Call) ||
        !canRefer(Call->getType(), Call->isGLValue()))
      return nullptr;
    if (const FunctionDecl *Callee = Call->getDirectCallee();
        Callee && staticStorage(Callee))
      return nullptr;
    llvm::SmallVector<const Expr *, 4> Given(Call->arguments());
    if (const auto *Member = dyn_cast<CXXMemberCallExpr>(Call))
      Given.push_back(Member->getImplicitObjectArgument());
    for (const Expr *Argument : Given)
      if (const ParmVarDecl *Parameter = givenReferent(Argument))
        return Parameter;
    return nullptr;
  }
  /// The call \p Awaited makes the future of: the call itself, also past a
  /// recognised move, or the one a local future is made with, `auto Future
  /// = mp_Backend(...); co_await fg_Move(Future);`.
  static const CallExpr *awaitedCall(const Expr *Awaited) {
    for (int Depth = 0; Awaited && Depth < 8; ++Depth) {
      Awaited = Awaited->IgnoreImplicit()->IgnoreParens();
      if (const auto *Call = dyn_cast<CallExpr>(Awaited)) {
        if (!givesItsArgument(Call) || Call->getNumArgs() < 1)
          return Call;
        Awaited = Call->getArg(0);
        continue;
      }
      const auto *Ref = dyn_cast<DeclRefExpr>(Awaited);
      const auto *Local = Ref ? dyn_cast<VarDecl>(Ref->getDecl()) : nullptr;
      if (!Local || !Local->hasLocalStorage() || isa<ParmVarDecl>(Local) ||
          !Local->getInit())
        return nullptr;
      Awaited = Local->getInit();
    }
    return nullptr;
  }
  /// The parameter whose referent, or a part of it, \p Call is given.
  const ParmVarDecl *givenToCall(const CallExpr *Call) const {
    llvm::SmallVector<const Expr *, 4> Given(Call->arguments());
    if (const auto *Member = dyn_cast<CXXMemberCallExpr>(Call))
      Given.push_back(Member->getImplicitObjectArgument());
    for (const Expr *Argument : Given)
      if (const ParmVarDecl *Parameter = givenReferent(Argument))
        return Parameter;
    return nullptr;
  }
  /// The parameter whose referent, or a part of it, \p Argument gives a
  /// call: designated, pointed to, or captured by a closure given, `[&] {
  /// return _pHolder->m_pValue; }()`.
  const ParmVarDecl *givenReferent(const Expr *Argument) const {
    if (const ParmVarDecl *Parameter = containedIn(Argument))
      return Parameter;
    // A pointer given by reference, `tp_CParams &&` of an actor call: what
    // it points to.
    if (Argument && Argument->isGLValue() &&
        Argument->getType()->isPointerType())
      if (const ParmVarDecl *Parameter = containedIn(Argument, 1))
        return Parameter;
    const Expr *Closure = Argument ? Argument->IgnoreImplicit() : nullptr;
    if (const auto *Ref = dyn_cast_or_null<DeclRefExpr>(Closure))
      if (const auto *Local = dyn_cast<VarDecl>(Ref->getDecl());
          Local && Local->hasLocalStorage() && Local->getInit())
        Closure = Local->getInit()->IgnoreImplicit();
    const auto *Lambda = dyn_cast_or_null<LambdaExpr>(Closure);
    if (!Lambda)
      return nullptr;
    for (const LambdaCapture &Capture : Lambda->captures()) {
      if (!Capture.capturesVariable())
        continue;
      const auto *Captured = dyn_cast<VarDecl>(Capture.getCapturedVar());
      if (const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(Captured);
          Parameter && Parameters.contains(Parameter))
        return Parameter;
      if (Captured && Captured->hasLocalStorage() && Captured->getInit())
        if (const ParmVarDecl *Parameter = containedIn(Captured->getInit()))
          return Parameter;
    }
    return nullptr;
  }

  ASTContext &Context;
  const CThreadLocalLists NoLists;
  const CThreadLocalData Data;
  llvm::SmallPtrSet<const ParmVarDecl *, 2> Parameters;
  mutable llvm::DenseMap<std::pair<const Expr *, unsigned>, const ParmVarDecl *>
      Contained;
  mutable llvm::DenseMap<const Expr *, const ParmVarDecl *> Origins;
};

} // namespace

/// Of each parameter of \p Function declared `DMibStaticStorage`, a
/// pointer or a reference, where a value borrowed from it (CStaticBorrows)
/// is first used after a suspension that came after it was obtained, in the
/// order of the source, by one flow of the function (runOriginFlow).
namespace {
/// Of a parameter declared DMibStaticStorage, where a value borrowed from it
/// is first used after a suspension that came after it was obtained, and
/// where one is first stored where it isn't followed.
struct CStaticBorrowUse {
  SourceLocation Use;
  SourceLocation Escape;
};
} // namespace

static llvm::DenseMap<const ParmVarDecl *, CStaticBorrowUse>
staticBorrowUses(const FunctionDecl *Function, const LambdaExpr *Lambda,
                 llvm::ArrayRef<const ParmVarDecl *> Parameters,
                 ASTContext &Context) {
  llvm::DenseMap<const ParmVarDecl *, CStaticBorrowUse> Uses;
  if (Parameters.empty())
    return Uses;
  const CStaticBorrows Model(Context, Parameters);
  COriginFlow Flow;
  runOriginFlow(Function, Lambda, Model, Flow);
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
  auto ParametersOf = [&](unsigned Key) {
    llvm::SmallPtrSet<const ParmVarDecl *, 2> Borrowed;
    llvm::DenseSet<unsigned> Seen;
    if (Key >= Flow.nTracked)
      From(Flow.KeyRoots[Key - Flow.nTracked], Borrowed, Seen);
    else if (Key < Flow.Variables.size() && Seen.insert(Key).second)
      for (const Expr *Given : Flow.Definitions[Key])
        From(Given, Borrowed, Seen);
    return Borrowed;
  };
  auto First = [&](SourceLocation &At, SourceLocation Loc) {
    if (Loc.isValid() &&
        (At.isInvalid() || SM.isBeforeInTranslationUnit(Loc, At)))
      At = Loc;
  };
  for (const auto &[Key, Use] : Flow.FirstUses)
    for (const ParmVarDecl *Parameter : ParametersOf(Key))
      First(Uses[Parameter].Use, Use.first);
  for (const COriginFlow::CEscape &Escape : Flow.Escapes)
    for (const ParmVarDecl *Parameter : ParametersOf(Escape.Key))
      First(Uses[Parameter].Escape,
            reportLocation(Escape.At->getBeginLoc(), SM));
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
  const auto *Matched = Result.Nodes.getNodeAs<LambdaExpr>("lambda");
  for (const FunctionDecl *Body :
       Instantiations.bodiesOf(Function, *Result.Context)) {
    std::optional<InstantiationScope> Scope;
    if (Body != Function)
      Scope.emplace(*this, Body);
    // Of a lambda, its captures too (staticBorrowUses).
    const LambdaExpr *LambdaOf =
        Matched && Body == Function
            ? Matched
            : (Matched ? Instantiations.lambdaOf(Body, *Result.Context)
                       : nullptr);
    checkFunction(Body, LambdaOf, *Result.Context);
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
    const FunctionDecl *Function, const LambdaExpr *LambdaOf,
    ASTContext &Context) {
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
  std::optional<llvm::DenseMap<const ParmVarDecl *, CStaticBorrowUse>>
      StaticUses;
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
        StaticUses = staticBorrowUses(Function, LambdaOf, Static, Context);
      }
      const CStaticBorrowUse Borrowed = StaticUses->lookup(Parameter);
      if (Borrowed.Use.isValid()) {
        Arguments(diag(Loc, UsedAfterSuspension));
        NoteArguments(diag(Borrowed.Use, UsedHere, DiagnosticIDs::Note));
      }
      // Stored where it isn't followed: reported where stored.
      if (Borrowed.Escape.isValid())
        diag(Borrowed.Escape,
             "TCFuture coroutine %0 stores here what it obtains from %1 by "
             "leaving what it points or refers to, which the caller can let "
             "go while it is suspended, where it isn't followed; keep it in "
             "a local, or take the data by value")
            << diagnosticDecl(Function) << Parameter;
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
