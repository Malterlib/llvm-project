//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "WrittenCode.h"
#include "NamingUtils.h"
#include "StackSegments.h"
#include "clang/AST/ExprCXX.h"
#include "clang/AST/ExprObjC.h"
#include "llvm/ADT/DenseMap.h"

// Every switch over a kind of clang's lists all of them, no default, so that
// one added there is an error here until it is classified.
#pragma clang diagnostic error "-Wswitch"

namespace clang::tidy::malterlib {

namespace {
struct CConstructors {
  /// By the pointer that mustn't be read, null of none.
  llvm::DenseMap<std::pair<const CXXConstructorDecl *, const FieldDecl *>, bool>
      Of;
};
} // namespace

/// Whether the pointer \p E is made by a cast to an unrelated type: what is
/// reached by it needn't be what its type says.
static bool reinterprets(const Expr *E) {
  while (E) {
    E = E->IgnoreParens();
    const auto *Cast = dyn_cast<CastExpr>(E);
    if (!Cast)
      return false;
    switch (Cast->getCastKind()) {
    case CK_NoOp:
    case CK_LValueToRValue:
    case CK_ArrayToPointerDecay:
    case CK_DerivedToBase:
    case CK_UncheckedDerivedToBase:
    case CK_BaseToDerived:
      break;
    default:
      return true;
    }
    E = Cast->getSubExpr();
  }
  return false;
}

/// Whether the load of the glvalue \p E can't be one of \p Pointer: its storage
/// is a variable's or another member's, or by its type, reached by no cast, it
/// is a number. Anything else can be.
static bool loadsAnother(const Expr *E, const FieldDecl *Pointer) {
  if (stackNearlyExhausted())
    return withStack([&] { return loadsAnother(E, Pointer); });
  E = E->IgnoreParens();
  const QualType Type = E->getType();
  // (A character or a byte can be one of anything.)
  const bool bNumber =
      (Type->isArithmeticType() || Type->isEnumeralType()) &&
      !Type->isAnyCharacterType() && !Type->isStdByteType();
  if (const auto *Cast = dyn_cast<CastExpr>(E))
    return !reinterprets(E) && loadsAnother(Cast->getSubExpr(), Pointer);
  if (const auto *Opaque = dyn_cast<OpaqueValueExpr>(E))
    return Opaque->getSourceExpr() &&
           loadsAnother(Opaque->getSourceExpr(), Pointer);
  if (isa<MaterializeTemporaryExpr, StringLiteral, PredefinedExpr,
          CompoundLiteralExpr>(E))
    return true;
  if (const auto *Name = dyn_cast<DeclRefExpr>(E)) {
    if (const auto *Binding = dyn_cast<BindingDecl>(Name->getDecl()))
      return Binding->getBinding() &&
             loadsAnother(Binding->getBinding(), Pointer);
    return isa<VarDecl>(Name->getDecl()) &&
           (bNumber || !Name->getDecl()->getType()->isReferenceType());
  }
  if (const auto *Member = dyn_cast<MemberExpr>(E)) {
    const auto *Field = dyn_cast<FieldDecl>(Member->getMemberDecl());
    if (!Field)
      return isa<VarDecl>(Member->getMemberDecl()) &&
             (bNumber ||
              !Member->getMemberDecl()->getType()->isReferenceType());
    // (A member of the object that is made, which is new.)
    if (isa<CXXThisExpr>(Member->getBase()->IgnoreParenImpCasts()))
      return !Field->getType()->isReferenceType() || bNumber;
    return Field->getCanonicalDecl() != Pointer->getCanonicalDecl() &&
           !reinterprets(Member->getBase()) &&
           (bNumber || (!Field->getParent()->isUnion() &&
                        !Field->getType()->isReferenceType()));
  }
  if (const auto *Element = dyn_cast<ArraySubscriptExpr>(E)) {
    const Expr *Array = Element->getBase()->IgnoreParens();
    if (const auto *Decayed = dyn_cast<ImplicitCastExpr>(Array);
        Decayed && Decayed->getCastKind() == CK_ArrayToPointerDecay)
      return loadsAnother(Decayed->getSubExpr(), Pointer);
    return bNumber && !reinterprets(Array);
  }
  if (const auto *Arms = dyn_cast<ConditionalOperator>(E))
    return loadsAnother(Arms->getTrueExpr(), Pointer) &&
           loadsAnother(Arms->getFalseExpr(), Pointer);
  if (const auto *Unary = dyn_cast<UnaryOperator>(E))
    return Unary->getOpcode() == UO_Deref && bNumber &&
           !reinterprets(Unary->getSubExpr());
  return false;
}

bool runsNoWrittenCode(const CXXConstructorDecl *Constructor,
                       ASTContext &Context, const CReadPointer *pUnread) {
  if (!Constructor || Constructor->isUserProvided() ||
      Constructor->isInheritingConstructor())
    return false;
  if (pUnread && Constructor->isCopyOrMoveConstructor() &&
      pUnread->fHolds(Constructor->getParent()))
    return false;
  if (Constructor->isTrivial())
    return true;
  const FunctionDecl *Definition = nullptr;
  if (!Constructor->hasBody(Definition))
    return false;
  // (Told once: classes of classes meet the same ones along many ways. One that
  // is met again while it is told runs code.)
  Constructor = cast<CXXConstructorDecl>(Definition);
  const std::pair<const CXXConstructorDecl *, const FieldDecl *> Key{
      Constructor, pUnread ? pUnread->Pointer : nullptr};
  if (const auto [It, bNew] =
          astCache<CConstructors>(Context).Of.try_emplace(Key, false);
      !bNew)
    return It->second;
  const bool bNone =
      llvm::all_of(Constructor->inits(), [&](const CXXCtorInitializer *Each) {
        return runsNoWrittenCode(Each->getInit(), Context, pUnread);
      });
  astCache<CConstructors>(Context).Of[Key] = bNone;
  return bNone;
}

bool runsNoWrittenCode(const Expr *E, ASTContext &Context,
                       const CReadPointer *pUnread) {
  if (stackNearlyExhausted())
    return withStack([&] { return runsNoWrittenCode(E, Context, pUnread); });
  if (!E)
    return true;
  auto None = [&](const Expr *Each) {
    return runsNoWrittenCode(Each, Context, pUnread);
  };
  auto Parts = [&] {
    return llvm::all_of(E->children(), [&](const Stmt *Each) {
      const auto *Part = dyn_cast_or_null<Expr>(Each);
      return !Each || (Part && None(Part));
    });
  };
  switch (E->getStmtClass()) {
  // A construction: the constructor's, and what it is given.
  case Stmt::CXXConstructExprClass:
  case Stmt::CXXTemporaryObjectExprClass: {
    const auto *Construct = cast<CXXConstructExpr>(E);
    return runsNoWrittenCode(Construct->getConstructor(), Context, pUnread) &&
           llvm::all_of(Construct->arguments(), None);
  }
  // A list: its elements, and what each element it leaves out is made of.
  case Stmt::InitListExprClass: {
    const auto *List = cast<InitListExpr>(E);
    if (!List->isSemanticForm())
      List = List->getSemanticForm();
    return llvm::all_of(List->inits(), None) && None(List->getArrayFiller());
  }
  case Stmt::CXXParenListInitExprClass: {
    const auto *List = cast<CXXParenListInitExpr>(E);
    return llvm::all_of(List->getInitExprs(), None) &&
           None(List->getArrayFiller());
  }
  // A copy of an array, by the copy of an element.
  case Stmt::ArrayInitLoopExprClass:
    return None(cast<ArrayInitLoopExpr>(E)->getCommonExpr()) &&
           None(cast<ArrayInitLoopExpr>(E)->getSubExpr());
  case Stmt::OpaqueValueExprClass:
    return None(cast<OpaqueValueExpr>(E)->getSourceExpr());
  case Stmt::CXXDefaultInitExprClass:
    return None(cast<CXXDefaultInitExpr>(E)->getExpr());
  case Stmt::CXXDefaultArgExprClass:
    return None(cast<CXXDefaultArgExpr>(E)->getExpr());
  // Making a closure or a block: what it captures, not its body.
  case Stmt::LambdaExprClass:
    return llvm::all_of(cast<LambdaExpr>(E)->capture_inits(), None);
  case Stmt::BlockExprClass:
    return llvm::all_of(cast<BlockExpr>(E)->getBlockDecl()->captures(),
                        [&](const BlockDecl::Capture &Each) {
                          // (Copied without an expression: a trivial copy.)
                          const auto *Class =
                              Each.getVariable()->getType()->getAsCXXRecordDecl();
                          return !(pUnread && !Each.isByRef() && Class &&
                                   pUnread->fHolds(Class)) &&
                                 None(Each.getCopyExpr());
                        });
  // A cast: what is cast, and the load that it makes. (The bytes of an object,
  // read as another, can be the pointer's.)
  case Stmt::BuiltinBitCastExprClass:
  case Stmt::CStyleCastExprClass:
  case Stmt::CXXAddrspaceCastExprClass:
  case Stmt::CXXConstCastExprClass:
  case Stmt::CXXDynamicCastExprClass:
  case Stmt::CXXFunctionalCastExprClass:
  case Stmt::CXXReinterpretCastExprClass:
  case Stmt::CXXStaticCastExprClass:
  case Stmt::ImplicitCastExprClass: {
    const auto *Cast = cast<CastExpr>(E);
    if (pUnread && (Cast->getCastKind() == CK_LValueToRValueBitCast ||
                    (Cast->getCastKind() == CK_LValueToRValue &&
                     !loadsAnother(Cast->getSubExpr(), pUnread->Pointer))))
      return false;
    return Parts();
  }
  // What holds, steps or computes: what it is made of.
  case Stmt::ArraySubscriptExprClass:
  case Stmt::BinaryConditionalOperatorClass:
  case Stmt::CompoundLiteralExprClass:
  case Stmt::ConditionalOperatorClass:
  case Stmt::ConstantExprClass:
  case Stmt::ConvertVectorExprClass:
  case Stmt::CXXStdInitializerListExprClass:
  case Stmt::ExprWithCleanupsClass:
  case Stmt::ExtVectorElementExprClass:
  case Stmt::MaterializeTemporaryExprClass:
  case Stmt::MemberExprClass:
  case Stmt::ParenExprClass:
  case Stmt::ShuffleVectorExprClass:
    return Parts();
  case Stmt::SubstNonTypeTemplateParmExprClass:
    return None(cast<SubstNonTypeTemplateParmExpr>(E)->getReplacement());
  case Stmt::GenericSelectionExprClass:
    return !cast<GenericSelectionExpr>(E)->isResultDependent() &&
           None(cast<GenericSelectionExpr>(E)->getResultExpr());
  case Stmt::ChooseExprClass:
    return !cast<ChooseExpr>(E)->isConditionDependent() &&
           None(cast<ChooseExpr>(E)->getChosenSubExpr());
  case Stmt::PackIndexingExprClass:
    return cast<PackIndexingExpr>(E)->isFullySubstituted() &&
           None(cast<PackIndexingExpr>(E)->getSelectedExpr());
  case Stmt::UnaryOperatorClass:
    switch (cast<UnaryOperator>(E)->getOpcode()) {
    case UO_AddrOf:
    case UO_Deref:
    case UO_Plus:
    case UO_Minus:
    case UO_Not:
    case UO_LNot:
    case UO_Real:
    case UO_Imag:
    case UO_Extension:
      return Parts();
    // (A store written there.)
    case UO_PostInc:
    case UO_PostDec:
    case UO_PreInc:
    case UO_PreDec:
    case UO_Coawait:
      return false;
    }
    return false;
  // (An assignment is a store written there.)
  case Stmt::BinaryOperatorClass:
    return !cast<BinaryOperator>(E)->isAssignmentOp() && Parts();
  // A name, a value, and what isn't evaluated.
  case Stmt::AddrLabelExprClass:
  case Stmt::ArrayInitIndexExprClass:
  case Stmt::ArrayTypeTraitExprClass:
  case Stmt::CharacterLiteralClass:
  case Stmt::ConceptSpecializationExprClass:
  case Stmt::CXXBoolLiteralExprClass:
  case Stmt::CXXNoexceptExprClass:
  case Stmt::CXXNullPtrLiteralExprClass:
  case Stmt::CXXScalarValueInitExprClass:
  case Stmt::CXXThisExprClass:
  case Stmt::CXXUuidofExprClass:
  case Stmt::DeclRefExprClass:
  case Stmt::EmbedExprClass:
  case Stmt::ExpressionTraitExprClass:
  case Stmt::FixedPointLiteralClass:
  case Stmt::FloatingLiteralClass:
  case Stmt::GNUNullExprClass:
  case Stmt::ImaginaryLiteralClass:
  case Stmt::ImplicitValueInitExprClass:
  case Stmt::IntegerLiteralClass:
  case Stmt::NoInitExprClass:
  case Stmt::OffsetOfExprClass:
  case Stmt::PredefinedExprClass:
  case Stmt::RequiresExprClass:
  case Stmt::SizeOfPackExprClass:
  case Stmt::SourceLocExprClass:
  case Stmt::StringLiteralClass:
  case Stmt::SYCLUniqueStableNameExprClass:
  case Stmt::TypeTraitExprClass:
  case Stmt::UnaryExprOrTypeTraitExprClass:
    return true;
  // A temporary with a destructor that isn't trivial: its end runs it.
  case Stmt::CXXBindTemporaryExprClass:
  // Calls, and what runs one.
  case Stmt::CallExprClass:
  case Stmt::CUDAKernelCallExprClass:
  case Stmt::CXXMemberCallExprClass:
  case Stmt::CXXOperatorCallExprClass:
  case Stmt::CXXRewrittenBinaryOperatorClass:
  case Stmt::UserDefinedLiteralClass:
  case Stmt::CXXDeleteExprClass:
  case Stmt::CXXNewExprClass:
  case Stmt::CXXInheritedCtorInitExprClass:
  case Stmt::CoawaitExprClass:
  case Stmt::CoyieldExprClass:
  case Stmt::MSPropertyRefExprClass:
  case Stmt::MSPropertySubscriptExprClass:
  // Statements of their own, a throw, a store.
  case Stmt::StmtExprClass:
  case Stmt::CXXThrowExprClass:
  case Stmt::AtomicExprClass:
  case Stmt::CompoundAssignOperatorClass:
  case Stmt::CXXTypeidExprClass:
  case Stmt::VAArgExprClass:
  // What isn't told here: it runs code.
  case Stmt::ArraySectionExprClass:
  case Stmt::AsTypeExprClass:
  case Stmt::CXXPseudoDestructorExprClass:
  case Stmt::CXXReflectExprClass:
  case Stmt::DesignatedInitExprClass:
  case Stmt::DesignatedInitUpdateExprClass:
  case Stmt::HLSLOutArgExprClass:
  case Stmt::MatrixElementExprClass:
  case Stmt::MatrixSingleSubscriptExprClass:
  case Stmt::MatrixSubscriptExprClass:
  case Stmt::ObjCArrayLiteralClass:
  case Stmt::ObjCAvailabilityCheckExprClass:
  case Stmt::ObjCBoolLiteralExprClass:
  case Stmt::ObjCBoxedExprClass:
  case Stmt::ObjCBridgedCastExprClass:
  case Stmt::ObjCDictionaryLiteralClass:
  case Stmt::ObjCEncodeExprClass:
  case Stmt::ObjCIndirectCopyRestoreExprClass:
  case Stmt::ObjCIsaExprClass:
  case Stmt::ObjCIvarRefExprClass:
  case Stmt::ObjCMessageExprClass:
  case Stmt::ObjCPropertyRefExprClass:
  case Stmt::ObjCProtocolExprClass:
  case Stmt::ObjCSelectorExprClass:
  case Stmt::ObjCStringLiteralClass:
  case Stmt::ObjCSubscriptRefExprClass:
  case Stmt::OMPArrayShapingExprClass:
  case Stmt::OMPIteratorExprClass:
  case Stmt::OpenACCAsteriskSizeExprClass:
  case Stmt::PseudoObjectExprClass:
  case Stmt::RecoveryExprClass:
  // A template's own code.
  case Stmt::CXXDependentScopeMemberExprClass:
  case Stmt::CXXExpansionSelectExprClass:
  case Stmt::CXXFoldExprClass:
  case Stmt::CXXUnresolvedConstructExprClass:
  case Stmt::DependentCoawaitExprClass:
  case Stmt::DependentScopeDeclRefExprClass:
  case Stmt::FunctionParmPackExprClass:
  case Stmt::PackExpansionExprClass:
  case Stmt::ParenListExprClass:
  case Stmt::SubstNonTypeTemplateParmPackExprClass:
  case Stmt::UnresolvedLookupExprClass:
  case Stmt::UnresolvedMemberExprClass:
    return false;
  // No expression: every statement, by clang's own list.
  case Stmt::NoStmtClass:
#define ABSTRACT_STMT(Type)
#define EXPR(Type, Base)
#define STMT(Type, Base) case Stmt::Type##Class:
#include "clang/AST/StmtNodes.inc"
    return false;
  }
  return false;
}

} // namespace clang::tidy::malterlib
