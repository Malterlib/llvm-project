//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_LISTEFFECTS_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_LISTEFFECTS_H

#include "ListEffectKind.h"
#include "NamingUtils.h"
#include "clang/AST/DeclCXX.h"
#include "clang/AST/Expr.h"
#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/STLFunctionalExtras.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringRef.h"

namespace clang::tidy::malterlib {

/// Which operand of the call the collection, view or iterator is.
enum class EListOperand {
  /// The object it is called on, also an explicit object, or the left
  /// operand of a member operator.
  Object,
  /// An argument, given for the parameter CListUse::iParameter (none past
  /// the parameters).
  Argument,
};

/// A call (or a member function only named) and the operand it is asked of.
struct CListUse {
  /// The function called, or named.
  const FunctionDecl *Callee = nullptr;
  /// The call as a member call (with operators); null where it is only named
  /// or isn't a member call.
  CMemberCall Call;
  /// Of an argument: the call that gives it (a member call, a free call, a
  /// constructor's CXXConstructExpr), and the argument.
  const Expr *Given = nullptr;
  EListOperand Operand = EListOperand::Object;
  /// Of an argument, the parameter it is given for; past the parameters, a
  /// C-variadic one, none.
  unsigned iParameter = 0;
  EListReceiver Receiver = EListReceiver::Collection;
  /// The collection's class (of a view or iterator, the collection's).
  QualType Collection;
  /// Of an iterator, its class.
  const CXXRecordDecl *IteratorClass = nullptr;
  /// Whether what the function's body calls says nothing of it: of a collection
  /// that is declared to keep its entries (R323 (a)).
  bool bByDeclaration = false;
  /// Of the object of a function that has a word of its entries, in its own body: any
  /// class, a base of a container too.
  bool bOwnObject = false;
};

/// The lists listEffectOf reads, its check's options.
struct CListLists {
  llvm::ArrayRef<StringRef> RemovingMethods;
  llvm::ArrayRef<StringRef> IteratorMethods;
  llvm::ArrayRef<StringRef> ElementAccessMethods;
  llvm::ArrayRef<StringRef> NodeStableContainers;
  llvm::ArrayRef<StringRef> FreshKeyFunctions;
};

/// The effect, with what it names.
struct CListEffect {
  EListEffect Effect = EListEffect::Harmless;
  /// Of UnlinksEntry, the parameter given the entry.
  const ParmVarDecl *Parameter = nullptr;
  /// Of Removes by a function whose body removes, the key it is given (its
  /// first argument), for the fresh-key credit.
  const Expr *Key = nullptr;
  /// Of the object of a call on the collection itself: what the lists say of
  /// its result, that it is an entry of the collection (entryListingOf's
  /// bGivesEntry, or a buffer owner's `operator[]` / `operator()`, its
  /// element access by kind); givesEntry reads it.
  bool bListedEntry = false;
};

/// What the entry lists say of a member function of a listed container
/// (EntryGivingMethods, EntryAddingMethods).
struct CEntryListing {
  /// Its result is an entry of the collection, or a reference, pointer or
  /// iterator to one (EntryGivingMethods; EntryAddingMethods of the kind
  /// `entry`).
  bool bGivesEntry = false;
  /// Of one that gives an entry: its result is the entry's key
  /// (EntryGivingMethods of the kind `key`). Of the phase rows, a key given
  /// through a non-const pointer or reference is a view of the collection's
  /// representation (writing a key in place breaks the collection's order),
  /// not an entry (givesEntry).
  bool bGivesKey = false;
  /// It adds an entry (EntryAddingMethods).
  bool bAdds = false;
  /// Of one that adds: the parameter given the key it adds the entry by.
  unsigned KeyIndex = 0;
};

/// The entry lists' facts of \p Method (of a class template's
/// specialization, by its template's member, as the lists name it: its class
/// by its qualified name, the function by its name or an operator's
/// spelling, `operator[]`).
/// \p bExact (the phase rows): an entry with an arity names only the
/// overloads declared with that many parameters, and a const member function
/// never adds; not exact (the fresh-key credit's insertion search,
/// InsertionFinder): every overload of the name.
CEntryListing entryListingOf(const FunctionDecl *Method, bool bExact = true);

/// What \p Use does to the listed container, its view or its iterator: the
/// one closed list of what the configuration's lists and the callee's
/// declaration say (EListEffect).
CListEffect listEffectOf(const CListUse &Use, const CListLists &Lists,
                         const ASTContext &Context);

/// Whether the result of the call whose list effect on the collection it is
/// called on (its object) is \p Effect refers to an entry of it (an element,
/// its key or value, anything inside them) and to nothing of the collection's
/// own storage, by the lists alone: an iterator made of it
/// (MakesIterator), a buffer owner's element access (ElementAccess), or what
/// the entry lists say gives an entry (CListEffect::bListedEntry) of a call
/// the earlier rows leave a lookup, a const function or a harmless one. A
/// closed switch over the effects; no result type is read. The solver gives
/// such a result as an entry (EntryIndex); any other function's reference or
/// pointer result is a view of the collection's representation.
bool givesEntry(const CListEffect &Effect);

/// The parameter of \p Method that EntryUnlinkingMethods says is given an
/// entry it unlinks from whatever list holds it; null of any other function.
const ParmVarDecl *unlinkedParameterOf(const CXXMethodDecl *Method);
/// Whether \p Method's name is one of \p RemovingMethods.
bool isRemovingName(const CXXMethodDecl *Method,
                    llvm::ArrayRef<StringRef> RemovingMethods);

/// Whether \p Operator is a lookup (and insertion) of a collection:
/// `operator[]` or `operator()`.
bool isLookupOperator(OverloadedOperatorKind Operator);

/// The key an insertion into a collection is given, by the entry it adds (the
/// fresh-key credit's "and added the entry with"): of a function of
/// EntryAddingMethods (entryListingOf), its argument for the key's parameter;
/// null of any other call. \p Call is a member call with its operator calls
/// (memberCallOf(S, true)).
const Expr *insertedKeyOf(const CMemberCall &Call, bool bExact);

/// Whether \p Type is a reference or pointer through which the collection
/// class \p Collection (or a class derived from it, or one it derives from)
/// can be changed.
bool changeableCollection(QualType Type, const CXXRecordDecl *Collection);

/// Whether an object of \p Type is a view of the collection class
/// \p Collection: it holds, in itself, the members it holds by value or its
/// bases, a reference or pointer through which the collection can be changed,
/// like the `TCMap &mp_Map` of `TCMap::CEntries`, or an iterator's pointer.
bool viewOf(QualType Type, const CXXRecordDecl *Collection);
/// The listed container (isListedContainer) an object of \p Type is a view
/// of, as viewOf tells: the first one it holds a reference or pointer to
/// through which it can be changed; null of a type that holds none.
const CXXRecordDecl *viewedCollection(QualType Type, const ASTContext &Context);

/// What a call or `new` does with the object whose address (or the object,
/// by reference) it is given first: the closed list of what writes its bytes
/// or makes an object there.
enum class EPlacement {
  /// Not one of them.
  None,
  /// Writes its bytes: `memset`, `memcpy`, `memmove`, `bzero`, their
  /// builtins, `fg_MemClear`, `fg_MemCopy`, `fg_MemMove`.
  Writes,
  /// Ends it whole: `std::destroy_at`, and making it again where it is,
  /// `std::construct_at` and placement `new`.
  Ends
};

/// What a call of \p Callee does with what its first argument designates
/// (EPlacement, by the callee's name).
EPlacement placementOfCallee(const FunctionDecl *Callee);

/// Whether a call of \p Callee gives back what it is given, only looking at
/// it (its result is its argument, followed through the call): a move or a
/// forward (MoveOrForwardFunctions), a library function clang knows to give
/// back its first argument unread (`__builtin_launder`,
/// `__builtin_assume_aligned`), `std::launder`, `std::to_address`,
/// `std::assume_aligned`. For the phase rows: no hand-out to its parameter.
bool givesBackGiven(const FunctionDecl *Callee);
/// Whether \p Callee is a function of MoveFunctions or ForwardFunctions,
/// each entry matched as written (isNamedAs: a qualified entry names that
/// function, a bare one any function of that name).
/// Whether \p Callee, a function written outside the project, runs the
/// callable it is given at parameter \p iParameter before it returns and
/// keeps none: an entry of InPlaceCallees (`::std::apply`, `::std::invoke`,
/// `::std::visit`, `::std::for_each=2`), each as written (isNamedAs).
bool listedInPlaceCallee(const FunctionDecl *Callee, unsigned iParameter);

/// Whether \p Maker, a function or the `operator /` of a class, makes a scope
/// exit of the closure it is given, which it doesn't run itself: it, or its
/// class, is one of ScopeExitHelpers by its whole qualified name.
bool listedScopeExit(const FunctionDecl *Maker);
bool listedMoveOrForward(const FunctionDecl *Callee);

/// What an owner of OwnerTypes, of \p Record's type, owns, like `CState` of
/// `TCSharedPointer<CState>`: replacing or releasing it destroys that. Of a
/// `shared` or `unique` owner, what it points to (ownedPointee). Null of any
/// other class: what an object holds is its by-value members, whatever its
/// destructor does, so `TCAutoClearPtr<CState>` owns no `CState`.
QualType ownedType(const CXXRecordDecl *Record);
/// Of an owner of OwnerTypes that owns (shared or unique, ownedType): when
/// \p Callee is one of its accesses, a const member function that takes
/// nothing and returns a reference or a pointer to the type it owns
/// (`operator->`, `operator*`, `f_Get()`, by its declaration, not its name),
/// that type; else null.
QualType ownerAccessOf(const FunctionDecl *Callee);
/// Of an owner of OwnerTypes of the `pointer` kind (PointerOwnerTypes, the
/// phase rows' only): when \p Callee is one of its accesses (named as
/// ownerAccessOf's are, const, taking nothing, returning a reference or a
/// pointer), the type it refers to (what the reference or pointer refers to);
/// else null. It gives the object the pointer refers to, which it doesn't
/// own.
QualType referredAccessOf(const FunctionDecl *Callee);
/// Whether \p Record is an owner of OwnerTypes of the `weak` or the `pointer`
/// kind: it refers to an object without owning it (clearing or replacing it
/// ends nothing of what it refers to).
bool referringWithoutOwning(const CXXRecordDecl *Record);
/// Whether \p Record is an owner of OwnerTypes a copy of which refers to the
/// object its source refers to: of the `shared` or `weak` kind (ownerKindOf)
/// or of the `pointer` kind (PointerOwnerTypes); and the type it refers to,
/// its class template's first type argument, into \p Referred (null: none).
bool referringOwner(const CXXRecordDecl *Record, QualType *Referred = nullptr);

/// The members that \p Holds is true of that an object of \p Type holds,
/// also in the objects it holds by value or owns through an owning pointer
/// (ownedType) that isn't to an actor, and its bases: what replacing or
/// moving the object as a whole changes. The holders of the phase rule.
/// \p Empty, when given: classes known to hold none (with the same \p Holds),
/// whose objects the walk doesn't enter; a walk that finds none adds every
/// class it entered (what they hold is closed under the walk).
void heldFields(QualType Type,
                llvm::function_ref<bool(const FieldDecl *)> Holds,
                llvm::SmallVectorImpl<const FieldDecl *> &Held,
                llvm::DenseSet<const CXXRecordDecl *> *Empty = nullptr);

/// Whether \p Call is of a function of the standard library that calls
/// nothing it is given (not `std::invoke`, `std::apply`, `std::bind`,
/// `std::visit`, `std::async` and the like, nor one given a function, a
/// function pointer or a class with a call operator): an iterator given to
/// it, `std::distance`, can't remove there.
bool standardCallsNothing(const CallExpr *Call);

/// The types the template instantiations \p Owner's code is in are made
/// with (its function's and enclosing classes' template type arguments), and
/// what they are made from (their pointees, elements, own arguments).
void instantiationTypes(const Decl *Owner,
                        llvm::SmallPtrSetImpl<const clang::Type *> &Out);

/// THE ONE PREDICATE OF GENERIC CODE: whether \p Function's parameter \p Index
/// (~0u: its object) is how generic code is given a holder of class \p Holder:
/// the parameter's declared type in the template's pattern (a function
/// template's, a class template's member's, a generic lambda's) depends on
/// the template's parameters, its type here is made of \p Holder (the type, what
/// it points or refers to, its elements, its template arguments: `T &`,
/// `T *`, `TCVector<T> &`, the object of `TCMyOptional<T>`), and \p Function is
/// not a member function of an actor's class or of \p Holder's own class (or a
/// related one), nor a closure written in one. Both sides read it: a change
/// in such code of what is rooted at that parameter (reached along the
/// type's own structure, dependentMember) is exempt there, and a call of it
/// given a changeable view of the holder by that parameter is a hand-out at
/// the call.
bool genericParameter(const FunctionDecl *Function, unsigned Index,
                      const CXXRecordDecl *Holder, const ASTContext &Context);

/// Whether \p Function is the call operator of a closure (or of a closure
/// written in one) written in an instantiation of a template whose template
/// arguments (the enclosing functions' and classes', at any depth,
/// instantiationTypes) are made of \p Holder, and is not the own code of
/// \p Holder's class or of an actor (genericParameter's exclusion): such a
/// closure is generic code of the holder as its enclosing instantiation is
/// (T14), whatever it captures; what it does to the holder is judged at the
/// user's call of the template.
bool closureInGenericInstantiation(const FunctionDecl *Function,
                                   const CXXRecordDecl *Holder,
                                   const ASTContext &Context);

/// Whether \p Field is a member of a class template's specialization that the
/// pattern declares with a type depending on its parameters: a pointer
/// stored there is part of the structure generic code is given.
bool dependentMember(const FieldDecl *Field);

/// The holder classes of an object of \p Type: its class, and the classes that
/// declare the members heldFields gives of it that \p Holds is true of (each
/// once): what genericParameter is asked of.
void holderClasses(QualType Type,
                   llvm::function_ref<bool(const FieldDecl *)> Holds,
                   llvm::SmallVectorImpl<const CXXRecordDecl *> &Out);

/// The names of the member functions that replace or end what a holder
/// holds (`mp_pState.f_Clear()`, `f_Detach()` of an owning pointer,
/// `mp_State.f_CreateNew()` of a `TCOptional<CState>`): the check's matcher
/// of a holder of a phase flag replaced and replacesHeld read them.
llvm::ArrayRef<llvm::StringRef> holderReplacingNames();

/// Whether \p Method, called on an object of \p Record, replaces or ends what
/// the object holds (actor-phase.rst: "A non-const member function of a
/// holder without a body is a change at the call"): a function of
/// holderReplacingNames of an owner of OwnerTypes, or of any record one that
/// isn't const and has no body here.
/// With \p bAnyName (a debug option, the phase rows only): of any record, any
/// member function that isn't const and has no body here, whatever its name.
bool replacesHeld(const CXXMethodDecl *Method, const CXXRecordDecl *Record,
                  bool bAnyName = false);

/// Whether the address of the data member \p Field (a pointer, of the fresh-key
/// credit's identity through it) is taken anywhere in its translation unit
/// other than for a direct load or store:
/// any use of the member named (a member access or, forming a pointer to it,
/// its qualified name) but THE CLOSED LIST of uses in place, a load, a store
/// (an assignment's left side, `++` / `--`), a member access or member
/// operator call on it, a discarded value: `&Field` (also in a default member
/// initializer, `CState **mp_ppCur = &mp_pCur;`), a reference bound to it, a
/// structured binding, a pointer to the member formed, `std::addressof`, an
/// argument for a reference parameter, a returned glvalue all take it. A
/// per-unit fact, made once.
bool memberAddressTaken(const FieldDecl *Field);

/// Whether \p Function's body (with the bodies of the functions it calls
/// directly, and the closures written in them) stores into the data member
/// \p Field of any object: an assignment to it, `++` / `--` of it
/// (a write of a pointer member through
/// an alias of its object, `m_pApp->mp_pCur = ...`).
bool writesField(const FunctionDecl *Function, const FieldDecl *Field);

/// Whether an object reached through \p Type (a pointer or reference to it,
/// or the object itself: its members and bases, and through their pointers
/// and references at any depth) can hold the address of an object of type
/// \p Pointee: a `Pointee *`, a reference to one, or a `void *`.
bool mayHoldAddressOf(QualType Type, QualType Pointee);

/// Whether \p Record is an actor (`CActor` or a class derived from it), not
/// only an actor's pimpl struct (`CActorInternal`), each class once.
bool derivesFromActorClass(const CXXRecordDecl *Record);

/// (The coordinator's D3 decision, 2026-12-13) The listed container (a class
/// of NodeStableContainers or a buffer owner, isListedContainer) whose own
/// code \p Class is, or null: a class nested in it; the class a function of
/// it gives that the lists say makes an iterator or a view (MakesIterator,
/// MakesView) or gives an entry (entryListingOf), its node class; the class
/// any function of such a related class gives (an iterator's iterators, its
/// access's node); a base of a related class. Only classes of the
/// container's own namespace (its headers'), never a class of its template
/// arguments (the user's elements), another listed container or an actor.
/// The container is found from \p Class itself (an enclosing class, a
/// template argument) or among those registered (registerListedContainer).
const CXXRecordDecl *relatedContainerOf(const CXXRecordDecl *Class,
                                        const CListLists &Lists,
                                        const ASTContext &Context);

/// The listed container \p Class is related to among those already known
/// (relatedContainerOf's answers, the registered containers'), or null.
const CXXRecordDecl *relatedContainerKnown(const CXXRecordDecl *Class,
                                           const ASTContext &Context);

/// Makes the classes related to every listed container of the unit known
/// (each class template once, by its own declarations), once per unit: what
/// is related doesn't depend on the order of the questions.
void registerAllListedContainers(const CListLists &Lists,
                                 const ASTContext &Context);

/// Makes the classes related to the listed container \p Type (stripped of
/// references, pointers and arrays) known to relatedContainerOf.
void registerListedContainer(QualType Type, const CListLists &Lists,
                             const ASTContext &Context);

} // namespace clang::tidy::malterlib

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_LISTEFFECTS_H
