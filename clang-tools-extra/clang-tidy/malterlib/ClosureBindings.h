//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_CLOSUREBINDINGS_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_CLOSUREBINDINGS_H

#include "NamingUtils.h"
#include "clang/AST/ASTContext.h"
#include "clang/AST/DeclCXX.h"
#include "clang/AST/ExprCXX.h"
#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/BitVector.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/SmallVector.h"

/// What crosses into and out of the closures that run in place. A closure in
/// place is a root of its own in the flow engine, and its body is a part of the
/// body it is made in: every rule that lets something cross into one because it
/// is in place (closureInPlace) asks here what it is there, and reports the
/// crossing where that can't be told. A by-reference capture is the variable, a
/// by-copy or init capture what the variable holds, a parameter what the calls
/// give, the result what the returns give to the call it is of, also of a call
/// of a function that runs the closure (InPlaceCallees).
namespace clang::tidy::malterlib::flow {

/// The lambda expression of the closure class \p Closure.
const LambdaExpr *lambdaOfClosure(const CXXRecordDecl *Closure,
                                  ASTContext &Context);

/// Whether the lambda \p Closure is a part of the body it is written in
/// (calledOnlyInPlace, or run to completion where it is called,
/// awaitedWhereCalled): what the maker's solve gives its captures is its own;
/// else a capture is a boundary, decided by its declaration.
bool closureInPlace(const CXXRecordDecl *Closure, ASTContext &Context);

/// Whether no copy of an object of \p Closure can be read after that object
/// ended, by the body it is made in.
bool copiesEndFirst(const CXXRecordDecl *Closure, ASTContext &Context);

/// Whether closureInPlace is working out an answer: what it is asked meanwhile
/// can rest on the open question, so nothing that asks it may be remembered.
bool closuresOpen();

/// A call that runs a closure's body.
struct CClosureCall {
  const CallExpr *Site = nullptr;
  /// What it gives the call operator's parameters after an explicit object.
  llvm::SmallVector<const Expr *, 4> Arguments;
  /// Not of a function the closure is given to, whose arguments its own body
  /// makes (unless it is one that hands on the ones after the callable).
  bool bArgumentsTold = true;
  /// The closure in whose body the call is written, or null.
  const LambdaExpr *Within = nullptr;
  /// Whether the closure can run after the call too, before what it gives
  /// completes.
  bool bLater = false;
  /// Of a closure given to what runs it: which argument it is, and the object
  /// (the argument, what its address is taken of, or what the function object
  /// that is given is made of).
  int iGiven = -1;
  const Expr *Object = nullptr;
  /// Of a call of a function object that holds the closure and nothing else, a
  /// local or a parameter of a closure, only ever called: that object is the
  /// argument iGiven.
  bool bErased = false;
};

/// What crosses between a closure whose body is lowered where it runs and what
/// is around it, the way it is run, and who judges it (the definition's 3.3.7).
enum class EBoundary : uint8_t {
  /// What a parameter is given.
  Parameter,
  /// What a `return` gives.
  Result,
  /// What a `co_return` gives.
  Completion,
  /// A capture by reference: the name where the closure is written.
  CaptureByName,
  /// A capture by copy with a place of its own (a number, a pointer, a class).
  CaptureCopy,
  /// A capture that is a member of the closure object: an array, a pointer to
  /// member, a reference the object holds beyond the run it was made in.
  CaptureInObject,
};
enum class EWay : uint8_t {
  /// Called, awaited, through its name or a function object.
  Direct,
  /// Given to a function that calls it with the arguments after it
  /// (`std::invoke`).
  HandedOn,
  /// Given to a function that runs it, as the declaration says.
  Runner,
  /// The same, which declares that it gives what the closure gives.
  RunnerGivesResult,
  /// Called through a function object that holds it, which isn't followed.
  FunctionObject,
};
enum class EAnswer : uint8_t {
  /// The rules follow it through the lowered form.
  Followed,
  /// By a declaration or the type, on each side for itself.
  Declared,
};
/// THE function every boundary of a closure lowered where it runs goes through.
EAnswer boundaryAnswer(EBoundary Boundary, EWay Way);
EWay wayOf(const CClosureCall &Call);

/// Whether the call \p Call gives what the closure it runs gives, by the
/// declaration of its callee (DMibReturnsGivenFunctionResult).
bool givesResult(const CClosureCall &Call);

/// The calls of the call operator of the closure class \p Closure in the
/// function it is made in, wherever in it: in any spelling, in the closures
/// written there, of a generic one in the bodies its calls instantiate.
llvm::ArrayRef<CClosureCall> closureCalls(const CXXRecordDecl *Closure,
                                          ASTContext &Context);

/// How the bodies are asked.
enum class EClosuresAsked : uint8_t {
  /// Each closure that can be, lowered where it runs.
  Lowered,
  /// As they are written: every closure by its own root and none lowered.
  AsWritten,
  /// With what is lowered so far, while that is being decided.
  Deciding,
};
EClosuresAsked closuresAsked();
/// Which round of the decision asks (EClosuresAsked::Deciding).
unsigned closuresDecision();
inline bool closuresAsWritten() {
  return closuresAsked() == EClosuresAsked::AsWritten;
}

/// While it lives, the bodies are asked so. As written, splicedWhereCalled
/// answers false: what the engine then finds
/// is what it finds of a closure by its own root and of the body around it by
/// what they are declared. What is remembered of a body is remembered of each
/// way it is asked (bodyCache).
struct CClosuresAsWritten {
  explicit CClosuresAsWritten(EClosuresAsked Asked = EClosuresAsked::AsWritten);
  ~CClosuresAsWritten();
  CClosuresAsWritten(const CClosuresAsWritten &) = delete;
  CClosuresAsWritten &operator=(const CClosuresAsWritten &) = delete;

private:
  EClosuresAsked Before;
};

struct CFunctionIR;

/// While it lives, the body \p IR is of is solved: what is asked of the order
/// of its statements is read from it, not lowered again.
struct CBodySolved {
  explicit CBodySolved(const CFunctionIR &IR);
  ~CBodySolved();
  CBodySolved(const CBodySolved &) = delete;
  CBodySolved &operator=(const CBodySolved &) = delete;

private:
  const CFunctionIR *Before;
  EClosuresAsked BeforeAsked;
};

/// The \p t_CFacts of the AST of \p Context that are of bodies as they are
/// asked now: what is answered of a body with the closures lowered in it isn't
/// what is answered of it as it is written.
template <typename t_CFacts>
t_CFacts &bodyCache(const ASTContext &Context,
                    EClosuresAsked Asked = closuresAsked()) {
  struct CWays {
    t_CFacts Of[3];
    unsigned Decision = 0;
  };
  CWays &Ways = astCache<CWays>(Context);
  t_CFacts &Facts = Ways.Of[static_cast<unsigned>(Asked)];
  // (What was answered with another set of lowered closures holds no more.)
  if (Asked == EClosuresAsked::Deciding &&
      Ways.Decision != closuresDecision()) {
    Ways.Decision = closuresDecision();
    Facts = t_CFacts();
  }
  return Facts;
}

/// Whether what \p Root (a function, a variable, a member) is of has a closure
/// that splicedWhereCalled lowered where it runs; of null, whether any has.
bool withLoweredClosure(const Decl *Root, const ASTContext &Context);

/// Whether the body of the closure \p Closure is lowered into the body that
/// makes it at each of its calls, as one called where it is written is: every
/// rule then judges it as that body's own code, and it has no root of its own.
/// One in place each of whose runs is a call that names its call operator, or
/// of a function it is given to that runs it (after that call, any number of
/// times, with parameters nothing binds, or once with the arguments the
/// function hands on), a coroutine only one awaited where it is called, not
/// annotated, that doesn't run itself, within a budget of what the function's
/// closures add to it. The others are bound by the functions below.
bool splicedWhereCalled(const CXXRecordDecl *Closure, ASTContext &Context);

/// Whether the closure \p Closure, lowered where it runs, is made in a run of
/// another and run outside that body: what it captured by reference is that
/// run's, which the closure object holds (another run has places of its own).
/// Any other's names are looked up where it is written.
bool holdsItsReferences(const CXXRecordDecl *Closure, ASTContext &Context);

/// Whether every object of the closure \p Closure, lowered where it runs, that
/// a run is of has the captures it was made with, or what its own runs made of
/// them: it runs within the body that makes it, and it isn't `mutable`, no
/// object of it is a copy of another, or its body only assigns captured numbers
/// and pointers (changedInCopies).
bool keepsCapturedValues(const CXXRecordDecl *Closure, ASTContext &Context);

/// Whether an object of the `mutable` closure \p Closure that is a copy of
/// another can have the captured \p Variable as it was made with where the
/// other has what a run assigned, or the other way round.
bool changedInCopies(const CXXRecordDecl *Closure, const VarDecl *Variable,
                     ASTContext &Context);

/// The call operators that \p Calls, calls of the closure of \p Lambda, run:
/// null among them for one that can't be told.
llvm::SmallVector<const CXXMethodDecl *, 1>
operatorsRun(const LambdaExpr *Lambda, llvm::ArrayRef<CClosureCall> Calls);

/// The calls among closureCalls that \p Call is, of the closures it is given at
/// an argument.
llvm::SmallVector<const CClosureCall *, 1> closuresGivenTo(const CallExpr *Call,
                                                           ASTContext &Context);

/// What \p Call gives the parameter \p Parameter of the closure's call
/// operator; null when it can't be told, or for the explicit object.
const Expr *argumentOf(const CClosureCall &Call, const ParmVarDecl *Parameter);

/// The expressions the local variable or closure parameter \p Variable can hold
/// the value of where \p At is evaluated: its initializer, what the calls give
/// it, and what is assigned to it anywhere in the function, in a closure and
/// through a closure's reference parameter included. A value another assignment
/// replaces on every way to \p At is left out, by the control flow of the
/// function's IR; without \p At, or where that can't tell, every value is
/// given. With \p NotOf only what bodies of other closures than that owner's
/// assign.
void heldValues(const VarDecl *Variable, const Stmt *At, ASTContext &Context,
                llvm::SmallVectorImpl<const Expr *> &Out,
                const Decl *NotOf = nullptr);
/// The same, as a list that is kept for the unit: one for all reads that the
/// same reaches.
llvm::ArrayRef<const Expr *> valuesHeld(const VarDecl *Variable, const Stmt *At,
                                        ASTContext &Context,
                                        const Decl *NotOf = nullptr);

struct CBodyOrder;

/// WHETHER A CHANGE CAN HAVE RUN (R178). Of a variable of a function and the
/// expressions that can change it (what is written in a closure, where that runs,
/// in place, or from where it is made on), one forward fact of the flow of the
/// function's IR: whether one of them can have run. The order is the flow's, not the text's: the right side
/// of an assignment runs before the left, and what the language doesn't sequence
/// (CInstruction::Unsequenced) can run before the other.
class CChangedBefore {
public:
  CChangedBefore(const VarDecl *Variable, const FunctionDecl *Function,
                 llvm::ArrayRef<const Stmt *> Changes, ASTContext &Context);
  /// Whether one can have run before \p Use is evaluated; also where that can't
  /// be told. In a closure the variable is what it was where the outermost
  /// closure around was made, when that has a copy of it, or where that runs, in
  /// place; what that closure's own body changes can be before its next run.
  bool before(const Stmt *Use) const;

private:
  const VarDecl *Variable = nullptr;
  const FunctionDecl *Function = nullptr;
  ASTContext &Context;
  const CBodyOrder *Order = nullptr;
  /// One can run at any time.
  bool bAnytime = false;
  /// The blocks one can have run before the start of; of each block, the first.
  llvm::BitVector Reached;
  llvm::DenseMap<unsigned, unsigned> First;
  /// Of the groups of unsequenced operands, those one is in; the compound
  /// assignments one is on the right side of; the closures one is in.
  llvm::DenseMap<unsigned, llvm::SmallVector<unsigned, 2>> Groups;
  llvm::DenseSet<const Stmt *> RightOf;
  llvm::DenseSet<const LambdaExpr *> Closures;
};

/// What is assigned to \p Variable (not its initializer, nor what a call gives
/// it) in the body of \p Function, itself.
void valuesAssignedIn(const VarDecl *Variable, const FunctionDecl *Function,
                      ASTContext &Context,
                      llvm::SmallVectorImpl<const Expr *> &Out);

/// Whether \p Variable, a local of \p Owner, is assigned in the body of a
/// closure written there: by its name, or through a reference parameter it is
/// lent to.
bool assignedInAnotherBody(const VarDecl *Variable, const Decl *Owner,
                           ASTContext &Context);

/// The values the returns of \p Function give.
void returnedValues(const FunctionDecl *Function,
                    llvm::SmallVectorImpl<const Expr *> &Out);
/// The same of the body \p Body.
void returnedValues(const Stmt *Body, llvm::SmallVectorImpl<const Expr *> &Out);
/// The block that \p Call calls where it is written, or null.
const BlockExpr *blockCalledBy(const CallExpr *Call);

/// The call operator of a closure in place whose result \p Call gives: the one
/// it calls, or the one given to a function of InPlaceCallees that gives back
/// what the callable does (`std::invoke`); with the call as one of it.
const CXXMethodDecl *resultOfClosure(const CallExpr *Call, ASTContext &Context,
                                     CClosureCall &Through);

/// Whether the bindings tell everything that \p Value, a pointer, an object or
/// an lvalue that is bound to a reference, can refer to.
bool toldByBindings(const Expr *Value, ASTContext &Context);

/// What a call of a closure in place gives, by its returns.
enum class EClosureGives : uint8_t {
  /// Proven: only what the bindings tell (designatedVariables), which is what
  /// the call gives (3.3.4), or nothing that can refer to an object.
  Bound,
  /// What members of objects it captured hold (`[K] { return K.m_p; }`).
  Held,
  /// Anything else: it can be a view of what the captures and the arguments
  /// hold, as any call's result can of what it is given.
  Any
};
EClosureGives closureGives(const CXXMethodDecl *Operator, ASTContext &Context);

/// Whether a call of \p Callee, a function of InPlaceCallees that runs what it
/// is given at \p iParameter, gives that callable back (`std::for_each`): its
/// result is of the callable's own type.
bool givesCallableBack(const FunctionDecl *Callee, unsigned iParameter);

/// \p Value without what only makes, keeps, converts, moves or forwards it.
const Expr *withoutKeeping(const Expr *Value);

/// Whether \p Each is written within \p Body, by their places in the source.
bool writtenIn(const Stmt *Each, const Stmt *Body, const ASTContext &Context);

/// The pointer that \p Value, a sum or a difference of a pointer and a number,
/// steps from, or null.
const Expr *steppedPointer(const Expr *Value);

/// The variables whose storage \p Value, a pointer or a reference (or with
/// \p bPlace an lvalue), designates, or a part of it held by value: through the
/// variables, parameters and results of closures in place it goes through. A
/// pointer parameter of a function stands for what its caller gave.
/// In \p pPointedTo the pointer parameters that are designated only by what they
/// point to, the caller's, not by the parameter itself. In \p pPart whether
/// what a function gives by its declaration, DMibReturnsPart(), of its object
/// or of an argument is among them: that ends no later than the variable, but
/// can end before it (an element that is removed).
void designatedVariables(const Expr *Value, bool bPlace, ASTContext &Context,
                         llvm::SmallVectorImpl<const VarDecl *> &Out,
                         bool *pUntold = nullptr,
                         llvm::SmallPtrSetImpl<const VarDecl *> *pPointedTo =
                             nullptr,
                         bool *pPart = nullptr);

/// Whether what the parameter \p iParameter of \p Operator, the call operator of
/// a closure, is given can be, or be in, what a call in the root \p Owner gives.
/// False only of a closure in place that is written in the same function, where
/// every use of the parameter in its body is one that puts it nowhere that is
/// given back: read, compared, or given to a call beside what can't take it.
bool closureMayGiveBack(const CXXMethodDecl *Operator, unsigned iParameter,
                        const Decl *Owner, ASTContext &Context);

/// An expression whose value is a view: a pointer, or with bPlace an lvalue
/// that is bound to a reference.
struct CView {
  const Expr *Value = nullptr;
  bool bPlace = false;
};

/// The views the object of class type that \p Value makes holds: the pointers
/// and references its aggregate initializer sets, what a constructor declared
/// DMibKeepsArgument is given.
void viewsMadeIn(const Expr *Value, llvm::SmallVectorImpl<CView> &Out);

/// Whether \p Block, which captures \p Variable, has a copy of its own of it:
/// not of a `__block` variable, nor of one that is a reference, nor where a
/// closure between the block and the variable captured it by reference; then it
/// has the same object. THE answer for everything that asks what a block has.
bool blockHasCopy(const BlockDecl *Block, const VarDecl *Variable);

/// The local variable of class type that \p Value reads a member of, held by
/// value in it on the whole way (`v.m_View.m_p`), and those members from the
/// outside in; null when it reads none.
const VarDecl *
objectReadFrom(const Expr *Value,
               llvm::SmallVectorImpl<const FieldDecl *> &Members);

/// The views that the local \p Object, of class type, can hold where \p At is
/// evaluated: those it was made with, and those that are assigned to a member
/// of it or given to it to keep anywhere in the function; of an object it is
/// copied from, that one's.
void viewsHeldBy(const VarDecl *Object, const Stmt *At, ASTContext &Context,
                 llvm::SmallVectorImpl<CView> &Out);

/// Whether \p Owner is the call operator of a closure that runs in place within
/// the function \p Variable is declared in (through the closures between).
bool runsWithinFunctionOf(const Decl *Owner, const VarDecl *Variable,
                          ASTContext &Context);

} // namespace clang::tidy::malterlib::flow

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_CLOSUREBINDINGS_H
