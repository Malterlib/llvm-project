//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_ORIGINFLOW_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_ORIGINFLOW_H

#include "ThreadLocalUtils.h"
#include "ValueFlow.h"
#include "clang/AST/Expr.h"
#include "clang/AST/StmtCXX.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/MapVector.h"
#include "llvm/ADT/SmallVector.h"
#include <optional>
#include <utility>

namespace clang::tidy::malterlib {

/// What a capture of a lambda is to the flow (CThreadLocalData::CCaptured).
using CCaptured = CThreadLocalData::CCaptured;

/// What the flow of a coroutine follows (runOriginFlow): which expressions
/// give the data, where its evaluation obtains it (rootAt), which variables
/// can hold it, and which of what the coroutine is given holds it from the
/// start. Each use, after a suspension, of what was obtained before it is
/// told. Of the thread-local data, CThreadLocalData tells it; of what is
/// borrowed from a parameter declared `DMibStaticStorage` by leaving
/// containment, the static parameter check.
class COriginModel {
public:
  virtual ~COriginModel() = default;
  virtual ASTContext &context() const = 0;
  /// The walk of provenance its roots are asked on (CProvenance).
  virtual const CProvenance &provenance() const = 0;
  /// Whether a variable of \p Type can hold the data, which the flow tracks.
  virtual bool refers(QualType Type) const = 0;
  /// Whether a pointer or a reference to \p Type, as a parameter, or the
  /// object of a member function of it, refers to the data from the start.
  virtual bool isType(QualType Type) const = 0;
  /// Whether \p Type is a scope whose lifetime across a suspension is told,
  /// and whether \p Record is one the coroutine runtime suspends with it.
  virtual bool isScopeType(QualType Type) const = 0;
  virtual bool isHandler(const CXXRecordDecl *Record) const = 0;
  /// The local, not a reference, a local reference is bound to (boundLocal).
  virtual const VarDecl *boundLocal(const VarDecl *Reference) const = 0;
  /// What \p Capture, made with \p Init, is (CCaptured).
  virtual CCaptured capturedBy(const LambdaCapture &Capture,
                               const Expr *Init) const = 0;
  /// Whether what \p E is at \p Level is the data.
  virtual bool isDataAt(const Expr *E, unsigned Level) const = 0;
  /// Whether the glvalue \p E is the data, and whether the pointer \p E
  /// points into it, of the range of a loop.
  virtual bool isData(const Expr *E) const = 0;
  virtual bool pointsTo(const Expr *E) const = 0;
  /// What \p E is to the data at \p Level: a root, where its evaluation
  /// obtains it, or what the flow follows on, or where it ends.
  virtual EReach rootAt(const Expr *E, unsigned Level) const = 0;
  /// Whether \p E gives the data by itself, of which a coroutine with none is
  /// not followed.
  virtual bool givesData(const Expr *E) const = 0;
  /// Whether \p E, a call or a construction, is a boundary decided by its
  /// declaration: its result is made only of what its operands that can
  /// carry the data carry (true), or of none of it (false), never of what a
  /// body does; none of a call followed by provenance.
  virtual std::optional<bool> callBoundary(const Expr *) const {
    return std::nullopt;
  }
  /// Whether the operand \p E can carry the data, of the boundaries and the
  /// escapes.
  virtual bool carries(const Expr *) const { return false; }
  /// Whether storing the data where the flow doesn't follow it, giving it as
  /// an out-parameter, capturing a local that holds it by reference, or
  /// assigning it in a closure, is told (COriginFlow::Escapes).
  virtual bool reportsEscapes() const { return false; }
  /// Whether \p Call, given what the data is obtained from, can give the
  /// data back through what it is given as an out-parameter.
  virtual bool givesThrough(const Expr *) const { return false; }
  /// Whether a copy of the glvalue \p E obtains the data, a record copied
  /// from what holds it by containment.
  virtual bool copies(const Expr *) const { return false; }
  /// Whether records, which refers can tell can hold the data, are followed
  /// as tracked variables are: a member of one read by what the variable
  /// holds, and a use of one as a glvalue uses what its parts refer to.
  virtual bool tracksRecords() const { return false; }
  /// Sets whether `this` is a copy of the object (CThreadLocalData).
  virtual void setObjectCopied(bool Copied,
                               const DeclContext *In = nullptr) const = 0;
};

/// A temporary of a scope type that is alive: what makes it, and the use of
/// the default it is evaluated for.
using COriginTemporary = std::pair<const Expr *, const Stmt *>;

/// What the flow of a coroutine tells (runOriginFlow).
struct COriginFlow {
  /// The levels of what an expression is made of, as reach has them.
  static constexpr unsigned NumLevels = 3;
  /// Whether it ran: not of a coroutine without a body, a control flow, or
  /// anything that can hold or give the data.
  bool Ran = false;
  /// The keys of what a value refers to the data by: the tracked variables,
  /// then the object at This when TracksThis, then, from nTracked, the
  /// expressions that give the data, KeyRoots.
  llvm::SmallVector<const VarDecl *, 8> Variables;
  unsigned This = 0;
  bool TracksThis = false;
  unsigned nTracked = 0;
  llvm::SmallVector<const Expr *, 4> KeyRoots;
  /// Of each tracked variable, what gives it a value.
  llvm::SmallVector<llvm::SmallVector<const Expr *, 2>, 8> Definitions;
  /// The scopes that are variables, or the copy of the object a lambda
  /// captures, and those alive at a suspension; the temporaries of a scope
  /// type alive at one.
  struct CScope {
    const VarDecl *Variable = nullptr;
    const LambdaExpr *ObjectCopy = nullptr;
  };
  llvm::SmallVector<CScope, 2> Scopes;
  llvm::DenseSet<unsigned> ScopesAlive;
  llvm::DenseSet<COriginTemporary> TemporariesAlive;
  /// The loops over the data whose bodies suspend where that can be reached,
  /// and the variables of each loop, by the loop.
  llvm::SmallVector<const CXXForRangeStmt *, 2> SuspendingLoops;
  llvm::DenseMap<const VarDecl *, const CXXForRangeStmt *> Loops;
  /// The first use of what each key refers to after a suspension that came
  /// after it was obtained, in the order of the source, and the name used.
  llvm::MapVector<unsigned, std::pair<SourceLocation, const NamedDecl *>>
      FirstUses;
  /// Of a model that reports escapes, where the data of a key is stored
  /// where it isn't followed (COriginModel::reportsEscapes).
  struct CEscape {
    const Expr *At;
    unsigned Key;
  };
  llvm::SmallVector<CEscape, 2> Escapes;
};

/// The flow of \p Function, a coroutine, also the call operator of \p
/// Lambda, of the data \p Model tells, into \p Out: by the control flow, what
/// each value and each tracked variable refers to the data by, and whether
/// it was obtained before a suspension it is used after.
void runOriginFlow(const FunctionDecl *Function, const LambdaExpr *Lambda,
                   const COriginModel &Model, COriginFlow &Out);

} // namespace clang::tidy::malterlib

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_ORIGINFLOW_H
