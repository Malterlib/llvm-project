//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_ACTORPHASECHECK_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_ACTORPHASECHECK_H

#include "MalterlibCheck.h"
#include "NamingUtils.h"
#include "AnnotationVerifier.h"
#include "FlowEngine.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/SmallVector.h"
#include <memory>
#include <string>

namespace clang::tidy::malterlib {

/// Verifies the phase contracts of `Mib/Core/TidyAnnotations`: a
/// `DMibActorPhase` function is only used where the actor is in one of its
/// phases, a `DMibActorPhaseFlag` is only ever set to `true`, and a collection
/// declared with `DMibActorEntries` only loses entries in the phases it names
/// or, for `Owner`, by the call that added them.
///
/// For the user-facing documentation see:
/// https://clang.llvm.org/extra/clang-tidy/checks/malterlib/actor-phase.html
class ActorPhaseCheck : public MalterlibCheck {
public:
  ActorPhaseCheck(StringRef Name, ClangTidyContext *Context);
  bool isLanguageVersionSupported(const LangOptions &LangOpts) const override {
    return LangOpts.CPlusPlus;
  }
  void storeCheckOptions(ClangTidyOptions::OptionMap &Opts) override;
  void registerMatchers(ast_matchers::MatchFinder *Finder) override;
  void check(const ast_matchers::MatchFinder::MatchResult &Result) override;
  void onStartOfTranslationUnit() override {
    Repeated.invalidate();
    EntriesOfClassesChecked.clear();
    WrittenMisuses.clear();
    References.clear();
    OldStatic.clear();
    Unit = nullptr;
  }
  void onEndOfTranslationUnit() override;
  std::optional<TraversalKind> getCheckTraversalKind() const override {
    return TK_AsIs;
  }

private:
  void checkPhaseUse(const Expr *Use, const FunctionDecl *Function,
                     unsigned Phases, ASTContext &Context);
  void checkFlagUse(const Expr *Use, const ValueDecl *Flag,
                    ASTContext &Context);
  void checkEntriesUse(const Expr *Use, const FieldDecl *Field,
                       unsigned Phases, ASTContext &Context, int Depth,
                       const Expr *Object);
  void checkIterator(const Expr *Iterator, const FieldDecl *Field,
                     unsigned Phases, ASTContext &Context, const Expr *Object,
                     int Depth);
  void checkIteratorUses(const VarDecl *Iterator, const FieldDecl *Field,
                         unsigned Phases, ASTContext &Context,
                         const Expr *Object, int Depth,
                         const Expr *Origin = nullptr);
  void checkFlagHolderAssignment(const Expr *Assignment, const Expr *Target,
                                 ASTContext &Context);
  void checkChange(const Expr *Site, const Expr *Object, const Expr *Key,
                   const FieldDecl *Field, unsigned Phases,
                   ASTContext &Context);
  /// Reports what the verification of the annotations finds
  /// (verifyAnnotations).
  void reportVerification(const CVerifyFinding &Finding, ASTContext &Context);
  void reportVerificationAt(const CVerifyFinding &Finding, SourceLocation Loc,
                            ASTContext &Context);
  /// Reports a declaration made `DMibActorEntriesOf(Member)` that can't hold
  /// entries of \p Member (S1, S3).
  /// The class rule of DMibActorEntriesOf (VERIFY-GRAMMAR B): a class that
  /// declares such a member has each copy and move constructor and
  /// assignment deleted or user-provided.
  void checkEntriesOfClass(const CXXRecordDecl *Record);
  llvm::DenseSet<const CXXRecordDecl *> EntriesOfClassesChecked;
  /// The declaration misuses reported at a written declaration, each once,
  /// also when decided on an instantiation (round 338).
  llvm::DenseSet<std::pair<const Decl *, unsigned>> WrittenMisuses;
  void checkEntriesOfDeclaration(const DeclaratorDecl *Declared,
                                 ASTContext &Context);

  /// Which engine verifies the rules the new core has rows of,
  /// `DMibStaticStorage` and `DMibActorEntriesOf` (the `Engine` option:
  /// `old`, `new` or `both`, one value for both rules; `both` compares each
  /// rule's findings with its own); every other rule, and the declaration
  /// rules of these two (the misuses, the class rule, a pointer declaration
  /// given no value), is the old engine's in all three.
  const std::string EngineOption;
  const flow::EEngine Engine;
  /// The new engine's debug mode (the `DebugExclusions` option: `count` or
  /// `list`): what it leaves out, by layer and reason, printed at the end of
  /// each translation unit (LOWERING.md §14).
  const std::string DebugExclusions;
  /// Of `both`, the old engine's static-storage findings, compared with the
  /// new engine's at the end of the translation unit: where each is
  /// reported, about what, and its text.
  enum class EStaticKind : uint8_t {
    Unproven,
    Unfollowed,
    PointerToFunction,
    PointerToMember,
    PointerToLambda,
    /// Read before it has its value.
    NoValue,
    /// A root the rule needs, refused (CONTRACTS.md §5.14).
    Refused,
  };
  struct CStaticFinding {
    SourceLocation At;
    const NamedDecl *Declared = nullptr;
    EStaticKind Kind = EStaticKind::Unproven;
    /// The rule it is of; of a refused root, the rules the engine ran.
    flow::EAnnotation Annotation = flow::EAnnotation::StaticStorage;
    std::string Reason;
    /// Of a refused construct: the other functions it refuses, named in
    /// notes (one warning per construct).
    std::vector<const NamedDecl *> Others;
    /// Of a refused construct the warning isn't placed at (one in a system
    /// header): where it is, for a note.
    SourceLocation Construct = {};
  };
  static const char *staticKindName(EStaticKind Kind);
  void reportStatic(const CStaticFinding &Each, ASTContext &Context);
  std::vector<CStaticFinding> OldStatic;
  ASTContext *Unit = nullptr;
  /// Whether \p Finding is one of the rules the new core has rows of
  /// (`DMibStaticStorage`, `DMibActorEntriesOf`), and of which.
  static bool isStaticFinding(const CVerifyFinding &Finding);
  static std::optional<flow::EAnnotation>
  engineRuleOf(const CVerifyFinding &Finding);
  /// The rules the new engine ran in the translation unit, for the text of
  /// a refusal.
  std::string RulesRun;
  /// The new engine of the translation unit: the static-storage rows
  /// verified on every root, the refused roots the rule needs reported.
  void runNewEngine(ASTContext &Context);
  /// The new engine's exclusions and refusals (DebugExclusions).
  void printExclusions(const flow::CExclusions &Exclusions, unsigned nRefused,
                       ASTContext &Context);
  /// The location a finding of either engine is reported at.
  SourceLocation staticFindingLocation(const void *At, SourceLocation Anchor,
                                       ASTContext &Context) const;

  const std::string RemovingMethods;
  const std::string IteratorMethods;
  const std::string FreshKeyFunctions;
  /// The node-stable owners, NodeStableContainers, which hold their entries
  /// by value: never a collection of entries of another member.
  const std::string NodeStableContainers;
  llvm::SmallVector<llvm::StringRef, 8> NodeStableContainerList;
  llvm::SmallVector<StringRef, 16> RemovingMethodList;
  llvm::SmallVector<StringRef, 8> IteratorMethodList;
  llvm::SmallVector<StringRef, 4> FreshKeyFunctionList;
  /// The references to \p Variable in the body of \p Function.
  llvm::ArrayRef<const DeclRefExpr *> referencesTo(const FunctionDecl *Function,
                                                   const ValueDecl *Variable);

  /// The nodes checked before in the translation unit.
  CRepeatedMatches Repeated;
  /// The references to the variables of each function, found once for each
  /// function in the translation unit, which many aliases are looked up in.
  llvm::DenseMap<const FunctionDecl *,
                 llvm::DenseMap<const ValueDecl *,
                                llvm::SmallVector<const DeclRefExpr *, 4>>>
      References;
};

} // namespace clang::tidy::malterlib

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_ACTORPHASECHECK_H
