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
  /// As Kept, of a local that a closure was given: also whether no member
  /// function that declares nothing is called on it after that (R230 (b)).
  Closure,
};

/// Whether \p Into, what something is stored into, is a part of an object (a
/// member, a base or an element at any depth) that a destructor written by hand
/// around it can give out: what is stored leaves. Only the target decides: what
/// is stored isn't asked about, whatever its form; one that can't be told
/// counts as one with a destructor around it. The destructor of the class
/// whose own function stores it isn't one: its declaration answers for it.
bool intoDestroyedByHand(const Expr *Into, ASTContext &Context);

/// The same of what \p Made is given: by a constructor that its class inherits.
bool madeDestroyedByHand(const CXXConstructExpr *Made, ASTContext &Context);

/// Whether what an object of \p Type (or what it refers or points to) keeps, by
/// a function or a constructor of its own, can be given out when it ends: its
/// class, a base or a member that can hold it writes a destructor, seen or not.
/// That a destructor only runs or ends it isn't told until it is held to that
/// where it is defined (R211, 7.2.1g).
bool keeperDestroyedByHand(QualType Type, ASTContext &Context);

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

/// Whether what the object that the local owner \p Owner owns is given to keep
/// stays with it: every use of the owner and of the object. That the object is
/// made here, and that no share of it leaves, is asked apart.
bool ownedStaysLocal(const VarDecl *Owner, ASTContext &Context);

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
/// parameter declared to keep it is followed to the members that get it; where
/// a body isn't seen, every member that can refer to it or hold it counts. The
/// callers trust the declaration not to let it go beyond the object (R121), so
/// the body is asked here (R123, R126).
/// \p Out gets the member with each.
void keptMemberStores(
    const CXXMethodDecl *Method, ASTContext &Context,
    llvm::SmallVectorImpl<std::pair<const FieldDecl *, const Expr *>> &Out);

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
