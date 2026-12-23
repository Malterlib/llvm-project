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

namespace clang::tidy::malterlib {

/// Whether a construction by \p Constructor runs no written code (R148): a
/// trivial one, or one the compiler makes of which every initializer of a base
/// or a member, written there or not, runs none.
bool runsNoWrittenCode(const CXXConstructorDecl *Constructor,
                       ASTContext &Context);

/// The same of evaluating \p E, what something is initialized with: with the
/// elements a list leaves out, the ends of the temporaries made there, and the
/// defaults used.
bool runsNoWrittenCode(const Expr *E, ASTContext &Context);

} // namespace clang::tidy::malterlib

#endif
