//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_COROUTINEUTILS_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_COROUTINEUTILS_H

#include "NamingUtils.h"
#include "StorageModel.h"
#include "clang/AST/DeclCXX.h"
#include "clang/AST/Expr.h"
#include "clang/AST/ExprCXX.h"
#include "clang/AST/ParentMapContext.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"
#include "clang/Analysis/CFG.h"
#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/BitVector.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/STLFunctionalExtras.h"
#include "llvm/ADT/SetVector.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringRef.h"
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace clang {
class CFG;
class CFGBlock;
} // namespace clang

namespace clang::tidy::malterlib {

/// A question about classes that is true of one where something in it says so,
/// or where it is true of a class that this one leads to: each class is asked
/// once, whatever asks. The key is the class, with what is asked of it where
/// that differs. An answer that rests on a class that is still being asked isn't
/// remembered until that one is answered; then it is that one's, as each of the
/// two leads to the other.
template <typename t_CKey> class TCClassQuestion {
public:
  /// \p Ask asks the class itself, and by this function those that it leads to.
  template <typename t_FAsk> bool ask(t_CKey Class, t_FAsk &&Ask) {
    if (const auto It = Answers.find(Class); It != Answers.end())
      return It->second;
    const unsigned iClass = Open.size();
    if (const auto [It, bNew] = Order.try_emplace(Class, iClass); !bNew) {
      iLowest = std::min(iLowest, It->second);
      return false;
    }
    Open.push_back(Class);
    const unsigned iOuter = std::exchange(iLowest, iClass);
    const bool bAnswer = Ask();
    // (Where it is true all since are true: they lead back to it, or to one
    // that it is asked for, which is then true as well.)
    if (bAnswer || iLowest == iClass) {
      while (Open.size() > iClass) {
        Answers[Open.back()] = bAnswer;
        Order.erase(Open.pop_back_val());
      }
      iLowest = iOuter;
    } else
      iLowest = std::min(iOuter, iLowest);
    return bAnswer;
  }

private:
  llvm::DenseMap<t_CKey, bool> Answers;
  /// Those without an answer, in the order they were met, and where each is.
  llvm::SmallVector<t_CKey, 8> Open;
  llvm::DenseMap<t_CKey, unsigned> Order;
  /// The first of them that what is asked now leads back to.
  unsigned iLowest = ~0u;
};
using CClassQuestion = TCClassQuestion<const CXXRecordDecl *>;

/// Answers that can lead back to each other: what locals hold that are given
/// each other's values in a loop. Each is a function of its key alone, and only
/// grows as those it asks grow: from \p Open, which nothing was told of yet,
/// which a step hands on as it is and never takes for an answer. Those that lead
/// to each other are worked out again until none of them grows, so what they are
/// doesn't depend on which was asked first; one still open then is \p Nothing.
/// Only what read a value that grew is worked out again. Questions that ask each
/// other share one of these.
template <typename t_CKey, typename t_CValue> class TCCycleMemo {
public:
  using FWorkOut = std::function<t_CValue(const t_CKey &)>;
  using FJoin = t_CValue (*)(t_CValue, t_CValue);
  TCCycleMemo(FWorkOut fWorkOut, FJoin fJoin, t_CValue Open, t_CValue Nothing)
      : fWorkOut(std::move(fWorkOut)), fJoin(fJoin), OpenValue(Open),
        Nothing(Nothing) {}
  TCCycleMemo(const TCCycleMemo &) = delete;
  TCCycleMemo &operator=(const TCCycleMemo &) = delete;

  t_CValue get(const t_CKey &Key) {
    if (const auto It = Decided.find(Key); It != Decided.end())
      return It->second;
    const unsigned iKey = Asked.size();
    if (const auto [It, bNew] = Order.try_emplace(Key, iKey); !bNew) {
      iLowest = std::min(iLowest, It->second);
      Asked[It->second].Readers.insert(iCurrent);
      return Asked[It->second].Value;
    }
    Asked.push_back({Key, OpenValue, {}});
    const unsigned iOuter = std::exchange(iLowest, iKey);
    workOut(iKey);
    while (iLowest == iKey && !Grown.empty() && *Grown.rbegin() >= iKey) {
      const unsigned iEach = *Grown.rbegin();
      Grown.erase(iEach);
      workOut(iEach);
    }
    if (iLowest < iKey) {
      // (It leads to one asked before it, with which it is decided.)
      Asked[iKey].Readers.insert(iCurrent);
      iLowest = std::min(iOuter, iLowest);
      return Asked[iKey].Value;
    }
    const t_CValue Value = decided(Asked[iKey].Value);
    for (; Asked.size() > iKey; Asked.pop_back()) {
      Decided[Asked.back().Key] = decided(Asked.back().Value);
      Order.erase(Asked.back().Key);
    }
    iLowest = iOuter;
    return Value;
  }

private:
  struct CAsked {
    t_CKey Key;
    t_CValue Value;
    /// Those that were worked out with it.
    llvm::SmallSetVector<unsigned, 2> Readers;
  };
  t_CValue decided(t_CValue Value) const {
    return Value == OpenValue ? Nothing : Value;
  }
  void workOut(unsigned iKey) {
    const t_CKey Key = Asked[iKey].Key;
    const unsigned iOuter = std::exchange(iCurrent, iKey);
    const t_CValue Value = withStack([&] { return fWorkOut(Key); });
    iCurrent = iOuter;
    CAsked &Of = Asked[iKey];
    const t_CValue Grows = fJoin(Of.Value, Value);
    if (Grows == Of.Value)
      return;
    Of.Value = Grows;
    Grown.insert(Of.Readers.begin(), Of.Readers.end());
  }

  FWorkOut fWorkOut;
  FJoin fJoin;
  t_CValue OpenValue, Nothing;
  llvm::DenseMap<t_CKey, t_CValue> Decided;
  /// Those not decided, in the order they were met, and where each is.
  std::vector<CAsked> Asked;
  llvm::DenseMap<t_CKey, unsigned> Order;
  /// Those of them to work out again, as what they read grew.
  std::set<unsigned> Grown;
  /// The one that is worked out now, and the first that it leads back to.
  unsigned iCurrent = 0;
  unsigned iLowest = ~0u;
};

/// The functions that register an asynchronous cleanup for when a coroutine
/// scope ends. Awaiting them does not suspend. Of StringRef, so that the table
/// is an ArrayRef<StringRef> as it is: the end of an array of StringLiteral
/// isn't a StringRef pointer.
inline constexpr llvm::StringRef AsyncDestroyFunctions[] = {
    "fg_AsyncDestroy", "fg_AsyncDestroyByValue", "fg_AsyncDestroyGeneric",
    "fg_AsyncDestroyLogError"};

/// A function that returns an async destroy, as every check reads it: an
/// awaiter whose `co_await` gives a guard, which runs a cleanup when the
/// awaiting scope ends. The one answer of "is this an async destroy, and
/// which argument is its cleanup" (asyncDestroyOf). Its inputs are the
/// declarations, `DMibReturnsAsyncDestroy` with `DMibRunsAtScopeEnd` and
/// `DMibReadAtScopeEnd` on its parameters (AnnotationReturnsAsyncDestroy),
/// and, for a function not declared so, the table AsyncDestroyFunctions,
/// whose functions take the cleanup as their first argument and say nothing
/// of what the guard reads when the scope ends; a listed function declared so
/// whose declarations credit no cleanup keeps the table's (TableCleanup).
struct CAsyncDestroyFunction {
  /// The function; null when it isn't one.
  const FunctionDecl *Function = nullptr;
  /// The index, among a call's arguments, of the cleanup: the callable the
  /// guard runs when the scope ends. None when it has no such argument.
  std::optional<unsigned> Cleanup;
  /// The indices of the arguments whose objects the guard uses when the scope
  /// ends; the table tells none.
  llvm::SmallVector<unsigned, 2> ReadAtScopeEnd;
  /// The name to print for it.
  StringRef Name;
  /// Whether it is declared so, not known by the table.
  bool Declared = false;
  /// Of one declared so, whether its result is a future that gives the
  /// awaiter, `co_await co_await Launches.f_Init()`.
  bool Future = false;
  /// Of a member function declared so, whether it is also declared
  /// `DMibResultEndsBeforeObject`: its guard uses the object when the scope
  /// ends.
  bool Object = false;
  /// Of one declared so, a listed name whose declarations credit no cleanup:
  /// whether its cleanup is the table's, argument 0, which its declarations
  /// say nothing of.
  bool TableCleanup = false;

  explicit operator bool() const { return Function; }
  /// The cleanup argument of \p Call, a call of the function; null when it
  /// has none.
  const Expr *cleanupOf(const CallExpr *Call) const;
};

/// Whether \p Function returns an async destroy, and how
/// (CAsyncDestroyFunction).
CAsyncDestroyFunction asyncDestroyOf(const FunctionDecl *Function);

/// Why `DMibReturnsAsyncDestroy` on \p Function, as the declaration rules
/// count it, credits nothing: none when it credits. On a lambda, a
/// constructor, a destructor, a conversion or an operator (Kind); with a
/// result that can't be awaited for a guard, also of a future, what it gives
/// (Result); with several parameters declared `DMibRunsAtScopeEnd`
/// (SeveralCleanups).
enum class EAsyncDestroyMisuse { None, Kind, Result, SeveralCleanups };
EAsyncDestroyMisuse asyncDestroyMisuse(const FunctionDecl *Function);

/// Why `DMibReadAtScopeEnd` (\p Read) or `DMibRunsAtScopeEnd` on the
/// parameter \p iParameter of \p Function credits nothing, beside what
/// asyncDestroyMisuse tells of the function: none when it credits.
enum class EAsyncDestroyParameterMisuse {
  None,
  /// The function isn't declared `DMibReturnsAsyncDestroy`.
  NotDeclared,
  /// Of a read parameter: a pointer.
  Pointer,
  /// Of a read parameter: by value.
  ByValue,
  /// Of a read parameter: by rvalue reference.
  RValue,
  /// Of a cleanup parameter: a type that can't hold a callable.
  NotCallable,
};
EAsyncDestroyParameterMisuse
asyncDestroyParameterMisuse(const FunctionDecl *Function, unsigned iParameter,
                            bool Read);

/// asyncDestroyOf the function \p Call names, its direct callee.
CAsyncDestroyFunction asyncDestroyCall(const CallExpr *Call);

/// \p E as a call of a free function that returns an async destroy, in the
/// shapes asCallTo sees through, with what it is in \p Destroy; null
/// otherwise.
const CallExpr *asAsyncDestroyCall(const Expr *E,
                                   CAsyncDestroyFunction *Destroy = nullptr);

/// The blocks of \p Graph that can run: those reachable from its entry,
/// indexed by block ID.
llvm::BitVector reachableBlocks(const CFG &Graph);

/// Whether \p S can run where it is, in the innermost function it is in, of
/// a lambda its call operator: by the CFG of the function, which leaves out
/// a branch an `if constexpr` discards or a constant condition never takes
/// and what comes after a return (canRun), and by the effect table, which
/// leaves out what isn't evaluated, also the operand a constant `&&` or `||`
/// skips, `c_bUpdate && (co_await fg_Update(), true)` (CEffectIndex::
/// evaluated). Outside a body, where it is used, unless it isn't evaluated,
/// like an operand of a `decltype` in a requires clause. The body of a closure
/// runs only where the lambda that makes it can run. The default of a switch
/// over each enumerator, and what follows one without a default, can run: an
/// enum can hold a value no enumerator names (buildGraph).
bool runsWhereItIs(const Stmt *S, ASTContext &Context);
/// Whether \p Lambda is written where no code makes its closure (a template
/// argument, `fg_Call<[](...) { ... }>()`, `decltype` of it, an operand that
/// isn't evaluated): its closure is made wherever its type or value is used,
/// so it isn't "never made" where it is written (runsWhereItIs is of code).
bool madeWhereItsTypeIsUsed(const LambdaExpr *Lambda, ASTContext &Context);

/// Whether a walk up from code reaches, at \p Node, where its place ends: a
/// function, a lambda, an Objective-C block (round 350): the one answer of
/// "which function's code is this", a closure that can run later being its
/// own place.
bool endsOwnCode(const DynTypedNode &Node);

/// Whether \p Node is the closure \p Child is the code of, the body of a
/// lambda or of an Objective-C block (endsOwnCode).
bool closureOfCode(const DynTypedNode &Node, const Stmt *Child);

/// The innermost function whose body or member initializer \p S is in, of a
/// lambda its call operator; null outside one, of a default argument, and
/// in an Objective-C block, whose code is its own place (round 350).
const FunctionDecl *bodyFunctionOf(const Stmt *S, ASTContext &Context);

/// Whether \p S, in \p Body, the body of \p Owner when it is a function,
/// can run: it is in a block of the control flow of \p Body that can be
/// reached (reachableBlocks), past edges a constant condition never takes,
/// also of a handler (addExceptionEdges), not after a return nor in a branch
/// a constant condition leaves out, `if (false)`. What is in a statement that
/// can run can, also the body of a lambda; each body is built once. Each can
/// when the control flow can't be built.
bool canRunIn(const Stmt *S, const Stmt *Body, const Decl *Owner,
              ASTContext &Context);

/// The member of the object of \p Function, a member function whose body
/// can be seen, that \p Target is: a member of `this`, also through an
/// unchanged local pointer to the object, `auto *pSelf = this;
/// pSelf->m_pData`, or a local reference to a member, `auto &rpData =
/// m_pData; rpData`. Null for any other.
const FieldDecl *assignedMember(const Expr *Target,
                                const FunctionDecl *Function);

/// The innermost lambda around \p At whose body \p At is in that copies \p
/// Local, where \p Local names that copy, `[pValue]() mutable { pValue =
/// ...; }`, also an init capture by value, `[pValue = &g_Value]`, or null.
const LambdaExpr *closureCopying(const VarDecl *Local, const Stmt *At);

/// The values the local \p Local can hold where \p At is, in the flow of its
/// function (localSlotValues), each value of a conditional apart, `bFirst ?
/// &First : &Second`; of a local reference what it is bound to; of an
/// address a setter gives it, the location whose address it is. Not what a
/// parameter is given. None when that can't be told: stepped, `++pData`,
/// given to what can change it in a way the flow can't tell, its address
/// used where the flow can't follow it, or read in the body of a closure
/// made in the function, which runs where it is called.
std::optional<llvm::SmallVector<const Expr *, 4>>
localValuesAt(const VarDecl *Local, const Stmt *At);

/// The value a conditional, \p Conditional, can be seen to choose: of a
/// constant condition, also one \p Context evaluates, as what can run is
/// told (canRunIn). Null when it can be either.
const Expr *chosenValue(const AbstractConditionalOperator *Conditional,
                        ASTContext *Context);

/// The blocks of \p Graph in the order the flow reaches them, each after the
/// blocks before it that aren't through a back edge, so that propagating what
/// holds forward visits each block of a graph without loops once per pass.
llvm::SmallVector<const CFGBlock *, 16> forwardOrder(const CFG &Graph);

/// Whether \p Call is `std::invoke` or `std::invoke_r`, which calls what it
/// is given right away.
bool isStdInvoke(const CallExpr *Call);

/// The call operator of the lambda \p E calls where it is made, `[...] {
/// ... }()`, also explicitly, `[...] { ... }.operator()()`, or null.
const CXXMethodDecl *calledInPlaceLambda(const Expr *E);

/// What \p Function, whose body can be seen, gives back: the values of its
/// returns that can run, not in a branch that is discarded or never taken,
/// and of a local it returns, `return pValue;`, what it is made from and
/// assigned, `pValue = &m_Value`.
llvm::SmallVector<const Expr *, 4> returnedValues(const FunctionDecl *Function);

/// The argument of \p Call, of a free function whose body can be seen, that
/// it gives back as it is on every return, `fg_Identity(pValue)` of `return
/// _pValue;`, or null.
const Expr *returnedArgument(const CallExpr *Call);

/// The arguments of \p Call, of a free function whose body can be seen, one
/// of which it gives back as it is on every return, `fg_Choose(bFirst, First,
/// Second)` of `return _bFirst ? _First : _Second;`, or none when it can give
/// back something else.
llvm::SmallVector<const Expr *, 2>
returnedArgumentChoices(const CallExpr *Call);

/// Whether \p Function is a coroutine: its body awaits, yields or returns with
/// `co_return`. Also works for templates, whose bodies are not built as
/// coroutine bodies until they are instantiated.
bool isCoroutine(const FunctionDecl *Function);

/// Whether \p Call runs a coroutine that can't suspend: a `TCFuture`
/// coroutine whose body can be seen, which an override can't replace
/// (calledDefinition), and which never suspends, so it runs to its end in
/// the call and its frame is gone when the call returns. One whose body
/// can't be seen can suspend.
bool callsNonSuspendingCoroutine(const CallExpr *Call);

/// Whether \p Function returns a future whose coroutines get the lifetime
/// protections of `TCFuture`: a `TCFuture`, but not a `TCUnsafeFuture` or a
/// `TCFutureWithFlags` that allows references.
bool returnsProtectedFuture(const FunctionDecl *Function);

/// The instantiations of the templated functions of a translation unit, by
/// their patterns, including the call operators of lambdas, which checks that
/// don't match instantiations use to look at what a template becomes when
/// its pattern can't be told.
class InstantiationIndex {
public:
  /// The instantiations of \p Pattern in the translation unit of \p Context.
  llvm::ArrayRef<const FunctionDecl *> instantiationsOf(const FunctionDecl *Pattern,
                                                        ASTContext &Context);

  /// The functions whose bodies are analyzed for \p Function: \p Function
  /// itself when it isn't templated, else its instantiations, like the
  /// specializations of the call operator of a generic lambda. A pattern has
  /// no control flow or types to tell until it is instantiated, so it is never
  /// one of them.
  llvm::SmallVector<const FunctionDecl *, 2>
  bodiesOf(const FunctionDecl *Function, ASTContext &Context);

  /// The lambda expression whose call operator, or a specialization of it,
  /// \p Operator is.
  const LambdaExpr *lambdaOf(const FunctionDecl *Operator, ASTContext &Context);

  /// The member functions that override another in what clang instantiated,
  /// each once: also in what instantiationsOf doesn't give, the declaration of
  /// an instance of a generic closure's call operator, and one that another
  /// file makes (`extern template`).
  llvm::ArrayRef<const CXXMethodDecl *> overridesOf(ASTContext &Context) {
    index(Context);
    return Overrides;
  }

  /// Forgets the index, at the start of a translation unit, whose context
  /// can be at the address of the one before.
  void invalidate() { IndexedAST = 0; }

  /// Drops the index (releaseAstFacts).
  void release() {
    IndexedAST = 0;
    Lambdas = decltype(Lambdas)();
    LambdaInstances = decltype(LambdaInstances)();
    Merged = decltype(Merged)();
    Instantiations = decltype(Instantiations)();
    Overrides = decltype(Overrides)();
  }

private:
  /// Goes through the translation unit of \p Context, once.
  void index(ASTContext &Context);
  /// The identity of the AST it indexes, astIdentity.
  uint64_t IndexedAST = 0;
  llvm::DenseMap<const FunctionDecl *, const LambdaExpr *> Lambdas;
  llvm::DenseMap<SourceLocation, llvm::SmallVector<const FunctionDecl *, 2>>
      LambdaInstances;
  llvm::DenseMap<const FunctionDecl *, llvm::SmallVector<const FunctionDecl *, 2>>
      Merged;
  llvm::DenseMap<const FunctionDecl *, llvm::SmallVector<const FunctionDecl *, 2>>
      Instantiations;
  std::vector<const CXXMethodDecl *> Overrides;
};

/// The index that the checks share, which is made once for a translation
/// unit.
InstantiationIndex &sharedInstantiationIndex();

/// What \p Matcher matches among the statements of \p Body that can run, each
/// visited once by the one walker (forEachStmtOnce) and matched by itself,
/// those of the kind t_CNode, in the order of the source: the matcher
/// classifies a node, the walker finds them, so no scan visits what can't run,
/// like the branch `if (false)` never takes.
template <typename t_CNode, typename t_CMatcher>
llvm::SmallVector<ast_matchers::BoundNodes, 4>
matchEach(const t_CMatcher &Matcher, const Stmt &Body, ASTContext &Context) {
  llvm::SmallVector<const t_CNode *, 8> Found;
  forEachStmtOnce(&Body, [&](const Stmt *S) {
    if (const auto *Node = dyn_cast<t_CNode>(S))
      Found.push_back(Node);
    return EWalk::Descend;
  });
  // Of nodes that begin at the same place, the one around the other first.
  const SourceManager &SM = Context.getSourceManager();
  auto Before = [&](SourceLocation Left, SourceLocation Right) {
    if (Left.isInvalid() || Right.isInvalid())
      return Left.getRawEncoding() < Right.getRawEncoding();
    return SM.isBeforeInTranslationUnit(Left, Right);
  };
  llvm::stable_sort(Found, [&](const t_CNode *Left, const t_CNode *Right) {
    if (Left->getBeginLoc() != Right->getBeginLoc())
      return Before(Left->getBeginLoc(), Right->getBeginLoc());
    return Before(Right->getEndLoc(), Left->getEndLoc());
  });
  llvm::SmallVector<ast_matchers::BoundNodes, 4> Matches;
  for (const t_CNode *Node : Found)
    for (ast_matchers::BoundNodes &Nodes :
         ast_matchers::match(Matcher, *Node, Context))
      Matches.push_back(std::move(Nodes));
  return Matches;
}

/// Whether \p Type is a `TCFuture` that the checks protect, as opposed to a
/// `TCUnsafeFuture`.
bool isProtectedFutureType(QualType Type, const ASTContext &Context);

/// Whether \p Function is a coroutine that returns a protected future.
inline bool isProtectedCoroutine(const FunctionDecl *Function) {
  return Function && returnsProtectedFuture(Function) && isCoroutine(Function);
}

/// Whether \p Record is an actor: it derives from `CActor` or
/// `CActorInternal`.
/// Whether the implicit copy (or with \p Move the move) assignment of \p
/// Record is deleted: a member that is a reference or const and not of a
/// class, a member or base whose assignment is deleted, also implicitly, or a
/// move declared by the class (which deletes the implicit copy operations).
bool implicitAssignmentDeleted(const CXXRecordDecl *Record, bool Move,
                               int Depth = 0);

bool isActorClass(const CXXRecordDecl *Record);

/// Whether an object of \p Record can't be replaced as a whole by a defaulted
/// operation, for the credit of a DMibSetInConstructor member (VERIFY-GRAMMAR
/// A7, round 335): no copy assignment, move assignment or move constructor
/// of it is implicit or defaulted and not deleted, by what clang computed for
/// the class itself; one not declared yet counts as usable, one with a body
/// the user wrote doesn't count. No class-name test.
bool notReplaceable(const CXXRecordDecl *Record);

/// Adds to \p Graph, built without exception edges, which clang can't build
/// in the condition of a range-based `for` of an iterator, `__begin !=
/// __end`, an edge to the block that dispatches to the handlers of each
/// `try` from each block with anything in its block, also in the block of a
/// `try` in it: what can throw, and which handler catches it, isn't told.
void addExceptionEdges(CFG &Graph, const ASTContext &Context);

/// Whether \p Owner is a template or in one, a dependent context, whose
/// types and calls only its instantiations tell: a function template, a
/// member of a class template, a generic lambda's call operator, a lambda or
/// a variable in one of them.
bool isTemplatedCode(const Decl *Owner);

/// The control flow of \p Body of \p Owner, built by \p Options; every CFG
/// of the checks is built here. None of what is templated (isTemplatedCode),
/// which clang can't build a CFG of, nor when clang can't build it: each
/// caller takes no graph as a flow that can't be told.
std::unique_ptr<CFG> buildGraph(const Decl *Owner, const Stmt *Body,
                                ASTContext &Context,
                                const CFG::BuildOptions &Options);

/// A value an aggregate initialization gives, with what it initializes: a
/// base, \p Base, a member, \p Field, an array element or what fills the
/// rest of an array, of the element type, or none of them, \p Type null,
/// past the parts it initializes.
struct CAggregatePart {
  const Expr *Init;
  QualType Type;
  const FieldDecl *Field = nullptr;
  bool Base = false;
};

/// The values the aggregate initialization \p Init gives, braces in their
/// semantic form or parentheses, each with what it initializes: of an
/// array, each element and what fills the rest; of a union, the member it
/// initializes; of a class, its bases first and then its members, not an
/// unnamed bit-field, which has none. Nothing of what isn't one.
llvm::SmallVector<CAggregatePart, 4> aggregateParts(const Expr *Init);

/// The value the aggregate initialization \p Init gives the member \p Field
/// (aggregateParts), or null when it gives none, also of what initializes it
/// by default, `int *m_pValue = nullptr;`.
const Expr *aggregateMemberInit(const Expr *Init, const FieldDecl *Field);

/// Whether \p Block dispatches to the handlers of a `try`
/// (addExceptionEdges), which an exception thrown anywhere in its block
/// reaches: the analyses join into it the states before and after each
/// element of the blocks before it that is in that block (inDispatchTry),
/// not their ends, so that a refresh after what throws doesn't hide what the
/// throw leaves.
bool isHandlerDispatch(const CFGBlock *Block);

// Whether \p Element is in the block of the `try` whose handlers \p
// Dispatch, a successor of its block, dispatches to (isHandlerDispatch), of
// that `try` only, not one around it or in it that another dispatches to:
// the states before and after it are what that dispatch's handlers get.
bool inDispatchTry(const CFGBlock *Dispatch, const CFGElement &Element,
                   const ASTContext &Context);

/// The argument of \p Call for \p Parameter of the function it calls, the
/// call operator of a lambda: of an operator with an implicit object, after
/// the object, which is its first argument, also of `std::invoke`, whose
/// first argument is what it calls; of one with an explicit object
/// parameter, whose object is that parameter, at its index. Null when it has
/// none, and when \p Parameter is of a specialization of a generic lambda's
/// call operator that the call isn't of: of another one, or one `std::invoke`
/// or a function wrapper runs, which can be any of them.
const Expr *argumentOf(const CallExpr *Call, const ParmVarDecl *Parameter);

/// The class whose `this` \p Lambda captures: the class of the member
/// function it is in, looking through enclosing lambdas.
const CXXRecordDecl *enclosingThisClass(const LambdaExpr *Lambda);

/// Whether \p E, ignoring parentheses and implicit nodes, is a call of a free
/// function named one of \p Names.
const CallExpr *asCallTo(const Expr *E, llvm::ArrayRef<StringRef> Names);

/// Whether \p S suspends a coroutine: a `co_await` or `co_yield`, but not
/// `co_await` of a coroutine flag, like `ECoroutineFlag_CaptureExceptions`, of
/// `fg_OnResume` or `fg_AsyncDestroy`, or of an awaiter that derives from
/// `CSuspendNever`, like `g_CaptureExceptions`, which don't suspend. Not the
/// implicit initial and final suspends of a promise: how the body starts is
/// coroutineStartsWhereCalled's, and the final one runs after the body.
bool isSuspension(const Stmt *S);

/// Whether the body of the coroutine \p Coroutine starts where it is called,
/// running until it first suspends in the call, the one answer of how a
/// coroutine starts, told by its type and never by looking into its promise:
/// a future of Malterlib, `TCFuture`, `TCFutureWithFlags` and so
/// `TCUnsafeFuture`, does; of another coroutine type, the awaiter its
/// promise's `initial_suspend` returns tells: `std::suspend_always` doesn't,
/// one whose `await_ready()` only returns a constant expression does where
/// that is true, and any other does.
bool coroutineStartsWhereCalled(const FunctionDecl *Coroutine);

/// What \p Function's result annotations are about: of one returning a
/// future of Malterlib, what the future gives, else its result type.
QualType declaredResultType(const FunctionDecl *Function);

/// Whether \p Function returns a future of Malterlib, `TCFuture` or
/// `TCFutureWithFlags`, whose result annotations are about what it gives.
bool returnsMalterlibFuture(const FunctionDecl *Function);
/// Whether \p Type is a future of Malterlib, `TCFuture` or
/// `TCFutureWithFlags`, also through an alias.
bool isMalterlibFutureType(QualType Type);

/// Whether \p Function is a coroutine by its declared result type: a future
/// of Malterlib, or a class with a `promise_type`. A result annotation on it,
/// but DMibStaticStorage, is a misuse credited nowhere (round 326).
/// The declaration \p Ref stands for at its use, the one function of the
/// verification and the credit side (VERIFY-GRAMMAR tracked locals, round
/// 329): walking every lambda between the use and the declaration, the
/// declaration only when each captures it by reference, or by copy while not
/// `mutable` and the declaration isn't a reference variable; null otherwise,
/// an ordinary local of a lambda.
const ValueDecl *standsFor(const DeclRefExpr *Ref, ASTContext &Context);

/// Why the referent of a parameter declared `DMibStaticStorage` isn't deeply
/// static (deeplyStatic): the first member on the way, of which record, and
/// what about it.
struct CNotStatic {
  const NamedDecl *Member = nullptr;
  const RecordDecl *Of = nullptr;
  StringRef Why;
};

/// Whether what a parameter declared `DMibStaticStorage` refers to, of type
/// \p Type, is deeply static by its type (VERIFY-GRAMMAR F): none when it is,
/// else why not (round 326; moved here, the fact staticStorageAt asks of a
/// coroutine parameter, round 335).
std::optional<CNotStatic> deeplyStatic(QualType Type, ASTContext &Context);

/// The one accessor of the credit of an annotation at a USE (round 334): of
/// a name, the declaration it stands for (standsFor), declared so; of a
/// member, the member. Null or false of any other expression. Every credit
/// path asks these, never the accessors of a declaration.
bool staticStorageAt(const Expr *Use, ASTContext &Context);
const FieldDecl *entriesOfAt(const Expr *Use, ASTContext &Context);
bool setInConstructorAt(const MemberExpr *Use);
/// Whether \p Step, a member \p Use names or one of the anonymous members
/// on its way, is declared `DMibSetInConstructor`: the credit at the use.
bool setInConstructorStep(const MemberExpr *Use, const FieldDecl *Step);

/// Whether a member step \p Field is creditable: not `mutable`, not a
/// reference, not a member of a union. The one helper of stabilityIn,
/// declaredGiven's DMibReturnsPart(Member) and the entries-of credit (round
/// 336).
bool creditableMemberStep(const FieldDecl *Field);
const FieldDecl *creditedEntriesOfAt(const Expr *Use, ASTContext &Context);

/// Whether \p Function's result type is one the language finds a promise
/// for (a future of Malterlib, a class that declares or inherits
/// `promise_type`, one `std::coroutine_traits` is specialized for), by the
/// declaration alone: a function that may be a coroutine, whose body may run
/// after the call returns. Not whether it is a coroutine (coroutineByBody).
bool promiseResult(const FunctionDecl *Function);

/// Whether \p Function is a coroutine: the one routine, by its body (a
/// `co_await`, `co_yield` or `co_return` in it, isCoroutine), never by its
/// result type; of an instantiation whose body isn't instantiated, by the
/// pattern's; of a declaration whose body isn't seen: not a coroutine.
bool coroutineByBody(const FunctionDecl *Function);

/// Whether \p Function may be a coroutine, for what is credited by its
/// declarations: whether its result type has a promise (promiseResult) and it
/// isn't declared to be none (DMibNotCoroutine), whether its body is seen or
/// not. The misuses are reported by coroutineByBody alone, where the body is.
bool mayBeCoroutine(const FunctionDecl *Function);

/// Whether \p Function isn't credited what it is declared because it may be a
/// coroutine (mayBeCoroutine), and no body tells that it is one
/// (coroutineByBody), which is a misuse of its own: it lacks DMibNotCoroutine,
/// or what it is declared is wrong, and that is reported where it is written.
bool uncreditedAsCoroutine(const FunctionDecl *Function);

/// The one routine for the coroutine misuse of a result annotation: the
/// declaration where it is written, of \p Function or of what it was
/// instantiated from, when \p Function is a coroutine (coroutineByBody);
/// null when it isn't.
const FunctionDecl *coroutineMisuseAt(const FunctionDecl *Function);

/// Whether the awaiter of \p Suspend never suspends: `CSuspendNever`, or one
/// whose `await_ready` that isn't virtual only returns true.
bool awaiterNeverSuspends(const CoroutineSuspendExpr *Suspend);

/// The parts of the suspensions in \p Body that run when the coroutine
/// suspends: the `await_suspend` calls and what they evaluate. In a CFG with
/// exception edges, an exception that `await_resume` throws reaches its
/// handler before the `co_await` completes, so a flow over the CFG counts the
/// coroutine as suspended from these on.
llvm::SmallPtrSet<const Stmt *, 8> suspendPoints(const Stmt *Body);

/// Whether \p S uses `this`, explicitly or implicitly through a member. With
/// \p MovedThis, the calls of `fg_MoveThis` and `fg_CopyThis`, which move or
/// copy the object into a coroutine, are collected there instead.
bool usesThis(const Stmt *S,
              llvm::SmallVectorImpl<const CallExpr *> *MovedThis = nullptr);

/// Whether \p E is part of what a `co_await` awaits, like `fg_Move(X)` in
/// `co_await fg_Move(X).f_Wrap()`.
bool isAwaited(const Expr *E, ASTContext &Context);

/// The statements of the body of the coroutine \p Function that can run after
/// it suspended, following its control flow, loops included.
llvm::DenseSet<const Stmt *>
statementsAfterSuspension(const FunctionDecl *Function, ASTContext &Context);

/// Whether \p S, a statement of the body of the coroutine \p Function, can
/// run after it suspended: also when that can't be told, of a statement its
/// control flow doesn't have.
bool mayRunAfterSuspension(const Stmt *S, const FunctionDecl *Function,
                           ASTContext &Context);

/// The borrowed data of firstUseAfterSuspension.
struct BorrowRoots {
  /// The expressions that designate the borrowed data, like a parameter or a
  /// capture.
  llvm::function_ref<bool(const Stmt *)> IsRoot;
  /// Whether the value of a root that is a pointer or view refers to the
  /// borrowed data, like for a pointer parameter, rather than being a copy of
  /// a pointer kept in the borrowed storage, like one copied into a closure.
  bool PointerValues = false;
  /// Whether a type is a non-owning view, like a span, which refers to the
  /// data it is made from.
  llvm::function_ref<bool(QualType)> IsView = {};
  /// Whether `this` that a lambda in the body captures, `[this]` or `[&]`, is
  /// a copy of the pointer made when that lambda is made, as for the closure
  /// that holds `this`, as opposed to the object it points to.
  bool ThisCaptureIsCopy = false;
  /// Whether the callers join the coroutine, like one that runs to
  /// completion, and keep the borrowed data until then: only what its result
  /// keeps, which `co_return` gives, outlives the call.
  bool Joined = false;
  /// Whether what is checked is the closure the roots are members of, which
  /// assigning a pointer of it accesses as much as reading it, `pValue =
  /// &Value`, unlike for what the pointer points to, which pointing it
  /// elsewhere leaves.
  bool OfClosure = false;
  /// When the roots, and the uses, are the references to this declaration,
  /// like a parameter, which are then found by an index of the function made
  /// once, not by going through the body for each.
  const ValueDecl *Decl = nullptr;
  /// Whether a use, a root, where the borrowed data is alive (Rule K, the
  /// one decision aliveWhereUsed: what it designates after a suspension,
  /// what it keeps before one, in the context where it is written,
  /// useContext) is neither one after a suspension
  /// nor one that keeps it, unless the result keeps it (resultUses). Not
  /// where only the result is told, which no keeper of the frame keeps.
  bool AskKeepers = false;
  /// Where set, the use found and its context (CLifetimeUse) when Rule K was
  /// asked of it, for the one emitter (reportLifetime); a null Use when it
  /// was found by what the result keeps, or without Rule K.
  CLifetimeUse *Found = nullptr;
  /// Of a lambda's call operator, whether its closure is kept alive while it
  /// runs, so that what its captures hold is in the context of a use, not
  /// only its parameters and the locals of its body (CLifetimeUse::NotKept).
  bool ClosureKept = true;
};

/// Whether \p Type, or an alias on the way to it, is named one of
/// \p Patterns: a qualified name matches the qualified name, a leading `*`
/// matches the end of the name, and a trailing one its start. A pattern of a
/// template and its first argument, `TCStr<CStrTraitsPtr_*>`, matches its
/// specializations with such an argument.
bool matchesTypeName(QualType Type, llvm::ArrayRef<StringRef> Patterns,
                     const ASTContext &Context);

/// Whether \p Type is one of the view types of the vocabulary, the types that
/// refer to data without owning it, like `std::span` and Malterlib's `CStrPtr`.
bool isDefaultViewType(QualType Type, const ASTContext &Context);

/// Whether \p Type is an owning pointer whose copies share what it points to,
/// counting references, of the shared and weak kinds of OwnerTypes, like
/// `TCSharedPointer`.
bool isSharedPointerType(QualType Type, const ASTContext &Context);

/// Whether \p Type owns the data it holds in a buffer on the heap, of the
/// buffer or sharedbuffer kind of OwnerTypes by the name of its canonical
/// type, like `TCVector` and `CStr`:
/// made of anything other than one of its own, it copies it, and moved, the
/// one moved to keeps the buffer at the same address. Not one whose layout
/// has room for the data in it (an array member, also of a base or a member
/// held by value), like a `TCVector` with an inline or static allocator.
bool isBufferOwningType(QualType Type, const ASTContext &Context);

/// Whether \p Type (past arrays) is a container the configuration lists: a
/// class of NodeStableContainers or a buffer owner (isBufferOwningType), by
/// its canonical class itself: a specialization of a listed template, not a
/// class derived from one or an alias that only names one. The only classes
/// whose member functions the phase rule decides (by RemovingMethods,
/// IteratorMethods and movesElements) and so the only ones a member declared
/// `DMibActorEntries`, or the Member `DMibActorEntryCleared(Member)` and
/// `DMibActorEntriesOf(Member)` name, may be of.
bool isListedContainer(QualType Type, const ASTContext &Context);

/// Of a listed container \p Type (its canonical class), the index of the
/// template argument that is its element, by the configuration alone: the
/// kind of its NodeStableContainers entry (`Name=map` the second, `=set` and
/// `=list` the first, `=kind,index` the one given), or a buffer owner's
/// (the `buffer` kind of OwnerTypes) first; none where no entry gives a kind
/// (elementTypesOf then infers it).
std::optional<unsigned> listedElementArgument(QualType Type,
                                              const ASTContext &Context);

/// Whether the data member \p Field is of a class (or a reference or pointer
/// to one) that isn't a listed container (isListedContainer), where its type
/// is known (not dependent):
/// `DMibActorEntries` on it is a misuse that credits nothing, and so is a
/// Member of that class named by `DMibActorEntryCleared` or
/// `DMibActorEntriesOf`.
bool unlistedCollection(const FieldDecl *Field);

/// Whether the class of \p Type is node-stable: it keeps every other entry
/// where it is when one is added or removed. One of NodeStableContainers that
/// isn't also listed as a buffer (listedAsStableAndBuffer: the contradiction).
bool isNodeStableContainer(QualType Type, const ASTContext &Context);
bool listedAsStableAndBuffer(QualType Type, const ASTContext &Context);

/// Whether \p Type, also what a pointer or reference to it is of, is a
/// declared owner, whose accessors give entries of its own (RULES section
/// 1): of the buffer kind of OwnerTypes alone (not `sharedbuffer`), laid out
/// to hold it on the heap (isBufferOwningType), of \p NodeStable (by default
/// the NodeStableContainers option), or of FixedArrayTypes. The one
/// definition for crediting and for the verification of DMibReturnsPart.
bool isDeclaredOwnerType(QualType Type, const ASTContext &Context,
                         llvm::ArrayRef<llvm::StringRef> NodeStable = {});

/// Whether \p Result, what a member function of a declared owner of type
/// \p OwnerType gives, is an entry of it, or an iterator at one, by what it
/// is declared as (the test the credit and B's accessors share): a pointer
/// or a reference to one of its element types, or its iterator, a class
/// declared in it or a type it declares.
bool isEntryOfOwnerType(QualType Result, QualType OwnerType,
                        const ASTContext &Context);

/// Whether the `begin` and the `end` that \p Range selects each are an
/// accessor of what it ranges over: a member function of its class or a base
/// recognised by its declared result (isEntryOfOwnerType), or a free function
/// that takes it declared `DMibReturnsPart` on that parameter. The one rule
/// for a range-for over an owner, of B, E and the credit (stableLoop).
bool selectsOwnerAccessors(const CXXForRangeStmt *Range,
                           const ASTContext &Context);

bool isSynchronousFunctionType(QualType Type, const ASTContext &Context);

/// The first statement in the body of the coroutine \p Function that
/// \p IsUse accepts and that can run after the coroutine suspended. What the
/// first `co_await` awaits runs before it suspends. The bodies of the lambdas
/// and blocks the coroutine makes can run whenever they are called, so the
/// statements in them count as after a suspension, unless they use a copy the
/// lambda captured. Null when there is none.
///
/// With \p Borrow, a coroutine that suspends may use its borrowed data before
/// the first suspension only as values: read as scalars, copied or moved into
/// values that are not views, or given to functions that return a `TCFuture`.
/// The first other use, like binding a reference, taking the address, making
/// a view, an awaiter or another object from it, counts too, since what it
/// makes can keep a reference past the suspension: what a function or a
/// constructor keeps of what it is given is told by heldIn (Rule R). A
/// use where the data is alive (BorrowRoots::AskKeepers, Rule K) counts only
/// when the result keeps it.
const Stmt *
firstUseAfterSuspension(const FunctionDecl *Function,
                        llvm::function_ref<bool(const Stmt *)> IsUse,
                        ASTContext &Context,
                        const BorrowRoots *Borrow = nullptr);

/// Whether \p IsUse accepts a statement in the body of \p Function, and the
/// borrowed data is alive at each that does (BorrowRoots::AskKeepers, Rule
/// K), by the context of the code there.
bool aliveAtEachUse(const FunctionDecl *Function,
                    llvm::function_ref<bool(const Stmt *)> IsUse,
                    const BorrowRoots &Borrow, ASTContext &Context);

/// The first use, after a suspension, of what the lambda whose call operator
/// is \p CallOperator captures: the captured variables and `this`, which live
/// in its closure or outside of it. Null when there is none. A use where
/// what it keeps is alive (Rule K, in the context of the call operator's
/// frame, of a closure that isn't kept alive while it runs) isn't one; with
/// \p Found, the use and its context, as BorrowRoots::Found.
const Stmt *firstCaptureUseAfterSuspension(const CXXMethodDecl *CallOperator,
                                           ASTContext &Context,
                                           CLifetimeUse *Found = nullptr);

/// Whether \p S refers to \p Decl.
inline bool isReferenceTo(const Stmt *S, const ValueDecl *Decl) {
  const auto *Ref = dyn_cast<DeclRefExpr>(S);
  return Ref && Ref->getDecl() == Decl;
}


/// How the closure of a lambda is used.
enum class ClosureUse {
  /// It is called, like `Lambda()`, and the coroutine starts in the call.
  DirectCall,
  /// It is given to `fg_CallSafe`, which keeps it alive and calls it right
  /// away.
  CallSafe,
  /// It is given to a function of the safe list, which keeps it alive while
  /// it runs, maybe later.
  SafeCallee,
  /// It is given to something else, which can keep it or call it directly.
  Escape,
  /// It is put in a local function wrapper that is written in another way
  /// too, so which closure a use of the wrapper sees can't be told: nothing
  /// is said of it, and it counts as called in the scope.
  Untold,
};

struct ClosureConsumer {
  ClosureUse Use;
  /// Where the closure is used.
  const Expr *Site;
  /// What it is given to, for an escape.
  std::string Target;
};

/// What a call is to a closure it is given (closureCallUse).
struct CClosureCallUse {
  ClosureUse Use = ClosureUse::Escape;
  /// What it is given to, for an escape.
  std::string Target;
};

/// The credit side's whole decision for a call \p Call given \p Child,
/// nothing of a call that is no use of it; \p HoldsItself tells whether a
/// parameter type holds the closure itself.
std::optional<CClosureCallUse>
closureCallUse(const CallExpr *Call, const Expr *Child,
               llvm::function_ref<bool(QualType)> HoldsItself,
               llvm::ArrayRef<llvm::StringRef> SafeCallees,
               ASTContext &Context);

/// The uses of the closure of \p Lambda: where the lambda expression goes,
/// past `fg_Move`, copies and moves of the closure and locals that hold it.
/// Unevaluated uses, like `decltype(fLambda())`, are left out.
llvm::SmallVector<ClosureConsumer, 2>
closureConsumers(const LambdaExpr *Lambda, ASTContext &Context,
                 llvm::ArrayRef<StringRef> SafeCallees);

/// \p Consumers as a check that keeps a closure safe only where it is given to
/// one of \p SafeCallees sees them: one given to `fg_CallSafe`, which calls it
/// right away, is safe where that is one of them, like the others, and else
/// given to it like to any other function.
void giveUnlistedCallSafe(llvm::SmallVectorImpl<ClosureConsumer> &Consumers,
                          llvm::ArrayRef<StringRef> SafeCallees);

/// Whether each of \p Consumers calls the closure while the scope that made it
/// is still there: directly, or through `fg_CallSafe`.
bool isCalledInScope(llvm::ArrayRef<ClosureConsumer> Consumers);

/// Whether \p Lambda is given only to what runs it to completion before it
/// returns, like the `operator %` of a test category, which dispatches it and
/// waits for it. Not one joined with `f_CallSync()`, which, like a coroutine
/// given references, must run to completion to keep them, since what is between
/// the dispatch and the join can leave first.
bool isJoinedBlocking(const LambdaExpr *Lambda, ASTContext &Context);

/// Whether \p E is the helper of a scope exit, `g_OnScopeExit`,
/// `g_OnScopeExitCatch` or `g_OnScopeExitActor`, by its type, also through a
/// reference to it; not of `g_OnScopeExitActor` without \p AlsoActor.
bool isScopeExitHelper(const Expr *E, bool AlsoActor = true);

/// The lambda \p E makes a scope exit with, `g_OnScopeExit / [...]`, also
/// called explicitly, `g_OnScopeExit.operator/([...])`, or
/// `fg_OnScopeExit([...])`; null when it doesn't make one.
const LambdaExpr *scopeExitOperand(const Expr *E);

/// The lambda that destroying \p Local runs, a scope exit like `auto Cleanup
/// = g_OnScopeExit / [...]` or `fg_OnScopeExit([...])`.
const LambdaExpr *scopeExitLambda(const VarDecl *Local);

bool cancelsGuard(const Stmt *S, const VarDecl *Guard);

/// Whether \p Guard, a scope exit declared as a statement of \p Block, is
/// cleared, `Rollback.f_Clear()` or `Rollback.f_ClearFunctor()`, which keeps
/// its callback from running, by a later statement of the block, before any
/// statement between that \p Leaves tells can leave the block, or that names
/// the guard otherwise, like to move it.
bool isClearedBeforeLeaving(const VarDecl *Guard, const CompoundStmt *Block,
                            llvm::function_ref<bool(const Stmt *)> Leaves);

/// Whether \p Lambda is given to a scope exit that is a discarded temporary,
/// `(void)(g_OnScopeExit / [this] { ... })`, which runs it at the end of the
/// full expression it is made in, `fullExpressionOf`.
bool isTemporaryScopeExitLambda(const LambdaExpr *Lambda, ASTContext &Context);

/// The full expression \p E is in, at whose end its temporaries are
/// destroyed: the outermost expression around it, not past a lambda or a
/// statement, and not its `ExprWithCleanups` or parentheses, which the CFG
/// doesn't have as elements.
const Expr *fullExpressionOf(const Expr *E, ASTContext &Context);

/// The dispatch that \p Start, the closure \p Closure, is given to, like
/// `g_Dispatch(Actor) / Lambda`, `fg_Dispatch(Actor, Lambda)` or
/// `Actor.f_Bind<...>(Lambda)`, past parentheses, implicit nodes, copies and
/// moves. \p Actor is set to the actor it dispatches to, or to null for
/// `g_Dispatch`, which dispatches to a concurrent actor. Null when it isn't
/// dispatched there.
const Expr *closureDispatch(const Expr *Start, const CXXRecordDecl *Closure,
                            ASTContext &Context, const Expr **Actor);

/// Whether \p Variable lives while the function that makes \p Lambda runs: it
/// is a local of that function, or of a function around it whose lambdas in
/// between are not coroutines and are called directly, like the blocks of
/// `[&] { ... }()`, or one of them holds a copy of it. A reference init
/// capture, like `[&Alias = Value]`, is a capture by reference of what its
/// initializer designates: a variable it reaches is followed; what else it
/// designates, `[&ThreadLocal = fg_ConcurrencyThreadLocal()]`, is there as
/// what a local reference bound to it is.
bool isLocalWhileRunning(const ValueDecl *Variable, const LambdaExpr *Lambda,
                         ASTContext &Context);

/// Whether the object of `this` lives while the function that makes
/// \p Lambda runs: that is a member function, or the lambdas in between are
/// not coroutines and are called directly, or one of them holds a copy of the
/// object, `[*this]`.
bool isObjectAliveWhileRunning(const LambdaExpr *Lambda, ASTContext &Context);

/// The type of the value of the future \p Type, like `int &` of
/// `TCFuture<int &>`, or null.
QualType futureValueType(QualType Type);

/// Whether the local that \p Ref refers to keeps its initial value where
/// \p Ref uses it, also the copy a lambda captured.
bool isUnchangedAt(const DeclRefExpr *Ref);

/// Whether \p Earlier runs on every path to \p Later: it is in a statement,
/// only through expressions that run all of themselves, of a block that has
/// \p Later after that statement.
bool runsOnEveryPathBefore(const Stmt *Earlier, const Stmt *Later,
                           ASTContext &Context);

/// What the local \p Variable is assigned on every path to \p Use, if it is:
/// the value of the last assignment to it that is a statement before it in
/// the innermost block that it is in that has one, like `&Local` of `pValue =
/// &Local;` before `[pValue] { ... }`.
const Expr *assignedOnEveryPathBefore(const Stmt *Use, const VarDecl *Variable,
                                      ASTContext &Context);

/// Whether \p Ref, of a variable a lambda around it captures, is of a copy the
/// lambda captured, like `State` in `[State] { ... }`, which is its own
/// object even when the variable is a reference.
bool isCapturedByCopyAt(const DeclRefExpr *Ref);

/// The lambda expression whose call operator \p Method is.
const LambdaExpr *lambdaOfCallOperator(const CXXMethodDecl *Method,
                                       ASTContext &Context);

/// The function that \p Lambda is made in, which may be the call operator of
/// another lambda.
const FunctionDecl *enclosingFunction(const LambdaExpr *Lambda);

/// Whether the object of the code \p Lambda is in is alive in the closure,
/// where \p At, in its body or null, uses it (isAlive of the object in
/// closureUse): the closure, or the locals in scope at \p At, hold by value
/// a keeper of it, an owner of its class, also a base or a derived one,
/// `[this, pThis]` of a `TCSharedPointer<CState>`. Weak pointers don't.
bool keepsObjectAlive(const LambdaExpr *Lambda, const Stmt *At = nullptr);

/// Whether the local \p Ref refers to keeps its initial value where \p Ref
/// uses it: in a lambda, the copy it captured must not be changed either.
bool isUnchangedLocalAt(const DeclRefExpr *Ref, const VarDecl *Variable);

/// Whether \p Record is a class whose objects coroutines may refer to through
/// pointers and references like through `this`: it derives from `CActor`,
/// `CActorInternal` or `CAllowUnsafeThis`.
bool isKnownSafeThisClass(const CXXRecordDecl *Record);

/// Whether \p Record derives from `CActor`, so its member functions can be
/// called through actor calls.
bool isActorCallClass(const CXXRecordDecl *Record);

/// \p E without parentheses, implicit nodes and the copies and moves of
/// constructors that take it.
const Expr *skipWrappers(const Expr *E);

/// Whether \p Lambda, which isn't a coroutine itself, is called where it is
/// made, by \p ParentOf, with \p Call set to the call.
bool isCalledWhereMade(
    const LambdaExpr *Lambda,
    llvm::function_ref<const Stmt *(const Stmt *)> ParentOf,
    const CallExpr **Call = nullptr);

/// What a call or a construction keeps of what it is given (callKept).
struct CCallKept {
  /// What the call makes that holds it, which goes on with it: the object
  /// a constructor makes, and of a body that can't be seen its result, by
  /// type.
  const Expr *Made = nullptr;
  /// The temporaries of the full expression it is kept in that aren't
  /// values of records, the object it is called on or what another argument
  /// refers to, which go on with it.
  llvm::SmallVector<const Expr *, 2> Temporaries;
  /// The holders that are values of records of the frame, the object it is
  /// called on or what another argument refers to, which hold it there.
  llvm::SmallVector<const Expr *, 2> Values;
  /// The members of the object a constructor makes, or a member function
  /// is called on, that hold it as their value, where a body that can be
  /// seen tells that only they do (CParameterKept::Members); else empty,
  /// the object as a whole.
  llvm::SmallVector<const FieldDecl *, 2> ObjectMembers;
  /// Of a member of ObjectMembers that is a record made as an aggregate, the
  /// paths in it that hold it (CParameterKept::MemberPaths).
  llvm::SmallVector<llvm::SmallVector<const FieldDecl *, 2>, 1> ObjectPaths;
  /// Whether it keeps it beyond the frame: in static storage, in a holder
  /// that isn't a value of the frame nor a temporary, or in the frame of a
  /// coroutine.
  bool bKept = false;
};

/// The index callKept is given for the object a member function is called
/// on, which keeps nothing of itself.
inline constexpr unsigned CallObjectIndex = ~0u;

/// What the call or construction \p Parent keeps of what it gives its
/// parameter \p Index as \p Operand, or of its object (CallObjectIndex), of
/// a body that can't be seen when \p bUnseen, the one decision of it (Rule R, parameterKept): nothing of a
/// handle made from a handle, an owner of a buffer, a handle given or
/// called on, or a function that returns a `TCFuture`; else where the
/// callee keeps it (heldIn): what it makes, static storage, the object it
/// is called on and what other arguments refer to, each held there where it
/// is a value of records of the frame (Values), followed where it is
/// another temporary.
CCallKept callKept(const Stmt *Parent, unsigned Index, const Expr *Operand,
                   bool bUnseen, ASTContext &Context);

/// Whether the pointer value \p Pointer is only compared or tested, `_pValue
/// == nullptr`, `if (_pValue)`, `bool(_pValue)` or `(_bEnabled ? _pValue :
/// nullptr) != nullptr`, which reads only the pointer, not what it points
/// to: where its value stops being handed on unchanged (valueEndOf).
bool isOnlyTestedPointer(const Expr *Pointer, ASTContext &Context);

/// Where what an expression designates or points to is relative to the
/// object of a member function (objectStorageOf).
struct CObjectStorage {
  /// Its own storage: the object, a part of it, or what a pointer it holds as
  /// its storage points to (isOwnedStoragePointer), at any depth.
  bool bOwn = false;
  /// What a borrowed pointer or reference of it, at any depth, leads to
  /// (isBorrowedField), which is elsewhere: the buffer of a view.
  bool bBorrowed = false;
  /// Whether a way can't be told.
  bool bUnknown = false;
  /// Whether a way ends at what isn't of the object: a literal, a global, a
  /// local, a number.
  bool bElsewhere = false;
  /// Whether a way that can't be told was cut where nothing tells what it
  /// can hold: past the bound of provenance, or at a static local that can
  /// be changed; not what a call or a constructor whose body can't be seen
  /// makes, which is told by what it is given.
  bool bCut = false;
};

/// What a function keeps of what it is given for a parameter past its call
/// (parameterKept).
struct CParameterKept {
  /// In a member of its object, also of a base, as it is where it ends.
  bool bObject = false;
  /// In what these other parameters refer or point to (a bit for each by
  /// its index), also a member of it or what it owns; all of them where
  /// that can't be told.
  uint64_t Arguments = 0;
  /// In static storage, a global or a static or what one refers to, by a
  /// body that can be seen: a holder that lasts past every call. A body
  /// that can't be seen isn't assumed to keep it there (Rule R).
  bool bStatic = false;
  /// Whether that can't be told: its body can't be seen.
  bool bUnknown = false;
  /// Of bObject, whether what a reference parameter is bound to can be kept
  /// itself, not only what an owner it is owns (OwnerTypes): a reference or
  /// a pointer to it or a part of it, or what can't be told.
  bool bOwnStorage = false;
  /// Whether what it gives back can keep it: of a body that can be seen, as
  /// its returns tell, which the caller follows; else by the type it gives.
  bool bResult = false;
  /// Of bObject, the members of the object it is the value of, assigned or
  /// initialized with it, `m_pInput(_pInput)`, each once.
  llvm::SmallVector<const FieldDecl *, 2> Members;
  /// Of a member of Members that is a record a constructor makes as an
  /// aggregate, `m_Read{_pInput, _pFallback}`, the paths of members in it
  /// that are given it, the member first; a member of Members with none here
  /// holds it as a whole.
  llvm::SmallVector<llvm::SmallVector<const FieldDecl *, 2>, 1> MemberPaths;
  /// Of bObject, whether it is kept in the object other than as the value
  /// of one of Members: in a base, by a member function called on the
  /// object, in a part of a member, or where that can't be told.
  bool bObjectWhole = false;
  bool operator==(const CParameterKept &Other) const {
    return bObject == Other.bObject && Arguments == Other.Arguments &&
           bStatic == Other.bStatic &&
           bUnknown == Other.bUnknown && bOwnStorage == Other.bOwnStorage &&
           bResult == Other.bResult && Members == Other.Members &&
           MemberPaths == Other.MemberPaths &&
           bObjectWhole == Other.bObjectWhole;
  }
};

/// The operand of a `co_return` of \p Function that can run, a temporary
/// of a record of another type than the view (ViewTypes) the coroutine gives,
/// `co_return CText(Text);` of a `TCFuture<CStrSpan>`, that the conversion
/// into the result keeps by reference (Rule R, parameterKept with the
/// temporary not taken): a constructor of the result that takes it by
/// reference, whose body can't be seen, or one whose body keeps it. What the
/// result refers to is gone when the full expression ends. Null when none.
const Expr *temporaryInResult(const FunctionDecl *Function);

/// The first occurrence of the copies a closure keeps, \p IsCopy, that what
/// the lambda coroutine of the call operator \p Operator gives back refers
/// to, as their own storage (objectStorageOf): what the operand of each
/// `co_return` that can run reaches, `co_return &Value`, also through a
/// local, `auto *pValue = &Value; co_return pValue;`, or a view of it, as the
/// result is made from it, by type: a copy or a move of an operand of the
/// result's type holds what its parts refer to; one of another type, made
/// by a conversion in the promise that can't be seen, can also refer to an
/// operand given as an lvalue when the result can hold a pointer, a
/// reference or a view, `co_return Value;` into a `CResult` with an
/// `int const *` member. Not a copy of it in a result that isn't a pointer,
/// a reference or a view. Null when none.
const Expr *copyInResult(const FunctionDecl *Operator,
                         llvm::function_ref<bool(const Expr *)> IsCopy);

/// Where what \p E, in \p Method, designates, of a glvalue, or points to, of
/// a pointer, is relative to the object of \p Method, `this` or its explicit
/// object parameter, by provenance (CProvenance::reach): through each load,
/// by the member the pointer is loaded from, also through what the member
/// functions it calls give back (returnedRoots), `CImp::f_GetStr()`, only
/// the branch a constant condition takes; arithmetic of a pointer and a
/// number, `m_pStr + m_Length`, is where the pointer is. What a function
/// whose returns can't be seen, or a constructor that doesn't give its
/// members what it is given as it is, makes of what can refer to the object
/// can't be told; a copy the compiler defines is where its source is.
CObjectStorage objectStorageOf(const Expr *E, const CXXMethodDecl *Method,
                               ASTContext &Context);

/// Where what \p E designates or points to, at \p Level of provenance, 1 for
/// what the pointers of an object point to, is relative to the objects \p
/// IsObject is true of, like the copies a closure keeps, as objectStorageOf
/// tells of the object of a member function.
CObjectStorage objectStorageOf(const Expr *E,
                               llvm::function_ref<bool(const Expr *)> IsObject,
                               ASTContext &Context, unsigned Level = 0);

class CProvenance;

/// Where what \p E holds at \p Level of provenance is relative to the
/// objects \p IsObject is true of, as objectStorageOf tells, each object
/// reached, \p At at \p AtLevel, its own storage when \p OwnAt is true of it
/// by what the way takes of each level (CProvenance::projections of \p
/// Walk), else borrowed.
CObjectStorage
objectStorageOf(const Expr *E, llvm::function_ref<bool(const Expr *)> IsObject,
                llvm::function_ref<bool(const Expr *At, unsigned AtLevel,
                                        const CProvenance &Walk)>
                    OwnAt,
                ASTContext &Context, unsigned Level);

/// Whether \p Method, whose body can be seen, only reads and writes the
/// storage of its object, or what isn't of the object, not what its borrowed
/// pointers point to (objectStorageOf), by each statement that runs: calls
/// only member functions of a part of it that do the same, which an override
/// can't replace, `return CImp::f_GetStr();`, and gives nothing of the
/// object that can refer to it to a function.
bool readsOnlyOwnStorage(const CXXMethodDecl *Method, ASTContext &Context);

/// Whether \p S names \p Copy, a value held where the coroutine runs, a
/// parameter taken by value or a capture by copy, like a view, only to use a
/// part of it that is its own, also of a member of it by value that holds a
/// view, `_Source.m_Text`: a member that holds no pointer, reference or view
/// (holdsReference), `Text.m_Length`, `_Source.m_Line`, `Text.m_Length = 0`
/// or bound to a reference, or what a const member function of it that reads
/// only its own storage (readsOnlyOwnStorage) gives, a value of only values,
/// `_Source.m_Text.f_GetLen()`, or a pointer compared or tested,
/// `_Buffer.f_GetStr() != nullptr`, or a pointer of it compared or tested,
/// `_pValue == nullptr`: that is in the frame or the closure, unlike the
/// data the view or pointer refers to; also a reference it gives into its
/// own storage (callResultOf), `_Source.f_GetPosition().m_Line`. \p Held is
/// the type the frame or the closure holds, of a capture the closure's field
/// (closureFieldType), not the type of the variable it copies: `[Text]` of
/// `auto const &Text = Span` holds a view. One predicate for every check
/// that asks whether a use of a view reads what it refers to.
bool readsOnlyOwnPart(const Stmt *S, const ValueDecl *Copy, QualType Held,
                      ASTContext &Context);

/// The type of the field of \p Lambda's closure that \p Capture is, what
/// the closure holds of it: of a copy of a reference, the type it refers to.
QualType closureFieldType(const LambdaExpr *Lambda,
                          const LambdaCapture &Capture);

/// Whether the function \p Function, whose body can be seen, returns only
/// what has static storage: a string literal, `return "Name";`, null, a
/// number, or the address of a static variable, `return &g_Value;`, a static
/// array, or one by reference, `return s_Value;` of `int const &`.
bool returnsOnlyStatic(const FunctionDecl *Function);

/// Whether each of \p Values, what a function gives back, is of static
/// storage, as returnsOnlyStatic tells, also by reference with
/// \p ByReference, like the values a coroutine gives with `co_return`.
bool onlyStatic(llvm::ArrayRef<const Expr *> Values, bool ByReference);

/// Whether \p Lambda captures \p Variable by reference, and so does each
/// lambda around it that captures it, so what it assigns to it is assigned to
/// the variable, not to a copy in a lambda around it, `[p] { [&p] { p =
/// nullptr; }(); }`.
bool capturedByReferenceThroughout(const LambdaExpr *Lambda,
                                   const ValueDecl *Variable,
                                   ASTContext &Context);

/// Whether the body of the constructor \p Constructor sets the pointer member
/// \p Field to what \p Keeps doesn't tell keeps what it is given, `m_pValue =
/// nullptr;`, before anything else can use it or the body can leave, so what
/// its initializer kept, `m_pValue(&_Value)`, is gone.
bool resetsFirst(const CXXConstructorDecl *Constructor, const FieldDecl *Field,
                 llvm::function_ref<bool(const Expr *)> Keeps);

/// What awaiting \p Operand awaits: each value of a conditional, `co_await
/// (bChoose ? fg_OnResume(A) : fg_OnResume(B))`, what a comma gives last, and
/// an awaiter made before, `co_await fg_Move(Awaiter)` of `auto Awaiter =
/// fg_OnResume(...)`, also through a reference to it, `auto &Alias =
/// Awaiter`. A value that can't be followed, like a local made from itself,
/// gives a null entry.
llvm::SmallVector<const Expr *, 2> awaitedValues(const Expr *Operand);

/// The `fg_OnResume` calls that awaiting \p Operand awaits, for each of the
/// values of `awaitedValues`, also those a function whose body can be seen
/// gives back, `f_Watch()`, null for one that isn't.
llvm::SmallVector<const CallExpr *, 2> onResumeCalls(const Expr *Operand);

/// The awaits that a variable initialized with \p Init holds the result of:
/// the await, `co_await fg_OnResume(...)`, or those of the values of a
/// conditional, `bChoose ? co_await A : co_await B`. A value that isn't an
/// await gives a null entry. With \p Context, of a conditional whose
/// condition is a constant, `t_bStop ? co_await A : co_await B`, the value it
/// chooses.
llvm::SmallVector<const CoroutineSuspendExpr *, 2>
holderAwaits(const Expr *Init, const ASTContext *Context = nullptr);

/// The cleanup lambdas of the guard \p Holder that `co_await
/// fg_AsyncDestroy(Lambda)` gives, also of each value of a conditional.
llvm::SmallVector<const LambdaExpr *, 2>
asyncDestroyLambdas(const VarDecl *Holder);

/// The lambda that \p Argument of `fg_AsyncDestroy` is, also one a factory
/// lambda held in an unchanged local returns, `fg_AsyncDestroy(fMake())`.
const LambdaExpr *cleanupLambdaOf(const Expr *Argument);

/// The functions that a call of \p Method can run: itself and, when the call
/// is virtual, what overrides it in the file, also through other overrides.
llvm::SmallVector<const CXXMethodDecl *, 4>
dispatchedMethods(CMemberCall Call);

/// Whether \p Holder holds the guard of `fg_AsyncDestroy` of a lambda.
bool isAsyncDestroyHolder(const VarDecl *Holder);

/// Updates \p Armed, the locals whose destruction runs a cleanup lambda,
/// for what \p S does: a scope exit, `g_OnScopeExit / [...]`, or the guard of
/// `fg_AsyncDestroy`, is armed where it is declared, and runs unless
/// cancelled by `f_Clear()` or `f_ClearFunctor()` first, or a scope exit run
/// early, `Cleanup()`, which clears it. The guard of `fg_AsyncDestroy` is
/// also disarmed when moved away, `fg_Move(Cleanup)` or given to an rvalue
/// reference. Calls \p OnRun with each lambda that \p S runs early: a scope
/// exit that is armed, called, or the cleanup of a guard awaited early,
/// `co_await fg_Move(Cleanup)`, which the move before disarmed.
void updateArmedCleanups(
    const Stmt *S, llvm::SmallPtrSetImpl<const VarDecl *> &Armed,
    llvm::function_ref<void(const LambdaExpr *Lambda, const VarDecl *Holder)>
        OnRun);

/// Whether \p S suspends, outside of the lambdas in it, like an argument
/// `(co_await fg_Work(), 1)`, where it runs: not in the arm of a conditional
/// that a constant condition doesn't choose, `false ? co_await fg_Work() : 1`,
/// nor on the right side of a `&&` or `||` whose constant left side skips it.
bool suspendsIn(const Stmt *S, const ASTContext &Context);

/// The pointer operand of \p Access, a subscript or a dereference, when what
/// it points to is accessed after a suspension in the same expression, like
/// the `p` of `p[(co_await fg_Work(), 0)]`, `*(p + (co_await fg_Work(),
/// 0))` or `(p + (co_await fg_Work(), 0))[0]`: the pointer is read before
/// the suspension, but what it points to is used after it. Of an assignment,
/// also a compound one, whose right side suspends, what its target is reached
/// through, `p` of `*p += co_await fg_Work()`, `this` of a member, or a
/// reference that names it, which is written after it.
const Expr *accessedAfterSuspension(const Stmt *Access,
                                    const ASTContext &Context);

/// The variables or `this` that the pointer \p Pointer is made of, past
/// casts and arithmetic, like `pValue` of `pValue + 1`, both of a
/// conditional, `bChoose ? pFirst : pSecond`.
llvm::SmallVector<const Expr *, 2> pointerRoots(const Expr *Pointer);

/// The type of the parameter that the argument \p iArgument of \p Call, a
/// call or a construction, is given to: of the function it calls, after the
/// object of a member operator, or of the type of what it calls through, like
/// a pointer to a function or to a member function. None when it can't be
/// told, also of an argument given to a C ellipsis, `fg_Log("%d", m_Value)`.
std::optional<QualType> argumentParameterType(const Expr *Call,
                                              unsigned iArgument);

/// Whether \p Type is an iterator, like `TCMap<...>::CIterator`, which is at
/// an entry through pointers.
bool isIteratorType(QualType Type);

/// Whether \p S jumps, with a `goto` or a label, outside of the lambdas in
/// it, which can pass a test or run what is written before something again.
bool hasJumps(const Stmt *S);

/// The statements of \p Body, a compound statement, that run each time it
/// runs: those before the first one that can return, jump or throw, also
/// past the cleanups and parentheses around one. With \p CallsLeave, also
/// before one that calls what can throw, for a body run where what it
/// throws is caught.
llvm::SmallPtrSet<const Stmt *, 8>
statementsBeforeLeaving(const Stmt *Body, bool CallsLeave = false);

/// Whether a statement of \p Body that runs each time it does, before \p
/// Read, assigns \p Variable what \p Replaces tells replaces what it held,
/// like the `pValue = &Local` before `*pValue` in a lambda that captures
/// `pValue` by copy, so that the read is of that.
bool reassignedBefore(const Stmt *Body, const ValueDecl *Variable,
                      const Expr *Read, const SourceManager &SM,
                      llvm::function_ref<bool(const Expr *)> Replaces);

/// Whether \p S is in the `try` block of a `try` statement of the function
/// or lambda it is in, where what it throws can be caught.
bool insideTryBlock(const Stmt *S, ASTContext &Context);

/// The variables that an assignment to \p Left can assign: the one it names,
/// also through parentheses and casts to a reference, `static_cast<int
/// *&>(pValue)`, the right side of a comma, either of a conditional,
/// `(bFirst ? pFirst : pSecond)`, which assigns only one of them, and what a
/// local pointer points to, `*ppValue` with `int **ppValue = &pValue`.
llvm::SmallVector<const DeclRefExpr *, 2> assignedVariables(const Expr *Left);

/// Whether \p E calls a phase guard, a `DMibActorPhaseGuard` function like
/// `f_CheckDestroyedOnResume()`, which registers a callback with
/// `fg_OnResume` that ends the coroutine on resume in the phases it guards.
/// What is awaited is told by `awaitedValues`.
bool isPhaseGuardCall(const Expr *E);

/// Whether the parameter that argument \p iArgument of \p Call binds to is a
/// non-const reference, of the callee or of the function type it is called
/// through.
bool mayAssignArgument(const CallExpr *Call, unsigned iArgument);

/// Whether the local or parameter \p Variable can be given another value in
/// its function: assigned, incremented, moved or swapped from, or passed by
/// non-const reference or address.
bool isChangedVariable(const VarDecl *Variable);

/// Whether \p Variable, or a member, an element or a base of it, is written
/// in \p Scope, also in the lambdas it makes, other than by the name \p
/// Except: assigned, incremented, called with a member function that isn't
/// const, or bound or given to a reference or pointer that isn't to const.
/// A move, what gives it back as an xvalue, `fg_Move(fRead)`, and a const
/// member function, `if (fRead)`, aren't writes.
bool writtenIn(const ValueDecl *Variable, const Stmt *Scope,
               ASTContext &Context, const Expr *Except = nullptr);

/// The evaluated references to \p Decl in \p Scope, also in the lambdas it
/// makes; the references of each scope are found once.
llvm::SmallVector<const DeclRefExpr *, 2>
referencesIn(const Stmt *Scope, const ValueDecl *Decl, ASTContext &Context);

/// Whether the local that \p Use refers to is changed elsewhere than by
/// \p Use, like the move that gives its value away, `fg_Move(Actor)`.
bool isChangedOtherThanBy(const DeclRefExpr *Use);

/// Whether \p S gives \p Variable another value, not counting the copies
/// lambdas in it capture.
bool isChangedIn(const VarDecl *Variable, const Stmt *S);

/// The initializer of the local \p E names when it keeps its initial value,
/// like `g_Dispatch(self)` of `auto Dispatch = g_Dispatch(self)`, and \p E
/// otherwise.
const Expr *unchangedLocalValue(const Expr *E);

/// Whether \p Actor is an empty actor, which a timer replaces with the
/// current one: the default argument, `{}`, `nullptr` or `TCActor<>()`, also
/// in an unchanged local, `TCActor<> Empty; fg_RegisterTimer(..., Empty)`.
bool isEmptyActor(const Expr *Actor, int Depth = 0);

/// Whether the integer \p Value is made of the value of a pointer, which a
/// cast can make a pointer again: a conversion of a pointer to an integer,
/// `reinterpret_cast<umint>(&m_Value)`, through parentheses, conversions,
/// offsets, the right of a comma and the arms of a conditional that can run,
/// and an integer local \p Carries is true of.
bool madeOfPointer(const Expr *Value,
                   llvm::function_ref<bool(const VarDecl *)> Carries = {});

/// Whether \p E refers to the object of the code it is in, or the actor that
/// owns it: `this`, `*this`, a member of a helper object that refers to its
/// owner, which Malterlib names after `this`, like `m_pThis` or `&mp_This`, or
/// an unchanged local alias of one of them: the object itself by
/// objectRelation.
/// With \p Context, an alias that a lambda the use is in copies and changes
/// is not one.
bool refersToOwnObject(const Expr *E, ASTContext *Context);

/// Whether \p Parameter, of a free or static member function, points or
/// refers to the object of an actor, `CActor *_pThis`, also as an
/// instantiation makes it, `t_CActor *_pActor` of `fg_Run<CApp>`: what the
/// function is given there must be the object of the actor it runs on.
bool takesActorObject(const ParmVarDecl *Parameter);

/// Whether \p Function is one of MoveFunctions or ForwardFunctions, of one
/// parameter, that gives a reference or a pointer: a cast of its argument,
/// whether its body is in sight or not, which is held to that where it is
/// defined (beyondCast). Not one that only declares DMibForwardsArgument: that
/// tells what it gives, not that it does nothing else.
bool listedCast(const FunctionDecl *Function);

/// The statement of \p Definition, a function with a body, that does more
/// than give its parameter through casts, or through other listed ones, beside
/// static assertions, names of types, using-declarations and empty statements;
/// null when there is none.
const Stmt *beyondCast(const FunctionDecl *Definition);

/// Whether \p Function only gives back what it is given, as a reference or
/// pointer: its body returns a parameter, also through casts, after nothing
/// but static assertions, like `fg_Forward` and `fg_Move`, or it is a builtin
/// like `std::move`. What matters is what is done with the result.
bool returnsItsParameter(const FunctionDecl *Function);

/// Whether \p Function only constructs or destroys with its parameter
/// \p iParameter, an object it is given: deletes it, calls its destructor,
/// frees its memory as a `void *`, gives it to a constructor, or compares it,
/// with null or another pointer, `_pFirst == _pSecond`, also through casts, functions that give it back and functions that
/// do only that with it, like `fg_DeleteObject` and `fg_ConstructObject`. That
/// manages the object; it doesn't use it like `this`.
bool onlyConstructsOrDestroys(const FunctionDecl *Function,
                              unsigned iParameter);

/// Whether \p Declaration is such a parameter, which isn't changed: the
/// object of the actor the function runs on, used like `this`.
bool isActorObjectParameter(const ValueDecl *Declaration);

/// Whether \p E is the own object of the actor by what it is made from, not
/// by its name: `this` (or the explicit object); the member the framework
/// macro DelegatedActorImplementationMacro declares (told by the macro
/// expansion its declaration is written in), `m_pThis`, read on such an
/// object; or a local, also a lambda's init capture, initialized from one of
/// them and never given another value, `auto pThis = m_pThis`, also as a
/// lambda captures it, `[pThis]`. Through casts to a base, `*` and `&`. Never
/// a parameter (isActorObjectParameter tells `_pActor` of a static or free
/// function). The one place that tells the own object other than `this`;
/// relationToOwnActor, isOwnRoot and namesOwnObject ask it. \p bOfThis is
/// set when what is proven is the object of `this` itself (not the actor a
/// member holds), which is the own object only where `this` is.
bool provenOwnObject(const Expr *E, bool *bOfThis = nullptr);

/// The class that what \p Call to `fg_Construct` returns constructs: the
/// object of the holder it converts to, like the `CInternal` of
/// `TCUniquePointer<CInternal>`; null where that can't be told.
const CXXRecordDecl *constructedByConstruct(const CallExpr *Call,
                                           ASTContext &Context);

/// A call of a function of ConstructionFunctions (constructionOf): the class
/// it constructs (null where that can't be told) and the first argument of
/// the constructor's.
struct CConstruction {
  const CXXRecordDecl *Class = nullptr;
  unsigned Offset = 0;
};
/// Of a call of a function of ConstructionFunctions, by its entry's kind:
/// `class` (constructedByConstruct, or the first template argument of the
/// class of its result), `template`, `pointee`, `alias:Name`; nothing of
/// another call.
std::optional<CConstruction> constructionOf(const CallExpr *Call,
                                            ASTContext &Context);
/// Whether \p Function is one of ConstructionFunctions.
bool isConstructionFunction(const FunctionDecl *Function);

/// What makes `DMibOwnActor` (AnnotationOwnActor) on a declaration a misuse,
/// which credits nothing (the closed list).
enum class EOwnActorMisuse {
  None,
  /// Not a pointer or a reference.
  NotPointer,
  /// A static data member, which no object owns.
  Static,
  /// Stated only on a later declaration of the function, which the calls
  /// that see the first don't verify.
  LaterDeclaration,
  /// A parameter of a lambda, whose calls through what holds it aren't
  /// verified.
  Lambda,
  /// A parameter of a function that overrides one whose parameter isn't
  /// declared alike: a call through that one isn't verified.
  Override,
};

/// Of `DMibOwnActor` on \p Declared (a parameter: on any of its function's
/// declarations): the misuse it is, or None; nullopt where it isn't written.
std::optional<EOwnActorMisuse> ownActorMisuse(const ValueDecl *Declared);

/// Whether \p Declared, a parameter or a data member, is declared
/// `DMibOwnActor` and that isn't a misuse (ownActorMisuse): it is the own
/// object of the code of its function or its object (provenOwnObject).
bool declaredOwnActor(const ValueDecl *Declared);

/// What a declaration is to the own object of the actor by itself: the
/// declaration part of provenOwnObject and isOwnActorObject, which the phase
/// rows ask of the steps of a place (CVerification::entriesPlace).
enum class EOwnActorDeclaration {
  None,
  /// A data member that, read on the own object, is the own actor: the member
  /// DelegatedActorImplementationMacro declares, `m_pThis`, or one declared
  /// `DMibOwnActor`.
  Member,
  /// A data member that is the own actor read on `this` itself (or the
  /// explicit object): a hand-written `m_pThis` of a helper, a name the
  /// checks still trust (setNamedOwnObject).
  NamedMember,
  /// A parameter declared `DMibOwnActor`: the own actor while it isn't given
  /// another value.
  DeclaredParameter,
  /// A parameter named for it, `_pThis` of a static or free function of a
  /// phase or of a helper's constructor (setNamedOwnObject).
  NamedParameter,
  /// The actor parameter of a static or free function
  /// (isActorObjectParameter).
  ActorParameter,
};
/// Of \p Declared: what it is to the own object (the first kind above that
/// applies).
EOwnActorDeclaration ownActorDeclaration(const ValueDecl *Declared);

/// Whether \p E is in the construction a construction function makes with
/// what it is given (NMib::fg_ConstructObject, a member of NMib::TCConstruct,
/// which `fg_Construct` gives on to, `std::construct_at`): its arguments are
/// what those calls were given, verified there (malterlib-actor-phase's DMibOwnActor rule, and
/// malterlib-actor-dispatch-this at the call).
bool inConstructMachinery(const Expr *E, ASTContext &Context);

/// Whether the names the checks still trust for the own object, the stopped
/// kinds of provenOwnObject (a `_pThis` parameter of a static or free phase
/// function or of a helper's constructor, a hand-written `m_pThis` of a
/// helper), are used: on, except under the debug option DebugNoNamedOwnObject
/// of malterlib-actor-phase or malterlib-coroutine-actor-reference (`true`);
/// with \p bList (its value `list`) each declaration they credit is printed.
void setNamedOwnObject(bool bEnabled, bool bList = false);

/// Whether \p E refers to the object of the actor the code it is in runs on:
/// what refersToOwnObject accepts, or such a parameter, `_pThis`, also
/// through unchanged local aliases.
bool refersToCurrentActorObject(const Expr *E, ASTContext *Context);

/// The lambda that \p E is: a lambda expression, a local of its closure
/// type, or `fg_Move` of one of them. Null otherwise.
const LambdaExpr *asLambda(const Expr *E);

/// What an expression is relative to an object (objectRelation).
enum class EObjectRelation {
  /// Another object, also what doesn't involve it.
  Unrelated,
  /// The object itself, also through parentheses, casts of any kind, its
  /// address or a pointer to it, the temporaries and cleanups around it, both
  /// values of a conditional that both are, the right of a comma, a move or
  /// a forward of it, or a local reference or pointer to it.
  SameObject,
  /// A member of it, also of a member.
  Subobject,
  /// What is in it: an element, what a subscript or a member function of it
  /// gives by reference or pointer, a local iterator made from it, and what
  /// is reached from one of these.
  Entry,
  /// What is made of it in a way that can't be told.
  Unknown,
};

/// What objectRelation tells of an expression.
struct CObjectRelation {
  EObjectRelation Kind = EObjectRelation::Unrelated;
  /// Of a subobject or an entry, the member access that reaches the first
  /// member from the object, `mp_Items` of `mp_Items[0].m_Value` relative to
  /// `this`, when there is one.
  const MemberExpr *Outermost = nullptr;
  /// Whether it is reached through a pointer or a reference that the object,
  /// or what is reached from it, holds: a pointer or reference member, or one
  /// held in an entry, `m_pApp->m_Value` or `mp_Items[0]->m_Value`, or an
  /// owning pointer to an actor, which has a life of its own. What that
  /// points to can be another object, unlike what a local pointer or
  /// reference to it, or a parameter, points to.
  bool bThroughPointer = false;
  /// Whether it is a value a member function made from it, which can refer
  /// into it, like a view or a handle, or be a copy, `mp_Items.f_Copy()`.
  bool bCopy = false;
  /// Whether it is in a member of a union, at any depth, also through a local
  /// alias, whose assignment can end the life of another member of it,
  /// `int &Slot = mp_Items.m_Empty`.
  bool bInUnion = false;
  /// How many collections or owning pointers deep it is, of any kind: 1 for
  /// an entry of a collection of the object, `mp_Items[0]`, or what an
  /// owning pointer member owns, `*mp_pData`, 2 for an entry of a collection
  /// in that, `mp_Items[0].m_Children.f_FindEqual(1)`, or what an owning
  /// pointer in an entry owns, `*mp_Items[0].m_pData`. The most it can be,
  /// kept however it is reached, like the flags.
  unsigned EntryDepth = 0;
  /// Of those, how many are steps into what is stored, by a reference or a
  /// pointer, not a value made from what it is in, like a view, a handle or
  /// an iterator, `mp_Items.f_View()`, which can refer to that itself: what
  /// a change through it can change is no deeper. The least of what it can
  /// be.
  unsigned StoredDepth = 0;
  /// Whether it is a value made from what it is in that can refer to that
  /// itself, like a view or a handle, whose `operator->` gives that, not
  /// what an owning pointer owns one deeper.
  bool bMadeValue = false;
  /// Whether, as a pointer, it can be null: a value of a conditional is,
  /// `bKeep ? this : nullptr`, or it is a `dynamic_cast` to a pointer, which
  /// gives null when the object isn't of the class, also through what keeps
  /// what it is made of, like casts, local aliases, `*&pMaybe`, and helpers
  /// that give back what they are given, `fg_Move(pMaybe)`. When any of what
  /// it can be can.
  bool bCanBeNull = false;
  /// Whether it is what a copy of a shared owner points to, which the copy
  /// keeps alive (OwnerTypes), `*pData` of `auto pData = mp_pData`:
  /// using it isn't using what can be erased, though what is looked up in it
  /// can be, and changing it changes what the source points to. When all of
  /// what it can be are.
  bool bKeptAlive = false;
  bool operator==(const CObjectRelation &Other) const {
    return Kind == Other.Kind && Outermost == Other.Outermost &&
           bThroughPointer == Other.bThroughPointer && bCopy == Other.bCopy &&
           bInUnion == Other.bInUnion && EntryDepth == Other.EntryDepth &&
           StoredDepth == Other.StoredDepth && bMadeValue == Other.bMadeValue &&
           bCanBeNull == Other.bCanBeNull && bKeptAlive == Other.bKeptAlive;
  }
};

/// Whether a value of \p Type can refer to what it was made from: a
/// reference, a pointer, a view of ViewTypes, an iterator, or a class with
/// one, also in a base or a member it holds by value, or one that isn't
/// defined. Not a number, nor a value all its own, a copy.
bool canReferBack(QualType Type, const ASTContext &Context);

/// Whether a copy of \p Type can point where what it is copied from points,
/// the copy model: a pointer, a reference, a view of ViewTypes, an iterator,
/// or an object the compiler copies member by member with such a member,
/// also of a base or of a member it holds by value, or one that isn't
/// defined; not one whose copy constructor is its own, which owns what it
/// copies, `CStr`, nor one of only values.
bool copySharesPointees(QualType Type, const ASTContext &Context);

/// Whether \p Type, also of what a pointer or reference to it is, is a
/// collection: a class, not an iterator, with a member function of
/// RemovingMethods, also of a base.
bool isCollectionType(QualType Type);

/// Whether \p Type is like a pointer (ownedPointee) that holds what it gives
/// in it, like an optional: as a member of that type, in a union, or as
/// bytes, also of a member or a base it holds by value; not one that only
/// points to it.
bool holdsValueInline(QualType Type);

/// What an owning pointer, \p Type, points to: a class like one, not an
/// iterator, with `operator->` giving a pointer or `operator*` giving a
/// reference, also inherited, also an instantiation of a member template,
/// like a `TCUniquePointer<CItems>`. Null for another type.
QualType ownedPointee(QualType Type);

// The two levels of a copy. A copy is new at its own level: its storage,
// its members held by value and its entries are its own (bCopy, isCopyStorage);
// what its borrowed parts lead to, references, pointers that aren't storage it
// owns, and what shared owners point to (isBorrowedField, OwnerTypes),
// is what the source's lead to, one level down (objectRelation clears bCopy
// when it follows one). A mixed object is both, by its fields.

/// Whether pointer member \p Field is storage its object owns: of a
/// collection that is a class template, not a view, pointing to what isn't a
/// collection itself, its elements or its nodes, `t_CValue *m_pData`.
bool isOwnedStoragePointer(const FieldDecl *Field);

/// Whether member \p Field holds what its object only refers to: a
/// reference, a pointer that isn't owned storage (isOwnedStoragePointer), or
/// a pointer to a member.
bool isBorrowedField(const FieldDecl *Field);

/// Whether what the member \p Field points or refers to is told by what the
/// code of its class gives it (DMibSetByOwnClass): of a borrowed member
/// (isBorrowedField) of a class that is neither an owner (OwnerTypes) nor a
/// view only when it is annotated so, as anything else can give it another
/// value; of any other member always.
bool targetToldByOwnClass(const FieldDecl *Field);

/// Whether a value of \p Type has parts that lead to what it doesn't own,
/// which a copy shares with its source: a reference or pointer, a borrowed
/// member (isBorrowedField), a shared owner (OwnerTypes), a view, an
/// iterator, a closure, what can't be looked into, a collection of elements
/// that have such parts, or a class with any of these by value, as a member,
/// a base or an array element at any depth. Not a unique owner of what has
/// none, nor a value held inline, like an optional of one.
bool hasBorrowedParts(QualType Type, const ASTContext &Context);

/// Whether a value of \p Type is independent of what it is made from, so
/// that a copy of it keeps nothing of that: it has no borrowed parts
/// (hasBorrowedParts), plain value data, a uniquely owning pointer of what
/// is independent, or a collection of independent elements, `TCVector<int>`.
bool isIndependentType(QualType Type, const ASTContext &Context);

/// Whether a copy of a value of \p Type is new at its own level, a copy of
/// what it holds by value: a class with data of its own, also a mixed one or
/// a shared owner, not one that only refers, a view of pointers, a view of
/// ViewTypes or an iterator, which is what it refers to.
bool isCopyAtOwnLevel(QualType Type, const ASTContext &Context);

/// Whether \p Relation is of the own storage of a copy, none of what its
/// source is (bCopy): what it points to through its borrowed parts is
/// related again, as objectRelation tells.
bool isCopyStorage(const CObjectRelation &Relation);

/// Whether \p Relation is of the object itself or what it holds by value: the
/// object, or a member of it, also of a member or an element of an array
/// member, not reached through a pointer or a reference it holds, nor a value
/// made from it.
bool isHeldByValue(const CObjectRelation &Relation);

/// What \p E, a pointer, can be seen to point to as an expression: what it
/// is the address of, `&X` or `std::addressof(X)`, also through an unchanged
/// local pointer made with that, `auto ppItems = &pItems`. Null otherwise.
const Expr *addressedExpr(const Expr *E);

/// What the member \p Member of an unchanged local made by an aggregate is
/// made with, `Holder.m_ppValue` of `CHolder Holder{&t_pValue}`, also of a
/// member of a member held by value, or null.
const Expr *localMemberInit(const Expr *Member);

/// Whether \p E is a pointer that is held in what it is reached from: a
/// member, `m_pApp`, an element, `mp_Items[0]` of pointers, what a member
/// function or an operator gives a reference to, or what a pointer to a
/// pointer points to, `*ppItems`, not a local alias or a parameter, nor what
/// an assignment, a comma or a conditional gives. objectRelation tells such a
/// pointer as what holds it, its value as through a pointer.
bool isStoredPointer(const Expr *E);

/// What \p E, a pointer, points to relative to the object: objectRelation of
/// it, through a pointer when it is held in what it is reached from
/// (isStoredPointer), `m_pApp` given by reference to a pointer. Of anything
/// else what objectRelation tells.
CObjectRelation pointeeRelation(const Expr *E,
                                llvm::function_ref<bool(const Expr *)> IsObject,
                                ASTContext *Context);

/// Whether \p Type, also of what a pointer or reference to it is, holds its
/// elements in it, fixed in number: a built-in array, or one of
/// FixedArrayTypes, like `std::array`.
bool isFixedArrayType(QualType Type, const ASTContext &Context);

/// Whether \p Method gives a reference to the object it is called on: one
/// that returns a reference to its own class, or a base of it, and whose body,
/// when it can be seen, returns `*this` or its explicit object parameter,
/// `CItems &f_Entries() { return *this; }`, also through a local alias or an
/// address, `&*this`, or a pointer to it, `return this;` (returnedRelation).
bool givesItsObject(const CXXMethodDecl *Method);

/// What \p Method, whose body can be seen and which returns a reference or a
/// pointer, gives of the object it is called on: what each value it returns
/// is relative to `this` or its explicit object parameter (objectRelation),
/// merged. None when its body can't be seen, or while it is worked out.
std::optional<CObjectRelation> returnedRelation(const CXXMethodDecl *Method,
                                                ASTContext *Context);

/// What objectRelation told of the expressions of one body, for one question of which
/// object: answers that rested on no open question and not on the budget.
struct CObjectRelations {
  llvm::DenseMap<const Expr *, CObjectRelation> Told;
};
/// What \p E is relative to the object, what \p IsObject is true of, like
/// `this`, a parameter or the object of an actor: one classifier, a switch
/// over every class of expression, that tells the receiver of a call, what is
/// moved, deleted, assigned or given on, what an alias, an iterator or a
/// lookup refers to, and whether an expression is the object itself or
/// reaches into it. With \p Context, a local alias that a lambda the use is
/// in copies and changes isn't followed.
CObjectRelation objectRelation(const Expr *E,
                               llvm::function_ref<bool(const Expr *)> IsObject,
                               ASTContext *Context,
                               CObjectRelations *Shared = nullptr);

/// Whether \p Method is named as one of \p Patterns (matchesNamePattern), or
/// is one whose body calls such a member function of its object, `this` or
/// its explicit object parameter, `f_GetArray(_Len)` of `f_SetLen(_Len);
/// return f_GetArray();`, also deeper, but not one that can't change it, nor
/// in a lambda. \p Patterns stay where they are while the AST is analyzed.
bool callsOwnMethod(const CXXMethodDecl *Method,
                    llvm::ArrayRef<llvm::StringRef> Patterns);

/// The lambda that \p Call calls, `fRead()` or `fRead.operator()()`. Null
/// otherwise.
const LambdaExpr *calledLambda(const CallExpr *Call);

/// Whether \p Variable, which a lambda captures, holds a pointer or reference
/// to the object of the code it is in: an init capture like
/// `[pThis = this]`, or an unchanged local like `auto *pThis = this` that is
/// captured by copy. With \p OwnObject, also what refersToOwnObject accepts,
/// and without, also a pointer or reference into it, `[pValue = &m_Value]`.
bool isCapturedAliasOfThis(const VarDecl *Variable, bool OwnObject);

/// Whether \p E is the actor of the code it is in: each object the handle is
/// of (handleObjects) is the object of the current actor, `self`,
/// `fg_ThisActor(this)`, also through a local handle, by what reaches where it
/// is named.
/// The values what \p Ref names can hold where it is: of a copy a closure
/// keeps that its body doesn't change, what it copies where the closure is
/// made; of a local reference bound to what isn't a local slot, what it is
/// bound to; else what each definition of the slots it designates
/// (designatedSlots) that reaches there gives (localSlotReaching). None when
/// that can't be told: a change whose value can't be told, `Actor.f_Clear()`,
/// what a parameter is given, a copy a mutable closure changes; except, where
/// the flow can't tell, the initializer of a local that nothing but this use
/// changes by an assignment (isUnchangedLocal), until what a member function
/// that isn't const writes in its object is told.
std::optional<llvm::SmallVector<const Expr *, 2>>
namedValues(const DeclRefExpr *Ref, ASTContext &Context);

/// The objects whose actor the actor handle \p Handle is of where it is:
/// what `fg_ThisActor(X)` is given and what `X->self` is read of, through
/// conversions, moves, casts, a weak handle and the handle it locks, each
/// value of a conditional (of a constant one the value it chooses), and of a
/// local handle, a parameter or a copy a closure keeps, those of each value
/// that reaches where it is named (localSlotReaching); none when that can't
/// be told.
std::optional<llvm::SmallVector<const Expr *, 2>>
handleObjects(const Expr *Handle, ASTContext &Context);

bool isOwnActor(const Expr *E, ASTContext &Context);

/// The name of the class or class template of \p Type, or an empty name.
StringRef recordName(QualType Type);

/// Whether \p Node is in what a constant condition never runs, unless a jump
/// to a label in it can reach it: the branch of an `if` it doesn't take, `if
/// (false)`, the body of a loop whose condition is false, `while (false)`, the
/// arm of a conditional it doesn't choose, or the right side of `&&` or `||`
/// it doesn't evaluate; not past the function or lambda it is in.
bool isInNeverTakenBranch(const DynTypedNode &Node, ASTContext &Context);

/// Whether \p S never runs: it isn't evaluated, like in `decltype` or
/// `sizeof`, or is in a branch of an `if constexpr` that is discarded, or in
/// one that a constant condition never takes, `if (false)`.
bool isNeverRun(const Stmt *S, ASTContext &Context);

/// Whether \p Call takes the address of its argument: `std::addressof`,
/// `fg_AddressOf` or `__builtin_addressof`, like `&` without its overloads.
bool isAddressOfCall(const CallExpr *Call);

/// Whether \p Call is clang's address-of (`std::addressof`, `__addressof`,
/// `__builtin_addressof` by their builtin IDs): what it gives is the address
/// of its argument, as `&` without its overloads. A function only NAMED so
/// (isAddressOfCall) takes the address of its argument, but what it gives is
/// a call's result.
bool isBuiltinAddressOf(const CallExpr *Call);

/// Whether \p Call can give back the object it is given, for a use that is
/// followed TO a report: a recognised move or forward, or another function, not
/// called on an object, that takes only it, by reference, and gives a reference
/// to its type: nothing says that it doesn't. (What is TRUSTED asks
/// isRecognisedMoveOrForward or givesItsArgument.)
bool canGiveItsArgument(const CallExpr *Call);

/// Whether \p Call is such a function that isn't recognised and has no body
/// here: its result MAY be the object it is given, or another. This is all it
/// says, and it is only ever ADDED to what else is known of the call: that it
/// can change, keep or use what it is given stays as of any call. Only
/// givesItsArgument says that the result is the argument and that nothing
/// happened to it.
bool mayGiveUnseen(const CallExpr *Call);

/// Whether what \p Call of \p Callee gives may be, or hold, what its parameter
/// \p iParameter is given: by the type of its result, which can refer to
/// something, where no declaration says what it gives (a new object, not that
/// argument, the data of the thread it names, a part). The unsafe default of
/// what is followed TO a report; what certainly gives it back is
/// givesItsArgument.
bool resultMayBeArgument(const CallExpr *Call, const FunctionDecl *Callee,
                         unsigned iParameter, ASTContext &Context);

/// Whether \p Call gives back what it is given, as it is: one of
/// MoveFunctions or ForwardFunctions, also when its body can't be seen, and
/// the builtins of `std::move` and `std::forward`, also an address taken
/// (isAddressOfCall), which gives what its argument designates.
bool givesItsArgument(const CallExpr *Call);

/// Whether \p Call gives what it is given as its first argument, by its
/// declaration: one of the standard library that clang knows, `std::move`,
/// `std::forward`, `std::addressof`, or one of the MoveFunctions and
/// ForwardFunctions options (isRecognisedMoveOrForward); never by a body.
bool givesFirstArgumentProven(const CallExpr *Call);

/// The name of what \p Call calls: a function or a member function, or the
/// class of the object whose operator it calls, like `operator ()` or the
/// `operator %` of a `CTestCategoryScope`, or `TCActor` of an actor call.
StringRef callTargetName(const CallExpr *Call);

/// Whether a callee of the name \p Name, callTargetName's, is judged by its
/// name, hard-coded or listed in \p SafeCallees, before and instead of any
/// DMibKeepsGivenFunction it is declared with: one predicate for the credit
/// side and the verification.
bool judgedByName(StringRef Name, llvm::ArrayRef<StringRef> SafeCallees);

/// Whether a closure given as \p Argument of \p Call, a call of a callee
/// still listed by \p Name, is in the position the credit side credits it in
/// for that name: of a dispatch the function it dispatches, of `f_Bind` the
/// `f_DispatchWithReturn` it binds, of `f_Invoke`, `f_DispatchWithReturn` and
/// `fg_CallSafe` the first argument, of any other any. The one predicate of
/// the credit and of VERIFY-GRAMMAR C1.
bool namedCalleeCredits(const CallExpr *Call, llvm::StringRef Name,
                        const Expr *Argument);

/// The one operand that \p E passes on as it is, its value and what it
/// designates unchanged: of parentheses, full expressions and temporaries,
/// a cast that keeps the object (also a load), the right side of a comma, a
/// braced or parenthesized initialization of one element, a recognised move,
/// forward or address of (givesFirstArgumentProven); null for anything else.
/// Of a conditional, each arm (not here). The one helper of what passes on
/// what a value needs.
const Expr *preservedValue(const Expr *E);

/// What \p Call is declared to give a part of (`DMibReturnsPart`): the
/// object of a member function declared so, and the argument of each
/// parameter declared so; empty when its callee isn't declared so, or a part
/// isn't given. What the call gives has only what all of them have.
llvm::SmallVector<const Expr *, 2> returnedParts(const CallExpr *Call);

/// A part a call is declared to give (returnedPartsOf, round 344): the
/// argument or object it names; whether the result is the VALUE that part
/// holds (returnsLoadedPart), judged as a load of it is, rather than a place
/// judged as the part is; and the slot or object the part is (of a value,
/// the slot whose value it is): the argument, or what a pointer argument
/// `&Slot` points to; null where that can't be told (another pointer, the
/// member form), which proves nothing.
struct CReturnedPart {
  const Expr *Argument = nullptr;
  bool Loaded = false;
  const Expr *Slot = nullptr;
  /// Both readings (EPartResult::Both, round 347): Loaded is set too; every
  /// consumer gives every report of either and credits only when both do.
  bool Both = false;
};

/// returnedParts with the one classification of each (returnsLoadedPart):
/// the form every consumer judges a DMibReturnsPart result by.
/// With \p bCanBe also of one declared DMibReturnsPartOrStatic(), whose result
/// can be such a part, or an object with static storage (not a thread's).
llvm::SmallVector<CReturnedPart, 2> returnedPartsOf(const CallExpr *Call,
                                                    bool bCanBe = false);

/// What the walks of the thread-local checks take of a call declared
/// DMibReturnsPart (round 348, the ONE place this is decided): EITHER the
/// older answer OR the annotation, never a mixture. Within those checks
/// (listedThreadLocalKey, their scope), where the older walk can tell what
/// the call gives, every body that can run visible and no override that
/// can't (CProvenance::bodiesVisible, by the bodies, not their summaries, so
/// a body whose summary is being worked out is visible, round 350), no parts:
/// the call is followed by its bodies alone, as if it weren't annotated. Else,
/// and in every other walk, its parts (returnedPartsOf).
llvm::SmallVector<CReturnedPart, 2> walkParts(const CallExpr *Call,
                                              ASTContext &Context);

/// What an expression designates, of a pointer value what it points to, for
/// `DMibStaticStorage` (staticStorageOf): what can't be told, null, or what
/// has static storage duration. While it is worked out also what isn't told yet
/// (TCCycleMemo).
enum class EStatic { None, Null, Static, Open };

/// What \p E designates, of a pointer value what it points to, proven step
/// by step, every step that isn't one of these ending it: a variable of
/// static storage duration, not of a thread (namespace scope, a static
/// member or local, a specialization of a variable template), a literal, a
/// function, a member held by value or an element of what is static, a
/// pointer stepped in it by a number; what a declaration that is
/// `DMibStaticStorage` points or refers to, also through `*` and `&` again;
/// what a function declared so gives; what a call whose body can be seen
/// gives back, its arguments bound (bindCallArguments); null; both values of
/// a conditional; a cast that keeps designating the object or a base of it.
/// Not a pointer or reference member of what is static that isn't declared
/// so, an owner, a view, a value made of data, a call whose body can't be
/// seen, or a helper by its name alone.
EStatic staticStorageOf(const Expr *E, ASTContext &Context);
/// Whether the reference \p Variable is bound to what is made of itself, `int
/// &Chosen = _bChoose ? Local : Chosen`, which it isn't yet; not where that is
/// only asked for its type, `sizeof(Chosen)`.
bool boundToItself(const VarDecl *Variable, ASTContext &Context);

/// staticStorageOf and staticValueOf as the verification of what flows into a
/// declaration tells them: at a call only its declaration decides, never a
/// body (RULES section 0).
EStatic staticStorageDeclared(const Expr *E, ASTContext &Context);
EStatic staticValueDeclared(const Expr *E, ASTContext &Context);

/// What \p E, given as a pointer, points to (staticStorageOf): also of a
/// temporary that holds it, bound to a reference parameter, or of a pointer a
/// reference parameter is bound to, whose value is what is given.
EStatic staticValueOf(const Expr *E, ASTContext &Context);

/// The member function an actor call of \p Call runs, `Actor(&CApp::f_Run,
/// Args...)`, with \p iFirst the index of the argument of its first
/// parameter; null for any other call.
const FunctionDecl *actorCallTarget(const CallExpr *Call, unsigned &iFirst);

/// \p Given, a pointer to a member function, past what only selects or keeps
/// naming the function: parentheses, implicit conversions, and an explicit
/// cast to the type the function itself has (which an overloaded one needs to
/// be named, `static_cast<R (C::*)(P)>(&C::f)`), its exception specification
/// aside, or to that type as a member of a derived class. A cast to any other
/// type is not looked through.
const Expr *pastOverloadSelection(const Expr *Given);

/// The member function an actor call of \p Call runs (actorCallTarget), and
/// in \p Bound the argument of the call for each of its parameters, or null:
/// the one mapping of the arguments of an actor call to the parameters they
/// are copied into, none for an explicit object parameter, which the call
/// gives the actor. Null, and \p Bound empty, for any other call.
const FunctionDecl *
bindActorCallArguments(const CallExpr *Call,
                       llvm::SmallVectorImpl<const Expr *> &Bound);

/// Whether \p Method, which isn't const, has a twin that is: a member function
/// of the same name, const (also by a const explicit object parameter), that
/// takes the same parameters, which the same call on what is const would call
/// instead, also of a member function template; callable where it is called:
/// not deleted, not less accessible, not constrained where \p Method isn't,
/// and rvalue-qualified only when \p Receiver, the object it is called on, is
/// an rvalue.
const CXXMethodDecl *constTwinOf(const CXXMethodDecl *Method,
                                 const ASTContext &Context,
                                 const Expr *Receiver = nullptr);
bool hasConstTwin(const CXXMethodDecl *Method, const ASTContext &Context,
                  const Expr *Receiver = nullptr);

/// What C++ member lookup of \p Name in \p Record finds, in \p Found, as
/// [class.member.lookup]: the declarations of the class, else of the nearest
/// base that declares it along each path, what a using-declaration brings in
/// as what it names; false, and nothing found, when that is ambiguous:
/// different declarations along two paths, or (\p NonStatic, of a non-static
/// member) one of two subobjects, not a virtual base that the paths share.
bool lookupMember(const CXXRecordDecl *Record, DeclarationName Name,
                  bool NonStatic,
                  llvm::SmallVectorImpl<const NamedDecl *> &Found);

/// The element types of a collection of type \p Collection, each canonical
/// and without qualifiers: of a listed container whose kind the
/// configuration gives, the template argument it names
/// (listedElementArgument); else those it declares as `value_type`, `mapped_type`
/// and `element_type`, else the types its template is given but policies (a
/// comparator, an allocator, a hash, traits), and the keys of one also given
/// values; never its keys (`key_type`).
/// \p pGuessed, when given, tells whether they are a guess: taken from the
/// arguments of a template of several whose parameters don't say which is a
/// key, nor its `key_type`.
/// \p ElementAliases and \p KeyAliases, when given, are the names of the
/// aliases read instead of `value_type`, `mapped_type`, `element_type` and
/// `key_type` (the flow engine's type summary gives the options'
/// ElementTypeAliases and KeyTypeAliases; every other caller the default).
/// What an entry of \p Collection designates (the phase rows' entry step,
/// The one accessor of an entry's type): of elementTypesOf, a
/// class among them first, else the only one; null when none can be told.
QualType entryTypeOf(QualType Collection, const ASTContext &Context);
void elementTypesOf(QualType Collection, const ASTContext &Context,
                    llvm::SmallVectorImpl<QualType> &Elements,
                    bool *pGuessed = nullptr,
                    llvm::ArrayRef<StringRef> ElementAliases = {},
                    llvm::ArrayRef<StringRef> KeyAliases = {});

/// What \p Collection holds: its element types (elementTypesOf) and its
/// keys, `key_type` and the type arguments that aren't policies (round 328).
/// The template type arguments of \p Record, packs expanded, of it and of
/// every class template specialization it is nested in, and of every
/// function template specialization or generic lambda's call operator it is
/// defined in (round 343). \p Told, when given, is cleared where they can't
/// be told: of a class defined inside a lambda's body, at any depth (round
/// 345), and of a template template argument or an expansion of one (round
/// 354), which the type walks refuse.
llvm::SmallVector<QualType, 4>
templateTypeArguments(const CXXRecordDecl *Record, bool *Told = nullptr);

/// The object \p Receiver of a member call is, past parentheses and the
/// implicit conversion to the base class the member function was inherited
/// from: whether it is a declared owner is asked of its own type (round
/// 332).
const Expr *objectBeforeBase(const Expr *Receiver);

/// \p E past parentheses, implicit no-op conversions and clang's bookkeeping
/// (full-expression and cleanup wrappers, constant-expression wrappers,
/// CXXBindTemporaryExpr) only: the one way into a proof, in every list,
/// which never looks through an explicit cast (rounds 331, 334).
const Expr *ignoreParenNoOp(const Expr *E);

/// Whether \p E is null, the lists' one definition (round 338): a null
/// pointer constant, or a pointer value-initialized, `{}`, `P()`, `int *p{}`.
/// Of a braced initializer of one value, `T *p{&x}`, `T &r{x}`, `return
/// {&x};` (of a scalar, or one that only binds a reference), that value;
/// null for anything else. The one definition of every list (round 361).
const Expr *bracedValue(const Expr *E);

bool isNullPointerValue(const Expr *E, ASTContext &Context);

/// Where a finding at \p At is reported (reportLocation): at \p At, or,
/// where it has no source location (the implicit object argument of `p->f()`
/// or of a call on implicit `this`), at the nearest node around it that has
/// one, the call; never dropped for lack of a location (round 340).
SourceLocation findingLocation(const Stmt *At, ASTContext &Context);

/// The one location helper of every verification report (round 342): of a
/// finding at \p Loc (or at \p At, when given), never dropped while the
/// function it is in is in user code: the spelling (rejected in a system
/// header or token-paste scratch space), else the macro's expansion point,
/// else the enclosing nodes', else the function's (\p Function).
SourceLocation findingLocation(SourceLocation Loc, const Stmt *At,
                               const Decl *Function, ASTContext &Context);

/// Whether \p Type is an owner of any kind, which owns its data: of an owner
/// kind of the vocabulary (ownerKindOf) or a node-stable container.
bool isOwnerOfAnyKind(QualType Type, const ASTContext &Context);

/// Whether \p Type is a plain value, a closed list (round 330): arithmetic
/// (bool too), an enumeration, nullptr_t, a vector or complex of those, an
/// array of what is.
bool isPlainValueType(QualType Type, const ASTContext &Context);

/// Whether a value of \p Type can't refer elsewhere, the one walk of F's
/// by-value result, list B's keys and the credit's arguments (round 330):
/// holding, by containment, as a template type argument (of an owner its
/// elements and keys) or a base, no pointer, reference, view or iterator
/// that isn't a member declared DMibStaticStorage, a pointer to a function
/// and a member of a class declared DMibIntrusiveLink aside, and no kind of
/// value off the plain list.
bool cantRefer(QualType Type, const ASTContext &Context);

/// Whether \p Of is plain data (round 342), the key test of the
/// accessors' arguments: arithmetic, an enumeration, bool, `nullptr_t`, an
/// array of plain data, a declared owner of plain data, a class that isn't
/// polymorphic or callable whose parts are all plain data.
bool plainData(QualType Of, const ASTContext &Context);

/// What a collection holds: elementTypesOf and its keys. \p ElementAliases
/// and \p KeyAliases as there.
void heldTypesOf(QualType Collection, const ASTContext &Context,
                 llvm::SmallVectorImpl<QualType> &Held,
                 llvm::ArrayRef<StringRef> ElementAliases = {},
                 llvm::ArrayRef<StringRef> KeyAliases = {});

/// Whether a template parameter named \p Name is a policy of a collection,
/// not what it holds: a comparator, an allocator, a hash, traits.
bool isPolicyParameterName(llvm::StringRef Name);

/// Whether \p Type, without qualifiers, is an element type of a collection
/// of type \p Collection (elementTypesOf).
bool isElementTypeOf(QualType Type, QualType Collection,
                     const ASTContext &Context);

/// Whether \p Call, of a member function or an operator of \p Collection, a
/// collection declared `DMibActorEntriesOf(Member)` with \p Member its
/// member, gives an entry of \p Member: it is declared to give a pointer or
/// a reference to an element type of \p Collection that is, or points to, an
/// element type of \p Member, `CEntry *f_Pop()` of an intrusive list of
/// `CEntry`, and it is given nothing that it could give back instead: no
/// argument by reference, as a pointer, an iterator or a value that refers
/// back, but a reference to const of a value that refers to nothing, a key.
/// The argument of \p Call for each parameter of \p Callee, or null, of a
/// default argument its expression, and in \p Object the object it is called
/// on (receiverOf), none of a static one: the one mapping of arguments to
/// parameters (argumentShift), also of an explicit object parameter, which is
/// given the object, of an operator or a named call, and of a static
/// operator, whose arguments follow the object.
void bindCallArguments(const CallExpr *Call, const FunctionDecl *Callee,
                       const Expr *&Object,
                       llvm::SmallVectorImpl<const Expr *> &Bound);

/// The argument of \p Construct for each parameter of its constructor, or
/// null, of a default argument its expression.
void bindConstructArguments(const CXXConstructExpr *Construct,
                            llvm::SmallVectorImpl<const Expr *> &Bound);

/// The parameter of \p Callee that \p Argument of \p Call is given
/// (bindCallArguments), or null.
const ParmVarDecl *parameterOfArgument(const CallExpr *Call,
                                       const FunctionDecl *Callee,
                                       const Expr *Argument);

/// Whether a parameter of type \p Parameter can give back what it is given
/// as a pointer or a reference to \p Referent: a pointer, an iterator, a
/// view or a handle, a reference to what isn't const, and a reference to
/// const of the same type, a base or a class derived from it.
/// Whether \p Of and \p To, references and qualifiers aside, are the same
/// type or classes related by inheritance in either direction (round 345):
/// what an object of the one type may be of the other. The one test, for
/// the verification of what is given to a collection and the credit's
/// canGiveBack alike.
bool relatedByInheritance(QualType Of, QualType To);

bool canGiveBack(QualType Parameter, QualType Referent,
                 const ASTContext &Context);

/// Whether a pointer to \p Pointee, what a call gives back, may be the
/// integer, boolean, enumeration or number of type \p Object it was given by
/// reference or pointer: it is `void`, a character or byte type, the same
/// integer type up to signedness (an enumeration as its underlying type, an
/// `_Atomic` as its value), a pointer, a class with a virtual function or a
/// virtual base, or a class that can carry such a pointer (a member that is a
/// pointer or reference to one of these, a type-erased callable, a class that
/// can't be told). Any other object type is no view of the integer. Not seen:
/// a carrier one pointer further away, and an integer type that can hold an
/// address (`uintptr_t *`).
bool mayBeOrCarry(QualType Pointee, QualType Object, const ASTContext &Context);

/// Each object \p Argument may be given as (round 355): past parentheses and
/// the conversions that keep its object (no-op, to a base, a load, a
/// temporary, an implicit conversion of a pointer to `void *`, the slicing
/// copy into a by-value parameter of a base), THROUGH the body's locals, a
/// local reference or pointer by what it names (localNamedSource, the
/// verifier's localPath), and each arm of a conditional. At a declaration
/// boundary, a parameter, a member, a global, a call's result, that
/// expression: its DECLARED type is the answer (a stated limit).
void argumentOwnObjects(const Expr *Argument,
                        llvm::SmallVectorImpl<const Expr *> &Own);

/// The ONE source of an argument's own types for every gate judging what an
/// argument can hold or refer to (rounds 354, 355): of each own object
/// (argumentOwnObjects) its type, reference stripped; every gate takes the
/// worst. argumentOwnReferents: of a pointer its pointee (the pointee's own
/// class), else the same.
llvm::SmallVector<QualType, 2> argumentOwnTypes(const Expr *Argument);
llvm::SmallVector<QualType, 2> argumentOwnReferents(const Expr *Argument);

/// The one "can't give anything back" test of a call's argument (round
/// 340), wherever it is asked: \p Argument, given to a parameter of type
/// \p Parameter, can give back what it is given as a pointer or a reference
/// to \p Referent, also to what that points to, by the parameter's type
/// (canGiveBack) or by the argument's own type before a conversion to a
/// base, of a class that isn't plain data (plainData).
bool argumentCanGiveBack(QualType Parameter, const Expr *Argument,
                         QualType Referent, const ASTContext &Context);

/// While it lives, the parents of the nodes as they are, also the implicit
/// ones, whatever the traversal of the check that asks.
struct CAsIsParents {
  explicit CAsIsParents(ASTContext &Context)
      : Parents(Context.getParentMapContext()),
        Kind(Parents.getTraversalKind()) {
    Parents.setTraversalKind(TK_AsIs);
  }
  ~CAsIsParents() { Parents.setTraversalKind(Kind); }
  CAsIsParents(const CAsIsParents &) = delete;
  CAsIsParents &operator=(const CAsIsParents &) = delete;
  ParentMapContext &Parents;
  TraversalKind Kind;
};

/// What a declaration of type \p Declared, declared `DMibActorEntriesOf(Of)`,
/// holds of the entries of \p Of, each of an element type T of it
/// (elementTypesOf): `Points`, a pointer or a reference to T; `Pointers`, a
/// collection whose elements are `T *`; `Intrusive`, one whose elements are T,
/// threaded through them; `Invalid` anything else (S1).
enum class EEntriesOfShape { Invalid, Points, Pointers, Intrusive };
EEntriesOfShape entriesOfShape(QualType Declared, const FieldDecl *Of,
                               const ASTContext &Context);

/// What makes `DMibActorEntriesOf(Member)` on \p Declared (a member, a
/// parameter, or a member function for its result) a misuse, which
/// malterlib-actor-phase reports at the declaration and nothing credits:
/// `Unresolved`, no one non-static data member of the name; `NotOwner`,
/// Member isn't declared `DMibActorEntries`; `NoImplicitObject`, a parameter
/// or a result of what has no implicit object; `ByValue`, a parameter that
/// takes a collection by value; `Invalid`, a type that is none of the shapes
/// (entriesOfShape); `Owns`, a collection threaded through elements that
/// owns them (declared `DMibActorEntries`, of OwnerTypes,
/// NodeStableContainers or FixedArrayTypes). `None` where it is valid, also
/// where there is no annotation.
enum class EEntriesOfMisuse {
  None,
  Unresolved,
  // Member's class isn't a listed container (unlistedCollection).
  Unlisted,
  NotOwner,
  NoImplicitObject,
  ByValue,
  Invalid,
  Owns,
  // The intrusive form of a collection class not declared
  // DMibIntrusiveCollection (round 336).
  NoLink,
  // A collection-shaped function result: collections are annotated as
  // members only (round 335).
  CollectionResult,
  // The pointer form on a collection whose class has a const member
  // function or operator that gives a non-const slot, `T *&` or `T **` of
  // the element type T (round 361): refused, nothing followed.
  ConstSlot,
  // A data member of a pointer form (a pointer or reference, a collection of
  // pointers) of a Member that loses entries in normal operation:
  // its DMibActorEntries names Owner, so the call that added an entry removes
  // it whenever it ends, and a pointer to it dangles (CONTRACTS.md §2.3).
  // The intrusive form, whose links unlink themselves, stays allowed.
  OwnerLoses
};
EEntriesOfMisuse entriesOfMisuse(const Decl *Declared,
                                 const ASTContext &Context);

/// A const member function or operator of \p Class, its bases included, that
/// gives a non-const slot of a pointer to an element of \p Of (`T *&`, `T
/// **`): the pointer form of `DMibActorEntriesOf` on it is a misuse.
const CXXMethodDecl *constSlotMember(const CXXRecordDecl *Class, QualType Of,
                                     const ASTContext &Context);

/// The member that `DMibActorEntriesOf(Member)` on \p Declared names
/// (entriesOf), where the annotation isn't a misuse (entriesOfMisuse): what
/// every credit of it asks. Null otherwise.
const FieldDecl *creditedEntriesOf(const Decl *Declared);

/// What makes `DMibActorEntryCleared(Member)` on \p Declared a misuse, which
/// malterlib-actor-phase reports at the declaration and nothing credits or
/// verifies: `NotMember`, it isn't a data member; `Static`, a static data
/// member; `Mutable`, a `mutable` one (const member functions can re-point it
/// unseen); `NotPointer`, its type isn't a pointer (a reference can't be
/// cleared; a handle isn't built); `Unresolved`, the class has no one
/// non-static data member of the name; `NotCollection`, the type doesn't
/// point to an element of Member (entriesOfShape); `WithEntriesOf`, it is also
/// declared `DMibActorEntriesOf` or `DMibStaticStorage` (one meaning per
/// declaration). `None` where it is valid, also where there is no
/// annotation.
enum class EEntryClearedMisuse {
  None,
  NotMember,
  Static,
  Mutable,
  NotPointer,
  Unresolved,
  // Member is a reference: another object's collection, whose removals no
  // report judges against this pointer.
  Reference,
  // Member's class isn't a listed container (unlistedCollection).
  Unlisted,
  NotCollection,
  WithEntriesOf
};
EEntryClearedMisuse entryClearedMisuse(const Decl *Declared,
                                       const ASTContext &Context);

/// The member that `DMibActorEntryCleared(Member)` on \p Declared names, where
/// it isn't a misuse (entryClearedMisuse). Null otherwise.
const FieldDecl *creditedEntryCleared(const Decl *Declared);

/// The member \p Declared holds entries of for the flow engine's entries rows:
/// creditedEntriesOf, or creditedEntryCleared (a pointer cleared with its
/// entry is verified and credited as a pointer declared
/// `DMibActorEntriesOf(Member)`, without Member's `DMibActorEntries`). Null
/// otherwise.
const FieldDecl *verifiedEntriesOf(const Decl *Declared);

/// The pointer members of \p Member's class declared
/// `DMibActorEntryCleared(Member)` (creditedEntryCleared), in declaration
/// order: what every removal from \p Member must clear.
llvm::ArrayRef<const FieldDecl *> entryClearedPointers(const FieldDecl *Member);

/// Whether \p Call, on \p Collection, which is \p Member or declared
/// `DMibActorEntriesOf(Member)`, gives an entry of \p Member: of \p Member, or
/// of a collection threaded through its entries, a pointer or a reference to
/// one; of a collection of pointers to them, the pointer loaded from the
/// reference to its slot it gives, never the slot; given nothing it could
/// give back instead (canGiveBack).
/// With \p Loaded, the slot it gives is loaded where the caller says, also
/// through a local reference bound to it, `auto &Slot = Index.f_Get(0);
/// CEntry *p = Slot;`.
bool givesEntryOfMember(const CallExpr *Call, const FieldDecl *Collection,
                        const FieldDecl *Member, const ASTContext &Context,
                        bool Loaded = false);

/// Whether \p Type is an ownership transfer, `CCoroutineTransferOwnership`,
/// its awaiter, `CCoroutineTransferOwnershipAwaiter`, which its `operator
/// co_await` gives, or a class derived from either.
bool isTransferOwnership(QualType Type);

/// A pointer parameter that a function sets to another of its parameters,
/// `void fg_Set(int *&o_pValue, int *_pValue) { o_pValue = _pValue; }`, and
/// whether it does on every way through it (setParameters).
struct CSetParameter {
  unsigned Target;
  unsigned Source;
  bool Always;
  /// Whether it is set to the address of what the source refers to, `&_Value`,
  /// rather than to its value.
  bool Addressed = false;
  /// Whether the target is given by its address, `void fg_Set(int **_ppValue,
  /// int *_pValue) { *_ppValue = _pValue; }` of `fg_Set(&pValue, ...)`, rather
  /// than by reference.
  bool TargetByPointer = false;
  /// Of an Addressed one, whether it is set to the address of a part of what
  /// the source refers to, a member or an element of it, `&_Value.m_Value`.
  bool Part = false;
  bool operator==(const CSetParameter &Other) const {
    return Target == Other.Target && Source == Other.Source &&
           Always == Other.Always && Addressed == Other.Addressed &&
           TargetByPointer == Other.TargetByPointer && Part == Other.Part;
  }
};

/// What the argument of \p Call that \p Set targets names, with the arguments
/// of the function's parameters from \p Offset: the pointer it is given by
/// reference, or the one whose address it is given, `&pValue`; null when it
/// isn't the address of one.
const Expr *setTargetArgument(const CallExpr *Call, const CSetParameter &Set,
                              unsigned Offset);

/// The pointers \p Function, whose body can be seen, sets that it is given by
/// a reference or by their address, `int *&o_pValue` or `int **o_ppValue`, to
/// another of its parameters, also into what that points to, `_pBase + 1`,
/// or the address of what a reference parameter refers to or a part of it,
/// `&_Value.m_Value`, as what its flow has at its exit tells (its function
/// summary, summarySetParameters): each value it can set one to, the first on
/// every way when it sets it on every way. Each function once.
llvm::ArrayRef<CSetParameter> setParameters(const FunctionDecl *Function);

/// The sets of setParameters, as the function summary of \p Function tells.
llvm::SmallVector<CSetParameter, 1>
summarySetParameters(const FunctionDecl *Function);

/// The definition of the function \p Call runs whose body tells what it sets
/// of the parameters, setParameters: one it calls directly, `fg_Set(pValue,
/// ...)`, not a member function or an operator, or the call operator of a
/// lambda, `fSet(pValue, ...)`, whose arguments start after the lambda, at
/// \p Offset.
const FunctionDecl *setterCalled(const CallExpr *Call, unsigned &Offset);

/// Whether \p Left and \p Right are the same part of a local, the same
/// member of it, `Result.m_pValue`, or it itself.
bool sameLocalPart(const Expr *Left, const Expr *Right);

/// Whether the RESULT annotation of what \p Call calls (DMibStaticStorage,
/// DMibActorEntriesOf, DMibReturnsPart, DMibReturnsThreadLocal,
/// DMibReturnsGivenThreadLocal) may be read at this call as a proof, a credit
/// or an exemption: the one use-site accessor of a call's result annotation,
/// read by verification and credit alike (round 353). A call made on, or
/// given, an object that is still being initialized (beforeItsValue of its
/// object, also an implicit `this`, and of each argument) proves nothing by
/// its result annotation: it may read what has no value yet (round 344).
bool resultAnnotationHolds(const CallExpr *Call, const ASTContext &Context);
/// The direct callee of \p Call when its result annotation holds at it
/// (resultAnnotationHolds), else null.
const FunctionDecl *resultAnnotatedCallee(const CallExpr *Call,
                                          const ASTContext &Context);

/// The function \p Call calls, to RECOGNISE what it gives (round 353): its
/// direct callee, or the one a local pointer it calls through holds by the
/// shared tracked-local routine (functionDesignatedBy), or where that can't
/// tell, the one an unchanged local is made with (functionInitializedFor),
/// one-sided: never a proof, a credit or an exemption.
const FunctionDecl *functionCalledBy(const CallExpr *Call);

/// The function \p Call calls, as a PROOF, a credit or an exemption (round
/// 353): its direct callee, or what the shared routine says a local pointer
/// holds; none where it can't tell.
const FunctionDecl *functionProvenCalledBy(const CallExpr *Call);

/// For the model of what a call does only (effectsOf), which the flow is
/// built from and which can't ask it, and as the older answer of a
/// recognition: the function an unchanged local pointer is made with, also
/// dereferenced and through unchanged copies (round 352).
const FunctionDecl *functionInitializedFor(const Expr *Callee);
/// The function \p Callee designates by the shared tracked-local routine:
/// a function, its address, or a local every value of which is that one
/// function (round 352); null where the routine can't tell or values differ.
const FunctionDecl *functionDesignatedBy(const Expr *Callee);

/// Whether \p Await awaits an ownership transfer: its operand is one, or the
/// awaiter that the `operator co_await` of its operand gives is,
/// `fg_ContinueRunningOnActor(Actor).operator co_await()` of a wrapper.
bool awaitsTransferOwnership(const CoroutineSuspendExpr *Await);

/// The name of the function \p Call calls, or an empty name.
StringRef calleeName(const CallExpr *Call);

/// In a compile whose traversal takes only some declarations (the plugin's
/// scope) with an AST file (a precompiled header), gives the declarations
/// that carry an annotation of this work, and the const data members, which
/// are facts wherever they are declared: those the precompiled header stores
/// (read as asked), or, of one that stores none (built without the plugin),
/// those of the whole translation unit. Gives nothing otherwise: the
/// traversal of the translation unit meets them all. The const data members
/// only with \p bConstMembers; \p Each returns false to stop.
void eachAnnotatedOutsideScope(const ASTContext &Context, bool bConstMembers,
                               llvm::function_ref<bool(const Decl *)> Each);

/// Tells that the compile of \p Context makes only what isn't from a
/// precompiled header, and, of what one declares, \p Made: the definitions it
/// instantiates or defines itself (the plugin, which knows them); none when
/// the compile is done. \p Checks is what the compile judges with: the names of
/// its checks, their options, and what selects the files whose declarations are
/// judged.
void setMadeHere(const ASTContext &Context,
                 std::optional<llvm::ArrayRef<const Decl *>> Made,
                 StringRef Checks = {});

/// Tells that the checks have judged \p Context with \p Checks (setMadeHere),
/// which a precompiled header stores that is written of it; none when the
/// compile is done.
void setJudged(const ASTContext &Context, std::optional<StringRef> Checks);

/// What the compile of \p Context makes of what its precompiled header
/// declares, when it is to walk only what it makes itself: the header stores
/// the facts the checks ask of it (headerRules, eachHeaderClassGiving,
/// eachHeaderClassDerivedFrom), and its definitions were judged when it was
/// built, with the same checks and options (setJudged). None of any other, like
/// a header built with `-w` or one that the repositories leave out: the whole
/// translation unit is to be walked.
std::optional<llvm::ArrayRef<const Decl *>> madeHere(const ASTContext &Context);

/// The declarations in \p In: all of them with \p bWhole, which loads those of
/// a precompiled header, or those that aren't from one.
llvm::SmallVector<const Decl *, 0> declaredHere(const DeclContext *In,
                                                bool bWhole);

/// The bit of headerRules that a declaration with any annotation of this work
/// sets.
inline constexpr uint64_t HeaderRuleAny = uint64_t(1) << 63;

/// The rules (a bit for each flow::EAnnotation) that something annotated in the
/// precompiled header of \p Context is declared with (flow::declaredWith), with
/// \p bConstMembers also what its const data members are; none when it doesn't
/// tell them (madeHere).
std::optional<uint64_t> headerRules(const ASTContext &Context,
                                    bool bConstMembers);

/// Gives \p Each the classes of the precompiled header of \p Context (madeHere)
/// that give an \p Iterator (eachIteratorGiven).
void eachHeaderClassGiving(
    const ASTContext &Context, const CXXRecordDecl *Iterator,
    llvm::function_ref<void(const CXXRecordDecl *)> Each);

/// Adds to \p Bases the first declaration of each class that \p Class has as a
/// base, at any depth.
void allBasesOf(const CXXRecordDecl *Class,
                llvm::SmallSetVector<const CXXRecordDecl *, 8> &Bases);

/// Gives \p Each the polymorphic classes of the precompiled header of
/// \p Context (madeHere) that are derived from \p Base.
void eachHeaderClassDerivedFrom(
    const ASTContext &Context, const CXXRecordDecl *Base,
    llvm::function_ref<void(const CXXRecordDecl *)> Each);

/// The definitions of classes in the translation unit of \p Context, or, when
/// its precompiled header tells its own (madeHere), those the compile makes
/// (definitionsOf's walk, FlowEntry.cpp).
const llvm::SmallVector<const CXXRecordDecl *, 0> &
classesOf(ASTContext &Context);

/// Says that \p Walk is about to walk the whole translation unit, which loads
/// what a precompiled header declares, of a compile with one that was built with
/// the plugin (MALTERLIB_TIDY_COUNT_HEADER_WALKS).
void noteWholeUnitWalk(const ASTContext &Context, StringRef Walk);

/// Stops the compile at the first fact that the precompiled header of
/// \p Context, with what the compile makes, doesn't tell as a walk of the whole
/// translation unit does (MALTERLIB_TIDY_CHECK_HEADER_FACTS, which the header
/// has to be built with too).
void checkHeaderFacts(ASTContext &Context);

/// Whether what an object of \p Type is or leads to can be awaited (R63,
/// R151 (c), R177, R195): the one answer for every rule that asks whether a
/// call is given another future. Through pointers, references, arrays, what a
/// template is given, bases and members; a kind of type that isn't known here
/// can. What \p Type itself designates and doesn't tell can too: a `void`, a
/// class that is only declared, a polymorphic class that isn't final, by its
/// address. The same of a member of a class that is seen can't (a stated limit:
/// every string and actor has one), nor what a function or a pointer to a
/// member would give. A template that is given by its address is asked as it is
/// written, so that the answer is the same in every unit. Remembered for each
/// type. (Of an argument, ask with the type of its parameter: an expression's
/// doesn't tell that it is given by its address.)
bool leadsToAwaitable(QualType Type, const ASTContext &Context);

} // namespace clang::tidy::malterlib

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_COROUTINEUTILS_H
