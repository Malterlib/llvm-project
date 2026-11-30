//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "FlowVerify.h"
#include "clang/AST/ASTContext.h"
#include "clang/AST/DeclCXX.h"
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

void verifyIR(const CFunctionIR &IR, bool bExceptions, CVerifyStats &Stats) {
  ++Stats.Roots;
  // The throwing instructions: each the last of its block, which has an
  // exceptional edge.
  for (const CBlock &Block : IR.Blocks) {
    const bool bExceptional = llvm::any_of(Block.Successors, [](CEdge Edge) {
      return Edge.Kind == EEdge::Exception;
    });
    for (unsigned Index = 0; Index < Block.Instructions.size(); ++Index) {
      const CInstruction &Made = Block.Instructions[Index];
      bool bCan = false;
      switch (Made.Op) {
      case EOp::Call:
        // Through a value the IR doesn't keep the type of, or of no
        // declaration (an atomic operation): not asked.
        bCan = static_cast<ECall>(Made.Kind) != ECall::Indirect &&
               Made.Declaration &&
               canThrow(dyn_cast<FunctionDecl>(Made.Declaration));
        break;
      case EOp::Construct:
        bCan = canThrow(dyn_cast_or_null<FunctionDecl>(Made.Declaration));
        break;
      case EOp::Dtor:
        // Not asked: a destruction on an exception's way that throws
        // terminates, so only those on normal paths have the edge.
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
    }
  }
  // The objects: every place a `decl` makes.
  llvm::DenseMap<unsigned, unsigned> ObjectOf;
  std::vector<unsigned> Places;
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Made : Block.Instructions)
      if (Made.Op == EOp::Decl && Made.Target.Kind == EOperand::Place &&
          ObjectOf.try_emplace(Made.Target.Id, Places.size()).second)
        Places.push_back(Made.Target.Id);
  const unsigned nObjects = Places.size();
  Stats.Objects += nObjects;
  if (!nObjects)
    return;
  // Of each object, the objects that are its parts (a member or element
  // made in braces), which its making ends as objects of their own.
  std::vector<llvm::SmallVector<unsigned, 2>> Parts(nObjects);
  for (unsigned iPart = 0; iPart < nObjects; ++iPart) {
    CPlace Whole = IR.Places[Places[iPart]];
    while (!Whole.Path.empty()) {
      Whole.Path.pop_back();
      for (unsigned iWhole = 0; iWhole < nObjects; ++iWhole) {
        const CPlace &Other = IR.Places[Places[iWhole]];
        if (Other.Root == Whole.Root && Other.Anchor == Whole.Anchor &&
            Other.Context == Whole.Context && Other.Path == Whole.Path)
          Parts[iWhole].push_back(iPart);
      }
    }
  }
  std::vector<bool> NeedsDestructor(nObjects);
  std::vector<bool> MustEnd(nObjects);
  std::vector<bool> bException(nObjects);
  std::vector<bool> bLocal(nObjects);
  // A coroutine frame's object (a `decl` of kind 2): an exception that
  // leaves after the ramp leaves it to the frame.
  std::vector<bool> bFrame(nObjects);
  std::vector<bool> bStatic(nObjects);
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Made : Block.Instructions)
      if (Made.Op == EOp::Decl && (Made.Kind == 2 || Made.Kind == 3) &&
          Made.Target.Kind == EOperand::Place)
        if (const auto It = ObjectOf.find(Made.Target.Id); It != ObjectOf.end())
          (Made.Kind == 2 ? bFrame : bStatic)[It->second] = true;
  const bool bDefault = IR.Kind == ERootKind::DefaultArgument ||
                        IR.Kind == ERootKind::DefaultInitializer;
  for (unsigned iObject = 0; iObject < nObjects; ++iObject) {
    const CPlace &Place = IR.Places[Places[iObject]];
    NeedsDestructor[iObject] = hasDestructor(typeOf(IR, Place));
    bException[iObject] = Place.Root == ERoot::Exception;
    bLocal[iObject] = Place.Root == ERoot::Local;
    // A default's temporaries are its use's, which ends them.
    MustEnd[iObject] =
        (Place.Root == ERoot::Local || Place.Root == ERoot::Temporary ||
         Place.Root == ERoot::Exception) &&
        !(bDefault && Place.Root == ERoot::Temporary && Place.Context == 0);
  }
  // A forward dataflow of the possible states.
  const unsigned nBlocks = IR.Blocks.size();
  std::vector<std::vector<uint8_t>> In(nBlocks);
  std::vector<bool> Reached(nBlocks);
  In[IR.Entry].assign(nObjects, Unmade);
  Reached[IR.Entry] = true;
  auto Apply = [&](const CInstruction &Made, std::vector<uint8_t> &State,
                   bool bReport) {
    if (Made.Target.Kind != EOperand::Place)
      return;
    const auto It = ObjectOf.find(Made.Target.Id);
    if (It == ObjectOf.end())
      return;
    const unsigned Object = It->second;
    uint8_t &At = State[Object];
    const bool bMaybe = Made.Kind == 1;
    switch (Made.Op) {
    case EOp::Decl:
      if (bReport && (At & (Alive | Destroyed)))
        Stats.add("made again while it may be alive", Made.Anchor,
                  placeIn(IR, Made.Target.Id));
      At = Alive;
      for (const unsigned Part : Parts[Object])
        if (State[Part] & (Alive | Destroyed))
          State[Part] = (State[Part] & ~(Alive | Destroyed)) | Ended;
      break;
    case EOp::Dtor:
      if (bReport && !bMaybe && (At & Unmade))
        Stats.add("destroyed where it may not have been made", Made.Anchor,
                  placeIn(IR, Made.Target.Id));
      if (bReport && !bMaybe && (At & (Ended | Destroyed)))
        Stats.add("destroyed where it may have been destroyed or ended",
                  Made.Anchor, placeIn(IR, Made.Target.Id));
      if (At & Alive)
        At = (At & ~Alive) | Destroyed;
      break;
    case EOp::EndLife:
      // The program's own end of a lifetime (an explicit destructor call):
      // a placement `new` may make the object again, and the language's end
      // still comes, which the lowering is checked on.
      break;
    case EOp::ScopeEnd:
    case EOp::Expire:
      // A local whose declaration a jump passed over ends with its scope
      // (LOWERING.md §5.10); anything else must have been made.
      if (bReport && !bMaybe && !bLocal[Object] && (At & Unmade))
        Stats.add("ended where it may not have been made", Made.Anchor,
                  placeIn(IR, Made.Target.Id));
      if (bReport && !bMaybe && (At & Ended))
        Stats.add("ended where it may have ended", Made.Anchor,
                  placeIn(IR, Made.Target.Id));
      if (bReport && NeedsDestructor[Object] && (At & Alive))
        Stats.add("ended without its destructor", Made.Anchor,
                  placeIn(IR, Made.Target.Id));
      At = (At & Unmade) | ((At & (Alive | Destroyed | Ended)) ? Ended : 0);
      if (!At)
        At = Ended;
      break;
    default:
      break;
    }
  };
  // Every block once in order, then those whose start changed; then one
  // pass that reports.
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
    for (const CInstruction &Made : IR.Blocks[Block].Instructions)
      Apply(Made, State, false);
    for (const CEdge &Edge : IR.Blocks[Block].Successors) {
      bool bChanged = false;
      if (!Reached[Edge.Block]) {
        Reached[Edge.Block] = true;
        In[Edge.Block] = State;
        bChanged = true;
      } else
        for (unsigned Object = 0; Object < nObjects; ++Object)
          if ((In[Edge.Block][Object] | State[Object]) !=
              In[Edge.Block][Object]) {
            In[Edge.Block][Object] |= State[Object];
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
    for (const CInstruction &Made : IR.Blocks[Block].Instructions)
      Apply(Made, State, true);
    const ETerminator Terminator = IR.Blocks[Block].Terminator;
    if (Terminator != ETerminator::Return && Terminator != ETerminator::Unwind)
      continue;
    for (unsigned Object = 0; Object < nObjects; ++Object) {
      // A temporary a static variable extends never ends.
      if (!MustEnd[Object] || bStatic[Object] ||
          !(State[Object] & (Alive | Destroyed)))
        continue;
      // An exception object leaves with its exception.
      if ((bException[Object] || bFrame[Object]) &&
          Terminator == ETerminator::Unwind)
        continue;
      const CPlace &Place = IR.Places[Places[Object]];
      SourceLocation At;
      for (const CBlock &Each : IR.Blocks)
        for (const CInstruction &Made : Each.Instructions)
          if (Made.Op == EOp::Decl && Made.Target.Kind == EOperand::Place &&
              Made.Target.Id == Places[Object] && At.isInvalid())
            At = Made.Anchor;
      Stats.add(Place.Path.empty() ? "never ends" : "a part that never ends",
                At, placeIn(IR, Places[Object]));
    }
  }
}

} // namespace clang::tidy::malterlib::flow
