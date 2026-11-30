//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWVERIFY_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWVERIFY_H

#include "FlowIR.h"
#include "clang/AST/ASTContext.h"
#include "llvm/ADT/StringMap.h"

namespace clang::tidy::malterlib::flow {

/// What the verifier of the IR found (LOWERING.md §12): of each kind of
/// violation, how many and where the first few are.
struct CVerifyStats {
  unsigned Roots = 0;
  unsigned Objects = 0;
  unsigned Throwing = 0;
  /// The uses of frame objects checked (use while alive), the landings
  /// checked (their `unwound` set).
  unsigned Uses = 0;
  unsigned Landings = 0;
  /// The ends of locals on normal ways checked against their scopes.
  unsigned EndPoints = 0;
  llvm::StringMap<unsigned> Violations;
  llvm::StringMap<std::vector<std::pair<SourceLocation, std::string>>> Examples;
  void add(llvm::StringRef Kind, SourceLocation At, std::string What = {});
  void merge(const CVerifyStats &Other);
};

/// Checks \p IR mechanically: every instruction that can throw (by its
/// callee's declaration) ends its block with an exceptional edge; every
/// object made (`decl`) ends exactly once on every path (an end "if made"
/// counting where it may not have been), is destroyed before it ends when its
/// type has a destructor, and isn't made again while alive. \p bExceptions:
/// whether the translation unit has exceptions.
void verifyIR(const CFunctionIR &IR, ASTContext &Context, bool bExceptions,
              CVerifyStats &Stats);

} // namespace clang::tidy::malterlib::flow

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWVERIFY_H
