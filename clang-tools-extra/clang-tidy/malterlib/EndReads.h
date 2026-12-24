//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_ENDREADS_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_ENDREADS_H

#include "clang/AST/ASTContext.h"
#include "clang/AST/DeclCXX.h"
#include "clang/AST/Expr.h"
#include "llvm/ADT/SmallVector.h"

namespace clang::tidy::malterlib {

/// A use of the object, or of a part of it, by which its destructor can read
/// what the object only refers to.
struct CEndRead {
  const Expr *At = nullptr;
  /// The member; null of the object itself, and of an address that is made.
  const NamedDecl *Member = nullptr;
  /// The member can hold an address without being a pointer (bytes, or in a
  /// union with one): it may only be given another value.
  bool bOnlyWritten = false;
  /// An address is made of what isn't one: a number, or its storage.
  bool bMadeAddress = false;
};

/// The uses in the body of \p Destructor, a definition declared
/// `DMibEndReadsNothing`, that can read through a pointer, a reference or a
/// view of the object. Everything done with the object is one but a closed
/// list: its address compared, a pointer member that is tested, compared or
/// given another value, bytes and the members of a union with what can refer
/// that are given another value, and a member that can refer to nothing. What
/// can refer is what the rule of the ends takes to hold a view (canHoldView);
/// a number doesn't, so a number made a pointer is one, wherever it is from.
void readsAtEnd(const CXXDestructorDecl *Destructor, const ASTContext &Context,
                llvm::SmallVectorImpl<CEndRead> &Reads);

} // namespace clang::tidy::malterlib

#endif
