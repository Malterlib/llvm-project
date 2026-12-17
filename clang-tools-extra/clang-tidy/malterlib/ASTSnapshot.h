//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_ASTSNAPSHOT_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_ASTSNAPSHOT_H

#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/SmallVector.h"

namespace clang::tidy::malterlib {

/// What \p Range gives, copied before a loop over it: what the loop's body
/// asks of the AST can load declarations and types from a precompiled header
/// or a module, which grows or reorders the container the range walks
/// (ASTContext::getTypes(), a template's specializations, a declaration
/// context's declarations and what walks them, lookup results, a
/// redeclaration chain, a declaration's attributes). Copied element by
/// element: a filtering iterator (specific_attr_iterator) can't be measured
/// with std::distance.
template <typename tf_CRange> auto snapshotOf(tf_CRange &&Range) {
  llvm::SmallVector<llvm::ValueTypeFromRangeType<tf_CRange>> Result;
  for (auto &&Each : Range)
    Result.push_back(Each);
  return Result;
}

} // namespace clang::tidy::malterlib

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_ASTSNAPSHOT_H
