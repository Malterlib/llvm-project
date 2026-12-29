//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWSOLVER_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWSOLVER_H

#include "FlowCells.h"
#include "FlowContracts.h"
#include "FlowIR.h"
#include "clang/AST/ASTContext.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/IntrusiveRefCntPtr.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/SmallVector.h"
#include <functional>
#include <map>
#include <memory>
#include <vector>

namespace clang::tidy::malterlib::flow {

/// The operand index the leave visitor is given for an instruction's Target
/// (the place an `addr` forms the address of, a glvalue's conversion).
inline constexpr unsigned TargetOperand = ~1u;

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
  /// Adds each of \p More (in any order) as add does, at once: sorted and
  /// merged, not inserted one by one (a value of many targets).
  void addAll(llvm::SmallVectorImpl<CTarget> &More);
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

/// What a cell holds in a state: a value that never changes, which the states
/// that hold it share. A state is copied at each block and joined at each place
/// where paths meet, with every cell in it, and most of them hold what they
/// did.
class CHeldValue {
public:
  /// None yet: of an entry that is made and then given its value.
  CHeldValue() = default;
  CHeldValue(CValue Value);
  const CValue &operator*() const { return Node->Value; }
  const CValue *operator->() const { return &Node->Value; }
  bool sameAs(const CHeldValue &Other) const { return Node == Other.Node; }
  /// How many of its targets are places (CSolverOptions::TargetCap).
  unsigned places() const { return Node->nPlaces; }

  /// The last join of each cell. The states along a loop hold the same values,
  /// so the next is most often the same join again.
  struct CJoin;
  using CLastJoins = llvm::DenseMap<unsigned, CJoin>;
  /// Joins \p Other, of the cell \p Cell too, into this; whether it changed.
  bool join(const CHeldValue &Other, unsigned Cell, CLastJoins &Last);

private:
  struct CNode : llvm::RefCountedBase<CNode> {
    CValue Value;
    unsigned nPlaces = 0;
  };
  llvm::IntrusiveRefCntPtr<const CNode> Node;
};
struct CHeldValue::CJoin {
  CHeldValue Into, From, Result;
  bool bChanged = false;
};

/// The cells of a state with what each holds, which copies of the state share
/// until one of them changes: most blocks change few cells, or none.
class CHeldCells {
public:
  using CMap = llvm::DenseMap<unsigned, CHeldValue>;
  const CMap &operator*() const { return Node ? Node->Map : none(); }
  const CMap *operator->() const { return &**this; }
  /// The cells, to be changed. (What was found in them before isn't in these.)
  CMap &change() {
    if (!Node)
      Node = llvm::makeIntrusiveRefCnt<CNode>();
    else if (Node->UseCount() > 1)
      Node = llvm::makeIntrusiveRefCnt<CNode>(*Node);
    return Node->Map;
  }
  bool sameAs(const CHeldCells &Other) const { return Node == Other.Node; }

private:
  struct CNode : llvm::RefCountedBase<CNode> {
    CMap Map;
  };
  static const CMap &none();
  llvm::IntrusiveRefCntPtr<CNode> Node;
};

/// The state at a point (SOLVER.md §2, CONTRACTS.md §1.C).
struct CState {
  bool bReached = false;
  /// Of the EXACT cells, what each holds; a cell without an entry holds its
  /// initial content. OPEN cells are the root's, not the state's.
  CHeldCells Cells;
  llvm::DenseMap<unsigned, CValue> Registers;
  /// The places whose initialization has run on every path (sorted): set
  /// by a `decl`, an `initdone` and an initializing store. What the one
  /// predicate "has its value" reads (hasItsValue, CONTRACTS.md §2.5.0).
  llvm::SmallVector<unsigned, 4> Given;
  /// A suspension may have run since the root's entry: a load of an OPEN
  /// cell is stale.
  bool bSuspended = false;
};



struct CSolverOptions {
  /// A target set with more places than this becomes `unknown`.
  unsigned TargetCap = 64;
  /// A place made with a path longer than this ends in `Any`, "somewhere
  /// inside the prefix": in memory, since no cell-kind object is nested
  /// deeper (CONTRACTS.md §1.C.1).
  unsigned PathLimit = CellDepthLimit;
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
  /// Of the cell-kind frame objects (CONTRACTS.md §1.C): how many, how many
  /// OPEN, by the row of the table that took each first.
  unsigned CellObjects = 0;
  unsigned OpenObjects = 0;
  /// The frame objects that would be of a cell kind but are nested deeper
  /// than K (memory, CONTRACTS.md §1.C.1).
  unsigned DeepObjects = 0;
  /// The frame objects that would be of a cell kind but have more cells than
  /// CellCountLimit (memory); of the objects of a cell kind or too large, how
  /// many have at most each power of two of cells, the most cells one has
  /// and its declaration (CCellPlan).
  unsigned LargeObjects = 0;
  std::map<unsigned, unsigned> CellsUpTo;
  unsigned MaxObjectCells = 0;
  SourceLocation MaxObjectCellsAt;
  /// The objects only C3 takes (no instruction of the table does), and of
  /// them the coroutine pointer locals loaded after a suspension.
  unsigned OnlyByC3 = 0;
  unsigned PointersOnlyByC3 = 0;
  std::map<std::string, unsigned> TakenBy;
  /// The debug assertion: values that have an EXACT cell as a target (a
  /// defect of the pass, never patched in the solver), and where.
  unsigned ExactTargets = 0;
  std::vector<SourceLocation> ExactTargetsAt;
  /// Of the pointer locals of coroutines loaded where a suspension may have
  /// run before: how many, how many EXACT.
  unsigned PointersAfterSuspension = 0;
  unsigned PointersAfterSuspensionExact = 0;
  /// Of those that are OPEN: the object and what took it.
  std::vector<std::pair<SourceLocation, std::string>> OpenPointersAt;
  /// How often a block was taken again because an OPEN cell it loads grew.
  unsigned OpenRequeues = 0;
  /// The cell-kind objects given to a `co_return`'s promise call, and of
  /// them those row 8 (d) exempts.
  unsigned CoreturnArguments = 0;
  unsigned CoreturnExempt = 0;
  /// The range-based `for`s' `__begin` and `__end` objects, how many are
  /// OPEN, and by what: the row and the callee of the instruction that took
  /// each first (SOLVER.md §9's limits).
  unsigned RangeForObjects = 0;
  unsigned RangeForOpen = 0;
  std::map<std::string, unsigned> RangeForOpenBy;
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
  /// The solution of the default \p Key (its expression) of \p Declared (a
  /// field or a parameter) that no root is of: the declaration's own
  /// initializer a use in braces didn't name (an implicit default constructor's
  /// plain initializers, LOWERING.md §5.3), or one clang rewrote for a use,
  /// which the use applies (D8).
  virtual const CFlowSolver *solutionOfDefault(const Decl *Declared,
                                               const void *Key) {
    return nullptr;
  }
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

  /// The value the root returns: the join of every `ret`.
  const CValue &returned() const;
  /// Prints, of each cell-kind frame object, EXACT or OPEN and what took it
  /// (DebugLowering `cells`).
  void dumpCells(llvm::raw_ostream &Out, const SourceManager &SM) const;

  /// Prints the state at each test point, and where the root returns when
  /// it has points (SOLVER.md §8).
  void dumpPoints(llvm::raw_ostream &Out, const SourceManager &SM) const;
  /// Prints \p State: each EXACT cell with an entry by what it holds, each
  /// OPEN cell the root stored into (the temporaries only with \p
  /// bTemporaries), what has its value.
  void dumpState(const CState &State, llvm::raw_ostream &Out,
                 const SourceManager &SM, bool bTemporaries) const;

  const CSolverStats &stats() const;
  const CFunctionIR &ir() const;

  /// The text of a value, of a place, as the dump shows them.
  std::string valueText(const CValue &Value, const SourceManager &SM) const;
  std::string placeText(unsigned Place) const;

  /// The queries of the rules (CONTRACTS.md §2.11), on the solver's states.
  /// \p Visit is called, in the replay after the fixpoint, with each reached
  /// instruction and the state before it (once per instruction a way
  /// reaches; a block reached on no way is never visited). Set before
  /// solve().
  void setVisitor(
      std::function<void(unsigned Block, unsigned Index, CState &S)> Visit);
  /// Called, in the replay, by THE table of what each instruction does with
  /// an operand that may carry a view (CONTRACTS.md §2.5.0, after the third
  /// audit), for each operand the instruction LEAVES with (an integer, bytes,
  /// a bit cast, arithmetic, every way out of the frame: an argument of a
  /// call, by value too; a store into what isn't a pointer-typed EXACT cell;
  /// `ret` of the root, `rampret`; the closure that leaves; an `unknown`'s
  /// operands), with what that operand carries (carried); also where the
  /// target cap cut places of a value (\p Operand ~0u), and, with \p
  /// bFollowed, for a value FOLLOWED into a pointer-typed EXACT cell, which
  /// keeps the places it shows and not what its operand names. Set before
  /// solve().
  /// \p Own is the operand's own value, as the callee sees it (a reference
  /// to const: a const view).
  void setLeaveVisitor(std::function<void(unsigned Block, unsigned Index,
                                          unsigned Operand, CState &S,
                                          const CValue &Own,
                                          const CValue &Carried,
                                          bool bFollowed)>
                           Visit);
  /// THE targets a value carries out of the frame: its own, and of each
  /// frame object of a cell kind it names (an aggregate copied or given
  /// whole, a reference member's slot), what every cell of it holds. An
  /// integer made from a pointer carries its targets, but never as a view
  /// (a view leaves where it is converted).
  CValue carried(CState &S, const CValue &Value);
  /// In a visit: the value of \p Operand, and what the places of \p From
  /// hold, in \p S; the source rows also by \p Named, the declarations the
  /// operand loaded from names (namedDeclarations).
  CValue valueOf(CState &S, const COperand &Operand);
  CValue load(CState &S, const CValue &From,
              llvm::ArrayRef<const Decl *> Named = {});
  /// THE predicate "has its value" (CONTRACTS.md §2.5.0), asked by every
  /// read: whether \p Place's initialization has run on every way to \p S.
  /// Memory has it; a frame object once its declaration, or a store that
  /// initializes it or a part it is in, has run; in a constructor, a part of
  /// `This` once its initializer has run, and nothing of `This` while a base
  /// isn't made yet (in a base's initializer); in a default member
  /// initializer's root nothing of `This`.
  bool hasItsValue(const CState &S, unsigned Place) const;
  /// Whether a load of the EXACT cell \p Place may read it while it holds
  /// no value yet (a frame object declared without an initializer, read
  /// before any store on some way to the load), on the solved states.
  bool readWithoutValue(unsigned Place) const;
  /// Whether a load of a place in the temporary \p Place is in, or a call
  /// given it, may find it without its value, on the solved states where that
  /// load or call is (a temporary named in its own initializer through the
  /// reference that extends it). One that isn't had its value wherever it was
  /// used, whatever the state a value read from it is asked in later (after a
  /// branch that made it on one way only).
  bool temporaryUsedWithoutValue(unsigned Place) const;
  /// The place \p Path names from \p Place (a member of an object), made
  /// as the solver makes the places of its transfers.
  unsigned stepped(unsigned Place, llvm::ArrayRef<CStep> Path);
  /// The place \p Place, made as the solver makes its places (a seed's
  /// place in a closure's root, CClosureSeeds::Handles).
  unsigned interned(const CPlace &Place);
  /// THE declarations the place operand \p Operand names by its last step,
  /// from the IR's steps (CONTRACTS.md §2.5.0), whatever the solver knows of
  /// the object: of a place its declarationNamed; of a register, what each
  /// instruction defining it names: a member step its member, a conditional
  /// move what its arms name, the address of a place or a pointer
  /// conversion of one what the place names. Each row is keyed by them.
  void namedDeclarations(const COperand &Operand,
                         llvm::SmallVectorImpl<const Decl *> &Out) const;
  /// A place of the solver (the IR's places first, with their ids), and its
  /// type.
  const CPlace &place(unsigned Place) const;
  QualType placeType(unsigned Place) const;
  /// The place that holds \p Place directly (-1 of a root).
  int parentOf(unsigned Place) const;
  /// Whether the local \p Local (a place of it, or a part of it) was given
  /// to a call that gives it back by its declaration (givesArgumentBack),
  /// whose result is an lvalue reference or a pointer: what the result
  /// designates may be it.
  bool givenBackLocal(const Decl *Local) const;
  /// Of KeptConstParameters (CFunctionIR::bLentByDeclaration): what the
  /// object at \p Place designates because a constructor or a non-static
  /// member function was given it on a parameter declared
  /// `DMibKeepsArgument` (the object keeps the argument as long as it lives:
  /// the argument itself, or of a parameter whose type names a template
  /// parameter what a copy of its value refers to); null when nothing.
  const CValue *keptBy(unsigned Place) const;
  /// How often what keptBy tells has changed: what was worked out from it holds
  /// while this is the same.
  unsigned keptVersion() const;
  /// The instruction of the site \p Site an `unknown` target names (its id),
  /// or null.
  const CInstruction *siteInstruction(unsigned Site) const;
  /// Whether \p Place names one EXACT cell (an object the pass decided is
  /// never taken).
  bool isExact(unsigned Place) const;
  /// The cells pass's record of the object \p Place is the root of (or a
  /// part of), or null: what took it first and whether anything else did
  /// (read by the entries rule, CONTRACTS.md §2.3 P6 design (b)).
  const CCellObject *cellObject(unsigned Place) const;
  /// A function a `Function` target names.
  const FunctionDecl *functionOf(CTarget Target) const;
  /// Whether what the owner at \p Place refers to through its own place's
  /// `Deref` is its own object: a member or another object that isn't a
  /// frame owner of the shared, weak or `pointer` kind (as before), or a
  /// frame one made from a new object (the positive proof; one set by a call's
  /// result, an out-parameter, a
  /// swap, a by-value parameter can't be told: not the own object).
  bool ownerOwnsOwn(unsigned Place) const;

  class CImpl;

private:
  std::unique_ptr<CImpl> Impl;
};

/// Whether a result of \p Type can refer to whatever it was given, by any
/// representation (CONTRACTS.md §1.C.1): a pointer, a reference, a handle,
/// an integer of pointer width.
bool refersUntyped(QualType Type, ASTContext &Context, CTypeSummary *Types);

/// Whether the result of a call of \p Callee made as \p Form, of type
/// \p ResultType, by the contract \p Contract, can refer to what its operand
/// \p iOperand gives when that is the address of objects of the types
/// \p Objects (CONTRACTS.md §1.C.1, Calls): the solver's transfer of a call,
/// and the cells pass for an operand it lets a call be given (row 8 (f)).
bool resultMayReferToOperand(const CContractResolver &Contracts,
                             const CCallContract &Contract,
                             const FunctionDecl *Callee, ECallForm Form,
                             QualType ResultType, unsigned iOperand,
                             llvm::ArrayRef<QualType> Objects,
                             ASTContext &Context, CTypeSummary *Types);

} // namespace clang::tidy::malterlib::flow

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWSOLVER_H
