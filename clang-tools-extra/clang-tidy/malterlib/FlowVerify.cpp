//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "FlowVerify.h"
#include "ExprEffects.h"
#include "FlowCells.h"
#include "clang/AST/ASTContext.h"
#include "clang/AST/DeclCXX.h"
#include "clang/AST/DeclObjC.h"
#include "clang/AST/ParentMapContext.h"
#include "clang/AST/RecursiveASTVisitor.h"
#include "clang/AST/StmtCXX.h"
#include "llvm/ADT/BitVector.h"
#include "llvm/ADT/DenseMap.h"

namespace clang::tidy::malterlib::flow {

void CVerifyStats::add(llvm::StringRef Kind, SourceLocation At,
                       std::string What) {
  ++Violations[Kind];
  auto &Where = Examples[Kind];
  if (Where.size() < 8)
    Where.push_back({At, std::move(What)});
}

void CVerifyStats::merge(const CVerifyStats &Other) {
  Roots += Other.Roots;
  Objects += Other.Objects;
  Throwing += Other.Throwing;
  Uses += Other.Uses;
  Landings += Other.Landings;
  WrittenCalls += Other.WrittenCalls;
  for (const auto &Each : Other.Violations)
    Violations[Each.getKey()] += Each.getValue();
  for (const auto &Each : Other.Examples) {
    auto &Where = Examples[Each.getKey()];
    for (const auto &At : Each.getValue())
      if (Where.size() < 8)
        Where.push_back(At);
  }
}

namespace {

/// Whether a call of \p Callee, a function of type \p Type when it is
/// unknown, can throw, by its declaration.
bool canThrow(const FunctionDecl *Callee) {
  if (!Callee)
    return true;
  // A builtin doesn't throw.
  if (Callee->getBuiltinID())
    return false;
  const auto *Proto = Callee->getType()->getAs<FunctionProtoType>();
  return !Proto || !Proto->isNothrow();
}

/// The type of \p Place, from its root's declaration or recorded type and
/// its steps' declarations; null where it can't be told.
QualType typeOf(const CFunctionIR &IR, const CPlace &Place) {
  QualType Type;
  const auto *Declared =
      dyn_cast_or_null<ValueDecl>(static_cast<const Decl *>(Place.Anchor));
  switch (Place.Root) {
  case ERoot::Local:
  case ERoot::Global:
  case ERoot::ThreadLocal:
    Type = Declared ? Declared->getType() : QualType();
    break;
  case ERoot::Temporary:
  case ERoot::Heap:
  case ERoot::Exception:
  case ERoot::StaticLiteral:
    Type = Place.Type;
    break;
  case ERoot::This:
  case ERoot::ReturnSlot:
  case ERoot::ParamReferent:
  case ERoot::Captured:
    return {};
  }
  for (const CStep &Step : Place.Path) {
    if (Type.isNull())
      return {};
    switch (Step.Kind) {
    case EStep::Field:
      if (const auto *Member = dyn_cast_or_null<ValueDecl>(Step.Declaration))
        Type = Member->getType();
      else
        return {};
      break;
    case EStep::Element:
      if (const ArrayType *Array = Type->getAsArrayTypeUnsafe())
        Type = Array->getElementType();
      break;
    case EStep::Base:
    case EStep::Deref:
    case EStep::Any:
      return {};
    }
  }
  return Type;
}

/// Whether an object of \p Type has a destructor that isn't trivial.
bool hasDestructor(QualType Type) {
  if (Type.isNull() || Type->isReferenceType())
    return false;
  Type = Type.getCanonicalType();
  while (const ArrayType *Array = Type->getAsArrayTypeUnsafe()) {
    // An array of no elements destroys none.
    if (const auto *Constant = dyn_cast<ConstantArrayType>(Array);
        Constant && Constant->getSize() == 0)
      return false;
    Type = Array->getElementType().getCanonicalType();
  }
  const auto *Class = Type->getAsCXXRecordDecl();
  return Class && Class->hasDefinition() && !Class->hasTrivialDestructor();
}

// The possible states of an object on the paths to a point.
enum : unsigned {
  /// Not made (or made and ended before an earlier making, in a loop:
  /// that is Ended).
  Unmade = 1,
  /// Made, its destructor not run.
  Alive = 2,
  /// Made, its destructor run.
  Destroyed = 4,
  /// Ended.
  Ended = 8,
  /// Not given its value yet (no construction, call result or store).
  Uninitialized = 16,
};

/// The calls written in the source of a root's declaration, as clang tells
/// them from the ones it makes: what a traversal without its implicit code
/// visits (of a suspension its operand, of a `co_yield` the argument of its
/// `yield_value`, of a coroutine its written body, of
/// a range-based `for` its range and body, no structured binding's `get`),
/// with the default arguments and default member initializers used, which
/// are written where they are declared; never the conversion function of an
/// implicit conversion.
class CWrittenCalls : public RecursiveASTVisitor<CWrittenCalls> {
public:
  llvm::DenseSet<const Stmt *> Calls;
  llvm::DenseSet<const Stmt *> Conversions;

  bool shouldVisitImplicitCode() const { return false; }
  bool shouldVisitTemplateInstantiations() const { return true; }

  bool VisitCallExpr(CallExpr *E) {
    Calls.insert(E);
    return true;
  }
  bool VisitImplicitCastExpr(ImplicitCastExpr *E) {
    if (E->getCastKind() != CK_UserDefinedConversion ||
        E->isPartOfExplicitCast())
      return true;
    const Expr *Inner = E->getSubExpr();
    while (true)
      if (const auto *Bind = dyn_cast<CXXBindTemporaryExpr>(Inner))
        Inner = Bind->getSubExpr();
      else if (const auto *Temporary =
                   dyn_cast<MaterializeTemporaryExpr>(Inner))
        Inner = Temporary->getSubExpr();
      else if (const auto *Paren = dyn_cast<ParenExpr>(Inner))
        Inner = Paren->getSubExpr();
      else
        break;
    Conversions.insert(Inner);
    return true;
  }
  // The operand of a `co_yield` is clang's `yield_value` call.
  bool TraverseCoyieldExpr(CoyieldExpr *E) {
    if (const CallExpr *Call = yieldCallOf(E))
      return TraverseStmt(
          const_cast<Expr *>(Call->getArg(Call->getNumArgs() - 1)));
    return TraverseStmt(E->getOperand());
  }
  // Not the types (a size of a variable-length array in one is left
  // unchecked): the verifier asks about the statements, and a type's
  // traversal is exponential in what types repeat.
  bool TraverseType(QualType, bool = true) { return true; }
  bool TraverseTypeLoc(TypeLoc, bool = true) { return true; }

  // Each default once, however many uses (and uses in itself) it has.
  bool TraverseCXXDefaultArgExpr(CXXDefaultArgExpr *E) {
    return !Defaults.insert(E->getExpr()).second || TraverseStmt(E->getExpr());
  }
  bool TraverseCXXDefaultInitExpr(CXXDefaultInitExpr *E) {
    return !Defaults.insert(E->getExpr()).second || TraverseStmt(E->getExpr());
  }

private:
  llvm::DenseSet<const Expr *> Defaults;
};

} // namespace

// A place's text with the root it is in, which tells where to look.
static std::string placeIn(const CFunctionIR &IR, unsigned Place) {
  std::string Text = placeText(IR, Place);
  if (const auto *Named = dyn_cast_or_null<NamedDecl>(IR.Owner)) {
    Text += " in ";
    Text += Named->getQualifiedNameAsString();
    Text += " @";
    Text += Named->getLocation().printToString(
        Named->getASTContext().getSourceManager());
  }
  return Text;
}

/// The innermost `try` whose handlers an exception from \p Source in the
/// context \p Ctx goes to, found from the statements and the contexts alone
/// (not from what the lowering recorded); null when it leaves the root's
/// body (to its unwind exit, a coroutine's `unhandled_exception`).
static const CXXTryStmt *expectedTry(const CFunctionIR &IR, ASTContext &Context,
                                     const Stmt *Source, unsigned Ctx) {
  TraversalKindScope AsIs(Context, TK_AsIs);
  const auto *FunctionTry =
      dyn_cast_or_null<CXXTryStmt>(isa_and_nonnull<FunctionDecl>(IR.Owner)
                                       ? cast<FunctionDecl>(IR.Owner)->getBody()
                                       : nullptr);
  const Stmt *From = Source;
  for (unsigned At = Ctx;;) {
    if (From) {
      DynTypedNode Previous = DynTypedNode::create(*From);
      for (DynTypedNode Node = Previous;;) {
        const auto Parents = Context.getParents(Node);
        if (Parents.empty())
          break;
        Previous = Node;
        Node = Parents[0];
        if (const auto *Try = Node.get<CXXTryStmt>())
          // From its block, not from a handler.
          if (!Previous.get<CXXCatchStmt>())
            return Try;
        if (Node.get<CXXCatchStmt>() && FunctionTry &&
            llvm::is_contained(FunctionTry->children(), Node.get<Stmt>()))
          // A handler of the function-try-block: out of the function.
          return nullptr;
        if (Node.get<FunctionDecl>() || Node.get<BlockDecl>() ||
            Node.get<ObjCMethodDecl>() || Node.get<TranslationUnitDecl>()) {
          // A constructor's initializers are in its function-try-block.
          if (FunctionTry && Node.get<CXXConstructorDecl>() == IR.Owner)
            return FunctionTry;
          break;
        }
      }
    }
    if (At == 0 || At >= IR.Contexts.size())
      break;
    From = IR.Contexts[At].Anchor;
    At = IR.Contexts[At].Parent;
  }
  return nullptr;
}

/// Whether \p Source, evaluated in the context \p Ctx, is within \p Block,
/// through the parents and the contexts it is evaluated in, up to a
/// function-like declaration.
static bool isWithin(const CFunctionIR &IR, ASTContext &Context,
                     const Stmt *Source, unsigned Ctx, const Stmt *Block) {
  TraversalKindScope AsIs(Context, TK_AsIs);
  const Stmt *From = Source;
  for (unsigned At = Ctx;;) {
    if (From)
      for (DynTypedNode Node = DynTypedNode::create(*From);;) {
        if (Node.get<Stmt>() == Block)
          return true;
        const auto Parents = Context.getParents(Node);
        if (Parents.empty() || Node.get<FunctionDecl>() ||
            Node.get<BlockDecl>() || Node.get<ObjCMethodDecl>() ||
            Node.get<TranslationUnitDecl>())
          break;
        Node = Parents[0];
      }
    if (At == 0 || At >= IR.Contexts.size())
      return false;
    From = IR.Contexts[At].Anchor;
    At = IR.Contexts[At].Parent;
  }
}

void verifyIR(const CFunctionIR &IR, ASTContext &Context, bool bExceptions,
              CVerifyStats &Stats) {
  ++Stats.Roots;
  // CALL KINDS: no call written in the source is `language`.
  {
    CWrittenCalls Written;
    Written.TraverseDecl(const_cast<Decl *>(IR.Owner));
    for (const CBlock &Block : IR.Blocks)
      for (const CInstruction &Made : Block.Instructions) {
        if (Made.Op != EOp::Call || !isa_and_nonnull<CallExpr>(Made.Source) ||
            !Written.Calls.contains(Made.Source) ||
            Written.Conversions.contains(Made.Source))
          continue;
        ++Stats.WrittenCalls;
        if (static_cast<ECall>(Made.Kind) == ECall::Language)
          Stats.add("a written call marked language", Made.Anchor,
                    isa_and_nonnull<NamedDecl>(Made.Declaration)
                        ? cast<NamedDecl>(Made.Declaration)
                              ->getQualifiedNameAsString()
                        : std::string("?"));
      }
  }
  // The throwing instructions: each the last of its block, which has an
  // exceptional edge; and where that edge goes: through its landing (one
  // `unwound`) to the handlers of the `try` the statements say (D2).
  // Of each throwing block, the `try` its exception goes to.
  llvm::DenseMap<unsigned, const CXXTryStmt *> TargetTry;
  for (unsigned iBlock = 0; iBlock < IR.Blocks.size(); ++iBlock) {
    const CBlock &Block = IR.Blocks[iBlock];
    unsigned Landing = ~0u;
    for (const CEdge &Edge : Block.Successors)
      if (Edge.Kind == EEdge::Exception)
        Landing = Edge.Block;
    const bool bExceptional = Landing != ~0u;
    for (unsigned Index = 0; Index < Block.Instructions.size(); ++Index) {
      const CInstruction &Made = Block.Instructions[Index];
      bool bCan = false;
      switch (Made.Op) {
      case EOp::Call:
        // A callee that returns twice is marked (C4).
        if (static_cast<ECall>(Made.Kind) != ECall::Indirect &&
            returnsTwice(dyn_cast_or_null<FunctionDecl>(Made.Declaration)) &&
            !Made.bReturnsTwice)
          Stats.add("a call that returns twice not marked", Made.Anchor);
        // Through a value the IR doesn't keep the type of, or of no
        // declaration (an atomic operation): not asked.
        bCan = static_cast<ECall>(Made.Kind) != ECall::Indirect &&
               Made.Declaration &&
               canThrow(dyn_cast<FunctionDecl>(Made.Declaration));
        break;
      case EOp::Construct:
        // A catch parameter's copy that throws terminates.
        bCan = canThrow(dyn_cast_or_null<FunctionDecl>(Made.Declaration)) &&
               !(Index > 0 &&
                 Block.Instructions[Index - 1].Op == EOp::CatchParam &&
                 Block.Instructions[Index - 1].Target == Made.Target);
        break;
      case EOp::Ends:
        // On a normal way (a destruction while suspended can't throw on,
        // the caller's ends are the caller's): a destructor in it that can
        // throw (N14).
        if (Made.Kind == 0)
          for (const CEnd &End : Made.Ends)
            bCan |= End.Destructor &&
                    canThrow(dyn_cast<FunctionDecl>(End.Destructor));
        break;
      case EOp::Throw:
        bCan = true;
        break;
      default:
        break;
      }
      if (!bExceptions)
        bCan = false;
      if (bCan || Made.bThrows)
        ++Stats.Throwing;
      if (bCan && !Made.bThrows)
        Stats.add("can throw but has no exceptional edge", Made.Anchor,
                  (opName(Made.Op) + " " +
                   (isa_and_nonnull<NamedDecl>(Made.Declaration)
                        ? cast<NamedDecl>(Made.Declaration)
                              ->getQualifiedNameAsString()
                        : std::string("?")))
                      .str());
      if (Made.bThrows &&
          (Index + 1 != Block.Instructions.size() || !bExceptional))
        Stats.add("throwing instruction that doesn't end its block with an "
                  "exceptional edge",
                  Made.Anchor);
      if (!Made.bThrows || Index + 1 != Block.Instructions.size() ||
          !bExceptional || Landing >= IR.Blocks.size())
        continue;
      // The landing: one `unwound`, on to where the exception goes; one with
      // nothing to unwind goes straight on.
      const CBlock &Land = IR.Blocks[Landing];
      unsigned To = Landing;
      if (Land.bLanding) {
        ++Stats.Landings;
        if (Land.Instructions.size() != 1 ||
            Land.Instructions[0].Op != EOp::Unwound ||
            Land.Successors.size() != 1)
          Stats.add("a landing that isn't one unwound", Made.Anchor);
        if (Land.Successors.size() != 1)
          continue;
        To = Land.Successors[0].Block;
      }
      // The rethrow ending a function-try-block's handler leaves the
      // function.
      const CXXTryStmt *Expected =
          Made.Source && isa<CXXTryStmt>(Made.Source) && Made.Op == EOp::Throw
              ? nullptr
              : expectedTry(IR, Context, Made.Source, Made.Context);
      TargetTry[iBlock] = Expected;
      const CBlock &Target = IR.Blocks[To];
      const bool bDispatch = Target.Terminator == ETerminator::Dispatch;
      if (Expected && (!bDispatch || Target.TerminatorStmt != Expected))
        Stats.add("an exceptional edge that misses its handler", Made.Anchor);
      if (!Expected && bDispatch)
        Stats.add("an exceptional edge into a handler that doesn't enclose it",
                  Made.Anchor);
    }
  }
  // The objects: every place a `decl` makes, but an exception object, which
  // has no lifetime in the IR (LOWERING.md §5.6).
  llvm::DenseMap<unsigned, unsigned> ObjectOf;
  std::vector<unsigned> Places;
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Made : Block.Instructions)
      if (Made.Op == EOp::Decl && Made.Target.Kind == EOperand::Place &&
          IR.Places[Made.Target.Id].Root != ERoot::Exception &&
          ObjectOf.try_emplace(Made.Target.Id, Places.size()).second)
        Places.push_back(Made.Target.Id);
  const unsigned nObjects = Places.size();
  Stats.Objects += nObjects;
  // An object listed in an `ends` or an `unwound` that no `decl` makes
  // anywhere (N7's phantoms), of whatever root; an exception object listed;
  // a destructor that isn't of the object's own class.
  // A destructor ends the members and bases of its object, which it doesn't
  // make.
  auto Listed = [&](const CInstruction &Made, unsigned Place) {
    const CPlace &Listed = IR.Places[Place];
    if (Listed.Root == ERoot::Exception)
      Stats.add("an exception object listed", Made.Anchor, placeIn(IR, Place));
    else if (Listed.Root == ERoot::This) {
      if (!isa_and_nonnull<CXXDestructorDecl>(IR.Owner) ||
          Listed.Path.size() != 1 ||
          (Listed.Path[0].Kind != EStep::Field &&
           Listed.Path[0].Kind != EStep::Base))
        Stats.add("listed but never made", Made.Anchor, placeIn(IR, Place));
    } else if (Listed.Root == ERoot::Heap) {
      // What a `new` made, which `delete` ends: never a frame's object.
    } else if (!ObjectOf.count(Place)) {
      // A local whose declaration no way reaches is in scope where a jump
      // passed over it (LOWERING.md §5.10): one of the root's own.
      const auto *Variable =
          dyn_cast_or_null<VarDecl>(static_cast<const Decl *>(Listed.Anchor));
      const auto *Function = Variable
                                 ? dyn_cast_or_null<CXXMethodDecl>(
                                       Variable->getParentFunctionOrMethod())
                                 : nullptr;
      if (Listed.Root != ERoot::Local || !Variable ||
          !Variable->isLocalVarDecl() ||
          (Variable->getParentFunctionOrMethod() !=
               dyn_cast_or_null<DeclContext>(const_cast<Decl *>(IR.Owner)) &&
           !(Function && Function->getParent()->isLambda())))
        Stats.add("listed but never made", Made.Anchor, placeIn(IR, Place));
    }
  };
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Made : Block.Instructions) {
      if (Made.Op == EOp::Unwound)
        for (const COperand &Place : Made.Operands)
          if (Place.Kind == EOperand::Place)
            Listed(Made, Place.Id);
      if (Made.Op != EOp::Ends)
        continue;
      for (const CEnd &End : Made.Ends) {
        if (End.Object.Kind != EOperand::Place)
          continue;
        const CPlace &Place = IR.Places[End.Object.Id];
        Listed(Made, End.Object.Id);
        const QualType Type = typeOf(IR, Place);
        if (Type.isNull() || !End.Destructor)
          continue;
        QualType Element = Type.getCanonicalType();
        while (const ArrayType *Array = Element->getAsArrayTypeUnsafe())
          Element = Array->getElementType().getCanonicalType();
        if (const auto *Class = Element->getAsCXXRecordDecl();
            Class && Class->hasDefinition() &&
            Class->getDefinition()->getDestructor() &&
            Class->getDefinition()->getDestructor()->getCanonicalDecl() !=
                End.Destructor->getCanonicalDecl())
          Stats.add("a destructor not of the object's class", Made.Anchor,
                    placeIn(IR, End.Object.Id));
      }
    }
  if (!nObjects)
    return;
  std::vector<bool> NeedsDestructor(nObjects);
  std::vector<bool> MustEnd(nObjects);
  std::vector<bool> bLocal(nObjects);
  std::vector<bool> bConstructed(nObjects);
  // A frame's own place: a local, a temporary.
  std::vector<bool> bFramePlace(nObjects);
  // A by-value parameter of the root: the caller's, which ends it.
  std::vector<bool> bParameter(nObjects);
  // A coroutine frame's object (a `decl` of kind 2): an exception that
  // leaves after the ramp leaves it to the frame.
  std::vector<bool> bFrame(nObjects);
  // A `decl kept` object: a static variable's, one it extends, a default's
  // temporary (N12): never listed, never required to end.
  std::vector<bool> bKept(nObjects);
  // Where each object is made: the statement and context of its `decl`.
  std::vector<std::pair<const Stmt *, unsigned>> MadeAt(nObjects);
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Made : Block.Instructions)
      if (Made.Op == EOp::Decl && Made.Target.Kind == EOperand::Place)
        if (const auto It = ObjectOf.find(Made.Target.Id);
            It != ObjectOf.end()) {
          if (Made.Kind == 2 || Made.Kind == 3)
            (Made.Kind == 2 ? bFrame : bKept)[It->second] = true;
          if (!MadeAt[It->second].first)
            MadeAt[It->second] = {Made.Source, Made.Context};
        }
  const bool bDefault = IR.Kind == ERootKind::DefaultArgument ||
                        IR.Kind == ERootKind::DefaultInitializer;
  for (unsigned iObject = 0; iObject < nObjects; ++iObject) {
    const CPlace &Place = IR.Places[Places[iObject]];
    const QualType Type = typeOf(IR, Place);
    NeedsDestructor[iObject] = hasDestructor(Type);
    bLocal[iObject] = Place.Root == ERoot::Local;
    if (const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(
            static_cast<const Decl *>(Place.Anchor));
        Parameter && bLocal[iObject] && Place.Path.empty())
      bParameter[iObject] =
          Parameter->getDeclContext() ==
          dyn_cast_or_null<DeclContext>(const_cast<Decl *>(IR.Owner));
    bFramePlace[iObject] =
        Place.Path.empty() &&
        (Place.Root == ERoot::Local || Place.Root == ERoot::Temporary);
    // Of a temporary of a class: made by a construction, a call's result, a
    // store into it or its parts.
    // A default's temporaries are made in its own root.
    const bool bOfDefault =
        Place.Context < IR.Contexts.size() &&
        (IR.Contexts[Place.Context].Kind == EContext::DefaultArgument ||
         IR.Contexts[Place.Context].Kind == EContext::DefaultInitializer);
    // Of a class that a constructor must make (not an aggregate braces
    // make, which can make nothing of an empty one).
    const auto *Class = Type.isNull() ? nullptr : Type->getAsCXXRecordDecl();
    bConstructed[iObject] =
        Place.Root == ERoot::Temporary && Class && Class->hasDefinition() &&
        Class->getDefinition()->hasUserDeclaredConstructor() &&
        !Class->getDefinition()->isAggregate() && !bOfDefault;
    // A default's temporaries are its use's, which ends them.
    MustEnd[iObject] =
        bFramePlace[iObject] &&
        !(bDefault && Place.Root == ERoot::Temporary && Place.Context == 0);
  }
  // Of a place, the objects it is in (itself, the wholes it is a part of).
  auto ObjectsUnder = [&](unsigned Place,
                          llvm::SmallVectorImpl<unsigned> &Found) {
    CPlace Whole = IR.Places[Place];
    for (;;) {
      for (unsigned iObject = 0; iObject < nObjects; ++iObject) {
        const CPlace &Other = IR.Places[Places[iObject]];
        if (Other.Root == Whole.Root && Other.Anchor == Whole.Anchor &&
            Other.Context == Whole.Context && Other.Path == Whole.Path)
          Found.push_back(iObject);
      }
      if (Whole.Path.empty())
        break;
      Whole.Path.pop_back();
    }
  };
  // An object leaves its state: on every way it was alive, it has ended.
  auto EndIt = [](uint8_t &At) {
    At = (At & (Unmade | Uninitialized)) | ((At & (Alive | Ended)) ? Ended : 0);
  };
  const unsigned nBlocks = IR.Blocks.size();
  // Of each register, the static place it designates (or whose address it
  // holds) when that is known: defined once, by a step, a `deref`, an `addr`
  // or a `move` of such a place, or by a `load` of a reference variable bound
  // once to one; ~0u otherwise. A step designates a part of its base, which
  // is in the objects the base is in.
  std::vector<unsigned> StaticOf(IR.RegisterSources.size(), ~0u);
  {
    std::vector<uint8_t> Definitions(StaticOf.size());
    llvm::DenseMap<unsigned, std::pair<unsigned, COperand>> Bound;
    for (const CBlock &Block : IR.Blocks)
      for (const CInstruction &Made : Block.Instructions) {
        if (Made.Result && Made.Result < Definitions.size() &&
            Definitions[Made.Result] < 2)
          ++Definitions[Made.Result];
        if (Made.Op == EOp::Store && Made.Target.Kind == EOperand::Place &&
            !Made.Operands.empty()) {
          auto &[Count, Value] = Bound[Made.Target.Id];
          ++Count;
          Value = Made.Operands[0];
        }
      }
    auto PlaceOf = [&](const COperand &Operand) {
      if (Operand.Kind == EOperand::Place || Operand.Kind == EOperand::Address)
        return Operand.Id;
      if (Operand.Kind == EOperand::Register && Operand.Id < StaticOf.size())
        return StaticOf[Operand.Id];
      return ~0u;
    };
    for (bool bChanged = true; bChanged;) {
      bChanged = false;
      for (const CBlock &Block : IR.Blocks)
        for (const CInstruction &Made : Block.Instructions) {
          if (!Made.Result || Made.Result >= StaticOf.size() ||
              Definitions[Made.Result] != 1 || StaticOf[Made.Result] != ~0u)
            continue;
          unsigned Place = ~0u;
          switch (Made.Op) {
          case EOp::Field:
          case EOp::Base:
          case EOp::Element:
          case EOp::Deref:
          case EOp::Addr:
            Place = PlaceOf(Made.Target);
            break;
          case EOp::Move:
            if (!Made.Operands.empty())
              Place = PlaceOf(Made.Operands[0]);
            break;
          case EOp::Load:
            if (Made.Target.Kind == EOperand::Place) {
              const CPlace &Slot = IR.Places[Made.Target.Id];
              const auto *Variable = dyn_cast_or_null<VarDecl>(
                  static_cast<const Decl *>(Slot.Anchor));
              if (Slot.Root == ERoot::Local && Slot.Path.empty() && Variable &&
                  Variable->getType()->isReferenceType())
                if (const auto It = Bound.find(Made.Target.Id);
                    It != Bound.end() && It->second.first == 1)
                  Place = PlaceOf(It->second.second);
            }
            break;
          default:
            break;
          }
          if (Place != ~0u) {
            StaticOf[Made.Result] = Place;
            bChanged = true;
          }
        }
    }
  }
  // The edges back into a loop (to a block on the depth-first path to
  // them), each with the objects made in its loop: the blocks that reach
  // its source without passing its target.
  llvm::DenseMap<std::pair<unsigned, unsigned>, llvm::BitVector> MadeAgain;
  {
    std::vector<llvm::SmallVector<unsigned, 2>> Predecessors(nBlocks);
    for (unsigned Block = 0; Block < nBlocks; ++Block)
      for (const CEdge &Edge : IR.Blocks[Block].Successors)
        Predecessors[Edge.Block].push_back(Block);
    std::vector<llvm::SmallVector<unsigned, 2>> DeclaredIn(nBlocks);
    for (unsigned Block = 0; Block < nBlocks; ++Block)
      for (const CInstruction &Made : IR.Blocks[Block].Instructions)
        if (Made.Op == EOp::Decl && Made.Target.Kind == EOperand::Place)
          if (const auto It = ObjectOf.find(Made.Target.Id);
              It != ObjectOf.end())
            DeclaredIn[Block].push_back(It->second);
    std::vector<uint8_t> Visit(nBlocks);
    llvm::SmallVector<std::pair<unsigned, unsigned>, 32> Stack;
    Stack.push_back({IR.Entry, 0});
    Visit[IR.Entry] = 1;
    while (!Stack.empty()) {
      auto &[Block, Next] = Stack.back();
      const auto &Successors = IR.Blocks[Block].Successors;
      if (Next == Successors.size()) {
        Visit[Block] = 2;
        Stack.pop_back();
        continue;
      }
      const unsigned To = Successors[Next++].Block;
      if (Visit[To] == 1) {
        const unsigned From = Block;
        llvm::BitVector Loop(nObjects);
        llvm::BitVector In(nBlocks);
        llvm::SmallVector<unsigned, 16> Work{To};
        In.set(To);
        if (!In.test(From)) {
          In.set(From);
          Work.push_back(From);
        }
        while (!Work.empty()) {
          const unsigned At = Work.pop_back_val();
          for (const unsigned Object : DeclaredIn[At])
            Loop.set(Object);
          if (At == To)
            continue;
          for (const unsigned Predecessor : Predecessors[At])
            if (!In.test(Predecessor)) {
              In.set(Predecessor);
              Work.push_back(Predecessor);
            }
        }
        MadeAgain[{From, To}] = std::move(Loop);
      } else if (!Visit[To]) {
        Visit[To] = 1;
        Stack.push_back({To, 0});
      }
    }
  }
  // A forward dataflow of the possible states.
  std::vector<std::vector<uint8_t>> In(nBlocks);
  std::vector<bool> Reached(nBlocks);
  In[IR.Entry].assign(nObjects, Unmade | Uninitialized);
  Reached[IR.Entry] = true;
  auto Apply = [&](const CInstruction &Made, std::vector<uint8_t> &State,
                   bool bReport) {
    // USE WHILE ALIVE: what an instruction reads, writes or gives names an
    // object between its making and its end, on every way here. What
    // makes it (a construction, a call's result, a store that initializes,
    // a closure, a default, a catch parameter) may come before its `decl`;
    // a local may be used on a way that skipped its declaration (§5.10).
    if (bReport && Made.Op != EOp::Decl && Made.Op != EOp::Ends &&
        Made.Op != EOp::Unwound && Made.Op != EOp::EndLife &&
        Made.Op != EOp::Param && Made.Op != EOp::CatchParam &&
        Made.Op != EOp::InitDone) {
      const bool bMakes = Made.Op == EOp::Construct || Made.Op == EOp::Call ||
                          Made.Op == EOp::MkClosure ||
                          Made.Op == EOp::Default ||
                          (Made.Op == EOp::Store &&
                           static_cast<EStore>(Made.Kind) != EStore::Assign);
      auto Check = [&](const COperand &Operand, bool bTarget) {
        unsigned Place = Operand.Id;
        if (Operand.Kind == EOperand::Register)
          Place = Operand.Id < StaticOf.size() ? StaticOf[Operand.Id] : ~0u;
        else if (Operand.Kind != EOperand::Place &&
                 Operand.Kind != EOperand::Object &&
                 Operand.Kind != EOperand::Address)
          return;
        if (Place == ~0u)
          return;
        llvm::SmallVector<unsigned, 2> Found;
        ObjectsUnder(Place, Found);
        for (const unsigned Object : Found) {
          // Made again (in a loop, after its end): not a use.
          if (!bFramePlace[Object] || (bTarget && bMakes))
            continue;
          ++Stats.Uses;
          if (State[Object] & Ended)
            Stats.add("used where it may have ended", Made.Anchor,
                      placeIn(IR, Places[Object]));
          // A default member initializer's use is given the object it
          // initializes.
          else if ((State[Object] & Unmade) && !bLocal[Object] &&
                   Made.Op != EOp::Default)
            Stats.add("used where it may not have been made", Made.Anchor,
                      placeIn(IR, Places[Object]));
        }
      };
      Check(Made.Target, true);
      for (const COperand &Operand : Made.Operands)
        Check(Operand, false);
    }
    // What gives an object its value: it is constructed.
    if ((Made.Op == EOp::Construct || Made.Op == EOp::Call ||
         Made.Op == EOp::Store || Made.Op == EOp::MkClosure ||
         Made.Op == EOp::Default || Made.Op == EOp::CatchParam) &&
        Made.Target.Kind == EOperand::Place) {
      llvm::SmallVector<unsigned, 2> Found;
      ObjectsUnder(Made.Target.Id, Found);
      for (const unsigned Object : Found)
        State[Object] &= ~Uninitialized;
    }
    // An exception's way: the places it leaves hold no object.
    if (Made.Op == EOp::Unwound) {
      for (const COperand &Place : Made.Operands)
        if (const auto It = ObjectOf.find(Place.Id);
            Place.Kind == EOperand::Place && It != ObjectOf.end())
          EndIt(State[It->second]);
      return;
    }
    if (Made.Op == EOp::Ends) {
      for (const CEnd &End : Made.Ends) {
        if (End.Object.Kind != EOperand::Place)
          continue;
        const auto It = ObjectOf.find(End.Object.Id);
        if (It == ObjectOf.end())
          continue;
        const unsigned Object = It->second;
        uint8_t &At = State[Object];
        if (bReport && bKept[Object])
          Stats.add("a kept object listed", Made.Anchor,
                    placeIn(IR, End.Object.Id));
        // A local whose declaration a jump passed over ends with its scope
        // (LOWERING.md §5.10); anything else listed on every way must have
        // been made.
        if (bReport && !End.bMaybe && !bLocal[Object] && (At & Unmade))
          Stats.add("listed where it may not have been made", Made.Anchor,
                    placeIn(IR, End.Object.Id));
        // No way ends an object twice, "if made" or not: a way that ended
        // it and didn't make it again since (a making in a later iteration
        // of a loop is another object, LOWERING.md §5.10).
        if (bReport && (At & Ended))
          Stats.add(End.bMaybe ? "listed \"if made\" where it may have ended"
                               : "ended where it may have ended",
                    Made.Anchor, placeIn(IR, End.Object.Id));
        if (bReport && NeedsDestructor[Object] && !End.Destructor &&
            (At & Alive))
          Stats.add("ended without its destructor", Made.Anchor,
                    placeIn(IR, End.Object.Id));
        EndIt(At);
      }
      return;
    }
    if (Made.Op != EOp::Decl || Made.Target.Kind != EOperand::Place)
      return;
    const auto It = ObjectOf.find(Made.Target.Id);
    if (It == ObjectOf.end())
      return;
    const unsigned Object = It->second;
    uint8_t &At = State[Object];
    // A kept object (a static variable's) is made once, whatever the `once`
    // branch looks like to a dataflow.
    if (bReport && !bKept[Object] && (At & Alive))
      Stats.add("made again while it may be alive", Made.Anchor,
                placeIn(IR, Made.Target.Id));
    if (bReport && bConstructed[Object] && (At & Uninitialized))
      Stats.add("made without being constructed", Made.Anchor,
                placeIn(IR, Made.Target.Id));
    At = Alive | (At & Uninitialized);
  };
  // THE LANDING'S SET: exactly the frame places that may be alive before
  // the throwing instruction and whose scopes the exception leaves: made
  // within the `try` it goes to (to the root's exit: every one). A
  // coroutine frame's objects are the frame's (not asked).
  auto CheckLanding = [&](unsigned iBlock, const std::vector<uint8_t> &Before) {
    const CBlock &Block = IR.Blocks[iBlock];
    const auto Target = TargetTry.find(iBlock);
    if (Target == TargetTry.end() || Block.Instructions.empty())
      return;
    const CInstruction &Thrower = Block.Instructions.back();
    llvm::DenseSet<unsigned> Listed;
    for (const CEdge &Edge : Block.Successors)
      if (Edge.Kind == EEdge::Exception && IR.Blocks[Edge.Block].bLanding)
        for (const CInstruction &Made : IR.Blocks[Edge.Block].Instructions)
          if (Made.Op == EOp::Unwound)
            for (const COperand &Place : Made.Operands)
              if (const auto It = ObjectOf.find(Place.Id); It != ObjectOf.end())
                Listed.insert(It->second);
    for (unsigned Object = 0; Object < nObjects; ++Object) {
      if (!bFramePlace[Object] || bFrame[Object] || bParameter[Object])
        continue;
      bool bLeaves = !bKept[Object] && (Before[Object] & Alive);
      if (bLeaves && Target->second)
        bLeaves =
            isWithin(IR, Context, MadeAt[Object].first, MadeAt[Object].second,
                     Target->second->getTryBlock());
      if (bLeaves && !Listed.contains(Object))
        Stats.add("a landing that doesn't unwind a place it leaves",
                  Thrower.Anchor, placeIn(IR, Places[Object]));
      if (!bLeaves && Listed.contains(Object))
        Stats.add("a landing that unwinds a place it doesn't leave",
                  Thrower.Anchor, placeIn(IR, Places[Object]));
    }
  };
  // Every block once in order, then those whose start changed; then one
  // pass that reports. Along an edge back into a loop, what the loop makes
  // is made again in the next iteration: what has ended there is not made
  // yet.
  llvm::SmallVector<unsigned, 32> Work;
  for (unsigned Block = nBlocks; Block-- > 0;)
    Work.push_back(Block);
  llvm::BitVector Queued(nBlocks, true);
  while (!Work.empty()) {
    const unsigned Block = Work.pop_back_val();
    Queued.reset(Block);
    if (!Reached[Block])
      continue;
    std::vector<uint8_t> State = In[Block];
    std::vector<uint8_t> Before;
    const auto &Instructions = IR.Blocks[Block].Instructions;
    for (unsigned Index = 0; Index < Instructions.size(); ++Index) {
      // (A throw does nothing it could throw before.)
      if (Index + 1 == Instructions.size() && Instructions[Index].bThrows &&
          Instructions[Index].Op != EOp::Throw)
        Before = State;
      Apply(Instructions[Index], State, false);
    }
    for (const CEdge &Edge : IR.Blocks[Block].Successors) {
      std::vector<uint8_t> Out = State;
      // An exception from the last instruction: before or after what it
      // did.
      if (Edge.Kind == EEdge::Exception && !Before.empty())
        for (unsigned Object = 0; Object < nObjects; ++Object)
          Out[Object] |= Before[Object];
      if (const auto Again = MadeAgain.find({Block, Edge.Block});
          Again != MadeAgain.end())
        for (const unsigned Object : Again->second.set_bits())
          if (Out[Object] & Ended)
            Out[Object] = (Out[Object] & ~Ended) | Unmade;
      bool bChanged = false;
      if (!Reached[Edge.Block]) {
        Reached[Edge.Block] = true;
        In[Edge.Block] = Out;
        bChanged = true;
      } else
        for (unsigned Object = 0; Object < nObjects; ++Object)
          if ((In[Edge.Block][Object] | Out[Object]) !=
              In[Edge.Block][Object]) {
            In[Edge.Block][Object] |= Out[Object];
            bChanged = true;
          }
      if (bChanged && !Queued.test(Edge.Block)) {
        Queued.set(Edge.Block);
        Work.push_back(Edge.Block);
      }
    }
  }
  for (unsigned Block = 0; Block < nBlocks; ++Block) {
    if (!Reached[Block])
      continue;
    std::vector<uint8_t> State = In[Block];
    const auto &Instructions = IR.Blocks[Block].Instructions;
    for (unsigned Index = 0; Index < Instructions.size(); ++Index) {
      if (Index + 1 == Instructions.size() && Instructions[Index].bThrows)
        CheckLanding(Block, State);
      Apply(Instructions[Index], State, true);
    }
    const ETerminator Terminator = IR.Blocks[Block].Terminator;
    if (Terminator != ETerminator::Return && Terminator != ETerminator::Unwind)
      continue;
    for (unsigned Object = 0; Object < nObjects; ++Object) {
      if (!MustEnd[Object] || bKept[Object] || !(State[Object] & Alive))
        continue;
      // A frame's object leaves with the frame.
      if (bFrame[Object] && Terminator == ETerminator::Unwind)
        continue;
      Stats.add("never ends",
                MadeAt[Object].first ? MadeAt[Object].first->getBeginLoc()
                                     : SourceLocation(),
                placeIn(IR, Places[Object]));
    }
  }
}

} // namespace clang::tidy::malterlib::flow
