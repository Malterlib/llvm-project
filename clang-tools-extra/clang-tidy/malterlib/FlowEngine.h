//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// The new engine of one translation unit for the rows of a rule: every root
// lowered, refused or solved once, the rows verified on the solver's states
// (FlowRules), and the solved roots kept for the credit queries.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWENGINE_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWENGINE_H

#include "FlowLowering.h"
#include "FlowRules.h"
#include "llvm/ADT/DenseMap.h"
#include <functional>
#include <map>
#include <memory>
#include <optional>

namespace clang::tidy::malterlib::flow {

/// Which engine decides a rule (the checks' `Engine` option).
enum class EEngine : uint8_t { Old, New, Both };

/// Reads the option's text: `old`, `new` or `both`; anything else is `old`.
EEngine engineOf(llvm::StringRef Text);

/// The rules the new engine verifies when a check's `Engine` option isn't
/// given (the default of the checks' `NewEngineRules` option): annotation
/// names separated by `;`. A rule is named by any of its annotations.
inline constexpr llvm::StringLiteral DefaultNewEngineRules =
    "DMibStaticStorage;DMibActorEntriesOf;DMibReturnsPart;"
    "DMibReturnsThreadLocal;DMibKeepsGivenFunction;DMibNotGivenBack;"
    "DMibRunsGivenFunctionInPlace;DMibActorEntryCleared;DMibSetInConstructor";

/// Whether the rule \p Annotation is of has an old engine: only the members
/// that never change (DMibSetInConstructor, const members; list A). Every
/// other rule is the new engine's alone: the old engines of
/// DMibStaticStorage, DMibActorEntriesOf (list B), DMibKeepsGivenFunction
/// (list C), list D and DMibReturnsPart (list E) were removed;
/// DMibNotGivenBack, DMibRunsGivenFunctionInPlace and DMibActorEntryCleared
/// never had one.
bool hasOldEngine(EAnnotation Annotation);

/// Which engine decides each rule of a check. A rule without an old engine
/// (hasOldEngine) is the new engine's whatever the options say. Of the
/// others: `Engine` (`old`, `new`, `both`) when it is given decides each
/// alike (what the gates use); otherwise each rule named in `NewEngineRules`
/// is the new engine's and every other the old engine's. A valid
/// `NewEngineRules` list replaces the default one (DefaultNewEngineRules)
/// whole: the gates name the rules they compare; naming a rule without an old
/// engine is allowed and changes nothing. An invalid value of either option
/// is reported and changes nothing: the check runs its default rules. So is
/// `old` or `both` on a check none of whose rules (\p CheckRules, an
/// annotation of each) has an old engine.
class CEngineSelection {
public:
  CEngineSelection(llvm::StringRef EngineOption,
                   llvm::StringRef NewEngineRules,
                   llvm::ArrayRef<EAnnotation> CheckRules);
  /// The engine of the rule \p Annotation is of.
  EEngine of(EAnnotation Annotation) const;
  /// Whether any of \p Annotations is decided by the new engine (alone or
  /// with the old one).
  bool anyNew(llvm::ArrayRef<EAnnotation> Annotations) const;
  /// What the options give that names nothing: an `Engine` that isn't `old`,
  /// `new` or `both`, an `Engine` of `old` or `both` on a check whose rules
  /// have no old engine (NoOldEngine), and each name in `NewEngineRules` that
  /// isn't an annotation of a rule of the new engine. The checks report them
  /// as invalid configuration values; the option they are in is then
  /// ignored.
  std::string BadEngine;
  std::string NoOldEngine;
  llvm::SmallVector<std::string, 1> UnknownRules;

private:
  std::optional<EEngine> Forced;
  llvm::SmallVector<std::string, 4> NewRules;
};

/// Whether every sink of the rule whose rows are \p Rule is in the own body
/// of a function carrying its annotation: no sink but a `return` and a write
/// the caller can read after the call (ESite::Kept), nothing
/// that leaves, no call row and no source the solver makes (a source judged
/// only as a value form by the proof is no sink). The body-verifying rules
/// (list D, list E, `DMibNotGivenBack`): the engine runs such a rule only on
/// the roots of those functions (inCarryingBody), and its shortcut asks
/// whether the translation unit defines one.
bool bodyRule(llvm::ArrayRef<CRow> Rule);

/// Whether the root of \p Owner (ownerOf) is in the own body of a function
/// carrying an annotation of the rule \p Rule: the function itself, or a
/// lambda, block, local class or default member initializer of a local class
/// in it, at any depth. A parameter's default argument runs at the calls
/// that use it, not in its function's body.
bool inCarryingBody(const Decl *Owner, EAnnotation Rule);

/// A refused root a rule needs (CONTRACTS.md §5.14).
struct CRefusedRoot {
  const Decl *Owner = nullptr;
  /// The refused construct, and what it is; of a construct in a default,
  /// where the default is used.
  SourceLocation At;
  SourceLocation Use;
  std::string Reason;
  /// The rules that need it and warn it, each by its first annotation, in
  /// the order of the rows.
  llvm::SmallVector<EAnnotation, 4> Rules;
};

class CFlowEngine {
public:
  CFlowEngine(ASTContext &Context, llvm::ArrayRef<CRow> Rows,
              llvm::ArrayRef<llvm::StringRef> FutureTypes);
  ~CFlowEngine();

  /// Every root of the translation unit a rule verifies (notVerified) and
  /// has (rowsOf): refused (\p Refused once, when a rule that has it warns
  /// it), or lowered, solved, the rows it has verified (\p Report). Once per
  /// translation unit; later calls do nothing.
  void run(std::function<void(const CRowFinding &)> Report,
           std::function<void(const CRefusedRoot &)> Refused);

  /// Where the run records what it leaves out, with why (the check's debug
  /// mode, LOWERING.md §14); none when null.
  CExclusions *Exclusions = nullptr;
  /// The rules, each by its first annotation, of which the translation unit
  /// declares something carrying an annotation (of a body rule: defines a
  /// function carrying one), when the caller has asked it already; the run
  /// asks declaresAnnotated otherwise. Such a rule warns each refused root
  /// it has.
  std::optional<llvm::SmallVector<EAnnotation, 4>> Declared;
  /// After the run: the body rules (bodyRule), each by its first annotation,
  /// that had a root in it (what the debug mode compares the shortcut with).
  llvm::SmallVector<EAnnotation, 4> BodyRulesWithRoots;
  /// The definitions carrying an annotation of a body rule of the rows (the
  /// caller's shortcut found them). When every rule of the rows is a body
  /// rule, the run finds roots only in them (rootsOf's Within), not in the
  /// whole translation unit.
  std::vector<const Decl *> BodyDefinitions;
  /// After a run that records exclusions (the debug mode): each root a body
  /// rule has that one way of finding them (the whole translation unit,
  /// rowsOf) finds and the other (in BodyDefinitions) doesn't, described.
  std::vector<std::string> BodyRootsDiffer;
  /// The phase rule's test, set by the check: whether the root of \p Owner
  /// may remove from \p Member (CCaptureCredits::RemovesFrom); unset: never.
  std::function<bool(const Decl *Owner, const FieldDecl *Member)> RemovesFrom;
  /// The phase rule's removal events, set by the check
  /// (CCaptureCredits::Removals); unset: none.
  CRemovals *Removals = nullptr;
  /// The configuration of malterlib-cast-away-const in this run, set by the
  /// check that runs the engine (castAwayConstOptions); unset: the built-in
  /// lists, the check off.
  const CCastAwayConstOptions *CastAwayConst = nullptr;
  /// The lists the verification of `DMibKeepsGivenFunction` reads, set by
  /// malterlib-coroutine-lambda-call (CCaptureCredits::Keeps); unset: none.
  const CKeepsOptions *Keeps = nullptr;

  /// Whether \p Owner's root was refused.
  bool refused(const Decl *Owner) const { return Refusals.count(Owner); }
  /// The credit query of the captures (captureCredits): of each member of a
  /// closure the roots stored into, whether every value it was given is
  /// static or null.
  const CCaptureCredits &captureCredits() const { return Credits; }

  const CRowContracts &contracts() const { return Contracts; }

  class CDefaults;

private:
  /// THE ONE PLACE that decides which rules a root has (SOLVER.md §9f): every
  /// rule whose sinks can be anywhere, and a body rule only where
  /// inCarryingBody holds. Its rows (kept by the engine, so that a solver
  /// can keep them), in \p Warns the rules that warn it when it is refused
  /// (a body rule it has; another rule that Declared names), and in
  /// \p Bodies the body rules it has.
  llvm::ArrayRef<CRow>
  rowsOf(const CRoot &Root,
         llvm::SmallVectorImpl<EAnnotation> *Warns = nullptr,
         llvm::SmallVectorImpl<EAnnotation> *Bodies = nullptr);
  /// Whether the members that never change have \p Root (SOLVER.md §9j):
  /// its code can hold one of their sinks (rootMayChangeFixed), once per
  /// root. In the debug mode (Exclusions) the rule has every root, and a
  /// finding of it in a root outside these fails the accounting
  /// (BodyRootsDiffer).
  bool fixedScoped(const CRoot &Root);
  /// Whether the solve of \p Root, lowered to \p IR, with the rows \p Had,
  /// can give anything (SOLVER.md §9k): a site of one of the rows, as each
  /// row's cell and site say what the verification judges there; a closure
  /// made or a capture written (the capture credits other roots' solves
  /// read); a default applied (solved, verified and counted through its
  /// use). A root without any is verified outside the solve (verifyRows) and
  /// not solved; in the debug mode it is solved, and what its solve gives
  /// fails the accounting (BodyRootsDiffer).
  /// \p Kept: of an IR whose blocks canonical hasn't ordered yet, the blocks
  /// it keeps (CNeedQuestion).
  bool solveNeeded(const CRoot &Root, const CFunctionIR &IR,
                   llvm::ArrayRef<CRow> Had,
                   const llvm::BitVector *Kept = nullptr);
  /// Whether an object of \p Type holds, by containment, a member that
  /// carries \p Annotation (what the verification judges of a whole copy of
  /// it: CVerification::annotatedMembers); true when the type can't be told.
  bool holdsCarrying(QualType Type, EAnnotation Annotation);
  /// carries(\p Declared, \p Annotation), once per pair.
  bool carrying(const Decl *Declared, EAnnotation Annotation);
  llvm::DenseMap<std::pair<const Decl *, unsigned>, bool> Carrying;
  /// Whether \p Callee or one of its parameters carries \p Annotation, once
  /// per pair.
  bool calleeCarrying(const FunctionDecl *Callee, EAnnotation Annotation);
  llvm::DenseMap<std::pair<const Decl *, unsigned>, bool> CalleeCarrying;
  llvm::DenseMap<std::pair<const Decl *, unsigned>, bool> HoldsCarrying;
  std::map<std::pair<const void *, unsigned>, bool> FixedScoped;
  /// What \p Report gets of \p Root's findings: in the debug mode, of a root
  /// fixedScoped doesn't take, a finding of the members that never change is
  /// a failure, not a report.
  std::function<void(const CRowFinding &)>
  scopedReport(const CRoot &Root,
               std::function<void(const CRowFinding &)> Report);
  ASTContext &Context;
  llvm::ArrayRef<CRow> Rows;
  /// The rules of Rows, each by its first annotation, in their order, and
  /// whether each is a body rule (rowsOf, once).
  llvm::SmallVector<EAnnotation, 4> Keys;
  llvm::SmallVector<bool, 4> BodyKeys;
  /// The rows of each set of rules a root can have, by the set (a bit per
  /// rule, in the order of Keys).
  std::map<unsigned, std::vector<CRow>> RowSets;
  CTypeSummary *Types = nullptr;
  std::unique_ptr<CTypeSummary> OwnTypes;
  CRowContracts Contracts;
  CLoweringStats Lowering;
  /// What the lowering asks malterlib-cast-away-const (Lowering.ConstFacts).
  std::unique_ptr<CCastAwayConstFacts> ConstFacts;
  std::unique_ptr<CDefaults> Defaults;
  CCaptureCredits Credits;
  llvm::DenseSet<const Decl *> Refusals;
  bool bRun = false;
};

/// The declaration a root is of: its function, variable, member or
/// parameter.
const Decl *ownerOf(const CRoot &Root);
/// THE ONE PLACE that says why a root isn't verified by a rule (LOWERING.md
/// §14): code written in a system header (CONTRACTS.md §5.7), an invalid
/// declaration, a template's pattern; the roots the old engine verifies.
std::optional<EExclusion> notVerified(const CRoot &Root,
                                      const SourceManager &SM);

} // namespace clang::tidy::malterlib::flow

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWENGINE_H
