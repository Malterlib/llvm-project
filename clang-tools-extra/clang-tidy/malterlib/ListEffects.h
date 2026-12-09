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

/// The parameter of \p Method that EntryUnlinkingMethods says is given an
/// entry it unlinks from whatever list holds it; null of any other function.
const ParmVarDecl *unlinkedParameterOf(const CXXMethodDecl *Method);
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
/// (EPlacement, by the callee's name), for the walk and the phase rows.
EPlacement placementOfCallee(const FunctionDecl *Callee);

/// Whether a call of \p Callee gives back what it is given, only looking at
/// it (its result is its argument, followed through the call): a move or a
/// forward (MoveOrForwardFunctions), a library function clang knows to give
/// back its first argument unread (`__builtin_launder`,
/// `__builtin_assume_aligned`), `std::launder`, `std::to_address`,
/// `std::assume_aligned`. For the phase rows: no hand-out to its parameter.
bool givesBackGiven(const FunctionDecl *Callee);

/// What an owner of OwnerTypes, of \p Record's type, owns, like `CState` of
/// `TCSharedPointer<CState>`: replacing or releasing it destroys that. Of a
/// `shared` or `unique` owner, what it points to (ownedPointee). Null of any
/// other class: what an object holds is its by-value members, whatever its
/// destructor does, so `TCAutoClearPtr<CState>` owns no `CState`.
QualType ownedType(const CXXRecordDecl *Record);

/// The members that \p Holds is true of that an object of \p Type holds,
/// also in the objects it holds by value or owns through an owning pointer
/// (ownedType) that isn't to an actor, and its bases: what replacing or
/// moving the object as a whole changes. The holders of the phase rule, one
/// definition for its walk and its rows.
void heldFields(QualType Type,
                llvm::function_ref<bool(const FieldDecl *)> Holds,
                llvm::SmallVectorImpl<const FieldDecl *> &Held);

/// Whether \p Record is an actor (`CActor` or a class derived from it), not
/// only an actor's pimpl struct (`CActorInternal`), each class once.
bool derivesFromActorClass(const CXXRecordDecl *Record);

} // namespace clang::tidy::malterlib

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_LISTEFFECTS_H
