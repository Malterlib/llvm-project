//===--- AnnotationVerifier.h - clang-tidy ----------------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// The verification of the annotations `DMibSetInConstructor`,
// `DMibActorEntriesOf`, `DMibStaticStorage` and `DMibKeepsGivenFunction`, one
// body at a time, by a closed list of what each may do: everything accepted
// is a line of the list, everything else is reported. Within a body a value is
// followed through tracked locals (a pointer, iterator or reference local that
// nothing takes the address of, binds a non-const reference to, or captures
// by reference in a lambda that isn't called in place), by the values the
// flow says reach a use; at every boundary only the declaration on the other
// side decides. "The same object" is an object path: `this`, a by-value
// member of a path, a pointer or owner member of a path dereferenced, and a
// local reference or pointer made once from a path and never assigned.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_ANNOTATIONVERIFIER_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_ANNOTATIONVERIFIER_H

#include "clang/AST/ASTContext.h"
#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/STLFunctionalExtras.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringRef.h"
#include <optional>

namespace clang::tidy::malterlib {

/// What the verification reports.
enum class EVerifyFinding {
  /// A member declared `DMibSetInConstructor` changed, or given where it can
  /// be, outside the construction of its object.
  Fixed,
  /// Such a member replaced or moved from by a memberwise operation on what
  /// holds it, a swap or an exchange (A7, restored after the audit of the
  /// differential).
  FixedHolder,
  /// A member that is const itself changed through a cast that takes its
  /// const away (restored after the audit of the differential).
  ConstCast,
  /// What is given to a declaration annotated `DMibActorEntriesOf` or
  /// `DMibStaticStorage` isn't proven to be what it states.
  Unproven,
  /// Such a declaration changed or given where what is put in it can't be
  /// told.
  Unfollowed,
  /// What a function declared `DMibReturnsPart` returns isn't proven to be
  /// what it names or a part of it (VERIFY-GRAMMAR E).
  NotPart,
};

/// One report of the verification.
struct CVerifyFinding {
  EVerifyFinding Kind = EVerifyFinding::Fixed;
  /// Where it is reported.
  const Stmt *At = nullptr;
  /// The annotated declaration: a member, a parameter, a variable, or a
  /// function for its result.
  const NamedDecl *Declared = nullptr;
  /// Of Fixed, FixedHolder and ConstCast, where the change is: what is named,
  /// and 0 in it, 1 in a lambda in it, 2 in its initializer.
  const NamedDecl *Where = nullptr;
  unsigned WhereKind = 0;
};

/// Whether \p Root is a body the verification reads: a function with a body
/// written (not implicit, defaulted or a lambda's call operator, which is
/// read with the function that makes it), a member with a default
/// initializer, or a variable outside a function with an initializer; of a
/// template, each instantiation clang made, never the uninstantiated pattern
/// (a template nothing instantiates isn't read); not in a system header.
bool isVerifiedRoot(const Decl *Root, const ASTContext &Context);

/// Whether \p Lambda is written in a type, the operand of a `decltype` (an
/// alias, a trailing return type, a default template argument, a
/// variable's declared type): no body walk of the function or initializer
/// it is written in reaches it, and its closure type can be made and called
/// elsewhere, so its call operator is a verification root of its own, a
/// lambda that leaves (round 342).
bool lambdaInType(const LambdaExpr *Lambda, ASTContext &Context);

/// The lists of the verification that run: a list whose rules are all
/// decided by the new engine is left out, since every finding it makes is
/// one of those rules' (ActorPhaseCheck::engineRuleOf).
struct CVerifyLists {
  /// A: `DMibSetInConstructor` and const members.
  bool bA = true;
  /// B: `DMibStaticStorage` and `DMibActorEntriesOf`.
  bool bB = true;
  /// E: `DMibReturnsPart`.
  bool bE = true;
};

/// Verifies what \p Root (isVerifiedRoot) does with the declarations
/// annotated `DMibSetInConstructor`, `DMibActorEntriesOf` and
/// `DMibStaticStorage` (VERIFY-GRAMMAR A and B), and what a function
/// declared `DMibReturnsPart` returns (VERIFY-GRAMMAR E), reporting each
/// finding once; of these, the lists \p Lists names.
void verifyAnnotations(const Decl *Root, ASTContext &Context,
                       llvm::function_ref<void(const CVerifyFinding &)> Report,
                       CVerifyLists Lists = {});

/// What the verification of `DMibKeepsGivenFunction` is told by the options.
struct CKeepsOptions {
  /// The callees still listed by name that vouch: on the shared SafeCallees
  /// list and on the verifying check's own effective list (round 343).
  llvm::ArrayRef<llvm::StringRef> SafeCallees;
  /// The futures an await of the callable's result may wait for.
  llvm::ArrayRef<llvm::StringRef> FutureTypes;
  /// The shared SafeCallees list, which tells the names judged by name
  /// (judgedByName): one removed by the verifying check alone is still judged
  /// so, and vouches for nothing.
  llvm::ArrayRef<llvm::StringRef> SharedSafeCallees;
};

/// The parameters of \p Function whose argument is the callable it is
/// declared to keep (VERIFY-GRAMMAR C): the parameter declared
/// `DMibKeepsGivenFunction`; of a function declared so, the one parameter
/// that can hold a callable (of a template parameter type, a function pointer
/// or reference, or a class with a call operator found by member lookup, a
/// parameter pack never), told on its declaration as written, of an
/// instantiation the parameter made from it; none when it has none or
/// several; of a constructor or an operator of a class declared so, each
/// that can hold a callable.
llvm::SmallVector<const ParmVarDecl *, 1>
keptFunctionParameters(const FunctionDecl *Function);

/// Whether the parameter \p iParameter of \p Function is one of
/// keptFunctionParameters: only a closure given as its argument is credited.
bool keepsGivenFunctionAt(const FunctionDecl *Function, unsigned iParameter);

/// Of a declaration of \p Function that is itself declared
/// `DMibKeepsGivenFunction`, not on a parameter, as written (not an
/// instantiation): the number of its parameters that can hold a callable
/// when that isn't one, which says the annotation belongs on the parameter.
std::optional<unsigned> misplacedKeepsGivenFunction(const FunctionDecl *Function);

/// The object operand of \p Function (a non-member operator's first
/// parameter, an explicit object parameter) declared DMibKeepsGivenFunction,
/// a misuse that keeps nothing (round 339), or null.
const ParmVarDecl *keptObjectOperand(const FunctionDecl *Function);

/// Whether the body of \p Function is verified for `DMibKeepsGivenFunction`:
/// declared so itself or on a parameter, not only as a constructor or
/// operator of a class declared so, which is trusted; of a template, each
/// instantiation (isVerifiedRoot).
bool keepsGivenFunctionVerified(const FunctionDecl *Function,
                                const ASTContext &Context);

/// Verifies the body of \p Function (VERIFY-GRAMMAR C): each use of a
/// parameter of keptFunctionParameters that isn't one of the list is
/// reported with the parameter.
void verifyKeepsGivenFunction(
    const FunctionDecl *Function, const CKeepsOptions &Options,
    ASTContext &Context,
    llvm::function_ref<void(const Stmt *, const ParmVarDecl *)> Report);

/// The declaration-level decisions of verifyKeepsGivenFunction, which the new
/// engine's rows of DMibKeepsGivenFunction ask (FlowRules.cpp, SOLVER.md §9h):
/// whether what starts from the kept parameter \p Parameter is a keeper,
/// decided at its origin (round 353).
bool keeperOriginOf(const ParmVarDecl *Parameter);
/// Whether \p Callee vouches by its declaration for what started from a
/// keeper or not (\p Keeper) given to its parameter \p Index (§5.4): its own
/// declaration, then (\p ClassForm) the class form, never for a keeper.
bool keeperVouches(const FunctionDecl *Callee, unsigned Index, bool Keeper,
                   bool ClassForm);
/// Whether a construction by \p Constructor given \p nArguments arguments,
/// the first what started from the kept parameter and every other a default
/// argument, is looked through as a copy (§2.6 copies of keepers): not a
/// constructor whose own declaration keeps the parameter, and a copy or move
/// constructor or the one-parameter constructor of a keeper class.
bool keeperCopyLookedThrough(const CXXConstructorDecl *Constructor,
                             unsigned nArguments, bool Keeper);
/// Whether \p Parameter of \p Function is its object operand (round 333).
bool keeperObjectOperand(const FunctionDecl *Function,
                         const ParmVarDecl *Parameter);

/// Whether \p Local, a local variable or parameter of a pointer, iterator or
/// reference type, is tracked: nothing in its function takes its address,
/// binds a non-const reference to it, or captures it by reference in a
/// lambda that isn't called in place.
bool isTrackedLocal(const VarDecl *Local);

/// The value of a local at a use, the one routine of VERIFY-GRAMMAR's tracked
/// locals that lists A, B, D and E share (round 328).
struct CTrackedValues {
  enum class EKind {
    /// A reference that isn't to a local slot: judged by what it is bound
    /// to, by each list's own lines.
    NotSlot,
    /// It proves nothing: not tracked, a reference to a slot not by its
    /// bare name, or a class-typed local that changes.
    Nothing,
    /// The values that reach the use.
    Values
  };
  EKind Kind = EKind::Nothing;
  /// What a parameter is given can reach too.
  bool Given = false;
  /// Each value, and whether it is a step of what reached the step, at
  /// which the first is then.
  llvm::SmallVector<std::pair<const Expr *, bool>, 4> Values;
  /// The local the values are of (of a reference, the slot it names).
  const VarDecl *Of = nullptr;
  /// Of a reference followed to a slot, the USE of the slot's name it is
  /// bound to (round 336): the credit asks the annotation of that use
  /// (staticStorageAt), never of the declaration alone.
  const DeclRefExpr *OfUse = nullptr;
};

/// The values of \p Local at the use \p At: of a tracked pointer local, what
/// the flow says reaches it; of a tracked iterator or handle local nothing
/// changes, its initializer; of a local reference to a slot named bare, the
/// slot's at the use. A conditional value is given whole, keeping its value
/// category and the load around it.
CTrackedValues trackedValuesAt(const VarDecl *Local, const Stmt *At);

/// Whether \p Type is that of a slot: a pointer, an iterator or a handle, a
/// class with `*` or `->` (A5, rounds 331, 334).
bool isSlotType(QualType Type, const ASTContext &Context);

/// Whether \p Local is a reference that extends the lifetime of a temporary:
/// a local of the temporary's type made with its value, on exactly that
/// path in every list (round 337).
bool isExtendingReference(const VarDecl *Local);

/// Whether \p Type holds a callable anywhere the key walk goes (plainData of
/// argumentCanGiveBack):
/// a function pointer or reference, a closure type, a class with a call
/// operator, as a member, a base, an element or a template type argument
/// (rounds 331, 341), wrapped in a struct included.
bool holdsCallableAnywhere(QualType Type, const ASTContext &Context);

/// Whether \p Call, of \p Method on an object of type \p Owner, is an
/// accessor of a declared owner that gives one of its elements (round 347),
/// the ONE test of the credit (entryOfOwner), list B (CProof::access) and
/// list E (CPartProof::call): \p Owner is a declared owner; the result is a
/// pointer or reference to one of its element types or its iterator, of THAT
/// owner (isEntryOfOwnerType, never a class name); the accessor isn't
/// C-variadic, nor virtual unless final; its arguments, but the one bound to
/// \p Receiver, can't give anything back (argumentCanGiveBack), unless \p
/// Arguments is false: the stability credit asks instead that what one can
/// give back never changes (givenOnlyStable), which a lookup given its own
/// stable element is.
/// Whether \p Object, what a member access or call (of `->` when \p Arrow) is
/// on, is on an object path, the notion the verification uses (round 347):
/// `this`; a by-value member; a pointer or a shared or unique owner member
/// dereferenced; not `operator->` or `operator *` of another class. The test
/// of the entries-of credit's object.
bool onObjectPath(const Expr *Object, bool Arrow, ASTContext &Context);

/// Whether \p Use is before what it is reached through has its value (round
/// 342's allow-list: through a variable inside its own initializer, or
/// through the object being initialized but the allowed member), the one
/// test the use-site accessors apply (staticStorageAt, entriesOfAt,
/// setInConstructorAt, round 352).
bool beforeItsValue(const Expr *Use, ASTContext &Context);

/// Whether the local reference or pointer \p Local names the object of the
/// body it is in, `this`: made once from it and never assigned, stepped or
/// untracked, by the verifier's own object path (localPath), the one notion
/// of verification and credit (round 354).
bool localNamesThis(const VarDecl *Local);

/// Whether \p Parameter carries an annotation whose ARGUMENTS list B
/// verifies at each call (round 355): the ONE list, `DMibStaticStorage` and
/// `DMibActorEntriesOf`, read by the call binder (CVerifier::calls) and the
/// pointer-formation rule alike; verifiedParameterAnnotationName, the one
/// it carries (DMibActorEntriesOf first), null of none.
bool verifiedParameterAnnotation(const ParmVarDecl *Parameter);
const char *verifiedParameterAnnotationName(const ParmVarDecl *Parameter);

/// What the local reference or pointer \p Local is made from where it names
/// it, by the conditions of the verifier's localPath (made once, never
/// assigned, stepped or untracked): a local reference's initializer, a local
/// pointer's value; null otherwise (round 355, argumentOwnObjects).
const Expr *localNamedSource(const VarDecl *Local);

bool ownerAccessorGivesElement(const CallExpr *Call,
                               const CXXMethodDecl *Method, QualType Owner,
                               const ParmVarDecl *Receiver,
                               const ASTContext &Context,
                               llvm::ArrayRef<llvm::StringRef> NodeStable = {},
                               bool Arguments = true);

/// Whether \p Call is a move or a forward recognised by its declaration:
/// `std::move`, `std::forward` and the like as clang knows them, or a free
/// function of the MoveFunctions or ForwardFunctions options.
bool isRecognisedMoveOrForward(const CallExpr *Call);

/// Whether \p Function is a move or a forward of the MoveFunctions or
/// ForwardFunctions options: a free function of the standard library or of
/// Malterlib's namespace, NMib, of a name they list.
bool isListedMoveOrForward(const FunctionDecl *Function);

/// The class whose constructors and destructor make and end \p Field: the
/// class that declares it, past the anonymous structs and unions it is in.
const CXXRecordDecl *madeClassOf(const FieldDecl *Field);

/// Whether the loop variable \p Loop of a range-for over an annotated
/// collection holds by value, loaded from the element itself, the type an
/// entry of \p Of is stored as (a pointer to its element type, or of the
/// intrusive form the element).
bool storedByValue(const VarDecl *Loop, const FieldDecl *Of,
                   const ASTContext &Context);

/// Whether \p Field is verified as `DMibSetInConstructor` (list A): declared
/// so, not `mutable` and not a reference.
bool isVerifiedFixedField(const FieldDecl *Field);
/// Whether \p Field is a const member the cast rule verifies (CONTRACTS.md
/// §2.1): const itself, not `mutable` and not a reference.
bool isVerifiedConstField(const FieldDecl *Field);

/// Of the call \p Call, as written, list A's const twins (CONTRACTS.md §2.2
/// A3, A4), as the old engine decides them: of a member function called on an
/// object, bit 0 when it has a declared, callable const twin (by member
/// lookup, the one const overload callable with the arguments written, not
/// beside a deleted const one that isn't volatile); of a free function, bit k
/// when its parameter k is a reference to non-const for which a const twin
/// overload is declared before the call (freeConstTwin).
uint32_t fixedConstTwins(const Expr *Call, ASTContext &Context);

/// Of \p S, a call or a construction that is a holder operation (A7, the
/// report FixedHolder): each object it changes as a whole, as the expression
/// given (the object of an assignment, or an argument), with the members
/// declared `DMibSetInConstructor` its memberwise operations change. Empty for
/// any other statement.
llvm::SmallVector<std::pair<const Expr *, llvm::SmallVector<const FieldDecl *, 4>>,
                  2>
holderChangedMembers(const Stmt *S, const ASTContext &Context);

} // namespace clang::tidy::malterlib

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_ANNOTATIONVERIFIER_H
