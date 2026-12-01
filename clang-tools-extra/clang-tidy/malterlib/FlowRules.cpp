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
        if (Each.Result)
          Definitions[Each.Result].push_back({Block, Index});
        if (Each.Op == EOp::Load && Each.Target.Kind == EOperand::Place)
          TemporaryLoaded.insert(Each.Target.Id);
        if (Each.Op == EOp::Store && !Each.Operands.empty())
          Stores.push_back(&Each);
        if ((Each.Target.Kind == EOperand::Place ||
             Each.Target.Kind == EOperand::Address ||
             Each.Target.Kind == EOperand::Object) &&
            !((Each.Op == EOp::Load || Each.Op == EOp::Store) &&
              Each.Target.Kind == EOperand::Place))
          NamedOtherwise.insert(Each.Target.Id);
        for (const COperand &Operand : Each.Operands)
          if (Operand.Kind == EOperand::Place ||
              Operand.Kind == EOperand::Address ||
              Operand.Kind == EOperand::Object)
            NamedOtherwise.insert(Operand.Id);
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
  /// Reports \p Declared Unproven at operand \p iOperand of \p Instruction
  /// unless \p bProven (the row of \p Annotation's proof).
  void prove(EAnnotation Annotation, bool bProven,
             const CInstruction &Instruction, unsigned iOperand,
             const NamedDecl *Declared);
  /// THE proof of the static-storage rows (CONTRACTS.md §2.5, §2.5.0 after
  /// the fifth audit): whether \p Operand is proven static or null by the
  /// specification's closed list alone, evaluated on VALUE FORMS through the
  /// registers that make it (their definitions in the IR): null; the address
  /// of a place of static storage and its containment steps (a member that
  /// isn't a reference, a base, an element, a pointer stepped by a number);
  /// what a load of a declaration annotated so gives (its declaration says,
  /// whatever cell or memory it is in), after it has its value; the result
  /// of a call of a function annotated on its result (awaited too) when no
  /// object or argument is under initialization; a conditional or comma of
  /// such (every arm, reached or not); an implicit conversion that keeps the
  /// value (to a base, adding const); the result of a lambda called in
  /// place. What the solver knows a cell holds is never read: from the solver
  /// only the places an operand designates, for `hasItsValue`.
  /// Of each register asked, its answer, or false while it is being asked
  /// (a register defined through itself proves nothing).
  using CProofs = llvm::DenseMap<unsigned, bool>;
  bool proven(const COperand &Operand, CState &S, CProofs &Seen);
  bool proven(const COperand &Operand, CState &S) {
    CProofs Seen;
    return proven(Operand, S, Seen);
  }
  /// What reading the place(s) \p Designated designates gives, proven: the
  /// declarations it names, each annotated so (a load source), and each
  /// place having its value; or, of a temporary of the same full expression
  /// (written once, its address given only to calls, never loaded here), the
  /// value it was made with.
  bool loadProven(const COperand &Designated, CState &S, CProofs &Seen);
  /// Of a register a recognised move or forward defines (its contract gives
  /// its argument), that argument; else null.
  const COperand *movedArgument(const COperand &Operand) const;
  /// Whether \p Declared is a source of a row at \p Site (CONTRACTS.md §2.5
  /// (1)): a declaration annotated so loaded, a function annotated on its
  /// result called, a coroutine annotated so whose result is a future
  /// awaited.
  bool sourceOf(const Decl *Declared, ESite Site) const {
    for (const CRow &Row : Rows)
      if (Row.Cell == ECell::Source && Row.Site == Site &&
          carries(Declared, Row.Annotation) &&
          (Site != ESite::AwaitResult ||
           returnsMalterlibFuture(cast<FunctionDecl>(Declared))))
        return true;
    return false;
  }
  /// The places \p Operand designates by its form (the IR's places, their
  /// steps, an address, a dereference of one, a conversion, the arms of a
  /// conditional, the result of a recognised move or forward); a loaded or
  /// computed value designates none here.
  void formPlaces(const COperand &Operand, llvm::SmallVectorImpl<unsigned> &Out,
                  llvm::DenseSet<unsigned> &Seen) {
    switch (Operand.Kind) {
    case EOperand::Place:
    case EOperand::Address:
    case EOperand::Object:
      Out.push_back(Operand.Id);
      return;
    case EOperand::Register:
      break;
    case EOperand::None:
    case EOperand::Null:
    case EOperand::Function:
    case EOperand::Number:
    case EOperand::Unknown:
      return;
    }
    if (!Seen.insert(Operand.Id).second)
      return;
    const auto It = Definitions.find(Operand.Id);
    if (It == Definitions.end())
      return;
    for (const auto &[Block, Index] : It->second) {
      const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
      switch (Made.Op) {
      case EOp::Deref:
      case EOp::Addr:
        formPlaces(Made.Target, Out, Seen);
        break;
      case EOp::Pointer:
        if (static_cast<EPointer>(Made.Kind) != EPointer::FromInt &&
            static_cast<EPointer>(Made.Kind) != EPointer::ToInt)
          formPlaces(Made.Operands.empty() ? Made.Target : Made.Operands[0],
                     Out, Seen);
        break;
      case EOp::Move:
        for (const COperand &Arm : Made.Operands)
          formPlaces(Arm, Out, Seen);
        break;
      case EOp::Call:
        // A recognised move or forward designates what its argument
        // designates: a store through its result is a store into that.
        if (const COperand *Moved = movedArgument(Operand))
          formPlaces(*Moved, Out, Seen);
        break;
      case EOp::Field:
      case EOp::Base:
      case EOp::Element: {
        llvm::SmallVector<unsigned, 2> Bases;
        formPlaces(Made.Target, Bases, Seen);
        const CStep Step{Made.Op == EOp::Field  ? EStep::Field
                         : Made.Op == EOp::Base ? EStep::Base
                                                : EStep::Element,
                         Made.Declaration, Made.Index};
        for (const unsigned Base : Bases)
          Out.push_back(Solver.stepped(Base, {Step}));
        break;
      }
      default:
        break;
      }
    }
  }
  /// Whether every place \p Operand designates by its form has its value
  /// (hasItsValue).
  bool givenValue(const COperand &Operand, CState &S) {
    llvm::SmallVector<unsigned, 2> Places;
    llvm::DenseSet<unsigned> Seen;
    formPlaces(Operand, Places, Seen);
    return llvm::all_of(Places, [&](unsigned Place) {
      return Solver.hasItsValue(S, Place);
    });
  }
  /// The instructions defining each register.
  llvm::DenseMap<unsigned, llvm::SmallVector<std::pair<unsigned, unsigned>, 1>>
      Definitions;
  /// The temporaries a `load` reads in this root (one extended by a
  /// reference, read where it is used): never judged by what they were made
  /// with.
  llvm::DenseSet<unsigned> TemporaryLoaded;
  /// The values stored into each place the IR names directly; the places a
  /// store initializes.
  llvm::DenseMap<unsigned, llvm::SmallVector<COperand, 1>> StoresInto;
  llvm::DenseSet<unsigned> Initialized;
  /// The values each place is initialized with (by its declaration): read
  /// before the object has a value, the object itself proves nothing there
  /// (`int const *p = p;`).
  llvm::DenseMap<unsigned, llvm::SmallVector<COperand, 1>> Initializers;
  unsigned InitializedNow = ~0u;
  llvm::SmallVector<const CInstruction *, 16> Stores;
  /// Fills StoresInto, Initialized and Initializers, once, when the solver
  /// has its places: every place each store designates by its target's form
  /// (by name, or through a register of places: a conditional, a reference a
  /// lambda called in place returns, a recognised move or forward).
  void storesByPlace() {
    if (bStoresByPlace)
      return;
    bStoresByPlace = true;
    for (const CInstruction *Each : Stores) {
      llvm::SmallVector<unsigned, 2> Places;
      llvm::DenseSet<unsigned> Seen;
      formPlaces(Each->Target, Places, Seen);
      for (const unsigned Place : Places) {
        StoresInto[Place].push_back(Each->Operands[0]);
        if (Each->Target.Kind == EOperand::Place &&
            static_cast<EStore>(Each->Kind) != EStore::Assign) {
          Initialized.insert(Place);
          Initializers[Place].push_back(Each->Operands[0]);
        }
      }
    }
  }
  bool bStoresByPlace = false;
  /// THE proof of a cell-kind scalar frame object (CONTRACTS.md §2.5.0, the
  /// correction after the fifth audit): a local, a lifetime-extended
  /// temporary or a by-copy field of a lambda called in place whose address
  /// is never taken (the pass's EXACT, the unsequenced row included), with an
  /// initializer or without one (CONTRACTS.md §2.5.0, after the sixth
  /// audit), and into which EVERY store anywhere in the root stores a proven
  /// value form, is proven where it is read; one read from another such
  /// object counts by the same rule, a cycle is proven when nothing unproven
  /// enters it. No flow: order, loops, joins and conditions play no part;
  /// only a read before any store (localCandidate: the solver's states) is
  /// no proof. Decided once per root, as the greatest set that holds (\p S,
  /// the state of the first sink that asks, for `hasItsValue`).
  bool localProven(unsigned Place, CState &S);
  bool localCandidate(unsigned Place) const;
  /// A by-copy capture of the closure whose call operator this root is (its
  /// member, `This` stepped to it) (CONTRACTS.md §2.5.0, after the sixth
  /// audit).
  bool captureCandidate(unsigned Place) const;
  /// Proven by all its stores: where the closure was made (in the roots
  /// solved before: CCaptureCredits::Proven) and, of a `mutable` lambda, in
  /// this root, when nothing here but a load or a store names it.
  bool captureProven(unsigned Place, CState &S, CProofs &Seen);
  /// The places an instruction names other than as a load's or a store's
  /// target (what may take their address).
  llvm::DenseSet<unsigned> NamedOtherwise;
  std::optional<llvm::DenseSet<unsigned>> ProvenLocals;
  /// While ProvenLocals is decided: the objects assumed proven.
  const llvm::DenseSet<unsigned> *AssumedLocals = nullptr;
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
  /// THE record of the "has its value" questions the rule asks in this root
  /// (CONTRACTS.md §2.5.0, after the seventh audit), written where the proof
  /// consults `hasItsValue`: the annotated declaration a load reads; of a
  /// call of a function annotated on its result, the class of its object
  /// and of each object a parameter refers or points to, and what each
  /// argument names. The hand-out of a closure reads it (askedOf).
  void asked(const Decl *Declared) {
    if (Credits && Credits->Asked && Declared)
      Credits->Asked->insert(Declared);
  }
  void askedOfCall(const CInstruction &Made);
  /// Whether \p Asked (a closure's record) asks of \p Member: it, or an
  /// object of a class \p Member is an annotated member of.
  bool askedOf(const llvm::DenseSet<const Decl *> *Asked,
               const Decl *Member) const;
  /// A copy of a whole object from \p Source (operand \p iOperand): each
  /// annotated member of the object (by-value members and bases included)
  /// is given the same member's value, proven by construction only when the
  /// object read has its value (hasItsValue: CONTRACTS.md §2.5.0, U3).
  void copied(const CInstruction &Instruction, CState &S, unsigned iOperand);
  void annotatedMembers(QualType Type,
                        llvm::SmallVectorImpl<const FieldDecl *> &Out,
                        llvm::DenseSet<const Decl *> &Seen) const;
  /// THE read of an object handed out (CONTRACTS.md §2.5.0, after the fifth
  /// audit): a reference or pointer to an object, or `this`, captured by a
  /// closure that isn't spliced (operand \p iOperand), \p Given its value. Of
  /// each object it designates, the object itself if it is annotated, and
  /// each annotated member of it (by-value members and bases included) that
  /// doesn't have its value (hasItsValue) and that \p Read says the
  /// closure's own root loads, is reported read before it has its value. An
  /// argument, `this` given to a callee and the object of a member call are
  /// not hand-outs (the source rows' "under initialization" judges a call's
  /// result instead).
  void handedOut(const CInstruction &Instruction, CState &S, unsigned iOperand,
                 const CValue &Given,
                 llvm::function_ref<bool(const Decl *)> Read);
  void partsWithoutValue(QualType Type, unsigned Object,
                         llvm::SmallVectorImpl<CStep> &Path,
                         const CInstruction &Instruction, CState &S,
                         unsigned iOperand,
                         llvm::function_ref<bool(const Decl *)> Read);
  /// The closures that leave (not spliced): their places, which their
  /// captures are stored into.
  llvm::DenseSet<unsigned> LeavingClosures;
  void call(const CInstruction &Instruction, CState &S);
  void ret(const CInstruction &Instruction, CState &S);
  /// THE value a `co_return` gives the coroutine's future: operand 1 of its
  /// promise call, which `return_value(T &&)` takes by reference. Of a future
  /// of a reference, the reference (what the operand designates); of an
  /// object of a class that `return_value`'s body converts (it isn't read),
  /// what can't be told (\p bConverted); otherwise what the operand
  /// designates, loaded. Seen as the future's value: a pointer or reference
  /// to const is a const view.
  CValue coreturned(const CInstruction &Instruction, CState &S,
                    bool &bConverted);
  /// The same value, proven (proven, loadProven).
  bool coreturnedProven(const CInstruction &Instruction, CState &S);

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
  llvm::DenseMap<unsigned, COperand> TemporaryInit;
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

  /// The declarations whose view \p Operand's form shows: what a place, an
  /// address formed in its expression, a step, a conditional or a conversion
  /// (not to const, not through an integer) names; a loaded or computed
  /// value shows none.
  void formViews(const COperand &Operand, llvm::SmallVectorImpl<const Decl *> &Out,
                 llvm::DenseSet<unsigned> &Seen) const;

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

void CVerification::prove(EAnnotation, bool bProven,
                          const CInstruction &Instruction, unsigned iOperand,
                          const NamedDecl *Declared) {
  if (!bProven)
    report(CRowFinding::EKind::Unproven, Instruction, iOperand, Declared);
}

bool CVerification::proven(const COperand &Operand, CState &S,
                           CProofs &Seen) {
  switch (Operand.Kind) {
  case EOperand::Null:
    return true;
  case EOperand::Place:
  case EOperand::Address:
  case EOperand::Object:
    return isStaticPlace(Solver, Operand.Id);
  case EOperand::None:
  case EOperand::Function:
  case EOperand::Number:
  case EOperand::Unknown:
    return false;
  case EOperand::Register:
    break;
  }
  if (const auto Asked = Seen.find(Operand.Id); Asked != Seen.end())
    return Asked->second;
  Seen[Operand.Id] = false;
  const auto It = Definitions.find(Operand.Id);
  if (It == Definitions.end())
    return false;
  // Every definition (every arm of a conditional, reached or not).
  for (const auto &[Block, Index] : It->second) {
    const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
    bool bProven = false;
    switch (Made.Op) {
    case EOp::Load:
      bProven = loadProven(Made.Target, S, Seen);
      break;
    case EOp::Field:
      // Containment: a member that isn't a reference (of a member pointer,
      // some member of the object).
      bProven = !(isa_and_nonnull<FieldDecl>(Made.Declaration) &&
                  cast<FieldDecl>(Made.Declaration)
                      ->getType()
                      ->isReferenceType()) &&
                proven(Made.Target, S, Seen);
      break;
    case EOp::Base:
    case EOp::Element:
    case EOp::Deref:
    case EOp::Addr:
      bProven = proven(Made.Target, S, Seen);
      break;
    case EOp::Move:
      // Every arm, reached or not; an arm the lowering emitted nothing for
      // (the CFG drops the arm of a condition clang evaluates as a constant)
      // gives no value.
      bProven = !Made.Operands.empty() &&
                llvm::all_of(Made.Operands, [&](const COperand &Arm) {
                  return (Arm.Kind == EOperand::Register &&
                          !Definitions.contains(Arm.Id)) ||
                         proven(Arm, S, Seen);
                });
      break;
    case EOp::Pointer:
      // A cast that keeps the value (the address it designates): to a base or
      // a derived class, to other bytes of the same address, adding or
      // removing const, a dynamic cast (or null); a null-checked allocation
      // is the allocation or null. Not through an integer.
      switch (static_cast<EPointer>(Made.Kind)) {
      case EPointer::Base:
      case EPointer::Derived:
      case EPointer::Bits:
      case EPointer::Const:
      case EPointer::Unconst:
      case EPointer::Dynamic:
      case EPointer::OrNull:
        bProven = proven(Made.Operands.empty() ? Made.Target : Made.Operands[0],
                         S, Seen);
        break;
      case EPointer::FromInt:
      case EPointer::ToInt:
        break;
      }
      break;
    case EOp::PtrAdd:
      bProven = !Made.Operands.empty() && proven(Made.Operands[0], S, Seen);
      break;
    case EOp::Call:
    case EOp::Construct: {
      // A call of a function annotated on its result, or an awaited call of
      // a coroutine annotated so, made with nothing under initialization.
      const auto *Callee = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
      const bool bSource =
          (Made.Op == EOp::Construct ||
           static_cast<ECall>(Made.Kind) != ECall::Indirect) &&
          ((Made.Awaited && sourceOf(Made.Awaited, ESite::AwaitResult)) ||
           (Callee && sourceOf(Callee, ESite::CallResult)));
      if (bSource)
        askedOfCall(Made);
      bProven = bSource && llvm::all_of(Made.Operands, [&](const COperand &Op) {
                  return givenValue(Op, S);
                });
      // A recognised move or forward gives its argument (a spelling, list
      // B): the same targets.
      if (!bSource)
        if (const COperand *Moved = movedArgument(Operand))
          bProven = proven(*Moved, S, Seen);
      break;
    }
    case EOp::Store:
    case EOp::Compute:
    case EOp::MkClosure:
    case EOp::Suspend:
    case EOp::Ret:
    case EOp::Coret:
    case EOp::RampRet:
    case EOp::Throw:
    case EOp::InitDone:
    case EOp::Decl:
    case EOp::Ends:
    case EOp::Unwound:
    case EOp::EndLife:
    case EOp::Param:
    case EOp::CatchParam:
    case EOp::Default:
    case EOp::FormFn:
    case EOp::Point:
    case EOp::Unknown:
      break;
    }
    if (!bProven)
      return false;
  }
  Seen[Operand.Id] = true;
  return true;
}

const COperand *CVerification::movedArgument(const COperand &Operand) const {
  if (Operand.Kind != EOperand::Register)
    return nullptr;
  const auto It = Definitions.find(Operand.Id);
  if (It == Definitions.end() || It->second.size() != 1)
    return nullptr;
  const CInstruction &Made =
      IR.Blocks[It->second[0].first].Instructions[It->second[0].second];
  const auto *Callee = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
  if (Made.Op != EOp::Call || !Callee ||
      static_cast<ECall>(Made.Kind) == ECall::Indirect)
    return nullptr;
  const CCallContract Contract = CDefaultContracts(Types).contractOf(
      Callee, Made.Operands.size(), ECallForm::Call);
  if (!Contract.bResolved || Contract.Result != EResult::Argument ||
      Contract.ResultArgument >= Made.Operands.size())
    return nullptr;
  return &Made.Operands[Contract.ResultArgument];
}

bool CVerification::loadProven(const COperand &Designated, CState &S,
                               CProofs &Seen) {
  storesByPlace();
  // A recognised move or forward designates what its argument designates.
  if (const COperand *Moved = movedArgument(Designated))
    return loadProven(*Moved, S, Seen);
  const llvm::SmallVector<const Decl *, 2> Named = namedAll(Designated);
  if (!Named.empty() && llvm::all_of(Named, [&](const Decl *Declared) {
        return Declared && !isa<FunctionDecl>(Declared) &&
               sourceOf(Declared, ESite::Load);
      })) {
    for (const Decl *Declared : Named)
      asked(Declared);
    return givenValue(Designated, S);
  }
  // A reference variable is what it is bound to (it is bound once and can't
  // be re-bound: a spelling, as the lowering's fold of a local reference,
  // §1.C.4, where it doesn't fold one).
  if (Designated.Kind == EOperand::Place &&
      Solver.place(Designated.Id).Root == ERoot::Local &&
      Solver.place(Designated.Id).Path.empty() && Named.size() == 1)
    if (const auto *Variable = dyn_cast_or_null<VarDecl>(Named.front());
        Variable && Variable->getType()->isReferenceType() &&
        !isa<ParmVarDecl>(Variable))
      if (const auto It = StoresInto.find(Designated.Id);
          It != StoresInto.end() && It->second.size() == 1)
        return proven(It->second.front(), S, Seen);
  // A local, a lifetime-extended temporary, a by-copy field of a lambda
  // called in place: every store into it proven.
  {
    llvm::SmallVector<unsigned, 2> Places;
    llvm::DenseSet<unsigned> FormSeen;
    formPlaces(Designated, Places, FormSeen);
    // Per place: an annotated declaration's (it has its value), or a local
    // proven by its stores.
    auto PlaceProven = [&](unsigned Place) {
      if (const Decl *Declared = declarationOf(Place);
          Declared && !isa<FunctionDecl>(Declared) &&
          sourceOf(Declared, ESite::Load)) {
        asked(Declared);
        return Solver.hasItsValue(S, Place);
      }
      if (captureCandidate(Place))
        return captureProven(Place, S, Seen);
      return localCandidate(Place) && localProven(Place, S);
    };
    if (!Places.empty() && llvm::any_of(Places, [&](unsigned Place) {
          return localCandidate(Place) || captureCandidate(Place);
        }))
      return llvm::all_of(Places, PlaceProven);
  }
  // A temporary of the same full expression: what it was made with.
  if ((Designated.Kind == EOperand::Place ||
       Designated.Kind == EOperand::Address ||
       Designated.Kind == EOperand::Object) &&
      Solver.place(Designated.Id).Root == ERoot::Temporary &&
      Solver.place(Designated.Id).Path.empty() &&
      TemporaryWrites.lookup(Designated.Id) == 1 &&
      !TemporaryAddressKept.contains(Designated.Id) &&
      !TemporaryLoaded.contains(Designated.Id))
    if (const auto It = TemporaryInit.find(Designated.Id);
        It != TemporaryInit.end())
      return proven(It->second, S, Seen);
  return false;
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
    TemporaryInit[Instruction.Target.Id] = Instruction.Operands[0];
  const CValue Destination = Solver.valueOf(S, Instruction.Target);
  // The sinks: the declarations the destination operand names, whatever
  // the object is (CONTRACTS.md §2.5.0); no view is followed through a cell
  // to a sink.
  llvm::SmallVector<const Decl *, 2> Sinks = named(Instruction.Target);
  for (const CTarget Target : Destination.Targets) {
    if (Target.kind() != ETarget::Place)
      continue;
    // A capture by a closure that leaves, made while what it captures is
    // under initialization: a read of each annotated member without its
    // value that the closure's own root, or a root of a closure made in it,
    // loads (CONTRACTS.md §2.5.0, after the sixth audit), wherever the
    // closure goes (given to a call, wrapped, kept).
    if (const int Closure = Solver.parentOf(Target.id());
        Closure >= 0 && LeavingClosures.contains(Closure) && Credits &&
        Credits->RootAsks)
      if (const QualType Type = Solver.placeType(Closure); !Type.isNull())
        if (const CXXRecordDecl *Class = Type->getAsCXXRecordDecl();
            Class && Class->isLambda())
          handedOut(Instruction, S, 0,
                    Solver.valueOf(S, Instruction.Operands[0]),
                    [&](const Decl *Member) {
                      return askedOf(Credits->RootAsks(Class), Member);
                    });
    const Decl *Declared = declarationOf(Target.id());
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
      // The rule's own proof of what the capture is made with (a by-copy
      // capture of a closure that is its own root is proven by it).
      const bool bProven = proven(Instruction.Operands[0], S);
      const auto [Was, bFirst] = Credits->Proven.try_emplace(Declared, bProven);
      if (!bFirst)
        Was->second = Was->second && bProven;
    }
  }
  for (const Decl *Declared : Sinks) {
    EAnnotation Annotation;
    if (!sinkOf(Declared, ESite::Store, Annotation))
      continue;
    prove(Annotation, proven(Instruction.Operands[0], S), Instruction, 0,
          dyn_cast<NamedDecl>(Declared));
  }
}

void CVerification::askedOfCall(const CInstruction &Made) {
  if (!Credits || !Credits->Asked)
    return;
  auto ClassOf = [&](QualType Type) {
    if (Type.isNull())
      return;
    if (Type->isReferenceType() || Type->isPointerType())
      Type = Type->getPointeeType();
    if (const auto *Class = Type->getAsCXXRecordDecl())
      asked(Class->getCanonicalDecl());
  };
  const auto *Callee = dyn_cast_or_null<FunctionDecl>(
      Made.Awaited ? Made.Awaited : Made.Declaration);
  if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
      Method && Method->isImplicitObjectMemberFunction())
    asked(Method->getParent()->getCanonicalDecl());
  if (Callee)
    for (const ParmVarDecl *Parameter : Callee->parameters())
      ClassOf(Parameter->getType());
  for (const COperand &Operand : Made.Operands)
    for (const Decl *Declared : named(Operand))
      asked(Declared);
}

bool CVerification::askedOf(const llvm::DenseSet<const Decl *> *Asked,
                            const Decl *Member) const {
  if (!Asked || !Member)
    return false;
  // A closure root that isn't analysed asks everything (FlowEngine).
  if (Asked->contains(Member) || Asked->contains(nullptr))
    return true;
  for (const Decl *Each : *Asked)
    if (const auto *Class = dyn_cast<CXXRecordDecl>(Each)) {
      llvm::SmallVector<const FieldDecl *, 4> Members;
      llvm::DenseSet<const Decl *> Seen;
      annotatedMembers(Context.getCanonicalTagType(Class), Members, Seen);
      if (llvm::is_contained(Members, Member))
        return true;
    }
  return false;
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
                              unsigned iOperand, const CValue &Given,
                              llvm::function_ref<bool(const Decl *)> Read) {
  for (const CTarget Target : Given.Targets) {
    if (Target.kind() != ETarget::Place || Solver.hasItsValue(S, Target.id()))
      continue;
    EAnnotation Annotation;
    if (const Decl *Own = declarationOf(Target.id());
        Own && sinkOf(Own, ESite::Store, Annotation) && Read(Own))
      report(CRowFinding::EKind::NoValue, Instruction, iOperand,
             dyn_cast<NamedDecl>(Own));
    llvm::SmallVector<CStep, 4> Path;
    partsWithoutValue(Solver.placeType(Target.id()), Target.id(), Path,
                      Instruction, S, iOperand, Read);
  }
}

void CVerification::partsWithoutValue(QualType Type, unsigned Object,
                                      llvm::SmallVectorImpl<CStep> &Path,
                                      const CInstruction &Instruction,
                                      CState &S, unsigned iOperand,
                                      llvm::function_ref<bool(const Decl *)> Read) {
  if (Type.isNull())
    return;
  const auto *Class = Type.getNonReferenceType()->getAsCXXRecordDecl();
  if (!Class || !Class->hasDefinition())
    return;
  Class = Class->getDefinition();
  // A member of a base is named on the object (LOWERING.md §1, N6).
  for (const CXXBaseSpecifier &Base : Class->bases())
    partsWithoutValue(Base.getType(), Object, Path, Instruction, S, iOperand,
                      Read);
  for (const FieldDecl *Field : Class->fields()) {
    if (Field->getType()->isReferenceType())
      continue;
    Path.push_back({EStep::Field, Field, -1});
    const unsigned Member = Solver.stepped(Object, Path);
    if (!Solver.hasItsValue(S, Member)) {
      EAnnotation Annotation;
      if (sinkOf(Field, ESite::Store, Annotation)) {
        if (Read(Field))
          report(CRowFinding::EKind::NoValue, Instruction, iOperand, Field);
      }
      else if (Field->getType()->isArrayType()) {
        // An array not made yet: every annotated member of its elements.
        llvm::SmallVector<const FieldDecl *, 4> Members;
        llvm::DenseSet<const Decl *> Seen;
        annotatedMembers(Field->getType(), Members, Seen);
        for (const FieldDecl *Each : Members)
          if (Read(Each))
            report(CRowFinding::EKind::NoValue, Instruction, iOperand, Each);
      } else
        partsWithoutValue(Field->getType(), Object, Path, Instruction, S,
                          iOperand, Read);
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
    report(CRowFinding::EKind::NoValue, Instruction, iOperand, Member);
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
    const bool bArray =
        Given.Targets.size() == 1 &&
        Given.Targets[0].kind() == ETarget::Place &&
        !Solver.placeType(Given.Targets[0].id()).isNull() &&
        Solver.placeType(Given.Targets[0].id())
            ->getUnqualifiedDesugaredType()
            ->isArrayType();
    CProofs Seen;
    const bool bProven =
        Parameter->getType()->isReferenceType() || bArray
            ? proven(Instruction.Operands[iOperand], S)
            : loadProven(Instruction.Operands[iOperand], S, Seen);
    prove(Annotation, bProven, Instruction, iOperand, Parameter);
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
    prove(Annotation, coreturnedProven(Instruction, S), Instruction, 1,
          Coroutine);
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
    EAnnotation Annotation;
    if (!sinkOf(Parameter, ESite::Argument, Annotation))
      continue;
    prove(Annotation, proven(Operand, S), Instruction, iOperand,
          Parameter);
  }
}

void CVerification::formViews(const COperand &Operand,
                              llvm::SmallVectorImpl<const Decl *> &Out,
                              llvm::DenseSet<unsigned> &Seen) const {
  auto Add = [&](const Decl *Declared) {
    if (Declared && !llvm::is_contained(Out, Declared))
      Out.push_back(Declared);
  };
  switch (Operand.Kind) {
  case EOperand::Place:
  case EOperand::Address:
  case EOperand::Object:
    Add(declarationOf(Operand.Id));
    return;
  case EOperand::Register:
    break;
  case EOperand::None:
  case EOperand::Null:
  case EOperand::Function:
  case EOperand::Number:
  case EOperand::Unknown:
    return;
  }
  if (!Seen.insert(Operand.Id).second)
    return;
  const auto It = Definitions.find(Operand.Id);
  if (It == Definitions.end())
    return;
  for (const auto &[Block, Index] : It->second) {
    const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
    switch (Made.Op) {
    case EOp::Field:
      Add(Made.Declaration);
      break;
    case EOp::Move:
      for (const COperand &Arm : Made.Operands)
        formViews(Arm, Out, Seen);
      break;
    case EOp::Addr:
    case EOp::Deref:
      formViews(Made.Target, Out, Seen);
      break;
    case EOp::Pointer:
      // Made const it is consumed; from or to an integer it is no view.
      switch (static_cast<EPointer>(Made.Kind)) {
      case EPointer::Base:
      case EPointer::Derived:
      case EPointer::Unconst:
      case EPointer::Bits:
      case EPointer::Dynamic:
      case EPointer::OrNull:
        formViews(Made.Operands.empty() ? Made.Target : Made.Operands[0], Out,
                  Seen);
        break;
      case EPointer::Const:
      case EPointer::FromInt:
      case EPointer::ToInt:
        break;
      }
      break;
    default:
      // A loaded or computed value: no view formed here.
      break;
    }
  }
}

void CVerification::leavesAt(unsigned Block, unsigned Index,
                            unsigned iOperand, CState &S, const CValue &Own,
                            const CValue &, bool) {
  CurrentBlock = Block;
  CurrentIndex = Index;
  const CInstruction &Instruction = IR.Blocks[Block].Instructions[Index];
  const bool bOperand =
      iOperand < Instruction.Operands.size() || iOperand == TargetOperand;
  if (!bOperand && iOperand != ~0u)
    return;
  const COperand Operand = iOperand == TargetOperand ? Instruction.Target
                           : iOperand == ~0u
                               ? (Instruction.Op == EOp::Call
                                      ? Instruction.Callee
                                      : Instruction.Target)
                               : Instruction.Operands[iOperand];
  // A default argument is judged where it is written.
  if (Operand.Kind == EOperand::Register && Defaults.contains(Operand.Id))
    return;
  // THE leaving row (CONTRACTS.md §2.5.0, after the fifth audit): the slots
  // annotated so whose non-const view the operand's FORM shows (formed in
  // its expression: an address, a place, its steps, a conditional, a
  // conversion that isn't to const), when the operand can change what it
  // shows (a reference to const can't). A value read from anywhere shows
  // none: no view is followed through a cell.
  COperand Form = Operand;
  bool bMut = llvm::any_of(Own.Targets, [](CTarget Target) {
    return Target.mut() && (Target.kind() == ETarget::Place ||
                            Target.kind() == ETarget::Unknown);
  });
  // A prvalue given through a temporary (an actor call's argument, a
  // `co_return`'s): what the temporary was made with.
  auto Made = [&](const COperand &Given) -> COperand {
    if ((Given.Kind == EOperand::Place || Given.Kind == EOperand::Address ||
         Given.Kind == EOperand::Object) &&
        Solver.place(Given.Id).Root == ERoot::Temporary &&
        Solver.place(Given.Id).Path.empty())
      if (const auto It = TemporaryInit.find(Given.Id);
          It != TemporaryInit.end())
        return It->second;
    return {};
  };
  // An argument of an actor call leaves as one of a direct call of the
  // member function: to a parameter by value, what it designates.
  if (const std::optional<CBoundCall> Bound = boundCallOf(Instruction);
      Bound && iOperand < Instruction.Operands.size() &&
      iOperand >= Bound->FirstOperand) {
    const auto *Method = dyn_cast<CXXMethodDecl>(Bound->Target);
    const unsigned Skip =
        Method && Method->isExplicitObjectMemberFunction() ? 1 : 0;
    const unsigned iParameter = iOperand - Bound->FirstOperand + Skip;
    if (iParameter < Bound->Target->getNumParams()) {
      const QualType Type =
          Bound->Target->getParamDecl(iParameter)->getType();
      if (Type->isReferenceType())
        bMut = bMut && !Type.getNonReferenceType().isConstQualified();
      else {
        Form = Made(Operand);
        bMut = true;
      }
    }
  }
  // A `co_return`'s promise call: what leaves is the value the future gets;
  // an object `return_value` converts leaves itself.
  if (Instruction.bCoreturn && iOperand == 1) {
    bool bConverted = false;
    const CValue Value = coreturned(Instruction, S, bConverted);
    if (!bConverted) {
      bMut = llvm::any_of(Value.Targets, [](CTarget Target) {
        return Target.mut() && (Target.kind() == ETarget::Place ||
                                Target.kind() == ETarget::Unknown);
      });
      if (const COperand Initial = Made(Operand))
        Form = Initial;
    }
  }
  // A view bound to a reference to const of static storage duration is a
  // const view (CONTRACTS.md §2.5.0, after the eighth audit: a view made
  // const in the initializer of an object with static storage duration is
  // none).
  if (Instruction.Op == EOp::Store &&
      static_cast<EStore>(Instruction.Kind) == EStore::Bind && iOperand == 0 &&
      Instruction.Target.Kind == EOperand::Place &&
      Solver.place(Instruction.Target.Id).Root == ERoot::Global)
    if (const QualType Slot = Solver.placeType(Instruction.Target.Id);
        !Slot.isNull() && Slot->isReferenceType() &&
        Slot.getNonReferenceType().isConstQualified())
      bMut = false;
  if (!bMut)
    return;
  llvm::SmallVector<const Decl *, 2> Slots;
  llvm::DenseSet<unsigned> Seen;
  formViews(Form, Slots, Seen);
  for (const Decl *Declared : Slots)
    for (const CRow &Row : Rows)
      if (Row.Cell == ECell::Leaving && Row.Site == ESite::MutableViewEscapes &&
          carries(Declared, Row.Annotation))
        report(CRowFinding::EKind::Unfollowed, Instruction,
               iOperand < Instruction.Operands.size() ? iOperand : 0,
               dyn_cast<NamedDecl>(Declared));
}

CValue CVerification::coreturned(const CInstruction &Instruction, CState &S,
                                 bool &bConverted) {
  bConverted = false;
  const COperand &Operand = Instruction.Operands[1];
  CValue Value = Solver.valueOf(S, Operand);
  const auto *Callee = dyn_cast_or_null<FunctionDecl>(Instruction.Declaration);
  if (!Callee || Callee->getNumParams() != 1 ||
      !Callee->getParamDecl(0)->getType()->isReferenceType())
    return Value;
  QualType Future;
  if (const auto *Coroutine = dyn_cast_or_null<FunctionDecl>(IR.Owner))
    if (const auto *Made = dyn_cast_or_null<ClassTemplateSpecializationDecl>(
            Coroutine->getReturnType()->getAsCXXRecordDecl());
        Made && isMalterlibFutureType(Coroutine->getReturnType()) &&
        Made->getTemplateArgs().size() >= 1 &&
        Made->getTemplateArgs()[0].getKind() == TemplateArgument::Type)
      Future = Made->getTemplateArgs()[0].getAsType();
  if (Future.isNull() || !Future->isReferenceType()) {
    if (Callee->getParamDecl(0)
            ->getType()
            .getNonReferenceType()
            ->isRecordType()) {
      bConverted = true;
      Value = CValue();
      Value.add(CTarget::make(ETarget::Unknown, 0, true));
      return Value;
    }
    Value = Solver.load(S, Value, namedAll(Operand));
  }
  if (!Future.isNull() &&
      (Future->isPointerType() || Future->isReferenceType()) &&
      Future->getPointeeType().isConstQualified())
    for (CTarget &Target : Value.Targets)
      Target = Target.withMut(false);
  return Value;
}

bool CVerification::localCandidate(unsigned Place) const {
  const CPlace &Made = Solver.place(Place);
  if (Made.Root != ERoot::Local && Made.Root != ERoot::Temporary)
    return false;
  // The object itself, or a by-copy capture of a closure (a lambda's field).
  for (const CStep &Step : Made.Path) {
    const auto *Field = dyn_cast_or_null<FieldDecl>(Step.Declaration);
    if (Step.Kind != EStep::Field || !Field ||
        !Field->getParent()->isLambda() || Field->getType()->isReferenceType())
      return false;
  }
  // Given its value by a store where it is made, or a variable declared
  // without an initializer (CONTRACTS.md §2.5.0, after the sixth audit); not
  // a parameter or a catch parameter, which the caller or the exception
  // gives its value. A read before any store (the solver's states: a load
  // that may find no value) is no proof.
  const auto *Variable = Made.Path.empty()
                             ? dyn_cast_or_null<VarDecl>(declarationOf(Place))
                             : nullptr;
  const bool bDeclaredEmpty = Variable && !isa<ParmVarDecl>(Variable) &&
                              !Variable->isExceptionVariable() &&
                              !Variable->hasInit();
  return Solver.isExact(Place) &&
         (Initialized.contains(Place) || bDeclaredEmpty) &&
         !Solver.readWithoutValue(Place);
}

bool CVerification::captureCandidate(unsigned Place) const {
  const CPlace &Made = Solver.place(Place);
  if (IR.Kind != ERootKind::Lambda || Made.Root != ERoot::This ||
      Made.Path.size() != 1 || Made.Path[0].Kind != EStep::Field)
    return false;
  const auto *Field = dyn_cast_or_null<FieldDecl>(Made.Path[0].Declaration);
  const auto *Operator = dyn_cast_or_null<CXXMethodDecl>(IR.Owner);
  return Field && Operator && Field->getParent()->isLambda() &&
         Field->getParent() == Operator->getParent() &&
         !Field->getType()->isReferenceType();
}

bool CVerification::captureProven(unsigned Place, CState &S, CProofs &Seen) {
  if (!Credits)
    return false;
  const auto *Field = cast<FieldDecl>(Solver.place(Place).Path[0].Declaration);
  const auto It = Credits->Proven.find(Field);
  if (It == Credits->Proven.end() || !It->second)
    return false;
  if (cast<CXXMethodDecl>(IR.Owner)->isConst())
    return true;
  // A `mutable` lambda: its stores here, and nothing else naming the member.
  storesByPlace();
  if (NamedOtherwise.contains(Place))
    return false;
  for (const COperand &Stored : StoresInto.lookup(Place))
    if (!proven(Stored, S, Seen))
      return false;
  return true;
}

bool CVerification::localProven(unsigned Place, CState &S) {
  if (AssumedLocals)
    return Place != InitializedNow && AssumedLocals->contains(Place);
  if (!ProvenLocals) {
    // The greatest set: every candidate assumed, those with a store not
    // proven under the assumption dropped, until nothing changes.
    llvm::DenseSet<unsigned> Assumed;
    for (const auto &[Each, Stored] : StoresInto)
      if (localCandidate(Each))
        Assumed.insert(Each);
    for (bool bChanged = true; bChanged;) {
      bChanged = false;
      AssumedLocals = &Assumed;
      llvm::SmallVector<unsigned, 4> Dropped;
      for (const unsigned Each : Assumed) {
        bool bProven = true;
        for (const COperand &Stored : StoresInto.lookup(Each)) {
          CProofs Seen;
          bProven = bProven && proven(Stored, S, Seen);
        }
        // Its initializer, read while the object has no value yet.
        InitializedNow = Each;
        for (const COperand &Stored : Initializers.lookup(Each)) {
          CProofs Seen;
          bProven = bProven && proven(Stored, S, Seen);
        }
        InitializedNow = ~0u;
        if (!bProven)
          Dropped.push_back(Each);
      }
      AssumedLocals = nullptr;
      for (const unsigned Each : Dropped)
        bChanged |= Assumed.erase(Each);
    }
    ProvenLocals = std::move(Assumed);
  }
  return ProvenLocals->contains(Place);
}

bool CVerification::coreturnedProven(const CInstruction &Instruction,
                                     CState &S) {
  const COperand &Operand = Instruction.Operands[1];
  const auto *Callee = dyn_cast_or_null<FunctionDecl>(Instruction.Declaration);
  if (!Callee || Callee->getNumParams() != 1 ||
      !Callee->getParamDecl(0)->getType()->isReferenceType())
    return proven(Operand, S);
  QualType Future;
  if (const auto *Coroutine = dyn_cast_or_null<FunctionDecl>(IR.Owner))
    if (const auto *Made = dyn_cast_or_null<ClassTemplateSpecializationDecl>(
            Coroutine->getReturnType()->getAsCXXRecordDecl());
        Made && isMalterlibFutureType(Coroutine->getReturnType()) &&
        Made->getTemplateArgs().size() >= 1 &&
        Made->getTemplateArgs()[0].getKind() == TemplateArgument::Type)
      Future = Made->getTemplateArgs()[0].getAsType();
  if (!Future.isNull() && Future->isReferenceType())
    return proven(Operand, S);
  if (Callee->getParamDecl(0)->getType().getNonReferenceType()->isRecordType())
    return false;
  CProofs Seen;
  return loadProven(Operand, S, Seen);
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
      prove(Annotation, proven(Instruction.Operands[0], S), Instruction, 0,
            Owner);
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
  prove(Annotation, proven(Instruction.Operands[0], S), Instruction,
        0, Function);
}

void CVerification::visit(unsigned Block, unsigned Index, CState &S) {
  CurrentBlock = Block;
  CurrentIndex = Index;
  const CInstruction &Instruction = IR.Blocks[Block].Instructions[Index];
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
