//===--- UseClassifier.h - clang-tidy ---------------------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_USECLASSIFIER_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_USECLASSIFIER_H

#include "clang/AST/Expr.h"
#include "clang/AST/ExprCXX.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/SmallVector.h"
#include <memory>
#include <optional>

namespace clang::tidy::malterlib {

/// Where a statement runs (changeContextOf), for what changes a member that
/// only what makes or ends its object may change.
struct CChangeContext {
  /// What runs it: a function, the call operator of a lambda that runs where
  /// it is called, the member whose default initializer it is in, or the
  /// variable outside a function whose initializer it is in. Null when that
  /// can't be told.
  const Decl *Owner = nullptr;
  /// What a report names (diagnosticDecl), as \p WhereKind tells: 0 in it, 1
  /// in a lambda in it, 2 in its initializer.
  const NamedDecl *Where = nullptr;
  unsigned WhereKind = 0;
  /// The class whose objects it makes or ends: of a constructor or the
  /// destructor, and of a default member initializer, which runs in the
  /// constructors of its class.
  const CXXRecordDecl *Makes = nullptr;
  /// In a defaulted function, whose copy or move of the members is the
  /// operation that calls it, which is told there.
  bool Defaulted = false;
};

/// Where \p S runs (CChangeContext): in the innermost function around it; a
/// lambda's body in the lambda's call operator, unless the lambda is called
/// where it is made (calledInPlace), and a capture initializer where the
/// lambda is made; a member initializer of a constructor in the constructor,
/// a default member initializer in the constructors of its class, and the
/// initializer of a variable outside a function in none.
CChangeContext changeContextOf(const Stmt *S, ASTContext &Context);

/// Whether what \p Type designates, an object or an array, is const.
bool isConstData(QualType Type, const ASTContext &Context);

/// Whether what a value of \p Type leads to is const: of a pointer what it
/// points to, of an iterator what each of its `operator*` gives.
bool leadsToConstData(QualType Type, const ASTContext &Context);

/// The class whose constructors and destructor make and end \p Field: the
/// class that declares it, past the anonymous structs and unions it is in.
const CXXRecordDecl *madeClassOf(const FieldDecl *Field);

/// Whether \p Object, the object of a member access, `->` of \p Arrow, is the
/// one `this` points to: `this->`, also implicit, `(*this).`, also through a
/// local reference bound to it, a local pointer that only holds it, or a
/// member of an anonymous struct or union.
bool isThisObject(const Expr *Object, bool Arrow, int Nesting = 0);

/// Whether \p Lambda is called where it is made, `[&] { ... }()`, also
/// explicitly, `[&] { ... }.operator()()`, which runs it in what makes it.
bool calledInPlace(const LambdaExpr *Lambda, ASTContext &Context);

/// Whether \p Inner is \p Outer or part of it, as an operand of it.
bool isWithin(const Stmt *Inner, const Stmt *Outer, ASTContext &Context);

/// Whether in the constructor \p Owner, at or before the statement of its
/// body that \p Change is in, or in a member initializer, it starts a
/// coroutine of its object (a member function of it that is one by its
/// declaration) or gives `this` to what could; the exemption of the
/// constructor ends there.
bool thisReleasedBefore(const Stmt *Change, const Decl *Owner,
                        ASTContext &Context);

/// The object an expression designates, to tell two the same within one
/// function: the one `this` points to (also `*this`, and a local reference or
/// an unchanged local pointer to it), or a parameter or a local (an object, a
/// reference, or a pointer the function doesn't point elsewhere); neither when
/// it can't be told, which is the same as no other.
struct CObjectRoot {
  const ValueDecl *Variable = nullptr;
  bool This = false;
  bool known() const { return This || Variable; }
  bool operator==(const CObjectRoot &Other) const {
    return known() && This == Other.This && Variable == Other.Variable;
  }
};
CObjectRoot objectRootOf(const Expr *Object, ASTContext &Context,
                         int Depth = 0);
/// The object `this` points to.
inline constexpr CObjectRoot g_ThisObject{nullptr, true};

/// Whether \p Value, a pointer or what a reference is bound to, can only be
/// null or an entry of \p Of, a member of the object \p Owner (see the
/// definition).
bool isEntryOf(const Expr *Value, const FieldDecl *Of, ASTContext &Context,
               int Depth = 0, CObjectRoot Owner = g_ThisObject);

/// The classifier of the uses of what is followed: what each kind of
/// expression and statement a use is in does with it, in a view that isn't
/// const, for a member declared `DMibSetInConstructor` (what changes it), a
/// member declared `DMibActorEntriesOf` (what is put in it), and a variable
/// (what makes it hold something else, changedAnywhere). One for each AST
/// (useClassifier), which keeps the uses of each variable of each function.
class CUseClassifier {
public:
  explicit CUseClassifier(ASTContext &Context) : Context(Context) {}

  /// What a use of a member declared `DMibSetInConstructor` is followed with
  /// (fixedChange): where it is named, which is exempt when it makes or ends
  /// the object it is named on (countedChange), and the locals followed.
  struct CUse {
    ASTContext &Context;
    /// The member, and where it is named.
    const FieldDecl *Field;
    const Stmt *Entry;
    /// Whether it is named on the object `this` points to there.
    bool OnThis;
    /// Where it is named (changeContextOf), told once a change is found.
    std::optional<CChangeContext> EntryContext;
    /// Each local, with the value it is followed for, once.
    llvm::SmallDenseSet<std::pair<const ValueDecl *, const Stmt *>, 8> Followed;
    /// Of a member declared `DMibActorEntriesOf`, the member whose entries it
    /// holds or points to: what is put in it is followed instead of what
    /// changes it, and the value given that isn't shown to be one.
    const FieldDecl *EntriesOf = nullptr;
    const Expr *Unproven = nullptr;
    /// Of a pointer declared `DMibStaticStorage`, the declaration: what it
    /// is assigned is followed instead of what changes it.
    const ValueDecl *StaticDecl = nullptr;
    /// Of a variable (changedAnywhere): what can make it hold something
    /// else, wherever it runs.
    bool Slot = false;
    /// While a proxy, view or handle that refers back into it is followed:
    /// a copy of it, or a const member function of it, can write through it.
    bool Proxy = false;
    /// Of a member declared `DMibActorEntriesOf`, the object it is named on,
    /// whose member what is put in it must be an entry of.
    CObjectRoot Owner = g_ThisObject;
  };

  /// The change that the use \p E of what is followed makes, of what it
  /// designates, or with \p Through of what it points or leads to, from what
  /// it is a part of; null when it changes nothing.
  const Stmt *changeOf(const Expr *E, bool Through, CUse &Use);
  /// Whether a use of \p Variable, other than \p Except, can make it hold
  /// something else where it runs: classified as a member that never changes
  /// is (changeOf), its own slot what is followed, with no context exempt;
  /// read, it changes nothing. A reference, bound once, and what is const
  /// never do; a variable outside a function, or of one without a body, can
  /// be changed anywhere. Told once for each variable and exception.
  bool changedAnywhere(const VarDecl *Variable, const Stmt *Except = nullptr);
  /// The references to \p Variable in the body of \p Function, also in the
  /// lambdas it makes.
  llvm::ArrayRef<const DeclRefExpr *> referencesTo(const FunctionDecl *Function,
                                                   const ValueDecl *Variable);

private:
  const Stmt *fixedChange(const Expr *E, bool Through, CUse &Use, int Depth);
  const Stmt *fixedAlias(const VarDecl *Variable, const Expr *Origin,
                         bool Through, CUse &Use, int Depth);
  const Stmt *fixedCall(const CallExpr *Call, const Expr *E, bool Through,
                        CUse &Use, int Depth);
  /// With \p Keeps, the callee can keep what it is given beyond the call:
  /// given there, a view that isn't const escapes.
  const Stmt *fixedParameter(QualType Parameter, const Expr *Site,
                             bool Through, CUse &Use, bool Keeps);
  const Stmt *fixedMethod(const CallExpr *Call, const CXXMethodDecl *Method,
                          CUse &Use, int Depth);
  const Stmt *resultChange(const Expr *Result, CUse &Use, int Depth);
  const Stmt *entriesGiven(const CallExpr *Call, const CXXMethodDecl *Method,
                           CUse &Use, int Depth);
  const Stmt *countedChange(const Stmt *Change, CUse &Use, bool Escape);
  bool closureEscapes(const LambdaExpr *Lambda, ASTContext &Context);
  const LambdaExpr *capturingClosure(const DeclRefExpr *Ref,
                                     const VarDecl *Variable,
                                     ASTContext &Context, bool &ByCopy);

  ASTContext &Context;
  llvm::DenseMap<std::pair<const VarDecl *, const Stmt *>, bool> Changed;
  llvm::DenseMap<const FunctionDecl *,
                 llvm::DenseMap<const ValueDecl *,
                                llvm::SmallVector<const DeclRefExpr *, 4>>>
      References;
};

/// The classifier of the AST of \p Context (CUseClassifier), made once.
CUseClassifier &useClassifier(ASTContext &Context);

} // namespace clang::tidy::malterlib

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_USECLASSIFIER_H
