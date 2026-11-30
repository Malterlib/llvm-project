//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWSOLVER_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWSOLVER_H

#include "FlowContracts.h"
#include "FlowIR.h"
#include "clang/AST/ASTContext.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/SmallVector.h"
#include <map>
#include <memory>
#include <vector>

namespace clang::tidy::malterlib::flow {

/// What a target is (SOLVER.md §1).
enum class ETarget : uint8_t { Place, Null, Uninit, Function, Unknown };

/// One target of a value: a place, `null`, `uninit`, a function or what
/// can't be told, with whether the view can change what it shows (Mut).
/// Encoded in 32 bits: the id, the kind, the Mut bit.
struct CTarget {
  uint32_t Bits = 0;
  static CTarget make(ETarget Kind, uint32_t Id, bool bMut) {
    return {(Id << 4) | (static_cast<uint32_t>(Kind) << 1) | (bMut ? 1u : 0u)};
  }
  ETarget kind() const { return static_cast<ETarget>((Bits >> 1) & 7); }
  uint32_t id() const { return Bits >> 4; }
  bool mut() const { return Bits & 1; }
  /// The target without its Mut bit, which identifies it.
  uint32_t identity() const { return Bits >> 1; }
  CTarget withMut(bool bMut) const { return {(Bits & ~1u) | (bMut ? 1u : 0u)}; }
};

/// A value (CONTRACTS.md §1): its targets, the kept-callable origins, the
/// held places, and whether it was made before a suspension.
struct CValue {
  /// Sorted by identity, each once; a target that may change what it shows
  /// on one path may on the join.
  llvm::SmallVector<CTarget, 2> Targets;
  /// The kept-callable origins (list C) and the places a bound call holds,
  /// each sorted; no contract of this milestone makes them.
  llvm::SmallVector<uint32_t, 0> Kept;
  llvm::SmallVector<uint32_t, 0> Holds;
  bool bStale = false;

  bool empty() const { return Targets.empty() && Kept.empty() && Holds.empty(); }
  void add(CTarget Target);
  /// Joins \p Other into this; whether it changed.
  bool join(const CValue &Other);
  bool operator==(const CValue &Other) const {
    if (Targets.size() != Other.Targets.size() || bStale != Other.bStale ||
        Kept != Other.Kept || Holds != Other.Holds)
      return false;
    for (unsigned i = 0; i < Targets.size(); ++i)
      if (Targets[i].Bits != Other.Targets[i].Bits)
        return false;
    return true;
  }
};

/// What the environment has of one private place (SOLVER.md §2).
struct CEntry {
  /// The place's value. When bWhole, also that of every subplace (in the
  /// same object) without an entry of its own; otherwise added to what they
  /// and it would hold without it.
  CValue Value;
  /// Of a copy: the places (sorted) whose subplaces' initial contents, or
  /// what their declarations say of memory, the subplaces of this one hold
  /// in place of Value (a memberwise copy, SOLVER.md §3).
  llvm::SmallVector<unsigned, 1> Sources;
  bool bWhole = false;
};

/// The state at a point (SOLVER.md §2).
struct CState {
  bool bReached = false;
  /// Only private places have entries: a frame object whose address hasn't
  /// left (CONTRACTS.md §1.A).
  llvm::DenseMap<unsigned, CEntry> Env;
  llvm::DenseMap<unsigned, CValue> Registers;
  /// The parts of `This` whose initializer has run on every path.
  llvm::SmallVector<unsigned, 4> HasValue;
  /// The frame objects (roots) that have left on some path: memory from
  /// then on.
  llvm::DenseSet<unsigned> Left;
  /// The frame objects a const view of has left: they keep their contents,
  /// and may come back from any call whose result can refer to them.
  llvm::DenseSet<unsigned> Exposed;
};

/// The limits of the solver: neither is a cap on the work; each hit is
/// counted (SOLVER.md §4).
struct CSolverOptions {
  /// A target set with more places than this becomes `unknown`, and its
  /// places leave.
  unsigned TargetCap = 64;
  /// A place made with a path longer than this ends in `Any`, "somewhere
  /// inside the prefix".
  unsigned PathLimit = 6;
};

/// What solving counted.
struct CSolverStats {
  unsigned Roots = 0;
  unsigned Blocks = 0;
  unsigned Instructions = 0;
  /// The most passes over one block of a root.
  unsigned MaxPasses = 0;
  SourceLocation MaxPassesAt;
  /// The most entries, and registers, a state at a block's entry had.
  unsigned MaxEntries = 0;
  unsigned MaxRegisters = 0;
  /// How often each limit was hit, and the first place of each.
  unsigned TargetCapHits = 0;
  unsigned PathLimitHits = 0;
  std::vector<SourceLocation> TargetCapAt;
  std::vector<SourceLocation> PathLimitAt;
  /// The defaults a use couldn't apply: one still being solved, or whose
  /// root couldn't be lowered.
  unsigned DefaultsUnsolved = 0;
  std::vector<SourceLocation> DefaultsUnsolvedAt;
  void merge(const CSolverStats &Other);
};

class CFlowSolver;

/// Gives the solved root of a default argument or a default member
/// initializer, by the identity a `default` instruction has, or null when
/// it has none (SOLVER.md §6).
class CDefaultSolutions {
public:
  virtual ~CDefaultSolutions();
  virtual const CFlowSolver *solutionOf(const void *Key) = 0;
};

/// The solver of one root: the forward dataflow of CONTRACTS.md §1 over its
/// IR, to the fixpoint. Calls are transfers by the callee's declaration
/// through \p Contracts.
class CFlowSolver {
public:
  CFlowSolver(const CFunctionIR &IR, ASTContext &Context,
              const CContractResolver &Contracts, CDefaultSolutions &Defaults,
              CSolverOptions Options = {});
  ~CFlowSolver();

  /// Solves the root; then the states are those of the fixpoint.
  void solve();
  /// Drops the states at the blocks' entries, keeping the exit state and
  /// what is returned: what a default's use needs of it.
  void release();

  /// The state where the root returns: at the end of its exit block.
  const CState &exitState() const;
  /// The value the root returns: the join of every `ret`.
  const CValue &returned() const;

  /// Prints the state at each test point, and where the root returns when
  /// it has points (SOLVER.md §8).
  void dumpPoints(llvm::raw_ostream &Out, const SourceManager &SM) const;
  /// Prints \p State: each place with an entry by what it holds (the
  /// temporaries only with \p bTemporaries), what has left, what has its
  /// value.
  void dumpState(const CState &State, llvm::raw_ostream &Out,
                 const SourceManager &SM, bool bTemporaries) const;

  const CSolverStats &stats() const;
  const CFunctionIR &ir() const;

  /// The text of a value, of a place, as the dump shows them.
  std::string valueText(const CValue &Value, const SourceManager &SM) const;
  std::string placeText(unsigned Place) const;

  class CImpl;

private:
  std::unique_ptr<CImpl> Impl;
};

} // namespace clang::tidy::malterlib::flow

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWSOLVER_H
