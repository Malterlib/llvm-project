//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "FlowEntry.h"
#include "ASTSnapshot.h"
#include "ActorAnnotations.h"
#include "AnnotationVerifier.h"
#include "ClosureBindings.h"
#include "CoroutineUtils.h"
#include "FlowLowering.h"
#include "NamingUtils.h"
#include "clang/AST/ASTContext.h"
#include "clang/AST/DeclObjC.h"
#include "clang/AST/DeclTemplate.h"
#include "clang/AST/Expr.h"
#include "llvm/Support/raw_ostream.h"
#include <map>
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
  std::map<CFindingKey, size_t> Seen;
  std::vector<CEngineFinding> Kept;
  for (const CEngineFinding &Each : Findings)
    if (const auto [It, bNew] =
            Seen.try_emplace(findingKey(Each, SM), Kept.size());
        bNew)
      Kept.push_back(Each);
    else {
      // (The same place in another run of a closure's body.)
      Kept[It->second].Runs.append(Each.Runs.begin(), Each.Runs.end());
      Dropped(Each);
    }
  Findings = std::move(Kept);
}

/// The function definitions with a body and the classes of the translation unit
/// of \p Context, from its own declaration contexts and template
/// specializations, independently of the engine (the accounting's list, and
/// the body rules' shortcut): all of them, or, of a compile with a precompiled
/// header that tells what is asked of its own (madeHere), those that the
/// compile makes: what it declares, and what it instantiates or defines of what
/// the header declares, which \p Made has.
static CWholeUnit
walkDefinitions(ASTContext &Context,
                std::optional<llvm::ArrayRef<const Decl *>> Made) {
  struct CDefinitions {
    CWholeUnit Found;
    bool bWhole = true;
    llvm::DenseSet<const Decl *> Seen;
    /// Whether \p Each, met from another declaration, is left out: the
    /// header's, whose definition the compile doesn't make (unless Made has
    /// it).
    bool ofHeader(const Decl *Each) const {
      return !bWhole && Each->isFromASTFile();
    }
    void function(const FunctionDecl *Function, bool bMade = false) {
      if (!Function || (!bMade && ofHeader(Function)) ||
          !Seen.insert(Function).second)
        return;
      if (Function->doesThisDeclarationHaveABody())
        Found.Definitions.push_back(Function);
      context(Function);
    }
    void record(const CXXRecordDecl *Class, bool bMade = false) {
      if (!Class || (!bMade && ofHeader(Class)) || !Seen.insert(Class).second)
        return;
      if (Class->isThisDeclarationADefinition())
        Found.Classes.push_back(Class);
      context(Class);
    }
    void context(const DeclContext *Context) {
      for (const Decl *Each : declaredHere(Context, bWhole)) {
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
  Definitions.bWhole = !Made;
  Definitions.context(Context.getTranslationUnitDecl());
  if (Made)
    for (const Decl *Each : *Made) {
      if (const auto *Function = dyn_cast<FunctionDecl>(Each))
        Definitions.function(Function, /*bMade=*/true);
      else if (const auto *Class = dyn_cast<CXXRecordDecl>(Each))
        Definitions.record(Class, /*bMade=*/true);
    }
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
    // (Of a closure of the header, Made has the specializations of its call
    // operator that the compile makes.)
    if (!Class || (Made && Class->isFromASTFile()) || !Class->isLambda() ||
        Class->isDependentContext())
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

CWholeUnit walkWholeUnit(ASTContext &Context) {
  return walkDefinitions(Context, std::nullopt);
}

namespace {
/// The unit's definitions and classes (walkDefinitions), once the walk has run.
struct CUnitDefinitions {
  std::optional<CWholeUnit> Found;
};
} // namespace

static const CWholeUnit &unitOf(ASTContext &Context) {
  CUnitDefinitions &Unit = astCache<CUnitDefinitions>(Context);
  if (!Unit.Found) {
    const auto Made = madeHere(Context);
    if (!Made)
      noteWholeUnitWalk(Context, "definitions");
    Unit.Found = walkDefinitions(Context, Made);
  }
  return *Unit.Found;
}

const llvm::SmallVector<const FunctionDecl *, 0> &
definitionsOf(ASTContext &Context) {
  return unitOf(Context).Definitions;
}

const llvm::SmallVector<const CXXRecordDecl *, 0> &
classesOf(ASTContext &Context) {
  return unitOf(Context).Classes;
}

/// The Objective-C methods that are defined in \p Within, for the body rules.
static void methodsDefinedIn(const DeclContext *Within, bool bWhole,
                             llvm::SmallVectorImpl<const Decl *> &Out) {
  for (const Decl *Each : declaredHere(Within, bWhole)) {
    if (const auto *Implementation = dyn_cast<ObjCImplDecl>(Each)) {
      for (const ObjCMethodDecl *Method : Implementation->methods())
        if (Method->hasBody())
          Out.push_back(Method);
    } else if (const auto *Linkage = dyn_cast<LinkageSpecDecl>(Each))
      methodsDefinedIn(Linkage, bWhole, Out);
  }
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

namespace {
/// Which rules a run of the engine has something to verify for in a unit
/// (declaredRules): nothing in it rests on how the bodies are asked.
struct CDeclaredRules {
  /// Of each rule, whether the unit declares something its rows verify (of a
  /// body rule: defines a function its body is verified of).
  llvm::SmallVector<bool, 4> Of;
  /// Those definitions (CFlowEngine::BodyDefinitions).
  std::vector<const Decl *> BodyDefinitions;
};
} // namespace

/// Which of \p Rules the engine runs for in the translation unit.
static CDeclaredRules
declaredRules(ASTContext &Context,
              llvm::ArrayRef<llvm::ArrayRef<flow::CRow>> Rules,
              llvm::ArrayRef<const Decl *> FormingDefinitions) {
  CDeclaredRules Found;
  const SourceManager &SM = Context.getSourceManager();
  // The engine runs for a rule only when the translation unit declares
  // something its rows verify (SOLVER.md §9):
  // every finding of a row is about such a declaration, a pointer formation
  // needs such a parameter or member, a refusal is warned only then, and the
  // capture credits have no consumer outside the engine.
  // Per rule (the shortcut is keyed by each rule's own annotations): the
  // rows of each rule whose annotations the translation unit declares, found
  // in one walk that ends when every rule has one. Of the entries rows, any
  // declaration written with the annotation, a template's pattern too:
  // whether it is a misuse is decided on each instantiation, which the
  // traversal doesn't visit.
  // Of each rule, the annotations it verifies.
  auto Declares = [&](llvm::ArrayRef<flow::CRow> Rule, const Decl *Declared) {
    for (const flow::CRow &Row : Rule)
      if (flow::declaredWith(Declared, Row.Annotation))
        return true;
    return false;
  };
  llvm::SmallVector<bool, 4> &DeclaredOf = Found.Of;
  DeclaredOf.assign(Rules.size(), false);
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
        [&](flow::EAnnotation Annotation) {
          bool bAll = true;
          for (size_t i = 0; i < Rules.size(); ++i) {
            if (flow::bodyRule(Rules[i]))
              continue;
            DeclaredOf[i] = DeclaredOf[i] ||
                            llvm::any_of(Rules[i], [&](const flow::CRow &Row) {
                              return Row.Annotation == Annotation;
                            });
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
  const llvm::SmallVector<const FunctionDecl *, 0> *Definitions = nullptr;
  std::vector<const Decl *> &BodyDefinitions = Found.BodyDefinitions;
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
    llvm::SmallVector<const Decl *, 8> Methods;
    if (Context.getLangOpts().ObjC)
      methodsDefinedIn(Context.getTranslationUnitDecl(), !madeHere(Context),
                       Methods);
    for (const Decl *Each : Methods)
      if (!Each->isInvalidDecl() && !SM.isInSystemHeader(Each->getLocation()) &&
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
  return Found;
}

/// A run of the engine for \p Rules, of which the unit has \p Has; \p Walks:
/// what the walks of the whole unit find, given on from the first run to the
/// second (CUnitWalks).
static CEngineRun runEngineOnce(
    ASTContext &Context, llvm::ArrayRef<llvm::ArrayRef<flow::CRow>> Rules,
    llvm::StringRef DebugExclusions,
    llvm::function_ref<bool(const flow::CRowFinding &)> Credited,
    std::function<bool(const Decl *Owner, const FieldDecl *Member)> RemovesFrom,
    const CCastAwayConstOptions *CastAwayConst, const CKeepsOptions *Keeps,
    const flow::CLocalEntriesConfig *LocalEntries,
    llvm::ArrayRef<const Decl *> FormingDefinitions, const CDeclaredRules &Has,
    flow::CUnitWalks &Walks) {
  CEngineRun Run;
  const SourceManager &SM = Context.getSourceManager();
  const llvm::ArrayRef<bool> DeclaredOf = Has.Of;
  // The debug mode runs the engine on every translation unit, so that the gates
  // exercise it; `engine` prints whether it ran and doesn't force it, `count`
  // and `list` force it (they are what the gates read).
  const bool bForced = !DebugExclusions.empty() && DebugExclusions != "engine";
  std::vector<flow::CRow> Rows;
  llvm::SmallVector<flow::EAnnotation, 4> Declared;
  for (size_t i = 0; i < Rules.size(); ++i) {
    if (DeclaredOf[i])
      Declared.push_back(
          flow::ruleAnnotations(Rules[i].front().Annotation).front());
    if (!bForced && !DeclaredOf[i])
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
  if (flow::closuresAsWritten())
    NewEngine.Only = [&](const Decl *Owner) {
      return flow::withLoweredClosure(Owner, Context);
    };
  NewEngine.BodyDefinitions = Has.BodyDefinitions;
  NewEngine.Walks = &Walks;
  for (const Decl *Each : FormingDefinitions)
    NewEngine.FormingDefinitions.insert(Each->getCanonicalDecl());
  NewEngine.RemovesFrom = std::move(RemovesFrom);
  NewEngine.LocalEntries = LocalEntries;
  NewEngine.CastAwayConst = CastAwayConst;
  NewEngine.Keeps = Keeps;
  std::vector<CEngineFinding> &Found = Run.Findings;
  // What the flow engine leaves out, and why (DebugExclusions): its layers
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
          // (A temporary has no declaration.)
          if ((!Finding.Declared && !Finding.bTemporary) || !Credited(Finding))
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
        // expansion in the function: one report per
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
        if (Finding.Run)
          Found.back().Runs.push_back(Finding.Run);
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
        Found.back().bLocalView = Finding.bLocalView;
        Found.back().bTemporary = Finding.bTemporary;
        Found.back().bClosureCopy = Finding.bClosureCopy;
        Found.back().bEndReads = Finding.bEndReads;
        Found.back().Replacing = Finding.Replacing;
        Found.back().Leaves = Finding.Leaves;
        Found.back().Root = Finding.Root;
        Found.back().ThroughLocal = Finding.ThroughLocal;
        Found.back().ThroughValue = Finding.ThroughValue;
        Found.back().bFlagMovedOut = Finding.bFlagMovedOut;
        Found.back().Text = Finding.Text;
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

/// Whether what \p Site is about is what a closure gives that the bindings
/// don't tell: what an object holds, a part of a temporary. Written directly,
/// that isn't followed for every class.
static bool givesUntold(const Stmt *Site, ASTContext &Context) {
  llvm::SmallVector<const Stmt *, 8> Work{Site};
  llvm::SmallPtrSet<const Stmt *, 8> Seen;
  while (!Work.empty()) {
    const Stmt *Each = Work.pop_back_val();
    if (!Each || isa<LambdaExpr, BlockExpr>(Each) || !Seen.insert(Each).second)
      continue;
    if (const auto *Call = dyn_cast<CallExpr>(Each)) {
      flow::CClosureCall Through;
      const CXXMethodDecl *Gives =
          flow::resultOfClosure(Call, Context, Through);
      if (Gives &&
          flow::closureGives(Gives, Context) != flow::EClosureGives::Bound)
        return true;
    }
    for (const Stmt *Child : childrenOnce(Each))
      Work.push_back(Child);
  }
  return false;
}

/// Whether what \p Parameter of a closure designates is told at each of its
/// calls: variables, never a temporary or what an object holds.
static bool givenIsTold(const ParmVarDecl *Parameter,
                        const CXXRecordDecl *Closure, ASTContext &Context) {
  const llvm::ArrayRef<flow::CClosureCall> Calls =
      flow::closureCalls(Closure, Context);
  return !Calls.empty() &&
         llvm::all_of(Calls, [&](const flow::CClosureCall &Call) {
           const Expr *Given = flow::argumentOf(Call, Parameter);
           if (!Given)
             return false;
           if (Given->isNullPointerConstant(Context,
                                            Expr::NPC_ValueDependentIsNotNull))
             return true;
           llvm::SmallVector<const VarDecl *, 2> Named;
           bool bUntold = false;
           flow::designatedVariables(Given,
                                     Parameter->getType()->isReferenceType(),
                                     Context, Named, &bUntold);
           // (The object's own member or a caller's object, which no local's
           // end tells of, is kept by the parameter's report alone.)
           return !bUntold && !Named.empty() &&
                  llvm::all_of(Named, [](const VarDecl *Each) {
                    const QualType Type = Each->getType();
                    if (!isa<ParmVarDecl>(Each) ||
                        !(Type->isReferenceType() || Type->isPointerType()))
                      return true;
                    return Type->getPointeeType().isConstQualified();
                  });
         });
}

/// Whether the result of \p Call is held by a local of the same body that is
/// only acted on.
static bool heldByLocalOfRun(const CallExpr *Call, ASTContext &Context) {
  const VarDecl *Local = flow::heldByLocalActedOn(Call, Context);
  return Local && flow::madeInBodyOf(Call, Local, Context);
}

/// Whether \p Site is given to a call whose result alone can refer to it, a
/// temporary that ends with the full expression in the same run, whatever is
/// called on it (R269), or a local of the run that is only acted on: nothing is
/// kept, a closure neither. (A member function that isn't declared can store
/// its object away: known silent, for the body of the class, 7.2.1g.)
bool flow::heldByConsumedResult(const Stmt *Site, ASTContext &Context) {
  if (!Site)
    return false;
  TraversalKindScope AsIs(Context, TK_AsIs);
  const Stmt *At = Site;
  for (int Depth = 0; Depth < 32; ++Depth) {
    const auto Parents =
        instantiatedParents(DynTypedNode::create(*At), Context);
    const auto *Parent = Parents.empty() ? nullptr : Parents[0].get<Expr>();
    if (!Parent)
      return false;
    if (const auto *Call = dyn_cast<CallExpr>(Parent)) {
      const FunctionDecl *Callee = Call->getDirectCallee();
      if (!Callee || (isa<CXXMethodDecl>(Callee) &&
                      !cast<CXXMethodDecl>(Callee)->isStatic()))
        return false;
      for (unsigned k = 0; k < Call->getNumArgs() && k < Callee->getNumParams();
           ++k)
        if (Call->getArg(k) == At)
          return flow::onlyResultHolds(Callee, k, Context) &&
                 (flow::usedUpInExpression(Call, Context) ||
                  heldByLocalOfRun(Call, Context));
      return false;
    }
    if (const auto *Copy = dyn_cast<CXXConstructExpr>(Parent);
        Copy ? !Copy->getConstructor()->isCopyOrMoveConstructor()
             : !isa<CastExpr, ParenExpr, MaterializeTemporaryExpr,
                    CXXBindTemporaryExpr>(Parent))
      return false;
    At = Parent;
  }
  return false;
}

/// Whether \p Site is stored into a member of a local object, or given to a
/// call that can keep it in one: what such an object holds, the body around the
/// closure isn't told for every class.
static bool keptInLocalObject(const Stmt *Site, ASTContext &Context) {
  if (!Site)
    return true;
  const auto Into = [](const Expr *Place) {
    const Expr *At = Place->IgnoreParenImpCasts();
    bool bMember = false;
    while (const auto *Member = dyn_cast<MemberExpr>(At)) {
      bMember = true;
      At = Member->getBase()->IgnoreParenImpCasts();
    }
    return bMember ? !isa<CXXThisExpr>(At) : !isa<DeclRefExpr>(At);
  };
  if (const auto *Own = dyn_cast<BinaryOperator>(Site);
      Own && Own->isAssignmentOp())
    return Into(Own->getLHS());
  TraversalKindScope AsIs(Context, TK_AsIs);
  DynTypedNode Node = DynTypedNode::create(*Site);
  for (int Depth = 0; Depth < 64; ++Depth) {
    const auto Parents = instantiatedParents(Node, Context);
    if (Parents.empty())
      return true;
    if (const auto *Assigned = Parents[0].get<BinaryOperator>();
        Assigned && Assigned->isAssignmentOp())
      return Into(Assigned->getLHS());
    if (Parents[0].get<ReturnStmt>())
      return false;
    if (!Parents[0].get<Expr>() || Parents[0].get<CallExpr>() ||
        Parents[0].get<CXXConstructExpr>())
      return true;
    Node = Parents[0];
  }
  return true;
}

/// Whether the closure that \p Site is written in is lowered at each of its
/// runs, so that what it does there was judged with what lies around them.
static bool inLoweredClosure(const Stmt *Site, ASTContext &Context) {
  if (!Site)
    return false;
  TraversalKindScope AsIs(Context, TK_AsIs);
  DynTypedNode Node = DynTypedNode::create(*Site);
  while (true) {
    const CXXRecordDecl *Closure = nullptr;
    if (const auto *Lambda = Node.get<LambdaExpr>())
      Closure = Lambda->getLambdaClass();
    else if (const auto *Function = Node.get<FunctionDecl>()) {
      const auto *Operator = dyn_cast<CXXMethodDecl>(Function);
      if (!Operator || !Operator->getParent()->isLambda())
        return false;
      Closure = Operator->getParent();
    } else if (Node.get<BlockDecl>())
      return false;
    if (Closure) {
      const flow::CClosuresAsWritten Lowered(flow::EClosuresAsked::Lowered);
      return flow::splicedWhereCalled(Closure, Context);
    }
    const auto Parents = instantiatedParents(Node, Context);
    if (Parents.empty())
      return false;
    Node = Parents[0];
  }
}

/// THE list of what the bodies that a closure is lowered into are judged
/// completely of: what only the closure's own root reports of it is no defect
/// (R180 (d)). Of anything else the report of the own root is kept.
static bool judgedWrittenDirectly(const CEngineFinding &Finding,
                                  ASTContext &Context) {
  switch (Finding.Annotation) {
  // A lifetime: where a local ends is told by the body it is of, and what a
  // parameter to const of the closure designates by what it is given there. Not
  // of an owner, whose object can have another one, nor of a pointer, nor of
  // the closure object, which isn't there when its body is written directly.
  case flow::EAnnotation::KeepsArgument: {
    const auto *Local = dyn_cast_or_null<VarDecl>(Finding.Declared);
    const Expr *Kept = dyn_cast_or_null<Expr>(Finding.Site);
    if (const auto *Assigned = dyn_cast_or_null<BinaryOperator>(Kept);
        Assigned && Assigned->isAssignmentOp())
      Kept = Assigned->getRHS();
    if (const auto *Return = dyn_cast_or_null<ReturnStmt>(Finding.Site))
      Kept = Return->getRetValue();
    if (Local && flow::heldByConsumedResult(Finding.Site, Context))
      return true;
    if (!Local || !flow::toldByBindings(Kept, Context) ||
        givesUntold(Finding.Site, Context) ||
        keptInLocalObject(Finding.Site, Context))
      return false;
    QualType Type = Local->getType();
    if (const auto *Of = isa<ParmVarDecl>(Local)
                             ? dyn_cast<CXXMethodDecl>(Local->getDeclContext())
                             : nullptr;
        Of && Of->getParent()->isLambda() &&
        (Type->isReferenceType() || Type->isPointerType()) &&
        Type->getPointeeType().isConstQualified() &&
        givenIsTold(cast<ParmVarDecl>(Local), Of->getParent(), Context))
      Type = Type->getPointeeType();
    else if (!flow::shortLivedLocal(Local))
      return false;
    const CXXRecordDecl *Class = Type->getAsCXXRecordDecl();
    return !Type->isAnyPointerType() && !isOwnerOfAnyKind(Type, Context) &&
           !(Class && Class->isLambda());
  }
  // A pointer declared to be cleared with the entry it points to: what clears
  // it lies on the ways to and from the removal, which only the bodies around
  // the runs have whole.
  case flow::EAnnotation::LocalEntries:
    return isa_and_nonnull<FieldDecl>(Finding.Declared) &&
           entryClearedName(Finding.Declared) &&
           inLoweredClosure(Finding.Site, Context);
  case flow::EAnnotation::StaticStorage:
  case flow::EAnnotation::ActorEntriesOf:
  case flow::EAnnotation::ReturnsThreadLocal:
  case flow::EAnnotation::ReturnsGivenThreadLocal:
  case flow::EAnnotation::ReturnsPart:
  case flow::EAnnotation::NotGivenBack:
  case flow::EAnnotation::KeepsGivenFunction:
  case flow::EAnnotation::RunsGivenFunctionInPlace:
  case flow::EAnnotation::SetInConstructor:
  case flow::EAnnotation::ConstMember:
  case flow::EAnnotation::ActorEntryCleared:
  case flow::EAnnotation::ActorEntries:
  case flow::EAnnotation::AdvancesWithin:
  case flow::EAnnotation::FreshStorage:
    return false;
  }
  llvm_unreachable("an annotation");
}

/// \p Value without what only converts it, takes its address or names a part of
/// it.
static const Expr *valueItself(const Expr *Value) {
  while (Value) {
    Value = flow::withoutKeeping(Value);
    if (const auto *Unary = dyn_cast<UnaryOperator>(Value);
        Unary &&
        (Unary->getOpcode() == UO_AddrOf || Unary->getOpcode() == UO_Deref))
      Value = Unary->getSubExpr();
    else if (const auto *Member = dyn_cast<MemberExpr>(Value))
      Value = Member->getBase();
    else
      break;
  }
  return Value;
}

/// What \p Site changes, calls a member function on or, else, is.
static const Expr *actedOn(const Stmt *Site) {
  const auto *Value = dyn_cast_or_null<Expr>(Site);
  if (const auto *Cleanups = dyn_cast_or_null<ExprWithCleanups>(Value))
    Value = Cleanups->getSubExpr();
  if (const auto *Assigned = dyn_cast_or_null<BinaryOperator>(Value);
      Assigned && Assigned->isAssignmentOp())
    Value = Assigned->getLHS();
  else if (const auto *Call = dyn_cast_or_null<CXXMemberCallExpr>(Value))
    Value = Call->getImplicitObjectArgument();
  return valueItself(Value);
}

/// Whether \p Own, found in a body as it is written, and \p Lowered, found in a
/// run of a closure or where its call is, are the two ends of ONE crossing, of
/// one defect: what a call gives a parameter, reported at the argument and,
/// in the run that this very call makes, at what the parameter is used for; or
/// what a closure returns, reported at the return and at what this closure's
/// result is used for. In doubt they aren't: both are reported.
static bool endsOfOneCrossing(const CEngineFinding &Own,
                              const CEngineFinding &Lowered,
                              ASTContext &Context) {
  if (!Own.Declared || Own.Declared != Lowered.Declared ||
      Own.Annotation != Lowered.Annotation || !Own.Site || !Lowered.Site)
    return false;
  // Whether \p Call made the run that what \p Lowered is about is in, and gives
  // its parameter there what \p Gives says yes to.
  auto gives = [&](const CallExpr *Call,
                   llvm::function_ref<bool(const Expr *)> Gives) {
    const auto *Operator =
        dyn_cast_or_null<CXXMethodDecl>(Call->getDirectCallee());
    flow::CClosureCall Through;
    if (!Operator || !Operator->getParent()->isLambda() ||
        !llvm::is_contained(Lowered.Runs, Call) ||
        !flow::resultOfClosure(Call, Context, Through))
      return false;
    const auto *Used = dyn_cast_or_null<DeclRefExpr>(actedOn(Lowered.Site));
    const auto *Parameter =
        Used ? dyn_cast<ParmVarDecl>(Used->getDecl()) : nullptr;
    const Expr *Given = Parameter && Parameter->getDeclContext() == Operator
                            ? flow::argumentOf(Through, Parameter)
                            : nullptr;
    return Given && Gives(Given);
  };
  // (Reported at the call: of the declaration that the argument names.)
  if (const auto *Call = dyn_cast<CallExpr>(Own.Site);
      Call && llvm::is_contained(Lowered.Runs, Call))
    return gives(Call, [&](const Expr *Given) {
      const Expr *Named = flow::withoutKeeping(Given);
      if (const auto *Address = dyn_cast<UnaryOperator>(Named);
          Address && Address->getOpcode() == UO_AddrOf)
        Named = flow::withoutKeeping(Address->getSubExpr());
      const auto *Member = dyn_cast<MemberExpr>(Named);
      const auto *Name = dyn_cast<DeclRefExpr>(Named);
      return (Member && Member->getMemberDecl() == Own.Declared) ||
             (Name && Name->getDecl() == Own.Declared);
    });
  // The argument: up through what only hands it on.
  TraversalKindScope AsIs(Context, TK_AsIs);
  const Stmt *At = Own.Site;
  for (int Depth = 0; Depth < 32 && !isa<ReturnStmt>(At); ++Depth) {
    const auto Parents =
        instantiatedParents(DynTypedNode::create(*At), Context);
    const Stmt *Parent = Parents.empty() ? nullptr : Parents[0].get<Stmt>();
    if (!Parent)
      break;
    if (isa<ReturnStmt>(Parent)) {
      At = Parent;
      break;
    }
    if (const auto *Call = dyn_cast<CallExpr>(Parent)) {
      if (isListedMoveOrForward(Call->getDirectCallee())) {
        At = Parent;
        continue;
      }
      return gives(Call, [&](const Expr *Given) { return Given == At; });
    }
    const auto *Unary = dyn_cast<UnaryOperator>(Parent);
    if (!isa<CastExpr, ParenExpr, MaterializeTemporaryExpr,
             CXXBindTemporaryExpr, ExprWithCleanups>(Parent) &&
        !(Unary && Unary->getOpcode() == UO_AddrOf))
      return false;
    At = Parent;
  }
  // The return.
  const auto *Return = dyn_cast<ReturnStmt>(At);
  const auto *Used = dyn_cast_or_null<CallExpr>(actedOn(Lowered.Site));
  if (!Return || !Used)
    return false;
  flow::CClosureCall Through;
  const CXXMethodDecl *Gives = flow::resultOfClosure(Used, Context, Through);
  if (!Gives)
    return false;
  llvm::SmallVector<const Expr *, 2> Returned;
  flow::returnedValues(Gives, Returned);
  return llvm::any_of(Returned, [&](const Expr *Each) {
    return valueItself(Each) == valueItself(Return->getRetValue());
  });
}

CEngineRun runFlowEngine(
    ASTContext &Context, llvm::ArrayRef<llvm::ArrayRef<flow::CRow>> Rules,
    llvm::StringRef DebugExclusions,
    llvm::function_ref<bool(const flow::CRowFinding &)> Credited,
    std::function<bool(const Decl *Owner, const FieldDecl *Member)> RemovesFrom,
    const CCastAwayConstOptions *CastAwayConst, const CKeepsOptions *Keeps,
    const flow::CLocalEntriesConfig *LocalEntries,
    llvm::ArrayRef<const Decl *> FormingDefinitions) {
  if (LocalEntries)
    astCache<flow::CLocalListsAsked>(Context).Lists = LocalEntries->Lists;
  const CDeclaredRules Has = declaredRules(Context, Rules, FormingDefinitions);
  flow::CUnitWalks Walks;
  CEngineRun Run = runEngineOnce(Context, Rules, DebugExclusions, Credited,
                                 RemovesFrom, CastAwayConst, Keeps,
                                 LocalEntries, FormingDefinitions, Has, Walks);
  if (!Run.bRan || !flow::withLoweredClosure(nullptr, Context))
    return Run;
  // A closure lowered where it runs keeps its own root: the bodies that have
  // one are asked again as they are written.
  const flow::CClosuresAsWritten AsWritten;
  CEngineRun Own =
      runEngineOnce(Context, Rules, "", Credited, RemovesFrom, CastAwayConst,
                    Keeps, LocalEntries, FormingDefinitions, Has, Walks);
  const SourceManager &SM = Context.getSourceManager();
  // (One defect, one report: at one place, of one rule.)
  auto Place = [&](const CEngineFinding &Each) {
    return std::make_pair(SM.getExpansionLoc(Each.At).getRawEncoding(),
                          static_cast<unsigned>(Each.Annotation));
  };
  std::set<std::pair<SourceLocation::UIntTy, unsigned>> Said;
  for (const CEngineFinding &Each : Run.Findings)
    Said.insert(Place(Each));
  const size_t nLowered = Run.Findings.size();
  auto SaidOfClosure = [&](const CEngineFinding &Each) {
    return llvm::any_of(llvm::ArrayRef(Run.Findings).take_front(nLowered),
                        [&](const CEngineFinding &Lowered) {
                          return endsOfOneCrossing(Each, Lowered, Context);
                        });
  };
  for (CEngineFinding &Each : Own.Findings)
    if (!Said.count(Place(Each)) && !judgedWrittenDirectly(Each, Context) &&
        !SaidOfClosure(Each))
      Run.Findings.push_back(std::move(Each));
  return Run;
}

} // namespace clang::tidy::malterlib
