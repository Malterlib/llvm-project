//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// The closed list of what a call does to a listed container (EListEffect),
// apart from listEffectOf (ListEffects.h), which decides it: the lowering
// records it on its instructions (CInstruction::ListEffects) for the phase
// rule's rows, without the walk's headers.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_LISTEFFECTKIND_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_LISTEFFECTKIND_H

namespace clang::tidy::malterlib {

/// What a call does to a listed container (NodeStableContainers, or a buffer
/// owner of OwnerTypes) it is called on or given, or to a view or an iterator
/// of one, by the configuration's lists and the callee's declaration
/// (actor-phase.rst, "What a listed container's function does"): the one
/// closed list the phase rule's walk asks (listEffectOf). Each value is the
/// first that applies, in this order of precedence for the object of a call
/// on the collection; a view and an iterator have their own orders.
/// What \p Use's operand is to the collection.
enum class EListReceiver {
  /// The collection itself (also through an alias of it).
  Collection,
  /// A view of it (an object made by a view-making function).
  View,
  /// An iterator of it.
  Iterator,
};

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

/// Whether, of a call on a listed container itself with the list effect
/// \p Effect, the lists decide if its result is an entry (Assignment 68, A6):
/// of a lookup, a const function or a harmless one, a reference, pointer or
/// iterator it gives is an entry when the entry lists (or IteratorMethods, a
/// buffer owner's element access) say so, and otherwise a view of the
/// collection's representation. Every other effect decides its result by its
/// own row. One definition for givesEntry and the solver.
inline bool listsDecideEntry(EListEffect Effect) {
  switch (Effect) {
  case EListEffect::Lookup:
  case EListEffect::ConstObject:
  case EListEffect::Harmless:
    return true;
  case EListEffect::Consumes:
  case EListEffect::MovesElements:
  case EListEffect::Removes:
  case EListEffect::Adds:
  case EListEffect::MakesValue:
  case EListEffect::MakesIterator:
  case EListEffect::IsCollection:
  case EListEffect::MakesView:
  case EListEffect::GivesUnfollowed:
  case EListEffect::Virtual:
  case EListEffect::GivenCallable:
  case EListEffect::NotListed:
  case EListEffect::ElementAccess:
  case EListEffect::UnlinksEntry:
  case EListEffect::Copies:
    return false;
  }
  return false;
}

/// The name of \p Effect, as the lowering's dump prints it.
inline const char *listEffectName(EListEffect Effect) {
  switch (Effect) {
  case EListEffect::Consumes:
    return "consumes";
  case EListEffect::ConstObject:
    return "const";
  case EListEffect::MovesElements:
    return "moves-elements";
  case EListEffect::Removes:
    return "removes";
  case EListEffect::Lookup:
    return "lookup";
  case EListEffect::Adds:
    return "adds";
  case EListEffect::MakesValue:
    return "makes-value";
  case EListEffect::MakesIterator:
    return "makes-iterator";
  case EListEffect::IsCollection:
    return "is-collection";
  case EListEffect::MakesView:
    return "makes-view";
  case EListEffect::GivesUnfollowed:
    return "gives-unfollowed";
  case EListEffect::Virtual:
    return "virtual";
  case EListEffect::GivenCallable:
    return "given-callable";
  case EListEffect::NotListed:
    return "not-listed";
  case EListEffect::ElementAccess:
    return "element-access";
  case EListEffect::Harmless:
    return "harmless";
  case EListEffect::UnlinksEntry:
    return "unlinks-entry";
  case EListEffect::Copies:
    return "copies";
  }
  return "";
}

} // namespace clang::tidy::malterlib

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_LISTEFFECTKIND_H
