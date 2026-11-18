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
#include "UseClassifier.h"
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
  /// What a defaulted operation does to an object that holds members:
  /// replaces them by a copy assignment, by a move assignment, or moves out
  /// of it.
  enum class EHolderChange { Replaced, ReplacedByMove, MovedFrom };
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
  /// Reports a declaration made `DMibActorEntriesOf(Member)` that can't hold
  /// entries of \p Member (S1, S3).
  void checkEntriesOfDeclaration(const DeclaratorDecl *Declared,
                                 ASTContext &Context);
  /// \p Into is of the object \p Owner: only null or an entry of its member
  /// is given it; of an object that can't be told, only null.
  void checkEntriesOfValue(const Expr *Value, const Decl *Into,
                           ASTContext &Context,
                           CObjectRoot Owner = g_ThisObject);
  /// Reports \p Value, given to \p Into, a declaration that is
  /// `DMibStaticStorage`, when it isn't shown to be static or null
  /// (staticStorageOf).
  void checkStaticValue(const Expr *Value, const Decl *Into,
                        ASTContext &Context, bool CanTell = true);
  /// Reports where \p Use, which names \p Declared, a pointer declared
  /// `DMibStaticStorage`, is assigned what isn't shown to be static or null,
  /// or is changed or given where what it is set to can't be told: its uses
  /// followed as fixedChange follows them.
  void checkStaticUse(const Expr *Use, const ValueDecl *Declared,
                      ASTContext &Context);
  /// Reports where \p Use, which names \p Field, a member declared
  /// `DMibActorEntriesOf(Member)`, is given what isn't shown to be an entry of
  /// that member, or null (isEntryOf), or is changed or given where what is
  /// put in it can't be told: its uses followed as fixedChange follows them.
  void checkEntriesOfFieldUse(const Expr *Use, const FieldDecl *Field,
                              ASTContext &Context);
  /// The same of a pointer parameter declared so: what it is assigned is
  /// verified where it is, so it holds an entry wherever it is used.
  void checkEntriesOfParameterUse(const DeclRefExpr *Use,
                                  const ParmVarDecl *Parameter,
                                  ASTContext &Context);

  const std::string RemovingMethods;
  const std::string IteratorMethods;
  const std::string FreshKeyFunctions;
  /// The node-stable owners, NodeStableContainers, which hold their entries
  /// by value: never a collection of entries of another member.
  const std::string NodeStableContainers;
  llvm::SmallVector<llvm::StringRef, 8> NodeStableContainerList;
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
