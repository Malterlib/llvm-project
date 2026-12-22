//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_LOCALHOLDER_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_LOCALHOLDER_H

#include "clang/AST/ASTContext.h"
#include "clang/AST/Decl.h"
#include "clang/AST/Expr.h"

namespace clang::tidy::malterlib {

/// What holderStaysLocal asks of a local object.
enum class EHolds {
  /// A closure or a view it was given to keep: whether that stays in it, by
  /// everything that is done with it, a part of it, or another name of it.
  Kept,
  /// The ownership of what it owns, a shared owner: whether no other owner
  /// is made of it by what is done with it or another name of it.
  Ownership,
};

/// Whether what the local \p Holder holds stays in it, so that it ends with
/// its scope. Every name of it is followed through what is done with it, and
/// each other name of it (a reference, a pointer, a structured binding) in
/// turn: what is returned, thrown, copied or moved out of it (itself, a member,
/// an element, what a call gives of it by its declaration), assigned to what
/// isn't a local that ends no later, kept by a call, or exchanged with what a
/// call is given besides it, leaves. So does the holder given to a call that
/// doesn't declare what it does with it: by a changeable reference or pointer,
/// or to const, where what it holds can be copied out. What can't be told
/// leaves: the uses that keep it local are listed (CHolderWalk::EGiven, stays).
/// \p Since, when given, is what it is given to keep, where it is written: a
/// use of the holder that isn't reachable from there takes nothing of it out.
///
/// With \p CopiedInto, what is assigned to another local (in a closure too)
/// stays also when that one ends later: the walk goes on through its names, and
/// it is added there for the caller to ask when it ends.
bool holderStaysLocal(const VarDecl *Holder, ASTContext &Context,
                      EHolds Holds = EHolds::Kept, const Expr *Since = nullptr,
                      llvm::SmallVectorImpl<const VarDecl *> *CopiedInto =
                          nullptr);

/// Whether \p Parameter refers or points to an object that isn't const and can
/// hold a closure or a view (R88): declared DMibNotGivenBack, its body is
/// verified by what is done with it, as a local holder's (usesThatLeave).
bool changeableHolder(const ParmVarDecl *Parameter, ASTContext &Context);

/// The names of the parameter \p Parameter in its function's body whose use
/// lets what it holds leave (holderStaysLocal's walk).
void usesThatLeave(const ParmVarDecl *Parameter, ASTContext &Context,
                   llvm::SmallVectorImpl<const DeclRefExpr *> &Out);

/// The local variable whose own storage \p Object is (a glvalue, or a pointer
/// to it): the variable, a member or an array element of it held by value,
/// also through a local reference, or a local pointer that is never changed,
/// to such. Null for anything else: a pointer variable isn't the object it
/// points to.
const VarDecl *localObjectOf(const Expr *Object, ASTContext &Context);

/// Whether the local \p Holder is destroyed no later than the local \p Name:
/// declared after it in the same scope, or in a scope nested in the scope of
/// Name after its declaration, or in the body of the closure Name is an init
/// capture of. What the holder keeps of Name can't be kept beyond it.
bool holderEndsBefore(const VarDecl *Holder, const ValueDecl *Name,
                      ASTContext &Context);

} // namespace clang::tidy::malterlib

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_LOCALHOLDER_H
