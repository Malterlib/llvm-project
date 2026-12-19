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
  /// The definitions (canonical; a function or a variable whose initializer
  /// is a root) in which a pointer is formed to a function carrying an
  /// annotation of a body rule whose rows have FunctionLeaves (the caller
  /// found them by naming): their roots, and those of the closures written
  /// in them, have the rule too (rowsOf), so that a pointer that leaves is
  /// judged (Assignment 91 item 2).
  llvm::DenseSet<const Decl *> FormingDefinitions;
  /// Whether \p Owner is, or is written in, one of FormingDefinitions.
  bool inFormingDefinition(const Decl *Owner) const;
  /// The sinks of a holder of a phase flag the check recorded in the
  /// translation unit (malterlib-actor-phase's `phaseFlagSink`, the closed
  /// list EFlagSink): the phase rows' scoping of the flags asks whether code
  /// is one (flagScan), their judgement of an end through a virtual
  /// destructor its HolderBases; none: null.
  const CFlagSinkRecord *FlagRecord = nullptr;
  /// The phase rows run only because the translation unit has a sink of a
  /// holder of a phase flag (the caller's FlagRecord): it declares no
  /// member the collection rule follows, so no root can have a finding of it,
  /// and only a root with such a sink in its own code is scoped
  /// (phaseScoped).
  bool bPhaseFlagsOnly = false;
  /// The phase rows' gates as the check sets them (CPhaseGates): whether
  /// every gate is open (the debug mode `ungated`: every root scoped) and
  /// where each exit of a root's scoping is recorded (rowsOf, once per root
  /// and reason); none: the default, nothing recorded.
  const CPhaseGates *Gates = nullptr;
  /// After a run that records exclusions (the debug mode): each root a body
  /// rule has that one way of finding them (the whole translation unit,
  /// rowsOf) finds and the other (in BodyDefinitions) doesn't, described.
  std::vector<std::string> BodyRootsDiffer;
  /// The phase rule's test, set by the check: whether the root of \p Owner
  /// may remove from \p Member (CCaptureCredits::RemovesFrom); unset: never.
  std::function<bool(const Decl *Owner, const FieldDecl *Member)> RemovesFrom;
  /// The phase rows' silent outcomes, set by the check in its debug modes
  /// (CCaptureCredits::Silences); unset: none recorded.
  std::function<void(const CSilence &)> Silences;
  /// The phase rule's lists, set by the check: the lowering records what each
  /// call does to a listed container (CLoweringStats::Lists); unset: nothing.
  const CListLists *Lists = nullptr;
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
  /// Whether the rule \p Key (a rule's first annotation) is judged on a solve
  /// with the lists: the phase rows (DMibActorEntries) and
  /// DMibActorEntryCleared, whose removals they find (entriesCleared); every
  /// other rule, the value rules among them, on a solve without the lists,
  /// by its own closed list in every root.
  bool listedRule(EAnnotation Key) const;
  /// Of the rows \p Had (a set rowsOf gave): the rows of the rules judged with
  /// the lists (\p bListed, listedRule), or the others. THE RULES ARE
  /// INDEPENDENT: a root with rows of both is lowered, solved and verified
  /// once with the lists for the first and once without them for the others
  /// (as a root without the first is), and so is a default (CDefaults): what
  /// a rule finds never depends on whether the phase rule is declared in the
  /// unit or has the root.
  llvm::ArrayRef<CRow> rulesOf(llvm::ArrayRef<CRow> Had, bool bListed);
  /// The rows of the rules of \p Set (a bit per rule, in the order of Keys),
  /// kept by the engine.
  llvm::ArrayRef<CRow> rowSet(unsigned Set);
  /// Whether the members that never change have \p Root (SOLVER.md §9j):
  /// its code can hold one of their sinks (rootMayChangeFixed), once per
  /// root. In the debug mode (Exclusions) the rule has every root, and a
  /// finding of it in a root outside these fails the accounting
  /// (BodyRootsDiffer).
  bool fixedScoped(const CRoot &Root);
  /// Of the phase rows: whether the code of \p Root can hold
  /// one of their sinks: it names a member declared DMibActorEntries, or
  /// makes a holder operation that changes one (rootMayChangeFixed's walk
  /// with that member predicate). Their sinks are at places whose path
  /// names such a member, which only such a root's code forms. The scoping
  /// is phaseGate's: no exit, scoped.
  bool phaseScoped(const CRoot &Root) { return !phaseGate(Root); }
  /// The gate of the phase rows in front of \p Root: the reason (the closed
  /// list EGate) its code isn't scoped, or none: scoped. Every root is
  /// scoped when the gates are open (CPhaseGates::bUngated).
  std::optional<EGate> phaseGate(const CRoot &Root);
  /// The reason of phaseGate in a run for the flags only (bPhaseFlagsOnly).
  std::optional<EGate> flagsOnlyGate(const CRoot &Root);
  /// Whether \p Root is a function of a listed collection's or an owner's
  /// own code that no parameter can bring anything into: each is written
  /// with a template's parameter (generic), of a listed container or a
  /// related class (the lists'), by value of no class, or a reference or
  /// pointer to const at every level (EGate::ListedOwnCodeNoArgument).
  bool listedCodeTakesNothing(const CRoot &Root);
  /// The lists a root with the rows \p Had is lowered with: the phase rows'
  /// (Lists) when it has the phase rows (phaseScoped), else none: a root
  /// without them is lowered and solved as without the phase rows (no list
  /// facts, no callee summaries), which none of its rows reads. Only the
  /// rules listedRule names are verified on a solve with the lists (rulesOf).
  const CListLists *listsFor(llvm::ArrayRef<CRow> Had) const;
  /// Whether \p Type holds a member the phase rows follow as a holder or a
  /// container of holders (phaseHeldEntries), once per type (its canonical
  /// type without qualifiers and reference: what phaseHeldEntries reads).
  bool phaseHoldsType(QualType Type);
  llvm::DenseMap<const clang::Type *, bool> HoldsActorEntries;
  /// Whether \p Type holds a data member declared
  /// DMibActorPhaseFlag (holdsPhaseFlag, once per class): a holder of a phase
  /// flag, whose move out, placement or `delete` the phase rows judge
  /// (entriesFlag), followed and scoped as a holder of members they follow.
  bool phaseHoldsFlag(QualType Type);
  /// The scan of \p Root's code for the sinks of FlagRecord (one of its
  /// Sinks; one of its Erased whose root also names a holder of a phase
  /// flag, a pointer or a reference to one, or whose operand's value a call
  /// gives): the proof of EGate::FlagsOnlyNoSink is that it finds none.
  /// Its two parts, the sink expression and each type the code names, for
  /// rootMayChangeFixed.
  struct CFlagScan {
    CFlowEngine &Engine;
    /// The root can have an erased sink (flagSinkMayBeIn's Erased owners).
    bool bErasedOwner = false;
    bool bErased = false, bNamesHolder = false;
    bool sink(const Expr *E);
    bool named(QualType Type);
  };
  CFlagScan flagScan(const CRoot &Root);
  /// Whether \p Operand, an erased sink's, is a value a call gives whose
  /// result the rows can take as a place: a call (or a local initialized by
  /// one) of a member function of a class that holds a phase flag (what the
  /// solver summarizes when nothing of a holder is named in the root).
  bool erasedFromCall(const Expr *Operand);
  /// Whether \p Root can have a sink in its code (\p bErased: an erased
  /// one), by the declarations the sinks are written in (its owner one of
  /// them), before its code is scanned; true where a sink is in a default
  /// argument or a default member initializer (code of other roots too) and
  /// of a default member initializer's root.
  bool flagSinkMayBeIn(const CRoot &Root, bool bErased = false);
  bool bFlagSinkOwnersKnown = false;
  /// The roots the phase rows' gate was asked of and exited, by owner and
  /// kind (rowsOf): their exits are recorded at the end of the run with the
  /// answer that holds then (recordGates).
  std::map<std::pair<const Decl *, unsigned>, CRoot> GateRoots;
  void recordGates();
  bool bFlagSinkAnywhere = false;
  llvm::DenseSet<const Decl *> FlagSinkOwners, ErasedSinkOwners;
  /// The classes known to hold no member the phase rows follow.
  llvm::DenseSet<const clang::CXXRecordDecl *> HoldsNoEntries;
  /// Of the phase rows: whether \p Type is a listed container or a holder
  /// (or a container of holders) of members they follow: what a cast that
  /// takes const away to it gives (phaseScoped's CastTo), and what a getter
  /// whose body the solver summarizes gives a view of (solutionOfCallee).
  bool phaseFollowsType(QualType Type);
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
  std::map<std::pair<const void *, unsigned>, std::optional<EGate>>
      PhaseScoped;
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
/// declaration, a template's pattern; the roots isVerifiedRoot takes.
std::optional<EExclusion> notVerified(const CRoot &Root,
                                      const SourceManager &SM);

} // namespace clang::tidy::malterlib::flow

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWENGINE_H
