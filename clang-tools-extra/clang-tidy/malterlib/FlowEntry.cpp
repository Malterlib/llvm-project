//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "FlowEntry.h"
#include "ASTSnapshot.h"
#include "CoroutineUtils.h"
#include "NamingUtils.h"
#include "clang/AST/ASTContext.h"
#include "clang/AST/DeclTemplate.h"
#include "clang/AST/Expr.h"
#include "llvm/Support/raw_ostream.h"
#include <set>
#include <tuple>

namespace clang::tidy::malterlib {

std::string ruleNames(llvm::ArrayRef<flow::EAnnotation> Rules) {
  std::string Names;
  for (const flow::EAnnotation Rule : Rules)
    Names += (Names.empty() ? "" : ", ") + flow::annotationName(Rule).str();
  return Names;
}

/// Where a finding at the expression \p At (or, without one, at \p Anchor)
/// is reported.
static SourceLocation findingAt(const void *At, SourceLocation Anchor,
                                ASTContext &Context) {
  if (At)
    if (const SourceLocation Loc =
            findingLocation(static_cast<const Stmt *>(At), Context);
        Loc.isValid())
      return Loc;
  return reportLocation(Anchor, Context.getSourceManager());
}

/// The key a finding is compared by: where, about what, of which kind (a
/// read before its value is the report of the same place), of which rule.
static auto findingKey(const CEngineFinding &Each, const SourceManager &SM) {
  return std::make_tuple(
      SM.getFileOffset(SM.getExpansionLoc(Each.At)),
      SM.getFileID(SM.getExpansionLoc(Each.At)).getHashValue(),
      static_cast<const void *>(Each.Declared),
      static_cast<unsigned>(Each.Kind == CEngineFinding::EKind::NoValue
                                ? CEngineFinding::EKind::Unproven
                                : Each.Kind),
      static_cast<unsigned>(Each.Annotation));
}

using CFindingKey =
    decltype(findingKey(std::declval<CEngineFinding>(),
                        std::declval<const SourceManager &>()));

/// Each finding once; a read before its value where the declaration is also
/// reported as not given what it should be is that one report. Each dropped
/// one is given to \p Dropped.
static void uniqueFindings(
    std::vector<CEngineFinding> &Findings, const SourceManager &SM,
    llvm::function_ref<void(const CEngineFinding &)> Dropped) {
  std::stable_partition(Findings.begin(), Findings.end(),
                        [](const CEngineFinding &Each) {
                          return Each.Kind != CEngineFinding::EKind::NoValue;
                        });
  std::set<CFindingKey> Seen;
  std::vector<CEngineFinding> Kept;
  for (const CEngineFinding &Each : Findings)
    if (Seen.insert(findingKey(Each, SM)).second)
      Kept.push_back(Each);
    else
      Dropped(Each);
  Findings = std::move(Kept);
}

/// Every function definition with a body that clang has in the translation
/// unit of \p Context, from its own declaration contexts and template
/// specializations, independently of the engine (the accounting's list, and
/// the body rules' shortcut).
static llvm::SmallVector<const FunctionDecl *, 0>
walkDefinitions(ASTContext &Context) {
  struct CDefinitions {
    llvm::SmallVector<const FunctionDecl *, 0> Found;
    llvm::DenseSet<const Decl *> Seen;
    void function(const FunctionDecl *Function) {
      if (!Function || !Seen.insert(Function).second)
        return;
      if (Function->doesThisDeclarationHaveABody())
        Found.push_back(Function);
      context(Function);
    }
    void record(const CXXRecordDecl *Class) {
      if (Class && Seen.insert(Class).second)
        context(Class);
    }
    void context(const DeclContext *Context) {
      for (const Decl *Each : Context->decls()) {
        if (const auto *Template = dyn_cast<FunctionTemplateDecl>(Each)) {
          function(Template->getTemplatedDecl());
          for (const FunctionDecl *Specialization :
               snapshotOf(Template->specializations()))
            function(Specialization);
        } else if (const auto *Template = dyn_cast<ClassTemplateDecl>(Each)) {
          record(Template->getTemplatedDecl());
          for (const ClassTemplateSpecializationDecl *Specialization :
               snapshotOf(Template->specializations()))
            record(Specialization);
        } else if (const auto *Friend = dyn_cast<FriendDecl>(Each)) {
          if (const NamedDecl *Named = Friend->getFriendDecl()) {
            if (const auto *Template = dyn_cast<FunctionTemplateDecl>(Named)) {
              // A friend function template's specializations are made from
              // it like a member template's.
              function(Template->getTemplatedDecl());
              for (const FunctionDecl *Specialization :
                   snapshotOf(Template->specializations()))
                function(Specialization);
            } else if (const auto *Function = dyn_cast<FunctionDecl>(Named))
              function(Function);
          }
        } else if (const auto *Function = dyn_cast<FunctionDecl>(Each))
          function(Function);
        else if (const auto *Class = dyn_cast<CXXRecordDecl>(Each))
          record(Class);
        else if (const auto *Inner = dyn_cast<DeclContext>(Each);
                 Inner && Seen.insert(Each).second)
          context(Inner);
      }
    }
  } Definitions;
  Definitions.context(Context.getTranslationUnitDecl());
  // Every closure class with a body in the AST, wherever it is written (a
  // declaration context doesn't hold a closure class): its call operators
  // (of a generic lambda, each specialization).
  // (By index, the size read each turn: the specializations asked below can
  // load types from a precompiled header, which grows the list and can move
  // it; a closure class loaded so is visited too.)
  for (size_t iType = 0; iType < Context.getTypes().size(); ++iType) {
    const clang::Type *Each = Context.getTypes()[iType];
    const auto *Class =
        isa<RecordType>(Each) ? Each->getAsCXXRecordDecl() : nullptr;
    if (!Class || !Class->isLambda() || Class->isDependentContext())
      continue;
    if (const FunctionTemplateDecl *Generic =
            Class->getDependentLambdaCallOperator()) {
      for (const FunctionDecl *Specialization :
           snapshotOf(Generic->specializations()))
        Definitions.function(Specialization);
    } else if (const CXXMethodDecl *Operator = Class->getLambdaCallOperator())
      Definitions.function(Operator);
  }
  return std::move(Definitions.Found);
}

namespace {
/// The unit's definitions (walkDefinitions), once the walk has run.
struct CUnitDefinitions {
  std::optional<llvm::SmallVector<const FunctionDecl *, 0>> Found;
};
} // namespace

const llvm::SmallVector<const FunctionDecl *, 0> &
definitionsOf(ASTContext &Context) {
  CUnitDefinitions &Unit = astCache<CUnitDefinitions>(Context);
  if (!Unit.Found)
    Unit.Found = walkDefinitions(Context);
  return *Unit.Found;
}

/// `exclusion <layer> <count> <reason>: justified | NOT JUSTIFIED`, then,
/// listed, `exclusion-at <layer> <location> <reason>` (LOWERING.md §14); the
/// refused roots (each warned when the translation unit declares anything
/// the rules verify, CONTRACTS.md §5.14); and the accounting.
static void printExclusions(const flow::CExclusions &Exclusions,
                            unsigned nRefused, ASTContext &Context,
                            llvm::ArrayRef<std::string> ShortcutMissed) {
  llvm::raw_ostream &Out = llvm::outs();
  const SourceManager &SM = Context.getSourceManager();
  for (const auto &[Key, Count] : Exclusions.Counts)
    Out << "exclusion " << Key.first << " " << Count << " "
        << flow::exclusionText(Key.second) << ": "
        << (flow::exclusionJustified(Key.second) ? "justified"
                                                 : "NOT JUSTIFIED")
        << "\n";
  for (const flow::CExclusions::CEach &Each : Exclusions.Each)
    Out << "exclusion-at " << Each.Layer << " "
        << (Each.At.isValid() ? SM.getExpansionLoc(Each.At).printToString(SM)
                              : std::string("?"))
        << " " << flow::exclusionText(Each.Reason) << "\n";
  Out << "exclusion-refused " << nRefused << "\n";
  // The accounting (CONTRACTS.md §2.5.0 after the tenth audit): every
  // function definition with a body that clang has, from its own declaration
  // contexts and template specializations (not from the engine's lists), is a
  // root, a refused root, or an exclusion recorded with its reason (of a
  // lambda, its class may stand for its call operators).
  const llvm::SmallVector<const FunctionDecl *, 0> &Found =
      definitionsOf(Context);
  unsigned nUnaccounted = 0;
  for (const FunctionDecl *Function : Found) {
    const auto *Method = dyn_cast<CXXMethodDecl>(Function);
    if (Exclusions.Accounted.contains(Function) ||
        (Method && Method->getParent()->isLambda() &&
         Exclusions.Accounted.contains(Method->getParent())))
      continue;
    if (++nUnaccounted <= 50)
      Out << "exclusion-unaccounted "
          << SM.getExpansionLoc(Function->getLocation()).printToString(SM)
          << " " << Function->getQualifiedNameAsString() << "\n";
  }
  // A lambda the root finder took as called in place, so not a root, that a
  // root's lowering reached and didn't inline: analysed nowhere.
  std::vector<std::string> NotInlined;
  for (const auto &[Class, Lambda] : Exclusions.InPlace)
    if (Exclusions.Made.contains(Class) && !Exclusions.Inlined.contains(Class))
      NotInlined.push_back(
          SM.getExpansionLoc(Lambda->getBeginLoc()).printToString(SM) +
          " (a lambda taken as called in place that a root's lowering "
          "reached and didn't inline)");
  llvm::sort(NotInlined);
  for (const std::string &Each : NotInlined) {
    ++nUnaccounted;
    Out << "exclusion-unaccounted " << Each << "\n";
  }
  // A body rule the shortcut found no definition of (its walk is the one
  // above) whose annotation a root carries: what it would skip.
  for (const std::string &Missed : ShortcutMissed) {
    ++nUnaccounted;
    Out << "exclusion-unaccounted " << Missed << "\n";
  }
  Out << "exclusion-accounting definitions " << Found.size()
      << " unaccounted " << nUnaccounted << "\n";
}

/// The gate of the phase rule in front of the translation unit (the closed
/// list EGate): RuleNotDeclared when the unit declares nothing the rule
/// follows (\p bDeclared: the declarations' scan found none) and has no sink
/// of a phase flag's holder (\p FlagRecord), else none (the rule runs;
/// \p bFlagsOnly: for those sinks only). With the gates open (\p Gates
/// bUngated) the rule runs in every translation unit.
static std::optional<flow::EGate>
phaseRuleGate(ASTContext &Context, bool bDeclared,
              const flow::CFlagSinkRecord *FlagRecord,
              const flow::CPhaseGates *Gates, bool &bFlagsOnly) {
  bFlagsOnly = false;
  const bool bSinks = FlagRecord && !FlagRecord->empty();
  if (Gates && Gates->bUngated)
    return std::nullopt;
  if (bDeclared)
    return std::nullopt;
  if (!bSinks)
    return flow::EGate::RuleNotDeclared;
  bFlagsOnly = true;
  return std::nullopt;
}

CEngineRun runFlowEngine(
    ASTContext &Context, llvm::ArrayRef<llvm::ArrayRef<flow::CRow>> Rules,
    llvm::StringRef DebugExclusions,
    llvm::function_ref<bool(const flow::CRowFinding &)> Credited,
    std::function<bool(const Decl *Owner, const FieldDecl *Member)> RemovesFrom,
    const CCastAwayConstOptions *CastAwayConst, const CKeepsOptions *Keeps,
    const CListLists *Lists,
    std::function<void(const flow::CSilence &)> Silences,
    const flow::CFlagSinkRecord *FlagRecord, const flow::CPhaseGates *Gates,
    llvm::ArrayRef<const Decl *> FormingDefinitions) {
  CEngineRun Run;
  const SourceManager &SM = Context.getSourceManager();
  // The engine runs for a rule only when the translation unit declares
  // something its rows verify (SOLVER.md §9):
  // every finding of a row is about such a declaration, a pointer formation
  // needs such a parameter or member, a refusal is warned only then, and the
  // capture credits have no consumer outside the engine. The debug mode runs
  // it on every translation unit, so that the gates exercise it.
  // The debug mode `engine` prints whether it ran and doesn't force it;
  // `count` and `list` force it (they are what the gates read).
  // Per rule (the shortcut is keyed by each rule's own annotations): the
  // rows of each rule whose annotations the translation unit declares, found
  // in one walk that ends when every rule has one. Of the entries rows, any
  // declaration written with the annotation, a template's pattern too:
  // whether it is a misuse is decided on each instantiation, which the
  // traversal doesn't visit.
  const bool bForced = !DebugExclusions.empty() && DebugExclusions != "engine";
  const bool bEvery = bForced;
  // Of each rule, the annotations it verifies.
  auto Declares = [&](llvm::ArrayRef<flow::CRow> Rule, const Decl *Declared) {
    for (const flow::CRow &Row : Rule)
      if (flow::declaredWith(Declared, Row.Annotation) ||
          // The phase rows also follow the members the pointers declared
          // DMibActorEntryCleared name: their removals are those pointers'
          // events (entriesFollowed).
          (Row.Annotation == flow::EAnnotation::ActorEntries &&
           flow::declaredWith(Declared, flow::EAnnotation::ActorEntryCleared)))
        return true;
    return false;
  };
  llvm::SmallVector<bool, 4> DeclaredOf(Rules.size(), false);
  auto bPhaseRule = [](llvm::ArrayRef<flow::CRow> Rule) {
    return llvm::any_of(Rule, [](const flow::CRow &Row) {
      return Row.Annotation == flow::EAnnotation::ActorEntries;
    });
  };
  // The axiom of RULES §0 (EAnnotation::KeepsArgument) holds of every
  // function's parameters by reference or pointer to const: declared by the
  // language, in every translation unit (Assignment 91 item 3).
  auto bAxiomRule = [](llvm::ArrayRef<flow::CRow> Rule) {
    return llvm::any_of(Rule, [](const flow::CRow &Row) {
      return Row.Annotation == flow::EAnnotation::KeepsArgument;
    });
  };
  for (size_t i = 0; i < Rules.size(); ++i)
    if (bAxiomRule(Rules[i]))
      DeclaredOf[i] = true;
  // Of a body rule (below) the list of definitions decides.
  if (llvm::any_of(Rules, [&](llvm::ArrayRef<flow::CRow> Rule) {
        return !flow::bodyRule(Rule) && !bAxiomRule(Rule);
      }))
    flow::declaresAnnotated(
        Context,
        [&](const Decl *Declared) {
          bool bAll = true;
          for (size_t i = 0; i < Rules.size(); ++i) {
            if (flow::bodyRule(Rules[i]))
              continue;
            if (!DeclaredOf[i])
              DeclaredOf[i] = Declares(Rules[i], Declared);
            bAll = bAll && DeclaredOf[i];
          }
          return bAll;
        },
        llvm::any_of(Rules, [](llvm::ArrayRef<flow::CRow> Rule) {
          return llvm::any_of(Rule, [](const flow::CRow &Row) {
            return Row.Annotation == flow::EAnnotation::ConstMember;
          });
        }));
  // A rule all of whose sinks are in the own bodies of the functions
  // carrying its annotation (flow::bodyRule: list D, list E) has only their
  // roots (CFlowEngine::rowsOf): it runs when the translation unit DEFINES
  // such a function in code the engine analyses (not in a system header, not
  // a template's pattern, not invalid), which clang's own list of definitions
  // tells, not when it merely declares one (SOLVER.md §9f).
  // Those definitions are where the engine then finds the rule's roots
  // (CFlowEngine::BodyDefinitions).
  // The phase rows judge the holders of phase flags too: they
  // run where the translation unit has a sink of one (FlagRecord); where
  // it declares nothing of the collection rule, for those sinks only
  // (CFlowEngine::bPhaseFlagsOnly). The gate's exit is recorded.
  bool bPhaseFlagsOnly = false;
  for (size_t i = 0; i < Rules.size(); ++i)
    if (bPhaseRule(Rules[i])) {
      bool bFlagsOnly = false;
      const std::optional<flow::EGate> Gate =
          phaseRuleGate(Context, DeclaredOf[i], FlagRecord, Gates, bFlagsOnly);
      DeclaredOf[i] = !Gate;
      bPhaseFlagsOnly = bFlagsOnly;
      if (Gate && Gates && Gates->Record) {
        flow::CGateExit Exit;
        Exit.Reason = *Gate;
        Gates->Record(Exit);
      }
    }
  const llvm::SmallVector<const FunctionDecl *, 0> *Definitions = nullptr;
  std::vector<const Decl *> BodyDefinitions;
  for (size_t i = 0; i < Rules.size(); ++i) {
    if (!flow::bodyRule(Rules[i]))
      continue;
    if (!Definitions)
      Definitions = &definitionsOf(Context);
    DeclaredOf[i] = false;
    for (const FunctionDecl *Each : *Definitions)
      if (!Each->isInvalidDecl() && !Each->isTemplated() &&
          !SM.isInSystemHeader(Each->getLocation()) &&
          llvm::any_of(flow::ruleAnnotations(Rules[i].front().Annotation),
                       [&](flow::EAnnotation Annotation) {
                         return flow::carries(Each, Annotation);
                       })) {
        DeclaredOf[i] = true;
        if (!llvm::is_contained(BodyDefinitions, Each))
          BodyDefinitions.push_back(Each);
      }
    // The definitions that form a pointer to a function carrying the
    // annotation, of a rule that judges where it leaves (the caller found
    // them by naming; Assignment 91 item 2).
    if (llvm::any_of(Rules[i], [](const flow::CRow &Row) {
          return Row.Site == flow::ESite::FunctionLeaves;
        }))
      for (const Decl *Each : FormingDefinitions)
        if (!Each->isInvalidDecl() && !Each->isTemplated() &&
            !SM.isInSystemHeader(Each->getLocation())) {
          DeclaredOf[i] = true;
          if (!llvm::is_contained(BodyDefinitions, Each))
            BodyDefinitions.push_back(Each);
        }
  }
  std::vector<flow::CRow> Rows;
  llvm::SmallVector<flow::EAnnotation, 4> Declared;
  for (size_t i = 0; i < Rules.size(); ++i) {
    if (DeclaredOf[i])
      Declared.push_back(
          flow::ruleAnnotations(Rules[i].front().Annotation).front());
    if (!bEvery && !DeclaredOf[i])
      continue;
    Rows.insert(Rows.end(), Rules[i].begin(), Rules[i].end());
  }
  if (Rows.empty()) {
    if (!DebugExclusions.empty())
      llvm::outs() << "exclusion-engine not run: the translation unit "
                      "declares nothing this rule verifies, or defines no "
                      "function a rule verifies the body of\n";
    return Run;
  }
  Run.bRan = true;
  if (!DebugExclusions.empty())
    llvm::outs() << "exclusion-engine ran\n";
  flow::CFlowEngine NewEngine(Context, Rows, {});
  NewEngine.Declared = Declared;
  NewEngine.BodyDefinitions = std::move(BodyDefinitions);
  for (const Decl *Each : FormingDefinitions)
    NewEngine.FormingDefinitions.insert(Each->getCanonicalDecl());
  NewEngine.bPhaseFlagsOnly = bPhaseFlagsOnly;
  NewEngine.FlagRecord = FlagRecord;
  NewEngine.Gates = Gates;
  NewEngine.RemovesFrom = std::move(RemovesFrom);
  NewEngine.Silences = std::move(Silences);
  NewEngine.Lists = Lists;
  NewEngine.CastAwayConst = CastAwayConst;
  NewEngine.Keeps = Keeps;
  std::vector<CEngineFinding> &Found = Run.Findings;
  // What the new engine leaves out, and why (DebugExclusions): its layers
  // record into it, and so does this report path, by excluded() (the one
  // place here).
  flow::CExclusions Exclusions;
  Exclusions.bList = DebugExclusions == "list";
  if (bForced)
    NewEngine.Exclusions = &Exclusions;
  auto excluded = [&](flow::EExclusion Reason, SourceLocation At) {
    if (bForced)
      Exclusions.add("report", Reason, At);
  };
  unsigned nRefused = 0;
  NewEngine.run(
      [&](const flow::CRowFinding &Finding) {
        SourceLocation Loc;
        CEngineFinding::EKind Kind = CEngineFinding::EKind::Unproven;
        QualType ConvertedTo;
        switch (Finding.Kind) {
        case flow::CRowFinding::EKind::Consumed: {
          // A view consumed on the spot (CONTRACTS.md §2.5.0, 2026-12-03):
          // listed in the debug mode, never reported.
          if (Exclusions.bList) {
            const SourceLocation At =
                findingAt(Finding.At, Finding.Anchor, Context);
            const PresumedLoc Presumed =
                At.isValid() ? SM.getPresumedLoc(SM.getExpansionLoc(At))
                             : PresumedLoc();
            llvm::outs() << "view-consumed " << Finding.Consumption << " "
                         << (Presumed.isValid() ? Presumed.getFilename() : "?")
                         << ":" << (Presumed.isValid() ? Presumed.getLine() : 0)
                         << ":" << (Presumed.isValid() ? Presumed.getColumn() : 0)
                         << " '";
            // By its declaration name: an operator or a conversion has no
            // identifier (getName asserts).
            if (Finding.Declared)
              llvm::outs() << Finding.Declared->getDeclName();
            else
              llvm::outs() << "?";
            llvm::outs() << "'\n";
          }
          return;
        }
        case flow::CRowFinding::EKind::Unproven:
        case flow::CRowFinding::EKind::Unfollowed:
        case flow::CRowFinding::EKind::NoValue:
        case flow::CRowFinding::EKind::Changed:
        case flow::CRowFinding::EKind::HolderChanged:
        case flow::CRowFinding::EKind::PhaseFlag:
          // Every finding of the rows is about a declaration annotated so.
          if (!Finding.Declared || !Credited(Finding))
            return excluded(flow::EExclusion::NotAnnotated, Finding.Anchor);
          Loc = findingAt(Finding.At, Finding.Anchor, Context);
          // (The phase rows' finding at a conversion: at what a cast
          // converts, as written, `&mp_Map` of `(char *)&mp_Map`; the type
          // converted to, named in the text.)
          if (Finding.bConversion)
            if (const auto *Cast = dyn_cast_or_null<CastExpr>(
                    static_cast<const Stmt *>(Finding.At))) {
              ConvertedTo = Cast->getType();
              if (const auto *Written = dyn_cast<ExplicitCastExpr>(Cast))
                if (const SourceLocation Operand = findingAt(
                        Written->getSubExprAsWritten(), Finding.Anchor, Context);
                    Operand.isValid())
                  Loc = Operand;
            }
          Kind = Finding.Kind == flow::CRowFinding::EKind::Unfollowed
                     ? CEngineFinding::EKind::Unfollowed
                 : Finding.Kind == flow::CRowFinding::EKind::NoValue
                     ? CEngineFinding::EKind::NoValue
                 : Finding.Kind == flow::CRowFinding::EKind::Changed
                     ? CEngineFinding::EKind::Changed
                 : Finding.Kind == flow::CRowFinding::EKind::HolderChanged
                     ? CEngineFinding::EKind::HolderChanged
                 : Finding.Kind == flow::CRowFinding::EKind::PhaseFlag
                     ? CEngineFinding::EKind::PhaseFlag
                     : CEngineFinding::EKind::Unproven;
          break;
        case flow::CRowFinding::EKind::PointerToLambda:
          Loc = reportLocation(
              Finding.At ? static_cast<const Stmt *>(Finding.At)->getBeginLoc()
                         : Finding.Anchor,
              SM);
          Kind = CEngineFinding::EKind::PointerToLambda;
          break;
        case flow::CRowFinding::EKind::PointerToFunction:
        case flow::CRowFinding::EKind::PointerToMember: {
          // Where the function or member is named, past `&`.
          const auto *Formed = static_cast<const Stmt *>(Finding.At);
          if (const auto *Written = dyn_cast_or_null<Expr>(Formed))
            Formed = Written->IgnoreParenImpCasts();
          if (const auto *Address = dyn_cast_or_null<UnaryOperator>(Formed);
              Address && Address->getOpcode() == UO_AddrOf)
            Formed = Address->getSubExpr()->IgnoreParenImpCasts();
          Loc = reportLocation(Formed ? Formed->getBeginLoc() : Finding.Anchor,
                               SM);
          Kind = Finding.Kind == flow::CRowFinding::EKind::PointerToFunction
                     ? CEngineFinding::EKind::PointerToFunction
                     : CEngineFinding::EKind::PointerToMember;
          break;
        }
        }
        // A finding about code written in a macro's body is placed at the
        // expansion in the function, as the old engine has it: one report per
        // use, which a NOLINT at the use reaches (CONTRACTS.md §2.5.0, after
        // the seventh audit).
        if (const SourceLocation Raw =
                Finding.At
                    ? static_cast<const Stmt *>(Finding.At)->getBeginLoc()
                    : Finding.Anchor;
            Raw.isMacroID() && !SM.isMacroArgExpansion(Raw))
          Loc = reportLocation(SM.getExpansionLoc(Raw), SM);
        if (Loc.isInvalid())
          return excluded(flow::EExclusion::NoLocation, Finding.Anchor);
        Found.push_back({Loc, Finding.Declared, Kind, Finding.Annotation});
        Found.back().Where = Finding.Where;
        Found.back().WhereKind = Finding.WhereKind;
        Found.back().Site = static_cast<const Stmt *>(Finding.At);
        Found.back().HandOut = Finding.HandOut;
        Found.back().HandOutTo = Finding.HandOutTo;
        Found.back().HandOutClosure = Finding.HandOutClosure;
        Found.back().bHandOutBlock = Finding.bHandOutBlock;
        Found.back().HandOutType =
            Finding.HandOut == flow::EHandOut::Converted ? ConvertedTo
                                                          : Finding.HandOutType;
        Found.back().HandOutVia = Finding.HandOutVia;
        Found.back().bLocalEscapes = Finding.bLocalEscapes;
        Found.back().Detail = Finding.Detail;
        Found.back().Holder = Finding.Holder;
        Found.back().bHolderOwner = Finding.bHolderOwner;
        Found.back().ThroughLocal = Finding.ThroughLocal;
        Found.back().ThroughValue = Finding.ThroughValue;
        Found.back().bFlagMovedOut = Finding.bFlagMovedOut;
      },
      [&](const flow::CRefusedRoot &Refused) {
        // CONTRACTS.md §5.14: one warning, which NOLINT suppresses like any
        // of the check's; once per place, the other functions it refuses
        // named in notes (§2.5.0). Placed where clang-tidy shows it (§2.5.0
        // after the ninth audit): at the refused construct in user code;
        // else at its use in user code (the call using a default argument,
        // the braces using a default member initializer); else at the
        // function; with a note at the construct then.
        const auto *Owner = dyn_cast_or_null<NamedDecl>(Refused.Owner);
        auto Shown = [&](SourceLocation Loc) {
          return Loc.isValid() ? reportLocation(SM.getExpansionLoc(Loc), SM)
                               : SourceLocation();
        };
        const SourceLocation Construct =
            Refused.At.isValid() ? SM.getExpansionLoc(Refused.At)
                                 : SourceLocation();
        ++nRefused;
        SourceLocation At = Shown(Construct);
        if (At.isInvalid())
          At = Shown(Refused.Use);
        if (At.isInvalid() && Refused.Owner)
          At = Shown(Refused.Owner->getLocation());
        // Only of a function in a system header, which no rule verifies.
        if (At.isInvalid())
          return excluded(Refused.Owner &&
                                  SM.isInSystemHeader(
                                      Refused.Owner->getLocation())
                              ? flow::EExclusion::SystemHeaderCode
                              : flow::EExclusion::NoLocation,
                          Construct);
        for (CEngineFinding &Each : Found)
          if (Each.Kind == CEngineFinding::EKind::Refused &&
              SM.getExpansionLoc(Each.At) == At) {
            if (Owner && Owner != Each.Declared &&
                !llvm::is_contained(Each.Others, Owner))
              Each.Others.push_back(Owner);
            for (const flow::EAnnotation Rule : Refused.Rules)
              if (!llvm::is_contained(Each.Rules, Rule))
                Each.Rules.push_back(Rule);
            return;
          }
        Found.push_back({At, Owner, CEngineFinding::EKind::Refused,
                         Rules.front().front().Annotation, Refused.Reason,
                         {}, At != Construct ? Construct : SourceLocation(),
                         Refused.Rules});
      });
  // Each finding once (a default member initializer is verified in each
  // constructor that runs it).
  uniqueFindings(Found, SM, [&](const CEngineFinding &Each) {
    excluded(flow::EExclusion::SameFinding, Each.At);
  });
  // The shortcut's walk against the roots (the gate of the shortcut,
  // CONTRACTS.md §2.5.0 point 11): a body rule with a root here that the
  // walk found no definition for would have been skipped without a word.
  llvm::SmallVector<std::string, 1> ShortcutMissed;
  for (size_t i = 0; i < Rules.size(); ++i)
    if (flow::bodyRule(Rules[i]) && !DeclaredOf[i] &&
        llvm::is_contained(
            NewEngine.BodyRulesWithRoots,
            flow::ruleAnnotations(Rules[i].front().Annotation).front()))
      ShortcutMissed.push_back(
          ("? the shortcut found no definition carrying " +
           flow::annotationName(Rules[i].front().Annotation))
              .str());
  // In their text's order: the engine finds them in the order of addresses.
  const size_t nBefore = ShortcutMissed.size();
  ShortcutMissed.append(NewEngine.BodyRootsDiffer.begin(),
                        NewEngine.BodyRootsDiffer.end());
  llvm::sort(ShortcutMissed.begin() + nBefore, ShortcutMissed.end());
  if (bForced)
    printExclusions(Exclusions, nRefused, Context, ShortcutMissed);
  return Run;
}

} // namespace clang::tidy::malterlib
