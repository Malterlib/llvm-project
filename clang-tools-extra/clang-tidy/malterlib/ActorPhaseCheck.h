//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_ACTORPHASECHECK_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_ACTORPHASECHECK_H

#include "MalterlibCheck.h"
#include "NamingUtils.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/SmallVector.h"
#include <memory>
#include <string>

namespace clang::tidy::malterlib {

/// Verifies the phase contracts of `Mib/Core/TidyAnnotations`: a
/// `DMibActorPhase` function is only used where the actor is in one of its
/// phases, a `DMibActorPhaseFlag` is only ever set to `true`, and a collection
/// declared with `DMibActorEntries` only loses entries in the phases it names
/// or, for `Owner`, by the call that added them.
///
/// For the user-facing documentation see:
/// https://clang.llvm.org/extra/clang-tidy/checks/malterlib/actor-phase.html
class ActorPhaseCheck : public MalterlibCheck {
public:
  ActorPhaseCheck(StringRef Name, ClangTidyContext *Context);
  bool isLanguageVersionSupported(const LangOptions &LangOpts) const override {
    return LangOpts.CPlusPlus;
  }
  void storeCheckOptions(ClangTidyOptions::OptionMap &Opts) override;
  void registerMatchers(ast_matchers::MatchFinder *Finder) override;
  void check(const ast_matchers::MatchFinder::MatchResult &Result) override;
  void onStartOfTranslationUnit() override {
    Repeated.invalidate();
    References.clear();
  }
  std::optional<TraversalKind> getCheckTraversalKind() const override {
    return TK_AsIs;
  }

private:
  void checkPhaseUse(const Expr *Use, const FunctionDecl *Function,
                     unsigned Phases, ASTContext &Context);
  void checkFlagUse(const Expr *Use, const ValueDecl *Flag,
                    ASTContext &Context);
  void checkEntriesUse(const Expr *Use, const FieldDecl *Field,
                       unsigned Phases, ASTContext &Context, int Depth,
                       const Expr *Object);
  void checkIterator(const Expr *Iterator, const FieldDecl *Field,
                     unsigned Phases, ASTContext &Context, const Expr *Object,
                     int Depth);
  void checkIteratorUses(const VarDecl *Iterator, const FieldDecl *Field,
                         unsigned Phases, ASTContext &Context,
                         const Expr *Object, int Depth,
                         const Expr *Origin = nullptr);
  void checkFlagHolderAssignment(const Expr *Assignment, const Expr *Target,
                                 ASTContext &Context);
  void checkChange(const Expr *Site, const Expr *Object, const Expr *Key,
                   const FieldDecl *Field, unsigned Phases,
                   ASTContext &Context);
  /// How an operation on an object changes the members that never change
  /// after their object is made that it holds (checkFixedHolder).
  enum class EHolderChange { Replaced, MovedFrom, Ended };
  struct CFixedUse;
  /// Reports where \p Use, which names \p Field, a member that never changes
  /// after its object is made (const itself or `DMibSetInConstructor`), on
  /// the object `this` points to as \p OnThis tells, changes it outside a
  /// constructor or the destructor of its class on the object it makes or
  /// ends (fixedChange).
  void checkFixedUse(const Expr *Use, const FieldDecl *Field, bool OnThis,
                     ASTContext &Context);
  /// Reports the members declared `DMibSetInConstructor` that \p Operation
  /// replaces or moves out of \p Object as a whole, or of \p Kind Ended,
  /// also the const ones, ending or making again in place \p Object, a member
  /// held by value, or what \p Object points to with \p Address.
  void checkFixedHolder(const Expr *Operation, const Expr *Object,
                        EHolderChange Kind, ASTContext &Context,
                        bool Address = false);
  /// The change that the use \p E of what never changes makes, of what it
  /// designates, or with \p Through of what it points or leads to, from what
  /// it is a part of: each kind of what it is in classified, in a const view,
  /// what its type tells, only by a cast that takes the const away; null when
  /// it changes nothing.
  const Stmt *fixedChange(const Expr *E, bool Through, CFixedUse &Use,
                          int Depth);
  /// What \p Variable, a local initialized or assigned \p Origin, changes
  /// through each of its uses that \p Origin can reach.
  const Stmt *fixedAlias(const VarDecl *Variable, const Expr *Origin,
                         bool Through, bool Const, CFixedUse &Use, int Depth);
  /// What \p Call, given \p E, changes: its object, moved or forwarded, its
  /// address, or as the argument of a parameter (fixedParameter).
  const Stmt *fixedCall(const CallExpr *Call, const Expr *E, bool Through,
                        bool Const, CFixedUse &Use, int Depth);
  /// What a parameter of type \p Parameter, given it at \p Site, can change.
  const Stmt *fixedParameter(QualType Parameter, const Expr *Site,
                             bool Through, bool Const, CFixedUse &Use);
  /// What calling \p Method on it changes: nothing of a const one, and of
  /// one that isn't, with a const twin, what is done with what it gives.
  const Stmt *fixedMethod(const CallExpr *Call, const CXXMethodDecl *Method,
                          bool Const, CFixedUse &Use, int Depth);
  /// What is done with \p Result, what a call gives of it.
  const Stmt *resultChange(const Expr *Result, CFixedUse &Use, int Depth);
  /// \p Change, when it counts: it can run, and it isn't in a constructor or
  /// the destructor of the class of the member on the object it makes or
  /// ends, as where the member is named is.
  const Stmt *countedChange(const Stmt *Change, CFixedUse &Use);

  const std::string RemovingMethods;
  const std::string IteratorMethods;
  const std::string FreshKeyFunctions;
  llvm::SmallVector<StringRef, 16> RemovingMethodList;
  llvm::SmallVector<StringRef, 8> IteratorMethodList;
  llvm::SmallVector<StringRef, 4> FreshKeyFunctionList;
  /// The references to \p Variable in the body of \p Function.
  llvm::ArrayRef<const DeclRefExpr *> referencesTo(const FunctionDecl *Function,
                                                   const ValueDecl *Variable);

  /// The nodes checked before in the translation unit.
  CRepeatedMatches Repeated;
  /// The references to the variables of each function, found once for each
  /// function in the translation unit, which many aliases are looked up in.
  llvm::DenseMap<const FunctionDecl *,
                 llvm::DenseMap<const ValueDecl *,
                                llvm::SmallVector<const DeclRefExpr *, 4>>>
      References;
};

} // namespace clang::tidy::malterlib

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_ACTORPHASECHECK_H
