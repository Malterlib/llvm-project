//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_ACTORPHASECHECK_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_ACTORPHASECHECK_H

#include "ListEffects.h"
#include "MalterlibCheck.h"
#include "NamingUtils.h"
#include "AnnotationVerifier.h"
#include "FlowEngine.h"
#include "FlowEntry.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/SmallVector.h"
#include <memory>
#include <set>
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
    // (What a unit records of its own is dropped at its end, never seen by
    // the next unit, whose declarations can be at the same addresses.)
    Repeated.invalidate();
    EntriesOfClassesChecked.clear();
    WrittenMisuses.clear();
    ListedCasts.clear();
    Unit = nullptr;
  }
  void onEndOfTranslationUnit() override;
  std::optional<TraversalKind> getCheckTraversalKind() const override {
    return TK_AsIs;
  }

private:
  void checkPhaseUse(const Expr *Use, const FunctionDecl *Function,
                     unsigned Phases, ASTContext &Context);
  void checkListedCast(const FunctionDecl *Function, ASTContext &Context);
  void checkFlagUse(const Expr *Use, const ValueDecl *Flag,
                    ASTContext &Context);
  /// The phase flags' rule at an assignment, a swap, an exchange, an owner's
  /// clearing or an explicit destructor call of the object \p Target
  /// designates (\p Pointee: what it points to, a destructor called through
  /// `->`): each phase flag it holds overwritten, unless made set.
  void checkFlagHolderAssignment(const Expr *Assignment, const Expr *Target,
                                 ASTContext &Context, bool Pointee = false);
  /// The lists of the phase rows (CListLists).
  CListLists lists() const;
  /// Reports a finding of the members that never change, of
  /// DMibStaticStorage, DMibActorEntriesOf or DMibReturnsPart at \p Loc, by
  /// its kind (reportStatic gives it the flow engine's findings).
  void reportVerificationAt(const CVerifyFinding &Finding, SourceLocation Loc,
                            ASTContext &Context);
  /// Reports a declaration made `DMibActorEntriesOf(Member)` that can't hold
  /// entries of \p Member (S1, S3).
  /// The class rule of DMibActorEntriesOf (VERIFY-GRAMMAR B): a class that
  /// declares such a member has each copy and move constructor and
  /// assignment deleted or user-provided.
  void checkEntriesOfClass(const CXXRecordDecl *Record);
  llvm::DenseSet<const CXXRecordDecl *> EntriesOfClassesChecked;
  /// The declaration misuses reported at a written declaration, each once,
  /// also when decided on an instantiation (round 338).
  llvm::DenseSet<std::pair<const Decl *, unsigned>> WrittenMisuses;
  void checkEntriesOfDeclaration(const DeclaratorDecl *Declared,
                                 ASTContext &Context);
  /// Reports `DMibActorEntryCleared(Member)` where it is a misuse
  /// (entryClearedMisuse), once at the written declaration.
  void checkEntryClearedDeclaration(const Decl *Declared, ASTContext &Context);
  /// Reports \p Written, declared \p Annotation, where its type (or that of
  /// the \p Member it names), \p Type as instantiated, isn't a container the
  /// configuration lists (unlistedCollection): a misuse that credits nothing.
  void reportUnlisted(const NamedDecl *Written, StringRef Annotation,
                      const FieldDecl *Member, QualType Type);
  /// The flow engine's debug mode (the `DebugExclusions` option: `count` or
  /// `list`): what it leaves out, by layer and reason, printed at the end of
  /// each translation unit (LOWERING.md §14).
  const std::string DebugExclusions;
  /// The option KeptConstParameters (default false; a boolean option of the
  /// configuration or of the options file, boolOption): whether the axiom of
  /// RULES §0 (a parameter by reference or pointer to const not declared
  /// DMibKeepsArgument keeps nothing) is checked in each function's body
  /// (flow::keptArgumentRows; Assignment 91 item 3).
  const bool KeptConstParameters;
  /// D26: a function whose declaration carries an annotation its callers rely
  /// on, converted at \p Ref to what carries none (a pointer, a pointer to
  /// member, a type-erased callable), loses it: reported unless the receiving
  /// declaration carries the same annotation or the conversion goes through
  /// the explicit drop. Of the option KeptConstParameters.
  void checkLostAtConversion(const DeclRefExpr *Ref,
                             const FunctionDecl *Function, ASTContext &Context);
  /// The debug option DebugNoNamedOwnObject: `true`, the names the checks
  /// still trust for the own object aren't used (setNamedOwnObject), for the
  /// gate that the declarations replace them; `list`, each declaration they
  /// credit is printed.
  const std::string DebugNoNamedOwnObject;
  /// The debug option DebugPhaseRows: `on` (the default) and no value, the
  /// check as it always runs; `dump`, also the lowering of each root of the
  /// main file printed. The values of the collection rule's earlier
  /// implementations are a configuration error (MalterlibCheck).
  const std::string DebugPhaseRowsOption;
  /// The lists (lists()) for code that can't be annotated, of the local rule.
  CListLists PhaseLists;
  /// The configuration of malterlib-cast-away-const (whether it runs, its
  /// lists), read once whether or not it runs: the flow engine asks that
  /// check's facts of declarations and leaves to it the casts it reports
  /// (CONTRACTS.md §2.12 phase 2).
  CCastAwayConstOptions CastAwayConst;
  /// The flow engine's findings, each reported at the end of the translation
  /// unit (reportStatic).
  using EStaticKind = CEngineFinding::EKind;
  using CStaticFinding = CEngineFinding;
  void reportStatic(const CStaticFinding &Each, ASTContext &Context);
  /// The words of a parameter that say what its function does with it, asked
  /// of the function's body (flow::CFlowEngine::leavesBody), whatever
  /// KeptConstParameters is: `DMibOnlyCompared`, `DMibLinkedBeside`; and of
  /// what a comparer of a container is given, that no address of it is kept.
  void checkBodyWords(ASTContext &Context);
  /// The parameters declared to be given what a function compares by
  /// (DMibGivenEntryComparer), in the order met.
  llvm::SetVector<const ParmVarDecl *> GivenComparers;
  /// The bodies of the classes that are declared `DMibKeepsContentWithin`,
  /// `DMibEndRunsContent` or have a member declared `DMibTellsContentHeld`, and
  /// of the functions whose result is one that holds what they are given: each is
  /// held to those words, whatever the options are.
  void checkContentWords(ASTContext &Context);
  /// The classes that carry one of the two, as they are defined and instantiated.
  llvm::SetVector<const CXXRecordDecl *> ContentClasses;
  /// The parameters declared `DMibResultHoldsCopyOfArgument` of functions that
  /// give an object of a class declared `DMibKeepsContentWithin`.
  llvm::SetVector<const ParmVarDecl *> IntoContent;
  ASTContext *Unit = nullptr;
  /// `DMibOwnActor` (AnnotationOwnActor): what is given to a parameter or
  /// stored into a member declared so is the own object of the code that
  /// gives it, or null (checkOwnActor); its misuses (ownActorMisuse).
  bool checkOwnActor(const ast_matchers::MatchFinder::MatchResult &Result);
  void checkOwnActorArguments(const FunctionDecl *Callee,
                              llvm::ArrayRef<const Expr *> Arguments,
                              unsigned Offset, ASTContext &Context);
  void checkOwnActorStored(const Expr *Stored, const FieldDecl *Field,
                          ASTContext &Context);
  /// The initialization of an aggregate \p Record by \p Inits, its bases'
  /// then its members', or of a union's \p UnionField: each member declared
  /// so (checkOwnActorStored).
  void checkOwnActorAggregate(const CXXRecordDecl *Record,
                              llvm::ArrayRef<const Expr *> Inits,
                              const FieldDecl *UnionField,
                              ASTContext &Context);
  /// The arguments pointing to an actor of the calls of `fg_Construct` whose
  /// class can't be told, reported at the end of the translation unit where
  /// it declares a constructor with a parameter declared so.
  std::vector<const Expr *> OwnActorUnknownConstructs;
  bool bOwnActorConstructors = false;
  /// The flow engine of the translation unit: the static-storage rows and the
  /// local collection rule verified on every root, the refused roots the
  /// rule needs reported.
  void runNewEngine(ASTContext &Context);

  const std::string RemovingMethods;
  const std::string IteratorMethods;
  const std::string FreshKeyFunctions;
  /// The node-stable owners, NodeStableContainers, which hold their entries
  /// by value: never a collection of entries of another member.
  const std::string NodeStableContainers;
  /// Their names without the kinds (nodeStableNames).
  const std::string NodeStableContainerNames;
  llvm::SmallVector<llvm::StringRef, 8> NodeStableContainerList;
  llvm::SmallVector<StringRef, 16> RemovingMethodList;
  llvm::SmallVector<StringRef, 8> IteratorMethodList;
  /// BuiltInElementAccessMethods: the member functions of a collection that
  /// isn't node-stable that only give access to its elements (listEffectOf:
  /// ElementAccess, not MovesElements).
  llvm::SmallVector<StringRef, 8> ElementAccessMethodList;
  llvm::SmallVector<StringRef, 4> FreshKeyFunctionList;

  /// The nodes checked before in the translation unit.
  CRepeatedMatches Repeated;

  /// Of each function or template, as it is written, whether its body is still
  /// to be held to MoveFunctions and ForwardFunctions (checkListedCast): not of
  /// one that they don't name, nor of one that is reported.
  llvm::DenseMap<const FunctionDecl *, bool> ListedCasts;
};

} // namespace clang::tidy::malterlib

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_ACTORPHASECHECK_H
