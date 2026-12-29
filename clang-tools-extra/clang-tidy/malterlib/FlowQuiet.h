//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// The early question of the flow engine: whether a root's code holds anything
// a rule can speak of, before its graph is built and it is lowered.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWQUIET_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWQUIET_H

#include "FlowLowering.h"
#include "FlowRules.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/SmallVector.h"

namespace clang {
class APValue;
} // namespace clang

namespace clang::tidy::malterlib::flow {

/// Tells the roots that are QUIET: the engine would lower them, find that
/// nothing in them is any rule's (CFlowEngine::solveNeeded) and drop them. In
/// most units that is nearly every root.
///
/// A root is quiet only by what is shown of ALL of its code, in one walk down:
///
/// 1. Each statement is of a kind on ONE CLOSED LIST (plain): one that the
///    lowering takes (nothing of it is refused, clang builds a graph of it) and
///    that makes no closure, applies no default and runs nothing that isn't in
///    the walk. Every other kind is the rest: the root isn't quiet.
/// 2. Nothing a rule is of is named. What solveNeeded asks of a lowered body are
///    declarations that carry an annotation of a rule, and objects copied whole
///    that hold a member that does. Every declaration that the lowering can write
///    into its form is named by the code walked here, or by what that names: of a
///    function its parameters; of a class its bases, its destructor and its
///    virtual functions (a call of one is told as its overrider's where the
///    object's class is known); of a constant what its value designates; and of a
///    class whose object is made of its members or copied, these.
/// 3. No const is taken away, by a cast or by a function declared to, and
///    nothing of the local rule is written (CLocalWritten).
/// 4. It gives nothing to the solves of other roots, which are told what the
///    captures of a closure are given: it makes no closure, is no function of
///    one's class (a copy constructor writes the captures) and names no
///    capture.
///
/// A rule of the bodies of the functions that carry its annotation (bodyRule)
/// isn't asked for: the engine doesn't ask this of a root such a rule has. For
/// any other, `rules` says what of it is asked, by one switch over the sites.
class CQuietRoots {
public:
  CQuietRoots(ASTContext &Context, llvm::ArrayRef<CRow> Rows,
              CCastAwayConstFacts &Facts);

  /// Whether a rule of the rows can have something to say of a root that no
  /// walk of its code tells (a rule that is of every root): none is quiet then.
  bool asked() const { return bAsked; }

  /// Whether \p Root is quiet. \p Why: of one that isn't, the first thing that
  /// makes it so.
  bool quiet(const CRoot &Root, const char **Why = nullptr);

private:
  /// What a declaration or a class is for the question: a rule's (Loud), or a
  /// const member, which is one's only where a cast can take const away; of a
  /// class, also whether it holds a member that is a rule's (Holds), which is
  /// one's only where an object of it is made of its members or copied. Open:
  /// while it is decided.
  enum EFact : uint8_t {
    Quiet = 0,
    Loud = 1,
    ConstMember = 2,
    Holds = 4,
    Open = 8
  };

  void rules(llvm::ArrayRef<CRow> Rows);
  uint8_t of(const Decl *Declared);
  uint8_t decide(const Decl *Declared);
  bool loud(const Decl *Declared) { return of(Declared) & (Loud | Open); }
  uint8_t ofClass(const CXXRecordDecl *Class);
  uint8_t decideClass(const CXXRecordDecl *Class);
  /// Of the class of an object of \p Type, or of one it refers or points to.
  uint8_t ofType(QualType Type);
  bool loudType(QualType Type) { return ofType(Type) & (Loud | Open); }
  /// Of an object of \p Type that is made of its members or copied.
  bool loudCopy(QualType Type) { return ofType(Type) & (Loud | Holds | Open); }
  bool loudConstant(const APValue &Value);
  bool loudConstantOf(const VarDecl *Variable);

  /// One root's walk.
  struct CWalk;
  const char *owner(const CRoot &Root, CWalk &Walk);
  const char *node(const Stmt *Each, CWalk &Walk);
  const char *declared(const DeclStmt *Statement);
  const char *converted(const CastExpr *Cast, CWalk &Walk);

  ASTContext &Context;
  CCastAwayConstFacts &Facts;
  /// The annotations that make a declaration that carries one a rule's.
  llvm::SmallVector<EAnnotation, 8> Annotations;
  /// Those that make a class that holds a member that carries one a rule's
  /// wherever an object of it is named (a change of the holder is one of it).
  llvm::SmallVector<EAnnotation, 2> OfHolders;
  bool bConstMember = false;
  bool bLocal = false;
  bool bAsked = true;
  llvm::DenseMap<const Decl *, uint8_t> Decls;
  llvm::DenseMap<const CXXRecordDecl *, uint8_t> Classes;
  llvm::DenseMap<const void *, uint8_t> Types;
};

} // namespace clang::tidy::malterlib::flow

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWQUIET_H
