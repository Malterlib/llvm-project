//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_ASYNCDESTROYCHECK_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_ASYNCDESTROYCHECK_H

#include "CoroutineUtils.h"
#include "MalterlibCheck.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "NamingUtils.h"

namespace clang::tidy::malterlib {

/// Checks the uses of `fg_AsyncDestroy`: its awaiter is `co_await`ed, the
/// result is kept in a named variable that is not moved elsewhere, its cleanup
/// function uses the references it captures only before its first suspension,
/// and coroutines tear down actors and functors with it instead of with
/// `g_OnScopeExit`.
///
/// For the user-facing documentation see:
/// https://clang.llvm.org/extra/clang-tidy/checks/malterlib/async-destroy.html
class AsyncDestroyCheck : public MalterlibCheck {
public:
  AsyncDestroyCheck(StringRef Name, ClangTidyContext *Context)
      : MalterlibCheck(Name, Context) {}
  bool isLanguageVersionSupported(const LangOptions &LangOpts) const override {
    return LangOpts.CPlusPlus20;
  }
  void registerMatchers(ast_matchers::MatchFinder *Finder) override;
  void check(const ast_matchers::MatchFinder::MatchResult &Result) override;
  void onStartOfTranslationUnit() override {
    Repeated.invalidate();
    Indices.clear();
    ReportedResults.clear();
  }

  /// Of the cleanup lambda written in a return of a function declared
  /// `DMibReturnsAsyncDestroy`, what its captures designate of that
  /// function's frame (wrapperCaptures).
  struct CWrapperCaptures {
    const FunctionDecl *Function = nullptr;
    /// The captured variables that designate a parameter declared
    /// `DMibReadAtScopeEnd`, by reference or by a copied address, with it.
    llvm::DenseMap<const ValueDecl *, const ParmVarDecl *> Read;
    /// The captured variables that designate the rest of the function's
    /// frame, reported at the capture.
    llvm::SmallPtrSet<const ValueDecl *, 2> Frame;
  };
  std::optional<TraversalKind> getCheckTraversalKind() const override {
    return TK_AsIs;
  }

private:
  void checkAsyncDestroy(const CallExpr *Call, ASTContext &Context);
  /// Checks the cleanup \p Cleanup given to the function named \p Name by the
  /// body of \p Function, its call operator or what that is instantiated as.
  /// \p Wrapper, of a cleanup written in a return of a function declared
  /// `DMibReturnsAsyncDestroy`, what its captures designate of it.
  void checkCleanup(const LambdaExpr *Cleanup, const FunctionDecl *Function,
                    StringRef Name, ASTContext &Context,
                    const CWrapperCaptures *Wrapper = nullptr);
  /// The misuses of the annotations of an async destroy on \p Function and
  /// its parameters, at the declaration; and of a definition declared so,
  /// what its returns give (verifyAsyncDestroyBody).
  void judgeAsyncDestroyDeclaration(const FunctionDecl *Function,
                                    ASTContext &Context);
  void verifyAsyncDestroyBody(const FunctionDecl *Function,
                              ASTContext &Context);
  /// Whether \p Value, returned by \p Function declared so, is what a
  /// function declared so gives, reporting what its arguments break.
  bool verifyReturned(const Expr *Value, const FunctionDecl *Function,
                      const CAsyncDestroyFunction &Declared,
                      ASTContext &Context, int Depth = 0);
  /// The captures of the cleanup lambda \p Cleanup written in a return of
  /// \p Function, declared so: those that designate the rest of its frame
  /// reported, and those that copy its cleanup called before the lambda
  /// first suspends.
  void verifyCleanupLambda(const LambdaExpr *Cleanup,
                           const FunctionDecl *Function,
                           const CAsyncDestroyFunction &Declared,
                           ASTContext &Context);
  /// The arguments of the parameters declared `DMibReadAtScopeEnd` of \p Call,
  /// whose guard \p Function makes: each a local of it.
  void checkHeldArguments(const CallExpr *Call,
                          const CAsyncDestroyFunction &Destroy,
                          const FunctionDecl *Function, ASTContext &Context);
  /// The locals the guard \p Guard of \p Call reads when its scope ends,
  /// replaced while it lives.
  void checkReplacements(const CallExpr *Call,
                         const CAsyncDestroyFunction &Destroy,
                         const FunctionDecl *Function, const VarDecl *Guard,
                         llvm::ArrayRef<const VarDecl *> Aliases,
                         ASTContext &Context);
  void checkScopeExit(const Expr *Divide, const Expr *Left, const Expr *Right,
                      ASTContext &Context);
  /// The nodes checked before in the translation unit.
  CRepeatedMatches Repeated;
  /// What a function has that the results in it are looked up in, made once
  /// for it however many results it has: its local references and pointers,
  /// and the variables it names.
  struct CFunctionIndex {
    llvm::SmallVector<const VarDecl *, 8> References;
    llvm::SmallVector<const VarDecl *, 8> Pointers;
    llvm::DenseSet<const ValueDecl *> Named;
  };
  const CFunctionIndex &indexOf(const FunctionDecl *Function);
  llvm::DenseMap<const FunctionDecl *, CFunctionIndex> Indices;
  /// The written declarations whose result was reported as one that can't be
  /// awaited for a guard, by one of their instantiations, reported once.
  llvm::DenseSet<const Decl *> ReportedResults;
};

} // namespace clang::tidy::malterlib

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_ASYNCDESTROYCHECK_H
