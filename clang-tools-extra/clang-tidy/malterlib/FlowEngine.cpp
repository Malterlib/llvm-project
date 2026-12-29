//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "FlowEngine.h"
#include "ActorAnnotations.h"
#include "BodyQuestion.h"
#include "CalledPointers.h"
#include "ClosureBindings.h"
#include "CoroutineUtils.h"
#include "FlowCells.h"
#include "ListEffects.h"
#include "LocalHolder.h"
#include "TypeSummary.h"
#include "clang/AST/DeclObjC.h"
#include "clang/AST/ExprObjC.h"
#include "clang/AST/ParentMapContext.h"
#include "clang/Basic/SourceManager.h"
#include "llvm/ADT/ScopeExit.h"
#include <algorithm>
#include <functional>
#include <set>

namespace clang::tidy::malterlib::flow {

/// Whether the rows \p Had of a root are the collection rule's: its lowering
/// then records what that rule reads of the root's code
/// (CLoweringStats::bCollectionFacts).
static bool collectionRows(llvm::ArrayRef<CRow> Had) {
  return llvm::any_of(Had, [](const CRow &Row) {
    return Row.Annotation == EAnnotation::LocalEntries;
  });
}

bool bodyRule(llvm::ArrayRef<CRow> Rule) {
  return !Rule.empty() && llvm::all_of(Rule, [](const CRow &Row) {
    switch (Row.Cell) {
    case ECell::Sink:
      return Row.Site == ESite::Return || Row.Site == ESite::Kept ||
             Row.Site == ESite::Vouched || Row.Site == ESite::AwaitedCall ||
             Row.Site == ESite::InPlaceCall;
    // Judged only as a value form by the proof at the rule's own sinks.
    case ECell::Source:
      return Row.Proof != EProof::StaticOrNull;
    // What lets the kept callable go, at a use in the body itself; a
    // pointer to a function carrying the annotation leaving where it is
    // formed (the definitions that form one are the rule's too:
    // CFlowEngine::FormingDefinitions).
    case ECell::Leaving:
      return Row.Site == ESite::LetGo || Row.Site == ESite::FunctionLeaves;
    case ECell::Call:
      return false;
    }
    return false;
  });
}

bool inCarryingBody(const Decl *Owner, EAnnotation Rule) {
  if (!Owner)
    return false;
  auto Carrying = [&](const DeclContext *In) {
    return isa<FunctionDecl, ObjCMethodDecl>(In) &&
           llvm::any_of(ruleAnnotations(Rule), [&](EAnnotation Each) {
             return carries(cast<Decl>(In), Each);
           });
  };
  const DeclContext *In = Owner->getDeclContext();
  if (isa<FunctionDecl, ObjCMethodDecl>(Owner)) {
    if (Carrying(cast<DeclContext>(Owner)))
      return true;
  } else if (isa<ParmVarDecl>(Owner) && In && isa<FunctionDecl>(In))
    In = In->getParent();
  for (; In; In = In->getParent())
    if (Carrying(In))
      return true;
  return false;
}

bool CFlowEngine::inFormingDefinition(const Decl *Owner) const {
  if (!Owner || FormingDefinitions.empty())
    return false;
  if (FormingDefinitions.contains(Owner->getCanonicalDecl()))
    return true;
  for (const DeclContext *In = Owner->getDeclContext(); In;
       In = In->getParent())
    if (const auto *Function = dyn_cast<FunctionDecl>(In);
        Function && FormingDefinitions.contains(Function->getCanonicalDecl()))
      return true;
  return false;
}

const Decl *ownerOf(const CRoot &Root) {
  switch (Root.Kind) {
  case ERootKind::Function:
  case ERootKind::Lambda:
    return Root.Function;
  case ERootKind::VariableInitializer:
    return Root.Variable;
  case ERootKind::DefaultArgument:
    return Root.Parameter;
  case ERootKind::DefaultInitializer:
    return Root.Field;
  case ERootKind::Block:
    return Root.Block ? Root.Block->getBlockDecl() : nullptr;
  case ERootKind::ObjCMethod:
    return Root.Method;
  }
  return nullptr;
}

std::optional<EExclusion> notVerified(const CRoot &Root,
                                      const SourceManager &SM) {
  const Decl *Owner = ownerOf(Root);
  if (!Owner)
    return EExclusion::NoLocation;
  if (Owner->isInvalidDecl())
    return EExclusion::InvalidDeclaration;
  if (SM.isInSystemHeader(Owner->getLocation()))
    return EExclusion::SystemHeaderCode;
  if (Owner->isTemplated())
    return EExclusion::TemplatedPattern;
  return std::nullopt;
}

class CFlowEngine::CDefaults : public CDefaultSolutions {
public:
  CDefaults(CFlowEngine &Engine) : Engine(Engine) {}

  void add(const CRoot &Root) {
    if (std::unique_ptr<CEntry> &Slot = Roots[Root.Default]; !Slot)
      Slot = std::make_unique<CEntry>(Root);
  }

  const CFlowSolver *solutionOfDefault(const Decl *Declared,
                                       const void *Key) override {
    const std::optional<CRoot> Root = defaultRootOf(Declared, Key);
    if (!Root)
      return nullptr;
    add(*Root);
    return solutionOf(Key);
  }

  /// The solve of the default \p Key, once: lowered, verified for the rows
  /// its root has (as any root), solved.
  const CFlowSolver *solutionOf(const void *Key) override {
    ++nAsked;
    const auto It = Roots.find(Key);
    if (It == Roots.end())
      return nullptr;
    // By its pointer: the solve below adds the roots of the defaults it
    // applies (solutionOfDefault), which can move the map's slots.
    CEntry &Entry = *It->second;
    if (Entry.bStarted)
      return Entry.Solved;
    Entry.bStarted = true;
    const llvm::ArrayRef<CRow> Had = Engine.rowsOf(Entry.Root);
    Engine.Lowering.bCollectionFacts = collectionRows(Had);
    Entry.IR = lowerRoot(Entry.Root, Engine.Context, Engine.Lowering);
    if (!Entry.IR)
      return nullptr;
    auto Solver = std::make_unique<CFlowSolver>(*Entry.IR, Engine.Context,
                                                Engine.Contracts, *this);
    std::function<void()> Finish;
    if (Report &&
        !notVerified(Entry.Root, Engine.Context.getSourceManager()))
      Finish = verifyRows(Had, *Solver, Engine.Context, Engine.Types,
                          Engine.scopedReport(Entry.Root, Report),
                          &Engine.Credits, this, Engine.LocalEntries);
    Solver->solve();
    if (Finish)
      Finish();
    Solver->release();
    Entry.Solver = std::move(Solver);
    Entry.Solved = Entry.Solver.get();
    return Entry.Solved;
  }

  /// The defaults a solve of \p IR applies and asks.
  CDefaultSolutions &of(const CFunctionIR &) { return *this; }

  std::function<void(const CRowFinding &)> Report;
  /// How many times a solution was asked (the debug mode's check that a
  /// root whose solve is skipped applies no default).
  unsigned nAsked = 0;

private:
  struct CEntry {
    CEntry(const CRoot &Root) : Root(Root) {}
    CRoot Root;
    bool bStarted = false;
    std::unique_ptr<CFunctionIR> IR;
    std::unique_ptr<CFlowSolver> Solver;
    const CFlowSolver *Solved = nullptr;
  };
  CFlowEngine &Engine;
  /// Of each default, by its key: its solve.
  llvm::DenseMap<const void *, std::unique_ptr<CEntry>> Roots;
};

CFlowEngine::CFlowEngine(ASTContext &Context, llvm::ArrayRef<CRow> Rows,
                         llvm::ArrayRef<llvm::StringRef> FutureTypes)
    : Context(Context), Rows(Rows),
      OwnTypes(std::make_unique<CTypeSummary>(Context)),
      Contracts(Rows, OwnTypes.get(), FutureTypes, &Credits),
      Defaults(std::make_unique<CDefaults>(*this)) {
  Types = OwnTypes.get();
}

CFlowEngine::~CFlowEngine() = default;

/// Whether \p Owner is the call operator of a closure that runs in place, or
/// a block that does (blockStays), and is bound to something of the body it is
/// made in: a capture, a parameter.
static bool partOfAnotherBody(const Decl *Owner) {
  if (const auto *Block = dyn_cast_or_null<BlockDecl>(Owner))
    return (Block->getNumParams() || Block->hasCaptures()) &&
           blockStays(Block, Block->getASTContext());
  const auto *Operator = dyn_cast_or_null<CXXMethodDecl>(Owner);
  return Operator && Operator->getParent()->isLambda() &&
         (Operator->getNumParams() ||
          !Operator->getParent()->captures().empty()) &&
         closureInPlace(Operator->getParent(), Operator->getASTContext());
}

/// Whether a call of \p Function can give what a closure in place gives back
/// (resultOfClosure).
static bool canGiveClosureResult(const FunctionDecl *Function) {
  if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Function);
      Method && Method->getParent()->isLambda())
    return Method->getReturnType()->isReferenceType() ||
           Method->getReturnType()->isPointerType();
  for (unsigned i = 0; Function && i < Function->getNumParams(); ++i)
    if (listedInPlaceCallee(Function, i))
      return true;
  return false;
}

/// Whether \p Written names a data member that ends before a holder declared
/// before it (endsBeforeHolder).
static bool namesLaterMember(const Stmt *Written) {
  llvm::SmallVector<const Stmt *, 16> Work{Written};
  llvm::SmallPtrSet<const Stmt *, 16> Seen;
  while (!Work.empty()) {
    const Stmt *At = Work.pop_back_val();
    if (!At || !Seen.insert(At).second)
      continue;
    if (const auto *Member = dyn_cast<MemberExpr>(At);
        Member &&
        endsBeforeHolder(dyn_cast<FieldDecl>(Member->getMemberDecl())))
      return true;
    for (const Stmt *Child : childrenOnce(At))
      Work.push_back(Child);
  }
  return false;
}

/// The parameters of the function, the method or the block \p Owner; none of
/// what an initializer is of.
static llvm::ArrayRef<ParmVarDecl *> parametersOf(const Decl *Owner) {
  if (const auto *Function = dyn_cast_or_null<FunctionDecl>(Owner))
    return Function->parameters();
  if (const auto *Method = dyn_cast_or_null<ObjCMethodDecl>(Owner))
    return Method->parameters();
  if (const auto *Block = dyn_cast_or_null<BlockDecl>(Owner))
    return Block->parameters();
  return {};
}

/// Whether the method that \p Message calls declares that it keeps what it is
/// given, or gives it back.
static bool keepsOrGivesBack(const ObjCMessageExpr *Message) {
  const ObjCMethodDecl *Method = Message->getMethodDecl();
  return Method &&
         llvm::any_of(Method->parameters(), [](const ParmVarDecl *Parameter) {
           return keepsArgument(Parameter) ||
                  resultDesignatesParameter(Parameter);
         });
}
static bool keepsOrGivesBack(const CInstruction &Made) {
  const auto *Message =
      Made.Op == EOp::Call && static_cast<ECall>(Made.Kind) == ECall::Message
          ? dyn_cast_or_null<ObjCMessageExpr>(Made.Source)
          : nullptr;
  return Message && keepsOrGivesBack(Message);
}

/// Whether the axiom of RULES §0 (EAnnotation::KeepsArgument) has \p Root:
/// one with a parameter it is checked on, or one that ends with its scope (a
/// parameter by value, a local of its body: local lifetime), or whose code
/// calls a function that gives back what it is given (givesArgumentBack),
/// through which a local it lends can be kept. An initializer or a default
/// holds something the rule judges only in a closure that is called there, a
/// statement expression or a temporary: any other isn't taken for the rule, nor
/// refused for it.
static bool keptArgumentScoped(const CRoot &Root, ASTContext &Context) {
  // (A default member initializer an aggregate's braces use: also what puts a
  // member in one that ends after it.)
  if (Root.Kind == ERootKind::DefaultInitializer && Root.Default &&
      namesLaterMember(Root.Default))
    return true;
  const Decl *Owner = ownerOf(Root);
  const auto *Function =
      Root.Default ? nullptr : dyn_cast_or_null<FunctionDecl>(Owner);
  if (constObjectSubject(Function) ||
      llvm::any_of(parametersOf(Owner), [](const ParmVarDecl *Parameter) {
        return carries(Parameter, EAnnotation::KeepsArgument) ||
               shortLivedLocal(Parameter);
      }))
    return true;
  // A closure that runs in place is a part of the body it is made in: what it
  // captures and is given is that body's.
  if (partOfAnotherBody(Owner))
    return true;
  const Stmt *Body = nullptr;
  if (Root.Default)
    Body = Root.Default;
  else if (Root.Kind == ERootKind::VariableInitializer)
    Body = Root.Variable ? Root.Variable->getInit() : nullptr;
  else if (Owner)
    Body = Owner->getBody();
  llvm::SmallVector<const Stmt *, 32> Work;
  // (Each statement once: a `co_await`'s operand is a child of each of the
  // expressions it makes, so nested ones would be walked exponentially.)
  llvm::SmallPtrSet<const Stmt *, 32> Seen;
  if (Body)
    Work.push_back(Body);
  // (A constructor also runs its initializers, the default ones too.)
  if (const auto *Constructor = dyn_cast_or_null<CXXConstructorDecl>(Function))
    for (const CXXCtorInitializer *Initializer : Constructor->inits())
      Work.push_back(Initializer->getInit());
  while (!Work.empty()) {
    const Stmt *At = Work.pop_back_val();
    if (!At || !Seen.insert(At).second)
      continue;
    // (A member that can be put in one that ends after it.)
    if (const auto *Member = dyn_cast<MemberExpr>(At))
      if (endsBeforeHolder(dyn_cast<FieldDecl>(Member->getMemberDecl())))
        return true;
    if (const auto *Default = dyn_cast<CXXDefaultInitExpr>(At))
      Work.push_back(Default->getExpr());
    // (A closure lowered here: its parameters, also those nothing binds.)
    if (const auto *Lambda = dyn_cast<LambdaExpr>(At);
        Lambda && !Lambda->getCallOperator()->parameters().empty() &&
        isCalledInPlace(Lambda, Context))
      return true;
    if (const auto *Message = dyn_cast<ObjCMessageExpr>(At);
        Message && keepsOrGivesBack(Message))
      return true;
    const FunctionDecl *Callee = nullptr;
    if (const auto *Call = dyn_cast<CallExpr>(At))
      Callee = Call->getDirectCallee();
    else if (const auto *Construct = dyn_cast<CXXConstructExpr>(At))
      Callee = Construct->getConstructor();
    if (Callee)
      for (unsigned k = 0; k <= Callee->getNumParams(); ++k)
        if (givesArgumentBack(Callee, k) || canGiveClosureResult(Callee) ||
            (k < Callee->getNumParams() && keepsArgument(Callee, k)))
          return true;
    if (const auto *Declared = dyn_cast<DeclStmt>(At))
      if (llvm::any_of(Declared->decls(),
                       [](const Decl *Each) { return shortLivedLocal(Each); }))
        return true;
    // (A temporary that a reference extends, one a cast makes a glvalue of, an
    // array in one that becomes a pointer: a view of it is formed so.)
    if (const auto *Extended = dyn_cast<MaterializeTemporaryExpr>(At);
        Extended && Extended->getExtendingDecl())
      return true;
    if (const auto *Cast = dyn_cast<CastExpr>(At);
        Cast && ((isa<ExplicitCastExpr>(Cast) && Cast->isGLValue() &&
                  cast<ExplicitCastExpr>(Cast)
                      ->getSubExprAsWritten()
                      ->isPRValue()) ||
                 (Cast->getCastKind() == CK_ArrayToPointerDecay &&
                  !Cast->getSubExpr()->isLValue())))
      return true;
    for (const Stmt *Child : childrenOnce(At))
      Work.push_back(Child);
  }
  return false;
}

void CFlowEngine::prepareRules() {
  if (!Keys.empty())
    return;
  for (const CRow &Row : Rows)
    if (!llvm::is_contained(Keys, ruleAnnotations(Row.Annotation).front())) {
      Keys.push_back(ruleAnnotations(Row.Annotation).front());
      llvm::SmallVector<CRow, 16> Rule;
      for (const CRow &Each : Rows)
        if (ruleAnnotations(Each.Annotation).front() == Keys.back())
          Rule.push_back(Each);
      BodyKeys.push_back(bodyRule(Rule));
    }
}

bool CFlowEngine::quiet(const CRoot &Root) {
  prepareRules();
  if (!Quiets)
    Quiets = std::make_unique<CQuietRoots>(Context, Rows, *ConstFacts);
  if (!Quiets->asked())
    return false;
  const Decl *Owner = ownerOf(Root);
  for (size_t i = 0; i < Keys.size(); ++i)
    if (BodyKeys[i] &&
        (inCarryingBody(Owner, Keys[i]) || inFormingDefinition(Owner)))
      return false;
  return Quiets->quiet(Root);
}

llvm::ArrayRef<CRow>
CFlowEngine::rowsOf(const CRoot &Root,
                    llvm::SmallVectorImpl<EAnnotation> *Warns,
                    llvm::SmallVectorImpl<EAnnotation> *Bodies) {
  prepareRules();
  const Decl *Owner = ownerOf(Root);
  unsigned Set = 0;
  for (size_t i = 0; i < Keys.size(); ++i) {
    const bool bBody = BodyKeys[i];
    if (bBody && !inCarryingBody(Owner, Keys[i]) && !inFormingDefinition(Owner))
      continue;
    // The members that never change: only a root whose code can hold one of
    // their sinks; in the debug mode every root (scopedReport checks it).
    if (Keys[i] == EAnnotation::SetInConstructor && !fixedScoped(Root)) {
      if (Exclusions)
        Set |= 1u << i;
      continue;
    }
    // The local rule: only a root written with what it judges.
    if (Keys[i] == EAnnotation::LocalEntries &&
        !localRootWritten(Root.Kind, Owner, Root.Default, Context))
      continue;
    // The axiom of RULES §0: only a root that holds what it judges (in the
    // debug mode every root).
    if (Keys[i] == EAnnotation::KeepsArgument &&
        !keptArgumentScoped(Root, Context)) {
      if (Exclusions)
        Set |= 1u << i;
      continue;
    }
    Set |= 1u << i;
    if (Bodies && bBody)
      Bodies->push_back(Keys[i]);
    if (Warns &&
        (bBody || (Declared && llvm::is_contained(*Declared, Keys[i]))))
      Warns->push_back(Keys[i]);
  }
  // The body of a function declared DMibUnverified: not verified against its
  // own declarations (unverifiedSkips).
  if (unverifiedFunction(dyn_cast_or_null<FunctionDecl>(Owner))) {
    auto [It, bNew] = UnverifiedRowSets.try_emplace(Set);
    if (bNew)
      for (const CRow &Row : rowSet(Set))
        if (!unverifiedSkips(Row))
          It->second.push_back(Row);
    return It->second;
  }
  return rowSet(Set);
}

llvm::ArrayRef<CRow> CFlowEngine::rowSet(unsigned Set) {
  auto [It, bNew] = RowSets.try_emplace(Set);
  if (bNew)
    for (const CRow &Row : Rows)
      if (Set & (1u << (llvm::find(Keys,
                                   ruleAnnotations(Row.Annotation).front()) -
                        Keys.begin())))
        It->second.push_back(Row);
  return It->second;
}

bool CFlowEngine::fixedScoped(const CRoot &Root) {
  const auto Key = std::make_pair(
      Root.Default ? static_cast<const void *>(Root.Default)
                   : static_cast<const void *>(ownerOf(Root)),
      static_cast<unsigned>(Root.Kind));
  if (const auto It = FixedScoped.find(Key); It != FixedScoped.end())
    return It->second;
  const bool bSet = llvm::any_of(Rows, [](const CRow &Row) {
    return Row.Annotation == EAnnotation::SetInConstructor;
  });
  const bool bConst = llvm::any_of(Rows, [](const CRow &Row) {
    return Row.Annotation == EAnnotation::ConstMember;
  });
  const bool bScoped = rootMayChangeFixed(
      Root, Context, *ConstFacts,
      [&](const FieldDecl *Field) {
        return bSet && carries(Field, EAnnotation::SetInConstructor);
      },
      [&](const FieldDecl *Field) {
        return bConst && carries(Field, EAnnotation::ConstMember);
      });
  // The debug mode: a second, independent answer (rootNamesFixedPlainly)
  // that says yes where the scoping says no is a defect of the scoping.
  if (Exclusions && !bScoped &&
      rootNamesFixedPlainly(
          Root, Context, *ConstFacts,
          [&](const FieldDecl *Field) {
            return bSet && carries(Field, EAnnotation::SetInConstructor);
          },
          [&](const FieldDecl *Field) {
            return bConst && carries(Field, EAnnotation::ConstMember);
          })) {
    const SourceManager &SM = Context.getSourceManager();
    const Decl *Owner = ownerOf(Root);
    const auto *Named = dyn_cast_or_null<NamedDecl>(Owner);
    BodyRootsDiffer.push_back(
        (Owner ? SM.getExpansionLoc(Owner->getLocation()).printToString(SM)
               : std::string("?")) +
        " " + (Named ? Named->getQualifiedNameAsString() : "?") +
        " (a root the plain walk finds naming a member that never changes, "
        "outside the scope)");
  }
  FixedScoped[Key] = bScoped;
  return bScoped;
}

std::function<void(const CRowFinding &)>
CFlowEngine::scopedReport(const CRoot &Root,
                          std::function<void(const CRowFinding &)> Report) {
  if (!Exclusions || fixedScoped(Root))
    return Report;
  return [this, Root, Report](const CRowFinding &Finding) {
    if (Finding.Annotation != EAnnotation::SetInConstructor &&
        Finding.Annotation != EAnnotation::ConstMember) {
      Report(Finding);
      return;
    }
    const SourceManager &SM = Context.getSourceManager();
    const Decl *Owner = ownerOf(Root);
    const auto *Named = dyn_cast_or_null<NamedDecl>(Owner);
    BodyRootsDiffer.push_back(
        (Owner ? SM.getExpansionLoc(Owner->getLocation()).printToString(SM)
               : std::string("?")) +
        " " + (Named ? Named->getQualifiedNameAsString() : "?") +
        " (a finding of the members that never change in a root whose code "
        "names none of them)");
  };
}

bool CFlowEngine::holdsCarrying(QualType Type, EAnnotation Annotation) {
  if (Type.isNull())
    return true;
  const auto *Class = Type.getNonReferenceType()
                          ->getBaseElementTypeUnsafe()
                          ->getAsCXXRecordDecl();
  if (!Class || !Class->hasDefinition())
    return false;
  Class = Class->getDefinition();
  const auto [It, bNew] = HoldsCarrying.try_emplace(
      {Class, static_cast<unsigned>(Annotation)}, false);
  if (!bNew)
    return It->second;
  bool bHolds = false;
  for (const CXXBaseSpecifier &Base : Class->bases())
    bHolds = bHolds || holdsCarrying(Base.getType(), Annotation);
  for (const FieldDecl *Field : Class->fields())
    bHolds = bHolds || carries(Field, Annotation) ||
             (!Field->getType()->isReferenceType() &&
              holdsCarrying(Field->getType(), Annotation));
  HoldsCarrying[{Class, static_cast<unsigned>(Annotation)}] = bHolds;
  return bHolds;
}

QualType placeTypeOf(const CPlace &Place, const CFunctionIR &IR,
                            ASTContext &Context) {
  QualType Type;
  switch (Place.Root) {
  case ERoot::Local:
  case ERoot::ParamReferent:
  case ERoot::Global:
  case ERoot::ThreadLocal:
  case ERoot::Captured:
    if (const auto *Value = dyn_cast_or_null<ValueDecl>(
            Place.anchorDecl()))
      Type = Value->getType();
    break;
  case ERoot::This:
    if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(IR.Owner))
      Type = Context.getCanonicalTagType(Method->getParent());
    break;
  case ERoot::ReturnSlot:
    if (const auto *Function = dyn_cast_or_null<FunctionDecl>(IR.Owner))
      Type = Function->getReturnType();
    break;
  case ERoot::StaticLiteral:
  case ERoot::Temporary:
  case ERoot::Heap:
  case ERoot::Exception:
  case ERoot::MakerObject:
    Type = Place.Type;
    break;
  case ERoot::Synthetic:
    return QualType();
  }
  for (const CStep &Step : Place.Path) {
    if (Type.isNull())
      return Type;
    Type = Type.getNonReferenceType();
    switch (Step.Kind) {
    case EStep::Field:
      if (const auto *Field = dyn_cast_or_null<FieldDecl>(Step.Declaration))
        Type = Field->getType();
      else
        return QualType();
      break;
    case EStep::Base:
      if (const auto *Base = dyn_cast_or_null<CXXRecordDecl>(Step.Declaration))
        Type = Context.getCanonicalTagType(Base);
      else
        return QualType();
      break;
    case EStep::Element:
      if (const ArrayType *Array = Context.getAsArrayType(Type))
        Type = Array->getElementType();
      else if (Type->isPointerType())
        Type = Type->getPointeeType();
      else
        return QualType();
      break;
    case EStep::Deref:
      if (Type->isPointerType())
        Type = Type->getPointeeType();
      break;
    case EStep::Any:
      return QualType();
    }
  }
  return Type;
}

bool CFlowEngine::carrying(const Decl *Declared, EAnnotation Annotation) {
  if (!Declared)
    return false;
  const auto [It, bNew] = Carrying.try_emplace(
      {Declared, static_cast<unsigned>(Annotation)}, false);
  if (bNew)
    It->second = carries(Declared, Annotation);
  return It->second;
}

bool CFlowEngine::calleeCarrying(const FunctionDecl *Callee,
                                 EAnnotation Annotation) {
  if (!Callee)
    return false;
  const auto [It, bNew] = CalleeCarrying.try_emplace(
      {Callee, static_cast<unsigned>(Annotation)}, false);
  if (bNew)
    It->second = carrying(Callee, Annotation) ||
                 llvm::any_of(Callee->parameters(),
                              [&](const ParmVarDecl *Parameter) {
                                return carrying(Parameter, Annotation);
                              });
  return It->second;
}

/// Whether \p Callee's result is a class by value that contains or holds a
/// view of what it is given at a parameter declared DMibReturnsPart() or
/// DMibForwardsArgument, or of the object form the object.
static bool resultHoldsArgument(const FunctionDecl *Callee) {
  if (!Callee || Callee->getReturnType()->isReferenceType() ||
      Callee->getReturnType()->isPointerType() ||
      Callee->getReturnType()->isVoidType())
    return false;
  if (resultDesignatesObject(Callee))
    return true;
  for (unsigned i = 0; i < Callee->getNumParams(); ++i)
    if (resultDesignatesParameter(Callee, i) ||
        resultHoldsCopyOfParameter(Callee, i))
      return true;
  return false;
}

/// Whether \p Asked holds of a parameter of a pointer that the function of \p
/// IR calls through, as the pointer's own declaration declares it (D28): the
/// question about a callee's parameters, of a call that names no callee.
static bool
calledPointerParameter(const CFunctionIR &IR, ASTContext &Context,
                       llvm::function_ref<bool(const ParmVarDecl *)> Asked) {
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Made : Block.Instructions)
      if (Made.Op == EOp::Call && !Made.Declaration &&
          static_cast<ECall>(Made.Kind) == ECall::Indirect)
        for (unsigned k = 0; k < Made.Operands.size(); ++k)
          if (llvm::any_of(calledPointerParameters(
                               dyn_cast_or_null<CallExpr>(Made.Source), k,
                               Context),
                           Asked))
            return true;
  return false;
}

/// Whether a local of the function of \p IR that ends with its scope can be
/// kept beyond its life: a view of it is formed (its address, also as a
/// closure's capture; the object of a member function call giving a
/// reference or pointer), or it is given to a call that gives it back by its
/// declaration (givesArgumentBack, a result that is an lvalue reference or a
/// pointer); and the function has an instruction through which that could
/// be kept (a store, into a local that may outlive it too; a return of a
/// reference or pointer, a closure that leaves); or the function calls or
/// constructs with a parameter declared DMibKeepsArgument.
static bool givenBackLocalCanBeKept(const CFunctionIR &IR, bool bGivesView,
                                    ASTContext &Context) {
  // (Of a temporary, a view of it that is formed.)
  const bool bTemporary = !viewedTemporaries(IR, Context).empty();
  bool bGivenBack = bTemporary;
  bool bKeeps = false;
  // A register's defining instructions, for an argument converted from a
  // local's address (`fg_Pointer(&Local)`) or loaded from a local pointer or
  // reference (which the solve follows to what it designates).
  llvm::DenseMap<unsigned, const CInstruction *> Defined;
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Made : Block.Instructions)
      if (Made.Result && ((Made.Op == EOp::Pointer && !Made.Operands.empty()) ||
                          Made.Op == EOp::Load))
        Defined.try_emplace(Made.Result, &Made);
  auto LocalPlace = [&](const COperand &Given) {
    return Given.Id < IR.Places.size() &&
           IR.Places[Given.Id].Root == ERoot::Local;
  };
  auto LocalAddress = [&](COperand Given) {
    for (int Depth = 0; Depth < 8 && Given.Kind == EOperand::Register;
         ++Depth) {
      const auto Found = Defined.find(Given.Id);
      if (Found == Defined.end())
        return false;
      const CInstruction &Made = *Found->second;
      if (Made.Op == EOp::Load) {
        const auto *View =
            Made.Target.Kind == EOperand::Place && LocalPlace(Made.Target)
                ? dyn_cast_or_null<VarDecl>(
                      IR.Places[Made.Target.Id].anchorDecl())
                : nullptr;
        return View && View->hasLocalStorage() &&
               (View->getType()->isReferenceType() ||
                View->getType()->isPointerType());
      }
      Given = Made.Operands[0];
    }
    return Given.Kind == EOperand::Address && LocalPlace(Given) &&
           shortLivedLocal(IR.Places[Given.Id].anchorDecl());
  };
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Made : Block.Instructions) {
      // A view of a local formed: its address (a capture by reference too).
      for (unsigned k = 0; k < Made.Operands.size() && !bGivenBack; ++k)
        bGivenBack = Made.Operands[k].Kind == EOperand::Address &&
                     LocalAddress(Made.Operands[k]);
      switch (Made.Op) {
      case EOp::Ret:
        bKeeps = bKeeps || bGivesView;
        break;
      case EOp::MkClosure:
        bKeeps = bKeeps || static_cast<EClosure>(Made.Kind) == EClosure::Leaves;
        break;
      case EOp::Store:
        bKeeps = true;
        break;
      // A view of a part of a local formed by a step (what a structured
      // binding names, the array a range-for goes over or a reference is
      // bound to, a pointer to member applied to it): another name of it.
      case EOp::Field:
      case EOp::Base:
      case EOp::Element:
        bGivenBack = bGivenBack ||
                     ((Made.Target.Kind == EOperand::Place ||
                       Made.Target.Kind == EOperand::Address) &&
                      LocalPlace(Made.Target) &&
                      shortLivedLocal(IR.Places[Made.Target.Id].anchorDecl()));
        break;
      // Given to a parameter declared DMibKeepsArgument: kept there.
      case EOp::Construct:
      case EOp::Call: {
        if (keepsOrGivesBack(Made))
          return true;
        const auto *Callee = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
        if (Callee)
          for (unsigned i = 0; i < Callee->getNumParams(); ++i)
            if (keepsArgument(Callee, i))
              return true;
        // A result object holding a view of a temporary, which it can outlive
        // (of a local, it is asked where that object is put).
        if (Made.Op == EOp::Call && resultHoldsArgument(Callee) &&
            bTemporary)
          return true;
        // (A pointer to what holds the value of an argument.)
        if (Made.Op == EOp::Call && Callee)
          for (unsigned i = 0; i < Callee->getNumParams(); ++i)
            bGivenBack = bGivenBack || resultHoldsCopyOfParameter(Callee, i);
        // A result object holding a view of a local.
        if (Made.Op == EOp::Call && resultHoldsArgument(Callee))
          for (unsigned k = 0; k < Made.Operands.size() && !bGivenBack; ++k)
            bGivenBack = LocalAddress(Made.Operands[k]) ||
                         ((Made.Operands[k].Kind == EOperand::Object ||
                           Made.Operands[k].Kind == EOperand::Place) &&
                          LocalPlace(Made.Operands[k]));
        if (Made.Op != EOp::Call || bGivenBack || !Callee ||
            (!Callee->getReturnType()->isLValueReferenceType() &&
             !Callee->getReturnType()->isPointerType()))
          break;
        // (The object of a member function giving a reference or pointer: by
        // the conservative assumption its result designates it.)
        if (const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
            Method && Method->isImplicitObjectMemberFunction() &&
            !Made.Operands.empty() &&
            Made.Operands[0].Kind == EOperand::Place &&
            LocalPlace(Made.Operands[0]) &&
            shortLivedLocal(IR.Places[Made.Operands[0].Id].anchorDecl())) {
          bGivenBack = true;
          break;
        }
        for (unsigned k = 0; k < Made.Operands.size() && !bGivenBack; ++k)
          bGivenBack = (LocalAddress(Made.Operands[k]) ||
                        // (The object of the object form, the local itself.)
                        (k == 0 && Made.Operands[k].Kind == EOperand::Place &&
                         LocalPlace(Made.Operands[k]))) &&
                       givesArgumentBack(Callee, k);
        break;
      }
      default:
        break;
      }
      if (bGivenBack && bKeeps)
        return true;
    }
  return false;
}

/// Whether the body of \p IR has a parameter the axiom of RULES §0 is
/// checked on (EAnnotation::KeepsArgument), and an instruction through which
/// what it designates could be kept: a store not named a local's, a return,
/// a closure that leaves, a call or construction (a parameter declared
/// DMibKeepsArgument, of the callee or of the pointer called through), what
/// can't be told; or, without such a parameter, a
/// local given back by a call that can be kept (givenBackLocalCanBeKept).
static bool constParameterCanBeKept(const CFunctionIR &IR,
                                    ASTContext &Context) {
  if (!IR.Owner)
    return false;
  const QualType Result = IR.Result;
  const bool bGivesView = !Result.isNull() && (Result->isReferenceType() ||
                                               Result->isPointerType());
  // What a call through a pointer keeps, of a parameter or a local alike.
  if (calledPointerParameter(IR, Context, pointerParameterKeeps))
    return true;
  // (A class by value can hold a view of a local: of a call whose result holds
  // what it is given.)
  auto LocalCanBeKept = [&] {
    return givenBackLocalCanBeKept(
        IR,
        bGivesView || (!Result.isNull() && Result->isRecordType() &&
                       canReferBack(Result, Context)),
        Context);
  };
  bool bClosureResult = false;
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Made : Block.Instructions)
      bClosureResult = bClosureResult ||
                       (Made.Op == EOp::Call &&
                        canGiveClosureResult(
                            dyn_cast_or_null<FunctionDecl>(Made.Declaration)));
  const bool bUnbound = llvm::any_of(IR.Unbound, [](const Decl *Each) {
    return llvm::any_of(cast<FunctionDecl>(Each)->parameters(),
                        [](const ParmVarDecl *Parameter) {
                          return carries(Parameter, EAnnotation::KeepsArgument);
                        });
  });
  if (!constObjectSubject(dyn_cast<FunctionDecl>(IR.Owner)) &&
      llvm::none_of(parametersOf(IR.Owner), [](const ParmVarDecl *Parameter) {
        return carries(Parameter, EAnnotation::KeepsArgument);
      })) {
    if (LocalCanBeKept())
      return true;
    // (What a closure gives, and what crosses into one in place, beside that.)
    if (!bClosureResult && !bUnbound && !partOfAnotherBody(IR.Owner))
      return false;
  }
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Made : Block.Instructions)
      switch (Made.Op) {
      case EOp::Ret:
        if (bGivesView)
          return true;
        break;
      case EOp::RampRet:
      case EOp::Unknown:
        return true;
      case EOp::Call:
      case EOp::Construct:
        if (keepsOrGivesBack(Made))
          return true;
        if (const auto *Callee =
                dyn_cast_or_null<FunctionDecl>(Made.Declaration)) {
          for (unsigned i = 0; i < Callee->getNumParams(); ++i)
            if (keepsArgument(Callee, i))
              return true;
          if (Made.Op == EOp::Call && resultHoldsArgument(Callee))
            return true;
          // A copy or move the compiler makes, of an object that holds a view.
          if (copiesDesignations(Callee))
            return true;
        }
        break;
      case EOp::MkClosure:
        if (static_cast<EClosure>(Made.Kind) == EClosure::Leaves)
          return true;
        break;
      case EOp::Store:
        if (Made.Target.Kind != EOperand::Place ||
            Made.Target.Id >= IR.Places.size() ||
            (IR.Places[Made.Target.Id].Root != ERoot::Local &&
             IR.Places[Made.Target.Id].Root != ERoot::Temporary))
          return true;
        break;
      default:
        break;
      }
  // (And its own locals and temporaries.)
  return LocalCanBeKept();
}

/// Whether the function of \p IR can put a view of a data member in a member
/// of the same object that ends after it (endsBeforeHolder): it names such a
/// member, and stores into something, copies an object or gives something to a
/// parameter that is declared to keep it or a copy of it.
static bool laterMemberCanBeHeld(const CFunctionIR &IR) {
  auto Later = [&](const COperand &Named) {
    return (Named.Kind == EOperand::Place || Named.Kind == EOperand::Address) &&
           Named.Id < IR.Places.size() &&
           llvm::any_of(IR.Places[Named.Id].Path, [](const CStep &Step) {
             return Step.Kind == EStep::Field &&
                    endsBeforeHolder(
                        dyn_cast_or_null<FieldDecl>(Step.Declaration));
           });
  };
  bool bNamed = false;
  bool bKeeps = false;
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Made : Block.Instructions) {
      bNamed = bNamed || llvm::any_of(Made.Operands, Later) ||
               ((Made.Op == EOp::Field || Made.Op == EOp::Base ||
                 Made.Op == EOp::Element) &&
                (Later(Made.Target) ||
                 endsBeforeHolder(
                     dyn_cast_or_null<FieldDecl>(Made.Declaration))));
      if (Made.Op == EOp::Store)
        bKeeps = true;
      else if (Made.Op == EOp::Call || Made.Op == EOp::Construct)
        if (const auto *Method =
                dyn_cast_or_null<CXXMethodDecl>(Made.Declaration)) {
          const auto *Constructor = dyn_cast<CXXConstructorDecl>(Method);
          bKeeps = bKeeps ||
                   (Constructor ? Constructor->isCopyOrMoveConstructor()
                                : Method->isCopyAssignmentOperator() ||
                                      Method->isMoveAssignmentOperator());
          for (unsigned i = 0; i < Method->getNumParams() && !bKeeps; ++i)
            bKeeps = keepsValueOf(Method, i);
        }
      if (bNamed && bKeeps)
        return true;
    }
  return false;
}

bool CFlowEngine::solveNeeded(const CRoot &Root, const CFunctionIR &IR,
                              llvm::ArrayRef<CRow> Had,
                              const llvm::BitVector *Kept) {
  // Each row by its cell and site (no default: a site added decides here):
  // what the verification judges there, asked of the IR below.
  llvm::SmallVector<EAnnotation, 4> NamedRules, CopiedRules, FormedRules;
  bool bCast = false;
  // (Whether every row is the local rule's, whose question is its own.)
  bool bOnlyLocal = true;
  auto Add = [](llvm::SmallVectorImpl<EAnnotation> &Into, EAnnotation Rule) {
    if (!llvm::is_contained(Into, Rule))
      Into.push_back(Rule);
  };
  for (const CRow &Row : Had) {
    bOnlyLocal = bOnlyLocal && Row.Site == ESite::LocalUse;
    switch (Row.Cell) {
    case ECell::Source:
    case ECell::Call:
      // Read at the root's own sinks only.
      continue;
    case ECell::Sink:
    case ECell::Leaving:
      break;
    }
    switch (Row.Site) {
    case ESite::Load:
    case ESite::CallResult:
    case ESite::AwaitResult:
    case ESite::CollectionElement:
    case ESite::KeptParameter:
    case ESite::MemberElement:
    case ESite::CallParameter:
      continue;
    // Judged where the declaration is formed into a pointer: the naming
    // rule, outside the solve.
    case ESite::PointerFormation:
      continue;
    // A pointer to a function carrying the annotation, formed in the root:
    // judged where it leaves.
    case ESite::FunctionLeaves:
      Add(FormedRules, Row.Annotation);
      continue;
    // A parameter the axiom is checked on (by reference or pointer to const)
    // and a way out of the frame its referent could take.
    case ESite::ConstParameterKept:
      if (constParameterCanBeKept(IR, Context) || laterMemberCanBeHeld(IR))
        return true;
      continue;
    // A store into what the IR names carrying the annotation; a whole copy
    // of an object holding a member that carries it (a member read before
    // it has its value).
    case ESite::Store:
      Add(NamedRules, Row.Annotation);
      Add(CopiedRules, Row.Annotation);
      continue;
    // A view of what the IR names carrying the annotation, or a cast that
    // removes const from what traces to no declaration (judged by type).
    case ESite::MutableViewEscapes:
      Add(NamedRules, Row.Annotation);
      bCast = true;
      continue;
    // What the IR names: a callee's or an actor call's target's parameter,
    // the function's own result, an annotated collection.
    case ESite::Argument:
    case ESite::Return:
    case ESite::Coreturn:
    case ESite::BoundArgument:
    case ESite::CollectionConstruct:
    case ESite::CollectionAssign:
    case ESite::CollectionCall:
    case ESite::SlotResult:
      Add(NamedRules, Row.Annotation);
      continue;
    // The members that never change: the roots rowsOf scopes them to.
    case ESite::Changed:
    case ESite::HolderChanged:
    case ESite::FixedViewLeaves:
      if (fixedScoped(Root))
        return true;
      continue;
    // The local rule: in a translation unit that declares an annotated
    // collection (runFlowEngine), a root that names what it judges (the
    // question its verification asks first).
    case ESite::LocalUse:
      if (localRootJudged(IR, Context, Kept))
        return true;
      continue;
    // Judged on the function's own body, which a rule of these has only
    // where the root is in it (rowsOf): every such root.
    case ESite::Kept:
    case ESite::Vouched:
    case ESite::AwaitedCall:
    case ESite::InPlaceCall:
    case ESite::LetGo:
      return true;
    }
  }
  // The local rule asks nothing of the solve but its own question (it reads
  // no capture credit and gives none): a root with its rows only is solved
  // when that question says so.
  if (bOnlyLocal && !Had.empty())
    return false;
  auto Named = [&](const Decl *Declared) {
    return Declared && llvm::any_of(NamedRules, [&](EAnnotation Rule) {
             return carrying(Declared, Rule);
           });
  };
  auto Callee = [&](const Decl *Declared) {
    const auto *Function = dyn_cast_or_null<FunctionDecl>(Declared);
    return Function && llvm::any_of(NamedRules, [&](EAnnotation Rule) {
             return calleeCarrying(Function, Rule);
           });
  };
  auto Formed = [&](const Decl *Declared) {
    return Declared && llvm::any_of(FormedRules, [&](EAnnotation Rule) {
             return carrying(Declared, Rule);
           });
  };
  auto Copied = [&](QualType Type) {
    return llvm::any_of(CopiedRules, [&](EAnnotation Rule) {
      return holdsCarrying(Type, Rule);
    });
  };
  // A capture written, of a lambda (its field) or a block (named by the
  // variable it copies): the capture credits other roots' solves read
  // (SOLVER.md §9k), written where a store's destination is one: a place
  // isCaptureMember holds of, the one predicate CVerification::store asks
  // (also a lambda's field a lambda that captured it by reference names as
  // its root). A store's destination is one only where the root uses such a
  // place other than by loading what it holds: as a store's destination,
  // its address, an operand (a call's result may refer to its object or an
  // argument), a `field` step to it.
  auto CaptureMember = [](const Decl *Declared) {
    return isa_and_nonnull<VarDecl>(Declared) ||
           (isa_and_nonnull<FieldDecl>(Declared) &&
            cast<FieldDecl>(Declared)->getParent()->isLambda());
  };
  auto Capture = [&](const COperand &Operand) {
    if ((Operand.Kind != EOperand::Place &&
         Operand.Kind != EOperand::Address &&
         Operand.Kind != EOperand::Object) ||
        Operand.Id >= IR.Places.size())
      return false;
    return isCaptureMember(IR.Places[Operand.Id]);
  };
  if (Named(IR.Owner))
    return true;
  if (!NamedRules.empty()) {
    if (calledPointerParameter(IR, Context, Named))
      return true;
    for (const CPlace &Place : IR.Places) {
      switch (Place.Root) {
      case ERoot::Local:
      case ERoot::ParamReferent:
      case ERoot::Global:
      case ERoot::ThreadLocal:
      case ERoot::Captured:
      case ERoot::Synthetic:
        if (Named(Place.anchorDecl()))
          return true;
        break;
      case ERoot::This:
      case ERoot::StaticLiteral:
      case ERoot::Temporary:
      case ERoot::Heap:
      case ERoot::ReturnSlot:
      case ERoot::Exception:
      case ERoot::MakerObject:
        break;
      }
      for (const CStep &Step : Place.Path)
        if (Named(Step.Declaration))
          return true;
    }
    for (const CDiscard &Discard : IR.Discards)
      if (Named(Discard.Declared))
        return true;
  }
  for (unsigned iBlock = 0; iBlock < IR.Blocks.size(); ++iBlock) {
    if (Kept && !Kept->test(iBlock))
      continue;
    for (const CInstruction &Made : IR.Blocks[iBlock].Instructions) {
      // A closure made, a default applied.
      if (Made.Op == EOp::MkClosure || Made.Op == EOp::Default)
        return true;
      if ((Made.Op != EOp::Load && Capture(Made.Target)) ||
          Capture(Made.Callee) || llvm::any_of(Made.Operands, Capture))
        return true;
      if (Made.Op == EOp::Field && CaptureMember(Made.Declaration))
        return true;
      if (!FormedRules.empty() &&
          ((Made.Op == EOp::FormFn && Formed(Made.Declaration)) ||
           llvm::any_of(Made.Operands, [&](const COperand &Operand) {
             return Operand.Kind == EOperand::Function &&
                    Formed(Operand.Function);
           })))
        return true;
      if (bCast && Made.Op == EOp::Pointer &&
          static_cast<EPointer>(Made.Kind) == EPointer::Unconst &&
          (Made.bUntraced || Made.bUntracedPlace))
        return true;
      if (!CopiedRules.empty()) {
        if (Made.Op == EOp::Store && !Made.Operands.empty() &&
            Made.Operands[0].Kind == EOperand::Object &&
            Copied(Made.Operands[0].Id < IR.Places.size()
                       ? placeTypeOf(IR.Places[Made.Operands[0].Id], IR,
                                     Context)
                       : QualType()))
          return true;
        if (const auto *Method =
                dyn_cast_or_null<CXXMethodDecl>(Made.Declaration))
          if (const auto *Constructor = dyn_cast<CXXConstructorDecl>(Method);
              ((Constructor && Constructor->isCopyOrMoveConstructor()) ||
               Method->isCopyAssignmentOperator() ||
               Method->isMoveAssignmentOperator()) &&
              Copied(Context.getCanonicalTagType(Method->getParent())))
            return true;
      }
      if (NamedRules.empty())
        continue;
      if (Named(Made.Declaration) || Named(Made.Awaited) ||
          llvm::any_of(Made.Traced, Named) ||
          llvm::any_of(Made.OperandTraced,
                       [&](const auto &Each) { return Named(Each.second); }))
        return true;
      // The callee's parameters; the target of an actor call the binder
      // models and its parameters (boundCallOf's targets: what the lowering
      // recorded, a function given as an operand, `f_Bind`'s template
      // argument).
      if (Callee(Made.Declaration) || Callee(Made.Awaited) ||
          Callee(Made.BoundTarget) ||
          llvm::any_of(Made.Operands, [&](const COperand &Operand) {
            return Operand.Kind == EOperand::Function &&
                   Callee(Operand.Function);
          }))
        return true;
      if (const auto *Binder = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
          Binder && Binder->getIdentifier() &&
          (Binder->getName() == "f_Bind" ||
           Binder->getName() == "f_BindByValue"))
        if (const TemplateArgumentList *Arguments =
                Binder->getTemplateSpecializationArgs())
          for (const TemplateArgument &Argument : Arguments->asArray())
            if (Argument.getKind() == TemplateArgument::Declaration &&
                Callee(Argument.getAsDecl()))
              return true;
    }
  }
  return false;
}

void CFlowEngine::prepareLowering() {
  Lowering.Exclusions = Exclusions;
  ConstFacts = std::make_unique<CCastAwayConstFacts>(
      CastAwayConst ? *CastAwayConst : castAwayConstBuiltInOptions());
  Lowering.ConstFacts = ConstFacts.get();
  Lowering.bFixedFacts = llvm::any_of(Rows, [](const CRow &Row) {
    return Row.Annotation == EAnnotation::SetInConstructor ||
           Row.Annotation == EAnnotation::ConstMember;
  });
  Lowering.bLentByDeclaration = llvm::any_of(Rows, [](const CRow &Row) {
    return Row.Site == ESite::ConstParameterKept;
  });
}

bool CFlowEngine::lowered(const FunctionDecl *Function,
                          llvm::function_ref<void(const CFunctionIR &)> Read,
                          CRefusedRoot &Refused) {
  if (!ConstFacts) {
    prepareLowering();
    Lowering.bAnnotated = true;
  }
  const SourceManager &SM = Context.getSourceManager();
  const Decl *Within = Function;
  for (const CRoot &Root : rootsOf(Context, nullptr, false, nullptr, Within)) {
    if (Root.Default || !ownerOf(Root) ||
        ownerOf(Root)->getCanonicalDecl() != Function->getCanonicalDecl())
      continue;
    if (notVerified(Root, SM)) {
      Refused.Reason = "it isn't code that is verified";
      return false;
    }
    if (const std::unique_ptr<CFunctionIR> IR =
            lowerRoot(Root, Context, Lowering)) {
      Read(*IR);
      return true;
    }
    if (!Lowering.RefusedAt.empty())
      Refused = {ownerOf(Root), Lowering.RefusedAt.back().At,
                 Lowering.RefusedAt.back().Use,
                 Lowering.RefusedAt.back().Reason,
                 {}};
    return false;
  }
  Refused.Reason = "it has no body here";
  return false;
}

bool CFlowEngine::leavesBody(const FunctionDecl *Function,
                             CBodyQuestions &Asked, CRefusedRoot &Refused) {
  // What is asked of a content is answered over the instructions alone.
  llvm::SmallVector<const CBodyQuestion *, 2> Contents;
  for (const CBodyQuestion &Each : Asked.Questions)
    if (Each.Subject.bContent)
      Contents.push_back(&Each);
  if (!Contents.empty() &&
      !lowered(
          Function,
          [&](const CFunctionIR &IR) {
            for (const CBodyQuestion *Each : Contents)
              contentLeaves(IR, *Each, Context, Types, Asked.Out);
          },
          Refused))
    return false;
  if (Contents.size() == Asked.Questions.size())
    return true;
  if (!ConstFacts) {
    prepareLowering();
    Lowering.bAnnotated = true;
  }
  const SourceManager &SM = Context.getSourceManager();
  bool bAnalysed = true;
  const Decl *Within = Function;
  for (const CRoot &Root : rootsOf(Context, nullptr, false, nullptr, Within)) {
    if (notVerified(Root, SM))
      continue;
    // (A default is a body of its own, which has no name of a parameter.)
    if (Root.Default)
      continue;
    const std::unique_ptr<CFunctionIR> IR = lowerRoot(Root, Context, Lowering);
    if (!IR) {
      bAnalysed = false;
      if (!Lowering.RefusedAt.empty())
        Refused = {ownerOf(Root), Lowering.RefusedAt.back().At,
                   Lowering.RefusedAt.back().Use,
                   Lowering.RefusedAt.back().Reason,
                   {}};
      continue;
    }
    const CBodySolved Solved(*IR);
    CFlowSolver Solver(*IR, Context, Contracts, Defaults->of(*IR));
    const std::function<void()> Finish = verifyRows(
        Rows, Solver, Context, Types, [](const CRowFinding &) {}, &Credits,
        &Defaults->of(*IR), nullptr, &Asked);
    Solver.solve();
    Finish();
  }
  return bAnalysed;
}

void CFlowEngine::run(std::function<void(const CRowFinding &)> Report,
                      std::function<void(const CRefusedRoot &)> Refused) {
  if (bRun)
    return;
  bRun = true;
  Defaults->Report = Report;
  prepareLowering();
  const SourceManager &SM = Context.getSourceManager();
  // The declarations carrying an annotation of this work, met by the root
  // finder's walk (the translation unit with instantiations).
  std::vector<const Decl *> AnnotatedDecls;
  // A body rule's roots are in the definitions carrying its annotation
  // (rowsOf): when only body rules run, the roots are found in those alone.
  // The debug mode (what the gates read) also finds them in the whole
  // translation unit, for the accounting and to compare the two.
  const bool bWithin = llvm::all_of(Rows, [&](const CRow &Row) {
    llvm::SmallVector<CRow, 16> Rule;
    for (const CRow &Each : Rows)
      if (ruleAnnotations(Each.Annotation).front() ==
          ruleAnnotations(Row.Annotation).front())
        Rule.push_back(Each);
    return bodyRule(Rule);
  });
  std::vector<CRoot> Whole, InBodies;
  // (The second run: the closures lowered where they run are roots only now.
  // Where the parent map gets the body of one only now, what is written in it can
  // be told otherwise than in the first walk: the unit is walked again. No
  // program is known that gets there.)
  if (Walks && Walks->Roots) {
    bool bReached = false;
    for (const CRoot &Root : *Walks->Roots)
      if (Root.Kind == ERootKind::Lambda && Root.Function)
        bReached |= reachBody(Root.Function, Context);
    if (bReached)
      Walks = nullptr;
  }
  if (!bWithin || Exclusions) {
    if (Walks && Walks->Roots) {
      Whole = std::move(*Walks->Roots);
      AnnotatedDecls = std::move(Walks->Annotated);
    } else {
      std::vector<CRoot> AsWritten;
      Whole = rootsOf(Context, Exclusions, true, &AnnotatedDecls, {},
                      Walks ? &AsWritten : nullptr);
      if (Walks) {
        Walks->Roots = std::move(AsWritten);
        Walks->Annotated = AnnotatedDecls;
      }
    }
  }
  if (!BodyDefinitions.empty() && (bWithin || Exclusions))
    InBodies = rootsOf(Context, nullptr, false, nullptr, BodyDefinitions);
  // A closure's root is verified after the roots that make it, which record
  // what its captures were made with. One written in a default member
  // initializer is made in the constructors (or the braces) that use it, met
  // after the member.
  for (std::vector<CRoot> *Each : {&Whole, &InBodies})
    std::stable_partition(Each->begin(), Each->end(), [](const CRoot &Root) {
      return Root.Kind != ERootKind::Lambda || !Root.Function ||
             !isa_and_nonnull<FieldDecl>(outermostDefinition(Root.Function));
    });
  const std::vector<CRoot> &Roots = bWithin ? InBodies : Whole;
  if (Exclusions) {
    // The roots a body rule has, found both ways (CONTRACTS.md §2.5.0 point
    // 11: a listing the gate trusts is itself gated).
    auto BodyOwners = [&](llvm::ArrayRef<CRoot> Of) {
      std::map<std::pair<const Decl *, unsigned>, const CRoot *> Owners;
      for (const CRoot &Root : Of) {
        llvm::SmallVector<EAnnotation, 4> Unused, Bodies;
        if (notVerified(Root, SM))
          continue;
        rowsOf(Root, &Unused, &Bodies);
        if (!Bodies.empty())
          Owners.try_emplace({ownerOf(Root), static_cast<unsigned>(Root.Kind)},
                             &Root);
      }
      return Owners;
    };
    const auto InWhole = BodyOwners(Whole);
    const auto InDefinitions = BodyOwners(InBodies);
    // What the run then doesn't look at: no rule that runs has it.
    if (bWithin) {
      std::set<std::pair<const Decl *, unsigned>> Looked;
      for (const CRoot &Root : InBodies)
        Looked.insert({ownerOf(Root), static_cast<unsigned>(Root.Kind)});
      for (const CRoot &Root : Whole)
        if (!notVerified(Root, SM) &&
            !Looked.count({ownerOf(Root), static_cast<unsigned>(Root.Kind)}))
          Exclusions->add("selection", EExclusion::NoRuleHas,
                          ownerOf(Root) ? ownerOf(Root)->getLocation()
                                        : SourceLocation());
    }
    auto Describe = [&](const CRoot &Root, const char *Where) {
      const auto *Named = dyn_cast_or_null<NamedDecl>(ownerOf(Root));
      return (ownerOf(Root) ? SM.getExpansionLoc(ownerOf(Root)->getLocation())
                                  .printToString(SM)
                            : std::string("?")) +
             " " + (Named ? Named->getQualifiedNameAsString() : "?") +
             " (a root a body rule has, found only " + Where + ")";
    };
    for (const auto &[Key, Root] : InWhole)
      if (!InDefinitions.count(Key))
        BodyRootsDiffer.push_back(
            Describe(*Root, "in the whole translation unit"));
    for (const auto &[Key, Root] : InDefinitions)
      if (!InWhole.count(Key))
        BodyRootsDiffer.push_back(
            Describe(*Root, "in the definitions carrying the annotation"));
  }
  // The hand-out rule's one cross-root question (CONTRACTS.md §2.5.0, after
  // the seventh audit): the "has its value" questions the rule's evaluation
  // asks in a lambda's own root and in the root of every closure made in it
  // (a lambda or a block, at any depth). Each root is lowered, solved and
  // verified once more for its record, on demand, with its findings dropped
  // (the root's own run reports them).
  llvm::DenseMap<const Decl *, llvm::SmallVector<const CRoot *, 1>> ByClosure;
  for (const CRoot &Root : Roots) {
    if (Root.Kind == ERootKind::Lambda && Root.Function)
      if (const auto *Method = dyn_cast<CXXMethodDecl>(Root.Function)) {
        ByClosure[Method->getParent()].push_back(&Root);
      }
    if (Root.Kind == ERootKind::Block && Root.Block)
      ByClosure[Root.Block->getBlockDecl()].push_back(&Root);
  }
  // Of each closure (a lambda class, a block), what its own roots ask, and
  // the closures they make that leave.
  struct COwn {
    llvm::DenseSet<const Decl *> Asked;
    llvm::SmallVector<const Decl *, 2> Made;
  };
  llvm::DenseMap<const Decl *, std::unique_ptr<COwn>> Own;
  auto OwnAsks = [&](const Decl *Closure) -> const COwn & {
    std::unique_ptr<COwn> &Slot = Own[Closure];
    if (Slot)
      return *Slot;
    Slot = std::make_unique<COwn>();
    COwn &Into = *Slot;
    for (const CRoot *Root : ByClosure.lookup(Closure)) {
      // No rule evaluates anything in a root it doesn't have.
      const llvm::ArrayRef<CRow> Had = rowsOf(*Root);
      {
        if (Had.empty())
          continue;
        CLoweringStats Unused;
        Unused.ConstFacts = Lowering.ConstFacts;
        Unused.bFixedFacts = Lowering.bFixedFacts;
        Unused.bLentByDeclaration = Lowering.bLentByDeclaration;
        Unused.bCollectionFacts = collectionRows(Had);
        std::unique_ptr<CFunctionIR> IR = lowerRoot(*Root, Context, Unused);
        // A root that isn't analysed asks everything (CVerification::askedOf):
        // what it reads can't be told.
        if (!IR) {
          Into.Asked.insert(nullptr);
          continue;
        }
        for (const CBlock &Block : IR->Blocks)
            for (const CInstruction &Each : Block.Instructions)
              if (Each.Op == EOp::MkClosure &&
                  static_cast<EClosure>(Each.Kind) == EClosure::Leaves &&
                  Each.Declaration)
                Into.Made.push_back(Each.Declaration);
        CCaptureCredits Scratch;
        Scratch.Static = Credits.Static;
        Scratch.Proven = Credits.Proven;
        Scratch.Asked = &Into.Asked;
        Scratch.RemovesFrom = Credits.RemovesFrom;
        Scratch.bInPlaceAssumed = true;
        // (Its findings are dropped; the removals it meets aren't verified.)
        CFlowSolver Solver(*IR, Context, Contracts, Defaults->of(*IR));
        const std::function<void()> Finish = verifyRows(
            Had, Solver, Context, Types, [](const CRowFinding &) {}, &Scratch,
            &Defaults->of(*IR), LocalEntries);
        Solver.solve();
        Finish();
      }
    }
    return Into;
  };
  llvm::DenseMap<const Decl *, std::unique_ptr<llvm::DenseSet<const Decl *>>>
      Asks;
  Credits.RootAsks =
      [&, OwnAsks](const Decl *Closure) -> const llvm::DenseSet<const Decl *> * {
    std::unique_ptr<llvm::DenseSet<const Decl *>> &Slot = Asks[Closure];
    if (Slot)
      return Slot.get();
    // By its pointer: OwnAsks solves roots, whose defaults, verified for the
    // first time there, can ask another closure (an insertion here that moves
    // the map's slots).
    Slot = std::make_unique<llvm::DenseSet<const Decl *>>();
    llvm::DenseSet<const Decl *> *Into = Slot.get();
    // The closures reachable by making, each once.
    llvm::DenseSet<const Decl *> Seen{Closure};
    llvm::SmallVector<const Decl *, 4> Work{Closure};
    while (!Work.empty()) {
      const COwn &Each = OwnAsks(Work.pop_back_val());
      Into->insert(Each.Asked.begin(), Each.Asked.end());
      for (const Decl *Made : Each.Made)
        if (Seen.insert(Made).second)
          Work.push_back(Made);
    }
    return Into;
  };
  // The slots and collections of each rule by type, for a cast that removes
  // const from what names no declaration (CONTRACTS.md §2.5.0): one walk of
  // the translation unit, when first asked.
  Credits.bListViews = Exclusions && Exclusions->bList;
  Credits.RemovesFrom = RemovesFrom;
  Credits.Keeps = Keeps;
  Credits.bConstCheckEnabled = CastAwayConst && CastAwayConst->bEnabled;
  // By an engine of its own, as each body question; the answer of a closure is of
  // its own body and what that calls declares.
  std::unique_ptr<CFlowEngine> Asking;
  llvm::DenseMap<const Decl *, bool> Stays;
  Credits.CapturesStay = [&](const CXXRecordDecl *Closure) {
    const CXXMethodDecl *Operator =
        Closure->isLambda() && !Closure->isGenericLambda()
            ? Closure->getLambdaCallOperator()
            : nullptr;
    if (!Operator || !Operator->getBody())
      return false;
    const auto [It, bNew] = Stays.try_emplace(Closure->getCanonicalDecl(), false);
    if (!bNew)
      return It->second;
    if (!Asking) {
      Asking = std::make_unique<CFlowEngine>(
          Context, keptArgumentRows(), llvm::ArrayRef<llvm::StringRef>());
      Asking->CastAwayConst = CastAwayConst;
    }
    const CBodyQuestion Question = capturesQuestion(Operator);
    llvm::SmallVector<CLeaving, 4> Out;
    CBodyQuestions Questions{Question, Out};
    CRefusedRoot Refused;
    const bool bStays =
        Asking->leavesBody(Operator, Questions, Refused) && Out.empty();
    return Stays[Closure->getCanonicalDecl()] = bStays;
  };
  // Also those the traversal scope leaves out, a precompiled header's (an
  // annotated declaration is a fact wherever it is declared), read when
  // first asked.
  bool bOutsideScopeRead = false;
  Credits.EachAnnotated =
      [&](llvm::function_ref<void(const Decl *)> Each) {
        if (!bOutsideScopeRead) {
          bOutsideScopeRead = true;
          noteWholeUnitWalk(Context, "annotated declarations (stored)");
          llvm::DenseSet<const Decl *> Met(AnnotatedDecls.begin(),
                                           AnnotatedDecls.end());
          eachAnnotatedOutsideScope(Context, false, [&](const Decl *Declared) {
            if (Met.insert(Declared).second)
              AnnotatedDecls.push_back(Declared);
            return true;
          });
        }
        for (const Decl *Declared : AnnotatedDecls)
          Each(Declared);
      };
  // Every refused root a rule has is warned when the translation unit
  // declares anything carrying an annotation that rule verifies
  // (CONTRACTS.md §5.14, §2.5.0 after the fifth audit): no need is computed
  // per function; a body rule has only the roots of the functions carrying
  // its annotation, and warns each of them (rowsOf).
  if (!Declared) {
    Declared.emplace();
    if (declaresAnnotated(
            Context,
            [&](const Decl *Each) {
              for (const CRow &Row : Rows)
                if (declaredWith(Each, Row.Annotation))
                  return true;
              return false;
            },
            [&](EAnnotation Annotation) {
              return llvm::any_of(Rows, [&](const CRow &Row) {
                return Row.Annotation == Annotation;
              });
            },
            Lowering.bFixedFacts))
      for (const CRow &Row : Rows)
        if (!llvm::is_contained(*Declared,
                                ruleAnnotations(Row.Annotation).front()))
          Declared->push_back(ruleAnnotations(Row.Annotation).front());
  }
  Lowering.bAnnotated = !Declared->empty();
  for (const CRoot &Root : Roots)
    if (Root.Default)
      Defaults->add(Root);
  unsigned Order = 0;
  for (const CRoot &Root : Roots) {
    // (Of a closure's root: whether it is analysed, set where it is.)
    const unsigned ThisOrder = Order++;
    bool bAnalysed = false, bInert = false, bCoroutine = false;
    const auto *ClosureMethod = Root.Kind == ERootKind::Lambda
                                    ? dyn_cast_or_null<CXXMethodDecl>(
                                          Root.Function)
                                    : nullptr;
    if (const std::optional<EExclusion> Reason = notVerified(Root, SM)) {
      if (Exclusions)
        Exclusions->add("selection", *Reason,
                        ownerOf(Root) ? ownerOf(Root)->getLocation()
                                      : SourceLocation());
      continue;
    }
    const Decl *Owner = ownerOf(Root);
    if (Only && !Only(Owner))
      continue;
    // THE ONE PLACE where a root is dropped before anything is made of it
    // (CQuietRoots). The debug mode goes on, and checks that it gives nothing.
    const bool bQuiet = quiet(Root);
    if (bQuiet && !Exclusions)
      continue;
    auto differs = [&](const std::string &What) {
      const auto *Named = dyn_cast_or_null<NamedDecl>(Owner);
      BodyRootsDiffer.push_back(
          (Owner ? SM.getExpansionLoc(Owner->getLocation()).printToString(SM)
                 : std::string("?")) +
          " " + (Named ? Named->getQualifiedNameAsString() : "?") + " " + What);
    };
    llvm::SmallVector<EAnnotation, 4> RootWarns, Bodies;
    const llvm::ArrayRef<CRow> RootRows = rowsOf(Root, &RootWarns, &Bodies);
    if (RootRows.empty()) {
      if (Exclusions)
        Exclusions->add("selection", EExclusion::NoRuleHas,
                        Owner ? Owner->getLocation() : SourceLocation());
      continue;
    }
    for (const EAnnotation Key : Bodies)
      if (!llvm::is_contained(BodyRulesWithRoots, Key))
        BodyRulesWithRoots.push_back(Key);
    {
      const llvm::ArrayRef<CRow> Had = RootRows;
      const llvm::SmallVector<EAnnotation, 4> &Warns = RootWarns;
      const size_t nRefused = Lowering.RefusedAt.size();
      if (Root.Default) {
        // A default's root: solved (and verified) once, by the first use
        // that asks, or here.
        if (!Defaults->solutionOf(Root.Default) && Owner) {
          if (Lowering.RefusedAt.size() > nRefused) {
            Refusals.insert(Owner);
            if (!Warns.empty())
              Refused({Owner, Lowering.RefusedAt.back().At,
                       Lowering.RefusedAt.back().Use,
                       Lowering.RefusedAt.back().Reason, Warns});
          }
        }
        continue;
      }
      // THE ONE PLACE where a root's solve is skipped: one that can give
      // nothing (solveNeeded, SOLVER.md §9k), neither solved nor verified (its
      // rows judge nothing outside the solve either: a folded reference's
      // binding names its place), asked during its lowering once what the
      // question reads is final (CNeedQuestion): the rest of its lowering
      // isn't made either. The debug mode lowers, verifies and solves every
      // root and checks that one whose solve would be skipped gives nothing:
      // no finding, no capture credit, no default asked; and that the question
      // asked of the whole IR answers the same. It runs every rule; the check
      // is of the roots the run without it skips: by the rules the translation
      // unit declares something of, and of their findings.
      auto Declares = [&](EAnnotation Annotation) {
        return Declared &&
               llvm::is_contained(*Declared,
                                  ruleAnnotations(Annotation).front());
      };
      llvm::SmallVector<CRow, 16> Declaring;
      if (Exclusions)
        for (const CRow &Row : Had)
          if (Declares(Row.Annotation))
            Declaring.push_back(Row);
      const llvm::ArrayRef<CRow> Asked =
          Exclusions ? llvm::ArrayRef<CRow>(Declaring) : Had;
      auto Needed = [&](const CFunctionIR &Early, const llvm::BitVector &Kept) {
        return solveNeeded(Root, Early, Asked, &Kept);
      };
      CNeedQuestion Need;
      Need.Needed = Needed;
      Need.bSkipUnneeded = !Exclusions;
      Lowering.bCollectionFacts = collectionRows(Had);
      std::unique_ptr<CFunctionIR> IR =
          lowerRoot(Root, Context, Lowering, &Need);
      if (IR)
        bCoroutine = llvm::any_of(IR->Contexts, [](const CContextInfo &Each) {
          return Each.Kind == EContext::CoroutinePart;
        });
      if (!IR) {
        if (Lowering.RefusedAt.size() > nRefused) {
          if (bQuiet)
            differs(
                "(a root that nothing in is a rule's, by the early question, "
                "is refused)");
          if (Owner)
            Refusals.insert(Owner);
          if (!Warns.empty())
            Refused({Owner, Lowering.RefusedAt.back().At,
                     Lowering.RefusedAt.back().Use,
                     Lowering.RefusedAt.back().Reason, Warns});
        }
        continue;
      }
      // (A closure's root that binds a reference to what it captured and does
      // nothing else: the verification of the callable a parameter runs in
      // place judges the binding, so the root is one that can give something.)
      const bool bBindsCapture =
          IR->Kind == ERootKind::Lambda && !IR->Bindings.empty() &&
          llvm::any_of(Had, [](const CRow &Row) {
            return Row.Cell == ECell::Source &&
                   Row.Site == ESite::KeptParameter &&
                   Row.Annotation == EAnnotation::RunsGivenFunctionInPlace;
          });
      const bool bNeeded =
          bBindsCapture || (Exclusions || !Need.Answer
                                ? solveNeeded(Root, *IR, Asked)
                                : *Need.Answer);
      const CBodySolved Solved(*IR);
      if (Exclusions && Need.Answer && *Need.Answer != bNeeded)
        differs(
            "(a root whose solve's need, asked during its lowering, differs "
            "from the need of its whole IR)");
      if (!bNeeded && !Exclusions) {
        // (A root that can give nothing: analysed, by solveNeeded.)
        continue;
      }
      // Its findings are kept until it is known to be analysed: a default it
      // applies that isn't analysed (refused or failed; the solver counts each
      // use it couldn't apply) makes the root one that isn't, refused where it
      // applies that default (CONTRACTS.md §2.5.0 after the seventh audit).
      std::vector<CRowFinding> Found;
      CFlowSolver Solver(*IR, Context, Contracts, Defaults->of(*IR));
      const std::function<void()> Finish =
          verifyRows(Had, Solver, Context, Types,
                     scopedReport(Root,
                                  [&](const CRowFinding &Finding) {
                                    Found.push_back(Finding);
                                  }),
                     &Credits, &Defaults->of(*IR), LocalEntries);
      {
        const unsigned nAsked = Defaults->nAsked;
        std::optional<CCaptureCredits> Before;
        if (!bNeeded || bQuiet) {
          Before.emplace();
          Before->Static = Credits.Static;
          Before->Proven = Credits.Proven;
          Before->EntryOf = Credits.EntryOf;
          Before->InPlaceEntryOf = Credits.InPlaceEntryOf;
        }
        Solver.solve();
        Finish();
        if (Before) {
          auto SameEntries = [&] {
            if (Before->EntryOf.size() != Credits.EntryOf.size())
              return false;
            for (const auto &[Key, Each] : Credits.EntryOf) {
              const auto It = Before->EntryOf.find(Key);
              if (It == Before->EntryOf.end() || !(It->second == Each))
                return false;
            }
            return true;
          };
          auto SameInPlace = [&] {
            if (Before->InPlaceEntryOf.size() != Credits.InPlaceEntryOf.size())
              return false;
            for (const auto &[Key, Each] : Credits.InPlaceEntryOf) {
              const auto It = Before->InPlaceEntryOf.find(Key);
              if (It == Before->InPlaceEntryOf.end() ||
                  It->second.bAny != Each.bAny ||
                  It->second.Entries != Each.Entries)
                return false;
            }
            return true;
          };
          const char *Gave =
              llvm::any_of(Found,
                           [&](const CRowFinding &Finding) {
                             return Declares(Finding.Annotation);
                           })
                  ? "a finding"
              : Defaults->nAsked != nAsked ? "a default"
              : Solver.stats().DefaultsUnsolved ? "a default not analysed"
              : Before->Static != Credits.Static ||
                      Before->Proven != Credits.Proven || !SameEntries() ||
                      !SameInPlace()
                  ? "a capture credit"
                  : nullptr;
          if (Gave)
            differs(std::string("(a root whose solve is skipped gave ") + Gave +
                    ")");
        }
      }
      if (const CSolverStats &Stats = Solver.stats(); Stats.DefaultsUnsolved) {
        if (Owner)
          Refusals.insert(Owner);
        if (!Warns.empty())
          Refused({Owner,
                   !Stats.DefaultsUnsolvedAt.empty()
                       ? Stats.DefaultsUnsolvedAt.front()
                   : Owner ? Owner->getLocation()
                           : SourceLocation(),
                   SourceLocation(),
                   "a default argument or member initializer that isn't "
                   "analysed",
                   Warns});
        continue;
      }
      for (const CRowFinding &Finding : Found)
        Report(Finding);
    }
  }
  // Pointer formation is a NAMING rule (CONTRACTS.md §2.0.3, §2.5.0 after
  // the fifth audit): each reference the lowering's traversal finds to a
  // function with a parameter a row verifies, or to a data member a row
  // verifies, that isn't a direct call's callee or the binder's target.
  // Only a rule that has rows of what leaves by a naming (a view, a pointer
  // formation) names anything.
  if (llvm::none_of(Rows, [](const CRow &Row) {
        return Row.Cell == ECell::Leaving &&
               (Row.Site == ESite::MutableViewEscapes ||
                Row.Site == ESite::PointerFormation);
      })) {
    Credits.RootAsks = nullptr;
    Credits.EachAnnotated = nullptr;
    return;
  }
  namedReferences(
      Context, Roots, [&](const CNamedReference &Reference) {
    // A non-const view of an annotated slot formed in the initializer of an
    // object with static storage duration: a leaving, found by naming
    // (CONTRACTS.md §2.5.0 after the eighth audit; a constant initializer is
    // lowered to its value, which keeps nothing of what it names).
    if (Reference.Kind == CNamedReference::EKind::View) {
      for (const CRow &Row : Rows)
        if (Row.Cell == ECell::Leaving &&
            Row.Site == ESite::MutableViewEscapes &&
            carries(Reference.Named, Row.Annotation)) {
          CRowFinding Finding;
          Finding.Kind = CRowFinding::EKind::Unfollowed;
          Finding.Annotation = Row.Annotation;
          Finding.At = Reference.At;
          Finding.Anchor = Reference.Location;
          Finding.Declared = Reference.Named;
          Report(Finding);
          return;
        }
      return;
    }
    for (const CRow &Row : Rows) {
      if (Row.Cell != ECell::Leaving || Row.Site != ESite::PointerFormation)
        continue;
      CRowFinding Finding;
      Finding.Annotation = Row.Annotation;
      Finding.At = Reference.At;
      Finding.Anchor = Reference.Location;
      Finding.Declared = Reference.Named;
      if (Reference.Kind == CNamedReference::EKind::View)
        continue;
      // A pointer to a data member declared with the annotation, also one
      // whose annotation is a misuse (§4: it credits nothing, but the pointer
      // is reported; of DMibStaticStorage the same as `carries`).
      if (Reference.Kind == CNamedReference::EKind::DataMember) {
        if (!declaredWith(Reference.Named, Row.Annotation))
          continue;
        Finding.Kind = CRowFinding::EKind::PointerToMember;
        Report(Finding);
        return;
      }
      const auto *Function = dyn_cast<FunctionDecl>(Reference.Named);
      if (!Function)
        return;
      for (const ParmVarDecl *Parameter : Function->parameters())
        if (carries(Parameter, Row.Annotation)) {
          const auto *Method = dyn_cast<CXXMethodDecl>(Function);
          Finding.Kind =
              Reference.Kind == CNamedReference::EKind::Lambda ||
                      (Method && Method->getParent()->isLambda())
                  ? CRowFinding::EKind::PointerToLambda
                  : CRowFinding::EKind::PointerToFunction;
          Finding.Parameter = Parameter;
          Report(Finding);
          return;
        }
    }
  },
      Exclusions, Walks);
  Credits.RootAsks = nullptr;
  Credits.EachAnnotated = nullptr;
  Credits.RemovesFrom = nullptr;
}


} // namespace clang::tidy::malterlib::flow
