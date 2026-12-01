//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWCONTRACTS_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWCONTRACTS_H

#include "FlowIR.h"
#include "clang/AST/Decl.h"
#include "llvm/ADT/SmallVector.h"

namespace clang::tidy::malterlib::flow {

class CTypeSummary;

/// What a call does with one of its arguments (CONTRACTS.md §1).
enum class ETransfer : uint8_t {
  /// By value: a copy, which the callee has as its own.
  Copy,
  /// A reference or pointer to const: read; the callee keeps nothing.
  Read,
  /// A non-const reference or pointer, or the object of a member function
  /// that isn't const: what it designates may change, and so may what can be
  /// changed through it.
  Mutate,
  /// An rvalue reference: moved from, which changes it like Mutate.
  Move,
  /// It leaves: the callee may keep it, or give it to what it can't tell.
  Escape,
};

/// What a call's result is.
enum class EResult : uint8_t {
  /// Unknown, joined with what the arguments the result can refer to give.
  Unknown,
  /// The argument ResultArgument as it was given: a recognised move or
  /// forward, `addressof`.
  Argument,
};

struct CArgumentContract {
  ETransfer Transfer = ETransfer::Escape;
  /// Whether the result can refer to what this argument gives.
  bool bResultMayRefer = true;
  /// Whether the callee may keep it beyond the call (CONTRACTS.md §2.5.0,
  /// after the third audit): it leaves (no parameter), the result or the
  /// object made or called on can hold it, the callee is asynchronous (it
  /// gives a future), or it is declared to keep a function or the argument.
  bool bMayKeep = true;
};

/// How the call is made, which tells what its operands are.
enum class ECallForm : uint8_t {
  /// A call: the operands are the arguments, the object first of a member
  /// function with an implicit object.
  Call,
  /// A constructor: the operands are the arguments; the object it makes is
  /// its result.
  Construct,
  /// A destructor: the one operand is the object.
  Destroy,
};

/// What a call does (CONTRACTS.md §1).
struct CCallContract {
  /// Whether the callee is known. A call of one that isn't lets every
  /// argument leave, gives what can't be told, and can change whatever has
  /// left.
  bool bResolved = false;
  /// Of each operand, in the order the IR has them.
  llvm::SmallVector<CArgumentContract, 4> Arguments;
  EResult Result = EResult::Unknown;
  unsigned ResultArgument = 0;
};

/// The one way the solver learns what a call does: from the callee's
/// declaration. The interface gives no way to a callee's body, and its
/// implementations don't take one (no-syntax-lint.sh).
class CContractResolver {
public:
  virtual ~CContractResolver();
  /// The contract of a call of \p Callee made as \p Form with \p nOperands
  /// operands.
  virtual CCallContract contractOf(const FunctionDecl *Callee,
                                   unsigned nOperands,
                                   ECallForm Form) const = 0;
  /// Whether the result of a call of \p Callee made as \p Form can refer
  /// to an object of type \p Object it wasn't given in this call (a frame
  /// object a const view of has left before, CONTRACTS.md §1.A).
  virtual bool resultMayReferTo(const FunctionDecl *Callee, ECallForm Form,
                                QualType Object) const = 0;
  /// The type summary the contracts read, if any.
  virtual CTypeSummary *types() const { return nullptr; }
  /// A source row of the contract table (CONTRACTS.md §2, cell (1)): whether
  /// a load of a place declared as \p Declared (a variable, a parameter, a
  /// member) gives a `Synthetic` of the kind set in \p Kind, instead of what
  /// the place holds. \p bMember: the declaration is named by a member step
  /// (a block's by-copy capture is a member named by its variable).
  virtual bool loadSource(const Decl *Declared, ESynthetic &Kind,
                          bool bMember = false) const {
    return false;
  }
  /// Whether a call of \p Callee, or with \p bAwaited an await of a call of
  /// it, gives a `Synthetic` of the kind set in \p Kind.
  virtual bool callSource(const FunctionDecl *Callee, bool bAwaited,
                          ESynthetic &Kind) const {
    return false;
  }
};

/// The contracts of declarations that carry no annotation, and the
/// language's own (CONTRACTS.md §1): by value a copy, a reference or pointer
/// to const a read, a non-const reference, pointer or object may change, an
/// rvalue reference is moved from, an argument with no parameter leaves; the
/// result is unknown, joined with what the arguments give when its type can
/// refer to them. The standard moves, forwards and `addressof`, and the
/// MoveFunctions and ForwardFunctions options, give their argument.
class CDefaultContracts : public CContractResolver {
public:
  /// \p Types answers whether a result can refer to what an argument gives;
  /// without it, every result type but `void`, arithmetic, enumeration and
  /// `nullptr_t` can.
  explicit CDefaultContracts(CTypeSummary *Types = nullptr) : Types(Types) {}
  CCallContract contractOf(const FunctionDecl *Callee, unsigned nOperands,
                           ECallForm Form) const override;
  bool resultMayReferTo(const FunctionDecl *Callee, ECallForm Form,
                        QualType Object) const override;
  CTypeSummary *types() const override { return Types; }

private:
  /// Whether a result of type \p Result can refer to what an argument given
  /// to a parameter of type \p Given gives: of a pointer or reference
  /// parameter what it points to, of one by value what it holds.
  bool resultMayRefer(QualType Result, QualType Given) const;
  CTypeSummary *Types;
};

} // namespace clang::tidy::malterlib::flow

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWCONTRACTS_H
