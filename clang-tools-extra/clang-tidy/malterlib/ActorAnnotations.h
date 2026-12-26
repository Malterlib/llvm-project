//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_ACTORANNOTATIONS_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_ACTORANNOTATIONS_H

#include "clang/AST/ASTContext.h"
#include "clang/AST/DeclCXX.h"
#include "clang/AST/Expr.h"
#include "clang/AST/ExprCXX.h"
#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringRef.h"
#include <optional>
#include <string>

namespace clang::tidy::malterlib {

/// The phases of the life of an actor that the annotations of
/// `Mib/Core/TidyAnnotations` name. Once an actor is in a phase, it
/// stays in it: the flags that tell are only ever set.
enum EActorPhase : unsigned {
  /// The actor is destroyed: `fp_DestroyInternal` has set the flag that
  /// `f_IsDestroyed()` returns, and `fp_Destroy` runs.
  ActorPhase_Destroy = 1u << 0,
  /// The app stops: `f_StopApp` has set `m_bStoppingApp`, and `fp_StopApp`
  /// runs.
  ActorPhase_StopApp = 1u << 1,
  /// Not a phase: the call that added an entry of a collection may remove it,
  /// by the key it added it with.
  ActorPhase_Owner = 1u << 2,
};

/// The kinds of annotations, as the first argument of `clang::annotate`.
inline constexpr llvm::StringLiteral AnnotationActorEntries =
    "malterlib-actor-entries";
inline constexpr llvm::StringLiteral AnnotationActorEntriesOf =
    "malterlib-actor-entries-of";
/// A pointer member that holds null or an entry of a collection member of the
/// same class, cleared by every removal from it in the same synchronous step
/// (the macro's name is flow::annotationName's).
inline constexpr llvm::StringLiteral AnnotationActorEntryCleared =
    "malterlib-actor-entry-cleared";
inline constexpr llvm::StringLiteral AnnotationActorPhase =
    "malterlib-actor-phase";
inline constexpr llvm::StringLiteral AnnotationActorPhaseEntry =
    "malterlib-actor-phase-entry";
inline constexpr llvm::StringLiteral AnnotationActorPhaseFlag =
    "malterlib-actor-phase-flag";
inline constexpr llvm::StringLiteral AnnotationActorPhaseGuard =
    "malterlib-actor-phase-guard";
inline constexpr llvm::StringLiteral AnnotationRunsToCompletion =
    "malterlib-runs-to-completion";
inline constexpr llvm::StringLiteral AnnotationRunsToCompletionEntry =
    "malterlib-runs-to-completion-entry";
inline constexpr llvm::StringLiteral AnnotationRunsGivenFunction =
    "malterlib-runs-given-function";
inline constexpr llvm::StringLiteral AnnotationKeepsArgument =
    "malterlib-keeps-argument";
/// On a reference parameter: the function keeps a copy of what it is given,
/// nothing of the argument object (`DMibKeepsCopyOfArgument`).
inline constexpr llvm::StringLiteral AnnotationKeepsCopyOfArgument =
    "malterlib-keeps-copy-of-argument";
/// On a parameter: the function's result holds the value of the argument, a
/// copy of it or what was moved from it, never the argument object
/// (`DMibResultHoldsCopyOfArgument`).
inline constexpr llvm::StringLiteral AnnotationResultHoldsCopyOfArgument =
    "malterlib-result-holds-copy-of-argument";
/// The annotation, beside `DMibKeepsArgument` or `DMibKeepsCopyOfArgument`, that
/// names the member of the object that the parameter is kept in, repeated for each
/// (`DMibKeepsArgumentIn(Member)`, whose macro writes `DMibKeepsArgument` too).
inline constexpr llvm::StringLiteral AnnotationKeepsArgumentIn =
    "malterlib-keeps-argument-in";
/// On the parameter of a copy constructor or assignment: the copy shares
/// changeable state with what it is given (`DMibSharesStateWithArgument`).
inline constexpr llvm::StringLiteral AnnotationSharesStateWithArgument =
    "malterlib-shares-state-with-argument";
inline constexpr llvm::StringLiteral AnnotationKeepsGivenFunction =
    "malterlib-keeps-given-function";
inline constexpr llvm::StringLiteral AnnotationRunsGivenFunctionInPlace =
    "malterlib-runs-given-function-in-place";
/// On a callable parameter: what the function gives to that callable, a closure
/// over its own locals, is run by it in place
/// (`DMibGivenFunctionRunsArgumentInPlace`). Verified where a callable is given
/// for the parameter; in the function's body a closure given to it is in place.
inline constexpr llvm::StringLiteral
    AnnotationGivenFunctionRunsArgumentInPlace =
        "malterlib-given-function-runs-argument-in-place";
/// On a parameter that is a container of callables: the function runs what the
/// container holds only before it returns, and keeps none of it
/// (`DMibRunsHeldFunctionsInPlace`). Verified in the function's body; a closure
/// stored into a local container only given to such parameters is in place.
inline constexpr llvm::StringLiteral AnnotationRunsHeldFunctionsInPlace =
    "malterlib-runs-held-functions-in-place";
inline constexpr llvm::StringLiteral
    AnnotationRunsGivenFunctionBeforeCompletion =
        "malterlib-runs-given-function-before-completion";
/// On a parameter: the function calls what it is given and, when that is a
/// coroutine or gives a future, waits for it to finish before it returns
/// (`DMibRunsGivenFunctionToCompletion`).
inline constexpr llvm::StringLiteral AnnotationRunsGivenFunctionToCompletion =
    "malterlib-runs-given-function-to-completion";
/// On a callable parameter: what the function gives is what a call of the
/// callable given here gave (`DMibReturnsGivenFunctionResult`).
inline constexpr llvm::StringLiteral AnnotationReturnsGivenFunctionResult =
    "malterlib-returns-given-function-result";
inline constexpr llvm::StringLiteral AnnotationSetByOwnClass =
    "malterlib-set-by-own-class";
inline constexpr llvm::StringLiteral AnnotationSetInConstructor =
    "malterlib-set-in-constructor";
inline constexpr llvm::StringLiteral AnnotationIntrusiveLink =
    "malterlib-intrusive-link";
inline constexpr llvm::StringLiteral AnnotationIntrusiveCollection =
    "malterlib-intrusive-collection";
inline constexpr llvm::StringLiteral AnnotationStaticStorage =
    "malterlib-static-storage";
inline constexpr llvm::StringLiteral AnnotationReturnsThreadLocal =
    "malterlib-returns-thread-local";
inline constexpr llvm::StringLiteral AnnotationReturnsGivenThreadLocal =
    "malterlib-returns-given-thread-local";
inline constexpr llvm::StringLiteral AnnotationReturnsPart =
    "malterlib-returns-part";
/// On a parameter, or on a member function for the object it is called on:
/// what the function returns is REACHABLE from that argument, through any
/// members, raw pointers and references included, and valid while the
/// argument is (`DMibReturnsReachable()`): for lifetime only, never a part
/// (no rule's part reads it).
inline constexpr llvm::StringLiteral AnnotationReturnsReachable =
    "malterlib-returns-reachable";
/// On a parameter, or on a member function for the object it is called on:
/// what the function returns is that argument, a part of it by containment, or
/// an object with static storage (`DMibReturnsPartOrStatic()`): a part for what
/// ends or changes one (canReturnPartOfObject, canReturnPartOfParameter), never
/// for what being one permits, as it can be an object that isn't the argument's.
inline constexpr llvm::StringLiteral AnnotationReturnsPartOrStatic =
    "malterlib-returns-part-or-static";
/// On a parameter: the function gives back what that argument designates
/// (`DMibForwardsArgument`).
inline constexpr llvm::StringLiteral AnnotationForwardsArgument =
    "malterlib-forwards-argument";
/// On a member function: it ends or replaces a value its object holds by
/// value (`DMibReplacesHeldValue`: an optional's, an array's, a variant's
/// or a storage's `f_Reset`, `f_Clear`, `f_CreateNew`).
inline constexpr llvm::StringLiteral AnnotationReplacesHeldValue =
    "malterlib-replaces-held-value";
/// On a destructor: it reads nothing through the pointers, references and views
/// of its object (`DMibEndReadsNothing`), as one that is defaulted. Its own
/// body, which is held to it (readsAtEnd), not the ends of its members and
/// bases.
inline constexpr llvm::StringLiteral AnnotationEndReadsNothing =
    "malterlib-end-reads-nothing";
/// On a class: what an object of it holds stays in it
/// (`DMibKeepsContentWithin`). No member function of it gives that, or an
/// address of the object or of a part of it, to anything outside, another
/// object of the class too; a constructor and an assignment put what they are
/// given only into the object. Each is held to it in its own body, by any
/// instantiation. Not of a class derived from it, and not of its bases, nor of
/// the classes of its members: who relies on it asks those too
/// (flow::holdsOnlyWithin).
inline constexpr llvm::StringLiteral AnnotationKeepsContentWithin =
    "malterlib-keeps-content-within";
/// On a class: the end of an object of it runs what the object still holds and
/// is done with it when it returns (`DMibEndRunsContent`). Its destructor's own
/// body is held to it.
inline constexpr llvm::StringLiteral AnnotationEndRunsContent =
    "malterlib-end-runs-content";
/// On a `bool` data member: it is true as long as its object holds what the end
/// of the object has to run (`DMibTellsContentHeld`). What puts something into the
/// object sets it, and the destructor may go by it.
inline constexpr llvm::StringLiteral AnnotationTellsContentHeld =
    "malterlib-tells-content-held";
inline constexpr llvm::StringLiteral AnnotationNotGivenBack =
    "malterlib-not-given-back";
/// On a function: what it is given loses every annotation of what it names,
/// the explicit way to bind a non-const reference or pointer to an annotated
/// declaration where the annotation isn't kept (`fg_Unannotated`;
/// Assignment 91 item 2).
inline constexpr llvm::StringLiteral AnnotationDropsAnnotation =
    "malterlib-drops-annotation";
/// `DMibCastsAwayConst`: const may be taken away from what the declaration
/// designates (malterlib-cast-away-const).
inline constexpr llvm::StringLiteral AnnotationCastsAwayConst =
    "malterlib-casts-away-const";
/// On a function: its declarations are taken as given, its body is not
/// verified against them (DMibUnverified): the framework's few primitives a
/// check can't follow by construction (a cast past a header, a tagged link,
/// container_of, placement storage). Its callers are checked against its
/// declarations as for any function.
inline constexpr llvm::StringLiteral AnnotationUnverified =
    "malterlib-unverified";
/// On an integer or pointer parameter: the function converts it between an
/// integer and an address whose origin the checks don't follow
/// (DMibUncheckedAddress; `fg_UncheckedAddress`, `fg_UncheckedInteger`):
/// callers give it any integer (or pointer), and in the function's own body
/// the cast of that parameter is no site of malterlib-cast-away-const.
inline constexpr llvm::StringLiteral AnnotationUncheckedAddress =
    "malterlib-unchecked-address";
/// On a parameter that is a reference or a pointer to a pointer that isn't
/// const (DMibAdvancesWithin): what the function leaves in that pointer is a
/// part of what it held when the function was called. A caller's pointer
/// variable designates after the call what it designated before; the
/// function's body is verified against it.
inline constexpr llvm::StringLiteral AnnotationAdvancesWithin =
    "malterlib-advances-within";
/// On a function: its result is newly obtained storage that designates nothing
/// of any argument or of the object it is called on (`DMibFreshStorage`; an
/// allocator that takes a size in and out by reference).
inline constexpr llvm::StringLiteral AnnotationFreshStorage =
    "malterlib-fresh-storage";
/// On a data member of pointer type (or an array of pointers): what it points
/// to belongs to the object, living at least as long as the object holds it
/// (unique or shared ownership), and is a part of it for every rule
/// (DMibOwnedPart).
inline constexpr llvm::StringLiteral AnnotationOwnedPart =
    "malterlib-owned-part";
/// On a data member held by value that is an intrusive collection (one that
/// links objects and doesn't own them): what is linked in it belongs to the
/// object (DMibOwnsLinked). A `DMibReturnsReachable()` accessor's result
/// called on it is a part of the object, and what a body links into it is
/// one from the link on.
inline constexpr llvm::StringLiteral AnnotationOwnsLinked =
    "malterlib-owns-linked";
/// On a parameter: what it is given is only compared (`DMibOnlyCompared`).
inline constexpr llvm::StringLiteral AnnotationOnlyCompared =
    "malterlib-only-compared";
/// On a parameter of a function: what is given there is what the function compares
/// entries by (`DMibGivenEntryComparer`).
inline constexpr llvm::StringLiteral AnnotationEntryComparer =
    "malterlib-entry-comparer";
/// On a parameter: an entry, or the link of one, that the function links another
/// one beside (`DMibLinkedBeside`): nothing of any other entry gets into it, and
/// no address of it is kept but by the links.
inline constexpr llvm::StringLiteral AnnotationLinkedBeside =
    "malterlib-linked-beside";
/// On a parameter: the function unlinks the entry it is given from whatever
/// list holds it (and links it into its own) (DMibUnlinksEntry): the
/// framework's declaration of what EntryUnlinkingMethods names of external
/// libraries.
inline constexpr llvm::StringLiteral AnnotationUnlinksEntry =
    "malterlib-unlinks-entry";
/// On a non-static member function of an owner (a shared, unique or buffer
/// owner of OwnerTypes): it gives up what the object owns, which the object
/// no longer owns after it (DMibReleasesOwned; `f_Detach`, `release`): what
/// a local owner owned doesn't end with that local once it is released
/// (KeptConstParameters' local lifetime).
inline constexpr llvm::StringLiteral AnnotationReleasesOwned =
    "malterlib-releases-owned";
/// On a non-static member function of a result (a future, a bound actor call,
/// a dispatch result): it returns only after its object has completed
/// (DMibWaitsForCompletion, `f_Wait()`, `.f_Sync()`). Read where a call declared
/// DMibRunsGivenFunctionBeforeCompletion has such a member called on its result
/// in the same full expression: the given function has run to completion when
/// that expression ends, as when the result is awaited where it is made.
inline constexpr llvm::StringLiteral AnnotationWaitsForCompletion =
    "malterlib-waits-for-completion";
/// On a function whose result type has a promise: it is no coroutine
/// (DMibNotCoroutine), so that what it and its parameters are declared is
/// credited (mayBeCoroutine). Its body is held to it where it is defined.
inline constexpr llvm::StringLiteral AnnotationNotCoroutine =
    "malterlib-not-coroutine";
inline constexpr llvm::StringLiteral AnnotationKeepsThis =
    "malterlib-keeps-this";
inline constexpr llvm::StringLiteral AnnotationDistinct =
    "malterlib-distinct";
inline constexpr llvm::StringLiteral AnnotationReturnsNew =
    "malterlib-returns-new";
/// On a pointer or reference parameter, or a pointer or reference data
/// member: it is the actor that owns the function's or the object's work,
/// the one it works for, `CStopper(DMibOwnActor CApp *_pThis)`,
/// `DMibOwnActor CApp *m_pThis`. Verified where it is given (each argument
/// of a call or construction, each store into the member: the own object of
/// the code that gives it or what it holds by value, isOwnActorObject, as a
/// call of a static or free function of a phase is verified, or null) and
/// credited by provenOwnObject.
inline constexpr llvm::StringLiteral AnnotationOwnActor = "malterlib-own-actor";
/// The macro that writes AnnotationOwnActor, as the messages name it (a
/// provisional name: the one place it is spelled).
inline constexpr llvm::StringLiteral OwnActorMacro = "DMibOwnActor";
/// The framework macro that declares, in a delegated implementation of an
/// actor, the member that points to the actor, `d_ThisType *m_pThis`
/// (provenOwnObject).
inline constexpr llvm::StringLiteral DelegatedActorImplementationMacro =
    "DMibDelegatedActorImplementation";

/// The annotations of functions that return an async destroy, read by
/// malterlib-async-destroy (asyncDestroyOf), each with the name of its macro
/// as the reports print it. The names are provisional: this table is the one
/// place they are spelled in the checks.
/// A function whose result, or what its future gives, is the awaiter of an
/// async destroy.
inline constexpr llvm::StringLiteral AnnotationReturnsAsyncDestroy =
    "malterlib-returns-async-destroy";
inline constexpr llvm::StringLiteral MacroReturnsAsyncDestroy =
    "DMibReturnsAsyncDestroy";
/// A reference parameter of such a function whose argument the guard uses
/// when the scope ends.
inline constexpr llvm::StringLiteral AnnotationReadAtScopeEnd =
    "malterlib-read-at-scope-end";
inline constexpr llvm::StringLiteral MacroReadAtScopeEnd =
    "DMibReadAtScopeEnd";
/// The callable parameter of such a function that is the cleanup.
inline constexpr llvm::StringLiteral AnnotationRunsAtScopeEnd =
    "malterlib-runs-at-scope-end";
inline constexpr llvm::StringLiteral MacroRunsAtScopeEnd =
    "DMibRunsAtScopeEnd";
/// The object form: a member function whose result ends before its object
/// (malterlib-coroutine-unsafe-this verifies it), whose guard uses the
/// object when the scope ends.
inline constexpr llvm::StringLiteral AnnotationResultEndsBeforeObject =
    "malterlib-result-ends-before-object";

/// The member functions of the standard library that give an iterator,
/// which can remove the entry it is at; the Malterlib options file adds
/// Malterlib's, IteratorMethods. The ones that remove entries are
/// CVocabulary::RemovingMethods.
inline constexpr llvm::StringLiteral BuiltInIteratorMethods =
    "begin;end;rbegin;rend";
/// The member functions of a collection that isn't node-stable (a vector)
/// that only give access to its elements, neither moving nor reallocating
/// them, beside `operator[]` and the iterator-making ones: of Malterlib's
/// TCVector and the standard library's vector.
inline constexpr llvm::StringLiteral BuiltInElementAccessMethods =
    "f_GetFirst;f_GetLast;f_GetArray;front;back;data;at";
/// The containers whose entries stay where they are when other entries are
/// added or removed, NodeStableContainers: the standard library's, and
/// Malterlib's with their kinds (CVocabulary::builtIn's list, the same).
inline constexpr llvm::StringLiteral BuiltInNodeStableContainers =
    "std::map;std::set;std::multimap;std::multiset;std::list;"
    "std::forward_list;NMib::NContainer::TCMap=map;"
    "NMib::NContainer::TCSet=set;NMib::NContainer::TCMapWithPool=map;"
    "NMib::NContainer::TCSetWithPool=set;NMib::NContainer::TCLinkedList=list";

/// The phases that an annotation of \p Kind on \p D names, also on another
/// declaration of it, and for a member function on a function it overrides.
/// None when it isn't annotated.
std::optional<unsigned> annotatedPhases(const Decl *D, llvm::StringRef Kind);

/// The phases \p Attribute (an annotation of the phase annotations) names.
unsigned phasesOfAnnotation(const AnnotateAttr *Attribute);

/// Of an annotation whose arguments name phases (DMibActorEntries,
/// DMibActorPhase, DMibActorPhaseEntry, DMibActorPhaseFlag,
/// DMibActorPhaseGuard), the macro it is written with, by its \p Kind.
std::optional<llvm::StringRef> phaseAnnotationMacro(llvm::StringRef Kind);

/// The names in the arguments of \p Attribute that name no phase (not
/// Destroy, StopApp or Owner, in any case), which the phases it is read as
/// leave out.
llvm::SmallVector<llvm::StringRef, 1>
unknownPhaseNames(const AnnotateAttr *Attribute);

/// Of a phase annotation \p Kind written twice on \p D itself with
/// different phases, a misuse: the first's phases and the other's.
std::optional<std::pair<unsigned, unsigned>>
twicePhaseMisuse(const Decl *D, llvm::StringRef Kind);

/// Whether \p Function's DMibActorPhaseEntry is a misuse, credited nowhere:
/// only the framework's entry function of a phase begins it, a non-static
/// member function of the class that holds the flag of each phase it names
/// (DMibActorPhaseFlag, declared in the class or in what it holds by value,
/// like CActor's `f_IsDestroyed` and CDistributedAppActor's
/// `mp_State.m_bStoppingApp`), not of a class that only inherits it.
bool phaseEntryMisuse(const FunctionDecl *Function);

/// Of a phase annotation \p Kind (DMibActorPhase, DMibActorPhaseEntry,
/// DMibActorPhaseGuard) written on \p Function, a declaration that isn't the
/// first: its phases and the first declaration's (none when it has none)
/// where they differ, a misuse; none where it is the same or not written.
std::optional<std::pair<unsigned, std::optional<unsigned>>>
laterPhaseMisuse(const FunctionDecl *Function, llvm::StringRef Kind);

/// Whether \p D, or another declaration of it, has an annotation of \p Kind.
/// A member of a class annotated with \p Kind is annotated too, and so is a
/// class derived from one.
bool hasAnnotation(const Decl *D, llvm::StringRef Kind);

/// Whether \p Function, or another declaration of it or what it was
/// instantiated from, is `DMibRunsGivenFunction`: it calls its first callable
/// argument with its remaining arguments, and keeps both until the result of
/// that call is done. Read once for each declaration.
bool runsGivenFunction(const FunctionDecl *Function);

/// Whether the parameter \p iParameter of \p Function is `DMibKeepsArgument`
/// on any declaration of it or of what it was instantiated from: the callee
/// keeps the pointer, reference or view it is given beyond the call, the
/// object a constructor makes keeps it. Read once for each declaration.
bool keepsArgument(const FunctionDecl *Function, unsigned iParameter);
/// The same of \p Parameter itself, of a function, an Objective-C method or a
/// block. A method's is declared where its first declaration, in the interface
/// or a protocol, is, or that of a method it overrides; a block's where the
/// block is written.
bool keepsArgument(const ParmVarDecl *Parameter);
/// Of the parameter \p iParameter of \p Callee declared `DMibKeepsArgument`:
/// whether it keeps the object its argument designates itself, as written: a
/// parameter whose type in the template it is instantiated from doesn't name
/// a template parameter (or of no template), or is a reference to one that
/// isn't to const (`T &` of a guard). Any other whose type does (`T const &`
/// of a generic container) keeps only what a copy of its value refers to, by
/// the instantiated type (canReferBack): of `TC<CD>` nothing.
bool keepsArgumentItself(const FunctionDecl *Callee, unsigned iParameter);
/// Whether \p Function, or the template it is made from, is declared
/// `DMibDropsAnnotation`: a non-const view of an annotated declaration given
/// to it is not a lost annotation, by the user's explicit word.
bool dropsAnnotation(const FunctionDecl *Function);
/// Whether \p Function, or the template it is made from, is declared
/// `DMibReleasesOwned`: the object it is called on owns nothing it owned
/// before after the call.
bool releasesOwned(const FunctionDecl *Function);

/// Whether \p Method is a non-static member function declared
/// `DMibWaitsForCompletion` (on any declaration of it or of what it was
/// instantiated from): it returns only after its object has completed.
bool waitsForCompletion(const CXXMethodDecl *Method);
/// Whether \p Function, or the template it is instantiated from, is declared
/// `DMibUnverified` where it is first declared (an explicit specialization only
/// by its own first declaration): its body is not verified against its own declarations
/// (the rows unverifiedSkips names, and malterlib-cast-away-const's sites in
/// it); its callers are checked against them.
bool unverifiedFunction(const FunctionDecl *Function);
/// Whether \p Parameter, or the parameter of the template it is made from,
/// is declared `DMibUncheckedAddress` (on any declaration of its function).
bool uncheckedAddressParameter(const ParmVarDecl *Parameter);
/// Whether \p Function is declared `DMibFreshStorage` (on its first
/// declaration or what it was instantiated from), not a lambda's call operator
/// or a coroutine: its result designates nothing of any argument or of the
/// object. At the caller (KeptConstParameters) a call of it gives back nothing
/// of what it is given; in its body (malterlib-actor-phase) a return that
/// provably is a part of a parameter or of the object is reported.
bool freshStorageFunction(const FunctionDecl *Function);
/// Whether the parameter \p iParameter of \p Function is declared
/// `DMibAdvancesWithin` (on any declaration of it or what it was
/// instantiated from) and not a misuse: a reference, or a pointer, to a
/// pointer that isn't const (advancesWithinType), of a function that isn't a
/// lambda's call operator or a coroutine.
bool advancesWithinParameter(const FunctionDecl *Function, unsigned iParameter);
/// Whether \p Type, the type of a parameter, is a reference or a pointer to a
/// pointer that isn't const (or depends on a template parameter): what
/// `DMibAdvancesWithin` is for.
bool advancesWithinType(QualType Type);
/// Whether \p Field, or the member it is instantiated from, is declared
/// `DMibOwnedPart`.
bool ownedPartMember(const FieldDecl *Field);
/// Whether \p Field is a data member that `DMibOwnedPart` can be declared on:
/// of pointer type, or an array of pointers.
bool ownedPartCandidate(const FieldDecl *Field);
/// Whether \p Field, or the member it is instantiated from, is declared
/// `DMibOwnsLinked` and may be (ownsLinkedCandidate).
bool ownsLinkedMember(const FieldDecl *Field);
/// Whether \p Field is a data member that `DMibOwnsLinked` can be declared
/// on: of a class type held by value (not a reference, a pointer, an array
/// or a scalar).
bool ownsLinkedCandidate(const FieldDecl *Field);
/// Whether the parameter \p iParameter of \p Function, or of the template
/// it is made from, is declared `DMibUnlinksEntry` (on any declaration).
bool declaredUnlinksEntry(const FunctionDecl *Function, unsigned iParameter);
/// THE predicate of "what this member points to is a part of its object",
/// for every rule: \p Field declared `DMibOwnedPart` (a pointer member, or an
/// array of pointers), or \p Type, the member's type, an owner of OwnerTypes
/// whose kind keeps what it owns as long as it holds it (shared, unique,
/// buffer). Not what a raw pointer or reference member points to otherwise.
bool memberPointeeIsPart(const FieldDecl *Field, QualType Type,
                         const ASTContext &Context);

/// Whether \p Function is `DMibKeepsGivenFunction`, on its first declaration
/// or what it was instantiated from: it keeps the callable it is given alive
/// for as long as what it starts from it runs, or only runs it on an actor;
/// also when one of its parameters is declared so. A constructor or an
/// operator also when its class is declared so. Which argument is the
/// callable: keptFunctionParameters.
bool keepsGivenFunction(const FunctionDecl *Function);

/// Whether the class form of DMibKeepsGivenFunction covers \p Function: a
/// constructor or an operator of a class declared so, not one explicitly
/// specialized, which only its own annotation covers. The one test of the
/// credit and the verification (round 328).
bool keepsGivenFunctionByClass(const FunctionDecl *Function);

/// Of a non-member operator, a hidden friend or a free function, the class
/// of its object operand, its first parameter; else null (round 332).
const CXXRecordDecl *nonMemberOperatorClass(const FunctionDecl *Function);

/// Whether \p Record, or what it was instantiated from, is declared
/// `DMibKeepsGivenFunction`, which covers its constructors and operators.
bool keepsGivenFunction(const CXXRecordDecl *Record);

/// Whether \p Function itself, not its class, is `DMibKeepsGivenFunction`,
/// on its first declaration or what it was instantiated from.
bool keepsGivenFunctionItself(const FunctionDecl *Function);

/// Whether the parameter \p iParameter of \p Function is declared
/// `DMibKeepsGivenFunction`, on any declaration of it or of what it was
/// instantiated from: it is the callable the function keeps.
bool keepsGivenFunctionParameter(const FunctionDecl *Function,
                                 unsigned iParameter);

/// While it lives, the functions still on ThreadLocalFunctions of the check
/// that runs, in this thread: such a function has no thread annotations, at
/// the one place they are looked up (returnsThreadLocal,
/// returnsGivenThreadLocal), and the listed rule applies to it (round 332).
class CListedThreadLocalScope {
public:
  CListedThreadLocalScope(llvm::function_ref<bool(const FunctionDecl *)> Listed,
                          llvm::ArrayRef<llvm::StringRef> Names);
  ~CListedThreadLocalScope();
  CListedThreadLocalScope(const CListedThreadLocalScope &) = delete;
  CListedThreadLocalScope &operator=(const CListedThreadLocalScope &) = delete;

private:
  llvm::function_ref<bool(const FunctionDecl *)> Outer;
  unsigned OuterKey = 0;
};

/// The key of the ThreadLocalFunctions of the check that runs
/// (CListedThreadLocalScope), one per list content, 0 outside one: what a
/// shared cache whose content depends on it is keyed by (round 333).
unsigned listedThreadLocalKey();

/// Whether \p Function has no body of its own to verify: defaulted or
/// deleted, on any of its declarations or of what it is instantiated from
/// (round 334).
bool bodilessFunction(const FunctionDecl *Function);

/// Whether an annotation of \p Kind, on a function or with \p OnParameter on
/// one of its parameters, is verified in the function's body, so that on a
/// bodiless function (bodilessFunction) it is a misuse credited nowhere
/// (round 334): DMibReturnsPart, the thread-local result annotations,
/// DMibStaticStorage and DMibActorEntriesOf on a result,
/// DMibKeepsGivenFunction in the function and parameter form.
bool verifiedOnBody(StringRef Kind, bool OnParameter);

/// The annotation of \p Kind written on \p Function or one of its
/// parameters, of a bodiless function, verified in a body (verifiedOnBody):
/// the one rule of the misuse report at the declaration (round 334).
const AnnotateAttr *bodilessMisuse(const FunctionDecl *Function,
                                   StringRef Kind);

/// Whether \p Function is still on ThreadLocalFunctions of the check that
/// runs (CListedThreadLocalScope): the list's rule applies to it, and it has
/// no thread annotations.
bool listedThreadLocalFunction(const FunctionDecl *Function);

/// Whether \p Function is `DMibReturnsThreadLocal`, on its first declaration
/// or what it was instantiated from: what it returns, by reference, pointer
/// or view, is data of the thread that calls it, whatever it is given. Not
/// of a function still listed (CListedThreadLocalScope).
bool returnsThreadLocal(const FunctionDecl *Function);

/// Whether \p Function is `DMibReturnsGivenThreadLocal`, on its first
/// declaration or what it was instantiated from: what it returns is
/// thread-local data of the thread its arguments name, not the caller's.
bool returnsGivenThreadLocal(const FunctionDecl *Function);

/// Whether \p Function is declared both DMibReturnsThreadLocal and
/// DMibReturnsGivenThreadLocal, a misuse credited as neither.
bool statedThreadLocalBoth(const FunctionDecl *Function);

/// Whether \p Function, a non-static member function, is `DMibReturnsPart`
/// itself, on its first declaration or what it was instantiated from: what
/// it returns, by pointer, reference, view or iterator, is the object it is
/// called on or a part of it by containment, or null (of a coroutine, what
/// its future gives).
bool returnsPartOfObject(const FunctionDecl *Function);

/// Whether the parameter \p iParameter of \p Function is `DMibReturnsPart`,
/// on any declaration of it or of what it was instantiated from: what the
/// function returns is that argument or a part of it by containment, or null.
bool returnsPartOfParameter(const FunctionDecl *Function, unsigned iParameter);

/// Whether what \p Function returns refers to the argument of its parameter
/// \p iParameter, by the parameter's declaration: `DMibForwardsArgument`
/// (the argument itself) or `DMibReturnsPart` (returnsPartOfParameter: the
/// argument or a part of it), on any declaration of the function or of what
/// it was instantiated from. The two spellings mean the same to every rule
/// that asks it: the result designates what the argument designates.
bool resultRefersToParameter(const FunctionDecl *Function, unsigned iParameter);

/// Whether all that the parameter \p iParameter of \p Function declares is that
/// the result refers to its argument (resultRefersToParameter), and that it is
/// run in place: every word on it is in that closed list, one that isn't known
/// here is a no. Nor does the function declare to keep or run what it is given.
bool onlyGivenBack(const FunctionDecl *Function, unsigned iParameter);
/// The same, or that it declares nothing at all.
bool declaresNoKeeping(const FunctionDecl *Function, unsigned iParameter);

/// Whether the member function \p Method ends or replaces a value its object
/// holds by value, by its declaration: `DMibReplacesHeldValue` on any
/// declaration of it or of what it was instantiated from, or, for a class
/// that can't be annotated, its name among holderReplacingNames. Its body,
/// here or not, isn't read.
bool replacesHeldValue(const CXXMethodDecl *Method);

/// Whether \p Method is declared `DMibReplacesHeldValue` (not merely named so
/// by holderReplacingNames).
bool replacesHeldValueDeclared(const CXXMethodDecl *Method);

/// Whether the end of an object by \p Destructor, null of none, can read what
/// the object refers to by its own body: one that is written, and isn't
/// declared `DMibEndReadsNothing`.
bool writtenEndReads(const CXXDestructorDecl *Destructor);

/// Whether \p Destructor reads nothing by its declaration, but another can run
/// in its place: it is virtual. What the declaration says is of one body, so of
/// an object that is reached through a pointer or an owner, which can be of a
/// derived class, it says nothing (unless the class is final).
bool endReadsNothingOnlyItself(const CXXDestructorDecl *Destructor);

/// Whether the parameter \p iParameter of \p Function is
/// `DMibResultHoldsCopyOfArgument`: what the function returns holds the VALUE of
/// that argument, copied or moved, and nothing of the argument object. Of its
/// first declaration; not of a lambda, a coroutine or a function that returns
/// nothing.
bool resultHoldsCopyOfParameter(const FunctionDecl *Function,
                                unsigned iParameter);
/// Whether the class \p Record is declared `DMibKeepsContentWithin`,
/// `DMibEndRunsContent`: itself, not a base of it.
bool keepsContentWithin(const CXXRecordDecl *Record);
bool endRunsContent(const CXXRecordDecl *Record);
/// Whether \p Field, a `bool`, is declared `DMibTellsContentHeld`.
bool tellsContentHeld(const FieldDecl *Field);


/// Whether the parameter \p iParameter of \p Function is
/// `DMibKeepsCopyOfArgument`. Asked for two questions: whether a copy or move
/// constructor or assignment copies then and there (copiedByDeclaration), and
/// whether a local object that is given a closure or a holder keeps a value of
/// it, not its address (keepsValueOf). No rule verifies the declaration yet.
bool keepsCopyOfArgument(const FunctionDecl *Function, unsigned iParameter);
/// The members that the parameter \p iParameter of \p Function is declared to be
/// kept in (`DMibKeepsArgumentIn`), as they are named; none where it isn't.
void keptInNames(const FunctionDecl *Function, unsigned iParameter,
                 llvm::SmallVectorImpl<llvm::StringRef> &Names);
/// The member that \p Name names of \p Class or of a base of it; else null.
const FieldDecl *memberNamed(const CXXRecordDecl *Class, llvm::StringRef Name);
/// The same of `DMibSharesStateWithArgument`, asked of the copy constructor and
/// assignment of a class the holder has in it.
bool sharesStateWithArgument(const FunctionDecl *Function, unsigned iParameter);
/// Whether the parameter \p iParameter of \p Function is declared to keep what
/// it is given, itself or a copy of it: `DMibKeepsArgument` (keepsArgument) or
/// `DMibKeepsCopyOfArgument`.
bool keepsValueOf(const FunctionDecl *Function, unsigned iParameter);

/// Whether the parameter \p iParameter of \p Function is `DMibNotGivenBack`,
/// as the declaration rules count it (statedAnnotation: on its first
/// declaration or what it was instantiated from), and not a misuse
/// (CONTRACTS.md §4: of a lambda, of a coroutine, together with
/// `DMibReturnsPart`): what the function returns, by pointer, reference,
/// view, iterator or handle, is never that argument, a part of it, nor what
/// is reached through it.
bool notGivenBackParameter(const FunctionDecl *Function, unsigned iParameter);

/// Whether the parameter \p iParameter of \p Function is
/// `DMibRunsGivenFunctionInPlace` (the function calls the callable it is
/// given only before it returns, and keeps no copy of it), as the
/// declaration rules count it (on its first declaration or what it was
/// instantiated from), and not a misuse (CONTRACTS.md §4: of a lambda, of a
/// coroutine, of a function declared `DMibKeepsGivenFunction` or
/// `DMibRunsGivenFunction`).
bool runsInPlaceParameter(const FunctionDecl *Function, unsigned iParameter);
/// The same of \p Parameter itself (keepsArgument), and of one declared to run
/// it to completion before it returns.
bool runsInPlaceParameter(const ParmVarDecl *Parameter);
/// The annotation of \p Kind on the parameter \p iParameter of \p Function
/// as the declaration rules count it (statedAnnotation).
bool firstDeclarationParameterFact(const FunctionDecl *Function,
                                   unsigned iParameter, llvm::StringRef Kind);
/// Whether the parameter \p iParameter of \p Function is declared
/// `DMibGivenFunctionRunsArgumentInPlace` (on its first declaration or what it
/// was instantiated from; never of a lambda).
bool givenFunctionRunsArgumentParameter(const FunctionDecl *Function,
                                        unsigned iParameter);
/// Whether the parameter \p iParameter of \p Function is declared
/// `DMibRunsHeldFunctionsInPlace` (on its first declaration or what it was
/// instantiated from; never of a lambda or a coroutine, which returns before
/// what it does after its first suspension).
bool runsHeldFunctionsParameter(const FunctionDecl *Function,
                                unsigned iParameter);
/// Whether the parameter \p iParameter of \p Function is declared
/// `DMibRunsGivenFunctionBeforeCompletion`: the function uses what it is
/// given only until the future it returns has completed (it may run it
/// later and elsewhere: not in place). Read only by KeptConstParameters,
/// where the call's result is awaited where it is made; the callee side is
/// trusted (not verified).
bool runsBeforeCompletionParameter(const FunctionDecl *Function,
                                   unsigned iParameter);

/// Whether the parameter \p iParameter of \p Function is declared
/// `DMibRunsGivenFunctionToCompletion`: the function calls what it is given
/// and, when that is a coroutine or gives a future, waits for it to finish
/// before it returns. An ordinary closure given to it is in place; a
/// coroutine closure doesn't leave (its frame is gone when the function has
/// returned), which `DMibRunsGivenFunctionInPlace` doesn't say. Read only by
/// KeptConstParameters (through where a closure leaves); the callee side is
/// trusted (not verified).
/// Whether the result of \p Function is what a call of the callable given for
/// its parameter \p iParameter gave (DMibReturnsGivenFunctionResult).
bool returnsGivenResultParameter(const FunctionDecl *Function,
                                 unsigned iParameter);
bool runsToCompletionParameter(const FunctionDecl *Function,
                               unsigned iParameter);

/// Whether DMibReturnsPart of the member or the object form naming a part of
/// type \p Slot, a slot (a pointer, an iterator, a view or a handle; not an
/// owner), is a misuse on \p Function: its result's referent is neither the
/// slot type nor something the slot holds by value, only what is loaded from
/// it (round 336). A result by value is none: it can contain or hold a view
/// of the slot itself, verified in the body. The parameter form has no such
/// misuse: returnsLoadedPart tells what its result is (round 344).
bool returnsPartSlotMisuse(QualType Slot, const FunctionDecl *Function);

/// Of the object form, or the member form naming a member, the same misuse
/// (round 336).
bool returnsPartOfObjectSlotMisuse(const FunctionDecl *Function);

/// What a result of \p Function, declared `DMibReturnsPart` on the parameter
/// \p iParameter or (without one) on the object, is (round 344), the ONE
/// classification every consumer uses: true when it is the VALUE the part
/// holds, judged as a load of the part is (a result by value, but an
/// iterator, handle or pointer into a part that isn't a slot; a reference or
/// pointer into what a slot points to); false when it is a PLACE judged as
/// the part is (a reference or pointer to the part itself, or into what a
/// part that isn't a slot holds or owns).
bool returnsLoadedPart(const FunctionDecl *Function,
                       std::optional<unsigned> iParameter);

/// The kinds of the one classification (round 347): a place, the value a
/// slot holds, or both, of a slot of class type given back by reference or
/// pointer, which can be a member of it or what it points to.
enum class EPartResult { Place, Value, Both };
EPartResult partResultKind(const FunctionDecl *Function,
                           std::optional<unsigned> iParameter);

/// Whether \p Function is `DMibReturnsPart` on itself or a parameter.
bool returnsPart(const FunctionDecl *Function);

/// Whether \p Function, a non-static member function and no lambda's, is
/// declared `DMibReturnsReachable()` itself (the object form), on its first
/// declaration or what it was instantiated from: what it returns is null,
/// has static storage, or is reachable from the object it is called on
/// (through any members, raw pointers and references included).
bool returnsReachableOfObject(const FunctionDecl *Function);
/// Whether the parameter \p iParameter of \p Function is declared
/// `DMibReturnsReachable()`: what the function returns is null, has static
/// storage, or is reachable from that argument. For lifetime only: the
/// kept rule's result designation asks it beside resultRefersToParameter;
/// no part notion reads it.
bool resultReachableFromParameter(const FunctionDecl *Function,
                                  unsigned iParameter);
/// Whether \p Function is `DMibReturnsReachable()` on itself or a parameter.
bool returnsReachable(const FunctionDecl *Function);
/// Whether \p Function is declared `DMibReturnsPartOrStatic()`, on itself or on
/// a parameter: each result is a part of a source declared so, or of one declared
/// `DMibReturnsPart()` beside it (which is read as declared so too: the result can
/// be none of that source either), or has static storage. Never returnsPart.
bool returnsPartOrStatic(const FunctionDecl *Function);
/// Whether \p E is a call of one.
bool givesPartOrStatic(const Expr *E);
/// Whether the object that \p Function, a non-static member function, is called
/// on is such a source.
bool returnsPartOrStaticOfObject(const FunctionDecl *Function);
/// Whether the parameter \p iParameter of \p Function is such a source.
bool returnsPartOrStaticOfParameter(const FunctionDecl *Function,
                                    unsigned iParameter);
/// Whether what \p Function returns can be a part of the object it is called on,
/// or of its parameter \p iParameter: declared `DMibReturnsPart()` or
/// `DMibReturnsPartOrStatic()`. For what ends, changes or makes invalid a part
/// (R410 (b)); never for what being one permits: returnsPartOfObject,
/// returnsPartOfParameter.
bool canReturnPartOfObject(const FunctionDecl *Function);
/// Whether every source that \p Function declares of its result is declared
/// `DMibReturnsPart()`, and there is one. What it returns can be of any of them,
/// so who calls it credits what each grants (R410 (a)): nothing by a part where
/// another is declared `DMibReturnsReachable()` or `DMibForwardsArgument`, and
/// of several parts what all of them have.
bool everySourceIsPart(const FunctionDecl *Function);
/// Whether \p Function declares more than one source of its result, the object it
/// is called on or a parameter, by any of these words.
bool resultOfSeveral(const FunctionDecl *Function);
/// Whether the object that \p Function is called on is the only source that is
/// declared of its result, a part of it or what is reachable from it.
bool resultOnlyOfObject(const FunctionDecl *Function);
bool canReturnPartOfParameter(const FunctionDecl *Function,
                              unsigned iParameter);
/// The kept rule's result designation (KeptConstParameters), for lifetime:
/// whether what \p Function returns designates the argument of its
/// parameter \p iParameter (resultRefersToParameter,
/// resultReachableFromParameter or returnsPartOrStaticOfParameter).
bool resultDesignatesParameter(const FunctionDecl *Function,
                               unsigned iParameter);
/// The same of \p Parameter itself (keepsArgument).
bool resultDesignatesParameter(const ParmVarDecl *Parameter);
/// The same of the object it is called on (returnsPartOfObject,
/// returnsReachableOfObject or returnsPartOrStaticOfObject).
bool resultDesignatesObject(const FunctionDecl *Function);

/// The function whose code runs for \p Function (round 347): of a
/// constructor reached through `using Base::Base`, the base's constructor;
/// itself otherwise. The class form of DMibKeepsGivenFunction goes by it (an
/// operator inherited from a base already is the base's own declaration).
const FunctionDecl *functionThatRuns(const FunctionDecl *Function);

/// Whether \p D comes from a specialization the user wrote for one
/// instantiation (round 345), the ONE answer for every annotation and every
/// kind of declaration: \p D itself, or any template or member it was
/// instantiated from along its whole chain, is an explicit specialization (a
/// class, a member class, a non-template member, a function template's), a
/// partial specialization, or a member template specialized for one
/// instantiation of its class. Such a declaration is covered only by its own
/// annotation.
bool fromExplicitSpecialization(const Decl *D);

/// Whether \p Function is a lambda's call operator, on which (and on whose
/// parameters) the annotations of this work are a misuse, credited nowhere.
bool isLambdaFunction(const FunctionDecl *Function);

/// Whether \p Lambda's call operator or one of its parameters is annotated
/// \p Kind: a misuse, reported at the lambda.
bool annotatedLambda(const LambdaExpr *Lambda, StringRef Kind);

/// Whether a parameter of \p Function states \p Kind on this declaration
/// but not where it is first declared, which the calls that see only that
/// declaration don't see.
bool parameterStatedOnlyLater(const FunctionDecl *Function, StringRef Kind);

/// Where \p Kind is written on \p Function, or on its parameter \p iParameter:
/// the declaration of it, or of what it is instantiated from, that has the
/// annotation itself, not inherited; null when none has.
const NamedDecl *writtenAt(const FunctionDecl *Function,
                           std::optional<unsigned> iParameter, StringRef Kind);

/// The member `DMibReturnsPart(Member)` on \p Function names, as written:
/// none without the annotation on the function, empty for the object as a
/// whole.
std::optional<StringRef> returnsPartName(const FunctionDecl *Function);

/// The non-static data member of its class that `DMibReturnsPart(Member)` on
/// \p Function, a non-static member function, names, as member lookup finds
/// it, one alone, held by value and not `mutable`; null without a name, when
/// it doesn't resolve, or for a reference, mutable or static member (a
/// misuse, credited nowhere).
const FieldDecl *returnsPartMember(const FunctionDecl *Function);

/// What the name `DMibReturnsPart(Member)` on \p Function resolves to by
/// member lookup in its class, one alone, whatever it is.
const NamedDecl *returnsPartNamed(const FunctionDecl *Function);

/// Whether \p Function states \p Kind on a declaration other than its
/// first, where the calls that see only the first don't see it.
bool statedOnlyLater(const FunctionDecl *Function, StringRef Kind);

/// Whether this declaration of \p Function, or with \p iParameter that
/// parameter of it, states \p Kind itself and the first declaration (of an
/// explicit specialization, its own first) doesn't (statedAnnotation).
bool statedOnlyLater(const FunctionDecl *Function,
                     std::optional<unsigned> iParameter, StringRef Kind);

/// The annotation of \p Kind that counts for \p Function, or with \p
/// iParameter for that parameter, by the one declaration rule of every
/// annotation of a function, its result or a parameter: an instantiation as
/// what it is made from, an explicit specialization by its own first
/// declaration only, anything else by its first declaration.
const AnnotateAttr *statedAnnotation(const FunctionDecl *Function,
                                     std::optional<unsigned> iParameter,
                                     StringRef Kind);

/// Whether \p Parameter, an owner parameter of a member function, is
/// `DMibKeepsThis` on any declaration of its function or of what it was
/// instantiated from: it owns the object the function runs on. Read once for
/// each declaration.
bool keepsThis(const ParmVarDecl *Parameter);

/// Whether \p Function, a member function, is `DMibKeepsThis` on any
/// declaration of it or of what it was instantiated from: what it returns is
/// an owner of the object it runs on. Read once for each declaration.
bool keepsThis(const FunctionDecl *Function);

/// Whether \p Function states that it gives back an owner of an object it
/// makes each time it is called, which no other owner owns
/// (DMibReturnsNew): what it gives back is a new object made at the call.
bool returnsNew(const FunctionDecl *Function);

/// Whether \p Parameter is `DMibDistinct` on any declaration of its function
/// or of what it was instantiated from: what it refers to, and what it owns,
/// is no object that any other parameter of the function refers to or owns.
/// Read once for each declaration.
bool distinctParameter(const ParmVarDecl *Parameter);

/// Whether a parameter of \p Function is `DMibDistinct` (distinctParameter).
bool hasDistinctParameter(const FunctionDecl *Function);

/// Whether \p Field, a pointer or reference member, is `DMibSetByOwnClass`,
/// also as the member of what its class was instantiated from: it only points
/// where the constructors and member functions of its class point it. Read
/// once for each declaration.
bool setByOwnClass(const FieldDecl *Field);

/// Whether \p Field is `DMibSetInConstructor`, also as the member of what its
/// class was instantiated from: only the constructors and the destructor of
/// its class change it, which malterlib-actor-phase verifies where it is
/// changed. Read once for each declaration. Of the declaration, for
/// declaration-level reports (misuse, first declaration, overrides) and the
/// verification of what is given to it; the credit at a use asks
/// setInConstructorAt (round 334).
bool setInConstructorOfDeclaration(const FieldDecl *Field);

/// Whether \p Record, also as what it is instantiated from, is declared
/// `DMibIntrusiveLink`: its objects hold only the links of an intrusive
/// collection, referring to the other objects linked into it and never to a
/// value they were given. Trusted, not verified.
bool intrusiveLink(const CXXRecordDecl *Record);

/// Whether \p Record, also as what it is instantiated from (the class
/// template it specializes), is declared `DMibIntrusiveCollection`: it links
/// the objects it is given and never copies or owns them, the sign of the
/// intrusive form of DMibActorEntriesOf (round 336). Trusted, not verified.
bool intrusiveCollection(const CXXRecordDecl *Record);

/// Whether \p D is `DMibStaticStorage`, also on another declaration of it or
/// what it was instantiated from: a pointer or reference parameter, member or
/// variable, or a function of its result, that points or refers to what is
/// null or has static storage duration, which malterlib-actor-phase verifies
/// where it is given a value. Read once for each declaration. Of the
/// declaration, for declaration-level reports and the verification of what
/// is given to it, and of a function's result; the credit at a use of a
/// name or a member asks staticStorageAt (round 334).
bool staticStorageOfDeclaration(const Decl *D);

/// Whether the first declaration of \p D states `DMibStaticStorage`, also
/// where it is a misuse (staticStorageMisuse), which credits nothing.
bool staticStorageStated(const Decl *D);

/// Whether \p D is a parameter of an instantiation of a forwarding function
/// (a forwarding reference passed on only by `fg_Forward`) every use of which
/// is given to a parameter that is declared DMibStaticStorage (or itself
/// forwarded so): by the declaration of what it is forwarded to.
bool forwardsStaticStorage(const Decl *D);

/// Whether \p D is a reference parameter of a non-static member function of
/// an actor class, which an actor call binds to the copy it makes: where
/// `DMibStaticStorage` is a misuse (staticStorageMisuse).
bool staticStorageOnActorReference(const Decl *D);

/// Whether `DMibStaticStorage` on \p D is a misuse, reported at the
/// declaration and credited nowhere: on what isn't a pointer or a reference
/// to the static data (a reference to a pointer, a view or other value), a
/// catch parameter, a member of a union (also of an anonymous struct in
/// one), or a reference parameter of a non-static member function of an
/// actor (staticStorageOnActorReference).
bool staticStorageMisuse(const Decl *D);

/// Whether \p D is an ARRAY of pointers declared `DMibStaticStorage`: a
/// member, or a parameter that is a reference to one (R110). What EACH ELEMENT
/// points to has static storage; the array itself is where it is, so
/// staticStorageOfDeclaration, which says what a value designates, is false of
/// it, and no misuse is reported. An element is a slot declared so: named by
/// the array (declarationNamed).
bool staticStorageArray(const Decl *D);

/// The pointer type an atomic pointer \p Type holds (`std::atomic<T *>`,
/// `T *_Atomic`), with \p Type's own qualifiers; null of any other type. Such
/// an object is a pointer slot, and may be declared as one: its loads, stores
/// and exchanges are the slot's.
QualType atomicPointerType(QualType Type);

/// Whether \p D, a parameter declared `DMibStaticStorage`, is a reference to
/// a (non-const) pointer: it refers to a SLOT that
/// carries the annotation (Assignment 91 item 2, the coordinator's form): it
/// is bound only to such a slot, and what is stored through it or loaded
/// from it is judged as of its own annotated variable. Not credited by the
/// checks that credit static data (staticStorageOfDeclaration stays false):
/// the slot itself needn't have static storage duration. Not on a reference
/// parameter of a member function of an actor (an actor call binds it to the
/// copy it makes).
bool staticStorageSlotReference(const Decl *D);

/// The name of the member that \p D is declared `DMibActorEntriesOf(Member)`
/// of, also on another declaration of it or what it was instantiated from:
/// a collection member that holds entries another member owns, a pointer
/// member, or a pointer or reference parameter of a member function, that
/// points to one. None when it isn't declared so.
std::optional<llvm::StringRef> entriesOfName(const Decl *D);

/// The member that \p D is declared `DMibActorEntriesOf(Member)` of: the
/// member of that name of the class that declares \p D, of its member
/// function for a parameter, or of a base of it. Null when it isn't declared
/// so, or when the class has no such member (entriesOfName tells what it
/// names). Read once for each declaration. Of the declaration, for
/// declaration-level reports and the verification of what is given to it;
/// the credit at a use asks entriesOfAt (round 334).
const FieldDecl *entriesOfDeclaration(const Decl *D);

/// The name of the member that \p D is declared `DMibActorEntryCleared(Member)`
/// of, on it or what it was instantiated from. None when it isn't declared so.
std::optional<llvm::StringRef> entryClearedName(const Decl *D);

/// The name of another member that a further `DMibActorEntryCleared(Member)`
/// written on \p D names. Only the first is credited (entryClearedName).
std::optional<llvm::StringRef> furtherEntryClearedName(const Decl *D);

/// The member that \p D, a data member, is declared
/// `DMibActorEntryCleared(Member)` of: the non-static data member of that name
/// member lookup finds alone in the class that declares \p D, declared in
/// that class itself (code that removes from a base's member can't see a
/// pointer a derived class declares). Of a pointer in an anonymous struct or
/// union, the class around it (NY9). Null when it isn't declared so, isn't
/// a data member, or the class declares no one such member.
const FieldDecl *entryClearedDeclaration(const Decl *D);

/// Puts \p Variables in the order they are declared in, whatever the order was:
/// for what is told of the first of them.
void declaredFirst(llvm::SmallVectorImpl<const VarDecl *> &Variables,
                   const ASTContext &Context);

/// The class that declares \p Field as a member of its own: its record, or
/// of a member of an anonymous struct or union, the named class around it
/// (with \p Anonymous, when given, the anonymous members from that class
/// down to \p Field's record, outermost first).
const RecordDecl *
namedClassOf(const FieldDecl *Field,
             llvm::SmallVectorImpl<const FieldDecl *> *Anonymous = nullptr);

/// The names of \p Phases, like "Destroy and StopApp".
std::string phaseNames(unsigned Phases);

/// The innermost function that \p S is in, through the lambdas made in it,
/// which run in the same phase as it, being made after the flags were set.
const FunctionDecl *enclosingPhaseFunction(const Stmt *S, ASTContext &Context);

/// Whether \p Site is in a lambda that can run after what makes it ends, like a
/// callback kept in a member, which can run after construction: of each lambda
/// around it, the innermost first, one that doesn't run only while the
/// function it is made in runs (closureRunsInCall), or a coroutine, which goes
/// on after it suspends; of one made in a member initializer of a constructor,
/// a default member initializer or the initializer of a variable that isn't a
/// local, one that isn't only called there (closureRunsInInitializer). Where
/// what a lambda is made in can't be told, it can run later.
/// (The phase rule's and the phase rows' one definition.)
bool inDeferredLambda(const Stmt *Site, ASTContext &Context);

/// The phases \p Function runs in: those of a `DMibActorPhase` or
/// `DMibActorPhaseEntry` function. Zero when it isn't one.
unsigned contextPhases(const FunctionDecl *Function);

/// Whether \p Object is the object of the actor whose phase the context is:
/// `this`, or what is proven to be it (provenOwnObject), like the `m_pThis`
/// of a delegated implementation and unchanged local copies, or a parameter
/// given it, like the `_pActor` of a static function, and what
/// it holds by value or owns (objectRelation, isHeldByValue). Not what a
/// pointer or reference member points to, which can be another actor, like a
/// member `m_pApp`, nor an actor an owning pointer points to. Null is the own
/// object. With \p Context, constant conditions are evaluated.
/// Without \p ThisIsOwn, `this` is another object, like in the destructor of
/// an object destroyed where it is, and so is what is reached from it.
/// The parameters in \p Foreign are given another object than the own, and
/// so is what is reached from them.
bool isOwnActorObject(
    const Expr *Object, ASTContext *Context = nullptr, bool ThisIsOwn = true,
    const llvm::SmallPtrSetImpl<const ParmVarDecl *> *Foreign = nullptr);

/// Whether \p E is the own object of the actor, as isOwnActorObject tells, or
/// what is in it, also an entry of a collection it holds, or what a member
/// function of it gives a pointer or reference to, `this->f_GetData()`, not
/// through a pointer or reference it holds.
bool reachesOwnActorObject(const Expr *E, ASTContext *Context);

/// Whether \p Call, of a static or free function, is given another actor
/// than the own: an object of one, `fs_Stop(pOther)`, or a handle to one,
/// `fs_Stop(Other)` of `TCActor<CApp> Other`, which what the function does
/// is of, also only objects by pointer or reference that aren't of the live
/// object of the own actor, like a copy of its state, `fg_IsStopping(&State)`.
bool givenAnotherActor(const CallExpr *Call, ASTContext &Context);

/// Whether \p E, a value a callback returns, is an error: made by a function,
/// a message, or constructed from what describes it, like `DMibErrorInstance
/// (...)`. A variable, a null pointer or an empty result may be success.
bool isErrorResult(const Expr *E);

/// The phases whose flags \p E tests, like `mp_State.m_bStoppingApp ||
/// f_IsDestroyed()`: a flag, a function that returns it, or a disjunction
/// with them.
unsigned testedPhaseFlags(const Expr *E);

/// Whether \p Function is declared to be no coroutine, where it is first
/// declared (DMibNotCoroutine).
bool declaredNotCoroutine(const FunctionDecl *Function);

/// The phases that an `fg_OnResume` callback guards: those whose flags it
/// tests and returns an error for, or throws for, before it can return
/// success.
unsigned guardedPhases(const LambdaExpr *Lambda);

/// The function a call through a pointer to one calls, `fStop(this)`: the
/// one an unchanged local or capture it is read from was made from, `auto
/// fStop = &fg_Stop`. Null when that can't be told.
/// \p Proven: as a proof, a credit or an exemption, only what the shared
/// routine tells (functionProvenCalledBy); else to recognise, with the older
/// answer where it can't tell (functionCalledBy, round 353).
const FunctionDecl *calleeThroughPointer(const CallExpr *Call,
                                         bool Proven = false);

/// The phases that \p S starts or runs: the phase entries and the functions
/// of phases it calls, also in the lambdas it makes, which it can call, and
/// through the functions it calls, like a `f_StopWrapper()` that calls
/// `f_StopApp()`. Not in the branch an `if constexpr` discards. With
/// \p ThisForeign, `this` in \p S is another object than the own, like in
/// the destructor of what is destroyed. Without \p bFollowsCallees only what
/// \p S itself does and the declarations of what it calls tell.
unsigned startedPhases(const Stmt *S, const ASTContext &Context,
                       bool ThisForeign = false, bool bFollowsCallees = true);

/// The phases that destroying an object of \p Record starts or runs, like
/// `startedPhases` of its destructor's body, also of the destructors of its
/// members and bases, which run after it, also when it has none written.
unsigned destructionStartedPhases(const CXXRecordDecl *Record,
                                  const ASTContext &Context);

/// The phases a variable initialized with \p Init guards on every resume
/// while it lives: `co_await f_CheckDestroyedOnResume()`, another
/// `DMibActorPhaseGuard` function, or an `fg_OnResume` callback that tests
/// the flags.
unsigned guardedPhasesOfHolder(const Expr *Init,
                               const ASTContext *Context = nullptr);

/// The call of a `DMibActorPhaseGuard` function of the own actor that a
/// variable initialized with \p Init holds the registration of, like `co_await
/// f_CheckDestroyedOnResume()`, whose callback reads the object of the actor
/// where the coroutine resumes, also one of the values of a conditional.
const CallExpr *ownPhaseGuardCall(const Expr *Init,
                                  const ASTContext *Context = nullptr);

/// Whether \p Key designates a local variable initialized with a function of
/// \p FreshKeyFunctions and not changed after, also through unchanged copies,
/// that \p Function adds an entry to \p Field of \p Object by: the key of the
/// entry that the call owns.
bool isOwnEntryKey(const Expr *Key, const FieldDecl *Field,
                   const FunctionDecl *Function,
                   llvm::ArrayRef<llvm::StringRef> FreshKeyFunctions,
                   ASTContext &Context, const Expr *Object);

/// Whether \p Left and \p Right are the same object: both the own actor's,
/// or the same variable.
bool isSameCollectionObject(const Expr *Left, const Expr *Right);

/// The local variable that \p Key designates, through moves and copies, and
/// the captures of lambdas that copy it.
const VarDecl *keyVariable(const Expr *Key);

/// Whether \p Name matches one of \p Patterns, of which a trailing `*`
/// matches any end.
bool matchesNamePattern(llvm::StringRef Name,
                        llvm::ArrayRef<llvm::StringRef> Patterns);

/// Splits a semicolon-separated list of an option.
void splitOptionList(llvm::StringRef List,
                     llvm::SmallVectorImpl<llvm::StringRef> &Out);

} // namespace clang::tidy::malterlib

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_ACTORANNOTATIONS_H
