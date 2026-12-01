//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// The contract table's rows (CONTRACTS.md §2) as data, and the one generic
// evaluation of them on the solver's states: the source rows the solver
// asks at loads and calls (CRowContracts), the sink and leaving rows the
// verification query asks at each instruction (verifyRows), and the credit
// queries of the crediting checks. No code here looks at a statement or an
// expression (no-syntax-lint.sh): what a row needs is in the IR.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWRULES_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWRULES_H

#include "FlowContracts.h"
#include "FlowSolver.h"
#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/STLFunctionalExtras.h"
#include <optional>

namespace clang::tidy::malterlib::flow {

/// An annotation the contract table has rows of.
enum class EAnnotation : uint8_t {
  /// `DMibStaticStorage` (CONTRACTS.md §2.5).
  StaticStorage,
};

/// The cell of the table a row is in (CONTRACTS.md §2).
enum class ECell : uint8_t {
  /// (1) What reading a declaration that carries it gives.
  Source,
  /// (2) Where a flow into it is checked, and what must be proven there.
  Sink,
  /// (3) How a call maps arguments to its result.
  Call,
  /// (4) What counts as leaving, and what is reported then.
  Leaving,
};

/// Where a row applies, by its cell.
enum class ESite : uint8_t {
  // Sources (1).
  /// A load of the declaration after it has its value.
  Load,
  /// A call of a function annotated on its result.
  CallResult,
  /// An await of a call of a coroutine annotated on its result whose result
  /// type is a future.
  AwaitResult,
  // Sinks (2), CONTRACTS.md §2.0.2.
  /// An initialization or an assignment of the declaration: a variable's
  /// initializer, a member initializer, a default member initializer (in
  /// every constructor that uses it), a field of an aggregate or braced
  /// initialization, an assignment through a structured binding.
  Store,
  /// An argument bound to an annotated parameter at a direct call or a
  /// construction, also a default argument where it is written.
  Argument,
  /// A `return` of a function annotated on its result.
  Return,
  /// A `co_return` of a coroutine annotated on its result, by the promise's
  /// `return_value` parameter.
  Coreturn,
  /// An argument of an actor call the binder models, bound to an annotated
  /// parameter of the member function it runs (§2.0.4): of a temporary bound
  /// call, and of `f_BindByValue`, the value given; of a kept bound call by
  /// reference, only an lvalue naming a declaration annotated alike.
  BoundArgument,
  // Call (3).
  /// A parameter is checked at the call (the Argument sink); a result as a
  /// source; never through `DMibReturnsPart`.
  CallParameter,
  // Leaving (4).
  /// A non-const view of the annotated slot given to a call that may change
  /// what it is given, or keep it, returned, or stored where it isn't
  /// followed: Unfollowed.
  MutableViewEscapes,
  /// A pointer formed to a function with an annotated parameter anywhere but
  /// as the callee of a direct call or the target of an actor call the
  /// binder models, or to an annotated data member (§2.0.3).
  PointerFormation,
};

/// What a sink must prove of the value given.
enum class EProof : uint8_t {
  /// None of a value's targets is anything but `static(P)` (§2.0.1) or null.
  StaticOrNull,
};

/// One row of the contract table.
struct CRow {
  EAnnotation Annotation;
  ECell Cell;
  ESite Site;
  /// Of a source: the kind of `Synthetic` it gives.
  ESynthetic Gives = ESynthetic::Static;
  /// Of a sink: what must be proven.
  EProof Proof = EProof::StaticOrNull;
};

/// The rows of `DMibStaticStorage`, as CONTRACTS.md §2.5 with §2.0 states
/// them.
llvm::ArrayRef<CRow> staticStorageRows();

/// Whether \p Declared carries \p Annotation as a row applies it: declared
/// so and not a misuse (§4). A coroutine's copy of a parameter is the
/// parameter.
bool carries(const Decl *Declared, EAnnotation Annotation);

struct CCaptureCredits;

/// The contracts of the default table with the source rows of \p Rows.
/// With \p Captures, a by-copy member of a closure whose call operator is const and
/// that every root that made it gave only what is static is a source of
/// `Synthetic(Static)` too: what the closure's body loads of it is what it
/// was made with (the capture's value where the lambda is made).
class CRowContracts : public CDefaultContracts {
public:
  CRowContracts(llvm::ArrayRef<CRow> Rows, CTypeSummary *Types,
                llvm::ArrayRef<llvm::StringRef> FutureTypes,
                const CCaptureCredits *Captures = nullptr)
      : CDefaultContracts(Types), Rows(Rows), FutureTypes(FutureTypes),
        Captures(Captures) {}
  bool loadSource(const Decl *Declared, ESynthetic &Kind,
                  bool bMember = false) const override;
  bool callSource(const FunctionDecl *Callee, bool bAwaited,
                  ESynthetic &Kind) const override;

private:
  llvm::ArrayRef<CRow> Rows;
  llvm::ArrayRef<llvm::StringRef> FutureTypes;
  const CCaptureCredits *Captures;
};

/// A finding of the verification query.
struct CRowFinding {
  enum class EKind : uint8_t {
    /// What is given to the declaration isn't proven (§2.5's Unproven).
    Unproven,
    /// A non-const view of its slot leaves (§2.5's Unfollowed).
    Unfollowed,
    /// It is read (handed out, copied with its object) before it has its
    /// value (§2.5's No value, §2.5.0: "has its value").
    NoValue,
    /// A pointer to a function (Declared) with a parameter (Parameter)
    /// annotated so is formed (§2.0.3).
    PointerToFunction,
    /// A pointer to an annotated data member (Declared) is formed.
    PointerToMember,
    /// A capture-less lambda whose call operator has a parameter (Parameter)
    /// annotated so is converted to a function pointer (Declared, the
    /// operator).
    PointerToLambda,
  };
  EKind Kind = EKind::Unproven;
  /// Where it is reported: the expression the IR's operand was lowered
  /// from, never looked into; null when there is none (then Anchor).
  const void *At = nullptr;
  SourceLocation Anchor;
  /// The annotated declaration: a member, a parameter, a variable, or a
  /// function for its result.
  const NamedDecl *Declared = nullptr;
  const NamedDecl *Parameter = nullptr;
};

/// The credit query of coroutine-reference-capture (CONTRACTS.md §2.11):
/// of each member of a closure, whether every value stored into it (a
/// by-copy capture's value, a by-reference capture's address) is static or
/// null on the solver's states; a captured annotated pointer is static.
struct CCaptureCredits {
  /// By the captured member's declaration: a lambda's FieldDecl, or the
  /// variable a block's by-copy capture is named by.
  llvm::DenseMap<const Decl *, bool> Static;
  /// By the captured member's declaration: whether every value a by-copy
  /// capture was made with, in the roots solved so far, is proven by the
  /// rule's proof (the closed list on value forms).
  llvm::DenseMap<const Decl *, bool> Proven;
  /// The one cross-root question of the hand-out rule (CONTRACTS.md §2.5.0,
  /// after the seventh audit): the record of the "has its value" questions
  /// the roots of the lambda class \p Closure, and of every closure made in
  /// them, ask (CVerification::asked).
  std::function<const llvm::DenseSet<const Decl *> *(const Decl *Closure)>
      RootAsks;
  /// While a root is verified for its record: where its questions go.
  llvm::DenseSet<const Decl *> *Asked = nullptr;
};

/// Sets on \p Solver, before it solves, the verification query of the sink
/// and leaving rows of \p Rows (CONTRACTS.md §2.5 cell (2), (4)): at each
/// sink instruction the value given is proven, on the solver's state, to
/// be what the row says (EXACT cells and values: an OPEN cell's contents and
/// `unknown` prove nothing); each failure is given to \p Report, once per
/// instruction and declaration.
/// With \p Credits, also the credit query of the captures into it.
void verifyRows(llvm::ArrayRef<CRow> Rows, CFlowSolver &Solver,
                ASTContext &Context, CTypeSummary *Types,
                std::function<void(const CRowFinding &)> Report,
                CCaptureCredits *Credits = nullptr);

/// Whether \p Place of \p Solver is `static(P)` (CONTRACTS.md §2.0.1): a
/// `Global` (not thread-local), `StaticLiteral` or `Synthetic(Static)` root,
/// or what a reference parameter annotated `DMibStaticStorage` refers to,
/// then containment steps only (a member that isn't a reference, an
/// element, a base, somewhere inside).
bool isStaticPlace(const CFlowSolver &Solver, unsigned Place);

/// Whether every target of \p Value is `static(P)` or null.
bool isStaticOrNull(const CFlowSolver &Solver, const CValue &Value);



} // namespace clang::tidy::malterlib::flow

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWRULES_H
