//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// The contract table's rows (CONTRACTS.md §2) as data, and the one generic
// evaluation of them on the solver's states: the source rows the solver
// asks at loads and calls (CRowContracts), the sink and leaving rows the
// verification query asks at each instruction (verifyRows), and the credit
// queries of the crediting checks. No code here looks at a statement or an
// expression (no-syntax-lint.sh): what a row needs is in the IR.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWRULES_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWRULES_H

#include "BodyQuestion.h"
#include "FlowContracts.h"
#include "FlowSolver.h"
#include "LocalEntries.h"
#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/SmallSet.h"
#include "llvm/ADT/STLFunctionalExtras.h"
#include <optional>

namespace clang::tidy::malterlib {
struct CKeepsOptions;
} // namespace clang::tidy::malterlib

namespace clang::tidy::malterlib::flow {

struct CBodyQuestions;

/// Whether \p Declared is a local reference that is declared so
/// (DMibCastsAwayConst) and excuses by it: where const is taken away from what it
/// refers to, the site says it itself, that this is meant and that the reason is
/// outside of the body. THE reading of the word on a local reference, the names
/// rule's and malterlib-cast-away-const's. Not one to a pointer, which can point
/// elsewhere, nor, in any body, one whose initializer may name a collection
/// declared DMibActorEntries (localMayNameCollection).
bool localUnconstReference(const Decl *Declared);
/// The local reference declared so that \p E names, by itself or by its
/// address (`&Key`, where a pointer is asked for), null of anything else.
const VarDecl *localDeclaredUnconst(const Expr *E);

/// An annotation the contract table has rows of.
enum class EAnnotation : uint8_t {
  /// `DMibStaticStorage` (CONTRACTS.md §2.5).
  StaticStorage,
  /// `DMibActorEntriesOf(Member)` (CONTRACTS.md §2.3).
  ActorEntriesOf,
  /// `DMibReturnsThreadLocal` (CONTRACTS.md §2.8): data of the calling
  /// thread.
  ReturnsThreadLocal,
  /// `DMibReturnsGivenThreadLocal` (CONTRACTS.md §2.8): data of the thread
  /// the arguments name.
  ReturnsGivenThreadLocal,
  /// `DMibReturnsPart` (CONTRACTS.md §2.9): each return gives null, the root
  /// (a parameter, the object, a member of it) or a part of it by
  /// containment.
  ReturnsPart,
  /// `DMibNotGivenBack` (CONTRACTS.md §2.3, "Usability on real actors"): on a
  /// parameter, each return gives nothing derived from what it is given, and
  /// nothing derived from it is stored where it can be read after the call.
  NotGivenBack,
  /// `DMibKeepsGivenFunction` (CONTRACTS.md §2.6): in the annotated body the
  /// kept parameter's value may only be given on to what vouches for it (C1)
  /// or, in a coroutine holding it by value, called and awaited in one full
  /// expression (C2).
  KeepsGivenFunction,
  /// `DMibRunsGivenFunctionInPlace` (CONTRACTS.md §2.3 "Usability on real
  /// actors", P3): in the annotated body the parameter's value may only be
  /// called, or given to a parameter declared the same.
  RunsGivenFunctionInPlace,
  /// `DMibSetInConstructor` on a member (CONTRACTS.md §2.2, list A): changed
  /// only in a constructor or the destructor of its class, acting on the
  /// object it makes or ends.
  SetInConstructor,
  /// A `const` member (CONTRACTS.md §2.1): changed nowhere, which only a cast
  /// that takes its const away can attempt. One rule with SetInConstructor:
  /// the members that never change.
  ConstMember,
  /// `DMibActorEntryCleared(Member)` on a pointer member (CONTRACTS.md §2.3,
  /// "D: a pointer member cleared with its entry"): every removal from Member
  /// clears it in the same synchronous step. Its stores and loads are the
  /// entries rows' (verifiedEntriesOf: a pointer declared
  /// `DMibActorEntriesOf(Member)`, given only what wasn't looked up before a
  /// suspension); this rule has the removals.
  ActorEntryCleared,
  /// `DMibActorEntries(Phases)` on a member of a listed container: the phase
  /// rows (behind malterlib-actor-phase's debug option
  /// DebugPhaseRows), a removal from it, by the closed list of sinks,
  /// judged by the function's phases on the own object.
  ActorEntries,
  /// The axiom of RULES §0, checked where it can be broken (Assignment 91
  /// item 3, design B): a parameter by reference or pointer to const not
  /// declared `DMibKeepsArgument` keeps nothing of what it is given, in the
  /// callee's own body.
  KeepsArgument,
  /// `DMibActorEntries(Phases)`, the local rule: every name of an annotated
  /// collection followed within one function body, each use judged by what
  /// is done with it; at every boundary the receiving declaration decides
  /// (CVerification::localUses).
  LocalEntries,
  /// `DMibAdvancesWithin` on a parameter that is a reference or a pointer to
  /// a pointer that isn't const: every store into that pointer, in the
  /// annotated body, is a part of the value it held when the function was
  /// called (a step of it, a part of it by a declared call).
  AdvancesWithin,
  /// `DMibFreshStorage` on a function: its result designates nothing of any
  /// argument or of the object; a return that provably is a part of one is
  /// reported.
  FreshStorage,
};

/// Gives \p Each every annotation there is.
void forEachAnnotation(llvm::function_ref<void(EAnnotation)> Each);

/// The cell of the table a row is in (CONTRACTS.md §2).
enum class ECell : uint8_t {
  /// (1) What reading a declaration that carries it gives.
  Source,
  /// (2) Where a flow into it is checked, and what must be proven there.
  Sink,
  /// (3) How a call maps arguments to its result.
  Call,
  /// (4) What counts as leaving, and what is reported then.
  Leaving,
};

/// Where a row applies, by its cell.
enum class ESite : uint8_t {
  // Sources (1).
  /// A load of the declaration after it has its value.
  Load,
  /// A call of a function annotated on its result.
  CallResult,
  /// An await of a call of a coroutine annotated on its result whose result
  /// type is a future.
  AwaitResult,
  /// What a member function of a collection annotated with the same member,
  /// called on it on the path, gives (CONTRACTS.md §2.3 (1) of the forms (a),
  /// (b)): of the pointer form a stored `T *` (by value, or loaded at once
  /// from the reference to its slot it gives), of the intrusive form a
  /// pointer or reference to T; also what its iterator gives so.
  CollectionElement,
  /// The kept parameter of a function declared `DMibKeepsGivenFunction` (its
  /// coroutine's copy in the frame), whose value carries Kept(f) in the
  /// function's own body; of a coroutine, taken by value (CONTRACTS.md §2.6
  /// (1)).
  KeptParameter,
  /// What Member itself gives as one of its elements (list B): an accessor's
  /// pointer or reference to an element, its iterator dereferenced, the loop
  /// variable of a range-for over it bound to an element.
  MemberElement,
  // Sinks (2), CONTRACTS.md §2.0.2.
  /// An initialization or an assignment of the declaration: a variable's
  /// initializer, a member initializer, a default member initializer (in
  /// every constructor that uses it), a field of an aggregate or braced
  /// initialization, an assignment through a structured binding.
  Store,
  /// An argument bound to an annotated parameter at a direct call or a
  /// construction, also a default argument where it is written.
  Argument,
  /// A `return` of a function annotated on its result.
  Return,
  /// A `co_return` of a coroutine annotated on its result, by the promise's
  /// `return_value` parameter.
  Coreturn,
  /// An argument of an actor call the binder models, bound to an annotated
  /// parameter of the member function it runs (§2.0.4): of a temporary bound
  /// call, and of `f_BindByValue`, the value given; of a kept bound call by
  /// reference, only an lvalue naming a declaration annotated alike.
  BoundArgument,
  /// A construction of an annotated collection (a member initializer, a
  /// default member initializer, the implicit construction of a member, an
  /// aggregate's field): made empty, a copy or move of a collection on the
  /// same path annotated alike, or given arguments that are each a proven
  /// entry (CONTRACTS.md §2.3 (2)).
  CollectionConstruct,
  /// A whole copy, move or assignment of an annotated collection: from a
  /// collection on the same path annotated alike, or one made empty.
  CollectionAssign,
  /// A non-const member function called on an annotated collection: an
  /// insert given proven entries, a removal, or an accessor with a const
  /// twin; every argument judged by the one routine; what it gives back
  /// limited (CONTRACTS.md §2.3 (2), (3)); a range-for's `begin` and `end`
  /// only with the loop variable holding the stored `T *` by value.
  CollectionCall,
  /// The reference to a slot of an annotated collection a call of it gives:
  /// loaded at once, or the left side of an assignment of what is proven.
  SlotResult,
  /// A write, in the annotated function's own body, into what the caller
  /// can read after the call: anything but a local or temporary whose
  /// address is never taken (a store, what a call or construction makes
  /// there, what a call can write through a view it is given, a thrown
  /// value, what unknown code is given), of `DMibNotGivenBack`: of nothing in
  /// G(p).
  Kept,
  /// Kept(f) given to a call or a construction whose callee vouches for it
  /// by the vouching resolver (CONTRACTS.md §2.6 C1 (a) to (e), §5.4).
  Vouched,
  /// Kept(f) called, in a coroutine holding it by value, with the call
  /// awaited in the same full expression and what is awaited of one of
  /// FutureTypes (CONTRACTS.md §2.6 C2).
  AwaitedCall,
  /// Kept(f) of a parameter declared `DMibRunsGivenFunctionInPlace` called
  /// (any call: the function returns after it, being no coroutine), or given
  /// to a parameter of a direct call or a construction declared the same.
  InPlaceCall,
  /// A change of a member that never changes, or of a part of it by
  /// containment, on any object (CONTRACTS.md §2.1, §2.2 (2), list A): a store;
  /// a member function called on it that isn't const, without A3's const
  /// twin on a declared owner, or that gives no view; a parameter by
  /// reference or pointer to non-const given it, without A4's twin; a move
  /// out (the xvalue rule); also through a view held in a local the lowering
  /// names (A5, design (b)). Outside a constructor or the destructor of its
  /// class acting on `This`; there, what the change gives is followed on.
  Changed,
  /// A holder operation (a defaulted copy or move assignment, a defaulted move
  /// construction, a swap or an exchange) of an object that holds a member
  /// declared `DMibSetInConstructor` by value, outside the constructors and the
  /// destructor of its class acting on `This` (FixedHolder).
  HolderChanged,
  // Call (3).
  /// A parameter is checked at the call (the Argument sink); a result as a
  /// source; never through `DMibReturnsPart`.
  CallParameter,
  // Leaving (4).
  /// A non-const view of the annotated slot given to a call that may change
  /// what it is given, or keep it, returned, or stored where it isn't
  /// followed: Unfollowed.
  MutableViewEscapes,
  /// A pointer formed to a function with an annotated parameter anywhere but
  /// as the callee of a direct call or the target of an actor call the
  /// binder models, or to an annotated data member (§2.0.3).
  PointerFormation,
  /// A pointer to a function annotated on what it gives (a thread-local
  /// rule's), as a value, leaving the function where it is formed: given to
  /// a call, stored anywhere but a local of the function, returned, captured
  /// by a closure that leaves; the calls through it no longer carry the
  /// annotation (a lost annotation, Assignment 91 item 2). A local is
  /// followed: a call through it is the function's.
  FunctionLeaves,
  /// What a parameter by reference or pointer to const not declared
  /// `DMibKeepsArgument` refers or points to, kept where the caller's object
  /// can be reached after the call: stored anywhere but a local of the
  /// function (a member, a global, a capture of a closure that leaves),
  /// returned by reference or pointer, given to a parameter declared
  /// `DMibKeepsArgument` (KeepsArgument).
  ConstParameterKept,
  /// Any other flow of Kept(f), at the use: stored, returned, captured by a
  /// closure that leaves, given to what doesn't vouch, called and let go,
  /// its address taken, stepped, converted (CONTRACTS.md §2.6 (4)).
  LetGo,
  /// A non-const view of a member that never changes that leaves: stored in
  /// what isn't a local the lowering names (A5), returned, captured by a
  /// closure that leaves, converted to an integer, given to a keeping
  /// parameter or a callee that runs after the call returns; reported in
  /// constructors too (CONTRACTS.md §2.2 (4)).
  FixedViewLeaves,
  /// Of the local rule: each use of a name of an annotated collection
  /// (CVerification::localUses).
  LocalUse,
};

/// What a sink must prove of the value given.
enum class EProof : uint8_t {
  /// None of a value's targets is anything but `static(P)` (§2.0.1) or null.
  /// Its source rows are the solver's too: a load or a call they name gives a
  /// `Synthetic` place of their kind.
  StaticOrNull,
  /// `entryOf(path, Member)` or null (§2.0.1, §2.3): a value form made by a
  /// source row on the object path the sink asks for, judged on the forms
  /// alone; the solver makes nothing of these rows.
  EntryOf,
  /// Thread-local data of the thread the annotation says (§2.0.1 tl, §2.8):
  /// a value form of the closed list, judged on the forms alone; the solver
  /// makes nothing of these rows.
  ThreadLocal,
  /// `partOf` the root of the function's `DMibReturnsPart` (§2.0.1, §2.9
  /// (2)): a value form of the closed list, judged on the forms alone; the
  /// solver makes nothing of these rows.
  Part,
  /// Derived from nothing in G(p) of each parameter declared
  /// `DMibNotGivenBack` (SOLVER.md §9g): a value form of the closed list,
  /// with the root's own objects each proven by all its writes, and each
  /// write into memory judged where it is made; the solver makes nothing of
  /// these rows.
  NotGivenBack,
  /// Of a function declared `DMibFreshStorage`: no return is a part of a
  /// parameter or of the object, by the part rule's own forms (it reports what
  /// provably is); the solver makes nothing of these rows.
  FreshStorage,
  /// Of each parameter declared `DMibAdvancesWithin`: each store into the
  /// pointer it refers to, or points to, is within what that pointer held on
  /// entry, and it is given only to what is declared so; the solver makes
  /// nothing of these rows.
  AdvancesWithin,
  /// Every use of Kept(f) in the annotated body consumed by a vouching callee
  /// or an awaited call (SOLVER.md §9h): its copies, moves and forwards
  /// followed on the IR's def-use alone; the solver makes nothing of these
  /// rows.
  KeepsGivenFunction,
  /// Every use of the parameter's value in the annotated body consumed by a
  /// call of it or a parameter declared the same, followed as
  /// `DMibKeepsGivenFunction`'s; the solver makes nothing of these rows.
  RunsGivenFunctionInPlace,
  /// Every use of the member, or of a view of it, in any root, is one of list
  /// A's allowed uses (SOLVER.md §9j), followed on the IR's def-use alone (and
  /// through the locals the lowering names); the solver makes nothing of
  /// these rows.
  NeverChanges,
  /// Each pointer declared `DMibActorEntryCleared` of the member a removal
  /// removes from, on the same object, is cleared in the removal's
  /// synchronous step by the closed list of CVerification::removalCleared,
  /// on the IR's blocks alone; the solver makes nothing of these rows.
  Cleared,
  /// The phase rule: a removal from the own object's member allowed only
  /// where its root may remove (CCaptureCredits::RemovesFrom), or in a
  /// constructor or destructor on what it holds by value.
  Phases,
};

/// One row of the contract table.
struct CRow {
  EAnnotation Annotation;
  ECell Cell;
  ESite Site;
  /// Of a source: the kind of `Synthetic` it gives.
  ESynthetic Gives = ESynthetic::Static;
  /// Of a sink: what must be proven.
  EProof Proof = EProof::StaticOrNull;
};

/// Whether \p Row is skipped in the body of a function declared
/// `DMibUnverified` (unverifiedFunction): a verification of the body against
/// the function's OWN declarations (its result's annotations at each return,
/// its parameters' DMibNotGivenBack, DMibKeepsGivenFunction and
/// DMibRunsGivenFunctionInPlace in its body). Every other row is kept: what
/// the body does to annotated members, collections and the declarations of
/// what it calls. Of ConstParameterKept (kept) only the findings about its own
/// parameters are dropped (the callee side), not those of its locals.
bool unverifiedSkips(const CRow &Row);

/// The rows of `DMibStaticStorage`, as CONTRACTS.md §2.5 with §2.0 states
/// them.
llvm::ArrayRef<CRow> staticStorageRows();
/// The rows of `DMibActorEntriesOf`, as CONTRACTS.md §2.3 with §2.0 states
/// them.
llvm::ArrayRef<CRow> actorEntriesOfRows();
/// The rows of `DMibReturnsThreadLocal` and `DMibReturnsGivenThreadLocal`, as
/// CONTRACTS.md §2.8 states them (verified by malterlib-thread-local-storage).
llvm::ArrayRef<CRow> threadLocalRows();
/// The rows of `DMibReturnsPart`, as CONTRACTS.md §2.9 states them: the
/// verification of the function's own body (the call side, §2.9 (3), is the
/// consumers').
llvm::ArrayRef<CRow> returnsPartRows();
/// The rows of `DMibNotGivenBack`: the verification of the function's own
/// body at each return and at each write where the caller can read it after
/// the call (its credit is the entries rule's, not built here).
llvm::ArrayRef<CRow> notGivenBackRows();
/// The rows of `DMibAdvancesWithin`: the verification of the function's own
/// body at each write into the pointer a parameter declared so refers to.
llvm::ArrayRef<CRow> advancesWithinRows();
/// The rows of `DMibFreshStorage`: at each return of the function's own body.
llvm::ArrayRef<CRow> freshStorageRows();
/// The rows of `DMibKeepsGivenFunction`, as CONTRACTS.md §2.6 states them:
/// the verification of the function's own body (verified by
/// malterlib-coroutine-lambda-call; the credit side is the crediting checks').
llvm::ArrayRef<CRow> keepsGivenFunctionRows();
/// The rows of `DMibRunsGivenFunctionInPlace`: the verification of the
/// function's own body (malterlib-coroutine-lambda-call); its credit is the
/// entries rule's.
llvm::ArrayRef<CRow> runsInPlaceRows();
/// The rows of the members that never change (`DMibSetInConstructor` and
/// `const` members, CONTRACTS.md §2.1, §2.2): verified by
/// malterlib-actor-phase; the credit ("stable") is
/// malterlib-coroutine-actor-reference's.
llvm::ArrayRef<CRow> fixedMemberRows();
/// The row of the axiom (EAnnotation::KeepsArgument): a parameter by
/// reference or pointer to const not declared `DMibKeepsArgument` kept in
/// its function's body (malterlib-actor-phase).
llvm::ArrayRef<CRow> keptArgumentRows();
/// The rows of the local rule of `DMibActorEntries` and of
/// `DMibActorEntryCleared`'s removals: each use of a name of an annotated
/// collection, judged within one function body (CVerification::localUses).
llvm::ArrayRef<CRow> localEntriesRows();
/// Whether the local rule (CVerification::localUses) judges anything in the
/// root of \p IR: a name of an annotated collection (a member, a parameter,
/// a variable or a function's result declared DMibActorEntries, a member a
/// pointer is declared DMibActorEntryCleared of, a closure's capture of
/// one), a holder or a collection given to a phase function's parameter, an
/// operation written with a holder's type, a cast taking const away from a
/// collection. The rule judges only such roots, and the value rules' pass
/// solves a root for the rule only when this holds (\p Kept: the blocks the
/// lowering keeps, of an IR asked before its last passes).
bool localRootJudged(const CFunctionIR &IR, ASTContext &Context,
                     const llvm::BitVector *Kept);
/// Whether the root of kind \p Kind of \p Owner (of a default, the
/// expression \p Default) is written with anything localRootJudged asks of
/// its IR, read from its code before it is lowered: a name of an annotated
/// collection (or a closure's capture of one), an expression, a variable or
/// a parameter of a holder's type, a call of a phase function given a holder
/// or a collection, a cast of a collection; a constructor, destructor or
/// assignment of a class holding one. The rule's rows are on such a root
/// only (CFlowEngine::rowsOf), and CVerification::localUses asks it first.
bool localRootWritten(ERootKind Kind, const Decl *Owner, const Expr *Default,
                      ASTContext &Context);
/// The question of localRootWritten part by part, for a walk of the root's code
/// that asks other questions too (CQuietRoots).
class CLocalWritten {
public:
  CLocalWritten(ERootKind Kind, const Decl *Owner, const Expr *Default,
                ASTContext &Context)
      : Kind(Kind), Owner(Owner), Default(Default), Context(Context) {}
  /// Whether what the root is of is written so; if not, its code is added to
  /// \p Work.
  bool owner(llvm::SmallVectorImpl<const Stmt *> &Work) const;
  /// Whether \p Each itself is, a statement of that code; if not, what it leads
  /// to beside its children is added to \p Work.
  bool node(const Stmt *Each, llvm::SmallVectorImpl<const Stmt *> &Work) const;

private:
  /// localHolderType, once per type as written.
  bool holder(QualType Type, bool bDerived = false) const;
  ERootKind Kind;
  const Decl *Owner;
  const Expr *Default;
  ASTContext &Context;
};
/// Whether a call of \p Callee gives back, by its declaration, what operand
/// \p iOperand of the call (the object first, of a member function with an
/// implicit object) designates or a part of it: a parameter declared
/// `DMibReturnsPart()` or `DMibForwardsArgument` (resultRefersToParameter),
/// or the one parameter of a move or forward (the
/// standard ones clang knows, MoveFunctions, ForwardFunctions); the object of
/// a member function declared `DMibReturnsPart()` (the object form). Of
/// KeptConstParameters: the call's result designates that argument at the
/// caller. No body is read.
bool givesArgumentBack(const FunctionDecl *Callee, unsigned iOperand);
/// Whether a call of \p Callee gives back nothing of what operand
/// \p iOperand designates, by its declaration (the axiom of RULES §0): a
/// parameter by reference or pointer to const not declared to give it back
/// (givesArgumentBack), or declared `DMibKeepsArgument` (kept, not given
/// back); any argument, the object included, that a callee declaring where
/// its result comes from (the object form, a parameter declared
/// `DMibReturnsPart()` or `DMibForwardsArgument`) doesn't name. Of
/// KeptConstParameters: the call's result doesn't refer to that argument.
bool givesNothingBack(const FunctionDecl *Callee, unsigned iOperand);
/// Whether \p Callee's declarations name where its result comes from: the
/// object form, or a parameter declared `DMibReturnsPart()` or
/// `DMibForwardsArgument`. Its body is verified against them (each return
/// null or a part or view of one of them), so its result is nothing else.
bool declaresResultSources(const FunctionDecl *Callee);
/// Whether the parameter \p iParameter of \p Callee links the entry it is
/// given (unlinking it from whatever list holds it): declared
/// `DMibUnlinksEntry`, or named by the lists' EntryUnlinkingMethods.
bool unlinksEntryParameter(const FunctionDecl *Callee, unsigned iParameter);
/// Whether the parameter \p Parameter, returned by its function \p Function
/// (a reference or pointer to it or to a part of it), is given back as
/// declared: declared `DMibReturnsPart()` or `DMibForwardsArgument`
/// (resultRefersToParameter), or the function is a move or
/// forward (the standard ones clang knows, MoveFunctions, ForwardFunctions).
bool returnedAsDeclared(const FunctionDecl *Function,
                        const ParmVarDecl *Parameter);
/// Whether \p Declared is a variable whose object ends with its scope (an
/// automatic local or a parameter by value, not a reference): of
/// KeptConstParameters, kept beyond the call it is lent to when what a call
/// gives back of it is kept.
bool shortLivedLocal(const Decl *Declared);
/// Whether the data member \p Field ends before a member declared before it
/// (of its class, or of a base) that can hold a view of it and whose end
/// reads what it holds (KeptConstParameters, the order of a class's members).
bool endsBeforeHolder(const FieldDecl *Field);

/// Whether an object of \p Type can hold a view of another somewhere in it, as
/// the rule of the ends takes it (7.5.4a): in a pointer, a reference or bytes,
/// or by a function that is declared to keep what it is given.
bool canHoldView(QualType Type, const ASTContext &Context);
/// Whether \p Callee is a copy or move constructor or assignment the
/// compiler makes (not user-provided): of KeptConstParameters, the object it
/// makes or assigns designates what the object it copies designates.
bool copiesDesignations(const FunctionDecl *Callee);

/// Temporaries, by what makes each and its context.
using CTemporaries = llvm::DenseSet<std::pair<const void *, unsigned>>;
/// The temporaries the function of \p IR forms a view of, or of a part of one:
/// its address is used in anything but a call, or it is given to a parameter
/// (or is the object of a function) that is declared to give it back or to keep
/// it. A call that declares nothing gives no view of a temporary, though the
/// solver counts whatever it is given among what its result can be: what a
/// closure run in place gives is asked by its own returns, and an assignment
/// gives its left side.
CTemporaries viewedTemporaries(const CFunctionIR &IR, ASTContext &Context);
/// Whether \p Field is a reference or a pointer to a listed container itself
/// declared DMibActorEntries: it names its referent (what is done through it
/// is done to the collection; keeping the collection in it is no hand-out
/// where the phases are the same).
bool entriesReferring(const FieldDecl *Field);
/// THE ONE DEFINITION of what holds a phase flag (shared by the
/// phase flags' rule, malterlib-actor-phase's checkFlagHolderAssignment, and
/// the phase rows' holder judgement): the data members declared
/// DMibActorPhaseFlag an object of \p Type holds (or the elements of an array
/// of it): by value at any depth, in its bases, through an owning pointer of
/// OwnerTypes that isn't to an actor; each class once. Into \p Flags, each of
/// them, or with \p bFirst only the first.
void phaseHeldFlags(QualType Type,
                    llvm::SmallVectorImpl<const FieldDecl *> &Flags,
                    bool bFirst = false);
/// Whether an object of \p Type holds a phase flag: phaseHeldFlags gives one
/// (the same closure of members, bases and owned objects), answered once per
/// class of the translation unit and shared by every asker (the matcher of
/// the flag sinks, the phase rows' scoping, the flag rule's assignment).
bool holdsPhaseFlag(QualType Type);
/// Whether \p Declared is a data member declared DMibActorPhaseFlag (what
/// phaseHeldFlags gives).
bool phaseFlagMember(const Decl *Declared);

/// Whether an object of \p Class can hold an object of \p Element by its
/// layout: a data member (of a base, of a member held by value, of an array's
/// element, at any depth) of that type, a pointer or reference to one, or
/// storage that can hold anything (a pointer to `void`, an array of bytes, a
/// class declared only).
bool layoutHolds(const CXXRecordDecl *Class, QualType Element);
/// Which holder of the class \p Of an operand taken as one designates where
/// its value is a place of type \p Place (null: a value that can't be told,
/// a bodiless accessor's result): \p Of's own type when the place is of that
/// class, a class derived from it or a base of it, of a class made with \p Of
/// (a template argument) whose layout can hold one (T8), or can't be told
/// while \p Of holds what \p Holds asks (a phase flag); a null type when it
/// designates none (what the solver joins into the value, not what the
/// instruction acts on).
QualType designatedHolder(QualType Place, const CXXRecordDecl *Of,
                          llvm::function_ref<bool(QualType)> Holds);
/// The text of \p Annotation, as written in the source.
llvm::StringRef annotationName(EAnnotation Annotation);
/// The annotations of the rule \p Annotation is verified by (list D's two
/// are one rule).
llvm::ArrayRef<EAnnotation> ruleAnnotations(EAnnotation Annotation);

/// Whether \p Declared carries \p Annotation as a row applies it: declared
/// so and not a misuse (§4). A coroutine's copy of a parameter is the
/// parameter.
bool carries(const Decl *Declared, EAnnotation Annotation);

/// Whether \p Declared is written with \p Annotation, as the rule's
/// shortcut and its refusals ask: carries it, or, of an annotation whose
/// misuse is decided on each instantiation (`DMibActorEntriesOf`), is declared
/// with it (a template's pattern too).
bool declaredWith(const Decl *Declared, EAnnotation Annotation);

struct CCaptureCredits;

/// The contracts of the default table with the source rows of \p Rows.
/// With \p Captures, a by-copy member of a closure whose call operator is const and
/// that every root that made it gave only what is static is a source of
/// `Synthetic(Static)` too: what the closure's body loads of it is what it
/// was made with (the capture's value where the lambda is made).
class CRowContracts : public CDefaultContracts {
public:
  CRowContracts(llvm::ArrayRef<CRow> Rows, CTypeSummary *Types,
                llvm::ArrayRef<llvm::StringRef> FutureTypes,
                const CCaptureCredits *Captures = nullptr)
      : CDefaultContracts(Types), Rows(Rows), FutureTypes(FutureTypes),
        Captures(Captures) {}
  bool loadSource(const Decl *Declared, ESynthetic &Kind,
                  bool bMember = false) const override;
  bool callSource(const FunctionDecl *Callee, bool bAwaited,
                  ESynthetic &Kind) const override;

private:
  llvm::ArrayRef<CRow> Rows;
  llvm::ArrayRef<llvm::StringRef> FutureTypes;
  const CCaptureCredits *Captures;
};

/// How a view or handle that the phase rows judge as a change where it is
/// made leaves the function (the definition's hand-out list, H1 to H9): what
/// the report's text says happened. None: a removal (R1).
enum class EHandOut : uint8_t {
  None,
  /// H2: stored into a member (the member: HandOutTo).
  KeptInMember,
  /// H2: stored into other memory that outlives the function.
  Kept,
  /// H2: kept by an object constructed from it (the class: HandOutTo).
  KeptByObject,
  /// H3: stored into a local that a closure captures by reference (the
  /// local: HandOutTo).
  PutInCaptured,
  /// H3: captured by a closure (the closure: HandOutClosure).
  Captured,
  /// H1, H8, H9: given to a function by a non-const reference or pointer
  /// (the callee: HandOutTo; none when it can't be named).
  Given,
  /// H4: returned, also by a `co_return` or a `co_yield`.
  Returned,
  /// H5: its address converted (to what: HandOutType).
  Converted,
  /// H2, H8: stored into a
  /// local, or a member of a local, whose address leaves otherwise than by a
  /// closure's capture by reference (the local: HandOutTo; the function its
  /// address is given to: HandOutVia, none when it is kept or converted).
  PutInEscaped,
};

/// What else a change's text
/// says.
enum class EChangeDetail : uint8_t {
  None,
  /// T4: removed by a key the root made fresh for the collection, with which
  /// no entry was added.
  FreshNotAdded,
  /// T5: in a function of the member's phases, on another object than its
  /// own.
  OtherObject,
  /// T6: the holder of the member replaced or ended (the holder: Holder; an
  /// owner of OwnerTypes: bHolderOwner).
  Holder,
};

/// A finding of the verification query.
struct CRowFinding {
  enum class EKind : uint8_t {
    /// What is given to the declaration isn't proven (§2.5's Unproven).
    Unproven,
    /// A non-const view of its slot leaves (§2.5's Unfollowed).
    Unfollowed,
    /// A non-const view of its slot is consumed on the spot (Consumption:
    /// how); listed in the debug mode only, never reported (CONTRACTS.md
    /// §2.5.0, 2026-12-03).
    Consumed,
    /// It is read (handed out, copied with its object) before it has its
    /// value (§2.5's No value, §2.5.0: "has its value").
    NoValue,
    /// A pointer to a function (Declared) with a parameter (Parameter)
    /// annotated so is formed (§2.0.3).
    PointerToFunction,
    /// A pointer to an annotated data member (Declared) is formed.
    PointerToMember,
    /// A capture-less lambda whose call operator has a parameter (Parameter)
    /// annotated so is converted to a function pointer (Declared, the
    /// operator).
    PointerToLambda,
    /// A member that never changes (Declared) is changed, or a non-const
    /// view of it leaves (Fixed; ConstCast of a const member).
    Changed,
    /// What holds a member declared `DMibSetInConstructor` (Declared) is
    /// replaced or moved from by a holder operation (FixedHolder).
    HolderChanged,
    /// An object that holds a data member
    /// declared DMibActorPhaseFlag (Declared, the first phaseHeldFlags gives)
    /// is moved out (bFlagMovedOut), made again where it is (a placement) or
    /// ended by `delete`: the flag, only ever set, is taken or overwritten.
    PhaseFlag,
  };
  EKind Kind = EKind::Unproven;
  /// Of PhaseFlag: moved out (else made again or ended).
  bool bFlagMovedOut = false;
  /// The annotation whose row it is of.
  EAnnotation Annotation = EAnnotation::StaticStorage;
  /// Where it is reported: the expression the IR's operand was lowered
  /// from, never looked into; null when there is none (then Anchor).
  const Stmt *At = nullptr;
  SourceLocation Anchor;
  /// The annotated declaration: a member, a parameter, a variable, or a
  /// function for its result.
  const NamedDecl *Declared = nullptr;
  const NamedDecl *Parameter = nullptr;
  /// Of Consumed: how the view is consumed.
  const char *Consumption = nullptr;
  /// Of Changed and HolderChanged: the function, member or variable it is in
  /// (Where), and whether in a lambda in it (1) or in an initializer (2).
  const NamedDecl *Where = nullptr;
  unsigned WhereKind = 0;
  /// Of the phase rows' Changed finding: how the view leaves (EHandOut), and
  /// what it is kept in, given to or converted to.
  EHandOut HandOut = EHandOut::None;
  const NamedDecl *HandOutTo = nullptr;
  const CXXRecordDecl *HandOutClosure = nullptr;
  /// Of a capture (EHandOut::Captured): by an Objective-C block.
  bool bHandOutBlock = false;
  QualType HandOutType;
  /// Of PutInEscaped: the function the local's address is given to, and
  /// whether its address leaves at all (else: a member of a local).
  const NamedDecl *HandOutVia = nullptr;
  bool bLocalEscapes = false;
  /// Of a change: what else its text says, and of
  /// EChangeDetail::Holder the holder's member. Of KeptConstParameters'
  /// local lifetime (a local of the function, Declared): the local of it
  /// that holds what refers to it and outlives it.
  EChangeDetail Detail = EChangeDetail::None;
  const NamedDecl *Holder = nullptr;
  bool bHolderOwner = false;
  /// Of KeptConstParameters' local lifetime: what is kept refers to the
  /// local (Declared) by a view of it the function forms (its address, a
  /// reference, a closure's capture), not by what a call gives back of it.
  bool bLocalView = false;
  /// Of it too: what ends is a temporary (Declared null: with its full
  /// expression; else with the variable Declared that extends it).
  bool bTemporary = false;
  /// Of KeptConstParameters' local lifetime: the local is the closure's own
  /// copy of Declared, which ends with the closure.
  bool bClosureCopy = false;
  /// Of a local held by one: Holder is declared before Declared in the same
  /// scope, and its end, after Declared's, reads what it holds (7.5.4a).
  bool bEndReads = false;
  /// Of a returned value that isn't proven a part: the function it is the result
  /// of, where that is declared DMibReplacesHeldValue, which says nothing of its
  /// result (R48). For a note; it decides nothing.
  const FunctionDecl *Replacing = nullptr;
  /// Of what leaves a body that is asked (CBodyQuestion): how.
  std::optional<CLeaving> Leaves;
  /// What the root is of.
  const Decl *Root = nullptr;
  /// The call of a closure lowered where it runs in whose run it was found.
  const Expr *Run = nullptr;
  /// One defect, one report (the ninth review's message 7): of a removal,
  /// the local the removed object is reached through (its pointer loaded),
  /// and the expression giving the removed operand; of a hand-out, the local
  /// it is put in (PutInCaptured) and the expression its conversion makes
  /// (Converted). A hand-out a removal of the same member is reached through
  /// becomes a note of the removal's report (ActorPhaseCheck).
  const VarDecl *ThroughLocal = nullptr;
  const Stmt *ThroughValue = nullptr;
  /// Of the phase rows' finding at a conversion (EOp::Pointer) placed at its
  /// expression: placed at what a cast converts, as written (the ninth
  /// review's message 10), and the type it converts to (FlowEntry).
  bool bConversion = false;
  /// Of the local rule's finding: its text, complete.
  std::string Text;
};

/// Whether \p Type is written with a template's parameter: a type that a
/// template's instantiation substituted, at any depth of pointers,
/// references, arrays and template arguments (`T *`, `TCVector<T> &`).
bool writtenWithTemplateParameter(QualType Type);

/// Whether \p Type, past every reference and pointer, is a listed container
/// or a class related to one (relatedContainerKnown): given to a listed
/// container's function, the lists decide what that does to it at the
/// user's call.
bool listedArgumentType(QualType Type, const ASTContext &Context);

/// The credit query of coroutine-reference-capture (CONTRACTS.md §2.11):
/// of each member of a closure, whether every value stored into it (a
/// by-copy capture's value, a by-reference capture's address) is static or
/// null on the solver's states; a captured annotated pointer is static.
struct CCaptureCredits {
  /// By the captured member's declaration: a lambda's FieldDecl, or the
  /// variable a block's by-copy capture is named by.
  llvm::DenseMap<const Decl *, bool> Static;
  /// By the captured member's declaration: whether every value a by-copy
  /// capture was made with, in the roots solved so far, is proven by the
  /// rule's proof (the closed list on value forms).
  llvm::DenseMap<const Decl *, bool> Proven;
  /// By a closure class called in place and what a by-reference capture of it
  /// refers to (the variable, or an enclosing closure's copy of it): whether
  /// every making of it, in the roots solved so far, proved that by the rule's
  /// proof (all its stores; the closure only reads it).
  llvm::DenseMap<std::pair<const Decl *, const Decl *>, bool> ReferentProven;
  /// Of the entries rows: by the captured member's declaration, the entry
  /// every value a by-copy capture was made with is proven to be, in the
  /// roots solved so far (the member Of, and the steps of its path from the
  /// object the closure's `this` capture is); Of null where they disagree or
  /// one isn't proven.
  struct CEntryCapture {
    const FieldDecl *Of = nullptr;
    llvm::SmallVector<std::pair<int, const Decl *>, 2> Steps;
    /// Every value is null, which is an entry of any member.
    bool bNull = false;
    bool operator==(const CEntryCapture &Other) const {
      return Of == Other.Of && Steps == Other.Steps && bNull == Other.bNull;
    }
  };
  llvm::DenseMap<const Decl *, CEntryCapture> EntryOf;
  /// Of each outermost definition an entry credit is asked in, the views it
  /// gives to foreign code (foreignViews; a memo: the same for every root of
  /// it).
  std::map<const Decl *, std::vector<CForeignView>> ForeignViews;
  /// Of a call operator and a variable it captures (by reference: the
  /// in-place credit; by copy into a member of a `mutable` closure: the
  /// static credit): whether another specialization of the operator changes
  /// it (changedByOtherSpecialization; a memo).
  std::map<std::pair<const Decl *, const Decl *>, bool> ChangedElsewhere;
  /// Of the entries rows, the credit of `DMibRunsGivenFunctionInPlace`
  /// (CONTRACTS.md §2.3 "Usability on real actors", P3): by the closure class
  /// and the local a by-reference capture of it refers to, the entries that
  /// local is proven to be by ALL its stores in the root that made the
  /// closure (each entry the root's value forms name, tried; every store
  /// null: any), where the closure is written at an argument bound to a
  /// parameter declared so (and named nowhere else) and that capture is the
  /// only thing that takes the local's address; at every making (none where
  /// one isn't so). The closure's own root adds its stores into the local
  /// (CVerification::inPlaceCaptured).
  struct CInPlaceCapture {
    bool bAny = false;
    llvm::SmallVector<CEntryCapture, 1> Entries;
  };
  llvm::DenseMap<std::pair<const Decl *, const Decl *>, CInPlaceCapture>
      InPlaceEntryOf;
  /// Of `DMibRunsGivenFunctionInPlace` (SOLVER.md §9i, continued): by the
  /// member of a by-reference capture of a closure written at an argument
  /// bound to a parameter declared so, the parameters whose callable a making
  /// gave that capture (whatever variable it captures: the parameter, a
  /// parameter of a lambda called in place bound to it, a copy of it), each
  /// consumed there; the closure's root follows the capture as each of them.
  llvm::DenseMap<const Decl *, llvm::SmallVector<const Decl *, 1>>
      InPlaceCallableOf;
  /// Whether the body of the closure of the lambda class \p Closure hands nothing
  /// on that can refer to anything, and gives no capture that can refer another
  /// value (capturesQuestion, asked of its own body once); unset: not told.
  std::function<bool(const CXXRecordDecl *Closure)> CapturesStay;
  /// The same of a capture BY COPY (an init capture too) of a closure kept in
  /// a local that is only called (or given to a parameter that runs it): the
  /// copy of the callable lives in the closure, and the closure's root judges
  /// every use of it as the same use written in the maker's body.
  llvm::DenseMap<const Decl *, llvm::SmallVector<const Decl *, 1>>
      InPlaceCopyOf;
  /// The closure classes whose root has followed its captures for
  /// `DMibRunsGivenFunctionInPlace`: a making after that records nothing and
  /// lets the capture go.
  llvm::DenseSet<const Decl *> InPlaceClosuresFollowed;
  /// Set where a closure's root is verified for its record of "has its
  /// value" questions (RootAsks): every such capture counts as recorded, so
  /// that the record holds what the credited run may ask whatever the maker
  /// records.
  bool bInPlaceAssumed = false;
  /// The one cross-root question of the hand-out rule (CONTRACTS.md §2.5.0,
  /// after the seventh audit): the record of the "has its value" questions
  /// the roots of the lambda class \p Closure, and of every closure made in
  /// them, ask (CVerification::asked).
  std::function<const llvm::DenseSet<const Decl *> *(const Decl *Closure)>
      RootAsks;
  /// While a root is verified for its record: where its questions go.
  llvm::DenseSet<const Decl *> *Asked = nullptr;
  /// Whether the views consumed on the spot are listed (CRowFinding::Consumed,
  /// the debug mode).
  bool bListViews = false;
  /// Gives its argument every declaration of the translation unit carrying
  /// one of this work's annotations (the root finder's); unset where findings
  /// are dropped.
  std::function<void(llvm::function_ref<void(const Decl *)>)> EachAnnotated;
  /// The phase rule's own test (ActorPhaseCheck): whether the root of
  /// \p Owner may remove from \p Member on the actor's own object (a
  /// function of Member's removal phases, its class's constructor or
  /// destructor). There the entries rule's refinements credit nothing
  /// (CONTRACTS.md §2.3, after the re-audit of the refinements); unset: never.
  std::function<bool(const Decl *Owner, const FieldDecl *Member)> RemovesFrom;
  /// The lists the verification of `DMibKeepsGivenFunction` reads (the
  /// SafeCallees names that vouch, FutureTypes, the shared SafeCallees),
  /// set by malterlib-coroutine-lambda-call; unset: nothing vouches by name
  /// and no await waits for a future.
  const CKeepsOptions *Keeps = nullptr;
  /// Whether malterlib-cast-away-const runs too (its option Enabled, a fact
  /// of the run): it then reports at the site a cast that takes const away
  /// from what its peeling traces to no declaration, and the rules don't
  /// (CONTRACTS.md §2.12 phase 2).
  bool bConstCheckEnabled = false;
  /// By rule and canonical type, once asked: the first declaration of the
  /// translation unit carrying the rule's annotation that is a slot or a
  /// collection of that type, or one of whose slots is (CONTRACTS.md §2.5.0,
  /// "A cast that removes const forms a view").
  std::optional<llvm::DenseMap<std::pair<unsigned, const Type *>,
                               const NamedDecl *>>
      Slots;
  /// The rules Slots holds.
  llvm::SmallSet<unsigned, 4> SlotsOf;
};

/// Sets on \p Solver, before it solves, the verification query of the sink
/// and leaving rows of \p Rows (CONTRACTS.md §2.5 cell (2), (4)): at each
/// sink instruction the value given is proven, on the solver's state, to
/// be what the row says (EXACT cells and values: an OPEN cell's contents and
/// `unknown` prove nothing); each failure is given to \p Report, once per
/// instruction and declaration.
/// With \p Credits, also the credit query of the captures into it.
/// With \p Defaults, the solved roots of the defaults the root applies (what
/// a default member initializer gives an aggregate's member).
/// With \p Asked, the row ConstParameterKept answers these questions instead of
/// that of each parameter to const, into it, and not to \p Report.
/// What it gives is to be called when \p Solver has solved: it reports what
/// waits until every instruction is seen.
[[nodiscard]] std::function<void()>
verifyRows(llvm::ArrayRef<CRow> Rows, CFlowSolver &Solver, ASTContext &Context,
           CTypeSummary *Types, std::function<void(const CRowFinding &)> Report,
           CCaptureCredits *Credits = nullptr,
           CDefaultSolutions *Defaults = nullptr,
           const CLocalEntriesConfig *Local = nullptr,
           CBodyQuestions *Asked = nullptr);

/// Whether \p Place of \p Solver is `static(P)` (CONTRACTS.md §2.0.1): a
/// `Global` (not thread-local), `StaticLiteral` or `Synthetic(Static)` root,
/// or what a reference parameter annotated `DMibStaticStorage` refers to,
/// then containment steps only (a member that isn't a reference, an
/// element, a base, somewhere inside).
bool isStaticPlace(const CFlowSolver &Solver, unsigned Place);

/// Whether every target of \p Value is `static(P)` or null.
bool isStaticOrNull(const CFlowSolver &Solver, const CValue &Value);

} // namespace clang::tidy::malterlib::flow

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWRULES_H
