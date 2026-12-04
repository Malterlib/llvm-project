//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_COROUTINELAMBDACALLCHECK_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_COROUTINELAMBDACALLCHECK_H

#include "MalterlibCheck.h"
#include "CoroutineUtils.h"
#include "FlowEngine.h"
#include "FlowEntry.h"
#include "NamingUtils.h"

namespace clang::tidy::malterlib {

/// Finds lambda coroutines that use their captures after a suspension and are
/// called directly, or whose closures are given to something that can call
/// them directly. The closure object of a direct call is often a temporary,
/// whose captures dangle after the first suspension, so these lambdas are run
/// through `fg_CallSafe`, `g_Dispatch`, `self /` or an actor functor.
///
/// For the user-facing documentation see:
/// https://clang.llvm.org/extra/clang-tidy/checks/malterlib/coroutine-lambda-call.html
class CoroutineLambdaCallCheck : public MalterlibCheck {
public:
  CoroutineLambdaCallCheck(StringRef Name, ClangTidyContext *Context);
  void storeCheckOptions(ClangTidyOptions::OptionMap &Opts) override;
  bool isLanguageVersionSupported(const LangOptions &LangOpts) const override {
    return LangOpts.CPlusPlus20;
  }
  void registerMatchers(ast_matchers::MatchFinder *Finder) override;
  void check(const ast_matchers::MatchFinder::MatchResult &Result) override;
  void onStartOfTranslationUnit() override {
    Instantiations.invalidate();
    Repeated.invalidate();
    OldKeeps.clear();
    Unit = nullptr;
  }
  void onEndOfTranslationUnit() override;
  std::optional<TraversalKind> getCheckTraversalKind() const override {
    return TK_AsIs;
  }

private:
  /// Reports \p Message at \p Loc, with \p Arguments, of a capture used at
  /// \p Use after a suspension or kept past one: through the one emitter
  /// (reportLifetime) where Rule K was asked of it, \p Found; else, of what
  /// the result keeps, as it is.
  void reportCaptureUse(
      const Stmt *Use, const CLifetimeUse &Found, SourceLocation Loc,
      StringRef Message,
      llvm::function_ref<void(const MalterlibDiagnostic &)> Arguments,
      ASTContext &Context);

  const std::vector<StringRef> SafeCallees;
  /// The futures an await of a kept callable's result may wait for,
  /// FutureTypes (DMibKeepsGivenFunction, C2).
  const std::string FutureTypes;
  llvm::SmallVector<StringRef, 4> FutureTypeList;
  /// Which engine verifies the bodies of what is declared
  /// `DMibKeepsGivenFunction` (the option `Engine`: `old`, `new` or `both`,
  /// when given; otherwise the new engine's when the option `NewEngineRules`
  /// names it, CEngineSelection; CONTRACTS.md §2.6). The misuses are reported
  /// by both alike.
  const std::string EngineOption;
  const std::string NewEngineRules;
  const flow::CEngineSelection Engines;
  /// The new engine's debug mode (the option `DebugExclusions`: `engine`,
  /// `count` or `list`), as malterlib-actor-phase's (LOWERING.md §14).
  const std::string DebugExclusions;
  /// The lists the verification reads: the SafeCallees names that vouch (on
  /// the shared list and this check's own), the shared list, FutureTypes.
  CKeepsOptions keepsOptions(llvm::SmallVectorImpl<StringRef> &Safe);
  /// Of `both`, the old engine's findings, compared with the new engine's at
  /// the end of the translation unit.
  std::vector<CEngineFinding> OldKeeps;
  ASTContext *Unit = nullptr;
  /// The new engine of the translation unit, under the option.
  void runNewEngine(ASTContext &Context);
  InstantiationIndex &Instantiations = sharedInstantiationIndex();
  /// The nodes checked before in the translation unit.
  CRepeatedMatches Repeated;
};

} // namespace clang::tidy::malterlib

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_COROUTINELAMBDACALLCHECK_H
