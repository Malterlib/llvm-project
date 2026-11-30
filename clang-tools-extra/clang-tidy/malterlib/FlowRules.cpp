//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "FlowRules.h"
#include "ActorAnnotations.h"
#include "CoroutineUtils.h"
#include "TypeSummary.h"
#include "clang/AST/DeclCXX.h"
#include "llvm/ADT/DenseSet.h"

namespace clang::tidy::malterlib::flow {

llvm::ArrayRef<CRow> staticStorageRows() {
  // CONTRACTS.md §2.5: (1) source, (2) sink at every site of §2.0.2, (3)
  // call, (4) leaving.
  static const CRow Rows[] = {
      {EAnnotation::StaticStorage, ECell::Source, ESite::Load},
      {EAnnotation::StaticStorage, ECell::Source, ESite::CallResult},
      {EAnnotation::StaticStorage, ECell::Source, ESite::AwaitResult},
      {EAnnotation::StaticStorage, ECell::Sink, ESite::Store},
      {EAnnotation::StaticStorage, ECell::Sink, ESite::Argument},
      {EAnnotation::StaticStorage, ECell::Sink, ESite::Return},
      {EAnnotation::StaticStorage, ECell::Sink, ESite::Coreturn},
      {EAnnotation::StaticStorage, ECell::Sink, ESite::BoundArgument},
      {EAnnotation::StaticStorage, ECell::Call, ESite::CallParameter},
      {EAnnotation::StaticStorage, ECell::Leaving, ESite::MutableViewEscapes},
      {EAnnotation::StaticStorage, ECell::Leaving, ESite::PointerFormation},
  };
  return Rows;
}

/// Whether \p Rows has a row of \p Cell at \p Site of \p Annotation.
static bool hasRow(llvm::ArrayRef<CRow> Rows, EAnnotation Annotation,
                   ECell Cell, ESite Site, const CRow **Found = nullptr) {
  for (const CRow &Row : Rows)
    if (Row.Annotation == Annotation && Row.Cell == Cell && Row.Site == Site) {
      if (Found)
        *Found = &Row;
      return true;
    }
  return false;
}

/// A coroutine's copy of a by-value parameter is the parameter: the frame
/// variable clang makes of it, named as it, in the coroutine. A parameter of
/// an inheriting constructor is the inherited constructor's.
static const Decl *declaredAs(const Decl *Declared) {
  if (const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(Declared))
    if (const auto *Constructor =
            dyn_cast<CXXConstructorDecl>(Parameter->getDeclContext());
        Constructor && Constructor->isInheritingConstructor())
      if (const CXXConstructorDecl *Inherited =
              Constructor->getInheritedConstructor().getConstructor();
          Inherited &&
          Parameter->getFunctionScopeIndex() < Inherited->getNumParams())
        return Inherited->getParamDecl(Parameter->getFunctionScopeIndex());
  const auto *Variable = dyn_cast_or_null<VarDecl>(Declared);
  if (!Variable || isa<ParmVarDecl>(Variable) || !Variable->isImplicit())
    return Declared;
  if (const auto *Function = dyn_cast<FunctionDecl>(Variable->getDeclContext()))
    for (const ParmVarDecl *Parameter : Function->parameters())
      if (Parameter->getName() == Variable->getName())
        return Parameter;
  return Declared;
}

bool carries(const Decl *Declared, EAnnotation Annotation) {
  Declared = declaredAs(Declared);
  if (!Declared)
    return false;
  switch (Annotation) {
  case EAnnotation::StaticStorage:
    return staticStorageOfDeclaration(Declared) &&
           !staticStorageMisuse(Declared);
  }
  return false;
}

bool CRowContracts::loadSource(const Decl *Declared, ESynthetic &Kind,
                               bool bMember) const {
  // A capture by copy of a closure that can't change it, made only with
  // what is static (of one by reference the address it holds names what it
  // refers to already): a lambda's member whose call operator is const, a
  // block's by-copy capture (a member named by its variable; a block can't
  // change its copies).
  if (const auto *Field = dyn_cast_or_null<FieldDecl>(Declared);
      Captures && Field && Field->getParent()->isLambda() &&
      !Field->getType()->isReferenceType()) {
    const auto *Closure = dyn_cast<CXXRecordDecl>(Field->getParent());
    const CXXMethodDecl *Operator =
        Closure ? Closure->getLambdaCallOperator() : nullptr;
    const auto It = Captures->Static.find(Field);
    if (Operator && Operator->isConst() && It != Captures->Static.end() &&
        It->second) {
      Kind = ESynthetic::Static;
      return true;
    }
  }
  if (const auto *Variable = dyn_cast_or_null<VarDecl>(Declared);
      Captures && Variable && bMember &&
      !Variable->getType()->isReferenceType())
    if (const auto It = Captures->Static.find(Variable);
        It != Captures->Static.end() && It->second) {
      Kind = ESynthetic::Static;
      return true;
    }
  for (const CRow &Row : Rows)
    if (Row.Cell == ECell::Source && Row.Site == ESite::Load &&
        !isa<FunctionDecl>(Declared) && carries(Declared, Row.Annotation)) {
      Kind = Row.Gives;
      return true;
    }
  return false;
}

bool CRowContracts::callSource(const FunctionDecl *Callee, bool bAwaited,
                               ESynthetic &Kind) const {
  for (const CRow &Row : Rows) {
    if (Row.Cell != ECell::Source ||
        Row.Site != (bAwaited ? ESite::AwaitResult : ESite::CallResult) ||
        !carries(Callee, Row.Annotation))
      continue;
    // An awaited coroutine gives what it returned only when its result is a
    // future (no `await_transform` body is read).
    if (bAwaited && !returnsMalterlibFuture(Callee))
      continue;
    Kind = Row.Gives;
    return true;
  }
  return false;
}

bool isStaticPlace(const CFlowSolver &Solver, unsigned Place) {
  // Up the path to the root: each step containment.
  unsigned At = Place;
  for (int Parent = Solver.parentOf(At); Parent >= 0;
       At = static_cast<unsigned>(Parent), Parent = Solver.parentOf(At)) {
    const CStep &Step = Solver.place(At).Path.back();
    switch (Step.Kind) {
    case EStep::Field:
      // A member that isn't a reference (what it refers to is reached by
      // leaving containment); of a wildcard member, any member.
      if (const auto *Field = dyn_cast_or_null<FieldDecl>(Step.Declaration);
          Field && Field->getType()->isReferenceType())
        return false;
      break;
    case EStep::Base:
    case EStep::Element:
      break;
    case EStep::Any:
      // Somewhere inside, or a pointer into it stepped by a number:
      // contained; somewhere reached through a pointer: not.
      if (Step.Index == 1)
        return false;
      break;
    case EStep::Deref:
      return false;
    }
  }
  const CPlace &Root = Solver.place(At);
  switch (Root.Root) {
  case ERoot::Global:
  case ERoot::StaticLiteral:
    return true;
  case ERoot::Synthetic:
    return static_cast<ESynthetic>(Root.Context) == ESynthetic::Static;
  case ERoot::ParamReferent:
    // What a reference parameter annotated so refers to.
    return carries(static_cast<const Decl *>(Root.Anchor),
                   EAnnotation::StaticStorage);
  case ERoot::Local:
  case ERoot::This:
  case ERoot::ThreadLocal:
  case ERoot::Temporary:
  case ERoot::Heap:
  case ERoot::Captured:
  case ERoot::ReturnSlot:
  case ERoot::Exception:
    return false;
  }
  return false;
}

bool isStaticOrNull(const CFlowSolver &Solver, const CValue &Value) {
  if (Value.Targets.empty())
    return false;
  for (const CTarget Target : Value.Targets)
    switch (Target.kind()) {
    case ETarget::Null:
      break;
    case ETarget::Place:
      if (!isStaticPlace(Solver, Target.id()))
        return false;
      break;
    case ETarget::Uninit:
    case ETarget::Function:
    case ETarget::Unknown:
      return false;
    }
  return true;
}

namespace {

/// The verification query of one root (verifyRows).
class CVerification {
public:
  CVerification(llvm::ArrayRef<CRow> Rows, CFlowSolver &Solver,
                ASTContext &Context, CTypeSummary *Types,
                std::function<void(const CRowFinding &)> Report,
                CCaptureCredits *Credits)
      : Rows(Rows), Solver(Solver), IR(Solver.ir()), Context(Context),
        Types(Types), Report(std::move(Report)), Credits(Credits) {
    for (unsigned Block = 0; Block < IR.Blocks.size(); ++Block)
      for (unsigned Index = 0; Index < IR.Blocks[Block].Instructions.size();
           ++Index) {
        const CInstruction &Each = IR.Blocks[Block].Instructions[Index];
        if (Each.Op == EOp::Default && Each.Result)
          Defaults.insert(Each.Result);
        if (Each.Op == EOp::MkClosure &&
            static_cast<EClosure>(Each.Kind) == EClosure::Leaves &&
            Each.Target.Kind == EOperand::Place)
          LeavingClosures.insert(Each.Target.Id);
        // The uses of each temporary, for the kept bound calls.
        for (unsigned iOperand = 0; iOperand < Each.Operands.size();
             ++iOperand)
          if (const COperand &Operand = Each.Operands[iOperand];
              Operand.Kind == EOperand::Place ||
              Operand.Kind == EOperand::Address ||
              Operand.Kind == EOperand::Object)
            Uses[Operand.Id].push_back({Block, Index, iOperand});
      }
    // Of each temporary, how often the IR writes it (a store, a construction
    // or a call's result object into it), and whether its address goes
    // anywhere but a call (a reference bound to it, a capture).
    for (const CBlock &Made : IR.Blocks)
      for (const CInstruction &Each : Made.Instructions) {
        if ((Each.Op == EOp::Store || Each.Op == EOp::Construct ||
             Each.Op == EOp::Call) &&
            Each.Target.Kind == EOperand::Place)
          ++TemporaryWrites[Each.Target.Id];
        if (Each.Op != EOp::Call && Each.Op != EOp::Construct)
          for (const COperand &Operand : Each.Operands)
            if (Operand.Kind == EOperand::Address)
              TemporaryAddressKept.insert(Operand.Id);
      }
    // A default given to a reference parameter is given as its address.
    for (bool bMore = true; bMore;) {
      bMore = false;
      for (const CBlock &Made : IR.Blocks)
        for (const CInstruction &Each : Made.Instructions)
          if (Each.Op == EOp::Addr && Each.Result &&
              Each.Target.Kind == EOperand::Register &&
              Defaults.contains(Each.Target.Id))
            bMore |= Defaults.insert(Each.Result).second;
    }
  }

  void visit(unsigned Block, unsigned Index, CState &S);

private:
  /// The sink rows' annotation \p Declared carries, if any, at \p Site.
  bool sinkOf(const Decl *Declared, ESite Site, EAnnotation &Annotation) const;
  /// Proves \p Value for the row of \p Annotation; reports a failure.
  void prove(EAnnotation Annotation, const CValue &Value,
             const CInstruction &Instruction, unsigned iOperand,
             const NamedDecl *Declared);
  void report(CRowFinding::EKind Kind, const CInstruction &Instruction,
              unsigned iOperand, const NamedDecl *Declared);
  /// The declaration a place of the solver names (declarationNamed).
  const Decl *declarationOf(unsigned Place) const {
    return declarationNamed(Solver.place(Place));
  }
  /// The declarations an operand names by its last step (the solver's
  /// namedDeclarations): what every row is keyed by.
  llvm::SmallVector<const Decl *, 2> named(const COperand &Operand) const {
    llvm::SmallVector<const Decl *, 2> Out;
    Solver.namedDeclarations(Operand, Out);
    llvm::erase(Out, nullptr);
    return Out;
  }
  /// As named, with what names nothing kept (null): what a load is given.
  llvm::SmallVector<const Decl *, 2> namedAll(const COperand &Operand) const {
    llvm::SmallVector<const Decl *, 2> Out;
    Solver.namedDeclarations(Operand, Out);
    return Out;
  }
  void store(const CInstruction &Instruction, CState &S);
  /// A copy of a whole object from \p Source (operand \p iOperand): each
  /// annotated member of the object (by-value members and bases included)
  /// is given the same member's value, proven by construction only when the
  /// object read has its value (hasItsValue: CONTRACTS.md §2.5.0, U3).
  void copied(const CInstruction &Instruction, CState &S, unsigned iOperand);
  void annotatedMembers(QualType Type,
                        llvm::SmallVectorImpl<const FieldDecl *> &Out,
                        llvm::DenseSet<const Decl *> &Seen) const;
  /// THE read of an object handed out (CONTRACTS.md §2.5.0, after the third
  /// audit): a reference or pointer to an object, or `this`, bound to a
  /// by-reference or pointer parameter (operand \p iOperand) or captured by
  /// a closure that isn't spliced, \p Given its value. Of each object it
  /// designates, the object itself if it is annotated, and each annotated
  /// member of it (by-value members and bases included) that doesn't have
  /// its value (hasItsValue) is reported Unproven, read before it has it.
  void handedOut(const CInstruction &Instruction, CState &S, unsigned iOperand,
                 const CValue &Given);
  void partsWithoutValue(QualType Type, unsigned Object,
                         llvm::SmallVectorImpl<CStep> &Path,
                         const CInstruction &Instruction, CState &S,
                         unsigned iOperand);
  /// The closures that leave (not spliced): their places, which their
  /// captures are stored into.
  llvm::DenseSet<unsigned> LeavingClosures;
  void call(const CInstruction &Instruction, CState &S);
  void ret(const CInstruction &Instruction, CState &S);

  llvm::ArrayRef<CRow> Rows;
  CFlowSolver &Solver;
  const CFunctionIR &IR;
  ASTContext &Context;
  CTypeSummary *Types;
  std::function<void(const CRowFinding &)> Report;
  CCaptureCredits *Credits;
  /// Whether an object of \p Holder holds or can refer to one of \p Held.
  bool holds(QualType Holder, QualType Held) const {
    // A future holds what the call gives, never the call.
    return !Holder.isNull() && !Held.isNull() && Types &&
           !isMalterlibFutureType(Holder) && Types->canHold(Holder, Held);
  }
  /// Whether the result object of the root was made by a call of a function
  /// annotated alike on its result (a future returned from one, r336).
  bool bReturnSlotFromSource = false;
  /// Each finding once: the instruction's site, the operand, the
  /// declaration.
  llvm::DenseSet<std::tuple<unsigned, unsigned, unsigned, const void *>> Done;
  unsigned CurrentBlock = 0;
  unsigned CurrentIndex = 0;
  /// The registers a `default` defines, and the addresses taken of them.
  llvm::DenseSet<unsigned> Defaults;
  /// The value each temporary was initialized with, where it is made: what
  /// a prvalue given to the binder is (it is judged as an argument of a
  /// direct call of the target, §2.0.4).
  llvm::DenseMap<unsigned, CValue> TemporaryInit;
  /// Of each place, how often the IR writes it; the places whose address
  /// goes elsewhere than to a call. A temporary is judged by the value it was
  /// made with only when it is written once and its address goes only to
  /// calls (made for the call; one lifetime-extended and changed through a
  /// reference isn't).
  llvm::DenseMap<unsigned, unsigned> TemporaryWrites;
  llvm::DenseSet<unsigned> TemporaryAddressKept;
  /// Of each place an operand names, where: block, instruction, operand.
  struct CUse {
    unsigned Block, Index, Operand;
  };
  llvm::DenseMap<unsigned, llvm::SmallVector<CUse, 2>> Uses;
  /// Whether the bound call whose result object is \p Object is kept beyond
  /// its full expression (CONTRACTS.md §2.0.4), by the uses of a temporary
  /// in the IR: the object of a call of its own class (followed into what
  /// that gives), the operand of a `co_await` (`await_transform`, `operator
  /// co_await`), an argument of a free function and an end keep nothing;
  /// anything else (a copy into another object, an argument of a member
  /// function of another object or of a constructor) keeps it.
  bool kept(const COperand &Object, llvm::DenseSet<unsigned> &Seen) const;
  void bound(const CInstruction &Instruction, const CBoundCall &Bound,
             CState &S);
  void formed(const CInstruction &Instruction);
  /// Of each function with an annotated parameter, where this root forms a
  /// pointer to it, and whether its value reached a use that isn't the
  /// binder's target slot (§2.0.3: then every formation of it is reported).
  struct CFormation {
    unsigned Block, Index;
    const CInstruction *Instruction;
  };
  llvm::DenseMap<const FunctionDecl *, llvm::SmallVector<CFormation, 1>>
      Formations;
  llvm::DenseSet<const FunctionDecl *> Escaped;
  /// The parameter of \p Function a formation is reported for, if any.
  const ParmVarDecl *verifiedParameter(const FunctionDecl *Function) const;
  void reportFormation(const FunctionDecl *Function,
                       const CFormation &Formation);
  /// THE use of function values (§2.0.3, by the value): every function
  /// value operand \p Instruction uses, directly or held in a frame object
  /// it names, that isn't followed on (a register, a frame object stored
  /// into) nor the binder's target slot, escapes.
  void functionUses(const CInstruction &Instruction, CState &S);
  /// The functions the value of \p Operand holds, or a frame object it
  /// names holds.
  llvm::SmallVector<const FunctionDecl *, 2>
  functionsOf(const COperand &Operand, CState &S);

  /// The leaving rows: a non-const view of an annotated slot given to a
  /// call that may change it or keep it, returned, or stored where it isn't
  /// followed (memory, an OPEN cell).
  /// A view \p Given, of the operand that names \p Named, used by \p
  /// Instruction: of each annotated slot it shows that it can change (its
  /// places' own declarations; what the operand names), reported
  /// Unfollowed unless \p bFollowed and it still shows that slot as a place
  /// (CONTRACTS.md §2.5.0: followed only while it is an exact place).
  void leavingValue(const CValue &Given, llvm::ArrayRef<const Decl *> Named,
                    const CInstruction &Instruction, unsigned iOperand,
                    bool bFollowed = false);

public:
  /// THE leaving row: the solver's event of an operand its table says
  /// LEAVES (setLeaveVisitor) with what the operand carries; with \p
  /// bFollowed, of a value followed into a cell, which keeps only the slots
  /// it shows as places.
  void leavesAt(unsigned Block, unsigned Index, unsigned iOperand, CState &S,
                const CValue &Own, const CValue &Carried, bool bFollowed);
};

} // namespace

bool CVerification::sinkOf(const Decl *Declared, ESite Site,
                           EAnnotation &Annotation) const {
  for (const CRow &Row : Rows)
    if (Row.Cell == ECell::Sink && Row.Site == Site && Declared &&
        carries(Declared, Row.Annotation)) {
      Annotation = Row.Annotation;
      return true;
    }
  return false;
}

void CVerification::report(CRowFinding::EKind Kind,
                           const CInstruction &Instruction, unsigned iOperand,
                           const NamedDecl *Declared) {
  // Of a coroutine's copy of a parameter, the parameter.
  Declared = dyn_cast_or_null<NamedDecl>(declaredAs(Declared));
  if (!Done.insert({CurrentBlock, CurrentIndex, iOperand, Declared}).second)
    return;
  CRowFinding Finding;
  Finding.Kind = Kind;
  Finding.At = iOperand < Instruction.OperandSources.size()
                   ? static_cast<const void *>(
                         Instruction.OperandSources[iOperand])
                   : nullptr;
  Finding.Anchor = Instruction.Anchor;
  Finding.Declared = Declared;
  Report(Finding);
}

void CVerification::prove(EAnnotation Annotation, const CValue &Value,
                          const CInstruction &Instruction, unsigned iOperand,
                          const NamedDecl *Declared) {
  bool bProven = false;
  for (const CRow &Row : Rows)
    if (Row.Annotation == Annotation && Row.Cell == ECell::Sink)
      switch (Row.Proof) {
      case EProof::StaticOrNull:
        bProven = isStaticOrNull(Solver, Value);
        break;
      }
  if (!bProven)
    report(CRowFinding::EKind::Unproven, Instruction, iOperand, Declared);
}

void CVerification::store(const CInstruction &Instruction, CState &S) {
  if (Instruction.Operands.empty())
    return;
  // A copy of a whole object gives each annotated member the value of the
  // same member, annotated alike.
  if (Instruction.Operands[0].Kind == EOperand::Object) {
    copied(Instruction, S, 0);
    return;
  }
  // A temporary made: what it is made with.
  if (Instruction.Target.Kind == EOperand::Place &&
      static_cast<EStore>(Instruction.Kind) == EStore::Init &&
      Solver.place(Instruction.Target.Id).Root == ERoot::Temporary &&
      Solver.place(Instruction.Target.Id).Path.empty())
    TemporaryInit[Instruction.Target.Id] =
        Solver.valueOf(S, Instruction.Operands[0]);
  const CValue Destination = Solver.valueOf(S, Instruction.Target);
  // The sinks: the declarations the destination operand names, whatever
  // the object is (CONTRACTS.md §2.5.0), and those of the places a followed
  // view of a slot shows.
  llvm::SmallVector<const Decl *, 2> Sinks = named(Instruction.Target);
  for (const CTarget Target : Destination.Targets) {
    if (Target.kind() != ETarget::Place)
      continue;
    // A capture by a closure that leaves hands out what it is given.
    if (const int Closure = Solver.parentOf(Target.id());
        Closure >= 0 && LeavingClosures.contains(Closure))
      handedOut(Instruction, S, 0, Solver.valueOf(S, Instruction.Operands[0]));
    const Decl *Declared = declarationOf(Target.id());
    if (Declared && !llvm::is_contained(Sinks, Declared))
      Sinks.push_back(Declared);
    // A capture: a member of a closure (a lambda's field; a block's member,
    // named by the variable it copies).
    const CPlace &Stored = Solver.place(Target.id());
    const bool bCapture =
        (isa_and_nonnull<FieldDecl>(Declared) &&
         cast<FieldDecl>(Declared)->getParent()->isLambda()) ||
        (isa_and_nonnull<VarDecl>(Declared) && !Stored.Path.empty() &&
         Stored.Path.back().Kind == EStep::Field);
    if (Credits && bCapture) {
      const bool bStatic =
          isStaticOrNull(Solver, Solver.valueOf(S, Instruction.Operands[0]));
      const auto [It, bNew] = Credits->Static.try_emplace(Declared, bStatic);
      if (!bNew)
        It->second = It->second && bStatic;
    }
  }
  for (const Decl *Declared : Sinks) {
    EAnnotation Annotation;
    if (!sinkOf(Declared, ESite::Store, Annotation))
      continue;
    prove(Annotation, Solver.valueOf(S, Instruction.Operands[0]), Instruction,
          0, dyn_cast<NamedDecl>(Declared));
  }
}

void CVerification::annotatedMembers(
    QualType Type, llvm::SmallVectorImpl<const FieldDecl *> &Out,
    llvm::DenseSet<const Decl *> &Seen) const {
  if (Type.isNull())
    return;
  const auto *Class = Type.getNonReferenceType()
                          ->getBaseElementTypeUnsafe()
                          ->getAsCXXRecordDecl();
  if (!Class || !Class->hasDefinition() || !Seen.insert(Class).second)
    return;
  Class = Class->getDefinition();
  for (const CXXBaseSpecifier &Base : Class->bases())
    annotatedMembers(Base.getType(), Out, Seen);
  for (const FieldDecl *Field : Class->fields()) {
    EAnnotation Annotation;
    if (sinkOf(Field, ESite::Store, Annotation))
      Out.push_back(Field);
    else if (!Field->getType()->isReferenceType())
      annotatedMembers(Field->getType(), Out, Seen);
  }
}

void CVerification::handedOut(const CInstruction &Instruction, CState &S,
                              unsigned iOperand, const CValue &Given) {
  for (const CTarget Target : Given.Targets) {
    if (Target.kind() != ETarget::Place || Solver.hasItsValue(S, Target.id()))
      continue;
    EAnnotation Annotation;
    if (const Decl *Own = declarationOf(Target.id());
        Own && sinkOf(Own, ESite::Store, Annotation))
      report(CRowFinding::EKind::Unproven, Instruction, iOperand,
             dyn_cast<NamedDecl>(Own));
    llvm::SmallVector<CStep, 4> Path;
    partsWithoutValue(Solver.placeType(Target.id()), Target.id(), Path,
                      Instruction, S, iOperand);
  }
}

void CVerification::partsWithoutValue(QualType Type, unsigned Object,
                                      llvm::SmallVectorImpl<CStep> &Path,
                                      const CInstruction &Instruction,
                                      CState &S, unsigned iOperand) {
  if (Type.isNull())
    return;
  const auto *Class = Type.getNonReferenceType()->getAsCXXRecordDecl();
  if (!Class || !Class->hasDefinition())
    return;
  Class = Class->getDefinition();
  // A member of a base is named on the object (LOWERING.md §1, N6).
  for (const CXXBaseSpecifier &Base : Class->bases())
    partsWithoutValue(Base.getType(), Object, Path, Instruction, S, iOperand);
  for (const FieldDecl *Field : Class->fields()) {
    if (Field->getType()->isReferenceType())
      continue;
    Path.push_back({EStep::Field, Field, -1});
    const unsigned Member = Solver.stepped(Object, Path);
    if (!Solver.hasItsValue(S, Member)) {
      EAnnotation Annotation;
      if (sinkOf(Field, ESite::Store, Annotation))
        report(CRowFinding::EKind::Unproven, Instruction, iOperand, Field);
      else if (Field->getType()->isArrayType()) {
        // An array not made yet: every annotated member of its elements.
        llvm::SmallVector<const FieldDecl *, 4> Members;
        llvm::DenseSet<const Decl *> Seen;
        annotatedMembers(Field->getType(), Members, Seen);
        for (const FieldDecl *Each : Members)
          report(CRowFinding::EKind::Unproven, Instruction, iOperand, Each);
      } else
        partsWithoutValue(Field->getType(), Object, Path, Instruction, S,
                          iOperand);
    }
    Path.pop_back();
  }
}

void CVerification::copied(const CInstruction &Instruction, CState &S,
                           unsigned iOperand) {
  if (iOperand >= Instruction.Operands.size())
    return;
  const CValue Source = Solver.valueOf(S, Instruction.Operands[iOperand]);
  QualType Type;
  bool bWithout = false;
  for (const CTarget Target : Source.Targets)
    if (Target.kind() == ETarget::Place) {
      if (Type.isNull())
        Type = Solver.placeType(Target.id());
      bWithout |= !Solver.hasItsValue(S, Target.id());
    }
  if (!bWithout)
    return;
  llvm::SmallVector<const FieldDecl *, 4> Members;
  llvm::DenseSet<const Decl *> Seen;
  annotatedMembers(Type, Members, Seen);
  for (const FieldDecl *Member : Members)
    report(CRowFinding::EKind::Unproven, Instruction, iOperand, Member);
}

bool CVerification::kept(const COperand &Object,
                         llvm::DenseSet<unsigned> &Seen) const {
  if (Object.Kind != EOperand::Place)
    return Object.Kind != EOperand::None;
  const CPlace &Made = Solver.place(Object.Id);
  if (Made.Root != ERoot::Temporary || !Made.Path.empty())
    return true;
  if (!Seen.insert(Object.Id).second)
    return false;
  const auto It = Uses.find(Object.Id);
  if (It == Uses.end())
    return false;
  const auto *Class = Made.Type.isNull()
                          ? nullptr
                          : Made.Type->getAsCXXRecordDecl();
  for (const CUse &Use : It->second) {
    const CInstruction &User = IR.Blocks[Use.Block].Instructions[Use.Index];
    switch (User.Op) {
    case EOp::Call: {
      const auto *Callee = dyn_cast_or_null<FunctionDecl>(User.Declaration);
      const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
      // A call of its own: what it gives is judged in turn when it holds
      // or can refer to the bound call; a future or anything else runs or
      // takes it.
      if (Use.Operand == 0 && Method && !Method->isStatic() && Class &&
          (Method->getParent()->getCanonicalDecl() ==
               Class->getCanonicalDecl() ||
           Class->isDerivedFrom(Method->getParent()))) {
        if (holds(Method->getReturnType(), Made.Type) &&
            kept(User.Target, Seen))
          return true;
        continue;
      }
      // The operand of a `co_await`.
      if (Callee && (Callee->getOverloadedOperator() == OO_Coawait ||
                     (Callee->getIdentifier() &&
                      Callee->getName() == "await_transform")))
        continue;
      // An argument of a free function keeps nothing (a stated limit); of a
      // member function, what keeps it is what holds it after the call: the
      // object, when its type holds or can refer to it and the object is
      // kept itself (a temporary of the same full expression isn't), and
      // what the call gives, followed as the object's own call is (`+` of
      // two bound calls gives a pack holding both).
      if (!Method || Method->isStatic())
        continue;
      if (holds(Context.getCanonicalTagType(Method->getParent()), Made.Type) &&
          (User.Operands.empty() ||
           kept(User.Operands[0].Kind == EOperand::Address ||
                        User.Operands[0].Kind == EOperand::Object
                    ? COperand{EOperand::Place, User.Operands[0].Id}
                    : User.Operands[0],
                Seen)))
        return true;
      if (holds(Method->getReturnType(), Made.Type) && kept(User.Target, Seen))
        return true;
      continue;
    }
    case EOp::Construct:
    case EOp::Store: {
      if (User.Target.Kind == EOperand::Place &&
          User.Target.Id == Object.Id)
        continue;
      // An object under construction that holds or can refer to it.
      const auto *Constructor =
          dyn_cast_or_null<CXXConstructorDecl>(User.Declaration);
      if (User.Op == EOp::Construct &&
          (!Constructor ||
           holds(Context.getCanonicalTagType(Constructor->getParent()),
                 Made.Type)) &&
          kept(User.Target, Seen))
        return true;
      if (User.Op == EOp::Store)
        return true;
      continue;
    }
    default:
      continue;
    }
  }
  return false;
}

void CVerification::bound(const CInstruction &Instruction,
                          const CBoundCall &Bound, CState &S) {
  llvm::DenseSet<unsigned> Seen;
  const bool bKept = !Bound.bCopies && kept(Instruction.Target, Seen);
  const auto *Method = dyn_cast<CXXMethodDecl>(Bound.Target);
  const unsigned Skip =
      Method && Method->isExplicitObjectMemberFunction() ? 1 : 0;
  for (unsigned iParameter = Skip; iParameter < Bound.Target->getNumParams();
       ++iParameter) {
    const unsigned iOperand = Bound.FirstOperand + iParameter - Skip;
    if (iOperand >= Instruction.Operands.size())
      break;
    const ParmVarDecl *Parameter = Bound.Target->getParamDecl(iParameter);
    EAnnotation Annotation;
    if (!sinkOf(Parameter, ESite::BoundArgument, Annotation))
      continue;
    // The binder takes each argument by reference: the operand is what the
    // argument designates.
    const CValue Given = Solver.valueOf(S, Instruction.Operands[iOperand]);
    if (bKept) {
      // Kept by reference: only an lvalue naming a declaration annotated
      // alike (its value can't change before the call runs).
      const bool bNamed =
          Given.Targets.size() == 1 &&
          Given.Targets[0].kind() == ETarget::Place &&
          declarationOf(Given.Targets[0].id()) &&
          carries(declarationOf(Given.Targets[0].id()), Annotation);
      if (!bNamed)
        report(CRowFinding::EKind::Unproven, Instruction, iOperand, Parameter);
      continue;
    }
    // A prvalue: the value its temporary was made with; an array: what it
    // decays to at the member function's parameter.
    CValue Value;
    const bool bArray =
        Given.Targets.size() == 1 &&
        Given.Targets[0].kind() == ETarget::Place &&
        !Solver.placeType(Given.Targets[0].id()).isNull() &&
        Solver.placeType(Given.Targets[0].id())
            ->getUnqualifiedDesugaredType()
            ->isArrayType();
    if (Parameter->getType()->isReferenceType() || bArray)
      Value = Given;
    else if (const auto It =
                 Given.Targets.size() == 1 &&
                         Given.Targets[0].kind() == ETarget::Place &&
                         TemporaryWrites.lookup(Given.Targets[0].id()) == 1 &&
                         !TemporaryAddressKept.contains(Given.Targets[0].id())
                     ? TemporaryInit.find(Given.Targets[0].id())
                     : TemporaryInit.end();
             It != TemporaryInit.end())
      Value = It->second;
    else
      Value = Solver.load(S, Given, namedAll(Instruction.Operands[iOperand]));
    prove(Annotation, Value, Instruction, iOperand, Parameter);
  }
}

void CVerification::formed(const CInstruction &Instruction) {
  const auto *Declared = dyn_cast_or_null<NamedDecl>(Instruction.Declaration);
  if (!Declared)
    return;
  auto Leaves = [&](const Decl *Each, EAnnotation &Annotation) {
    for (const CRow &Row : Rows)
      if (Row.Cell == ECell::Leaving && Row.Site == ESite::PointerFormation &&
          carries(Each, Row.Annotation)) {
        Annotation = Row.Annotation;
        return true;
      }
    return false;
  };
  EAnnotation Annotation;
  CRowFinding Finding;
  Finding.At = Instruction.Source;
  Finding.Anchor = Instruction.Anchor;
  Finding.Declared = Declared;
  if (isa<FieldDecl>(Declared)) {
    if (!Leaves(Declared, Annotation))
      return;
    Finding.Kind = CRowFinding::EKind::PointerToMember;
  } else if (const auto *Function = dyn_cast<FunctionDecl>(Declared)) {
    // Reported when its value escapes (functionUses), at every formation.
    if (!verifiedParameter(Function))
      return;
    const CFormation Formation{CurrentBlock, CurrentIndex, &Instruction};
    Formations[Function].push_back(Formation);
    if (Escaped.contains(Function))
      reportFormation(Function, Formation);
    return;
  } else
    return;
  if (!Done.insert({CurrentBlock, CurrentIndex, 0u, Declared}).second)
    return;
  Report(Finding);
}

const ParmVarDecl *
CVerification::verifiedParameter(const FunctionDecl *Function) const {
  for (const ParmVarDecl *Parameter : Function->parameters())
    for (const CRow &Row : Rows)
      if (Row.Cell == ECell::Leaving && Row.Site == ESite::PointerFormation &&
          carries(Parameter, Row.Annotation))
        return Parameter;
  return nullptr;
}

void CVerification::reportFormation(const FunctionDecl *Function,
                                    const CFormation &Formation) {
  if (!Done.insert({Formation.Block, Formation.Index, 0u, Function}).second)
    return;
  CRowFinding Finding;
  Finding.Kind = CRowFinding::EKind::PointerToFunction;
  Finding.At = Formation.Instruction->Source;
  Finding.Anchor = Formation.Instruction->Anchor;
  Finding.Declared = Function;
  Finding.Parameter = verifiedParameter(Function);
  Report(Finding);
}

llvm::SmallVector<const FunctionDecl *, 2>
CVerification::functionsOf(const COperand &Operand, CState &S) {
  llvm::SmallVector<const FunctionDecl *, 2> Out;
  if (!Operand)
    return Out;
  const CValue Given = Solver.valueOf(S, Operand);
  // What it is, and what the frame objects it names hold.
  CValue Functions = Given;
  CValue Held;
  for (const CTarget Each : Given.Targets)
    if (Each.kind() == ETarget::Place &&
        (Solver.place(Each.id()).Root == ERoot::Local ||
         Solver.place(Each.id()).Root == ERoot::Temporary))
      Held.add(Each);
  if (!Held.Targets.empty())
    Functions.join(Solver.load(S, Held));
  for (const CTarget Each : Functions.Targets)
    if (Each.kind() == ETarget::Function)
      if (const FunctionDecl *Function = Solver.functionOf(Each);
          Function && !llvm::is_contained(Out, Function))
        Out.push_back(Function);
  return Out;
}

void CVerification::functionUses(const CInstruction &Instruction, CState &S) {
  auto Use = [&](const COperand &Operand, const FunctionDecl *Target) {
    for (const FunctionDecl *Function : functionsOf(Operand, S)) {
      if (Function == Target || !verifiedParameter(Function) ||
          !Escaped.insert(Function).second)
        continue;
      for (const CFormation &Formation : Formations.lookup(Function))
        reportFormation(Function, Formation);
    }
  };
  switch (Instruction.Op) {
  case EOp::Call:
  case EOp::Construct: {
    // The binder's target slot runs the function it is given.
    const std::optional<CBoundCall> Bound = boundCallOf(Instruction);
    for (unsigned iOperand = 0; iOperand < Instruction.Operands.size();
         ++iOperand)
      Use(Instruction.Operands[iOperand],
          Bound && iOperand + 1 == Bound->FirstOperand ? Bound->Target
                                                       : nullptr);
    // A call through it.
    Use(Instruction.Callee, nullptr);
    break;
  }
  case EOp::Store: {
    // Into a frame object it is followed; into memory it escapes.
    const CValue Destination = Solver.valueOf(S, Instruction.Target);
    const bool bFrame =
        !Destination.Targets.empty() &&
        llvm::all_of(Destination.Targets, [&](CTarget Target) {
          if (Target.kind() != ETarget::Place)
            return false;
          const CPlace &Place = Solver.place(Target.id());
          return (Place.Root == ERoot::Local ||
                  Place.Root == ERoot::Temporary) &&
                 llvm::none_of(Place.Path, [](const CStep &Step) {
                   return Step.Kind == EStep::Deref || Step.Kind == EStep::Any;
                 });
        });
    if (!bFrame)
      for (const COperand &Operand : Instruction.Operands)
        Use(Operand, nullptr);
    break;
  }
  case EOp::Ret:
  case EOp::RampRet:
  case EOp::Coret:
  case EOp::Unknown:
    for (const COperand &Operand : Instruction.Operands)
      Use(Operand, nullptr);
    break;
  default:
    break;
  }
}

void CVerification::call(const CInstruction &Instruction, CState &S) {
  const auto *Callee = dyn_cast_or_null<FunctionDecl>(Instruction.Declaration);
  if (!Callee)
    return;
  // The root's result object made by a call of a function annotated alike.
  if (Instruction.Target.Kind == EOperand::Place &&
      Solver.place(Instruction.Target.Id).Root == ERoot::ReturnSlot &&
      Solver.place(Instruction.Target.Id).Path.empty())
    if (const auto *Function = dyn_cast_or_null<FunctionDecl>(IR.Owner)) {
      EAnnotation Annotation;
      bReturnSlotFromSource =
          bReturnSlotFromSource ||
          (sinkOf(Function, ESite::Return, Annotation) &&
           carries(Callee, Annotation));
    }
  // A lambda converted to a function pointer, through which its call
  // operator can be called with what isn't verified (§2.0.3).
  if (const auto *Conversion = dyn_cast<CXXConversionDecl>(Callee);
      Conversion && Conversion->getParent()->isLambda())
    if (const CXXMethodDecl *Operator =
            Conversion->getParent()->getLambdaCallOperator())
      for (const ParmVarDecl *Parameter : Operator->parameters()) {
        EAnnotation Annotation;
        bool bLeaves = false;
        for (const CRow &Row : Rows)
          bLeaves |= Row.Cell == ECell::Leaving &&
                     Row.Site == ESite::PointerFormation &&
                     carries(Parameter, Row.Annotation);
        if (!bLeaves || !Done.insert({CurrentBlock, CurrentIndex, 0u, Operator})
                             .second)
          continue;
        (void)Annotation;
        CRowFinding Finding;
        Finding.Kind = CRowFinding::EKind::PointerToLambda;
        Finding.At = Instruction.Source;
        Finding.Anchor = Instruction.Anchor;
        Finding.Declared = Operator;
        Finding.Parameter = Parameter;
        Report(Finding);
        break;
      }
  // A copy or move of a whole object (a constructor or an assignment of its
  // class): its source is read.
  if (const auto *Method = dyn_cast<CXXMethodDecl>(Callee))
    if (const auto *Constructor = dyn_cast<CXXConstructorDecl>(Method);
        (Constructor && Constructor->isCopyOrMoveConstructor() &&
         Instruction.Op == EOp::Construct) ||
        ((Method->isCopyAssignmentOperator() ||
          Method->isMoveAssignmentOperator()) &&
         Instruction.Op == EOp::Call))
      copied(Instruction, S, Instruction.Op == EOp::Construct ? 0 : 1);
  // An actor call the binder models: its arguments are the member
  // function's.
  if (const std::optional<CBoundCall> Bound = boundCallOf(Instruction)) {
    bound(Instruction, *Bound, S);
    return;
  }
  // The operands are the arguments in parameter order, the object first of
  // a member function with an implicit object (LOWERING.md §3).
  const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
  const unsigned Offset =
      Instruction.Op == EOp::Call && Method &&
              Method->isImplicitObjectMemberFunction() &&
              !isa<CXXConstructorDecl>(Method)
          ? 1
          : 0;
  // A `co_return`'s promise call: its argument is the coroutine's result.
  if (Instruction.bCoreturn) {
    const auto *Coroutine = dyn_cast_or_null<FunctionDecl>(IR.Owner);
    EAnnotation Annotation;
    if (!Coroutine || Instruction.Operands.size() < 2 ||
        !sinkOf(Coroutine, ESite::Coreturn, Annotation))
      return;
    CValue Value = Solver.valueOf(S, Instruction.Operands[1]);
    // `return_value(T &&)`: the value is what the reference designates.
    if (Callee->getNumParams() == 1 &&
        Callee->getParamDecl(0)->getType()->isReferenceType() &&
        !Callee->getParamDecl(0)
             ->getType()
             .getNonReferenceType()
             ->isRecordType())
      Value = Solver.load(S, Value, namedAll(Instruction.Operands[1]));
    prove(Annotation, Value, Instruction, 1, Coroutine);
    return;
  }
  for (unsigned iOperand = Offset; iOperand < Instruction.Operands.size();
       ++iOperand) {
    const unsigned iParameter = iOperand - Offset;
    if (iParameter >= Callee->getNumParams())
      break;
    const ParmVarDecl *Parameter = Callee->getParamDecl(iParameter);
    const COperand &Operand = Instruction.Operands[iOperand];
    // A default argument is judged where it is written (its own root).
    if (Operand.Kind == EOperand::Register && Defaults.contains(Operand.Id))
      continue;
    // An object bound by reference or through a pointer is handed out.
    if (Parameter->getType()->isReferenceType() ||
        Parameter->getType()->isPointerType())
      handedOut(Instruction, S, iOperand, Solver.valueOf(S, Operand));
    EAnnotation Annotation;
    if (!sinkOf(Parameter, ESite::Argument, Annotation))
      continue;
    prove(Annotation, Solver.valueOf(S, Operand), Instruction, iOperand,
          Parameter);
  }
}

void CVerification::leavingValue(const CValue &Given,
                                 llvm::ArrayRef<const Decl *> Named,
                                 const CInstruction &Instruction,
                                 unsigned iOperand, bool bFollowed) {
  // The slots it shows and can change: each Mut place's own declaration;
  // what the operand names, when the view can change what it shows.
  llvm::SmallVector<const Decl *, 2> Slots;
  bool bMut = false;
  for (const CTarget Target : Given.Targets) {
    if (!Target.mut() || (Target.kind() != ETarget::Place &&
                          Target.kind() != ETarget::Unknown))
      continue;
    bMut = true;
    if (Target.kind() != ETarget::Place)
      continue;
    if (const Decl *Declared = declarationOf(Target.id());
        Declared && !llvm::is_contained(Slots, Declared))
      Slots.push_back(Declared);
  }
  if (bMut)
    for (const Decl *Declared : Named)
      if (!llvm::is_contained(Slots, Declared))
        Slots.push_back(Declared);
  for (const Decl *Declared : Slots) {
    // Followed: while it shows the slot as a place.
    if (bFollowed && llvm::any_of(Given.Targets, [&](CTarget Target) {
          return Target.kind() == ETarget::Place &&
                 declarationOf(Target.id()) == Declared;
        }))
      continue;
    for (const CRow &Row : Rows)
      if (Row.Cell == ECell::Leaving && Row.Site == ESite::MutableViewEscapes &&
          carries(Declared, Row.Annotation))
        report(CRowFinding::EKind::Unfollowed, Instruction, iOperand,
               dyn_cast<NamedDecl>(Declared));
  }
}

void CVerification::leavesAt(unsigned Block, unsigned Index,
                            unsigned iOperand, CState &S, const CValue &Own,
                            const CValue &Carried, bool bFollowed) {
  CurrentBlock = Block;
  CurrentIndex = Index;
  const CInstruction &Instruction = IR.Blocks[Block].Instructions[Index];
  const bool bOperand = iOperand < Instruction.Operands.size();
  const COperand Operand =
      bOperand ? Instruction.Operands[iOperand] : COperand();
  // A default argument is judged where it is written.
  if (Operand.Kind == EOperand::Register && Defaults.contains(Operand.Id))
    return;
  CValue Leaving = Carried;
  CValue Shown = Own;
  // An argument of an actor call leaves as one of a direct call of the
  // member function: to a parameter by value, what it designates.
  if (const std::optional<CBoundCall> Bound = boundCallOf(Instruction);
      Bound && bOperand && iOperand >= Bound->FirstOperand) {
    const auto *Method = dyn_cast<CXXMethodDecl>(Bound->Target);
    const unsigned Skip =
        Method && Method->isExplicitObjectMemberFunction() ? 1 : 0;
    const unsigned iParameter = iOperand - Bound->FirstOperand + Skip;
    if (iParameter < Bound->Target->getNumParams()) {
      const QualType Type =
          Bound->Target->getParamDecl(iParameter)->getType();
      CValue Given = Type->isReferenceType()
                         ? Solver.valueOf(S, Operand)
                         : Solver.load(S, Solver.valueOf(S, Operand),
                                       namedAll(Operand));
      // Seen through a reference to const it can't change what it shows.
      if (Type->isReferenceType() &&
          Type.getNonReferenceType().isConstQualified())
        for (CTarget &Target : Given.Targets)
          Target = Target.withMut(false);
      Shown = Given;
      Leaving = Solver.carried(S, Given);
    }
  }
  // What the operand names leaves only when its own view can change what it
  // shows (not when what it carries can: that is judged by those targets).
  // A `co_return`'s promise call: what leaves is the value it gives, which
  // `return_value(T &&)` takes by reference (as the Coreturn sink reads it).
  if (const auto *Callee =
          dyn_cast_or_null<FunctionDecl>(Instruction.Declaration);
      Instruction.bCoreturn && bOperand && iOperand == 1 && Callee &&
      Callee->getNumParams() == 1 &&
      Callee->getParamDecl(0)->getType()->isReferenceType() &&
      !Callee->getParamDecl(0)
           ->getType()
           .getNonReferenceType()
           ->isRecordType()) {
    Shown = Solver.load(S, Solver.valueOf(S, Operand), namedAll(Operand));
    // It leaves as the future's value, converted there (a forwarding
    // `return_value` converts in its body): a pointer to const is a const
    // view.
    if (const auto *Coroutine = dyn_cast_or_null<FunctionDecl>(IR.Owner))
      if (const auto *Future = dyn_cast_or_null<ClassTemplateSpecializationDecl>(
              Coroutine->getReturnType()->getAsCXXRecordDecl());
          Future && isMalterlibFutureType(Coroutine->getReturnType()) &&
          Future->getTemplateArgs().size() >= 1 &&
          Future->getTemplateArgs()[0].getKind() == TemplateArgument::Type) {
        const QualType Value = Future->getTemplateArgs()[0].getAsType();
        if ((Value->isPointerType() || Value->isReferenceType()) &&
            Value->getPointeeType().isConstQualified())
          for (CTarget &Target : Shown.Targets)
            Target = Target.withMut(false);
      }
    Leaving = Solver.carried(S, Shown);
  }
  llvm::SmallVector<const Decl *, 2> Named;
  if (bOperand && llvm::any_of(Shown.Targets, [](CTarget Target) {
        return Target.mut() && (Target.kind() == ETarget::Place ||
                                Target.kind() == ETarget::Unknown);
      }))
    Named = named(Operand);
  leavingValue(Leaving, Named, Instruction, bOperand ? iOperand : 0,
               bFollowed);
}

void CVerification::ret(const CInstruction &Instruction, CState &S) {
  if (Instruction.Operands.empty() || Instruction.Context != 0)
    return;
  const auto *Owner = dyn_cast_or_null<NamedDecl>(IR.Owner);
  EAnnotation Annotation;
  // A default argument's root returns the argument its parameter is given:
  // judged where it is written, also as a view of a slot that leaves into a
  // parameter that can change it.
  if (IR.Kind == ERootKind::DefaultArgument) {
    if (sinkOf(Owner, ESite::Argument, Annotation))
      prove(Annotation, Solver.valueOf(S, Instruction.Operands[0]),
            Instruction, 0, Owner);
    return;
  }
  // A future returned that a call of a function annotated alike made.
  if (Instruction.Operands[0].Kind == EOperand::Object &&
      Solver.place(Instruction.Operands[0].Id).Root == ERoot::ReturnSlot &&
      bReturnSlotFromSource)
    return;
  const auto *Function = dyn_cast_or_null<FunctionDecl>(IR.Owner);
  if (!Function || !sinkOf(Function, ESite::Return, Annotation))
    return;
  prove(Annotation, Solver.valueOf(S, Instruction.Operands[0]), Instruction,
        0, Function);
}

void CVerification::visit(unsigned Block, unsigned Index, CState &S) {
  CurrentBlock = Block;
  CurrentIndex = Index;
  const CInstruction &Instruction = IR.Blocks[Block].Instructions[Index];
  functionUses(Instruction, S);
  switch (Instruction.Op) {
  case EOp::Store:
    store(Instruction, S);
    break;
  case EOp::Call:
  case EOp::Construct:
    call(Instruction, S);
    break;
  case EOp::Ret:
    ret(Instruction, S);
    break;
  case EOp::FormFn:
    formed(Instruction);
    break;
  default:
    break;
  }
}

void verifyRows(llvm::ArrayRef<CRow> Rows, CFlowSolver &Solver,
                ASTContext &Context, CTypeSummary *Types,
                std::function<void(const CRowFinding &)> Report,
                CCaptureCredits *Credits) {
  auto Verification = std::make_shared<CVerification>(
      Rows, Solver, Context, Types, std::move(Report), Credits);
  Solver.setVisitor([Verification](unsigned Block, unsigned Index,
                                   CState &S) {
    Verification->visit(Block, Index, S);
  });
  Solver.setLeaveVisitor([Verification](unsigned Block, unsigned Index,
                                        unsigned Operand, CState &S,
                                        const CValue &Own,
                                        const CValue &Carried, bool bFollowed) {
    Verification->leavesAt(Block, Index, Operand, S, Own, Carried, bFollowed);
  });
}

} // namespace clang::tidy::malterlib::flow
