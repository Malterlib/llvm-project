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
  /// How a defaulted operation on an object changes the members declared
  /// `DMibSetInConstructor` that it holds (checkFixedHolder).
  enum class EHolderChange { Replaced, MovedFrom };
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
  struct CFixedUse;
  /// Reports where \p Use, which names \p Field, a member declared
  /// `DMibSetInConstructor`, on the object `this` points to as \p OnThis
  /// tells, is changed as a const member couldn't be, or given as what isn't
  /// const where it isn't followed, outside a constructor or the destructor of
  /// its class on the object it makes or ends (fixedChange).
  void checkFixedUse(const Expr *Use, const FieldDecl *Field, bool OnThis,
                     ASTContext &Context);
  /// Reports the members declared `DMibSetInConstructor` that \p Operation, a
  /// defaulted assignment of \p Object or a defaulted move from it, replaces
  /// or moves out (fixedFieldsHeld).
  void checkFixedHolder(const Expr *Operation, const Expr *Object,
                        EHolderChange Kind, ASTContext &Context);
  /// The change that the use \p E of the member makes, of what it designates,
  /// or with \p Through of what it points or leads to, in a view that isn't
  /// const: each kind of what it is in classified, what a step gives by what
  /// it is in in turn; null when it changes nothing. A const view isn't
  /// followed.
  const Stmt *fixedChange(const Expr *E, bool Through, CFixedUse &Use,
                          int Depth);
  /// What \p Variable, a local initialized or assigned \p Origin, changes
  /// through each of its uses that \p Origin can reach; declared as what
  /// isn't const, a change itself.
  const Stmt *fixedAlias(const VarDecl *Variable, const Expr *Origin,
                         bool Through, CFixedUse &Use, int Depth);
  /// What \p Call, given \p E, changes: its object, moved or forwarded, its
  /// address, or as the argument of a parameter (fixedParameter).
  const Stmt *fixedCall(const CallExpr *Call, const Expr *E, bool Through,
                        CFixedUse &Use, int Depth);
  /// What a parameter of type \p Parameter, given it at \p Site, can change.
  const Stmt *fixedParameter(QualType Parameter, const Expr *Site,
                             bool Through, CFixedUse &Use);
  /// What calling \p Method on it changes: nothing of a const one, and of
  /// one that isn't, with a const twin, what is done with what it gives.
  const Stmt *fixedMethod(const CallExpr *Call, const CXXMethodDecl *Method,
                          CFixedUse &Use, int Depth);
  /// What is done with \p Result, what a call gives of it.
  const Stmt *resultChange(const Expr *Result, CFixedUse &Use, int Depth);
  /// \p Change, when it counts: it can run, and it isn't in a constructor or
  /// the destructor of the class of the member on the object it makes or
  /// ends, as where the member is named is, unless it gives a view that
  /// isn't const to what outlives the call (\p Escape).
  const Stmt *countedChange(const Stmt *Change, CFixedUse &Use, bool Escape);
  /// Whether the closure \p Lambda makes is kept beyond what is followed:
  /// anything but called where it is made or held in a local only called.
  bool closureEscapes(const LambdaExpr *Lambda, ASTContext &Context);
  /// The outermost lambda around \p Ref, a use of \p Variable, that captures
  /// it and isn't called where it is made, by copy as \p ByCopy tells.
  const LambdaExpr *capturingClosure(const DeclRefExpr *Ref,
                                     const VarDecl *Variable,
                                     ASTContext &Context, bool &ByCopy);
  void checkEntriesOfValue(const Expr *Value, const Decl *Into,
                           ASTContext &Context);
  /// Reports where \p Use, which names \p Field, a member declared
  /// `DMibActorEntriesOf(Member)`, is given what isn't shown to be an entry of
  /// that member, or null (isEntryOf), or is changed or given where what is
  /// put in it can't be told: its uses followed as fixedChange follows them.
  void checkEntriesOfFieldUse(const Expr *Use, const FieldDecl *Field,
                              ASTContext &Context);
  /// What a call of \p Method, which isn't const, on a member declared
  /// `DMibActorEntriesOf`, puts in it that isn't shown to be an entry.
  const Stmt *entriesGiven(const CallExpr *Call, const CXXMethodDecl *Method,
                           CFixedUse &Use, int Depth);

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
