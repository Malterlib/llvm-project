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
#include "AnnotationVerifier.h"
#include "FlowEngine.h"
#include "FlowEntry.h"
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
    EntriesOfClassesChecked.clear();
    WrittenMisuses.clear();
    References.clear();
    OldStatic.clear();
    Unit = nullptr;
  }
  void onEndOfTranslationUnit() override;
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
  /// A view of the collection \p Field, a class that holds a non-const
  /// reference or pointer to it, like `mp_Items.f_Entries()`: each use of it
  /// is classified by the closed list of checkEntriesUse's calls
  /// (classifyCall), followed through copies and locals, or reported.
  void checkView(const Expr *View, const FieldDecl *Field, unsigned Phases,
                 ASTContext &Context, const Expr *Object, int Depth);
  /// The closed list of a member function \p Method called on the collection
  /// \p Field (\p OnView: on a view of it) that the operator kinds and the
  /// destructor don't decide: removing (RemovingMethods, or calling one on
  /// its object), iterator-making (IteratorMethods), giving the collection
  /// itself or a view of it, which are followed, proven harmless
  /// (provenHarmless), or else reported where it is called
  /// (reportGivenAway). \p Call is null where it is only named, at \p Named.
  void classifyCall(const CXXMethodDecl *Method, CMemberCall Call,
                    const Expr *Named, bool OnView, const FieldDecl *Field,
                    unsigned Phases, ASTContext &Context, const Expr *Object,
                    int Depth);
  /// Whether \p Method, called on the collection \p Field (or a view of
  /// it), can move its elements, so that a pointer to one dangles: of a
  /// collection that isn't node-stable, a declared owner of the buffer kinds
  /// of OwnerTypes (isBufferOwningType: `TCVector`, not of
  /// NodeStableContainers), every non-const member function but element
  /// access and
  /// iteration (`operator[]`, `operator()`, a value operator,
  /// IteratorMethods, BuiltInElementAccessMethods), which grows, shrinks,
  /// reorders or reserves it: a change, decided by the name and the kind,
  /// whatever its body shows.
  bool movesElements(const CXXMethodDecl *Method, const FieldDecl *Field,
                     ASTContext &Context) const;
  /// A cast \p Cast of the address of an object that holds a collection by
  /// value (a holder, the actor's `this`) to an unrelated object pointer
  /// that isn't to const (`void *`, `unsigned char *`, `char *`, another
  /// class) or to an integer: a view of its representation, through which
  /// the collection can be overwritten unseen: a change of each collection it
  /// holds, where it is formed (not where given to memset or placement new,
  /// which is reported there).
  void checkRepresentationCast(const CastExpr *Cast, ASTContext &Context);
  /// Verifies DMibRemovesNoEntries on \p Function, a definition: its body
  /// is proven harmless by the proof a call that sees it uses
  /// (provenHarmless), else reported once at the written declaration.
  void verifyRemovesNoEntries(const FunctionDecl *Function);
  /// Reports that the collection \p Field is given away at \p Site, to
  /// \p To where there is one, where nothing can follow it.
  void reportGivenAway(const Expr *Site, const FieldDecl *Field,
                       const NamedDecl *To, ASTContext &Context);
  /// \p Pointee: \p Target points to the object (a destructor called
  /// through `->`). \p Destroys: \p Assignment destroys the object (a
  /// destructor call, `std::destroy_at`).
  void checkFlagHolderAssignment(const Expr *Assignment, const Expr *Target,
                                 ASTContext &Context, bool Pointee = false,
                                 bool Destroys = false);
  /// \p Kept: \p Site keeps a view of the collection where it can outlive
  /// the function, in \p Receiver where that is a member: a constructor,
  /// destructor or default member initializer, which may remove themselves,
  /// report it as given away, and a member declared DMibActorEntries with the
  /// same phases follows it. \p Whole: the type of the object \p Site ends,
  /// keeps or hands over as a whole, with everything it holds (a destructor
  /// call, `std::destroy_at`, what an owning pointer does with what it owns);
  /// null otherwise.
  void checkChange(const Expr *Site, const Expr *Object, const Expr *Key,
                   const FieldDecl *Field, unsigned Phases,
                   ASTContext &Context, bool Kept = false,
                   const ValueDecl *Receiver = nullptr,
                   QualType Whole = QualType());
  /// Reports what the verification of the annotations finds
  /// (verifyAnnotations).
  void reportVerification(const CVerifyFinding &Finding, ASTContext &Context);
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
  /// The removals the phase rule's walk finds (checkChange) of a member a
  /// pointer of its class is declared `DMibActorEntryCleared` of, which the
  /// new engine's rows of that annotation verify; of the translation unit.
  flow::CRemovals ClearedRemovals;
  /// The functions (enclosingPhaseFunction) whose removal of a member the
  /// phase rule accepts by the call's own fresh key (Owner), which the entry
  /// credits then don't credit in (CONTRACTS.md §2.3 (a)); of the
  /// translation unit.
  llvm::DenseSet<std::pair<const FunctionDecl *, const FieldDecl *>>
      OwnerRemovals;

  /// Which engine verifies each rule of this check the new core has rows of
  /// (`DMibStaticStorage`, `DMibActorEntriesOf`, `DMibReturnsPart`,
  /// `DMibNotGivenBack` (new engine only), and the members that never change,
  /// `DMibSetInConstructor` and `const` members): the `Engine` option (`old`,
  /// `new` or `both`) when given, one value for every rule (`both` compares
  /// each rule's findings with its own); when not given, the rules the
  /// `NewEngineRules` option names are the new engine's and the others the
  /// old engine's (CEngineSelection; its default is
  /// flow::DefaultNewEngineRules). The declaration rules of these (the
  /// misuses, the class rule, a pointer declaration given no value) are the
  /// old engine's in all three.
  const std::string EngineOption;
  const std::string NewEngineRules;
  const flow::CEngineSelection Engines;
  /// The new engine's debug mode (the `DebugExclusions` option: `count` or
  /// `list`): what it leaves out, by layer and reason, printed at the end of
  /// each translation unit (LOWERING.md §14).
  const std::string DebugExclusions;
  /// The debug option DebugNoNamedOwnObject: `true`, the names the checks
  /// still trust for the own object aren't used (setNamedOwnObject), for the
  /// gate that the declarations replace them; `list`, each declaration they
  /// credit is printed.
  const std::string DebugNoNamedOwnObject;
  /// The configuration of malterlib-cast-away-const (whether it runs, its
  /// lists), read once whether or not it runs: the new engine asks that
  /// check's facts of declarations and leaves to it the casts it reports
  /// (CONTRACTS.md §2.12 phase 2).
  CCastAwayConstOptions CastAwayConst;
  /// Of `both`, the old engine's static-storage findings, compared with the
  /// new engine's at the end of the translation unit: where each is
  /// reported, about what, and its text.
  using EStaticKind = CEngineFinding::EKind;
  using CStaticFinding = CEngineFinding;
  static const char *staticKindName(EStaticKind Kind);
  void reportStatic(const CStaticFinding &Each, ASTContext &Context);
  std::vector<CStaticFinding> OldStatic;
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
  /// The arguments pointing to an actor of the calls of `fg_Construct` whose
  /// class can't be told, reported at the end of the translation unit where
  /// it declares a constructor with a parameter declared so.
  std::vector<const Expr *> OwnActorUnknownConstructs;
  bool bOwnActorConstructors = false;
  /// Whether \p Finding is one of the rules the new core has rows of
  /// (`DMibStaticStorage`, `DMibActorEntriesOf`), and of which.
  static bool isStaticFinding(const CVerifyFinding &Finding);
  static std::optional<flow::EAnnotation>
  engineRuleOf(const CVerifyFinding &Finding);
  /// The new engine of the translation unit: the static-storage rows
  /// verified on every root, the refused roots the rule needs reported.
  void runNewEngine(ASTContext &Context);

  const std::string RemovingMethods;
  const std::string IteratorMethods;
  const std::string FreshKeyFunctions;
  /// The node-stable owners, NodeStableContainers, which hold their entries
  /// by value: never a collection of entries of another member.
  const std::string NodeStableContainers;
  llvm::SmallVector<llvm::StringRef, 8> NodeStableContainerList;
  llvm::SmallVector<StringRef, 16> RemovingMethodList;
  llvm::SmallVector<StringRef, 8> IteratorMethodList;
  /// BuiltInElementAccessMethods: the member functions of a collection that
  /// isn't node-stable that only give access to its elements (movesElements).
  llvm::SmallVector<StringRef, 8> ElementAccessMethodList;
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
