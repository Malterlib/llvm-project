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
    Repeated.invalidate();
    EntriesOfClassesChecked.clear();
    WrittenMisuses.clear();
    References.clear();
    Unit = nullptr;
  }
  void onEndOfTranslationUnit() override;
  std::optional<TraversalKind> getCheckTraversalKind() const override {
    return TK_AsIs;
  }

private:
  /// The collection the phase rule's walk follows (checkEntriesUse,
  /// checkIterator, checkIteratorUses, checkView, followEffect, checkChange,
  /// reportGivenAway): a member declared DMibActorEntries, or a Member a
  /// pointer is declared DMibActorEntryCleared of, whose changes are
  /// reported.
  struct CWalked {
    /// The member.
    const FieldDecl *Field = nullptr;
    /// The collection's class: the member's type past arrays, or what a
    /// pointer or reference data member of it refers to.
    QualType Collection;
    /// The walk of a holder (holderSink), not of a collection: the expression
    /// it began at, an object that holds annotated collections or phase flags
    /// (`mp_State`, `Local`) or `this` of one; Collection is its class. Only
    /// what writes its bytes, makes an object there or ends it, and a view of
    /// its representation, is reported; the rest of the walk follows its
    /// aliases as a collection's.
    const Expr *Holder = nullptr;
    /// Reached through a pointer or reference data member that isn't to the
    /// collection itself (a node it links, another object): what changes
    /// through it can't be followed, a change is reported as given away
    /// (reportGivenAway).
    bool bUnfollowable = false;

    CWalked(const FieldDecl *Field)
        : Field(Field),
          Collection(Field->getType()->getBaseElementTypeUnsafe(), 0) {}
    static CWalked holder(const Expr *Origin, QualType Type) {
      CWalked Result(Type);
      Result.Holder = Origin;
      return Result;
    }
    explicit CWalked(QualType Type)
        : Collection(Type->getBaseElementTypeUnsafe(), 0) {}
    /// The same walk of what a pointer or reference data member refers to
    /// that isn't the collection itself.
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
  /// reference member followed to what it refers to.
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
  /// is classified by the list knowledge (listEffectOf, followEffect),
  /// followed through copies and locals, or reported.
  void checkView(const Expr *View, const CWalked &Walked, unsigned Phases,
                 ASTContext &Context, const Expr *Object, int Depth);
  /// What the walk does with \p Effect, what the lists say a member function
  /// \p Method called on the collection or a view of it does (listEffectOf):
  /// a change reported where it is called (checkChange), what it gives
  /// followed (the collection itself, a view, an iterator), what isn't
  /// followed reported where it is called (reportGivenAway), or nothing.
  /// \p Call is null where it is only named, at \p Named. One switch over the
  /// closed list, without a default.
  void followEffect(const CListEffect &Effect, CMemberCall Call,
                    const Expr *Named, const NamedDecl *Method,
                    const CWalked &Walked, unsigned Phases,
                    ASTContext &Context, const Expr *Object, int Depth);
  /// What the walk does with what the lists say a member function \p Method
  /// called (\p Call) or named on an iterator of the collection does
  /// (listEffectOf): a removal reported at \p Site, another iterator of it
  /// followed, or nothing.
  void followIteratorEffect(const CXXMethodDecl *Method, CMemberCall Call,
                            const Expr *Site,
                            const CXXRecordDecl *IteratorClass,
                            const CWalked &Walked, unsigned Phases,
                            ASTContext &Context, const Expr *Object,
                            int Depth);
  /// A use of a call on (or given) the walked collection, a view or an
  /// iterator of it: the walk's own lists and its class (listEffectOf).
  CListUse listUse(const FunctionDecl *Callee, CMemberCall Call,
                   EListReceiver Receiver, const CWalked &Walked) const;
  /// The walk's lists (CListLists).
  CListLists lists() const;
  /// In a walk of a holder (CWalked::Holder): whether what \p Given gives,
  /// past parentheses and the casts that keep it (representationOf: Same),
  /// reaches what writes its bytes, makes an object there or ends it
  /// (placementOf, `delete`), reported as the holder's assignment
  /// (checkFlagHolderAssignment), or a view of its representation
  /// (checkRepresentationCast), or a parameter of rvalue-reference type it is
  /// bound to as an rvalue, which moves it out (checkMovedOut): one walk of
  /// the holder, its address and its aliases, the collection's own
  /// (checkEntriesUse).
  /// \p Moved, an object holding annotated collections or phase flags as it
  /// is bound by \p Site to a parameter of rvalue-reference type: each
  /// collection it holds changed, each flag taken.
  void checkMovedOut(const Expr *Site, const Expr *Moved, const CWalked &Walked,
                     ASTContext &Context);
  bool holderSink(const Expr *Given, const CWalked &Walked,
                  ASTContext &Context);
  /// A view of the representation of the holder \p Walked walks, formed at
  /// \p Site as \p To from \p Operand (its address, or with \p ObjectView
  /// the object itself, `reinterpret_cast<T &>`): to an unrelated object
  /// pointer or type that isn't const, or to an integer, the collections it
  /// holds can be overwritten unseen: a change of each, where it is formed.
  /// False where it is no view (to const, or to a related class).
  bool checkRepresentationCast(const Expr *Site, QualType To,
                               const Expr *Operand, bool ObjectView,
                               const CWalked &Walked, ASTContext &Context);
  /// Reports that the collection \p Field is given away at \p Site, to
  /// \p To where there is one, where nothing can follow it.
  void reportGivenAway(const Expr *Site, const CWalked &Walked,
                       const NamedDecl *To, ASTContext &Context);
  /// \p Pointee: \p Target points to the object (a destructor called
  /// through `->`). \p Destroys: \p Assignment destroys the object (a
  /// destructor call, `std::destroy_at`). \p bWalk: called by the holder
  /// walk (holderSink: a placement or `delete`), whose phase flags the phase
  /// rows report instead with DebugPhaseRows `on` (Assignment 84).
  void checkFlagHolderAssignment(const Expr *Assignment, const Expr *Target,
                                 ASTContext &Context, bool Pointee = false,
                                 bool Destroys = false, bool bWalk = false);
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
  /// Reports \p Written, declared \p Annotation, where its type (or that of
  /// the \p Member it names), \p Type as instantiated, isn't a container the
  /// configuration lists (unlistedCollection): a misuse that credits nothing.
  void reportUnlisted(const NamedDecl *Written, StringRef Annotation,
                      const FieldDecl *Member, QualType Type);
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
  /// The kinds of the walk's reports the `union` mode compares (Assignment
  /// 75, the coordinator's decision on the seventh review): a change, a
  /// hand-out given away, a removal from a member nothing verifies the cleared
  /// pointers at.
  enum class EWalkKind : unsigned { Changed, GivenAway, Cleared };
  /// Of the `union` mode (DebugPhaseRows): each report of the walk by its
  /// kind, member, file, line and the innermost function declaration of the
  /// statement it is about (a closure written on its maker's line is another
  /// function); a finding of the rows of the same kind, member, line and
  /// function isn't reported (the walk's stands alone). Of the translation
  /// unit.
  std::set<std::tuple<unsigned, const FieldDecl *, unsigned, unsigned,
                      const Decl *>>
      WalkReports;
  /// Records the walk's report of \p Kind of \p Field at \p At about
  /// \p Site (WalkReports).
  void recordWalkReport(const FieldDecl *Field, SourceLocation At,
                        EWalkKind Kind, const Stmt *Site);
  /// Whether the walk reported \p Kind of \p Field on the line of \p At in
  /// the innermost function of \p Site (WalkReports).
  bool walkReported(const FieldDecl *Field, SourceLocation At, EWalkKind Kind,
                    const Stmt *Site) const;

  /// The new engine's debug mode (the `DebugExclusions` option: `count` or
  /// `list`): what it leaves out, by layer and reason, printed at the end of
  /// each translation unit (LOWERING.md §14).
  const std::string DebugExclusions;
  /// The debug option DebugNoNamedOwnObject: `true`, the names the checks
  /// still trust for the own object aren't used (setNamedOwnObject), for the
  /// gate that the declarations replace them; `list`, each declaration they
  /// credit is printed.
  const std::string DebugNoNamedOwnObject;
  /// The debug option DebugPhaseRows (Assignment 59, step 2b of the phase
  /// rule's move onto the core): `on` (the default), the phase
  /// rows report and the walk's following reports (a change or a hand-out
  /// of a collection, a view, an iterator or a holder) are left out, its
  /// declaration, misuse and phase call reports stay; `off`, the walk
  /// reports (the default before); `union`, the walk
  /// reports as with `off` and the rows run too: a
  /// finding of the rows is reported unless the walk reports the same member
  /// on the same source line (WalkReports), the cleared pointers are
  /// verified at the removals either finds, and the entry credits hold only
  /// where neither finds a removal; `both`, both report, the rows' with the
  /// prefix "phase rows: " (the parity runs); `dump`, the lowering of each
  /// root of the main file is printed with what each call does to a listed
  /// container (CInstruction::ListEffects), and the check runs as `union`,
  /// listing too the reasons of the rows' silent outcomes; `reasons`, the
  /// check runs as `on` (the rows alone) and lists those reasons (Assignment
  /// 75): `silent-reason FILE:LINE:COL REASON bBLOCK.INDEX ROOT`.
  const std::string DebugPhaseRowsOption;
  /// The mode DebugPhaseRowsOption runs as (`dump` as `union`, `reasons` as
  /// `on`).
  const std::string DebugPhaseRows;
  /// Of the debug modes `dump` and `reasons`: the rows' silent outcomes of
  /// the translation unit, printed after the engine's run.
  std::vector<flow::CSilence> Silences;
  /// The debug option DebugBodilessHolders (Assignment 65 item 5, the C3
  /// measurement): `any`, the phase rows take any member function of a holder
  /// that isn't const and has no body here as replacing what it holds, not
  /// only one of holderReplacingNames; empty (the default): the names.
  const std::string DebugBodilessHolders;
  /// The options PhaseWorkBudget and PhasePlaceBudget (Assignment 74): the
  /// phase rows' budget of one function's solve (flow::CSolveBudget): its
  /// work (the instructions it transfers, the targets the summaries it
  /// applies give) and the places it makes; past either, the function is
  /// reported as not analysed by the phase rule. 0: no budget.
  const uint64_t PhaseWorkBudget;
  const uint64_t PhasePlaceBudget;
  /// The walk's lists (lists()), for the lowering of the phase rows.
  CListLists PhaseLists;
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
  /// The members whose removals the walk judges or records (walkedPhases) of
  /// the translation unit, and the calls of a function of
  /// EntryUnlinkingMethods, judged at its end (checkEntryUnlinking), when
  /// every member is known.
  llvm::SmallVector<const FieldDecl *, 8> WalkedMembers;
  std::vector<const CallExpr *> UnlinkingCalls;
  /// A call of a function of EntryUnlinkingMethods, which unlinks the entry
  /// it is given from whatever list holds it: a removal from a member of
  /// WalkedMembers that can hold it (checkChange), unless the entry is
  /// obtained from the receiving list itself.
  void checkEntryUnlinking(const CallExpr *Call, ASTContext &Context);
  bool bOwnActorConstructors = false;
  /// (Assignment 84) The sinks of a holder of a phase flag of the translation
  /// unit (the matcher `phaseFlagSink`): where there is one the phase rows
  /// run, which judge it (flow::CVerification::entriesFlag), annotated
  /// collections or not; their scoping of the flags asks this record
  /// (CFlowEngine::FlagSinks, Assignment 86).
  llvm::DenseSet<const Stmt *> PhaseFlagSinks;
  /// The new engine of the translation unit: the static-storage rows
  /// verified on every root, the refused roots the rule needs reported.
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
