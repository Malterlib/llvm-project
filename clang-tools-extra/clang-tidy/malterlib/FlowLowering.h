//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWLOWERING_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWLOWERING_H

#include "FlowIR.h"
#include "clang/AST/ASTContext.h"
#include "clang/AST/DeclObjC.h"
#include "clang/AST/ExprCXX.h"
#include "llvm/ADT/StringMap.h"
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace clang::tidy::malterlib::flow {

/// One root of the lowering (LOWERING.md §8): a function definition, the
/// call operator of a lambda that leaves, or the initializer of a variable
/// of static storage duration.
struct CRoot {
  ERootKind Kind = ERootKind::Function;
  const FunctionDecl *Function = nullptr;
  const LambdaExpr *Lambda = nullptr;
  const VarDecl *Variable = nullptr;
  /// Of a default argument, its parameter; of a default member initializer,
  /// its member; of either, the expression (a use's, which every use of one
  /// default shares).
  const ParmVarDecl *Parameter = nullptr;
  const FieldDecl *Field = nullptr;
  const Expr *Default = nullptr;
  /// Of a block, the block.
  const BlockExpr *Block = nullptr;
  /// Of an Objective-C method, the method.
  const ObjCMethodDecl *Method = nullptr;
};

/// What the lowerings of a translation unit counted (LOWERING.md §10).
struct CLoweringStats {
  /// Of each class of statement, how many were lowered to `unknown`.
  llvm::StringMap<unsigned> Unknown;
  /// Of each class of statement, how many had to be lowered on demand,
  /// because no CFG element evaluated them in their context.
  llvm::StringMap<unsigned> OnDemand;
  /// Of each class, an example of each counted above: where it is.
  llvm::StringMap<SourceLocation> Example;
  unsigned Roots = 0;
  unsigned Failed = 0;
  /// The roots that failed, where they are.
  std::vector<SourceLocation> FailedAt;
  /// The suspensions in the initialization of an aggregate, a closure or an
  /// array with a part of a class built before them, which their destroy
  /// ways don't end (LOWERING.md §5.6); of those, the ones with such a part
  /// with a destructor that isn't trivial; where the first few are.
  unsigned SuspensionsInParts = 0;
  unsigned SuspensionsInPartsWithDestructor = 0;
  std::vector<SourceLocation> SuspensionsInPartsAt;
};

/// Every root in the translation unit of \p Context, each once, in the
/// order they are found.
std::vector<CRoot> rootsOf(ASTContext &Context,
                           std::map<std::string, unsigned> *Skipped = nullptr);

/// Whether \p Lambda is called where it is written: not generic, not a
/// coroutine, and its closure is only the object of a call of its call
/// operator (LOWERING.md §6). Its body is then lowered in the function that
/// calls it, not as a root.
bool isCalledInPlace(const LambdaExpr *Lambda, ASTContext &Context);

/// Whether the default member initializer of \p Field is PLAIN: its root
/// mentions `This` only as the destination of its final store, or in loads
/// (CONTRACTS.md §1.C.3, C2).
bool plainDefaultMemberInitializer(const FieldDecl *Field, ASTContext &Context);
/// Whether every default member initializer of \p Class is plain.
bool everyDefaultMemberInitializerPlain(const CXXRecordDecl *Class,
                                        ASTContext &Context);

/// The IR of \p Root; null when no CFG can be built of it (counted in \p
/// Stats as failed).
std::unique_ptr<CFunctionIR> lowerRoot(const CRoot &Root, ASTContext &Context,
                                       CLoweringStats &Stats);

} // namespace clang::tidy::malterlib::flow

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWLOWERING_H
