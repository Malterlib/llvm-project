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
/// or a module, and a range into storage that loading can reallocate, rehash
/// or relink would dangle: a template's specializations (a FoldingSetVector),
/// lookup results (a StoredDeclsList's nodes, which a loaded declaration of
/// the same name can replace), the methods a method overrides (a vector in
/// the ASTContext's DenseMap, which a loaded override rehashes). The unit's
/// types (ASTContext::getTypes(), a SmallVector) are walked by index, the size
/// read each turn. A chain of declarations (a declaration context's decls()
/// and the ranges built on it, friends(), redecls()) and a declaration's
/// attributes are walked as they are: appending doesn't invalidate the walk,
/// and nothing adds an attribute to a declaration once it is loaded. Copied
/// element by element: a filtering iterator can't be measured with
/// std::distance.
template <typename tf_CRange> auto snapshotOf(tf_CRange &&Range) {
  llvm::SmallVector<llvm::ValueTypeFromRangeType<tf_CRange>> Result;
  for (auto &&Each : Range)
    Result.push_back(Each);
  return Result;
}

} // namespace clang::tidy::malterlib

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_ASTSNAPSHOT_H
