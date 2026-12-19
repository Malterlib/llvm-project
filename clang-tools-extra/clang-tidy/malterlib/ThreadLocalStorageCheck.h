//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_THREADLOCALSTORAGECHECK_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_THREADLOCALSTORAGECHECK_H

#include "CoroutineUtils.h"
#include "FlowEntry.h"
#include "MalterlibCheck.h"
#include "NamingUtils.h"
#include "ThreadLocalUtils.h"
#include <string>

namespace clang::tidy::malterlib {

class CEffectIndex;
class CThreadLocalData;

/// Finds pointers and references to thread-local data stored where they can
/// outlive the expression that stores them: in members, globals, statics,
/// objects on the heap, lambda captures, output parameters, and returns whose
/// type isn't a pointer or a reference to a thread-local type. So thread-local
/// data is only referred to from locals and parameters, which the
/// coroutine-thread-local-reference check follows.
///
/// For the user-facing documentation see:
/// https://clang.llvm.org/extra/clang-tidy/checks/malterlib/thread-local-storage.html
class ThreadLocalStorageCheck : public MalterlibCheck {
public:
  ThreadLocalStorageCheck(StringRef Name, ClangTidyContext *Context);
  void storeCheckOptions(ClangTidyOptions::OptionMap &Opts) override;
  bool isLanguageVersionSupported(const LangOptions &LangOpts) const override {
    return LangOpts.CPlusPlus;
  }
  void registerMatchers(ast_matchers::MatchFinder *Finder) override;
  void check(const ast_matchers::MatchFinder::MatchResult &Result) override;
  void onStartOfTranslationUnit() override {
    Instantiations.invalidate();
    Repeated.invalidate();
    PatternsOf = nullptr;
    CheckedDefaults.clear();
    Unit = nullptr;
  }
  void onEndOfTranslationUnit() override;
  std::optional<TraversalKind> getCheckTraversalKind() const override {
    return TK_IgnoreUnlessSpelledInSource;
  }

private:
  /// An initializer outside a function, of what is of \p Type, stored in
  /// \p Where, which is \p Exempt when it may hold the data.
  struct CheckedInit {
    const Expr *Init;
    QualType Type;
    std::string Where;
    bool Exempt;
  };
  /// Checks \p Root, the body of \p Function, whose statements that can't
  /// run aren't, or \p Initializer outside a function, also the lambdas in
  /// it, as of \p Current, and the member initializers of a constructor.
  void checkRoot(const Stmt *Root, const FunctionDecl *Function,
                 const FunctionDecl *Current, const CThreadLocalData &Data,
                 const CheckedInit *Initializer = nullptr);
  /// A report of this check, none of a root checked (checkRoot) once a walk
  /// of what its pointers are made of ran out of work (provenanceSpent): the
  /// root is refused, reported as not analysed.
  MalterlibDiagnostic
  diag(SourceLocation Loc, StringRef Description,
       DiagnosticIDs::Level Level = DiagnosticIDs::Warning);
  /// Whether a root is being checked (checkRoot).
  bool CheckingRoot = false;
  /// Checks the initializer \p Init of a global, a static member or a
  /// default member initializer.
  void checkInitializer(const Expr *Init, QualType Type,
                        const std::string &Where, bool Exempt,
                        const CThreadLocalData &Data);
  /// Checks the default member initializer of \p Field where a constructor
  /// the compiler defines runs it, as an initializer of the member, \p
  /// Exempt when what it makes may hold the data; once for each place.
  void checkDefaultMember(const FieldDecl *Field, bool Exempt,
                          const CThreadLocalData &Data, SourceLocation At);
  /// The default member initializers checked (checkDefaultMember), and
  /// whether exempt.
  llvm::DenseSet<std::pair<const FieldDecl *, unsigned>> CheckedDefaults;
  /// The outermost location in code that isn't a template's that made the
  /// instantiation \p D is in, or \p Own.
  SourceLocation userLocation(const Decl *D, SourceLocation Own,
                              ASTContext &Context);
  /// Where to report what \p Value, given to what is of \p Type in \p In,
  /// does: of an instantiation of a template where it is thread-local data
  /// only by the template's arguments (fromPattern), where code that isn't
  /// a template's made the instantiation (userLocation); else \p Own.
  SourceLocation instantiatedAt(const Expr *Value, QualType Type,
                                const FunctionDecl *In, SourceLocation Own,
                                const CThreadLocalData &Data);
  /// The function and class templates of the translation unit of \p
  /// Context, and the members of class templates, once for it.
  llvm::ArrayRef<const Decl *> templatePatterns(ASTContext &Context);
  const ASTContext *PatternsOf = nullptr;
  std::vector<const Decl *> Patterns;
  /// With DebugEffects, builds the CFG and the effect index of \p Root, of
  /// \p Owner, and of the bodies of the lambdas in it, and with `dump`
  /// shows them: what each statement does with its operands, the events of
  /// the flow, and what the declarations hold.
  void debugFlow(const Stmt *Root, const Decl *Owner, ASTContext &Context);
  /// Reports \p Value given to \p Callee, which stores it, where \p Index
  /// tells it is evaluated (CEffectIndex::locationOf), not what is
  /// thread-local data only as an instantiation of a template is, as what
  /// \p Value is at \p Level (CThreadLocalData::reach), or by \p Type.
  void reportGiven(const Expr *Value, QualType Type,
                   const FunctionDecl *Callee, const CEffectIndex &Index,
                   const SourceManager &SM,
                   std::optional<unsigned> Level = std::nullopt);
  /// Reports \p Value, a pointer or a reference to thread-local data, given
  /// to what is of \p Type, stored in \p Where, where \p Index tells it is
  /// evaluated (CEffectIndex::locationOf).
  void reportStore(const Expr *Value, QualType Type, const Twine &Where,
                   const CEffectIndex &Index, const SourceManager &SM,
                   std::optional<unsigned> Level = std::nullopt);
  /// Where what is checked is reported, of what a default argument
  /// evaluates, where the use of it that is checked is; invalid otherwise.
  SourceLocation ReportAt;
  InstantiationIndex &Instantiations = sharedInstantiationIndex();
  /// The options of the thread-local checks (CThreadLocalLists), as
  /// listOption gives them.
  const StringRef ThreadLocalFunctions;
  const StringRef ThreadLocalTypes;
  const StringRef ThreadLocalScopeTypes;
  const StringRef ThreadLocalTemplates;
  const StringRef ThreadLocalHandlerTypes;
  const StringRef ScopeExitHelpers;
  /// DebugEffects, not stored: `build` builds what the flow is told by, for
  /// timing, `verify` also shows what the effect table leaves out and the
  /// bodies whose CFG can't be built, and `dump` shows all of it instead of
  /// checking, for the tests of the effect table.
  const StringRef DebugEffects;
  /// DebugLowering, not stored: `dump` prints the IR of every root of the
  /// translation unit (FlowLowering) instead of checking, for the tests of
  /// the lowering; `count` prints how many nodes of each class were lowered
  /// to `unknown` or on demand, and the roots that failed; `time` how long
  /// the lowering took; `points` solves every root (FlowSolver) and prints
  /// the state at each test point of the main file, for the tests of the
  /// solver; `solve` solves every root and prints what `count` does and what
  /// the solver counted, with the times; `types` prints the type summary's
  /// record of the test aliases of the main file, `types-compare` where it
  /// disagrees with the older predicates (TypeSummaryDebug).
  const StringRef DebugLowering;
  /// Lowers every root of the translation unit of \p Context, as
  /// DebugLowering tells.
  void debugLowering(ASTContext &Context);
  CThreadLocalLists Lists;
  /// The flow engine's debug mode (the option `DebugExclusions`: `engine`,
  /// `count` or `list`), as malterlib-actor-phase's (LOWERING.md §14).
  const std::string DebugExclusions;
  /// The configuration of malterlib-cast-away-const (whether it runs, its
  /// lists), read once whether or not it runs: the flow engine asks that
  /// check's facts of declarations and leaves to it the casts it reports
  /// (CONTRACTS.md §2.12 phase 2).
  CCastAwayConstOptions CastAwayConst;
  ASTContext *Unit = nullptr;
  /// The flow engine of the translation unit for list D.
  void runNewEngine(ASTContext &Context);
  /// The definitions in which a pointer is formed to a function declared
  /// to return thread-local data, not as a direct call's callee (found in
  /// the bodies checkRoot indexes): the engine judges where it leaves
  /// (Assignment 91 item 2).
  std::vector<const Decl *> FormingDefinitions;
  /// \p Formed names a function: of one declared to return thread-local
  /// data, not a direct call's callee, its definition is recorded, or, in
  /// the initializer of a variable of static storage duration (which no root
  /// lowers), the pointer leaves there.
  void formedPointer(ASTContext &Context, const DeclRefExpr *Formed);
  /// What is thread-local data in the translation unit checked, while it is.
  const CThreadLocalData *Classifier = nullptr;
  CRepeatedMatches Repeated;
};

} // namespace clang::tidy::malterlib

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_THREADLOCALSTORAGECHECK_H
