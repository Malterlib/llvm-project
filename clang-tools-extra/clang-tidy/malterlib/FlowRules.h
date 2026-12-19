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

#include "FlowContracts.h"
#include "FlowSolver.h"
#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/SmallSet.h"
#include "llvm/ADT/STLFunctionalExtras.h"
#include <optional>

namespace clang::tidy::malterlib {
struct CKeepsOptions;
} // namespace clang::tidy::malterlib

namespace clang::tidy::malterlib::flow {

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
};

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
  /// A removal from a member some pointer of its class is declared
  /// `DMibActorEntryCleared` of: what the phase rows find a removal of it
  /// (CVerification::entriesCleared), outside a constructor or the
  /// destructor of the member's class acting on its object.
  Removal,
  /// What a collection declared `DMibActorEntries` loses entries by (the
  /// phase rows' sinks 1 to 3): a call whose list effect on an operand
  /// designating it removes, moves its elements or consumes it
  /// (CInstruction::ListEffects); an operand designating it bound to an
  /// rvalue reference or consumed by the callee's declaration (RvalueBound);
  /// an end of its lifetime or an object made where it is (`endlife`,
  /// `ends`, a construct at a pointer's target).
  EntriesLost,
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
  /// The phase rows' hand-outs: a changeable view of a collection declared
  /// `DMibActorEntries` that leaves what the solver follows (stored into
  /// memory, returned, given to a parameter by a changeable reference or
  /// pointer, converted to an integer or to other bytes, given to what no
  /// list follows, to what the lowering can't tell).
  EntriesHandedOut,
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
  /// (2)): a value form of the closed list as the old engine accepts it,
  /// judged on the forms alone; the solver makes nothing of these rows.
  Part,
  /// Derived from nothing in G(p) of each parameter declared
  /// `DMibNotGivenBack` (SOLVER.md §9g): a value form of the closed list,
  /// with the root's own objects each proven by all its writes, and each
  /// write into memory judged where it is made; the solver makes nothing of
  /// these rows.
  NotGivenBack,
  /// Every use of Kept(f) in the annotated body consumed by a vouching callee
  /// or an awaited call (SOLVER.md §9h): its copies, moves and forwards
  /// followed as the old engine follows them, on the IR's def-use alone; the
  /// solver makes nothing of these rows.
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
/// The rows of `DMibActorEntryCleared`: each removal from the member it names
/// (verified by malterlib-actor-phase; its stores and loads are the entries
/// rows').
llvm::ArrayRef<CRow> entryClearedRows();
/// The row of the axiom (EAnnotation::KeepsArgument): a parameter by
/// reference or pointer to const not declared `DMibKeepsArgument` kept in
/// its function's body (malterlib-actor-phase).
llvm::ArrayRef<CRow> keptArgumentRows();
/// The phase rows of `DMibActorEntries` (run only with
/// malterlib-actor-phase's debug option DebugPhaseRows): each removal from an
/// annotated collection outside the functions its phases allow.
llvm::ArrayRef<CRow> actorEntriesRows();
/// Whether the phase rows follow \p Declared: a member declared
/// DMibActorEntries, or one a pointer declared DMibActorEntryCleared of
/// names (followed for its removals only, the events that pointer is
/// verified against).
bool entriesFollowed(const Decl *Declared);
/// Whether \p Field is a reference or a pointer to a listed container itself
/// declared DMibActorEntries: it names its referent (what is done through it
/// is done to the collection; keeping the collection in it is no hand-out
/// where the phases are the same).
bool entriesReferring(const FieldDecl *Field);
/// The members the phase rows follow (entriesFollowed) an object of \p Type
/// holds, for their holders (sinks 3 to 6): \p Held those it holds as a holder
/// (heldFields: by value at any depth, or owned through an owning pointer of
/// OwnerTypes that isn't to an actor); \p Elements, of a class template's
/// specialization that isn't a weak pointer of OwnerTypes, those its template
/// type arguments hold that way (a container of holders by its elements, an
/// actor among them excluded; of a class no list names, only an argument its
/// layout holds, layoutHolds).
/// \p Empty: as heldFields's (classes known to hold no member they follow).
void phaseHeldEntries(QualType Type,
                      llvm::SmallVectorImpl<const FieldDecl *> &Held,
                      llvm::SmallVectorImpl<const FieldDecl *> &Elements,
                      const ASTContext &Context,
                      llvm::DenseSet<const CXXRecordDecl *> *Empty = nullptr);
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

/// THE SINKS OF A HOLDER OF A PHASE FLAG: the one closed list of what takes
/// or overwrites the flags an object holds wherever the phase rows follow the
/// object to. The scoping of the rows' roots asks it of the code
/// (flagSinkOperands, the check's record CFlagSinkRecord) and the rows judge
/// each kind at the instruction the lowering made of it
/// (CVerification::entriesFlag). What the flag rule judges at the written
/// target instead (checkFlagHolderAssignment) is no kind of it: an
/// assignment, a swap, an exchange, an owner's clearing or reset (`f_Clear`,
/// `= nullptr`), an explicit destructor call.
enum class EFlagSink : uint8_t {
  /// Bound to a reference to non-const rvalue: an argument of a parameter of
  /// that type (a forwarding reference instantiated so too), the object of a
  /// member function qualified `&&` that isn't const, an explicit object
  /// parameter of that type: moved out.
  RvalueBound,
  /// Made again where it is or its bytes written: a `new` with a placement,
  /// a function of placementOfCallee (`memset`, `memcpy`, `fg_MemClear`,
  /// `std::construct_at`, `std::destroy_at`, ...) given the object or a
  /// pointer to it.
  Placement,
  /// Ended by `delete`.
  Delete,
};

/// An operand of a sink of the closed list EFlagSink.
struct CFlagSinkOperand {
  EFlagSink Kind = EFlagSink::RvalueBound;
  /// The operand as written, past parentheses and casts.
  const Expr *Operand = nullptr;
  /// The object the sink acts on by the operand's type: the operand's own,
  /// or what a pointer points to; null when the type tells nothing of it
  /// (bErased).
  QualType Object;
  /// Given as a pointer that can point to any object (`void *`, a pointer to
  /// a character or byte type): its type proves nothing.
  bool bErased = false;
};

/// The operands of \p E that are sinks of a holder of a phase flag, by the
/// closed list EFlagSink (none of an expression of no kind of it).
void flagSinkOperands(const Expr *E,
                      llvm::SmallVectorImpl<CFlagSinkOperand> &Out);

/// What a translation unit has of the sinks of EFlagSink whose operand isn't
/// proven not to be a holder of a phase flag (EGate::FlagsOnlyNoSink's
/// proof): the check records it while it matches, the phase rows' scoping
/// reads it, and their judgement of an end through a virtual destructor reads
/// HolderBases.
/// The unit's own, dropped with it.
struct CFlagSinkRecord {
  /// The sinks whose operand's class holds a phase flag, or is a base of a
  /// class of the unit that does.
  llvm::DenseSet<const Stmt *> Sinks;
  /// The sinks whose operand is type-erased (CFlagSinkOperand::bErased), by
  /// that operand: the scoping proves them by the root's code.
  llvm::DenseMap<const Stmt *, const Expr *> Erased;
  /// The classes that are a base of a class of the unit holding a phase
  /// flag, each with the first flag of the first such class: of the classes
  /// a sink's operand is (the only ones asked).
  llvm::DenseMap<const CXXRecordDecl *, const FieldDecl *> HolderBases;
  bool empty() const { return Sinks.empty() && Erased.empty(); }
  void clear() {
    Sinks.clear();
    Erased.clear();
    HolderBases.clear();
  }
};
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
  /// Of the phase rows' finding at a keeping into a closure's capture that
  /// the closure's body follows (ESilent::FollowedIntoClosure): the closure's
  /// class; the finding is made only when a root of that closure isn't
  /// analysed after the root that made it (CFlowEngine::run).
  const CXXRecordDecl *FollowedInto = nullptr;
  /// Of FollowedInto: only when the closure doesn't leave either (a handle
  /// captured by reference: the maker's object, the coordinator's decision
  /// on captured classes).
  bool bFollowedIfStays = false;
  /// Of FollowedInto: only when no root of the closure is a coroutine (what
  /// a local captured by reference holds, judged at the capture: a
  /// coroutine's `co_return` of a capture isn't judged as a hand-out in its
  /// body; the keeping stays the capture's).
  bool bFollowedNotCoroutine = false;
  /// Of the phase rows' finding at a store of a closure's root into a local
  /// of its maker the closure captures by reference (its out-parameter,
  /// ESilent::ClosureOutParameter): the closure's class and the local; the
  /// finding is made only when the store may not reach the maker's local by
  /// a call the maker's solve sees (CFlowEngine::run, closureOutParameters).
  const CXXRecordDecl *OutParameterOf = nullptr;
  const VarDecl *OutParameter = nullptr;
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
  /// EChangeDetail::Holder the holder's member.
  EChangeDetail Detail = EChangeDetail::None;
  const NamedDecl *Holder = nullptr;
  bool bHolderOwner = false;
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
};

/// Why a judgement of the phase rows ends without a report:
/// the closed list of silent outcomes, each with its PROOF OBLIGATION, what
/// must be true for the silence to be right. Every exit of the rows' judging
/// functions that doesn't report passes one (CVerification::silent; the lint
/// silent-exit-lint.py). SOLVER.md §9l's table says where each obligation is
/// established and pins it on both sides. Everything the rows can't prove
/// silent is reported (the reporting side).
enum class ESilent : uint8_t {
  /// The phase rule isn't verified in this run (its rows aren't among the
  /// run's rules), or its hand-out rows aren't.
  NoPhaseRows,
  /// The solve passed the phase rule's budget (in the fixpoint, the replay
  /// or a rule's verification during it): the root is refused for the phase
  /// rule, reported "not analysed", its findings dropped.
  OverBudget,
  /// A closure made only where code can't run (IR.bNeverMade: CFG
  /// reachability, runsWhereItIs) never runs.
  ClosureNeverMade,
  /// A defaulted or implicit copy or move constructor or assignment has no
  /// body of its own: the operation is judged at its call (the holder rows).
  ImplicitCopyRoot,
  /// The instruction makes a value the solver follows to its uses (a part, a
  /// base, an element, a dereference, an address, a load, a step, a
  /// computation, a move of a register): its uses are judged.
  FollowedValue,
  /// The instruction gives no operand to code: it marks a program point or a
  /// lifetime (a suspension, `coret`, the ramp's return of the promise's
  /// object, a throw after its object is made, an initialization's end, a
  /// declaration, an unwound scope, a parameter, a catch parameter, a
  /// default's use, a test point); a closure's making, whose captures are the
  /// stores and constructions before it.
  NoOperandUse,
  /// A pointer to the member itself formed: the check reports it where it is
  /// formed (a pointer to a collection declared DMibActorEntries taken),
  /// whatever is done through it.
  MemberPointerReported,
  /// The lists say the call doesn't remove from the collection, move its
  /// elements, consume it or give it away (a const object, adds, makes a
  /// value, an iterator or a view, is the collection, element access,
  /// harmless, copies): the lists' trust (actor-phase.rst, Options).
  ListsHarmless,
  /// A list fact of a view or an iterator: judged by the handle's
  /// provenance (entriesHandles).
  HandleFact,
  /// The operand is what the lists decide (a listed container's own
  /// operand), or was judged above as moved from, replaced or written whole.
  JudgedAbove,
  /// The callee gives back what it is given and does nothing else: an entry
  /// of MoveFunctions / ForwardFunctions matched as written (the built-in
  /// entries qualified, the standard's and the framework's real functions),
  /// or a standard function giving its argument back (`std::launder`,
  /// `std::to_address`, `std::assume_aligned`, the library table's); its
  /// result is followed. A listed function with a body here is judged in it.
  GivesBack,
  /// The callee's body converts nothing it is given to an integer or other
  /// bytes (its conversion summary); a callee whose body isn't here judges
  /// what it is given in its own unit (the stated limit of bodiless
  /// functions that aren't generic).
  CalleeConvertsNothing,
  /// The callee is a function of an intrusive collection's own class (or of a
  /// base of it), called on an object of a class declared
  /// DMibIntrusiveCollection: it links the objects it is given and never
  /// copies or owns them (the axiom, trusted), so what its body converts of
  /// them is the computing of their links. Linking a node into an intrusive
  /// collection is an addition to that collection, no change of what owns
  /// the node (the coordinator's decision).
  IntrusiveLinks,
  /// A conversion to a pointer to const, or one that keeps the address as a
  /// pointer the solver follows (EConversion::None): it only reads.
  ConstConversion,
  /// Bytes made a pointer to the class of every object they designate (or a
  /// base or a derived class of it) designate that object again: followed.
  CastBack,
  /// The store is into a place the solver keeps exact (a local variable, an
  /// element of a local array, a closure's capture): followed to its uses.
  StoreFollowed,
  /// A store into a local captured by reference into leaving closures that
  /// no capture reaches yet: judged at each capture it reaches
  /// (entriesCapturedBy).
  BeforeCaptures,
  /// A target that is no place (unknown, null, a function, uninitialized)
  /// designates no member: the contract's `unknown` is never M (SOLVER.md
  /// §9l, "unknown is not M").
  NotAPlace,
  /// The view is const at this level (the solver's Mut cleared by a
  /// conversion to const, or a pointee type that is const): it can't change
  /// what it designates.
  ConstView,
  /// What an rvalue-reference parameter refers to, moved from in the callee:
  /// the caller's binding is judged (RvalueBound).
  MovedFromParameter,
  /// The place names no member the rows follow (entriesPlace: the solver's
  /// places are names, one per place) and is in no object of the class the
  /// instruction takes it as that holds one (entriesInside).
  NotTheCollection,
  /// The object is of no class type: it holds no member.
  NotAClass,
  /// The place has no type the solver knows, isn't in a followed
  /// collection's storage (entriesTypeless judges that as the collection),
  /// and the instruction takes it as no class at that depth (a pointer that
  /// can point to anything; of a class, the place is judged as one, NY19):
  /// what it holds can't be told. OPEN: no proof (no member to name in a
  /// report).
  TypelessPlace,
  /// The place is the member or a part of it: judged by the member's own
  /// rows (entriesFinding) where the instruction judges members, else by the
  /// lists' fact of the call (a listed container's own operation).
  MemberOwnRows,
  /// The object's class holds no member the rows follow by value, through
  /// an owner, as elements, or (an owner of the `pointer` or weak kind)
  /// through what it refers to (heldFields, phaseHeldEntries).
  HoldsNoFollowed,
  /// The instruction takes the operand as a class (its parameter's or
  /// object's declared class) the object neither is, derives from, is a
  /// base of, holds by value, owns, nor holds as elements: the place is what
  /// the solver joins into the operand's value, not what it acts on.
  NotOfTheClass,
  /// The object moved out, made again or ended holds no data
  /// member declared DMibActorPhaseFlag (phaseHeldFlags, the one definition
  /// the phase flags' rule has): no flag of a phase is taken or overwritten;
  /// ended through a virtual destructor, also no class of the unit derived
  /// from its class holds one (CFlagSinkRecord::HolderBases).
  HoldsNoFlag,
  /// The phase flag this instruction takes or overwrites is
  /// reported once at it (one place among the operand's places, or a second
  /// judgement of the same operand, gives the same report; another holder's
  /// flag of the same instruction is a report of its own).
  FlagReported,
  /// The holder of a phase flag moved out or made again is a
  /// temporary of the root's full expression whose lifetime no reference
  /// extends (`mp_Flags = {}` moves from the temporary `{}`; one bound to a
  /// reference lives as a local and is judged as one): made here with the
  /// flags its initializer gives,
  /// referred to by nothing else, so no function of a phase can rely on a
  /// flag of it (as the phase flags' rule had it: a holder is an object
  /// named, never a temporary).
  FlagOfTemporary,
  /// A holder `co_return`ed or `co_yield`ed into a promise whose value type
  /// (promiseValueType, by the promise's declarations: a non-template
  /// function the call could select for the operand's type) is a reference
  /// or a pointer to const: returned through that type, as by a `return`
  /// from a function of that result type, a read (H4); not judged as given
  /// to the generic `return_value` / `yield_value` (R4). The collection
  /// itself given to it is still judged there.
  ConstPromiseValue,
  /// The place is in the root's own local or temporary by value
  /// (entriesOwnLocal: made and ended in the root; through an owner only
  /// one that owns its own, ownerOwnsOwn, at the use): the copy's own.
  OwnLocalCopy,
  /// The root's own local owner ended or replaced: what it referred to is
  /// what the owner it was copied from refers to, which keeps it; one that
  /// owns its own ends only its own (OPEN: the last reference).
  OwnLocalEnd,
  /// An owner's referent that is an owner being judged higher in this
  /// judgement: judged there.
  HolderJudgedAbove,
  /// Generic code given the object by a parameter generic in a holder class
  /// of it (genericRoot, the one predicate with genericCallee): judged at
  /// the user's call.
  GenericBody,
  /// Generic code given the object is generic in none of its holder classes
  /// (genericCallee): its body judges what it does with it.
  NotGenericCallee,
  /// The member is followed only for the pointers DMibActorEntryCleared
  /// declares of it: its removal is their event (entriesCleared).
  ClearedOnly,
  /// A function of the member's phases (RemovesFrom) on the own object: the
  /// definition allows it.
  InItsPhase,
  /// A static or free function of the member's phases (RemovesFrom) on its
  /// actor parameter, which is the own object by the calls verified to give
  /// it (T9; the own-object predicate's case of such a parameter), or on a
  /// parameter of a static phase function of an actor class that refers or
  /// points to an object of a class that class holds by value, a part of the
  /// own object, which the calls are verified to give: the definition allows
  /// it.
  InItsPhaseOnParameter,
  /// A constructor, destructor or default member initializer of the
  /// member's class on its own object by value: allowed.
  MadeHere,
  /// A removal by the key the root made fresh for that collection of that
  /// object, unchanged since, of a member declared to lose entries by Owner
  /// (entriesFreshKey).
  FreshKeyRemoval,
  /// Kept in a member declared DMibActorEntries with the same phases that
  /// names its referent, both of the own object: its uses are checked as the
  /// collection's (the decision C1).
  KeptIntoOwn,
  /// No class to tell what is inside of (the contract's `{object, unknown}`
  /// of a bodiless accessor): its own return is judged in its unit.
  InsideNoClass,
  /// The view relation's next depth is taken through a type that is neither
  /// a reference nor a pointer: by value, nothing further is viewed.
  ByValueDepth,
  /// What this depth's places hold isn't followed by the solver: it was
  /// stored where it isn't followed and judged where stored
  /// (entriesStoreFollowed).
  NoDeeperView,
  /// A holder reached through a pointer loaded from memory, kept or
  /// returned: its address was judged where it was kept (the store row); one
  /// given to code is judged there.
  LoadedHolder,
  /// An entry of a collection the rows follow is no view of it (the stated
  /// limit: a pointer to an entry is no view of the collection).
  EntryNotView,
  /// An actor is no holder handed out (the stated limit).
  ActorNotHolder,
  /// In a listed collection's or an owner's own code
  /// (CFunctionIR::bListedOwnCode), a place on its own object (rooted at
  /// `this`, or at a closure's `this` capture written in it): what that code
  /// does to its own object the lists and the owner facts decide at the
  /// user's call (the configuration's trust, the definition's section 4).
  ListedOwnObject,
  /// A call on a handle of a function of a class related to the handle's
  /// listed container (relatedContainerOf, the coordinator's D3 decision of
  /// 2026-12-13: nested in it, made by a function the lists say makes an
  /// iterator or a view, the class an entry-giving function gives, or a base
  /// of one in the container's namespace), whose fact as the handle is no
  /// removal and makes no handle: an access gives the container's entry (no
  /// view, no handle), everything else of it reads (the lists' trust).
  RelatedClassReads,
  /// Of a return, the object the function was called on is its caller's.
  ReturnOwnObject,
  /// Of a keeping into a closure's capture (a view captured by a closure is
  /// followed into
  /// the closure's body, never a hand-out by itself): the place kept is what
  /// the closure's root names it by (its `this` capture, or the seed its
  /// maker gives the capture: CVerification::closureFollows), so what the
  /// body does with it is judged there. Obligation: the closure's every root
  /// is analysed, after its maker, with the seed; else the keeping's findings
  /// are made (CRowFinding::FollowedInto, CFlowEngine::run).
  FollowedIntoClosure,
  /// Of a store of a closure's root into a local of its maker that the
  /// closure captures by reference (the eighth review's F1, the coordinator's
  /// decision: a closure's by-reference captured variables are its
  /// out-parameters): what it stores reaches the maker's local by the
  /// closure's store summary at each call of it, where the maker follows the
  /// local, as a callee's stores through a reference parameter do.
  /// Obligation: every object of the closure, and of each closure between it
  /// and the local's function, is made in a root scanned with the phase rows
  /// and used only as the object of a direct call of its call operator (or
  /// captured into a closure that is so used, whose body uses it so), and the
  /// closure's root is analysed; else the store's findings are made
  /// (CRowFinding::OutParameterOf, CFlowEngine::run).
  ClosureOutParameter,
  /// The root makes no handle of a followed collection.
  NoHandles,
  /// The handle local was assigned another object since every making that
  /// made it one (entriesHandleReaches).
  HandleReassigned,
  /// The hidden iterators of a range-based `for`: stepped, compared and
  /// dereferenced by the language only.
  RangeLoop,
  /// The object isn't the handle (neither its class, a base or a derived
  /// class, nor one holding it by value): what the solver joins the handle's
  /// place into.
  NotTheHandle,
  /// A member function of the handle's own class given it: its own code.
  HandleOwnCode,
  /// The handle is carried into another object (a copy, a move, an
  /// assignment, a swap, a local object constructed with it, what a standard
  /// function gives back): that object's uses are judged as the handle's
  /// (addHandle).
  HandleCarried,
  /// A standard function that calls nothing it is given (the lowering's
  /// fact) and returns no reference or pointer: nothing kept.
  StandardInert,
  /// A number returned, or a store into an exact local, of a handle: no
  /// handle leaves.
  HandleNotKept,
  /// The removal's pointers declared DMibActorEntryCleared: none, already
  /// verified at this instruction, ended with the object removed, or not a
  /// call or construction.
  ClearedNotARemoval,
  /// Every pointer DMibActorEntryCleared declares of the member is cleared
  /// on every way from the removal before it can be used (removalCleared).
  ClearedAtRemoval,
  /// What is unlinked is moved within the member that receives it (an entry
  /// of no list the solver knows is judged by type, whatever the others are).
  UnlinkedWithin,
  /// Of an entry whose list can't be told given to the receiving list's own
  /// removing function (its fact on the object a removal): a removal from
  /// that list, judged by that fact, not from the other lists of its class
  /// (the coordinator's decision on the second audit's F7).
  RemovedFromReceiver,
  /// A write of a collection's representation from inside its own class (or
  /// a derived one), or of the root's own copy: its own code.
  RepresentationOwnCode,
  /// The place isn't in a collection's representation (no data member of its
  /// class, nor its `Any` 3, after the member).
  NotRepresentation,
};

/// The name of \p Reason (the debug modes' list).
llvm::StringRef silentName(ESilent Reason);

/// Why a gate in front of the phase rows doesn't let them look at something:
/// the closed list of the gates' exits, each with its PROOF OBLIGATION, what
/// must be true for no finding of the collection rule to be lost there. A
/// gate decides, before the rows judge, whether the rule runs in a
/// translation unit, whether a root's code is scoped, and whether an
/// operation is a sink of a phase flag's holder. Every exit of a gate
/// function passes one (the lint silent-exit-lint.py); the debug modes `dump`
/// and `reasons` print each (gateName). SOLVER.md §9l's table says where each
/// obligation is established. The debug mode `ungated` opens every gate (the
/// rule runs wherever one of its annotations is spelled, every root is
/// scoped): its reports must be the default's.
enum class EGate : uint8_t {
  /// The translation unit has an error that stops it from compiling: no
  /// malterlib check analyses it (CONTRACTS.md §5.6).
  UnitNotCompiled,
  /// The translation unit declares no member the collection rule follows
  /// (DMibActorEntries of a listed collection, also a class template's
  /// member of a type that depends on its parameters; a pointer
  /// DMibActorEntryCleared) and has no sink of a phase flag's holder: every
  /// finding of the rule is about such a member or at such a sink.
  RuleNotDeclared,
  /// The rows run only for the sinks of a phase flag's holders (the unit
  /// declares no member the collection rule follows, so no finding of a
  /// collection can be made anywhere in it), and the root isn't code of a
  /// declaration any recorded sink is written in (its parents out through
  /// the declaration contexts; a lambda's call operator, a block), and no
  /// sink is in a default argument or a default member initializer: no sink,
  /// so no flag finding, is in its code.
  FlagsOnlyNoSinkOwner,
  /// The rows run only for the sinks of a phase flag's holders, and the
  /// root's own code, where every flag finding is made, has no sink of the
  /// closed list EFlagSink whose operand isn't proven no holder
  /// (CFlowEngine::CFlagScan over the check's CFlagSinkRecord): each sink's
  /// operand is of a class that holds no flag and no class of the unit
  /// derived from it holds one, or is no class (a scalar, a pointer to one);
  /// a type-erased one (`void *`, a pointer to a character or byte type)
  /// only where the root names no holder of a phase flag (a pointer or
  /// reference to one) and the erased pointer isn't given by a call of a
  /// member function of a class that holds a phase flag (the only calls
  /// whose result the solver summarizes to a place there).
  FlagsOnlyNoSink,
  /// The root is a function of a listed collection's or an owner's own code
  /// given nothing the rows judge: every place it reaches but what enters it
  /// as an argument is its own object (ESilent::ListedOwnObject), and no
  /// parameter can bring anything in: each is of a type that depends on the
  /// template's parameters (generic code, judged at the user's call, T14),
  /// by value of no class, or a reference or pointer to const.
  ListedOwnCodeNoArgument,
  /// The root's code can hold no sink of the rows (rootMayChangeFixed): it
  /// names no member the rows follow, makes no holder operation on a holder
  /// (or a container of holders) of one, casts nothing to a listed container
  /// or holder, calls no function that unlinks an entry by type or whose
  /// summarized result is a view of a holder's object, and has no sink of a
  /// phase flag's holder; and no maker seeded a capture of it with a place or
  /// captured a closure into it. The rows' sinks are at places whose path
  /// names such a member, which only such code forms.
  NoPhaseSink,
  /// A sink of the closed list EFlagSink whose operand, given by value or
  /// reference (a pointer to what is no class, or made from an integer, is
  /// erased: flagSinkOperands), is of no class with a definition (a scalar,
  /// an incomplete class): no flag can be in it.
  FlagSinkNoClass,
  /// A sink of the closed list EFlagSink whose operand's class holds no
  /// phase flag, and no class of the unit derived from it (at any depth)
  /// holds one: no flag can be in what it acts on.
  FlagSinkNoHolder,
};

/// The name of \p Reason (the debug modes' list).
llvm::StringRef gateName(EGate Reason);

/// One exit of a gate: the reason, the root (null for the translation unit or
/// a sink) and where (a root's code, a sink; null for the translation unit).
struct CGateExit {
  EGate Reason = EGate::RuleNotDeclared;
  const Decl *Root = nullptr;
  const Stmt *At = nullptr;
};

/// The phase rows' gates as the check sets them: \p bUngated opens every
/// gate (the debug mode `ungated`); \p Record, when set, is given each exit
/// (the debug modes `dump` and `reasons`).
struct CPhaseGates {
  bool bUngated = false;
  std::function<void(const CGateExit &)> Record;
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

/// One silent outcome: the root, the reason, and the instruction's source
/// and position in its root's IR (the debug modes `dump` and `reasons` of
/// malterlib-actor-phase's DebugPhaseRows).
struct CSilence {
  const Decl *Root = nullptr;
  ESilent Reason = ESilent::NoPhaseRows;
  const Stmt *At = nullptr;
  unsigned Block = 0, Index = 0;
};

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
  /// Of the entries rows: by the captured member's declaration, the entry
  /// every value a by-copy capture was made with is proven to be, in the
  /// roots solved so far (the member Of, and the steps of its path from the
  /// object the closure's `this` capture is); Of null where they disagree or
  /// one isn't proven.
  struct CEntryCapture {
    const FieldDecl *Of = nullptr;
    llvm::SmallVector<std::pair<int, const Decl *>, 2> Steps;
    bool operator==(const CEntryCapture &Other) const {
      return Of == Other.Of && Steps == Other.Steps;
    }
  };
  llvm::DenseMap<const Decl *, CEntryCapture> EntryOf;
  /// Of the phase rows' fresh-key credit (a member declared to lose entries
  /// by the calls that added them, Owner): by the captured member's
  /// declaration, the member of the maker's own object every value a by-copy
  /// capture was made with, in the roots solved so far, is a key made fresh
  /// for (CVerification::freshKeyOrigin); null where one isn't or they
  /// disagree.
  llvm::DenseMap<const Decl *, const FieldDecl *> FreshKeyOf;
  /// Of the phase rows (D1a): by closure class, what its makers' replays gave
  /// its captures, in the closure's root's names (CVerification::captureSeed),
  /// joined over makers and makings; the closure's root, verified as its own
  /// root after its makers (the root finder's pre-order), joins them to its
  /// defaults (CSolverOptions::Seeds).
  llvm::DenseMap<const Decl *, CClosureSeeds> Seeds;
  /// Of the phase rows (the eighth review's F1, a closure's by-reference
  /// captures as its out-parameters): by closure class, how its objects are
  /// used in the roots verified with the phase rows (CVerification::
  /// closureUses): whether a root that made one was scanned (bMade); whether
  /// one is used otherwise than as the object of a direct call of its call
  /// operator, a capture into another closure, or its own lifetime's
  /// instructions (bLeaves); the closures captures of it went into; the
  /// roots of the closure's own body that were scanned.
  struct CClosureUses {
    bool bMade = false;
    bool bLeaves = false;
    llvm::SmallVector<const Decl *, 2> CapturedInto;
    llvm::SmallPtrSet<const Decl *, 2> Scanned;
  };
  llvm::DenseMap<const Decl *, CClosureUses> ClosureUses;
  /// The closures a closure object was captured into (CClosureUses::
  /// CapturedInto, of every closure): their roots are verified with the
  /// phase rows, so that their uses of it are scanned (CFlowEngine::
  /// phaseScoped).
  llvm::SmallPtrSet<const Decl *, 4> HoldClosures;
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
  /// Of the phase rows: each silent outcome of a judgement (CSilence), in
  /// the roots whose findings are reported; unset: none recorded.
  std::function<void(const CSilence &)> Silences;
  /// The lists the verification of `DMibKeepsGivenFunction` reads (the
  /// SafeCallees names that vouch, FutureTypes, the shared SafeCallees),
  /// set by malterlib-coroutine-lambda-call; unset: nothing vouches by name
  /// and no await waits for a future.
  const CKeepsOptions *Keeps = nullptr;
  /// The phase flags' sinks of the translation unit (CFlowEngine::FlagRecord):
  /// the judgement of an end through a virtual destructor asks HolderBases;
  /// unset: no sink.
  const CFlagSinkRecord *FlagRecord = nullptr;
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
void verifyRows(llvm::ArrayRef<CRow> Rows, CFlowSolver &Solver,
                ASTContext &Context, CTypeSummary *Types,
                std::function<void(const CRowFinding &)> Report,
                CCaptureCredits *Credits = nullptr,
                CDefaultSolutions *Defaults = nullptr);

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
