//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_LOCALHOLDER_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_LOCALHOLDER_H

#include "clang/AST/ASTContext.h"
#include "clang/AST/Decl.h"
#include "clang/AST/Expr.h"

namespace clang::tidy::malterlib {

/// What holderStaysLocal asks of a local object.
enum class EHolds {
  /// A closure or a view it was given to keep: whether that stays in it, by
  /// everything that is done with it, a part of it, or another name of it.
  Kept,
  /// The ownership of what it owns, a shared owner: whether no other owner
  /// is made of it by what is done with it or another name of it.
  Ownership,
  /// Every part of it, and what that refers to: whether no address of it, and
  /// nothing read out of it that can refer to anything, is taken beyond it.
  Parts,
  /// What a result holds by declaration (DMibResultHoldsCopyOfArgument), of the
  /// result or a local made of it: as Kept, but whatever the static type says
  /// can be in what an interface, or a pointer to or an owner of a base, is.
  OfResult,
  /// How many there are: what is remembered by kind has one place for each.
  Count,
};

/// Whether what the local \p Holder holds stays in it, so that it ends with
/// its scope. Every name of it is followed through what is done with it, and
/// each other name of it (a reference, a pointer, a structured binding) in
/// turn: what is returned, thrown, copied or moved out of it (itself, a member,
/// an element, what a call gives of it by its declaration), assigned to what
/// isn't a local that ends no later, kept by a call, or exchanged with what a
/// call is given besides it, leaves. So does the holder given to a call that
/// doesn't declare what it does with it: by a changeable reference or pointer,
/// or to const, where what it holds can be copied out. What can't be told
/// leaves: the uses that keep it local are listed (CHolderWalk::EGiven, stays).
/// \p Since, when given, is what it is given to keep, where it is written: a
/// use of the holder that isn't reachable from there takes nothing of it out.
///
/// With \p CopiedInto, what is assigned to another local (in a closure too)
/// stays also when that one ends later: the walk goes on through its names, and
/// it is added there for the caller to ask when it ends.
bool holderStaysLocal(const VarDecl *Holder, ASTContext &Context,
                      EHolds Holds = EHolds::Kept, const Expr *Since = nullptr,
                      llvm::SmallVectorImpl<const VarDecl *> *CopiedInto =
                          nullptr);

/// Remembers that what the local \p Holder holds of a result (EHolds::OfResult)
/// leaves by its copy in \p Copied, one of the locals that the last question gave
/// back (CopiedInto): \p Copied, or one that it is copied into, lets it leave at
/// some time or ends after \p Holder.
void resultLeavesByCopy(const VarDecl *Holder, const VarDecl *Copied,
                        ASTContext &Context);
/// Whether what \p Holder is given at \p Since (null: at any time) is known to
/// leave so: a name that makes such a copy is reached from there.
bool resultLeftByCopy(const VarDecl *Holder, const Expr *Since,
                      ASTContext &Context);

/// holderStaysLocal (EHolds::Kept) of a container whose elements can refer to
/// each other or to another container's: the address of a part of it that is put
/// into a part of it, or into a local that stays by the same question, stays as
/// long as nothing is taken out of any of them. What a function that declares
/// nothing is given to const it doesn't keep. With \p Copy, of the copy of \p Holder that
/// this closure captured: by what the closure's body does with it only.
/// \p Viewed: what the view that it is given is of, or null: that can be put into
/// \p Viewed itself, or what ends before that, as well.
/// \p Through: the reference parameter of a closure that the view is given by
/// (parameterBehind), or null: into what that refers to, too.
/// \p bUntoldLeaves: a function that declares nothing takes away what it is given,
/// to const too; else that is lent to it.
bool containerStaysLocal(const VarDecl *Holder, const LambdaExpr *Copy,
                         ASTContext &Context, const VarDecl *Viewed = nullptr,
                         const ParmVarDecl *Through = nullptr,
                         bool bUntoldLeaves = false);

/// The reference parameter that \p Place, or what the pointer \p Place points to,
/// is a part of, by members, elements, what functions give by their declaration
/// and local references; or null.
const ParmVarDecl *parameterBehind(const Expr *Place);

/// Whether what the object that the local owner \p Owner owns is given to keep
/// stays with it: every use of the owner and of the object. That the object is
/// made here, and that no share of it leaves, is asked apart.
bool ownedStaysLocal(const VarDecl *Owner, ASTContext &Context);

/// Whether \p Ask says yes of each name of \p Local in the body it is declared
/// in, with those of the closures written there; no when that has none.
bool eachName(const VarDecl *Local, ASTContext &Context,
              llvm::function_ref<bool(const DeclRefExpr *)> Ask);

/// How an Objective-C block is held (3.4.5).
struct CBlockHeld {
  /// Whether it stays in the body that it is written in: it is called where it
  /// is written, given to a parameter that is declared to run it in place, or
  /// held by locals whose every use is one of these, a test, or in a closure or
  /// a block that stays itself. Of a parameter of a system header `noescape`
  /// says so.
  bool bStays = false;
  /// Whether something runs it, or a name of what holds it.
  bool bRuns = false;
  /// The locals that hold it, or a block that captured one of them, but for
  /// those that another one of them outlives, in the order that they are
  /// declared in.
  llvm::SmallVector<const VarDecl *, 2> Holders;
};
const CBlockHeld &blockHeld(const BlockExpr *Block, ASTContext &Context);
/// The expression that makes the block of the body \p Block, or null.
const BlockExpr *writtenBlock(const BlockDecl *Block, ASTContext &Context);
/// Whether the block of the body \p Block stays (blockHeld); no of null.
bool blockStays(const BlockDecl *Block, ASTContext &Context);

/// Whether the local \p Local ends no later than everything that \p Given, a
/// closure or a name of what holds one, refers to, so that a copy of it kept
/// there refers to nothing that has ended (7.5.2). What a local holds is told
/// by its initializer when nothing changes it after; where that, or what it
/// refers to, can't be told, it is asked of the named local itself.
bool endsBeforeReferents(const VarDecl *Local, const Expr *Given,
                         ASTContext &Context);

/// holderEndsBefore, of what a result holds (DMibResultHoldsCopyOfArgument): a
/// closure's parameter ends with the call, after every local of that call.
bool endsBeforeOfResult(const VarDecl *Holder, const ValueDecl *Name,
                        ASTContext &Context);

/// The functions in which what a local keeps was followed to a limit only: it
/// counts as staying there, and each is reported once as too large.
llvm::ArrayRef<const Decl *> tooLargeForHolders(ASTContext &Context);

/// The same of what the result of \p Call holds, which no local is made of: by
/// what is done with the expression, and with each local that gets some of it,
/// which must end no later than the local \p Referred, that what it holds
/// refers to.
bool resultContentStays(const CallExpr *Call, const VarDecl *Referred,
                      ASTContext &Context);

/// Whether no function that \p Made, a call or construction of \p Callee, can
/// run has a body in the translation unit: the callee, or what it is
/// instantiated from, and with \p bDispatches every override the object can be
/// of. With KeptConstParameters off, what is given to such a call by reference
/// or pointer to const is lent to it (DEFINITION-2 2.1.7a).
bool runsNoBodyHere(const Stmt *Made, const FunctionDecl *Callee,
                    bool bDispatches);

/// Whether \p Copy, a constructor or an assignment that copies or moves, is
/// known by its declaration to copy only values, then and there: one whose
/// parameter is declared DMibKeepsCopyOfArgument, or one the compiler makes, of
/// a class all of whose bases and members, at any depth, are copied so. One that
/// is written and declares nothing, a member's too, can do anything. Never of a
/// class that shares changeable state with its copy: what is put into either
/// later is in both.
bool copiedByDeclaration(const CXXMethodDecl *Copy);

/// Whether \p Use, an expression that is a local object by its name, comes
/// before every other use of that object, on every way, and the object is made
/// with nothing: it can hold nothing yet.
bool usedBeforeGiven(const Expr *Use, ASTContext &Context);

/// Where the member function \p Method of a class that keeps what it is given
/// puts what it keeps into static storage: each expression that is stored.
/// What a constructor or a member function of it, or of a base, is given by a
/// parameter declared to keep it is in the members that the parameter names
/// (DMibKeepsArgumentIn), else in every member that can refer to it or hold it: no
/// body of another function is read. The callers trust the declaration not to let
/// it go beyond the object (R121), so the body is asked here (R123, R126).
/// \p Out gets the member with each.
void keptMemberStores(
    const CXXMethodDecl *Method, ASTContext &Context,
    llvm::SmallVectorImpl<std::pair<const FieldDecl *, const Expr *>> &Out);

/// A parameter that is declared to be kept in the member Named, put into Member,
/// which it doesn't name.
struct CStoredBeside {
  const ParmVarDecl *Parameter;
  const FieldDecl *Named, *Member;
  const Expr *Value;
};
/// Each such store that the body of \p Method writes directly: the parameter, or a
/// plain copy of it in a local, by a member initializer, an assignment or a call on
/// the member whose parameter is declared to keep it. Any other way isn't judged.
void storesBesideNamed(const CXXMethodDecl *Method, ASTContext &Context,
                       llvm::SmallVectorImpl<CStoredBeside> &Out);

/// Whether the local owner \p Owner owns one object all its life: it is only
/// accessed (`*`, `->`, a const member function, a test), by its own name; any
/// other use may give it another, or take it away.
bool ownsOneObject(const VarDecl *Owner, ASTContext &Context);
/// The local owner that owns what \p Value, a pointer or with \p bPlace an
/// lvalue, designates, or a part of it held by value: by its own access (`*A`,
/// `A->m_Part`), a member function declared to give a part of what it is
/// called on, and through local references, and pointers that hold one value.
/// Also what is reached from it by accessors declared `DMibReturnsReachable()`,
/// as an actor's own object is from the actor: the classes of the objects
/// these are called on, but the owner's, are added to \p Through
/// (onlyReachedThrough). Null for anything else.
const VarDecl *ownerNamedBy(const Expr *Value, bool bPlace, ASTContext &Context,
                            llvm::SmallVectorImpl<const CXXRecordDecl *> &Through);
/// Whether the object of the class \p Class that is reached from the local
/// owner \p Owner is only passed through: const member functions and declared
/// accessors are called on it, so nothing ends what it leads to. The owner is
/// neither copied nor given away: another could do that.
bool onlyReachedThrough(const VarDecl *Owner, const CXXRecordDecl *Class,
                        ASTContext &Context);

/// Whether \p Parameter refers or points to an object that isn't const and can
/// hold a closure or a view (R88): declared DMibNotGivenBack, its body is
/// verified by what is done with it, as a local holder's (usesThatLeave).
bool changeableHolder(const ParmVarDecl *Parameter, ASTContext &Context);

/// The names of the parameter \p Parameter in its function's body whose use
/// lets what it holds leave (holderStaysLocal's walk).
void usesThatLeave(const ParmVarDecl *Parameter, ASTContext &Context,
                   llvm::SmallVectorImpl<const DeclRefExpr *> &Out);

/// The names of the container parameter \p Parameter, declared to keep its
/// entries (DMibKeepsEntries), whose use lets out what can hold or lead to
/// something (R271) of an entry, or the address of one: but into the function's
/// own result, or to what the function is given to run in place or before its
/// completion (R259, R260). Each with whether it ends an entry instead.
void usesThatGiveOut(
    const ParmVarDecl *Parameter, ASTContext &Context,
    llvm::SmallVectorImpl<std::pair<const DeclRefExpr *, bool>> &Out);

/// Whether the local pointer \p Holder, declared outside the full expression
/// \p Expression, is only assigned and read, and only in that expression: what
/// it is given there isn't read after it. False for any other local, and when
/// \p Expression is null.
bool onlyNamedWithin(const VarDecl *Holder, const Stmt *Expression,
                     ASTContext &Context);

/// The local variable whose own storage \p Object is (a glvalue, or a pointer
/// to it): the variable, a member or an array element of it held by value,
/// also through a local reference, or a local pointer that is never changed,
/// to such. Null for anything else: a pointer variable isn't the object it
/// points to.
const VarDecl *localObjectOf(const Expr *Object, ASTContext &Context);

/// Whether the local \p Holder is destroyed no later than the local \p Name:
/// declared after it in the same scope, or in a scope nested in the scope of
/// Name after its declaration, or in the body of the closure Name is an init
/// capture of. What the holder keeps of Name can't be kept beyond it.
bool holderEndsBefore(const VarDecl *Holder, const ValueDecl *Name,
                      ASTContext &Context);

} // namespace clang::tidy::malterlib

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_LOCALHOLDER_H
