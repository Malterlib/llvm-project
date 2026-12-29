//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// The flow engine of one translation unit for the rows of a rule: every root
// lowered, refused or solved once, the rows verified on the solver's states
// (FlowRules), and the solved roots kept for the credit queries.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWENGINE_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWENGINE_H

#include "FlowLowering.h"
#include "FlowQuiet.h"
#include "FlowRules.h"
#include "llvm/ADT/DenseMap.h"
#include <functional>
#include <map>
#include <memory>
#include <optional>

namespace clang::tidy::malterlib::flow {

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

  /// Of an engine of the row of keptArgumentRows alone, which isn't run: what
  /// is asked of the body of \p Function, a definition (BodyQuestion.h). It is
  /// lowered and solved for this alone, so that nothing that is asked here
  /// changes what a run of the other rules says. False where the body isn't
  /// analysed: why, in \p Refused.
  bool leavesBody(const FunctionDecl *Function, CBodyQuestions &Asked,
                  CRefusedRoot &Refused);
  /// Of such an engine: \p Read is given the lowered body of \p Function, a
  /// definition, without the closures written in it. False, and why in
  /// \p Refused, where there is none.
  bool lowered(const FunctionDecl *Function,
               llvm::function_ref<void(const CFunctionIR &)> Read,
               CRefusedRoot &Refused);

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
  /// The definitions (canonical; a function or a variable whose initializer
  /// is a root) in which a pointer is formed to a function carrying an
  /// annotation of a body rule whose rows have FunctionLeaves (the caller
  /// found them by naming): their roots, and those of the closures written
  /// in them, have the rule too (rowsOf), so that a pointer that leaves is
  /// judged (Assignment 91 item 2).
  llvm::DenseSet<const Decl *> FormingDefinitions;
  /// Whether \p Owner is, or is written in, one of FormingDefinitions.
  bool inFormingDefinition(const Decl *Owner) const;
  /// After a run that records exclusions (the debug mode): each root a body
  /// rule has that one way of finding them (the whole translation unit,
  /// rowsOf) finds and the other (in BodyDefinitions) doesn't, described.
  std::vector<std::string> BodyRootsDiffer;
  /// What the walks of the whole unit find, kept from the first run of the
  /// engine for its second (CUnitWalks): filled by the run that finds it empty.
  CUnitWalks *Walks = nullptr;
  /// The roots that are verified, by what each is of; unset: every one.
  std::function<bool(const Decl *Owner)> Only;
  /// The phase rule's test, set by the check: whether the root of \p Owner
  /// may remove from \p Member (CCaptureCredits::RemovesFrom); unset: never.
  std::function<bool(const Decl *Owner, const FieldDecl *Member)> RemovesFrom;
  /// The configuration of the local rule of DMibActorEntries, set by the
  /// check in its mode `local`; unset: the local rule has no lists.
  const CLocalEntriesConfig *LocalEntries = nullptr;
  /// The configuration of malterlib-cast-away-const in this run, set by the
  /// check that runs the engine (castAwayConstOptions); unset: the built-in
  /// lists, the check off.
  const CCastAwayConstOptions *CastAwayConst = nullptr;
  /// The lists the verification of `DMibKeepsGivenFunction` reads, set by
  /// malterlib-coroutine-lambda-call (CCaptureCredits::Keeps); unset: none.
  const CKeepsOptions *Keeps = nullptr;

  /// Whether \p Owner's root was refused.
  bool refused(const Decl *Owner) const { return Refusals.count(Owner); }
  const CRowContracts &contracts() const { return Contracts; }

  class CDefaults;

private:
  /// What the lowering of every root is given.
  void prepareLowering();
  /// The rules of the rows, each by its first annotation (Keys, BodyKeys).
  void prepareRules();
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
  /// The rows of the rules of \p Set (a bit per rule, in the order of Keys),
  /// kept by the engine.
  llvm::ArrayRef<CRow> rowSet(unsigned Set);
  /// Whether the members that never change have \p Root (SOLVER.md §9j):
  /// its code can hold one of their sinks (rootMayChangeFixed), once per
  /// root. In the debug mode (Exclusions) the rule has every root, and a
  /// finding of it in a root outside these fails the accounting
  /// (BodyRootsDiffer).
  bool fixedScoped(const CRoot &Root);
  /// THE EARLY QUESTION, before anything is made of \p Root: whether no rule
  /// has it (CQuietRoots), of one that no body rule has. In the debug mode such
  /// a root is lowered and solved all the same, and what it gives fails the
  /// accounting (BodyRootsDiffer).
  bool quiet(const CRoot &Root);
  std::unique_ptr<CQuietRoots> Quiets;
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
  /// Of a root whose function is declared DMibUnverified: each set without
  /// the rows unverifiedSkips names.
  std::map<unsigned, std::vector<CRow>> UnverifiedRowSets;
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

/// The type of the object \p Place of \p IR designates, null when it can't
/// be told.
QualType placeTypeOf(const CPlace &Place, const CFunctionIR &IR,
                     ASTContext &Context);

/// The declaration a root is of: its function, variable, member or
/// parameter.
const Decl *ownerOf(const CRoot &Root);
/// THE ONE PLACE that says why a root isn't verified by a rule (LOWERING.md
/// §14): code written in a system header (CONTRACTS.md §5.7), an invalid
/// declaration, a template's pattern; the roots isVerifiedRoot takes.
std::optional<EExclusion> notVerified(const CRoot &Root,
                                      const SourceManager &SM);

} // namespace clang::tidy::malterlib::flow

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWENGINE_H
