//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWIR_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWIR_H

#include "ListEffectKind.h"
#include "clang/AST/Decl.h"
#include "clang/AST/ExprCXX.h"
#include "clang/AST/Stmt.h"
#include "clang/Basic/SourceLocation.h"
#include "llvm/ADT/APSInt.h"
#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/Support/Allocator.h"
#include "llvm/Support/raw_ostream.h"
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace clang {
class SourceManager;
} // namespace clang

namespace clang::tidy::malterlib::flow {

/// What a place starts at (LOWERING.md §1).
enum class ERoot : uint8_t {
  /// A local variable, a by-value parameter, a holding variable, a catch
  /// parameter: Decl.
  Local,
  /// What a reference parameter refers to at entry: Decl.
  ParamReferent,
  /// The object of a member function; of a lambda that leaves, the closure.
  This,
  /// A variable of static storage duration: Decl.
  Global,
  /// A `thread_local` variable: Decl.
  ThreadLocal,
  /// A string literal, a predefined name, `typeid`'s object: Expr.
  StaticLiteral,
  /// A temporary object: (Context, Expr).
  Temporary,
  /// What a `new` makes: (Context, Expr).
  Heap,
  /// In a lambda that leaves, what a by-reference capture refers to: Decl.
  Captured,
  /// The object a function returning a class by value initializes.
  ReturnSlot,
  /// The exception object a `throw` makes: (Context, Expr).
  Exception,
  /// An annotated source (CONTRACTS.md §1, `Synthetic(k)`), which only the
  /// solver makes, by a source row of the contract table: Decl, the
  /// annotated declaration loaded or the annotated function called; Context,
  /// the kind (ESynthetic).
  Synthetic,
  /// In a closure's root, the object of the function that made it when the
  /// closure doesn't capture `this` (D1a: only the solver makes it, from what
  /// the maker recorded at the captures): Decl, the closure class; Type, the
  /// maker's object type.
  MakerObject,
};

/// The kind of a `Synthetic` root.
enum class ESynthetic : uint8_t {
  /// `Synthetic(Static)`: what a declaration annotated `DMibStaticStorage`
  /// points or refers to, or what a function annotated so on its result
  /// gives (CONTRACTS.md §2.5).
  Static,
};

/// A step of a path from a root.
enum class EStep : uint8_t {
  /// A data member: Decl, a FieldDecl.
  Field,
  /// A base subobject used as a whole: Decl, a CXXRecordDecl.
  Base,
  /// An element of an array: Index, 0 to 7, or -1 of one that can't be told.
  Element,
  /// What the pointer or reference stored at the prefix points to.
  Deref,
  /// Some containment subplace of the prefix: what a path longer than the
  /// solver's limit ends in. The lowering never makes it. Index 0: inside
  /// the prefix; 1: somewhere reached from it through a pointer; 2:
  /// somewhere in or around it, what a pointer into it stepped by a number
  /// designates (as 1 for the solver, which keeps nothing of either); 3:
  /// somewhere in the representation of the listed collection the prefix is,
  /// in it or reached through its own pointers, what a function of it on
  /// neither entry list gives (as 1 for the solver).
  Any,
};

/// The Index of an Element step that is an ENTRY of a listed container: what
/// a list call that gives an element gives (CInstruction::CListFact::
/// bGivesEntry), only the solver makes it, after the collection's place. It
/// stands for every entry (a wildcard), its key or value and anything inside
/// them, never for the collection's own storage (SOLVER.md §9l).
/// declarationNamed reads through it to the collection.
inline constexpr int EntryIndex = -2;

struct CStep {
  EStep Kind = EStep::Field;
  const Decl *Declaration = nullptr;
  int Index = -1;
  bool operator==(const CStep &Other) const {
    return Kind == Other.Kind && Declaration == Other.Declaration &&
           Index == Other.Index;
  }
};

/// Whether a root of the kind \p Root is anchored at a declaration (Local,
/// ParamReferent, Global, ThreadLocal, Captured, Synthetic, MakerObject), at
/// an expression (StaticLiteral, Temporary, Heap, Exception) or at nothing
/// (This, ReturnSlot). A switch over the closed list (the
/// sanitizer lane's use-after-poison reads of an expression's anchor as a
/// declaration).
enum class EAnchorKind : uint8_t { None, Declaration, Expression };
inline EAnchorKind anchorKindOf(ERoot Root) {
  switch (Root) {
  case ERoot::Local:
  case ERoot::ParamReferent:
  case ERoot::Global:
  case ERoot::ThreadLocal:
  case ERoot::Captured:
  case ERoot::Synthetic:
  case ERoot::MakerObject:
    return EAnchorKind::Declaration;
  case ERoot::StaticLiteral:
  case ERoot::Temporary:
  case ERoot::Heap:
  case ERoot::Exception:
    return EAnchorKind::Expression;
  case ERoot::This:
  case ERoot::ReturnSlot:
    return EAnchorKind::None;
  }
  return EAnchorKind::None;
}

/// A place: a root and a path (LOWERING.md §1).
struct CPlace {
  ERoot Root = ERoot::Local;
  /// The declaration the root is anchored at, of a root kind anchored at one
  /// (anchorKindOf); null for every other kind. Never read the anchor as a
  /// declaration otherwise.
  const Decl *anchorDecl() const {
    return anchorKindOf(Root) == EAnchorKind::Declaration
               ? static_cast<const Decl *>(AnchorAt)
               : nullptr;
  }
  /// The expression the root is anchored at, of a root kind anchored at one;
  /// null for every other kind.
  const Stmt *anchorStmt() const {
    return anchorKindOf(Root) == EAnchorKind::Expression
               ? static_cast<const Stmt *>(AnchorAt)
               : nullptr;
  }
  /// The anchor as an identity only (hashing, comparing two places).
  const void *anchorKey() const { return AnchorAt; }
  /// Sets the anchor of the root kind already set (asserted to be anchored
  /// at a declaration, an expression or nothing alike).
  void setAnchor(const Decl *Anchor) {
    assert((!Anchor || anchorKindOf(Root) == EAnchorKind::Declaration) &&
           "a declaration anchor for a root kind not anchored at one");
    AnchorAt = Anchor;
  }
  void setAnchor(const Stmt *Anchor) {
    assert((!Anchor || anchorKindOf(Root) == EAnchorKind::Expression) &&
           "an expression anchor for a root kind not anchored at one");
    AnchorAt = Anchor;
  }
  /// The anchor of another place, copied with its root kind.
  void setAnchorOf(const CPlace &Other) {
    assert(anchorKindOf(Root) == anchorKindOf(Other.Root) &&
           "an anchor copied to a root kind of another anchor");
    AnchorAt = Other.AnchorAt;
  }
  /// Of a Temporary, a Heap or an Exception, the evaluation context.
  unsigned Context = 0;
  llvm::SmallVector<CStep, 2> Path;
  /// Of a root whose anchor is an expression (a Temporary, a Heap, an
  /// Exception, a StaticLiteral), the type of the object, which isn't part
  /// of its identity; the solver takes the type of every other place from
  /// declarations.
  QualType Type;

private:
  /// The declaration or expression the root is of, by ERoot (anchorDecl,
  /// anchorStmt, anchorKey).
  const void *AnchorAt = nullptr;
};

/// A place of the root \p Root alone, anchored at nothing (This, ReturnSlot).
inline CPlace rootOnly(ERoot Root) {
  CPlace Place;
  Place.Root = Root;
  return Place;
}

/// What an operand is (LOWERING.md §2).
enum class EOperand : uint8_t {
  None,
  /// A static place, Id: a glvalue.
  Place,
  /// A register, Id: places of a glvalue, or a value.
  Register,
  /// The address of a static place, Id.
  Address,
  /// A null pointer.
  Null,
  /// A function, Function: its designator or a pointer to it.
  Function,
  /// A number, which points nowhere.
  Number,
  /// A value whose targets can't be told.
  Unknown,
  /// A class or array prvalue: the object it initialized, the static place
  /// Id (one it initialized at a place held in a register is that register).
  Object,
};

struct COperand {
  EOperand Kind = EOperand::None;
  unsigned Id = 0;
  const FunctionDecl *Function = nullptr;
  bool operator==(const COperand &Other) const {
    return Kind == Other.Kind && Id == Other.Id && Function == Other.Function;
  }
  explicit operator bool() const { return Kind != EOperand::None; }
};

/// An instruction's operation (LOWERING.md §3).
enum class EOp : uint8_t {
  Field,
  Base,
  Element,
  Deref,
  Addr,
  Load,
  Store,
  Call,
  Construct,
  Pointer,
  PtrAdd,
  Compute,
  Move,
  MkClosure,
  Suspend,
  Ret,
  Coret,
  RampRet,
  Throw,
  InitDone,
  Decl,
  /// The lifetimes of a set of objects end here (LOWERING.md §5.11): Ends.
  Ends,
  /// On an exception's way, the frame places (Operands) whose scopes it
  /// leaves hold no object any more; no destructor is stated (LOWERING.md
  /// §5.6).
  Unwound,
  EndLife,
  Param,
  CatchParam,
  /// A pointer to a function (Declaration) formed where it isn't the callee
  /// of a direct call, or a pointer to a data member (Declaration, the
  /// field) formed; an event, which changes nothing.
  FormFn,
  /// The use of a default argument or a default member initializer:
  /// Declaration is the parameter or the field, Source the default
  /// expression; the solved result of its root is applied here.
  Default,
  /// A test point of the solver's dump (SOLVER.md §8): Index is its label in
  /// CFunctionIR::PointLabels. It does nothing.
  Point,
  Unknown,
};

/// Of a store.
enum class EStore : uint8_t { Init, Assign, Bind };
/// Of a call.
/// Of a call: whether the callee is the declared one (`direct`), the
/// dynamic type's overrider (`virtual`), a value (`indirect`), or an
/// Objective-C message send (`message`: code that isn't known, T13; no
/// FunctionDecl, Declaration its ObjCMethodDecl if any).
enum class ECall : uint8_t { Direct, Virtual, Indirect, Message };
/// Whether a call of the kind \p Kind names no function it calls: a call
/// through a value, or a message send.
inline bool callNotNamed(ECall Kind) {
  return Kind == ECall::Indirect || Kind == ECall::Message;
}
/// Of a pointer conversion.
/// `dynamic`: a `dynamic_cast` to a pointer, its source's targets or null;
/// `ornull`: what a non-throwing allocation gives, the object or null.
enum class EPointer : uint8_t {
  Base,
  Derived,
  Bits,
  Const,
  Unconst,
  FromInt,
  ToInt,
  Dynamic,
  OrNull
};
/// Of a suspension.
enum class ESuspend : uint8_t { Initial, Await, Yield, Final };
/// Of a construction.
enum class EConstruct : uint8_t { Plain, Delegating, Inherited };

/// With the lists (the phase rows): what a call or construction does to the
/// value of an owner that refers to what another one does (an owner of
/// OwnerTypes of the `shared`, `weak` or `pointer` kind: a copy refers to the
/// same object). None: nothing of that.
/// Copy: a construction of one given another (copy, move or converting): the
/// object made refers to what operand 0 refers to. Assign: an assignment of
/// one given another: operand 0 refers to what operand 1 refers to, too.
/// Share: a const member function of one giving one by value that refers to
/// the same type (a lock of a weak owner, a share as const): the result
/// refers to what its object refers to. Made: a construction of one given
/// anything else (a pointer, or nothing): the object made refers to its own
/// (its place stepped `Deref`: the object it was given, or what it is given
/// later by what the solver doesn't follow), so that an assignment later
/// adds to what it refers to.
enum class EOwnerValue : uint8_t { None, Copy, Assign, Share, Made };
/// Of a computation, what the branch refinement of the solver reads: a
/// comparison of pointers (`==`, `!=`), a negation, a pointer's truth.
enum class ECompute : uint8_t { Other, Equal, NotEqual, Not, Truth };
/// Of a closure, whether it is called where it is made or leaves.
enum class EClosure : uint8_t { InPlace, Leaves };

/// One object an `ends` ends.
struct CEnd {
  /// The object: a static place, or a register holding it (`delete`).
  COperand Object;
  /// Its destructor, of its own class; null when it has none.
  const Decl *Destructor = nullptr;
  /// "If made": not made on every way here.
  bool bMaybe = false;
};

struct CInstruction {
  EOp Op = EOp::Unknown;
  /// EStore, ECall, EPointer, ESuspend, EConstruct, ECompute or EClosure, by
  /// Op.
  uint8_t Kind = 0;
  /// Whether it can throw, which gave its block an exceptional successor.
  bool bThrows = false;
  /// Of a `compute`: an integral conversion between integer types (not to
  /// `bool`), of its one operand.
  bool bIntegerConversion = false;
  /// Of a call: its callee returns twice (`setjmp` and the like, C4).
  bool bReturnsTwice = false;
  /// Of a `ptradd`: the number is a constant zero (`p + 0`, `p -= 0`), no
  /// step.
  bool bZeroStep = false;
  /// Of a `move`: an arm of a GNU `?:` (`a ?: b`), whose register is the
  /// second arm's value only when the first's is null.
  bool bBinaryConditionalArm = false;
  /// Of a call: it has no call expression of its own in the source (an
  /// allocation or deallocation of `new` or `delete`, the destructor `delete`
  /// runs, a cleanup function, `va_arg`). For diagnostics only: no rule
  /// decides on it (LOWERING.md §3).
  bool bImplicit = false;
  /// Of a `ptr unconst`: some way its operand can be made is traced back to
  /// no declaration (Traced), and malterlib-cast-away-const reports the cast
  /// (bUntraced) or justifies it as a place whose declaration can't be told
  /// (bUntracedPlace).
  bool bUntraced = false;
  bool bUntracedPlace = false;
  /// Of a call: the promise call a `co_return` makes (`return_value`,
  /// `return_void`), found from the CoreturnStmt; row 8 (d) of CONTRACTS.md
  /// §1.C.2 decides on the IR whether its argument is exempt.
  bool bCoreturn = false;
  /// Of a call: the promise call a `co_yield` makes (`yield_value`), with the
  /// lists (the phase rows): what it is given is returned (a view kept).
  bool bYield = false;
  /// Of EndLife: the end of what a `delete` expression is given (not a
  /// destructor called explicitly): with the lists (the phase rows), a holder
  /// of a phase flag ended there is reported.
  bool bDeleted = false;
  /// Of a call, with the lists (the phase rows): an owner's access (ListEffects
  /// ownerAccessOf: `operator*`, `operator->` or a function OwnerAccessMethods
  /// names, of an owner of OwnerTypes, const, taking nothing and returning a
  /// reference or pointer to what it owns) whose
  /// body isn't in the unit: what it gives is what its object owns, the
  /// solver's places of its object stepped `Deref` (CFunctionIR::OwnedTypes).
  bool bOwnerAccess = false;
  /// Of a const member function of an owner of OwnerTypes without a body here
  /// that isn't one of its accesses (ownerAccessOf; with the lists): what it gives
  /// doesn't refer to the owner's object, whose places the solver steps
  /// through to what it owns (a
  /// `f_GetFallback()` may give another object).
  bool bOwnerOther = false;
  /// Of a call or construct, with the lists: EOwnerValue.
  EOwnerValue OwnerValue = EOwnerValue::None;
  /// Of EOwnerValue::Made: the owner
  /// is made from a new object, the positive proof that it owns its own: its
  /// construction's first argument is a `new` expression or a call of
  /// ConstructionFunctions, or it is the result of such a call. Any other
  /// owner made refers to what can't be told.
  bool bOwnerNew = false;
  /// The register it defines, 0 of none.
  unsigned Result = 0;
  /// Of each evaluation whose operands the language doesn't sequence that it
  /// is part of (the arguments of a call or a construction in parentheses,
  /// the operands of most binary operators; C++17 rules), the group and the
  /// operand it is in (CONTRACTS.md §2.5.0 after the fifth audit, U1).
  llvm::SmallVector<std::pair<unsigned, unsigned>, 0> Unsequenced;
  /// The place it acts on: what a store, construct, dtor, decl, scope end
  /// writes or ends; the base of a step; a call's result object.
  COperand Target;
  /// Of an indirect call, the value called.
  COperand Callee;
  /// What it reads: a store's value, a call's arguments in parameter order
  /// (the object first), a step's index.
  llvm::SmallVector<COperand, 2> Operands;
  /// A field, base, callee, constructor, destructor, variable, lambda.
  const Decl *Declaration = nullptr;
  /// Of a step, the element index; of a parameter, its index.
  int Index = -1;
  /// What it lowers.
  const Stmt *Source = nullptr;
  /// Of an unknown, the class it is of.
  const char *ClassName = nullptr;
  /// Of a store: the type its destination is written as (an assignment's
  /// left side), which a strong store must be of (CONTRACTS.md §1.C.1); null
  /// of an initialization, whose place is its object's own. Of a `ptr
  /// unconst`: the type the cast's result points or refers to (CONTRACTS.md
  /// §2.5.0, "A cast that removes const forms a view").
  QualType Type;
  /// Where a finding about it is reported (LOWERING.md §3).
  SourceLocation Anchor;
  /// The evaluation context it runs in.
  unsigned Context = 0;
  /// Of a `default`, the identity of the default it applies, which that
  /// default's root has as its Key.
  const Expr *Key = nullptr;
  /// Of a call, a construct, a store and a `ret`: the expression each
  /// operand was lowered from (of a store and a `ret`, the one value), null
  /// where none is written. Where a finding about the operand is reported
  /// (CONTRACTS.md §5.10); no rule looks into it.
  llvm::SmallVector<const Stmt *, 0> OperandSources;
  /// Of a call and a construct: of each operand, the types of the argument as
  /// written, before the implicit conversions that give it to its parameter
  /// (CONTRACTS.md §3.2, "the argument's own type"): past no-op, derived-to-
  /// base and to-`void *` conversions, a temporary, an implicit copy into a
  /// by-value parameter, of a conditional each arm; empty where nothing is
  /// written. The rules judge an argument by them and by its parameter.
  llvm::SmallVector<llvm::SmallVector<QualType, 1>, 0> OperandOwnTypes;
  /// Of the `await_resume` call of a `co_await` or `co_yield`: the function
  /// its operand calls directly (through parentheses, temporaries and
  /// recognised moves), whose result the await is taken to give.
  const FunctionDecl *Awaited = nullptr;
  /// Of a call that a `co_await` awaits directly (the await's operand is the
  /// call, past parentheses, implicit conversions, materializations, bound
  /// temporaries and cleanups): the type of that operand, what the await
  /// waits for (`DMibKeepsGivenFunction` C2, CONTRACTS.md §2.6). Null else.
  QualType AwaitedOperandType;
  /// Of a call: the name the old engine's name rule judges it by
  /// (`callTargetName`: of an operator call the class of its first operand,
  /// of a member call the member function, else the callee's name), and
  /// bit k of NameCredits when that rule credits operand k in the position
  /// it is given (`namedCalleeCredits`): `DMibKeepsGivenFunction` C1 (c), (d).
  llvm::StringRef JudgedName;
  uint32_t NameCredits = 0;
  /// Of a call of a member function, the type of the object it is called on
  /// as written (of `operator()` on an actor handle, the handle, also when
  /// the operator is declared in a base class of it). Of a `ptr unconst`: the
  /// type the cast's operand points or refers to.
  QualType ObjectType;
  /// Of an actor call the binder models (`actorCallTarget`, by the actor
  /// handle the call is made on): the member function it runs, and the
  /// operand its first parameter is given.
  const FunctionDecl *BoundTarget = nullptr;
  unsigned BoundFirst = 0;
  /// Of such a call: bit k (k < 32) when the argument given as operand k is
  /// an xvalue of a type that isn't const (a cast to an rvalue reference, a
  /// member of one, a call that gives one): the binder moves from what it
  /// designates when it keeps the argument (CONTRACTS.md §2.2, Xvalue).
  uint32_t BoundMoved = 0;
  /// Of an `ends`, the objects whose lifetimes end, by place (no order is
  /// meant).
  llvm::SmallVector<CEnd, 0> Ends;
  /// Of a `ptr unconst`: the declarations its operand is traced back to by
  /// malterlib-cast-away-const's peeling (castAwayConstTrace, CONTRACTS.md
  /// §2.12 phase 2): the view the cast forms is of these.
  llvm::SmallVector<const ValueDecl *, 0> Traced;
  /// Of a `ptr unconst`, with the lists (the phase rows): a whole object of a
  /// class that is neither the one the cast gives (Type) nor related to it is
  /// a view somewhere inside it (the solver's `Any`): a getter's result the
  /// solver can't summarize, `{This, unknown}`, made changeable.
  bool bUnconstInside = false;
  /// The views of annotated declarations this instruction forms that are
  /// CONST by the old engine's condition, decided at the expression naming
  /// the declaration (CONTRACTS.md §2.5.0, 2026-12-03; LOWERING.md §15): bit
  /// k of operand k (k < DiscardedResultBit), ConstResultBit of a call's result
  /// when it is a reference to a pointer (the slot a collection's member
  /// function gives, formed where the call is), ConstTargetBit of Target (an
  /// `addr`, a `deref`, a load's or a store's place), ConstSelfBit of the
  /// member a `field` names. Every other view is non-const.
  uint32_t ConstViews = 0;
  /// Of a call and a construct: bit k when operand k is bound to a parameter
  /// declared DMibCastsAwayConst, or is the object of a const member function
  /// declared so (CONTRACTS.md §2.12 phase 2): a view formed in it is a
  /// formation without the const bit, whatever its formation says (the
  /// callee may take the const away). Of a store that gives a local declared
  /// so its value where it is declared, bit 0: the same for the value (the
  /// local is a view through which the const may be taken away).
  uint32_t CastsAwayOperands = 0;
  /// Of a direct call and a construct: bit k (k < DiscardedResultBit) when
  /// operand k is the address of a local variable LENT for the call alone, by
  /// the old engine's condition for a local bound to a parameter
  /// (`keptBeyondCall`; SOLVER.md "Side branch: locals given by reference to
  /// const"): the view of the local the argument forms is const by the
  /// condition of ConstViews, it is bound to a reference parameter of the
  /// callee that isn't declared DMibKeepsArgument nor DMibCastsAwayConst, and
  /// no body of the callee is in the translation unit (the old engine reads a
  /// visible body for what it keeps; the new one reads none, so such a callee
  /// keeps it). The cells pass doesn't count such an operand as taking the
  /// local (CONTRACTS.md §1.C.2, row 8 (f)).
  uint32_t LentOperands = 0;
  /// Of each operand with its bit in CastsAwayOperands, the declarations
  /// malterlib-cast-away-const's peeling traces its expression back to (a
  /// pointer local written only by its initializer, `std::as_const`), as
  /// Traced of a cast: the view given is of these too.
  llvm::SmallVector<std::pair<unsigned, const ValueDecl *>, 0> OperandTraced;
  /// Of a call: bit 0 when the old engine's const twin of list A3 is found for
  /// the member function it calls on its object (CONTRACTS.md §2.2 A3: a
  /// declared, callable const twin, by member lookup); bit k when operand k is
  /// a reference to non-const given to a free function with a declared const
  /// twin for that parameter (A4). Asked of the call as written (the old
  /// engine's `fixedConstTwins`).
  uint32_t ConstTwins = 0;
  /// Of a call or a construct that is a holder operation (CONTRACTS.md §2.2,
  /// FixedHolder; §3.10): a defaulted copy or move assignment, a defaulted
  /// move construction, a swap or an exchange by the recognised helpers. Of
  /// each operand it changes as a whole, the members declared
  /// `DMibSetInConstructor` its memberwise operations change (the old engine's
  /// `holderChangedMembers`).
  llvm::SmallVector<std::pair<unsigned, const FieldDecl *>, 0> HolderChanged;
  /// Of a call and a construct, when the engine runs a rule that reads them
  /// (the phase rows, CLoweringStats::Lists): of each operand that is a
  /// listed container (NodeStableContainers, or a buffer owner of
  /// OwnerTypes), the object a member function is called on or an argument
  /// given one, what the call does to it by the configuration's lists and the
  /// callee's declaration (listEffectOf, ListEffects.h), with the parameter
  /// an UnlinksEntry is given and the key a Removes removes by. Also, of the
  /// object of a member function of a class that may be a view or an
  /// iterator of a listed container (Receiver View: of a class that holds a
  /// changeable reference or pointer to one; Receiver Iterator: of any
  /// class), what the call does to the container if the object is one: the
  /// rule takes the one its provenance says (CVerification::entriesHandleUse).
  struct CListFact {
    unsigned Operand = 0;
    EListEffect Effect = EListEffect::Harmless;
    EListReceiver Receiver = EListReceiver::Collection;
    const ParmVarDecl *Parameter = nullptr;
    const Expr *Key = nullptr;
    /// Of MovesElements on a collection: the function also removes elements
    /// by its name (RemovingMethods), which ends the holders a container of
    /// holders holds (moving elements only relocates them).
    bool bRemovesElements = false;
    /// Of an argument a function of FreshKeyFunctions is given (its list
    /// effect Lookup): the call makes a key fresh in that collection, its
    /// result (the instruction's target); the phase rows credit a removal by
    /// that key, unchanged, from the same collection (per removal).
    bool bFreshKey = false;
    /// Of a Removes fact with its Key: the operand the key is given as (-1:
    /// none).
    int KeyOperand = -1;
    /// Of the collection a call adds an entry to by a key (insertedKeyOf,
    /// ListEffects: EntryAddingMethods): the operand the key is given
    /// as (-1: none), for the fresh-key credit's "and added the entry with".
    int AddsKeyOperand = -1;
    /// Of the object of a member function of a class that isn't listed (a
    /// base of a listed container, written so: `rBase.f_Clear()`): what the
    /// lists say it does to a collection of that class (only Removes,
    /// MovesElements, Consumes), judged only of the followed collections the
    /// object's places are, never of a holder.
    bool bWrittenUnlisted = false;
    /// Of the collection a call is made on (its object): the call's result
    /// refers to an entry of it, not to its own storage (givesEntry,
    /// ListEffects): the solver gives the collection's places stepped to an
    /// entry (EntryIndex) instead of the collection itself.
    bool bGivesEntry = false;
  };
  llvm::SmallVector<CListFact, 0> ListEffects;
  /// Of a call and a construct, with ListEffects: bit k (k < 32) when, by the
  /// callee's declaration, operand k is bound to an rvalue-reference
  /// parameter, or is the object of a member function that consumes its
  /// object (an explicit object parameter of rvalue-reference type, a `&&`
  /// qualifier): what it designates may be moved from or consumed there.
  uint32_t RvalueBound = 0;
  /// Of a call, with ListEffects: bit k (k < 32) when operand k is an object
  /// a swap or an exchange through the recognised helpers replaces whole
  /// (replacedObjects, the holder operations' helpers).
  uint32_t Replaced = 0;
  /// Of a call, with ListEffects: a function of the standard library that
  /// calls nothing it is given (standardCallsNothing, ListEffects: not
  /// `std::invoke` and the like, nor one given a callable).
  bool bStandardInert = false;
  /// Made by the `await_suspend` of a suspension (its call and what its
  /// operands are made of, the coroutine's handle): what runs while the
  /// coroutine is suspended, which the solver can't see.
  bool bSuspending = false;
  /// Of a `ptradd` a subscript of a pointer makes, with ListEffects: its
  /// constant offset (bOffsetKnown), what the solver's place doesn't keep
  /// (an offset other than 0 is `Any`): two forms of one element compare
  /// by it (the phase rows' fresh-key credit).
  int64_t Offset = 0;
  bool bOffsetKnown = false;
  /// Of an instruction a constructor runs for a member's default member
  /// initializer (its expression, or the member's initialization from it):
  /// that member. A finding of the members that never change there is the
  /// initializer's, where it is written (CONTRACTS.md §2.2).
  const FieldDecl *DefaultMember = nullptr;
};
/// The bits of CInstruction::ConstViews that aren't operands'. Of a call
/// whose result is a reference to a pointer, DiscardedResultBit: that view
/// itself is what a cast to `void` discards.
inline constexpr unsigned DiscardedResultBit = 28;
inline constexpr unsigned ConstResultBit = 29;
inline constexpr unsigned ConstTargetBit = 30;
inline constexpr unsigned ConstSelfBit = 31;

/// A non-const view given to a call anywhere in a function's whole
/// definition, every closure written in it included (foreignViews), with
/// what the receiving declaration says (CONTRACTS.md §2.3, the narrow
/// condition of the entry credits, decided by the declaration since
/// Assignment 91): the actor or a holder of a collection member is given
/// with the type that declares the member's annotation, so code the checks
/// verify judges its removals where it is written; a collection member
/// itself, or a part of it, given to a parameter loses the annotation
/// unless that parameter is declared `DMibActorEntries` too.
struct CForeignView {
  /// The data members named from the object the function acts on, outermost
  /// first, `mp_State.mp_List`; none: that object itself, `*this`.
  llvm::SmallVector<const FieldDecl *, 2> Fields;
  SourceLocation Location;
  /// The callee is declared in a system header, code the checks never
  /// verify (the SystemHeaderCode exclusion), or isn't known (a call
  /// through a pointer): nothing given to it keeps an annotation.
  bool bUnverifiedCode = false;
  /// The view is the object of a member function of the class of what it
  /// views: that class's own code (a listed container's functions are
  /// decided by the lists where they are called).
  bool bOwnFunction = false;
  /// The receiving parameter is declared `DMibActorEntries`: the callee's
  /// removals through it are judged in its body.
  bool bAnnotatedParameter = false;
};

/// A view formed outside any instruction: discarded by a cast to `void`
/// (Declared; the rules list it as consumed), or a local reference's folded
/// binding (Value, bound where Source is: a leaving unless const), CONTRACTS.md
/// §2.5.0, 2026-12-03.

struct CDiscard {
  COperand Value;
  const Stmt *Source = nullptr;
  /// The view of a declaration Value names directly is const by the old
  /// engine's condition.
  bool bConst = false;
  /// Of a discard: the declaration whose view is discarded. Of a binding:
  /// the local reference bound.
  const ValueDecl *Declared = nullptr;
};

/// How a block ends.
enum class ETerminator : uint8_t {
  /// To each successor.
  Goto,
  /// On Condition: the first successor when it holds, the second otherwise.
  Branch,
  /// On Condition, to each case.
  Switch,
  /// A static local's initializer: the first successor the first time.
  Once,
  /// A `try`'s handlers, then on to the next target when none catches.
  Dispatch,
  /// The function returns.
  Return,
  /// An exception leaves the function.
  Unwind,
  /// An exception reached a `noexcept` boundary: `std::terminate`, no
  /// successor.
  Terminate,
};

/// What an edge is.
enum class EEdge : uint8_t { Normal, Exception, Destroy };

struct CEdge {
  unsigned Block = 0;
  EEdge Kind = EEdge::Normal;
};

struct CBlock {
  llvm::SmallVector<CInstruction, 0> Instructions;
  ETerminator Terminator = ETerminator::Goto;
  COperand Condition;
  const Stmt *TerminatorStmt = nullptr;
  llvm::SmallVector<CEdge, 2> Successors;
  /// The landing of an exceptional or destroying edge (LOWERING.md §5.6).
  bool bLanding = false;
  // Moved, never copied, when a std::vector of them grows (its members'
  // moves don't say noexcept).
  CBlock() = default;
  CBlock(const CBlock &) = default;
  CBlock(CBlock &&) noexcept = default;
  CBlock &operator=(const CBlock &) = default;
  CBlock &operator=(CBlock &&) noexcept = default;
};

/// What an evaluation context is (LOWERING.md §2).
enum class EContext : uint8_t {
  Root,
  DefaultArgument,
  DefaultInitializer,
  InlinedLambda,
  CoroutinePart,
  StaticInitializer,
  Filler,
  Binding,
  /// An `@finally` block spliced on a way out of its `@try`
  /// (LOWERING.md §5.14): code of its own, an instance of its own.
  Finally,
};

struct CContextInfo {
  EContext Kind = EContext::Root;
  /// The statement it is the evaluation of: the default's use, the call of
  /// an inlined lambda, the part of a coroutine, the declaration.
  const Stmt *Anchor = nullptr;
  unsigned Parent = 0;
  /// Of a default member initializer's use, the member it initializes.
  const Decl *Declaration = nullptr;
  /// Its splice instance, the copy of code it lowers (the lowering's
  /// CContext::Instance; LOWERING.md §5.13).
  unsigned Instance = 0;
};

/// What a root is (LOWERING.md §8).
enum class ERootKind : uint8_t {
  Function,
  Lambda,
  VariableInitializer,
  /// A default argument, lowered once, which each use applies.
  DefaultArgument,
  /// A default member initializer used outside a constructor, lowered once,
  /// whose `This` is the object being initialized.
  DefaultInitializer,
  /// An Objective-C block, a closure that leaves.
  Block,
  /// An Objective-C method definition.
  ObjCMethod,
};

/// The key a place is interned by (CFunctionIR::place, the solver's intern).
using CPlaceKey = llvm::SmallVector<uintptr_t, 12>;

/// The ids of interned places by their keys: looked up by a hash of the key,
/// which is copied only when a place is first met; never listed by key.
class CPlaceIds {
public:
  CPlaceIds() = default;
  CPlaceIds(CPlaceIds &&) = default;
  CPlaceIds &operator=(CPlaceIds &&) = default;
  // The map refers to the keys this object keeps.
  CPlaceIds(const CPlaceIds &) = delete;
  CPlaceIds &operator=(const CPlaceIds &) = delete;

  /// The id of \p Key and false, or, when it has none, \p New (now its id)
  /// and true.
  std::pair<unsigned, bool> intern(llvm::ArrayRef<uintptr_t> Key,
                                   unsigned New) {
    if (const auto It = Ids.find(Key); It != Ids.end())
      return {It->second, false};
    uintptr_t *Kept = Keys.Allocate<uintptr_t>(Key.size());
    std::copy(Key.begin(), Key.end(), Kept);
    Ids.try_emplace(llvm::ArrayRef<uintptr_t>(Kept, Key.size()), New);
    return {New, true};
  }

private:
  llvm::DenseMap<llvm::ArrayRef<uintptr_t>, unsigned> Ids;
  /// The keys' storage, which never moves (the map refers to it).
  llvm::BumpPtrAllocator Keys;
};

/// The IR of one root.
struct CFunctionIR {
  ERootKind Kind = ERootKind::Function;
  const Decl *Owner = nullptr;
  std::vector<CBlock> Blocks;
  unsigned Entry = 0;
  unsigned Exit = 0;
  unsigned UnwindExit = 0;
  /// The block `std::terminate` is called in, 0 when no way reaches one.
  unsigned Terminate = 0;
  std::vector<CPlace> Places;
  std::vector<CContextInfo> Contexts;
  /// Of each register, the expression it is of (null of one the lowering
  /// made), and whether it holds places.
  std::vector<const Stmt *> RegisterSources{nullptr};
  std::vector<bool> RegisterPlaces{false};
  /// The lambdas that leave, made in it, which are roots of their own.
  std::vector<const LambdaExpr *> Leaving;
  /// The places of the closures of resume registrations (CONTRACTS.md
  /// §1.C.5): given to the resume function without being taken.
  std::vector<unsigned> RegistrationClosures;
  /// Of a default argument's or a default member initializer's root, the
  /// identity of the default, which each `default` applying it has.
  const Expr *Key = nullptr;
  /// The labels of the test points (EOp::Point).
  std::vector<std::string> PointLabels;
  /// Of the hidden `__begin` and `__end` variables of each range-based `for`
  /// lowered in the root, its loop variable: what the rules ask of a call of
  /// `begin` or `end` whose result object is one of them.
  llvm::DenseMap<const Decl *, const VarDecl *> RangeLoopVariables;
  /// The views discarded by a cast to `void`.
  std::vector<CDiscard> Discards;
  /// The bindings of local references folded into what they are bound to
  /// (LOWERING.md §1.C.4): the formation of a view where each is written.
  std::vector<CDiscard> Bindings;
  /// The local references with a slot and the pointer locals that
  /// malterlib-cast-away-const's peeling follows to their initializer
  /// (castAwayConstPeelsLocal: a reference bound once, a pointer local never
  /// written after its initializer), by their places: a view of a member
  /// held in one is followed through it (CONTRACTS.md §2.2 A5, design (b);
  /// LOWERING.md §19).
  llvm::DenseSet<unsigned> PeeledLocals;
  /// Of a closure's root, with the lists (CLoweringStats::Lists): its
  /// captures of the own object of the actor other than `this`, a pointer or
  /// a reference the maker proves it (isOwnActorObject at the capture,
  /// `[pThis]` of `auto pThis = m_pThis`): what each points to is the
  /// closure's own object, as what its `this` capture points to is.
  llvm::SmallPtrSet<const FieldDecl *, 2> OwnObjectCaptures;
  /// Of a closure root (with the lists): the class whose constructor or
  /// destructor makes the closure and runs it before it ends (a scope guard
  /// of it, a local only called there: not inDeferredLambda of its body,
  /// whose enclosingPhaseFunction is that constructor or destructor), whose
  /// object it may then remove from by value as they do.
  const CXXRecordDecl *MadeIn = nullptr;
  /// Of a closure root (with the lists): it is made where code can't run (a
  /// branch an `if constexpr` discards, after a return: not runsWhereItIs of
  /// its lambda expression), so it never runs.
  bool bNeverMade = false;
  /// With the lists: the debug option DebugBodilessHolders `any` (the C3
  /// measurement): replacesHeld of any name.
  bool bAnyBodilessHolder = false;
  /// Lowered with the lists (CLoweringStats::Lists): a root that has the
  /// phase rows, or a callee body they summarize. Only such a root's solve
  /// takes a callee's summary (CFlowSolver::calleeSummary); every other root
  /// is lowered and solved as without the phase rows.
  bool bListFacts = false;
  /// With the lists: the values of the integer constants the code computes
  /// (constants are values the phase rows compare): a number
  /// operand whose expression is an integer constant expression has Id k + 1
  /// for Constants[k] (else Id 0, as without the lists).
  std::vector<llvm::APSInt> Constants;
  /// A callee's body solved for its summary (CDefaultSolutions::
  /// solutionOfCallee): what its parameters refer or point to is its callers'
  /// places, any of which may be followed (CFlowSolver's summarizedAt).
  bool bCalleeBody = false;
  /// Of the phase rows: a listed collection's or an owner's own code (a
  /// member function of a class of NodeStableContainers, a buffer owner, an
  /// owner of OwnerTypes or a class related to a listed container, or a
  /// closure written in one): what it does to its own object the lists and
  /// the owner facts decide at the user's call (ESilent::ListedOwnObject);
  /// what it does to anything else it is given is judged as in any code.
  bool bListedOwnCode = false;
  /// With the lists: of each owner class an owner's access is of
  /// (CInstruction::bOwnerAccess; its canonical type without qualifiers),
  /// the type it owns: the type of its `Deref`.
  llvm::DenseMap<const clang::Type *, QualType> OwnedTypes;

  /// The place of \p Place, interned.
  unsigned place(const CPlace &Place);
  /// A new register of \p Source.
  unsigned registerOf(const Stmt *Source, bool bPlaces);
  /// The locals whose names another local of the root shares: printed with
  /// where they are declared (`Local(r@41:12)`).
  llvm::DenseSet<const void *> AmbiguousLocals;
  /// Fills AmbiguousLocals from the places.
  void markAmbiguousLocals();
  /// A new block.
  unsigned block();

  /// Of each temporary, heap object or exception root, (anchor, context),
  /// its number, by the order the roots were made in, which the dump shows.
  llvm::DenseMap<std::pair<const void *, unsigned>, unsigned> RootNumbers;

private:
  CPlaceIds PlaceIds;
};

/// Whether \p Base is a base class of \p Object that occurs in it once (or
/// virtually), so that a member of it named on the object is one member: a
/// place may then name it without the base steps (LOWERING.md §1, N6).
bool uniqueBase(const CXXRecordDecl *Object, const CXXRecordDecl *Base);

/// The text of \p Place.
std::string placeText(const CFunctionIR &IR, unsigned Place);
/// The qualified name of \p D for a dump: clang's, but with the template
/// arguments of its contexts left out (`TCVector<…>::end`) when printing them
/// would be large (a type built to be exponential when printed as a tree; its
/// printing took gigabytes); "?" of no name.
std::string dumpName(const Decl *D);
/// The declaration the last step of \p Place names, which the contract
/// table's rows are keyed by (CONTRACTS.md §2.5.0): of a root without steps
/// its variable (a local, a global, a thread-local, a captured variable); of
/// a member step the member; null of anything else (what a reference
/// parameter refers to, which isn't the parameter's own storage; a base, an
/// element, what a pointer points to, somewhere past a limit).
const Decl *declarationNamed(const CPlace &Place);
/// Whether \p Place is a member of a closure, which a store into it writes a
/// capture credit for (CVerification::store; SOLVER.md §9k): a lambda's field
/// (also named by the root of a lambda that refers to it by reference), or a
/// block's member, named by the variable it copies.
bool isCaptureMember(const CPlace &Place);
/// What a pointer conversion does to what its operand designates, as the
/// phase rows judge it: a conversion to an integer or other bytes of what can
/// change it (`ptr toint`, `ptr bits` to what isn't const, `ptr dynamic` to
/// `void` that isn't const: Converted), a pointer made from an integer
/// (`ptr fromint`: Changeable, of what it designates changeably), else None.
/// The one definition of the rows' conversion row and of a callee's
/// conversion summary (CFlowSolver::calleeConversions).
enum class EConversion : uint8_t { None, Converted, Changeable };
EConversion conversionOf(const CInstruction &Made);
/// The declaration \p Declared stands for: of a coroutine's copy of a
/// by-value parameter (the frame variable clang makes of it, named as it, in
/// the coroutine), the parameter; of a parameter of an inheriting
/// constructor, the inherited constructor's; else itself.
const Decl *declaredAs(const Decl *Declared);
/// The text of \p Place, which needn't be one of \p IR's.
std::string placeText(const CFunctionIR &IR, const CPlace &Place);
/// The text of \p Operand.
std::string operandText(const CFunctionIR &IR, const COperand &Operand);
/// The name of \p Op.
llvm::StringRef opName(EOp Op);

/// Of two objects (places), whether one was made before the other: only
/// where the language sequences their making (in different full
/// expressions, or where one full expression fixes the order of the
/// operands that make them), and then the instruction making it dominates
/// the one making the other (LOWERING.md §5.11, L9). A query, never an
/// order stated in the IR.
enum class EMadeBefore : uint8_t { Yes, No, NotKnown };
class CMakingOrder {
public:
  explicit CMakingOrder(const CFunctionIR &IR);
  /// Whether \p A was made before \p B: answered only of two named locals
  /// declared by different declaration statements, by the dominance of
  /// their `decl`s (LOWERING.md §5.11); else not known.
  EMadeBefore madeBefore(unsigned A, unsigned B) const;
  /// Whether an instruction making \p Place dominates the exit: it is made
  /// on every way that returns.
  bool madeOnEveryWay(unsigned Place) const;

private:
  bool dominates(unsigned Block, unsigned Index, unsigned OtherBlock,
                 unsigned OtherIndex) const;
  const CFunctionIR &IR;
  /// Of each block, its immediate dominator (itself of the entry; ~0u of a
  /// block not reached).
  std::vector<unsigned> Dominator;
  /// Of each place a `decl` makes, where: (block, index); several of a place
  /// made in more than one place.
  std::map<unsigned, std::vector<std::pair<unsigned, unsigned>>> Makers;
};

/// Prints \p IR, its blocks and instructions in order (LOWERING.md §10).
void dumpIR(const CFunctionIR &IR, llvm::raw_ostream &Out,
            const SourceManager &SM);

} // namespace clang::tidy::malterlib::flow

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWIR_H
