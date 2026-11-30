//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "FlowIR.h"
#include "clang/AST/CXXInheritance.h"
#include "clang/AST/DeclCXX.h"
#include "clang/AST/DeclTemplate.h"
#include "clang/AST/Expr.h"
#include "clang/AST/ExprCXX.h"
#include "clang/AST/ParentMapContext.h"
#include "clang/Basic/SourceManager.h"
#include "llvm/ADT/Twine.h"

// Every switch over a kind lists all of them, no default.
#pragma clang diagnostic error "-Wswitch"

namespace clang::tidy::malterlib::flow {

unsigned CFunctionIR::place(const CPlace &Place) {
  std::vector<uintptr_t> Key{static_cast<uintptr_t>(Place.Root),
                             reinterpret_cast<uintptr_t>(Place.Anchor),
                             Place.Context};
  for (const CStep &Step : Place.Path) {
    Key.push_back(static_cast<uintptr_t>(Step.Kind));
    Key.push_back(reinterpret_cast<uintptr_t>(Step.Declaration));
    Key.push_back(static_cast<uintptr_t>(Step.Index + 1));
  }
  const auto [It, Inserted] = PlaceIds.try_emplace(std::move(Key), Places.size());
  if (Inserted) {
    Places.push_back(Place);
    if (Place.Root == ERoot::Temporary || Place.Root == ERoot::Heap ||
        Place.Root == ERoot::Exception)
      RootNumbers.try_emplace({Place.Anchor, Place.Context},
                              RootNumbers.size() + 1);
  }
  return It->second;
}

unsigned CFunctionIR::registerOf(const Stmt *Source, bool bPlaces) {
  RegisterSources.push_back(Source);
  RegisterPlaces.push_back(bPlaces);
  return RegisterSources.size() - 1;
}

unsigned CFunctionIR::block() {
  Blocks.emplace_back();
  return Blocks.size() - 1;
}

/// The name of \p D, for the dump.
static std::string nameOf(const Decl *D) {
  if (!D)
    return "*";
  if (isa<BlockDecl>(D))
    return "<block>";
  if (const auto *Named = dyn_cast<NamedDecl>(D)) {
    std::string Name = Named->getNameAsString();
    if (!Name.empty())
      return Name;
    if (const auto *Parameter = dyn_cast<ParmVarDecl>(Named))
      return "#param" + std::to_string(Parameter->getFunctionScopeIndex());
    if (const auto *Field = dyn_cast<FieldDecl>(Named)) {
      // A closure's member by what it captures.
      if (const auto *Closure = dyn_cast<CXXRecordDecl>(Field->getParent());
          Closure && Closure->isLambda()) {
        llvm::DenseMap<const ValueDecl *, FieldDecl *> Captures;
        FieldDecl *This = nullptr;
        Closure->getCaptureFields(Captures, This);
        if (Field == This)
          return "this";
        for (const auto &[Captured, Member] : Captures)
          if (Member == Field)
            return Captured->getNameAsString();
      }
      return "#" + std::to_string(Field->getFieldIndex());
    }
    return "<anonymous>";
  }
  return "?";
}

/// Whether printing \p Type as a tree takes more than \p Budget nodes, which
/// it decrements: a walk with an early exit, so never exponential.
static bool largerThan(QualType Type, int &Budget);
static bool largerThan(llvm::ArrayRef<TemplateArgument> Arguments,
                       int &Budget) {
  for (const TemplateArgument &Argument : Arguments) {
    if (--Budget < 0)
      return true;
    if (Argument.getKind() == TemplateArgument::Type &&
        largerThan(Argument.getAsType(), Budget))
      return true;
    if (Argument.getKind() == TemplateArgument::Pack &&
        largerThan(Argument.pack_elements(), Budget))
      return true;
  }
  return false;
}
static bool largerThan(QualType Type, int &Budget) {
  if (Type.isNull())
    return false;
  if (--Budget < 0)
    return true;
  const clang::Type *Node = Type.getTypePtr();
  if (const auto *Pointee = Node->getPointeeOrArrayElementType();
      Pointee && Pointee != Node)
    return largerThan(QualType(Pointee, 0), Budget);
  if (const auto *Function = Node->getAs<FunctionProtoType>()) {
    if (largerThan(Function->getReturnType(), Budget))
      return true;
    for (const QualType Parameter : Function->getParamTypes())
      if (largerThan(Parameter, Budget))
        return true;
    return false;
  }
  if (const auto *Specialization =
          dyn_cast_or_null<ClassTemplateSpecializationDecl>(
              Node->getAsCXXRecordDecl()))
    return largerThan(Specialization->getTemplateArgs().asArray(), Budget);
  return false;
}

std::string dumpName(const Decl *D) {
  const auto *Named = dyn_cast_or_null<NamedDecl>(D);
  if (!Named)
    return "?";
  int Budget = 4096;
  bool bLarge = false;
  for (const DeclContext *Context = Named->getDeclContext(); Context && !bLarge;
       Context = Context->getParent())
    if (const auto *Specialization =
            dyn_cast<ClassTemplateSpecializationDecl>(Context))
      bLarge = largerThan(Specialization->getTemplateArgs().asArray(), Budget);
  if (!bLarge)
    return Named->getQualifiedNameAsString();
  // The names alone, a specialization's arguments as `<…>`.
  llvm::SmallVector<std::string, 4> Parts{Named->getNameAsString()};
  for (const DeclContext *Context = Named->getDeclContext(); Context;
       Context = Context->getParent())
    if (const auto *Each = dyn_cast<NamedDecl>(Context))
      Parts.push_back(
          Each->getNameAsString() +
          (isa<ClassTemplateSpecializationDecl>(Each) ? "<…>" : ""));
  std::string Text;
  for (auto It = Parts.rbegin(); It != Parts.rend(); ++It)
    Text += (Text.empty() ? "" : "::") + *It;
  return Text;
}

/// The qualified name of \p D, for the dump.
static std::string qualifiedNameOf(const Decl *D) { return dumpName(D); }

std::string placeText(const CFunctionIR &IR, unsigned Id) {
  return placeText(IR, IR.Places[Id]);
}

std::string placeText(const CFunctionIR &IR, const CPlace &Place) {
  std::string Text;
  // A temporary, a heap object, an exception by its number and what makes
  // it; a literal by what it is.
  auto Anchored = [&](llvm::StringRef Root) {
    Text = Root.str();
    const auto *S = static_cast<const Stmt *>(Place.Anchor);
    if (const auto It = IR.RootNumbers.find({Place.Anchor, Place.Context});
        It != IR.RootNumbers.end())
      Text += "#" + std::to_string(It->second);
    Text += "(";
    Text += S ? S->getStmtClassName() : "?";
    Text += ")";
  };
  // A coroutine's copy of a parameter has the parameter's name; a
  // decomposition is named by its bindings.
  auto LocalName = [](const Decl *D) {
    std::string Name = nameOf(D);
    if (const auto *Decomposition = dyn_cast_or_null<DecompositionDecl>(D)) {
      Name = "[";
      for (const BindingDecl *Binding : Decomposition->bindings())
        Name += (Name.size() > 1 ? "," : "") + Binding->getNameAsString();
      return Name + "]";
    }
    const auto *Variable = dyn_cast_or_null<VarDecl>(D);
    if (Variable && !isa<ParmVarDecl>(Variable) && Variable->isImplicit())
      if (const auto *Function =
              dyn_cast<FunctionDecl>(Variable->getDeclContext()))
        for (const ParmVarDecl *Parameter : Function->parameters())
          if (Parameter->getName() == Variable->getName())
            return Name + "'";
    return Name;
  };
  switch (Place.Root) {
  case ERoot::Local:
    Text = "Local(" + LocalName(static_cast<const Decl *>(Place.Anchor)) + ")";
    break;
  case ERoot::ParamReferent:
    Text = "ParamReferent(" + nameOf(static_cast<const Decl *>(Place.Anchor)) +
           ")";
    break;
  case ERoot::This:
    Text = "This";
    break;
  case ERoot::Global:
    Text = "Global(" + nameOf(static_cast<const Decl *>(Place.Anchor)) + ")";
    break;
  case ERoot::ThreadLocal:
    Text = "ThreadLocal(" + nameOf(static_cast<const Decl *>(Place.Anchor)) +
           ")";
    break;
  case ERoot::StaticLiteral:
    Anchored("StaticLiteral");
    break;
  case ERoot::Temporary:
    Anchored("Temporary");
    break;
  case ERoot::Heap:
    Anchored("Heap");
    break;
  case ERoot::Captured:
    Text = "Captured(" + nameOf(static_cast<const Decl *>(Place.Anchor)) + ")";
    break;
  case ERoot::ReturnSlot:
    Text = "ReturnSlot";
    break;
  case ERoot::Exception:
    Anchored("Exception");
    break;
  }
  for (const CStep &Step : Place.Path)
    switch (Step.Kind) {
    case EStep::Field:
      Text += ".Field(" + nameOf(Step.Declaration) + ")";
      break;
    case EStep::Base:
      Text += ".Base(" + nameOf(Step.Declaration) + ")";
      break;
    case EStep::Element:
      Text += Step.Index < 0 ? std::string(".Elem(*)")
                             : ".Elem(" + std::to_string(Step.Index) + ")";
      break;
    case EStep::Deref:
      Text += ".Deref";
      break;
    case EStep::Any:
      // Past the solver's path limit: somewhere inside the prefix, or
      // (index 1) somewhere reached from it through a pointer.
      Text += Step.Index > 0 ? ".Any(held)" : ".Any";
      break;
    }
  return Text;
}

std::string operandText(const CFunctionIR &IR, const COperand &Operand) {
  switch (Operand.Kind) {
  case EOperand::None:
    return "-";
  case EOperand::Place:
    return placeText(IR, Operand.Id);
  case EOperand::Register:
    return "%" + std::to_string(Operand.Id);
  case EOperand::Address:
    return "&" + placeText(IR, Operand.Id);
  case EOperand::Null:
    return "null";
  case EOperand::Function:
    return "fn " + qualifiedNameOf(Operand.Function);
  case EOperand::Number:
    return "num";
  case EOperand::Unknown:
    return "unknown";
  case EOperand::Object:
    return "obj " + placeText(IR, Operand.Id);
  }
  return "?";
}

llvm::StringRef opName(EOp Op) {
  switch (Op) {
  case EOp::Field:
    return "field";
  case EOp::Base:
    return "base";
  case EOp::Element:
    return "elem";
  case EOp::Deref:
    return "deref";
  case EOp::Addr:
    return "addr";
  case EOp::Load:
    return "load";
  case EOp::Store:
    return "store";
  case EOp::Call:
    return "call";
  case EOp::Construct:
    return "construct";
  case EOp::Pointer:
    return "ptr";
  case EOp::PtrAdd:
    return "ptradd";
  case EOp::Compute:
    return "compute";
  case EOp::Move:
    return "move";
  case EOp::MkClosure:
    return "mkclosure";
  case EOp::Suspend:
    return "suspend";
  case EOp::Ret:
    return "ret";
  case EOp::Coret:
    return "coret";
  case EOp::RampRet:
    return "rampret";
  case EOp::Throw:
    return "throw";
  case EOp::InitDone:
    return "initdone";
  case EOp::Decl:
    return "decl";
  case EOp::Ends:
    return "ends";
  case EOp::Unwound:
    return "unwound";
  case EOp::EndLife:
    return "endlife";
  case EOp::Param:
    return "param";
  case EOp::CatchParam:
    return "catchparam";
  case EOp::FormFn:
    return "formfn";
  case EOp::Default:
    return "default";
  case EOp::Point:
    return "point";
  case EOp::Unknown:
    return "unknown";
  }
  return "?";
}

/// The kind of \p Instruction, after its operation, as the dump shows it.
static std::string kindText(const CInstruction &Instruction) {
  switch (Instruction.Op) {
  case EOp::Store:
    switch (static_cast<EStore>(Instruction.Kind)) {
    case EStore::Init:
      return "init";
    case EStore::Assign:
      return "assign";
    case EStore::Bind:
      return "bind";
    }
    break;
  case EOp::Call:
    switch (static_cast<ECall>(Instruction.Kind)) {
    case ECall::Direct:
      return "direct";
    case ECall::Virtual:
      return "virtual";
    case ECall::Indirect:
      return "indirect";
    case ECall::Language:
      return "language";
    }
    break;
  case EOp::Pointer:
    switch (static_cast<EPointer>(Instruction.Kind)) {
    case EPointer::Base:
      return "base";
    case EPointer::Derived:
      return "derived";
    case EPointer::Bits:
      return "bits";
    case EPointer::Const:
      return "const";
    case EPointer::Unconst:
      return "unconst";
    case EPointer::FromInt:
      return "fromint";
    case EPointer::ToInt:
      return "toint";
    case EPointer::Dynamic:
      return "dynamic";
    case EPointer::OrNull:
      return "ornull";
    }
    break;
  case EOp::Suspend:
    switch (static_cast<ESuspend>(Instruction.Kind)) {
    case ESuspend::Initial:
      return "initial";
    case ESuspend::Await:
      return "await";
    case ESuspend::Yield:
      return "yield";
    case ESuspend::Final:
      return "final";
    }
    break;
  case EOp::Construct:
    switch (static_cast<EConstruct>(Instruction.Kind)) {
    case EConstruct::Plain:
      return "";
    case EConstruct::Delegating:
      return "delegating";
    case EConstruct::Inherited:
      return "inherited";
    }
    break;
  case EOp::Compute:
    switch (static_cast<ECompute>(Instruction.Kind)) {
    case ECompute::Other:
      return "";
    case ECompute::Equal:
      return "eq";
    case ECompute::NotEqual:
      return "ne";
    case ECompute::Not:
      return "not";
    case ECompute::Truth:
      return "truth";
    }
    break;
  case EOp::MkClosure:
    return static_cast<EClosure>(Instruction.Kind) == EClosure::Leaves
               ? "leaves"
               : "";
  case EOp::Ends:
    // Of a destruction while suspended; the caller's (a by-value
    // parameter's).
    return Instruction.Kind == 1   ? "destroying"
           : Instruction.Kind == 2 ? "caller"
                                   : "";
  case EOp::Decl:
    // An object the frame ends, or one this root doesn't end.
    return Instruction.Kind == 2   ? "frame"
           : Instruction.Kind == 3 ? "kept"
                                   : "";
  case EOp::Field:
  case EOp::Base:
  case EOp::Element:
  case EOp::Deref:
  case EOp::Addr:
  case EOp::Load:
  case EOp::PtrAdd:
  case EOp::Move:
  case EOp::Ret:
  case EOp::Coret:
  case EOp::RampRet:
  case EOp::Throw:
  case EOp::InitDone:
  case EOp::Unwound:
  case EOp::EndLife:
  case EOp::Param:
  case EOp::CatchParam:
  case EOp::FormFn:
  case EOp::Default:
  case EOp::Point:
  case EOp::Unknown:
    break;
  }
  return "";
}

static llvm::StringRef terminatorName(ETerminator Terminator) {
  switch (Terminator) {
  case ETerminator::Goto:
    return "goto";
  case ETerminator::Branch:
    return "branch";
  case ETerminator::Switch:
    return "switch";
  case ETerminator::Once:
    return "once";
  case ETerminator::Dispatch:
    return "dispatch";
  case ETerminator::Return:
    return "return";
  case ETerminator::Unwind:
    return "unwind";
  }
  return "?";
}

static llvm::StringRef edgeName(EEdge Edge) {
  switch (Edge) {
  case EEdge::Normal:
    return "";
  case EEdge::Exception:
    return "!";
  case EEdge::Destroy:
    return "~";
  }
  return "";
}

static llvm::StringRef contextName(EContext Kind) {
  switch (Kind) {
  case EContext::Root:
    return "root";
  case EContext::DefaultArgument:
    return "default-argument";
  case EContext::DefaultInitializer:
    return "default-initializer";
  case EContext::InlinedLambda:
    return "inlined-lambda";
  case EContext::CoroutinePart:
    return "coroutine-part";
  case EContext::StaticInitializer:
    return "static-initializer";
  case EContext::Filler:
    return "filler";
  case EContext::Binding:
    return "binding";
  }
  return "?";
}

void dumpIR(const CFunctionIR &IR, llvm::raw_ostream &Out,
            const SourceManager &SM) {
  std::string Kind;
  switch (IR.Kind) {
  case ERootKind::Function:
    Kind = "function";
    break;
  case ERootKind::Lambda:
    Kind = "lambda";
    break;
  case ERootKind::VariableInitializer:
    Kind = "initializer";
    break;
  case ERootKind::DefaultArgument:
    Kind = "default-argument";
    break;
  case ERootKind::DefaultInitializer:
    Kind = "default-initializer";
    break;
  case ERootKind::Block:
    Kind = "block";
    break;
  case ERootKind::ObjCMethod:
    Kind = "method";
    break;
  }
  std::string Name = isa_and_nonnull<BlockDecl>(IR.Owner)
                         ? std::string("<block>")
                         : qualifiedNameOf(IR.Owner);
  // A default argument by its function and parameter.
  if (const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(IR.Owner))
    if (const auto *Function =
            dyn_cast<FunctionDecl>(Parameter->getDeclContext()))
      Name = qualifiedNameOf(Function) + "(" + nameOf(Parameter) + ")";
  if (const auto *Function = dyn_cast_or_null<FunctionDecl>(IR.Owner);
      Function && Function->getTemplateSpecializationArgs())
    Name += "<instantiation>";
  Out << "root " << Name << " " << Kind;
  if (IR.Owner && IR.Owner->getLocation().isValid())
    Out << " @" << SM.getPresumedLineNumber(
                       SM.getExpansionLoc(IR.Owner->getLocation()));
  Out << "\n";
  for (unsigned iContext = 1; iContext < IR.Contexts.size(); ++iContext) {
    const CContextInfo &Info = IR.Contexts[iContext];
    Out << "  context " << iContext << " " << contextName(Info.Kind)
        << " in " << Info.Parent;
    if (Info.Anchor && Info.Anchor->getBeginLoc().isValid())
      Out << " @" << SM.getPresumedLineNumber(
                         SM.getExpansionLoc(Info.Anchor->getBeginLoc()));
    Out << "\n";
  }
  // The blocks in the order they were made, which is the order they run in
  // where there is one; each with its edges.
  for (unsigned iBlock = 0; iBlock < IR.Blocks.size(); ++iBlock) {
    const CBlock &Block = IR.Blocks[iBlock];
    Out << " B" << iBlock;
    if (iBlock == IR.Entry)
      Out << " entry";
    if (iBlock == IR.Exit)
      Out << " exit";
    if (iBlock == IR.UnwindExit)
      Out << " unwind-exit";
    Out << "\n";
    for (const CInstruction &Instruction : Block.Instructions) {
      Out << "  ";
      if (Instruction.Result)
        Out << "%" << Instruction.Result << " = ";
      Out << opName(Instruction.Op);
      const std::string Sub = kindText(Instruction);
      if (!Sub.empty())
        Out << " " << Sub;
      if (Instruction.Op == EOp::Unknown && Instruction.ClassName)
        Out << " " << Instruction.ClassName;
      if (Instruction.Op == EOp::Point && Instruction.Index >= 0 &&
          static_cast<size_t>(Instruction.Index) < IR.PointLabels.size())
        Out << " " << IR.PointLabels[Instruction.Index];
      if (Instruction.Callee)
        Out << " via " << operandText(IR, Instruction.Callee);
      if (Instruction.Target && Instruction.Op != EOp::Call)
        Out << " " << operandText(IR, Instruction.Target);
      if (Instruction.Declaration)
        Out << " " << (isa<FunctionDecl, VarDecl>(Instruction.Declaration)
                           ? qualifiedNameOf(Instruction.Declaration)
                           : nameOf(Instruction.Declaration));
      if (Instruction.Op == EOp::Element)
        Out << " " << (Instruction.Index < 0 ? std::string("*")
                                             : std::to_string(Instruction.Index));
      if (!Instruction.Operands.empty()) {
        Out << " [";
        for (unsigned iOperand = 0; iOperand < Instruction.Operands.size();
             ++iOperand) {
          if (iOperand)
            Out << ", ";
          Out << operandText(IR, Instruction.Operands[iOperand]);
        }
        Out << "]";
      }
      if (Instruction.Op == EOp::Ends) {
        // In the order of their text: the set has none.
        std::vector<std::string> Texts;
        for (const CEnd &End : Instruction.Ends) {
          std::string Text = End.bMaybe ? "maybe " : "";
          Text += operandText(IR, End.Object);
          if (End.Destructor)
            Text += " " + qualifiedNameOf(End.Destructor);
          Texts.push_back(std::move(Text));
        }
        llvm::sort(Texts);
        Out << " [";
        for (unsigned iText = 0; iText < Texts.size(); ++iText)
          Out << (iText ? ", " : "") << Texts[iText];
        Out << "]";
      }
      if (Instruction.Target && Instruction.Op == EOp::Call)
        Out << " -> " << operandText(IR, Instruction.Target);
      if (Instruction.bReturnsTwice)
        Out << " returns_twice";
      if (Instruction.bCoreturnLeavesBody)
        Out << " coreturn";
      if (Instruction.bThrows)
        Out << " throws";
      Out << "  ;";
      if (Instruction.Anchor.isValid()) {
        const PresumedLoc Loc =
            SM.getPresumedLoc(SM.getExpansionLoc(Instruction.Anchor));
        if (Loc.isValid())
          Out << " @" << Loc.getLine() << ":" << Loc.getColumn();
      }
      if (Instruction.Context)
        Out << " ctx " << Instruction.Context;
      Out << "\n";
    }
    Out << "  " << terminatorName(Block.Terminator);
    if (Block.Condition)
      Out << " " << operandText(IR, Block.Condition);
    if (!Block.Successors.empty()) {
      Out << " ->";
      for (const CEdge &Edge : Block.Successors)
        Out << " " << edgeName(Edge.Kind) << "B" << Edge.Block;
    }
    Out << "\n";
  }
}

bool uniqueBase(const CXXRecordDecl *Object, const CXXRecordDecl *Base) {
  if (!Object || !Base || !Object->hasDefinition())
    return true;
  Object = Object->getDefinition();
  if (Object->getCanonicalDecl() == Base->getCanonicalDecl())
    return true;
  CXXBasePaths Paths(/*FindAmbiguities=*/true, /*RecordPaths=*/false,
                     /*DetectVirtual=*/false);
  if (!Object->isDerivedFrom(Base, Paths))
    return true;
  return !Paths.isAmbiguous(Object->getASTContext().getCanonicalTagType(Base));
}

CMakingOrder::CMakingOrder(const CFunctionIR &IR, ASTContext *Context)
    : IR(IR), Context(Context) {
  // The dominators (Cooper, Harvey, Kennedy), over every edge.
  const unsigned nBlocks = IR.Blocks.size();
  std::vector<unsigned> Order;
  std::vector<unsigned> Number(nBlocks, ~0u);
  std::vector<std::vector<unsigned>> Predecessors(nBlocks);
  for (unsigned iBlock = 0; iBlock < nBlocks; ++iBlock)
    for (const CEdge &Edge : IR.Blocks[iBlock].Successors)
      Predecessors[Edge.Block].push_back(iBlock);
  // Post order from the entry.
  std::vector<std::pair<unsigned, unsigned>> Stack;
  std::vector<bool> Seen(nBlocks);
  if (IR.Entry < nBlocks) {
    Stack.push_back({IR.Entry, 0});
    Seen[IR.Entry] = true;
  }
  while (!Stack.empty()) {
    auto &[Block, Next] = Stack.back();
    if (Next < IR.Blocks[Block].Successors.size()) {
      const unsigned To = IR.Blocks[Block].Successors[Next++].Block;
      if (!Seen[To]) {
        Seen[To] = true;
        Stack.push_back({To, 0});
      }
      continue;
    }
    Number[Block] = Order.size();
    Order.push_back(Block);
    Stack.pop_back();
  }
  Dominator.assign(nBlocks, ~0u);
  if (IR.Entry >= nBlocks)
    return;
  Dominator[IR.Entry] = IR.Entry;
  auto Intersect = [&](unsigned Left, unsigned Right) {
    while (Left != Right) {
      while (Number[Left] < Number[Right])
        Left = Dominator[Left];
      while (Number[Right] < Number[Left])
        Right = Dominator[Right];
    }
    return Left;
  };
  for (bool bChanged = true; bChanged;) {
    bChanged = false;
    for (unsigned iOrder = Order.size(); iOrder-- > 0;) {
      const unsigned Block = Order[iOrder];
      if (Block == IR.Entry)
        continue;
      unsigned New = ~0u;
      for (const unsigned Predecessor : Predecessors[Block])
        if (Dominator[Predecessor] != ~0u)
          New = New == ~0u ? Predecessor : Intersect(Predecessor, New);
      if (New != Dominator[Block]) {
        Dominator[Block] = New;
        bChanged = true;
      }
    }
  }
  for (unsigned iBlock = 0; iBlock < nBlocks; ++iBlock)
    for (unsigned iInstruction = 0;
         iInstruction < IR.Blocks[iBlock].Instructions.size(); ++iInstruction) {
      const CInstruction &Made = IR.Blocks[iBlock].Instructions[iInstruction];
      if (Made.Op == EOp::Decl && Made.Target.Kind == EOperand::Place)
        Makers[Made.Target.Id].push_back({iBlock, iInstruction});
    }
}

bool CMakingOrder::dominates(unsigned Block, unsigned Index,
                             unsigned OtherBlock, unsigned OtherIndex) const {
  if (Block == OtherBlock)
    return Index < OtherIndex;
  if (Dominator[OtherBlock] == ~0u)
    return false;
  for (unsigned At = OtherBlock;;) {
    const unsigned Up = Dominator[At];
    if (Up == Block)
      return true;
    if (Up == At)
      return false;
    At = Up;
  }
}

bool CMakingOrder::madeOnEveryWay(unsigned Place) const {
  const auto Made = Makers.find(Place);
  if (Made == Makers.end() || IR.Exit >= IR.Blocks.size())
    return false;
  for (const auto &[Block, Index] : Made->second)
    if (Block == IR.Exit || dominates(Block, Index, IR.Exit, 0))
      return true;
  return false;
}

bool CMakingOrder::sequenced(const CInstruction &A,
                             const CInstruction &B) const {
  if (!Context)
    return false;
  TraversalKindScope AsIs(*Context, TK_AsIs);
  // Each one's statement in the context they share: up from a context to
  // where it is evaluated (a default's use, an inlined lambda's call).
  auto Chain = [&](const CInstruction &Made) {
    std::vector<std::pair<unsigned, const Stmt *>> Up;
    const Stmt *At = Made.Source;
    for (unsigned Ctx = Made.Context;;) {
      Up.push_back({Ctx, At});
      if (Ctx == 0 || Ctx >= IR.Contexts.size())
        break;
      At = IR.Contexts[Ctx].Anchor;
      Ctx = IR.Contexts[Ctx].Parent;
    }
    return Up;
  };
  const auto UpA = Chain(A);
  const auto UpB = Chain(B);
  const Stmt *InA = nullptr;
  const Stmt *InB = nullptr;
  for (const auto &[CtxA, StmtA] : UpA) {
    for (const auto &[CtxB, StmtB] : UpB)
      if (CtxA == CtxB) {
        InA = StmtA;
        InB = StmtB;
        break;
      }
    if (InA || InB)
      break;
  }
  if (!InA || !InB || InA == InB)
    return false;
  // The ancestors of a statement up to its full expression (the outermost
  // expression; a statement in a statement expression is one of its own).
  auto Ancestors = [&](const Stmt *From) {
    std::vector<const Stmt *> Path{From};
    for (DynTypedNode Node = DynTypedNode::create(*From);;) {
      const auto Parents = Context->getParents(Node);
      if (Parents.empty())
        break;
      Node = Parents[0];
      const auto *Parent = Node.get<Expr>();
      if (!Parent)
        break;
      Path.push_back(Parent);
    }
    return Path;
  };
  const auto PathA = Ancestors(InA);
  const auto PathB = Ancestors(InB);
  // In different full expressions: sequenced.
  if (PathA.back() != PathB.back())
    return true;
  // The innermost expression both are in, and the operand of it each is
  // in.
  const Stmt *Common = nullptr;
  const Stmt *OperandA = nullptr;
  const Stmt *OperandB = nullptr;
  for (unsigned iA = 0; iA < PathA.size() && !Common; ++iA)
    for (unsigned iB = 0; iB < PathB.size(); ++iB)
      if (PathA[iA] == PathB[iB]) {
        Common = PathA[iA];
        OperandA = iA ? PathA[iA - 1] : nullptr;
        OperandB = iB ? PathB[iB - 1] : nullptr;
        break;
      }
  // One within the other: an operand is evaluated before what uses it.
  if (!Common || !OperandA || !OperandB)
    return Common != nullptr;
  // The operands the language orders.
  if (const auto *Binary = dyn_cast<BinaryOperator>(Common))
    return Binary->isCommaOp() || Binary->isLogicalOp() ||
           Binary->isAssignmentOp() || Binary->isShiftOp() ||
           Binary->isPtrMemOp();
  if (isa<AbstractConditionalOperator, InitListExpr, ArraySubscriptExpr,
          CoroutineSuspendExpr>(Common))
    return true;
  if (const auto *Construct = dyn_cast<CXXConstructExpr>(Common))
    return Construct->isListInitialization();
  if (const auto *Operator = dyn_cast<CXXOperatorCallExpr>(Common)) {
    switch (Operator->getOperator()) {
    case OO_Equal:
    case OO_PlusEqual:
    case OO_MinusEqual:
    case OO_StarEqual:
    case OO_SlashEqual:
    case OO_PercentEqual:
    case OO_CaretEqual:
    case OO_AmpEqual:
    case OO_PipeEqual:
    case OO_LessLessEqual:
    case OO_GreaterGreaterEqual:
    case OO_LessLess:
    case OO_GreaterGreater:
    case OO_ArrowStar:
    case OO_Comma:
    case OO_AmpAmp:
    case OO_PipePipe:
    case OO_Subscript:
      return true;
    case OO_Call:
      // The object is the postfix expression, before the arguments (D9).
      if (Operator->getNumArgs() &&
          (OperandA == Operator->getArg(0) || OperandB == Operator->getArg(0)))
        return true;
      [[fallthrough]];
    default:
      // The callee before the operands; the operands not.
      return OperandA == Operator->getCallee() ||
             OperandB == Operator->getCallee();
    }
  }
  if (const auto *Call = dyn_cast<CallExpr>(Common)) {
    // The callee (and its object) before the arguments; the arguments not.
    // The object of an explicit object member function called by its name
    // is argument 0, of the postfix expression too (D9).
    const auto *Named =
        dyn_cast<DeclRefExpr>(Call->getCallee()->IgnoreImpCasts());
    const auto *Method =
        Named ? dyn_cast<CXXMethodDecl>(Named->getDecl()) : nullptr;
    if (Method && Method->isExplicitObjectMemberFunction() &&
        Call->getNumArgs() &&
        (OperandA == Call->getArg(0) || OperandB == Call->getArg(0)))
      return true;
    return OperandA == Call->getCallee() || OperandB == Call->getCallee();
  }
  if (const auto *New = dyn_cast<CXXNewExpr>(Common))
    // The allocation (its size and placement arguments) before the
    // initializer.
    return OperandA == New->getInitializer() ||
           OperandB == New->getInitializer();
  return false;
}

EMadeBefore CMakingOrder::madeBefore(unsigned A, unsigned B) const {
  const auto MadeA = Makers.find(A);
  const auto MadeB = Makers.find(B);
  if (MadeA == Makers.end() || MadeB == Makers.end() || A == B)
    return EMadeBefore::NotKnown;
  // Every instruction making A dominates every one making B, or the other
  // way; and the language sequences each pair (not the CFG's linearization
  // of operands it leaves unsequenced).
  bool bBefore = true;
  bool bAfter = true;
  for (const auto &[BlockA, IndexA] : MadeA->second)
    for (const auto &[BlockB, IndexB] : MadeB->second) {
      if (!sequenced(IR.Blocks[BlockA].Instructions[IndexA],
                     IR.Blocks[BlockB].Instructions[IndexB]))
        return EMadeBefore::NotKnown;
      bBefore &= dominates(BlockA, IndexA, BlockB, IndexB);
      bAfter &= dominates(BlockB, IndexB, BlockA, IndexA);
    }
  if (bBefore)
    return EMadeBefore::Yes;
  if (bAfter)
    return EMadeBefore::No;
  return EMadeBefore::NotKnown;
}

} // namespace clang::tidy::malterlib::flow
