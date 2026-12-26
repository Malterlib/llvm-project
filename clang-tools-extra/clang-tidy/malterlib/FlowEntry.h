//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// A check's entry into the flow engine (FlowEngine): which rules run in a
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
    /// What holds a phase flag (Declared) moved out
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
  /// Of a capture: by an Objective-C block (CRowFinding::bHandOutBlock).
  bool bHandOutBlock = false;
  QualType HandOutType;
  const NamedDecl *HandOutVia = nullptr;
  bool bLocalEscapes = false;
  flow::EChangeDetail Detail = flow::EChangeDetail::None;
  const NamedDecl *Holder = nullptr;
  bool bHolderOwner = false;
  bool bLocalView = false;
  bool bTemporary = false;
  bool bClosureCopy = false;
  bool bEndReads = false;
  /// CRowFinding::Replacing.
  const FunctionDecl *Replacing = nullptr;
  /// CRowFinding::Leaves.
  std::optional<flow::CLeaving> Leaves = {};
  /// What the root is of that it is found in.
  const Decl *Root = nullptr;
  /// The calls of a closure lowered where it runs in whose runs it is found.
  llvm::SmallVector<const Expr *, 1> Runs = {};
  const VarDecl *ThroughLocal = nullptr;
  const Stmt *ThroughValue = nullptr;
  /// Of PhaseFlag: moved out (else made again or ended).
  bool bFlagMovedOut = false;
  /// Of the local rule of DMibActorEntries: its text, complete.
  std::string Text;
};

/// The names of \p Rules, separated by commas: what a refusal's warning
/// says needed the root.
std::string ruleNames(llvm::ArrayRef<flow::EAnnotation> Rules);

/// What a check's run of the flow engine on a translation unit gave.
struct CEngineRun {
  /// Whether the engine ran (a rule's annotations are declared, or the mode
  /// runs it always).
  bool bRan = false;
  /// Its findings, placed, each once.
  std::vector<CEngineFinding> Findings;
};

/// The function definitions with a body, and the definitions of classes, of a
/// translation unit.
struct CWholeUnit {
  llvm::SmallVector<const FunctionDecl *, 0> Definitions;
  llvm::SmallVector<const CXXRecordDecl *, 0> Classes;
};

/// Every function definition with a body that clang has in the translation
/// unit of \p Context, from its own declaration contexts and template
/// specializations (the walk runs once per unit); of a compile with a
/// precompiled header that stores the facts the checks ask of it (madeHere),
/// those the compile makes, as the header's own were checked when it was built.
/// What the checks ask of the header's other declarations they ask of those
/// facts, never of what happens to be loaded.
const llvm::SmallVector<const FunctionDecl *, 0> &
definitionsOf(ASTContext &Context);

/// Those of the whole translation unit of \p Context, which loads all that a
/// precompiled header declares.
CWholeUnit walkWholeUnit(ASTContext &Context);

/// Runs the flow engine of \p Context for the rules \p Rules (each the rows
/// of one rule): the rows of each rule whose annotations the translation
/// unit declares (the debug modes run every rule's), with \p DebugExclusions
/// (`engine`, `count`, `list`) printed as LOWERING.md §14 says. \p Credited
/// tells whether a finding's declaration carries its row's annotation (every
/// finding is about one; any other is recorded as an exclusion). \p RemovesFrom
/// is the phase rule's test the entries rule asks (CFlowEngine::RemovesFrom;
/// unset: never); \p LocalEntries the configuration of the local collection
/// rule (its lists for code that can't be annotated); \p FormingDefinitions
/// the definitions that form a pointer to a function carrying an annotation
/// of a rule judged where such a pointer leaves (CFlowEngine::FormingDefinitions).
CEngineRun runFlowEngine(
    ASTContext &Context, llvm::ArrayRef<llvm::ArrayRef<flow::CRow>> Rules,
    llvm::StringRef DebugExclusions,
    llvm::function_ref<bool(const flow::CRowFinding &)> Credited,
    std::function<bool(const Decl *Owner, const FieldDecl *Member)>
        RemovesFrom = {},
    const CCastAwayConstOptions *CastAwayConst = nullptr,
    const CKeepsOptions *Keeps = nullptr,
    const flow::CLocalEntriesConfig *LocalEntries = nullptr,
    llvm::ArrayRef<const Decl *> FormingDefinitions = {});

} // namespace clang::tidy::malterlib

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWENTRY_H
