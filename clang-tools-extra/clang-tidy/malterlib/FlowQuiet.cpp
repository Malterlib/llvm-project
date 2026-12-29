//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "FlowQuiet.h"
#include "ActorAnnotations.h"
#include "CastAwayConstFacts.h"
#include "CoroutineUtils.h"
#include "FlowEngine.h"
#include "NamingUtils.h"
#include "StackSegments.h"
#include "clang/AST/APValue.h"
#include "clang/AST/ASTContext.h"
#include "clang/AST/Attr.h"
#include "clang/AST/DeclCXX.h"
#include "clang/AST/DeclTemplate.h"
#include "clang/AST/Expr.h"
#include "clang/AST/ExprCXX.h"
#include "clang/AST/StmtCXX.h"

// Every switch over a kind lists all of them, no default, so that one added
// there is an error here until it is decided.
#pragma clang diagnostic error "-Wswitch"

namespace clang::tidy::malterlib::flow {

CQuietRoots::CQuietRoots(ASTContext &Context, llvm::ArrayRef<CRow> Rows,
                         CCastAwayConstFacts &Facts)
    : Context(Context), Facts(Facts) {
  // Rule by rule, as the engine takes them (CFlowEngine::rowsOf).
  llvm::SmallVector<EAnnotation, 8> Keys;
  for (const CRow &Row : Rows)
    if (const EAnnotation Key = ruleAnnotations(Row.Annotation).front();
        !llvm::is_contained(Keys, Key))
      Keys.push_back(Key);
  bool bAny = false;
  for (const EAnnotation Key : Keys) {
    llvm::SmallVector<CRow, 16> Rule;
    for (const CRow &Row : Rows)
      if (ruleAnnotations(Row.Annotation).front() == Key)
        Rule.push_back(Row);
    if (bodyRule(Rule))
      continue;
    bAny = true;
    rules(Rule);
  }
  // (Of rules of the carrying bodies alone no other root is lowered at all.)
  bAsked = bAsked && bAny;
}

/// What is asked of a rule: the switch of CFlowEngine::solveNeeded, by site.
void CQuietRoots::rules(llvm::ArrayRef<CRow> Rows) {
  auto Named = [&](EAnnotation Annotation, bool bOfHolder = false) {
    if (bOfHolder && !llvm::is_contained(OfHolders, Annotation))
      OfHolders.push_back(Annotation);
    if (Annotation == EAnnotation::ConstMember)
      bConstMember = true;
    else if (!llvm::is_contained(Annotations, Annotation))
      Annotations.push_back(Annotation);
  };
  for (const CRow &Row : Rows) {
    switch (Row.Cell) {
    // Read at the rule's own sinks only.
    case ECell::Source:
    case ECell::Call:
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
    // The naming rule's, outside the solve.
    case ESite::PointerFormation:
      continue;
    // Of what is named, copied whole, formed or changed.
    case ESite::Store:
    case ESite::MutableViewEscapes:
    case ESite::FunctionLeaves:
    case ESite::Argument:
    case ESite::Return:
    case ESite::Coreturn:
    case ESite::BoundArgument:
    case ESite::CollectionConstruct:
    case ESite::CollectionAssign:
    case ESite::CollectionCall:
    case ESite::SlotResult:
    case ESite::Changed:
    case ESite::FixedViewLeaves:
      Named(Row.Annotation);
      continue;
    case ESite::HolderChanged:
      Named(Row.Annotation, /*bOfHolder=*/true);
      continue;
    case ESite::LocalUse:
      bLocal = true;
      continue;
    // Of every root: the axiom of what a parameter to const is kept for, and
    // the sites of the bodies that carry the annotation.
    case ESite::ConstParameterKept:
    case ESite::Kept:
    case ESite::Vouched:
    case ESite::AwaitedCall:
    case ESite::InPlaceCall:
    case ESite::LetGo:
      bAsked = false;
      continue;
    }
  }
}

uint8_t CQuietRoots::of(const Decl *Declared) {
  if (!Declared)
    return Quiet;
  // (Classes and what they hold lead to each other as deep as a program has
  // them.)
  if (stackNearlyExhausted())
    return withStack([&] { return of(Declared); });
  const auto [It, bNew] = Decls.try_emplace(Declared, Open);
  if (!bNew)
    return It->second;
  // (What is asked while it is decided takes it for a rule's.)
  const uint8_t Fact = decide(Declared);
  Decls[Declared] = Fact;
  return Fact;
}

/// What \p Declared, named in the code, is for the question.
uint8_t CQuietRoots::decide(const Decl *Declared) {
  uint8_t Fact = Quiet;
  for (const EAnnotation Annotation : Annotations)
    if (carries(Declared, Annotation))
      return Loud;
  if (bConstMember && carries(Declared, EAnnotation::ConstMember))
    Fact |= ConstMember;
  // Declared to take const away, itself or from what it is given.
  if (castAwayConstCredited(Declared, Facts, Context))
    return Loud;
  if (const auto *Function = dyn_cast<FunctionDecl>(Declared)) {
    if (llvm::any_of(Function->parameters(),
                     [&](const ParmVarDecl *Each) { return loud(Each); }))
      return Loud;
    // Evaluated by the compiler, which leaves a constant; a cast helper; the
    // actor binder, whose template argument names the function it runs.
    if (Function->isImmediateFunction() ||
        castHelperParameter(Function, Facts, Context) ||
        (Function->getIdentifier() &&
         (Function->getName() == "f_Bind" ||
          Function->getName() == "f_BindByValue")))
      return Loud;
    return Fact;
  }
  if (const auto *Variable = dyn_cast<VarDecl>(Declared)) {
    if (loudType(Variable->getType()) ||
        splicedThreadLocalInitializer(Variable) || loudConstantOf(Variable))
      return Loud;
    return Fact;
  }
  // (A capture: what is written into one is told to other roots' solves.)
  if (const auto *Field = dyn_cast<FieldDecl>(Declared)) {
    const auto *Class = dyn_cast<CXXRecordDecl>(Field->getParent());
    return Class && Class->isLambda() ? uint8_t(Loud) : Fact;
  }
  // (A binding's expression is walked where it is named.)
  if (isa<BindingDecl, EnumConstantDecl, NonTypeTemplateParmDecl>(Declared))
    return Fact;
  return Loud;
}

/// Whether what a read of the constant \p Variable is lowered as designates
/// something of a rule's.
bool CQuietRoots::loudConstantOf(const VarDecl *Variable) {
  const QualType Type =
      Context.getBaseElementType(Variable->getType().getNonReferenceType());
  if (isa<ParmVarDecl>(Variable) || Type->isDependentType())
    return Type->isDependentType();
  // Numbers, which designate nothing.
  if (!Variable->getType()->isReferenceType() &&
      (Type->isArithmeticType() || Type->isEnumeralType() ||
       Type->isNullPtrType()))
    return false;
  if (!Variable->isConstexpr() &&
      (Variable->hasLocalStorage() ||
       !Variable->isUsableInConstantExpressions(Context)))
    return false;
  if (loudCopy(Variable->getType()))
    return true;
  const APValue *Value = constantValueOf(Variable);
  return Value && loudConstant(*Value);
}

/// Whether the constant \p Value designates something of a rule's: what the
/// lowering makes of it (CLowering::constantValue), kind by kind.
bool CQuietRoots::loudConstant(const APValue &Value) {
  switch (Value.getKind()) {
  case APValue::None:
  case APValue::Indeterminate:
  case APValue::Int:
  case APValue::Float:
  case APValue::FixedPoint:
  case APValue::ComplexInt:
  case APValue::ComplexFloat:
  case APValue::AddrLabelDiff:
  case APValue::Vector:
  case APValue::Matrix:
    return false;
  case APValue::LValue: {
    if (Value.isNullPointer())
      return false;
    const APValue::LValueBase Base = Value.getLValueBase();
    // (A literal, a temporary, a type's information, what `new` made.)
    const auto *Named = Base.dyn_cast<const ValueDecl *>();
    if (Named && loud(Named))
      return true;
    if (!Value.hasLValuePath() || Value.getLValuePath().empty())
      return false;
    QualType At = Base.getType();
    for (const APValue::LValuePathEntry &Entry : Value.getLValuePath()) {
      if (At.isNull())
        return true;
      if (const ArrayType *Array = Context.getAsArrayType(At)) {
        At = Array->getElementType();
        continue;
      }
      const Decl *Member = Entry.getAsBaseOrMember().getPointer();
      if (const auto *Field = dyn_cast_or_null<FieldDecl>(Member)) {
        if (loud(Field))
          return true;
        At = Field->getType();
      } else if (const auto *Class = dyn_cast_or_null<CXXRecordDecl>(Member)) {
        At = Context.getCanonicalTagType(Class);
        if (loudType(At))
          return true;
      } else
        return true;
    }
    return false;
  }
  case APValue::MemberPointer:
    return Value.getMemberPointerDecl() && loud(Value.getMemberPointerDecl());
  case APValue::Struct:
    for (unsigned i = 0; i < Value.getStructNumBases(); ++i)
      if (loudConstant(Value.getStructBase(i)))
        return true;
    for (unsigned i = 0; i < Value.getStructNumFields(); ++i)
      if (loudConstant(Value.getStructField(i)))
        return true;
    return false;
  case APValue::Union:
    return Value.getUnionField() && (loud(Value.getUnionField()) ||
                                     loudConstant(Value.getUnionValue()));
  case APValue::Array:
    for (unsigned i = 0; i < Value.getArrayInitializedElts(); ++i)
      if (loudConstant(Value.getArrayInitializedElt(i)))
        return true;
    return Value.hasArrayFiller() && loudConstant(Value.getArrayFiller());
  }
  llvm_unreachable("a kind of constant");
}

uint8_t CQuietRoots::ofType(QualType Type) {
  if (Type.isNull())
    return Quiet;
  const auto [It, bNew] = Types.try_emplace(Type.getAsOpaquePtr(), Open);
  if (!bNew)
    return It->second;
  QualType At = Type;
  while (true) {
    const QualType Inner = At->isReferenceType() || At->isPointerType()
                               ? At->getPointeeType()
                               : Context.getBaseElementType(At);
    if (Inner == At)
      break;
    At = Inner;
  }
  const uint8_t Fact = ofClass(At->getAsCXXRecordDecl());
  Types[Type.getAsOpaquePtr()] = Fact;
  return Fact;
}

uint8_t CQuietRoots::ofClass(const CXXRecordDecl *Class) {
  if (!Class || !Class->hasDefinition())
    return Quiet;
  if (stackNearlyExhausted())
    return withStack([&] { return ofClass(Class); });
  Class = Class->getDefinition();
  const auto [It, bNew] = Classes.try_emplace(Class, Open);
  if (!bNew)
    return It->second;
  const uint8_t Fact = decideClass(Class);
  Classes[Class] = Fact;
  return Fact;
}

/// What \p Class, a definition, is for the question: a rule's by itself, a
/// base, its destructor or a virtual function of it; and whether it holds, by
/// containment, a member that is one's.
uint8_t CQuietRoots::decideClass(const CXXRecordDecl *Class) {
  for (const EAnnotation Annotation : Annotations)
    if (carries(Class, Annotation))
      return Loud;
  uint8_t Fact = Quiet;
  auto Holding = [&](uint8_t Inner) {
    Fact |= Inner & (Holds | Open);
    return Inner & Loud;
  };
  for (const CXXBaseSpecifier &Base : Class->bases())
    if (Holding(ofClass(Base.getType()->getAsCXXRecordDecl())))
      return Loud;
  for (const FieldDecl *Field : Class->fields()) {
    if (loud(Field)) {
      Fact |= Holds;
      if (llvm::any_of(OfHolders, [&](EAnnotation Annotation) {
            return carries(Field, Annotation);
          }))
        return Loud;
    }
    // (What a member that is loud by itself is held in ends and copies it.)
    if (!Field->getType()->isReferenceType() &&
        Holding(ofClass(Context.getBaseElementType(Field->getType())
                            ->getAsCXXRecordDecl())))
      return Loud;
  }
  if (Class->isPolymorphic())
    for (const CXXMethodDecl *Method : Class->methods())
      if (Method->isVirtual() && loud(Method))
        return Loud;
  if (const CXXDestructorDecl *Destructor = Class->getDestructor();
      Destructor && loud(Destructor))
    return Loud;
  return Fact;
}

struct CQuietRoots::CWalk {
  llvm::SmallVector<const Stmt *, 64> Work;
  const FunctionDecl *Function = nullptr;
  /// A const member named, and a cast that can take const away.
  bool bConstNamed = false;
  bool bCast = false;
};

bool CQuietRoots::quiet(const CRoot &Root, const char **Why) {
  CWalk Walk;
  auto Not = [&](const char *Reason) {
    if (Why)
      *Why = Reason;
    return false;
  };
  if (!bAsked)
    return Not("a rule of every root");
  if (const char *Reason = owner(Root, Walk))
    return Not(Reason);
  const CLocalWritten Local(Root.Kind, ownerOf(Root), Root.Default, Context);
  if (bLocal) {
    llvm::SmallVector<const Stmt *, 4> Code;
    if (Local.owner(Code))
      return Not("the local rule");
  }
  llvm::DenseSet<const Stmt *> Visited;
  while (!Walk.Work.empty()) {
    const Stmt *Each = Walk.Work.pop_back_val();
    if (!Each || !Visited.insert(Each).second)
      continue;
    if (const char *Reason = node(Each, Walk))
      return Not(Reason);
    if (bLocal && Local.node(Each, Walk.Work))
      return Not("the local rule");
    if (Walk.bConstNamed && Walk.bCast)
      return Not("a const member and a cast");
    for (const Stmt *Child : childrenOnce(Each))
      Walk.Work.push_back(Child);
  }
  return true;
}

/// What of the root itself makes it a rule's, null of nothing; its code is
/// added to the walk.
const char *CQuietRoots::owner(const CRoot &Root, CWalk &Walk) {
  switch (Root.Kind) {
  case ERootKind::Function: {
    const FunctionDecl *Function = Root.Function;
    Walk.Function = Function;
    if (!Function || !Function->getBody())
      return "no body";
    if (loud(Function) || loudType(Function->getReturnType()))
      return "the function";
    for (const ParmVarDecl *Parameter : Function->parameters())
      if (Parameter->getOriginalType()->isVariablyModifiedType())
        return "a variably modified type";
    const auto *Method = dyn_cast<CXXMethodDecl>(Function);
    // (One of a closure's class: its constructors write the captures, which
    // other roots' solves are told of.)
    if (Method && Method->getParent()->isLambda())
      return "a function of a closure";
    if (Method &&
        loudType(Context.getCanonicalTagType(Method->getParent())))
      return "the function's class";
    // (Each makes, ends or copies the members.)
    if (Method && (isa<CXXConstructorDecl, CXXDestructorDecl>(Method) ||
                   Method->isCopyAssignmentOperator() ||
                   Method->isMoveAssignmentOperator()) &&
        loudCopy(Context.getCanonicalTagType(Method->getParent())))
      return "a member of the function's class";
    if (Method && isa<CXXConstructorDecl, CXXDestructorDecl>(Method)) {
      if (isa<CXXTryStmt>(Function->getBody()))
        return "a function-try-block of a constructor or a destructor";
      for (const FieldDecl *Field : Method->getParent()->fields())
        if (loudType(Field->getType()))
          return "a member";
    }
    if (const auto *Constructor = dyn_cast<CXXConstructorDecl>(Function))
      for (const CXXCtorInitializer *Each : Constructor->inits()) {
        const Expr *Init = Each->getInit();
        // (In a local class it can name the variables around the class.)
        if (const auto *Default = dyn_cast_or_null<CXXDefaultInitExpr>(Init)) {
          if (Constructor->getParent()->isLocalClass())
            return "a default member initializer of a local class";
          Init = Default->getExpr();
        }
        Walk.Work.push_back(Init);
      }
    Walk.Work.push_back(Function->getBody());
    return nullptr;
  }
  case ERootKind::VariableInitializer:
    if (!Root.Variable || loud(Root.Variable))
      return "the variable";
    if (const APValue *Value = constantInitializer(Root.Variable);
        Value &&
        (loudCopy(Root.Variable->getType()) || loudConstant(*Value)))
      return "a constant";
    Walk.Work.push_back(Root.Variable->getInit());
    return nullptr;
  // (Applied in other roots, by a solve that is asked of them there.)
  case ERootKind::DefaultArgument:
  case ERootKind::DefaultInitializer:
    return "a default";
  // (What it captures, and where it runs, is the code's around it.)
  case ERootKind::Lambda:
  case ERootKind::Block:
    return "a closure";
  case ERootKind::ObjCMethod:
    return "an Objective-C method";
  }
  llvm_unreachable("a kind of root");
}

/// What of the declarations of \p Statement is a rule's or isn't plain.
const char *CQuietRoots::declared(const DeclStmt *Statement) {
  for (const Decl *Each : Statement->decls()) {
    if (isa<CXXExpansionStmtDecl>(Each))
      return "an expansion statement";
    if (const auto *Name = dyn_cast<TypedefNameDecl>(Each);
        Name && Name->getUnderlyingType()->isVariablyModifiedType())
      return "a variably modified type";
    const auto *Variable = dyn_cast<VarDecl>(Each);
    if (!Variable)
      continue;
    if (Variable->getType()->isVariablyModifiedType())
      return "a variably modified type";
    if (loud(Variable))
      return "a variable";
    if (Variable->hasGlobalStorage() || Variable->isConstexpr())
      if (const APValue *Value = constantInitializer(Variable);
          Value && (loudCopy(Variable->getType()) || loudConstant(*Value)))
        return "a constant";
    // (Bound by calls of `get`, whose results have variables of their own.)
    if (const auto *Decomposed = dyn_cast<DecompositionDecl>(Variable))
      for (const BindingDecl *Binding : Decomposed->bindings())
        if (Binding->getHoldingVar())
          return "a binding with a variable of its own";
  }
  return nullptr;
}

/// What of \p Cast is a rule's or isn't plain.
const char *CQuietRoots::converted(const CastExpr *Cast, CWalk &Walk) {
  switch (castClassOf(Cast->getCastKind())) {
  case ECastClass::KeepsPlace:
  case ECastClass::Reinterprets:
  case ECastClass::Value:
  case ECastClass::Call:
    break;
  case ECastClass::Refused:
    return "a cast that isn't lowered";
  }
  const Expr *Operand = Cast->getSubExpr();
  const QualType From = Operand->getType(), To = Cast->getType();
  if (Cast->isGLValue() && Operand->isGLValue()
          ? From.isConstQualified() && !To.isConstQualified()
          : From->isAnyPointerType() && To->isAnyPointerType() &&
                From->getPointeeType().isConstQualified() &&
                !To->getPointeeType().isConstQualified())
    return "const taken away";
  Walk.bCast = Walk.bCast || isa<ExplicitCastExpr>(Cast);
  return nullptr;
}

/// What of \p Each itself is a rule's or isn't plain, null of nothing; what it
/// evaluates beside its children is added to the walk.
const char *CQuietRoots::node(const Stmt *Each, CWalk &Walk) {
  if (const auto *E = dyn_cast<Expr>(Each)) {
    if (E->isInstantiationDependent())
      return "an expression that depends on a template parameter";
    // (An object by value: one that is made or copied here.)
    if (E->isPRValue() && E->getType()->isRecordType()
            ? loudCopy(E->getType())
            : loudType(E->getType()))
      return "a type";
    if (E->getType()->isVariablyModifiedType())
      return "a variably modified type";
  }
  // The names of declarations.
  auto Named = [&](const Decl *Declared) -> const char * {
    const uint8_t Fact = of(Declared);
    if (Fact & (Loud | Open))
      return "a name";
    Walk.bConstNamed = Walk.bConstNamed || (Fact & ConstMember);
    return nullptr;
  };
  // THE CLOSED LIST of what is plain; anything else is the rest below.
  switch (Each->getStmtClass()) {
  // What only holds other statements, or jumps within the function.
  case Stmt::BreakStmtClass:
  case Stmt::CaseStmtClass:
  case Stmt::CompoundStmtClass:
  case Stmt::ContinueStmtClass:
  case Stmt::CXXForRangeStmtClass:
  case Stmt::CXXTryStmtClass:
  case Stmt::DefaultStmtClass:
  case Stmt::DoStmtClass:
  case Stmt::ForStmtClass:
  case Stmt::IfStmtClass:
  case Stmt::NullStmtClass:
  case Stmt::ReturnStmtClass:
  case Stmt::SwitchStmtClass:
  case Stmt::WhileStmtClass:
  // Values with nothing in them but their operands.
  case Stmt::ArrayInitIndexExprClass:
  case Stmt::ArrayInitLoopExprClass:
  case Stmt::ArraySubscriptExprClass:
  case Stmt::CharacterLiteralClass:
  case Stmt::CompoundAssignOperatorClass:
  case Stmt::ConceptSpecializationExprClass:
  case Stmt::ConditionalOperatorClass:
  case Stmt::CXXBindTemporaryExprClass:
  case Stmt::CXXBoolLiteralExprClass:
  case Stmt::CXXNoexceptExprClass:
  case Stmt::CXXNullPtrLiteralExprClass:
  case Stmt::CXXRewrittenBinaryOperatorClass:
  case Stmt::CXXScalarValueInitExprClass:
  case Stmt::CXXThisExprClass:
  case Stmt::CXXThrowExprClass:
  case Stmt::ExprWithCleanupsClass:
  case Stmt::FloatingLiteralClass:
  case Stmt::ImplicitValueInitExprClass:
  case Stmt::IntegerLiteralClass:
  case Stmt::MaterializeTemporaryExprClass:
  case Stmt::ParenExprClass:
  case Stmt::PredefinedExprClass:
  case Stmt::RequiresExprClass:
  case Stmt::SizeOfPackExprClass:
  case Stmt::SourceLocExprClass:
  case Stmt::StringLiteralClass:
  case Stmt::SubstNonTypeTemplateParmExprClass:
  case Stmt::TypeTraitExprClass:
  case Stmt::UnaryOperatorClass:
    return nullptr;
  case Stmt::AttributedStmtClass:
    for (const Attr *Written : cast<AttributedStmt>(Each)->getAttrs())
      if (isa<CXXAssumeAttr>(Written))
        return "an assumption";
    return nullptr;
  case Stmt::DeclStmtClass:
    return declared(cast<DeclStmt>(Each));
  case Stmt::CXXCatchStmtClass:
    if (const VarDecl *Caught = cast<CXXCatchStmt>(Each)->getExceptionDecl())
      return loudCopy(Caught->getType()) ? "a type" : Named(Caught);
    return nullptr;
  case Stmt::GCCAsmStmtClass:
    return cast<GCCAsmStmt>(Each)->isAsmGoto() ? "an asm goto" : nullptr;
  case Stmt::BinaryOperatorClass:
    return cast<BinaryOperator>(Each)->isPtrMemOp()
               ? "a pointer to member applied"
               : nullptr;
  case Stmt::OpaqueValueExprClass:
    Walk.Work.push_back(cast<OpaqueValueExpr>(Each)->getSourceExpr());
    return nullptr;
  case Stmt::ConstantExprClass: {
    const auto *Constant = cast<ConstantExpr>(Each);
    return Constant->getResultStorageKind() !=
                       ConstantResultStorageKind::None &&
                   loudConstant(Constant->getAPValueResult())
               ? "a constant"
               : nullptr;
  }
  case Stmt::InitListExprClass: {
    const auto *List = cast<InitListExpr>(Each);
    if (List->isSyntacticForm() && List->getSemanticForm())
      Walk.Work.push_back(List->getSemanticForm());
    if (const InitListExpr *Written =
            List->isSyntacticForm() ? List : List->getSyntacticForm();
        Written && llvm::any_of(Written->inits(), designatesElement))
      return "a designated initializer of an array element";
    if (List->hasArrayFiller())
      Walk.Work.push_back(List->getArrayFiller());
    return loudCopy(List->getType()) ? "a type" : nullptr;
  }
  case Stmt::UnaryExprOrTypeTraitExprClass:
    return cast<UnaryExprOrTypeTraitExpr>(Each)
                   ->getTypeOfArgument()
                   ->isVariablyModifiedType()
               ? "a variably modified type"
               : nullptr;
  case Stmt::ImplicitCastExprClass:
  case Stmt::CStyleCastExprClass:
  case Stmt::CXXFunctionalCastExprClass:
  case Stmt::CXXReinterpretCastExprClass:
  case Stmt::CXXStaticCastExprClass:
    return converted(cast<CastExpr>(Each), Walk);
  case Stmt::DeclRefExprClass: {
    const auto *Name = cast<DeclRefExpr>(Each);
    const ValueDecl *Declared = Name->getDecl();
    if (Name->refersToEnclosingVariableOrCapture())
      return "a capture";
    if (const auto *Binding = dyn_cast<BindingDecl>(Declared)) {
      const auto *Decomposed =
          dyn_cast_or_null<VarDecl>(Binding->getDecomposedDecl());
      if (!Decomposed || !Decomposed->hasLocalStorage())
        return "a binding outside of the function";
      Walk.Work.push_back(Binding->getBinding());
    }
    // (A constant of a function around this one: another function's variable.)
    if (const auto *Variable = dyn_cast<VarDecl>(Declared);
        Variable && Variable->hasLocalStorage() &&
        dyn_cast<FunctionDecl>(Variable->getDeclContext()) != Walk.Function)
      return "another function's variable";
    return Named(Declared);
  }
  case Stmt::MemberExprClass:
    return Named(cast<MemberExpr>(Each)->getMemberDecl());
  case Stmt::CallExprClass:
  case Stmt::CXXMemberCallExprClass:
  case Stmt::CXXOperatorCallExprClass:
  case Stmt::UserDefinedLiteralClass:
    if (const FunctionDecl *Callee = cast<CallExpr>(Each)->getDirectCallee()) {
      if (const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
          Method &&
          (Method->isCopyAssignmentOperator() ||
           Method->isMoveAssignmentOperator()) &&
          loudCopy(Context.getCanonicalTagType(Method->getParent())))
        return "a type";
      return Named(Callee);
    }
    return "a call of what isn't named";
  case Stmt::CXXConstructExprClass:
  case Stmt::CXXTemporaryObjectExprClass:
    // (An array of objects too.)
    if (loudCopy(cast<CXXConstructExpr>(Each)->getType()))
      return "a type";
    return Named(cast<CXXConstructExpr>(Each)->getConstructor());
  case Stmt::CXXNewExprClass: {
    const auto *New = cast<CXXNewExpr>(Each);
    if (const char *Reason = Named(New->getOperatorNew()))
      return Reason;
    return Named(New->getOperatorDelete());
  }
  case Stmt::CXXDeleteExprClass:
    return Named(cast<CXXDeleteExpr>(Each)->getOperatorDelete());
  // THE REST: a closure, a suspension, a default applied, a jump the graph has
  // to tell, what is refused, and any kind that isn't decided above.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wcovered-switch-default"
  default:
    return Each->getStmtClassName();
  }
#pragma clang diagnostic pop
}

} // namespace clang::tidy::malterlib::flow
