//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "CalledPointers.h"
#include "ActorAnnotations.h"
#include "CheckedAccess.h"
#include "MalterlibOptions.h"
#include "NamingUtils.h"
#include "StackSegments.h"
#include "clang/AST/Attr.h"
#include "clang/AST/DeclTemplate.h"
#include "clang/AST/ExprCXX.h"
#include "clang/AST/ExprObjC.h"
#include "clang/AST/TypeLoc.h"
#include "llvm/ADT/DenseMap.h"

// Every switch over a kind of clang's lists all of them, no default, so that
// one added there is an error here until it is classified.
#pragma clang diagnostic error "-Wswitch"

namespace clang::tidy::malterlib {

using CParameters = llvm::ArrayRef<const ParmVarDecl *>;

namespace {
/// Of each alias template, the parameters its pattern writes: told once, since
/// what it is an alias of leads to the aliases in it again.
struct CWrittenOf {
  llvm::DenseMap<const TypeAliasTemplateDecl *, CParameters> Aliases;
};
} // namespace

static CParameters writtenByPattern(const TypeAliasTemplateDecl *Template);

/// The parameters written where \p Type, as written at \p Loc if anywhere,
/// spells the function type it is, points or refers to, or is an array of:
/// through each other name of a type to what that names. \p pNamed is given the
/// expression a `decltype` or `typeof` on the way is of.
static CParameters writtenParameters(TypeLoc Loc, QualType Type,
                                     const Expr **pNamed = nullptr) {
  if (Loc)
    Type = Loc.getType();
  // The type inside, written inside of the one around it.
  auto Inside = [&](QualType Inner) {
    Loc = Loc ? Loc.getNextTypeLoc() : TypeLoc();
    Type = Loc ? Loc.getType() : Inner;
  };
  // Another name of \p Inner, which isn't written here.
  auto Names = [&](QualType Inner, const TypeSourceInfo *Written = nullptr) {
    Loc = Written ? Written->getTypeLoc() : TypeLoc();
    Type = Loc ? Loc.getType() : Inner;
  };
  while (!Type.isNull()) {
    if (Loc)
      Loc = Loc.getUnqualifiedLoc();
    const clang::Type *Each = Loc ? Loc.getTypePtr() : Type.getTypePtr();
    switch (Each->getTypeClass()) {
    case Type::FunctionProto: {
      const auto Function =
          Loc ? Loc.getAs<FunctionProtoTypeLoc>() : FunctionProtoTypeLoc();
      if (!Function)
        return {};
      // (A type rebuilt by a transformation has no declarations.)
      const llvm::ArrayRef<ParmVarDecl *> Parameters = Function.getParams();
      if (llvm::is_contained(Parameters, nullptr))
        return {};
      return {const_cast<const ParmVarDecl *const *>(Parameters.data()),
              Parameters.size()};
    }
    case Type::Pointer:
    case Type::MemberPointer:
    case Type::LValueReference:
    case Type::RValueReference:
      Inside(Each->getPointeeType());
      continue;
    case Type::ConstantArray:
    case Type::ArrayParameter:
    case Type::DependentSizedArray:
    case Type::IncompleteArray:
    case Type::VariableArray:
      Inside(cast<ArrayType>(Each)->getElementType());
      continue;
    case Type::Paren:
      Inside(cast<ParenType>(Each)->getInnerType());
      continue;
    case Type::Attributed:
      Inside(cast<AttributedType>(Each)->getModifiedType());
      continue;
    case Type::BTFTagAttributed:
      Inside(cast<BTFTagAttributedType>(Each)->getWrappedType());
      continue;
    case Type::MacroQualified:
      Inside(cast<MacroQualifiedType>(Each)->getUnderlyingType());
      continue;
    case Type::Atomic:
      Inside(cast<AtomicType>(Each)->getValueType());
      continue;
    case Type::Adjusted:
    case Type::Decayed:
      Inside(cast<AdjustedType>(Each)->getOriginalType());
      continue;
    case Type::Typedef: {
      const TypedefNameDecl *Alias = cast<TypedefType>(Each)->getDecl();
      Names(Alias->getUnderlyingType(), Alias->getTypeSourceInfo());
      continue;
    }
    // An alias template: what its pattern writes, else what it is an alias of.
    case Type::TemplateSpecialization: {
      const auto *Special = cast<TemplateSpecializationType>(Each);
      if (!Special->isTypeAlias())
        return {};
      if (const CParameters Of =
              writtenByPattern(dyn_cast_or_null<TypeAliasTemplateDecl>(
                  Special->getTemplateName().getAsTemplateDecl()));
          !Of.empty())
        return Of;
      Names(Special->getAliasedType());
      continue;
    }
    case Type::Using:
      Names(cast<UsingType>(Each)->desugar());
      continue;
    case Type::Auto:
    case Type::DeducedTemplateSpecialization:
      Names(cast<DeducedType>(Each)->getDeducedType());
      continue;
    case Type::SubstTemplateTypeParm:
      Names(cast<SubstTemplateTypeParmType>(Each)->getReplacementType());
      continue;
    case Type::Decltype:
      if (pNamed && !*pNamed)
        *pNamed = cast<DecltypeType>(Each)->getUnderlyingExpr();
      Names(cast<DecltypeType>(Each)->getUnderlyingType());
      continue;
    case Type::TypeOfExpr:
      if (pNamed && !*pNamed)
        *pNamed = cast<TypeOfExprType>(Each)->getUnderlyingExpr();
      Names(cast<TypeOfExprType>(Each)->isSugared()
                ? cast<TypeOfExprType>(Each)->desugar()
                : QualType());
      continue;
    case Type::TypeOf:
      Names(cast<TypeOfType>(Each)->getUnmodifiedType());
      continue;
    case Type::UnaryTransform:
      Names(cast<UnaryTransformType>(Each)->getUnderlyingType());
      continue;
    case Type::PackIndexing:
      Names(cast<PackIndexingType>(Each)->hasSelectedType()
                ? cast<PackIndexingType>(Each)->getSelectedType()
                : QualType());
      continue;
    // A block isn't a pointer to a declared function: what it runs is its own
    // body, which is judged there.
    case Type::BlockPointer:
    // A function without a prototype has no parameters to declare.
    case Type::FunctionNoProto:
    // No function is what these are, point to or name.
    case Type::BitInt:
    case Type::Builtin:
    case Type::Complex:
    case Type::ConstantMatrix:
    case Type::CountAttributed:
    case Type::Enum:
    case Type::ExtVector:
    case Type::HLSLAttributedResource:
    case Type::HLSLInlineSpirv:
    case Type::ObjCInterface:
    case Type::ObjCObject:
    case Type::ObjCObjectPointer:
    case Type::ObjCTypeParam:
    case Type::OverflowBehavior:
    case Type::Pipe:
    case Type::PredefinedSugar:
    case Type::Record:
    case Type::Vector:
    // A template's own code: its instantiations are judged.
    case Type::DependentAddressSpace:
    case Type::DependentBitInt:
    case Type::DependentName:
    case Type::DependentSizedExtVector:
    case Type::DependentSizedMatrix:
    case Type::DependentVector:
    case Type::InjectedClassName:
    case Type::PackExpansion:
    case Type::SubstBuiltinTemplatePack:
    case Type::SubstTemplateTypeParmPack:
    case Type::TemplateTypeParm:
    case Type::UnresolvedUsing:
      return {};
    }
  }
  return {};
}

/// The parameters that the pattern of the alias template \p Template writes;
/// none of one with a pack among them, which don't stand where the ones of an
/// instantiation do.
static CParameters writtenByPattern(const TypeAliasTemplateDecl *Template) {
  if (!Template)
    return {};
  if (stackNearlyExhausted())
    return withStack([&] { return writtenByPattern(Template); });
  const ASTContext &Context = Template->getASTContext();
  if (const auto [It, bNew] =
          astCache<CWrittenOf>(Context).Aliases.try_emplace(Template);
      !bNew)
    return It->second;
  const TypeSourceInfo *Written =
      Template->getTemplatedDecl()->getTypeSourceInfo();
  CParameters Of =
      Written ? writtenParameters(Written->getTypeLoc(), QualType())
              : CParameters();
  if (llvm::any_of(Of, [](const ParmVarDecl *Parameter) {
        return Parameter->isParameterPack();
      }))
    Of = {};
  return astCache<CWrittenOf>(Context).Aliases[Template] = Of;
}

CParameters declaredPointerParameters(const ValueDecl *Declared) {
  const auto *Typed = dyn_cast_or_null<DeclaratorDecl>(Declared);
  const TypeSourceInfo *Written = Typed ? Typed->getTypeSourceInfo() : nullptr;
  return Written ? writtenParameters(Written->getTypeLoc(), QualType())
                 : CParameters();
}

namespace {
/// What an expression that is called, or that a variable is made of, can call.
struct CCalled {
  /// The written parameters of each pointer.
  llvm::SmallVector<CParameters, 1> Pointers;
  /// A function is named: its declaration is lost where that is made a pointer,
  /// which is reported there (checkLostAtConversion; of DMibStaticStorage the
  /// formation of the pointer), so that nothing is judged by it here.
  bool bFunction = false;
  /// One of the pointers declares nothing itself: what it is cast to says it,
  /// here and further out, each of the casts.
  bool bUndeclared = false;

  void add(CParameters Parameters) {
    if (!Parameters.empty() &&
        llvm::none_of(Pointers, [&](const CParameters &Each) {
          return Each.data() == Parameters.data();
        }))
      Pointers.push_back(Parameters);
  }
  /// Whether one of them declares something of a parameter, or a function is
  /// named.
  void add(const CCalled &Other) {
    for (const CParameters &Each : Other.Pointers)
      add(Each);
    bFunction |= Other.bFunction;
  }
  bool declares() const {
    return bFunction || llvm::any_of(Pointers, [](const CParameters &Each) {
             return llvm::any_of(Each, [](const ParmVarDecl *Parameter) {
               return Parameter->hasAttr<AnnotateAttr>();
             });
           });
  }
};

/// Of each declaration named, of the default of each parameter and member, and
/// of each callee, what it can call: told once, since each can be met many times
/// in what another is made of.
struct CCalledOf {
  llvm::DenseMap<const Decl *, CCalled> Declarations;
  llvm::DenseMap<const Decl *, CCalled> Defaults;
  llvm::DenseMap<const Expr *, CCalled> Callees;
};
} // namespace

namespace {
/// What a value is cast to, and the casts around that.
struct CCastTo {
  TypeLoc To;
  const CCastTo *Around = nullptr;
};
} // namespace

static void calledBy(const Expr *E, const CCastTo *Cast, ASTContext &Context,
                     CCalled &Into);

/// What \p fTell tells of \p Declared, once, kept in \p Kept.
static const CCalled &
calledOnce(llvm::DenseMap<const Decl *, CCalled> CCalledOf::*Kept,
           const Decl *Declared, ASTContext &Context,
           llvm::function_ref<void(CCalled &)> fTell) {
  // (Nothing while it is told, of one made of itself.)
  if (const auto [It, bNew] =
          (astCache<CCalledOf>(Context).*Kept).try_emplace(Declared);
      !bNew)
    return It->second;
  CCalled Told;
  fTell(Told);
  return (astCache<CCalledOf>(Context).*Kept)[Declared] = std::move(Told);
}

/// What the value of \p Declared can call.
static const CCalled &calledBy(const ValueDecl *Declared, ASTContext &Context) {
  return calledOnce(&CCalledOf::Declarations, Declared, Context,
                    [&](CCalled &Into) {
    if (isa<FunctionDecl>(Declared)) {
      Into.bFunction = true;
      return;
    }
    // (Another name of a member or an element.)
    if (const auto *Binding = dyn_cast<BindingDecl>(Declared))
      return calledBy(Binding->getBinding(), nullptr, Context, Into);
    // A variable whose type is what it is made of: declared as that is. (Not
    // what it is assigned later: a declared pointer given to one that isn't
    // declared.)
    if (const auto *Variable = dyn_cast<VarDecl>(Declared);
        Variable && !isa<ParmVarDecl>(Variable) && Variable->getInit() &&
        Variable->getType()->getContainedDeducedType())
      return calledBy(Variable->getInit(), nullptr, Context, Into);
    const auto *Typed = dyn_cast<DeclaratorDecl>(Declared);
    const TypeSourceInfo *Written =
        Typed ? Typed->getTypeSourceInfo() : nullptr;
    const Expr *Named = nullptr;
    Into.add(writtenParameters(Written ? Written->getTypeLoc() : TypeLoc(),
                               Declared->getType(), &Named));
    // (`decltype(p) q`: as `p` is; of a function named so nothing is said.)
    if (Into.Pointers.empty() && Named) {
      calledBy(Named, nullptr, Context, Into);
      Into.bFunction = false;
    }
    if (!Into.declares())
      Into.bUndeclared = true;
  });
}

/// What \p E, the value of a pointer that is called, can call. The pushed
/// lowering reads the pointer out of a variable or a member, and has no
/// instruction for what only spells its value otherwise: each such kind is
/// followed to what it holds. What is left answers with the parameters that its
/// own type is written with, if any, or else with each of the types that it is
/// cast to, \p Cast (two that contradict each other are both believed, R286): a
/// value made here, which no variable or member of the body holds.
static void calledBy(const Expr *E, const CCastTo *Cast, ASTContext &Context,
                     CCalled &Into) {
  if (stackNearlyExhausted())
    return withStack([&] { calledBy(E, Cast, Context, Into); });
  if (!E)
    return;
  auto Follow = [&](const Expr *Held) { calledBy(Held, Cast, Context, Into); };
  // Of a value that declares nothing itself: each type that it is cast to.
  auto ByCasts = [&] {
    Into.bUndeclared = true;
    for (const CCastTo *Each = Cast; Each; Each = Each->Around)
      Into.add(writtenParameters(Each->To, QualType()));
  };
  auto ByType = [&] {
    CCalled Own;
    Own.add(writtenParameters(TypeLoc(), E->getType()));
    Into.add(Own);
    if (!Own.declares())
      ByCasts();
  };
  // (A default, which is written once and used in many places.)
  auto FollowOnce = [&](const Decl *Of, const Expr *Default) {
    const CCalled Told = calledOnce(
        &CCalledOf::Defaults, Of, Context, [&](CCalled &Into) {
          calledBy(Default, nullptr, Context, Into);
        });
    if (Told.bUndeclared)
      ByCasts();
    Into.add(Told);
  };
  switch (E->getStmtClass()) {
  // A declaration named.
  case Stmt::DeclRefExprClass:
  case Stmt::MemberExprClass: {
    // (A copy: what it is kept in can move.)
    const CCalled Of =
        calledBy(isa<DeclRefExpr>(E) ? cast<DeclRefExpr>(E)->getDecl()
                                     : cast<MemberExpr>(E)->getMemberDecl(),
                 Context);
    if (Of.bUndeclared) {
      // (Its type can be that of a cast in what it is made of.)
      ByType();
      ByCasts();
    }
    return Into.add(Of);
  }
  // What only holds or converts the value.
  case Stmt::ParenExprClass:
    return Follow(cast<ParenExpr>(E)->getSubExpr());
  case Stmt::ConstantExprClass:
  case Stmt::ExprWithCleanupsClass:
    return Follow(cast<FullExpr>(E)->getSubExpr());
  case Stmt::MaterializeTemporaryExprClass:
    return Follow(cast<MaterializeTemporaryExpr>(E)->getSubExpr());
  case Stmt::CXXBindTemporaryExprClass:
    return Follow(cast<CXXBindTemporaryExpr>(E)->getSubExpr());
  case Stmt::SubstNonTypeTemplateParmExprClass:
    return Follow(cast<SubstNonTypeTemplateParmExpr>(E)->getReplacement());
  case Stmt::CXXDefaultArgExprClass:
    return FollowOnce(cast<CXXDefaultArgExpr>(E)->getParam(),
                      cast<CXXDefaultArgExpr>(E)->getExpr());
  case Stmt::CXXDefaultInitExprClass:
    return FollowOnce(cast<CXXDefaultInitExpr>(E)->getField(),
                      cast<CXXDefaultInitExpr>(E)->getExpr());
  case Stmt::OpaqueValueExprClass:
    if (const Expr *Source = cast<OpaqueValueExpr>(E)->getSourceExpr())
      return Follow(Source);
    return ByType();
  case Stmt::PseudoObjectExprClass:
    if (const Expr *Result = cast<PseudoObjectExpr>(E)->getResultExpr())
      return Follow(Result);
    return ByType();
  case Stmt::GenericSelectionExprClass:
    if (!cast<GenericSelectionExpr>(E)->isResultDependent())
      return Follow(cast<GenericSelectionExpr>(E)->getResultExpr());
    return;
  case Stmt::ChooseExprClass:
    if (!cast<ChooseExpr>(E)->isConditionDependent())
      return Follow(cast<ChooseExpr>(E)->getChosenSubExpr());
    return;
  case Stmt::PackIndexingExprClass:
    if (cast<PackIndexingExpr>(E)->isFullySubstituted())
      return Follow(cast<PackIndexingExpr>(E)->getSelectedExpr());
    return;
  case Stmt::ImplicitCastExprClass:
  case Stmt::BuiltinBitCastExprClass:
    return Follow(cast<CastExpr>(E)->getSubExpr());
  // (Also what its type declares, where what is cast declares nothing.)
  case Stmt::CStyleCastExprClass:
  case Stmt::CXXFunctionalCastExprClass:
  case Stmt::CXXStaticCastExprClass:
  case Stmt::CXXReinterpretCastExprClass:
  case Stmt::CXXConstCastExprClass:
  case Stmt::CXXDynamicCastExprClass:
  case Stmt::CXXAddrspaceCastExprClass:
  case Stmt::ObjCBridgedCastExprClass:
    if (const TypeSourceInfo *Written =
            cast<ExplicitCastExpr>(E)->getTypeInfoAsWritten()) {
      const CCastTo To{Written->getTypeLoc(), Cast};
      return calledBy(cast<CastExpr>(E)->getSubExpr(), &To, Context, Into);
    }
    return Follow(cast<CastExpr>(E)->getSubExpr());
  // The value of the last expression.
  case Stmt::StmtExprClass: {
    const CompoundStmt *Body = cast<StmtExpr>(E)->getSubStmt();
    const auto *Last = Body->body_empty()
                           ? nullptr
                           : dyn_cast<ValueStmt>(Body->body_back());
    if (const Expr *Value = Last ? Last->getExprStmt() : nullptr)
      return Follow(Value);
    return ByType();
  }
  // What a list holds: of a pointer one, of an array of them any.
  case Stmt::InitListExprClass: {
    const auto *List = cast<InitListExpr>(E);
    for (const Expr *Each :
         (List->isSemanticForm() ? List : List->getSemanticForm())->inits())
      Follow(Each);
    return;
  }
  case Stmt::CXXParenListInitExprClass:
    for (const Expr *Each : cast<CXXParenListInitExpr>(E)->getInitExprs())
      Follow(Each);
    return;
  case Stmt::CompoundLiteralExprClass:
    if (const TypeSourceInfo *Written =
            cast<CompoundLiteralExpr>(E)->getTypeSourceInfo()) {
      const CCastTo To{Written->getTypeLoc(), Cast};
      return calledBy(cast<CompoundLiteralExpr>(E)->getInitializer(), &To,
                      Context, Into);
    }
    return Follow(cast<CompoundLiteralExpr>(E)->getInitializer());
  // A copy of an array (a structured binding of one).
  case Stmt::ArrayInitLoopExprClass:
    return Follow(cast<ArrayInitLoopExpr>(E)->getCommonExpr());
  case Stmt::ConditionalOperatorClass:
  case Stmt::BinaryConditionalOperatorClass:
    Follow(cast<AbstractConditionalOperator>(E)->getTrueExpr());
    return Follow(cast<AbstractConditionalOperator>(E)->getFalseExpr());
  // An element, declared by the array or the pointer to it.
  case Stmt::ArraySubscriptExprClass:
    return Follow(cast<ArraySubscriptExpr>(E)->getBase());
  case Stmt::UnaryOperatorClass:
    switch (cast<UnaryOperator>(E)->getOpcode()) {
    case UO_Deref:
    case UO_AddrOf:
    case UO_PostInc:
    case UO_PostDec:
    case UO_PreInc:
    case UO_PreDec:
    case UO_Plus:
    case UO_Extension:
    case UO_Coawait:
      return Follow(cast<UnaryOperator>(E)->getSubExpr());
    // A number.
    case UO_Minus:
    case UO_Not:
    case UO_LNot:
    case UO_Real:
    case UO_Imag:
      return ByType();
    }
    return;
  case Stmt::BinaryOperatorClass:
  case Stmt::CompoundAssignOperatorClass: {
    const auto *Binary = cast<BinaryOperator>(E);
    switch (Binary->getOpcode()) {
    // The member the right side points to, the last one's value.
    case BO_PtrMemD:
    case BO_PtrMemI:
    case BO_Comma:
      return Follow(Binary->getRHS());
    // What is assigned to.
    case BO_Assign:
    case BO_AddAssign:
    case BO_SubAssign:
      return Follow(Binary->getLHS());
    // An array's step.
    case BO_Add:
    case BO_Sub:
      return Follow(Binary->getLHS()->getType()->isIntegralOrEnumerationType()
                        ? Binary->getRHS()
                        : Binary->getLHS());
    // A number.
    case BO_Mul:
    case BO_Div:
    case BO_Rem:
    case BO_Shl:
    case BO_Shr:
    case BO_Cmp:
    case BO_LT:
    case BO_GT:
    case BO_LE:
    case BO_GE:
    case BO_EQ:
    case BO_NE:
    case BO_And:
    case BO_Xor:
    case BO_Or:
    case BO_LAnd:
    case BO_LOr:
    case BO_MulAssign:
    case BO_DivAssign:
    case BO_RemAssign:
    case BO_ShlAssign:
    case BO_ShrAssign:
    case BO_AndAssign:
    case BO_XorAssign:
    case BO_OrAssign:
      return ByType();
    }
    return;
  }
  // A call's result: what a moving function or one declared so gives back of
  // what it is given, else as the function's result is written.
  case Stmt::CallExprClass:
  case Stmt::CXXMemberCallExprClass:
  case Stmt::CXXOperatorCallExprClass:
  case Stmt::UserDefinedLiteralClass:
  case Stmt::CUDAKernelCallExprClass: {
    const auto *Call = cast<CallExpr>(E);
    const FunctionDecl *Callee = Call->getDirectCallee();
    if (Callee && !isa<CXXMethodDecl>(Callee)) {
      CCalled Given;
      for (unsigned i = 0; i < Callee->getNumParams() && i < Call->getNumArgs();
           ++i)
        if (resultDesignatesParameter(Callee, i) ||
            (Call->getNumArgs() == 1 &&
             isMoveOrForwardFunction(identifierTextOf(Callee))))
          calledBy(Call->getArg(i), Cast, Context, Given);
      Into.add(Given);
      // (One that can be another function with static storage says what is given
      // may be kept, never that it isn't.)
      if (Given.declares() && !Given.bUndeclared &&
          !returnsPartOrStatic(Callee))
        return;
    }
    const FunctionTypeLoc Written =
        Callee ? Callee->getFunctionTypeLoc() : FunctionTypeLoc();
    const CParameters Result =
        Written ? writtenParameters(Written.getReturnLoc(), QualType())
                : CParameters();
    CCalled Declared;
    Declared.add(Result);
    if (!Declared.declares())
      return ByType();
    return Into.add(Result);
  }
  // Other values made or given here, by their type.
  case Stmt::AtomicExprClass:
  case Stmt::CoawaitExprClass:
  case Stmt::CoyieldExprClass:
  case Stmt::CXXNewExprClass:
  case Stmt::CXXScalarValueInitExprClass:
  case Stmt::ImplicitValueInitExprClass:
  case Stmt::VAArgExprClass:
  case Stmt::MSPropertyRefExprClass:
  case Stmt::MSPropertySubscriptExprClass:
  case Stmt::ObjCIvarRefExprClass:
  case Stmt::ObjCMessageExprClass:
  case Stmt::ObjCPropertyRefExprClass:
  case Stmt::ObjCSubscriptRefExprClass:
  // An object, whose own function is called, by its declaration.
  case Stmt::BlockExprClass:
  case Stmt::CXXConstructExprClass:
  case Stmt::CXXInheritedCtorInitExprClass:
  case Stmt::CXXStdInitializerListExprClass:
  case Stmt::CXXTemporaryObjectExprClass:
  case Stmt::CXXThisExprClass:
  case Stmt::LambdaExprClass:
  // No pointer to a function: null, a number, a truth value, text, a type.
  case Stmt::AddrLabelExprClass:
  case Stmt::ArrayInitIndexExprClass:
  case Stmt::ArraySectionExprClass:
  case Stmt::ArrayTypeTraitExprClass:
  case Stmt::AsTypeExprClass:
  case Stmt::CharacterLiteralClass:
  case Stmt::ConceptSpecializationExprClass:
  case Stmt::ConvertVectorExprClass:
  case Stmt::CXXBoolLiteralExprClass:
  case Stmt::CXXDeleteExprClass:
  case Stmt::CXXNoexceptExprClass:
  case Stmt::CXXNullPtrLiteralExprClass:
  case Stmt::CXXPseudoDestructorExprClass:
  case Stmt::CXXReflectExprClass:
  case Stmt::CXXRewrittenBinaryOperatorClass:
  case Stmt::CXXThrowExprClass:
  case Stmt::CXXTypeidExprClass:
  case Stmt::CXXUuidofExprClass:
  case Stmt::DesignatedInitExprClass:
  case Stmt::DesignatedInitUpdateExprClass:
  case Stmt::EmbedExprClass:
  case Stmt::ExpressionTraitExprClass:
  case Stmt::ExtVectorElementExprClass:
  case Stmt::FixedPointLiteralClass:
  case Stmt::FloatingLiteralClass:
  case Stmt::GNUNullExprClass:
  case Stmt::HLSLOutArgExprClass:
  case Stmt::ImaginaryLiteralClass:
  case Stmt::IntegerLiteralClass:
  case Stmt::MatrixElementExprClass:
  case Stmt::MatrixSingleSubscriptExprClass:
  case Stmt::MatrixSubscriptExprClass:
  case Stmt::NoInitExprClass:
  case Stmt::ObjCArrayLiteralClass:
  case Stmt::ObjCAvailabilityCheckExprClass:
  case Stmt::ObjCBoolLiteralExprClass:
  case Stmt::ObjCBoxedExprClass:
  case Stmt::ObjCDictionaryLiteralClass:
  case Stmt::ObjCEncodeExprClass:
  case Stmt::ObjCIndirectCopyRestoreExprClass:
  case Stmt::ObjCIsaExprClass:
  case Stmt::ObjCProtocolExprClass:
  case Stmt::ObjCSelectorExprClass:
  case Stmt::ObjCStringLiteralClass:
  case Stmt::OffsetOfExprClass:
  case Stmt::OMPArrayShapingExprClass:
  case Stmt::OMPIteratorExprClass:
  case Stmt::OpenACCAsteriskSizeExprClass:
  case Stmt::PredefinedExprClass:
  case Stmt::RequiresExprClass:
  case Stmt::ShuffleVectorExprClass:
  case Stmt::SizeOfPackExprClass:
  case Stmt::SourceLocExprClass:
  case Stmt::StringLiteralClass:
  case Stmt::SYCLUniqueStableNameExprClass:
  case Stmt::TypeTraitExprClass:
  case Stmt::UnaryExprOrTypeTraitExprClass:
    return ByType();
  // A template's own code, and what doesn't compile: nothing is told of it.
  case Stmt::CXXDependentScopeMemberExprClass:
  case Stmt::CXXExpansionSelectExprClass:
  case Stmt::CXXFoldExprClass:
  case Stmt::CXXUnresolvedConstructExprClass:
  case Stmt::DependentCoawaitExprClass:
  case Stmt::DependentScopeDeclRefExprClass:
  case Stmt::FunctionParmPackExprClass:
  case Stmt::PackExpansionExprClass:
  case Stmt::ParenListExprClass:
  case Stmt::RecoveryExprClass:
  case Stmt::SubstNonTypeTemplateParmPackExprClass:
  case Stmt::UnresolvedLookupExprClass:
  case Stmt::UnresolvedMemberExprClass:
    return;
  // No expression: every statement, by clang's own list.
  case Stmt::NoStmtClass:
#define ABSTRACT_STMT(Type)
#define EXPR(Type, Base)
#define STMT(Type, Base) case Stmt::Type##Class:
#include "clang/AST/StmtNodes.inc"
    return;
  }
}

llvm::SmallVector<const ParmVarDecl *, 2>
calledPointerParameters(const CallExpr *Call, unsigned iOperand,
                        ASTContext &Context) {
  llvm::SmallVector<const ParmVarDecl *, 2> Out;
  if (!Call || Call->getDirectCallee())
    return Out;
  const Expr *Callee = Call->getCallee()->IgnoreParens();
  if (const auto *Member = dyn_cast<BinaryOperator>(Callee);
      Member && Member->isPtrMemOp() &&
      Member->getRHS()->getType()->isMemberFunctionPointerType()) {
    if (iOperand == 0)
      return Out;
    --iOperand;
    Callee = Member->getRHS();
  }
  // (Again for each operand, and by each rule: told once.)
  const auto &Known = astCache<CCalledOf>(Context).Callees;
  auto Found = Known.find(Callee);
  if (Found == Known.end()) {
    CCalled Of;
    calledBy(Callee, nullptr, Context, Of);
    Found = astCache<CCalledOf>(Context)
                .Callees.try_emplace(Callee, std::move(Of))
                .first;
  }
  for (const CParameters &Each : Found->second.Pointers)
    if (iOperand < Each.size())
      Out.push_back(Each[iOperand]);
  return Out;
}

bool pointerParameterKeeps(const ParmVarDecl *Parameter) {
  return llvm::any_of(Parameter->specific_attrs<AnnotateAttr>(),
                      [](const AnnotateAttr *Attribute) {
                        return Attribute->getAnnotation() ==
                               AnnotationKeepsArgument;
                      });
}

} // namespace clang::tidy::malterlib
