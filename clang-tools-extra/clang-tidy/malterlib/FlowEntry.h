//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// A check's entry into the new engine (FlowEngine): which rules run in a
// translation unit (the shortcut, keyed by each rule's annotations), where
// each finding and each refused root is reported, each once, the debug
// listing of what is left out, and the comparison of `both`. The texts of
// the reports are the check's.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWENTRY_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWENTRY_H

#include "FlowEngine.h"
#include "clang/AST/Decl.h"
#include "llvm/ADT/STLFunctionalExtras.h"
#include <string>
#include <vector>

namespace clang::tidy::malterlib {

/// A finding of a rule on the new core (or of the old engine, for `both`),
/// where it is reported and about what.
struct CEngineFinding {
  enum class EKind : uint8_t {
    Unproven,
    Unfollowed,
    PointerToFunction,
    PointerToMember,
    PointerToLambda,
    /// Read before it has its value.
    NoValue,
    /// A root a rule needs, refused (CONTRACTS.md §5.14).
    Refused,
    /// A member that never changes, changed or given where it can be (Fixed;
    /// of a const member through a cast that takes const away, ConstCast).
    Changed,
    /// What holds a member declared `DMibSetInConstructor` replaced or moved
    /// from (FixedHolder).
    HolderChanged,
  };
  SourceLocation At;
  const NamedDecl *Declared = nullptr;
  EKind Kind = EKind::Unproven;
  /// The rule it is of; of a refused root, the rules the engine ran.
  flow::EAnnotation Annotation = flow::EAnnotation::StaticStorage;
  std::string Reason;
  /// Of a refused construct: the other functions it refuses, named in notes
  /// (one warning per construct).
  std::vector<const NamedDecl *> Others;
  /// Of a refused construct the warning isn't placed at (one in a system
  /// header): where it is, for a note.
  SourceLocation Construct = {};
  /// Of a refused root: the rules that need it, each by its first
  /// annotation (named in the warning).
  llvm::SmallVector<flow::EAnnotation, 4> Rules = {};
  /// Of Changed and HolderChanged: the function, member or variable it is in,
  /// and whether in a lambda in it (1) or in an initializer (2).
  const NamedDecl *Where = nullptr;
  unsigned WhereKind = 0;
};

/// The names of \p Rules, separated by commas: what a refusal's warning
/// says needed the root.
std::string ruleNames(llvm::ArrayRef<flow::EAnnotation> Rules);

/// The text of \p Kind in the comparison of `both`.
const char *engineFindingKindName(CEngineFinding::EKind Kind);

/// What a check's run of the new engine on a translation unit gave.
struct CEngineRun {
  /// Whether the engine ran (a rule's annotations are declared, or the mode
  /// runs it always).
  bool bRan = false;
  /// Its findings, placed, each once.
  std::vector<CEngineFinding> Findings;
};

/// Runs the new engine of \p Context for the rules \p Rules (each the rows
/// of one rule) under \p Engine (`new` or `both`): the rows of each rule
/// whose annotations the translation unit declares (`both` and the debug
/// modes run every rule's), with \p DebugExclusions (`engine`, `count`,
/// `list`) printed as LOWERING.md §14 says. \p Credited tells whether a
/// finding's declaration carries its row's annotation (every finding is
/// about one; any other is recorded as an exclusion). \p RemovesFrom is the
/// phase rule's test the entries rule asks (CFlowEngine::RemovesFrom; unset:
/// never); \p Removals its removal events the rows of `DMibActorEntryCleared`
/// verify (CFlowEngine::Removals; unset: none).
CEngineRun runFlowEngine(
    ASTContext &Context, llvm::ArrayRef<llvm::ArrayRef<flow::CRow>> Rules,
    flow::EEngine Engine, llvm::StringRef DebugExclusions,
    llvm::function_ref<bool(const flow::CRowFinding &)> Credited,
    std::function<bool(const Decl *Owner, const FieldDecl *Member)>
        RemovesFrom = {},
    const CCastAwayConstOptions *CastAwayConst = nullptr,
    const CKeepsOptions *Keeps = nullptr,
    flow::CRemovals *Removals = nullptr);

/// Of `both`: whether \p Each is of a rule both engines decide (\p Engines;
/// a rule without an old engine is the new engine's alone); of a refused root,
/// whether one of the rules that need it is.
bool comparedFinding(const CEngineFinding &Each,
                     const flow::CEngineSelection &Engines);

/// Of `both`: each difference between \p Old (the old engine's findings,
/// made unique here) and \p New, given to \p Difference with whether it is
/// the old engine's.
void engineDifferences(
    std::vector<CEngineFinding> &Old, const std::vector<CEngineFinding> &New,
    const SourceManager &SM,
    llvm::function_ref<void(const CEngineFinding &, bool bOld)> Difference);

} // namespace clang::tidy::malterlib

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWENTRY_H
