//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_TYPESUMMARYDEBUG_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_TYPESUMMARYDEBUG_H

#include "clang/AST/ASTContext.h"
#include "llvm/Support/raw_ostream.h"

namespace clang::tidy::malterlib::flow {

/// The debug modes of the type summary (SOLVER.md §10), not a part of it:
/// `types` prints the record of every type the main file names in a test
/// alias (`using TestType_<name> = T;`, and the query templates `TestHold`,
/// `TestPath`, `TestAccessors`, `TestCopies`); `types-compare` asks the type
/// summary and the older predicates of every type each root mentions and
/// prints where they disagree.
void debugTypes(ASTContext &Context, llvm::StringRef Mode,
                llvm::raw_ostream &Out);

} // namespace clang::tidy::malterlib::flow

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_TYPESUMMARYDEBUG_H
