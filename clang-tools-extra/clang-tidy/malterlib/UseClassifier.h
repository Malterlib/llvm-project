//===--- UseClassifier.h - clang-tidy ---------------------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_USECLASSIFIER_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_USECLASSIFIER_H

#include "clang/AST/Expr.h"
#include "clang/AST/ExprCXX.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/SmallVector.h"
#include <memory>
#include <optional>

namespace clang::tidy::malterlib {

/// Whether what \p Type designates, an object or an array, is const.
bool isConstData(QualType Type, const ASTContext &Context);

/// Whether what a value of \p Type leads to is const: of a pointer what it
/// points to, of an iterator what each of its `operator*` gives.
bool leadsToConstData(QualType Type, const ASTContext &Context);

/// Whether \p Lambda is called where it is made, `[&] { ... }()`, also
/// explicitly, `[&] { ... }.operator()()`, which runs it in what makes it.
bool calledInPlace(const LambdaExpr *Lambda, ASTContext &Context);

/// Whether \p Inner is \p Outer or part of it, as an operand of it.
bool isWithin(const Stmt *Inner, const Stmt *Outer, ASTContext &Context);

/// The classifier of the uses of a variable, for what can make it hold
/// something else (changedAnywhere), which the credit of
/// malterlib-coroutine-actor-reference asks: what each kind of expression and
/// statement a use is in does with it, in a view that isn't const. One for
/// each AST (useClassifier), which keeps the uses of each variable of each
/// function.
class CUseClassifier {
public:
  explicit CUseClassifier(ASTContext &Context) : Context(Context) {}

  /// What a use is followed with (fixedChange): each local, with the value it
  /// is followed for, once, and whether a proxy, view or handle that refers
  /// back into it is followed, a copy of which, or a const member function
  /// of which, can write through it.
  struct CUse {
    ASTContext &Context;
    llvm::SmallDenseSet<std::pair<const ValueDecl *, const Stmt *>, 8> Followed;
    bool Proxy = false;
  };

  /// The change that the use \p E of what is followed makes, of what it
  /// designates, or with \p Through of what it points or leads to, from what
  /// it is a part of; null when it changes nothing.
  const Stmt *changeOf(const Expr *E, bool Through, CUse &Use);
  /// Whether a use of \p Variable, other than \p Except, can make it hold
  /// something else where it runs: classified as a member that never changes
  /// is (changeOf), its own slot what is followed, with no context exempt;
  /// read, it changes nothing. A reference, bound once, and what is const
  /// never do; a variable outside a function, or of one without a body, can
  /// be changed anywhere. Told once for each variable and exception.
  bool changedAnywhere(const VarDecl *Variable, const Stmt *Except = nullptr);
  /// The references to \p Variable in the body of \p Function, also in the
  /// lambdas it makes.
  llvm::ArrayRef<const DeclRefExpr *> referencesTo(const FunctionDecl *Function,
                                                   const ValueDecl *Variable);

private:
  const Stmt *fixedChange(const Expr *E, bool Through, CUse &Use, int Depth);
  const Stmt *fixedAlias(const VarDecl *Variable, const Expr *Origin,
                         bool Through, CUse &Use, int Depth);
  const Stmt *fixedCall(const CallExpr *Call, const Expr *E, bool Through,
                        CUse &Use, int Depth);
  const Stmt *fixedParameter(QualType Parameter, const Expr *Site,
                             bool Through, CUse &Use);
  const Stmt *fixedMethod(const CallExpr *Call, const CXXMethodDecl *Method,
                          CUse &Use, int Depth);
  const Stmt *resultChange(const Expr *Result, CUse &Use, int Depth);
  const Stmt *countedChange(const Stmt *Change, CUse &Use);
  bool closureEscapes(const LambdaExpr *Lambda, ASTContext &Context);
  const LambdaExpr *capturingClosure(const DeclRefExpr *Ref,
                                     const VarDecl *Variable,
                                     ASTContext &Context, bool &ByCopy);

  ASTContext &Context;
  llvm::DenseMap<std::pair<const VarDecl *, const Stmt *>, bool> Changed;
  llvm::DenseMap<const FunctionDecl *,
                 llvm::DenseMap<const ValueDecl *,
                                llvm::SmallVector<const DeclRefExpr *, 4>>>
      References;
};

/// The classifier of the AST of \p Context (CUseClassifier), made once.
CUseClassifier &useClassifier(ASTContext &Context);

} // namespace clang::tidy::malterlib

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_USECLASSIFIER_H
