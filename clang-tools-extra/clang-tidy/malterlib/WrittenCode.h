//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_WRITTENCODE_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_WRITTENCODE_H

#include "clang/AST/ASTContext.h"
#include "clang/AST/DeclCXX.h"
#include "clang/AST/Expr.h"
#include "llvm/ADT/STLFunctionalExtras.h"

namespace clang::tidy::malterlib {

/// What is asked of a construction after the removal of what the member
/// \p Pointer points to: a pointer that mustn't be read any more.
struct CReadPointer {
  const FieldDecl *Pointer = nullptr;
  /// Whether an object of a class can hold it.
  llvm::function_ref<bool(const CXXRecordDecl *)> fHolds;
};

/// Whether a construction by \p Constructor runs no written code (R148): a
/// trivial one, or one the compiler makes of which every initializer of a base
/// or a member, written there or not, runs none. With \p pUnread also whether
/// none of them, all the way down, can read that pointer: they load only what
/// has its storage in a variable or a member that isn't it, or is a number, and
/// copy no object that can hold it. (What the construction itself is given isn't
/// asked.)
bool runsNoWrittenCode(const CXXConstructorDecl *Constructor,
                       ASTContext &Context,
                       const CReadPointer *pUnread = nullptr);

/// The same of evaluating \p E, what something is initialized with: with the
/// elements a list leaves out, the ends of the temporaries made there, and the
/// defaults used.
bool runsNoWrittenCode(const Expr *E, ASTContext &Context,
                       const CReadPointer *pUnread = nullptr);

} // namespace clang::tidy::malterlib

#endif
