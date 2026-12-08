//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_LISTEFFECTS_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_LISTEFFECTS_H

#include "NamingUtils.h"
#include "clang/AST/DeclCXX.h"
#include "clang/AST/Expr.h"
#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/StringRef.h"

namespace clang::tidy::malterlib {

/// What a call does to a listed container (NodeStableContainers, or a buffer
/// owner of OwnerTypes) it is called on or given, or to a view or an iterator
/// of one, by the configuration's lists and the callee's declaration
/// (actor-phase.rst, "What a listed container's function does"): the one
/// closed list the phase rule's walk asks (listEffectOf). Each value is the
/// first that applies, in this order of precedence for the object of a call
/// on the collection; a view and an iterator have their own orders.
enum class EListEffect {
  /// Its object given to be consumed, by the declaration and the object's own
  /// value category (consumesObject): `fg_Move(Map).f_Xor(Other)`,
  /// `f_GetIteratorDestructive() &&`.
  Consumes,
  /// A function that can't change its object (hasConstObject).
  ConstObject,
  /// Of a buffer owner that isn't node-stable, a non-const function but
  /// element access and iteration: it can move its elements.
  MovesElements,
  /// Removes entries: an assignment or another operator that isn't a lookup,
  /// an addition or a value operator; the destructor; a function whose body
  /// calls one of RemovingMethods on its object, or one RemovingMethods
  /// names (CListEffect::Key the key it is given, of a call on the
  /// collection itself).
  Removes,
  /// `operator[]` and `operator()`: lookups (and insertions) by key.
  Lookup,
  /// `+=` and `|=`: additions.
  Adds,
  /// A binary operator that makes a new value of its operands, `Map - Other`.
  MakesValue,
  /// Gives an iterator of it (IteratorMethods, a free `begin(Container)`), or
  /// on an iterator another of the same class.
  MakesIterator,
  /// Gives the collection itself, by a reference or pointer that can change
  /// it.
  IsCollection,
  /// Gives a view of it: an object that holds a reference or pointer through
  /// which it can be changed (`f_Entries()`).
  MakesView,
  /// Gives what can refer to it but isn't followed: a pointer to a view, or
  /// a reference or pointer to a part it holds by value that can change it.
  GivesUnfollowed,
  /// Virtual and not final: its overrider isn't seen.
  Virtual,
  /// Given a callable, which can do anything between or after its calls.
  GivenCallable,
  /// Called on what a pointer or reference data member of the collection
  /// refers to that isn't the collection (a node, another object): no list
  /// speaks of it.
  NotListed,
  /// Of a buffer owner, an element access function (`f_GetFirst`, `data`).
  ElementAccess,
  /// Anything else of a listed container or a view or iterator of one: the
  /// lists' trust.
  Harmless,
  /// Given, for the parameter EntryUnlinkingMethods names (CListEffect::
  /// Parameter), an entry it unlinks from whatever list holds it.
  UnlinksEntry,
  /// A constructor or assignment of a listed container given it as an lvalue
  /// for an lvalue reference: a copy.
  Copies,
};

/// What \p Use's operand is to the collection.
enum class EListReceiver {
  /// The collection itself (also through an alias of it).
  Collection,
  /// A view of it (an object made by a view-making function).
  View,
  /// An iterator of it.
  Iterator,
};

/// Which operand of the call the collection, view or iterator is.
enum class EListOperand {
  /// The object it is called on, also an explicit object, or the left
  /// operand of a member operator.
  Object,
  /// An argument, given for the parameter CListUse::iParameter (none past
  /// the parameters).
  Argument,
};

/// A call (or a member function only named) and the operand the walk is at.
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
  /// Reached through a pointer or reference data member of the collection
  /// that isn't to the collection itself.
  bool bUnfollowable = false;
};

/// The lists the walk reads, its check's options.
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
};

/// What \p Use does to the listed container, its view or its iterator: the
/// one closed list of what the configuration's lists and the callee's
/// declaration say (EListEffect), never by the walk's state.
CListEffect listEffectOf(const CListUse &Use, const CListLists &Lists,
                         const ASTContext &Context);

/// Whether \p Method's name is one of \p RemovingMethods.
bool isRemovingName(const CXXMethodDecl *Method,
                    llvm::ArrayRef<StringRef> RemovingMethods);

/// Whether \p Operator is a lookup (and insertion) of a collection:
/// `operator[]` or `operator()`.
bool isLookupOperator(OverloadedOperatorKind Operator);

/// Whether \p Type is a reference or pointer through which the collection
/// class \p Collection (or a class derived from it, or one it derives from)
/// can be changed.
bool changeableCollection(QualType Type, const CXXRecordDecl *Collection);

/// Whether an object of \p Type is a view of the collection class
/// \p Collection: it holds, in itself, the members it holds by value or its
/// bases, a reference or pointer through which the collection can be changed,
/// like the `TCMap &mp_Map` of `TCMap::CEntries`, or an iterator's pointer.
bool viewOf(QualType Type, const CXXRecordDecl *Collection);

} // namespace clang::tidy::malterlib

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_LISTEFFECTS_H
