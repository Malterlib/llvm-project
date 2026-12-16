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
// listing of what is left out. The texts of the reports are the check's.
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

struct CListLists;

/// A finding of a rule on the new core, where it is reported and about
/// what.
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
    /// (Assignment 84) What holds a phase flag (Declared) moved out
    /// (bFlagMovedOut), made again or ended by `delete`.
    PhaseFlag,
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
  /// Of a finding of the rows: the statement it is about (null: none).
  const Stmt *Site = nullptr;
  /// Of the phase rows' Changed finding: how the view leaves and what it is
  /// kept in, given to or converted to (flow::CRowFinding); the local or the
  /// value a removal is reached through, or a hand-out makes (one defect, one
  /// report).
  flow::EHandOut HandOut = flow::EHandOut::None;
  const NamedDecl *HandOutTo = nullptr;
  const CXXRecordDecl *HandOutClosure = nullptr;
  QualType HandOutType;
  const NamedDecl *HandOutVia = nullptr;
  bool bLocalEscapes = false;
  flow::EChangeDetail Detail = flow::EChangeDetail::None;
  const NamedDecl *Holder = nullptr;
  bool bHolderOwner = false;
  const VarDecl *ThroughLocal = nullptr;
  const Stmt *ThroughValue = nullptr;
  /// Of PhaseFlag: moved out (else made again or ended).
  bool bFlagMovedOut = false;
};

/// The names of \p Rules, separated by commas: what a refusal's warning
/// says needed the root.
std::string ruleNames(llvm::ArrayRef<flow::EAnnotation> Rules);

/// What a check's run of the new engine on a translation unit gave.
struct CEngineRun {
  /// Whether the engine ran (a rule's annotations are declared, or the mode
  /// runs it always).
  bool bRan = false;
  /// Its findings, placed, each once.
  std::vector<CEngineFinding> Findings;
};

/// Runs the new engine of \p Context for the rules \p Rules (each the rows
/// of one rule): the rows of each rule whose annotations the translation
/// unit declares (the debug modes run every rule's), with \p DebugExclusions
/// (`engine`, `count`, `list`) printed as LOWERING.md §14 says. \p Credited
/// tells whether a finding's declaration carries its row's annotation (every
/// finding is about one; any other is recorded as an exclusion). \p RemovesFrom
/// is the phase rule's test the entries rule asks (CFlowEngine::RemovesFrom;
/// unset: never); \p Removals its removal events the rows of
/// `DMibActorEntryCleared` verify (CFlowEngine::Removals; unset: none);
/// \p Lists the phase rule's lists for the phase rows (CFlowEngine::Lists;
/// unset: none); \p WalkRemovesFrom, in malterlib-actor-phase's `union`
/// mode, the removals the phase rule's walk accepts by a call's own fresh key,
/// which the entries rule's credits see too (CFlowEngine::WalkRemovesFrom;
/// unset: none); \p Silences the phase rows' silent outcomes
/// (CFlowEngine::Silences; unset: none recorded); \p FlagSinks: the sinks of
/// a holder of a phase flag in the translation unit (malterlib-actor-phase's
/// matchers: a move out, a placement or a `delete` of an object that holds
/// one); where there is one, the phase rows run, whether it declares a
/// collection DMibActorEntries or not (Assignment 84), and their scoping of
/// the flags asks them (CFlowEngine::FlagSinks, Assignment 86).
CEngineRun runFlowEngine(
    ASTContext &Context, llvm::ArrayRef<llvm::ArrayRef<flow::CRow>> Rules,
    llvm::StringRef DebugExclusions,
    llvm::function_ref<bool(const flow::CRowFinding &)> Credited,
    std::function<bool(const Decl *Owner, const FieldDecl *Member)>
        RemovesFrom = {},
    const CCastAwayConstOptions *CastAwayConst = nullptr,
    const CKeepsOptions *Keeps = nullptr, flow::CRemovals *Removals = nullptr,
    const CListLists *Lists = nullptr,
    std::function<bool(const Decl *Owner, const FieldDecl *Member)>
        WalkRemovesFrom = {},
    std::function<void(const flow::CSilence &)> Silences = {},
    const llvm::DenseSet<const Stmt *> *FlagSinks = nullptr);

} // namespace clang::tidy::malterlib

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWENTRY_H
