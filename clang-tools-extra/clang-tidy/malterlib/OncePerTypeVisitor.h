//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_ONCEPERTYPEVISITOR_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_ONCEPERTYPEVISITOR_H

#include "NamingUtils.h"
#include "StackSegments.h"
#include "clang/AST/RecursiveASTVisitor.h"
#include "llvm/ADT/DenseSet.h"

namespace clang::tidy::malterlib {

/// A RecursiveASTVisitor that goes through each statement once also where it
/// visits implicit code: of a `co_await` or `co_yield` the common expression,
/// which evaluates the operand, not the operand beside it; of a `co_return`
/// the call of `return_value` it is given to (childrenOnce). The default
/// traversal goes through the operand twice, and through nested awaits a
/// number of times exponential in their depth. Every visitor of the module
/// that visits implicit code derives from it (as a walk of `children()`
/// uses childrenOnce).
template <typename Derived>
class TCVisitOnce : public RecursiveASTVisitor<Derived> {
  using CBase = RecursiveASTVisitor<Derived>;

public:
  using typename CBase::DataRecursionQueue;
  bool TraverseCoawaitExpr(CoawaitExpr *S, DataRecursionQueue * = nullptr) {
    if (!this->getDerived().shouldVisitImplicitCode())
      return CBase::TraverseCoawaitExpr(S);
    return this->getDerived().WalkUpFromCoawaitExpr(S) && traverseOnce(S);
  }
  bool TraverseCoyieldExpr(CoyieldExpr *S, DataRecursionQueue * = nullptr) {
    if (!this->getDerived().shouldVisitImplicitCode())
      return CBase::TraverseCoyieldExpr(S);
    return this->getDerived().WalkUpFromCoyieldExpr(S) && traverseOnce(S);
  }
  bool TraverseCoreturnStmt(CoreturnStmt *S, DataRecursionQueue * = nullptr) {
    if (!this->getDerived().shouldVisitImplicitCode())
      return CBase::TraverseCoreturnStmt(S);
    return this->getDerived().WalkUpFromCoreturnStmt(S) && traverseOnce(S);
  }

private:
  bool traverseOnce(Stmt *S) {
    for (const Stmt *Child : childrenOnce(S))
      if (!this->getDerived().TraverseStmt(const_cast<Stmt *>(Child)))
        return false;
    return true;
  }
};

/// A RecursiveASTVisitor that goes through each type that isn't where it is
/// written once, like the type of a local of an instantiation where it is
/// written as the template parameter, which a type that names another twice,
/// like the parameters and result of `F39 (*)(F39, F39)`, meets once for each
/// path to it, a number of times exponential in the depth of such types. What
/// is in a type is the same each time. Each statement and type on a stack
/// with room for it (withStack), as deep as the code and the types nest.
template <typename Derived>
class OncePerTypeVisitor : public TCVisitOnce<Derived> {
public:
  using typename RecursiveASTVisitor<Derived>::DataRecursionQueue;
  bool TraverseStmt(Stmt *S, DataRecursionQueue *Queue = nullptr) {
    return withStack(
        [&] { return RecursiveASTVisitor<Derived>::TraverseStmt(S, Queue); });
  }

  bool TraverseType(QualType T, bool TraverseQualifier = true) {
    if (!T.isNull() && !TraversedTypes.insert(T.getAsOpaquePtr()).second)
      return true;
    return withStack([&] {
      return RecursiveASTVisitor<Derived>::TraverseType(T, TraverseQualifier);
    });
  }

  /// Forgets the types gone through, for a visitor that is used again.
  void clearTraversedTypes() { TraversedTypes.clear(); }

private:
  llvm::DenseSet<const void *> TraversedTypes;
};

} // namespace clang::tidy::malterlib

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_ONCEPERTYPEVISITOR_H
