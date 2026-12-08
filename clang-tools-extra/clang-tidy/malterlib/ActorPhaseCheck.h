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
#include "llvm/ADT/DenseSet.h"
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
    HarmlessDecided.clear();
    HarmlessDeciding.clear();
    Unit = nullptr;
  }
  void onEndOfTranslationUnit() override;
  std::optional<TraversalKind> getCheckTraversalKind() const override {
    return TK_AsIs;
  }

private:
  /// What a proof (provenHarmless) found in the body it walks: a change of
  /// the object or of a part of it (checkChange), or what the rule would
  /// report as given away or not followed (reportGivenAway).
  struct CProof {
    bool bChanges = false;
    bool bUnfollowed = false;
  };
  /// The collection the phase rule's walk follows (checkEntriesUse,
  /// checkIterator, checkIteratorUses, checkView, classifyCall, checkChange,
  /// reportGivenAway): a member declared DMibActorEntries or
  /// DMibActorEntryCleared, whose changes are reported; or in a proof
  /// (provenHarmless) the object of a body or a part of it, whose changes the
  /// proof records instead.
  struct CWalked {
    /// The member, null in a proof.
    const FieldDecl *Field = nullptr;
    /// The collection's class: the member's type past arrays, or the class of
    /// what the proof walks.
    QualType Collection;
    /// In a proof, what it found.
    CProof *Proof = nullptr;
    /// Reached through a pointer or reference data member that isn't to the
    /// collection itself (a node it links, another object): what changes
    /// through it can't be followed, a change is reported as given away
    /// (reportGivenAway).
    bool bUnfollowable = false;

    CWalked(const FieldDecl *Field)
        : Field(Field),
          Collection(Field->getType()->getBaseElementTypeUnsafe(), 0) {}
    CWalked(QualType Collection, CProof *Proof)
        : Collection(Collection), Proof(Proof) {}
    /// The same walk of another collection: a part held by value
    /// (\p Unfollowable false) or what a pointer or reference member refers to.
    CWalked of(QualType Other, bool Unfollowable) const {
      CWalked Result = *this;
      Result.Collection = QualType(Other->getBaseElementTypeUnsafe(), 0);
      Result.bUnfollowable |= Unfollowable;
      return Result;
    }
    const CXXRecordDecl *record() const {
      return Collection.isNull() ? nullptr : Collection->getAsCXXRecordDecl();
    }
  };
  void checkPhaseUse(const Expr *Use, const FunctionDecl *Function,
                     unsigned Phases, ASTContext &Context);
  void checkFlagUse(const Expr *Use, const ValueDecl *Flag,
                    ASTContext &Context);
  void checkEntriesUse(const Expr *Use, const CWalked &Walked,
                       unsigned Phases, ASTContext &Context, int Depth,
                       const Expr *Object);
  /// A data member \p Data of the collection named at \p Member: its
  /// implementation, changed where it isn't only read; a pointer or
  /// reference member followed to what it refers to; in a proof, a part held
  /// by value walked as a collection of its own class (provenHarmless).
  void checkDataMember(const MemberExpr *Member, const FieldDecl *Data,
                       const CWalked &Walked, unsigned Phases,
                       ASTContext &Context, int Depth, const Expr *Object);
  void checkIterator(const Expr *Iterator, const CWalked &Walked,
                     unsigned Phases, ASTContext &Context, const Expr *Object,
                     int Depth);
  void checkIteratorUses(const VarDecl *Iterator, const CWalked &Walked,
                         unsigned Phases, ASTContext &Context,
                         const Expr *Object, int Depth,
                         const Expr *Origin = nullptr);
  /// A view of the collection \p Field, a class that holds a non-const
  /// reference or pointer to it, like `mp_Items.f_Entries()`: each use of it
  /// is classified by the closed list of checkEntriesUse's calls
  /// (classifyCall), followed through copies and locals, or reported.
  void checkView(const Expr *View, const CWalked &Walked, unsigned Phases,
                 ASTContext &Context, const Expr *Object, int Depth);
  /// The closed list of a member function \p Method called on the collection
  /// \p Field (\p OnView: on a view of it) that the operator kinds and the
  /// destructor don't decide: removing (RemovingMethods, or calling one on
  /// its object), iterator-making (IteratorMethods), giving the collection
  /// itself or a view of it, which are followed, proven harmless
  /// (provenHarmless), or else reported where it is called
  /// (reportGivenAway). \p Call is null where it is only named, at \p Named.
  void classifyCall(const CXXMethodDecl *Method, CMemberCall Call,
                    const Expr *Named, bool OnView, const CWalked &Walked,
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
  bool movesElements(const CXXMethodDecl *Method, const CWalked &Walked,
                     ASTContext &Context) const;
  /// A view of the representation of an object that holds a collection by
  /// value (a holder, the actor's `this`), formed at \p Site as \p To from
  /// \p Operand: a cast of a kind that makes one (the closed list of cast
  /// kinds, representationOf) or `std::bit_cast`, of the object's address
  /// (addressedObject: `&E`, `this`, `std::addressof`, laundered, an
  /// unchanged local holding one) to an unrelated object pointer that isn't
  /// to const (`void *`, `unsigned char *`, another class) or to an integer,
  /// or of the object itself (\p ObjectView, `reinterpret_cast<T &>`) to an
  /// unrelated type that isn't const: through it the collection can be
  /// overwritten unseen: a change of each collection it holds, where it is
  /// formed (not where given to memset or placement new, which is reported
  /// there).
  void checkRepresentationCast(const Expr *Site, QualType To,
                               const Expr *Operand, bool ObjectView,
                               ASTContext &Context);
  /// Verifies DMibRemovesNoEntries on \p Function, a definition: its body
  /// is proven harmless by the proof a call that sees it uses
  /// (provenHarmless), else reported once at the written declaration.
  void verifyRemovesNoEntries(const FunctionDecl *Function);
  /// What provenHarmless proves of a body, from the best to the worst.
  enum class EHarmless {
    /// Neither changes its object nor gives it away.
    Harmless,
    /// Changes its object or a part of it, and gives nothing away.
    Removes,
    /// Gives its object, a part of it or a view of it away where nothing
    /// follows it, or has no body to walk.
    Unproven
  };
  /// Whether a call of \p Function on an object of the collection class
  /// \p Collection (\p OnView: on a view of it) can remove from it: the
  /// phase rule's own walk (checkEntriesUse, or checkView of a view) of every
  /// use in its seen body of its object (`this`, or its explicit object
  /// parameter) and, through the walk, of each part the object holds by
  /// value, as the collection; a change it finds is Removes, what the walk
  /// would report as given away is Unproven. A function of a class of
  /// NodeStableContainers is decided by the configuration's lists, which
  /// name what of it removes (RemovingMethods) and makes iterators
  /// (IteratorMethods): Harmless. Memoized per function, class and kind of
  /// object; a function that its own proof reaches again is Unproven.
  EHarmless provenHarmless(const FunctionDecl *Function,
                           const CXXRecordDecl *Collection, bool OnView);
  /// Of provenHarmless, of the translation unit: what is decided, and what
  /// is being decided.
  llvm::DenseMap<std::tuple<const Decl *, const Decl *, int>, EHarmless>
      HarmlessDecided;
  llvm::DenseSet<std::tuple<const Decl *, const Decl *, int>> HarmlessDeciding;
  /// Reports that the collection \p Field is given away at \p Site, to
  /// \p To where there is one, where nothing can follow it.
  void reportGivenAway(const Expr *Site, const CWalked &Walked,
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
                   const CWalked &Walked, unsigned Phases,
                   ASTContext &Context, bool Kept = false,
                   const ValueDecl *Receiver = nullptr,
                   QualType Whole = QualType());
  /// Reports a finding of the members that never change, of
  /// DMibStaticStorage, DMibActorEntriesOf or DMibReturnsPart at \p Loc, by
  /// its kind (reportStatic gives it the new engine's findings).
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
  /// The new engine's findings, each reported at the end of the translation
  /// unit (reportStatic).
  using EStaticKind = CEngineFinding::EKind;
  using CStaticFinding = CEngineFinding;
  void reportStatic(const CStaticFinding &Each, ASTContext &Context);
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
