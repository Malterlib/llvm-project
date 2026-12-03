//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "CastAwayConstClassifier.h"
#include "NamingUtils.h"
#include "clang/AST/ASTTypeTraits.h"
#include "clang/AST/Expr.h"
#include "clang/AST/ExprCXX.h"
#include "clang/AST/ExprConcepts.h"
#include "clang/AST/ExprObjC.h"
#include "clang/AST/ExprOpenMP.h"
#include "clang/AST/StmtCXX.h"
#include "clang/AST/StmtObjC.h"
#include "clang/AST/StmtOpenACC.h"
#include "clang/AST/StmtOpenMP.h"
#include "clang/AST/StmtSYCL.h"

// Every switch over a kind of clang's lists all of them, with no default, so
// that one clang adds is an error here until it is classified.
#pragma clang diagnostic error "-Wswitch"

namespace clang::tidy::malterlib::castaway {

namespace {

CNode node(EKind Kind, const Expr *Operand = nullptr,
           const Expr *Second = nullptr) {
  CNode Node;
  Node.Kind = Kind;
  Node.Operand = Operand;
  Node.Second = Second;
  return Node;
}

/// The classification of one statement, by its class: an overload for each
/// concrete class of clang's list, which the dispatch generated from that
/// list calls; the template is deleted, so that a class without its own
/// overload doesn't compile rather than fall back to one of a base.
class CClassifier {
public:
  explicit CClassifier(const ASTContext &Context) : Context(Context) {}

  template <typename t_CStmt> CNode of(const t_CStmt *) = delete;

  // Families classified as one: OpenMP and OpenACC directives aren't
  // modelled.
#define STMT(Type, Base)
#define OMPEXECUTABLEDIRECTIVE(Type, Base)                                     \
  CNode of(const Type *) { return node(EKind::NotClassified); }
#define OPENACCCONSTRUCTSTMT(Type, Base)                                       \
  CNode of(const Type *) { return node(EKind::NotClassified); }
#include "clang/AST/StmtNodes.inc"

  // ----- statements ---------------------------------------------------------
  CNode of(const WhileStmt *S) { return node(EKind::Statement, S->getCond()); }
  CNode of(const LabelStmt *) { return node(EKind::Statement); }
  CNode of(const AttributedStmt *S) {
    // Its attributes' expressions aren't evaluated (`[[assume(...)]]`).
    CNode Node = node(EKind::Statement);
    Node.Attributes = S->getAttrs();
    return Node;
  }
  CNode of(const SwitchStmt *S) { return node(EKind::Statement, S->getCond()); }
  CNode of(const DefaultStmt *) { return node(EKind::Statement); }
  CNode of(const CaseStmt *) { return node(EKind::Statement); }
  CNode of(const NullStmt *) { return node(EKind::Statement); }
  CNode of(const ContinueStmt *) { return node(EKind::Statement); }
  CNode of(const BreakStmt *) { return node(EKind::Statement); }
  CNode of(const IndirectGotoStmt *S) {
    return node(EKind::Statement, S->getTarget());
  }
  CNode of(const IfStmt *S) { return node(EKind::Statement, S->getCond()); }
  CNode of(const GotoStmt *) { return node(EKind::Statement); }
  CNode of(const ForStmt *S) { return node(EKind::Statement, S->getCond()); }
  CNode of(const DoStmt *S) { return node(EKind::Statement, S->getCond()); }
  CNode of(const DeferStmt *) { return node(EKind::Statement); }
  CNode of(const CompoundStmt *) { return node(EKind::Statement); }
  CNode of(const CXXTryStmt *) { return node(EKind::Statement); }
  CNode of(const CXXForRangeStmt *S) {
    return node(EKind::Statement, S->getRangeInit());
  }
  CNode of(const CXXCatchStmt *) { return node(EKind::Statement); }
  CNode of(const CoroutineBodyStmt *) { return node(EKind::Statement); }
  CNode of(const CXXExpansionStmtInstantiation *) {
    return node(EKind::Statement);
  }
  CNode of(const CXXExpansionStmtPattern *) { return node(EKind::Dependent); }
  CNode of(const SEHTryStmt *) { return node(EKind::Statement); }
  CNode of(const SEHLeaveStmt *) { return node(EKind::Statement); }
  CNode of(const SEHFinallyStmt *) { return node(EKind::Statement); }
  CNode of(const SEHExceptStmt *S) {
    return node(EKind::Statement, S->getFilterExpr());
  }
  CNode of(const ObjCForCollectionStmt *S) {
    return node(EKind::Statement, S->getCollection());
  }
  CNode of(const ObjCAutoreleasePoolStmt *) { return node(EKind::Statement); }
  CNode of(const ObjCAtTryStmt *) { return node(EKind::Statement); }
  CNode of(const ObjCAtThrowStmt *S) {
    return node(EKind::Statement, S->getThrowExpr());
  }
  CNode of(const ObjCAtSynchronizedStmt *S) {
    return node(EKind::Statement, S->getSynchExpr());
  }
  CNode of(const ObjCAtFinallyStmt *) { return node(EKind::Statement); }
  CNode of(const ObjCAtCatchStmt *) { return node(EKind::Statement); }
  CNode of(const MSDependentExistsStmt *) { return node(EKind::Dependent); }
  CNode of(const UnresolvedSYCLKernelCallStmt *) {
    return node(EKind::Dependent);
  }
  CNode of(const SYCLKernelCallStmt *) { return node(EKind::NotClassified); }
  CNode of(const OMPCanonicalLoop *) { return node(EKind::NotClassified); }
  CNode of(const CapturedStmt *) { return node(EKind::NotClassified); }
  CNode of(const GCCAsmStmt *) { return node(EKind::NotClassified); }
  CNode of(const MSAsmStmt *) { return node(EKind::NotClassified); }
  CNode of(const DeclStmt *) { return node(EKind::DeclarationStatement); }
  CNode of(const ReturnStmt *S) {
    return node(EKind::Return, S->getRetValue());
  }
  CNode of(const CoreturnStmt *S) {
    return node(EKind::Coreturn, S->getOperand());
  }

  // ----- wrappers -----------------------------------------------------------
  CNode of(const ParenExpr *E) { return node(EKind::Paren, E->getSubExpr()); }
  CNode of(const ExprWithCleanups *E) {
    return node(EKind::FullExpression, E->getSubExpr());
  }
  CNode of(const ConstantExpr *E) {
    return node(EKind::FullExpression, E->getSubExpr());
  }
  CNode of(const CXXBindTemporaryExpr *E) {
    return node(EKind::BindTemporary, E->getSubExpr());
  }
  CNode of(const OpaqueValueExpr *E) {
    return node(EKind::OpaqueValue, E->getSourceExpr());
  }
  CNode of(const SubstNonTypeTemplateParmExpr *E) {
    return node(EKind::SubstitutedParameter, E->getReplacement());
  }
  CNode of(const CXXDefaultArgExpr *E) {
    return node(EKind::DefaultArgument, E->getExpr());
  }
  CNode of(const CXXDefaultInitExpr *E) {
    return node(EKind::DefaultInitializer, E->getExpr());
  }
  CNode of(const GenericSelectionExpr *E) {
    return node(EKind::Selection,
                E->isResultDependent() ? nullptr : E->getResultExpr(),
                E->isExprPredicate() ? E->getControllingExpr() : nullptr);
  }
  CNode of(const ChooseExpr *E) {
    return node(EKind::Selection,
                E->isConditionDependent() ? nullptr : E->getChosenSubExpr());
  }
  CNode of(const PackIndexingExpr *E) {
    return node(EKind::Selection, E->isInstantiationDependent()
                                      ? nullptr
                                      : E->getSelectedExpr());
  }
  CNode of(const PseudoObjectExpr *E) {
    return node(EKind::PseudoObject, E->getResultExpr());
  }
  CNode of(const CXXRewrittenBinaryOperator *E) {
    return node(EKind::Rewritten, E->getSemanticForm());
  }
  CNode of(const StmtExpr *E) {
    const CompoundStmt *Block = E->getSubStmt();
    const Expr *Value = nullptr;
    if (Block && !Block->body_empty())
      Value = dyn_cast<Expr>(Block->body_back());
    return node(EKind::StatementExpression, Value);
  }

  // ----- conversions --------------------------------------------------------
  CNode cast(const CastExpr *E, ECastSyntax Syntax) {
    CNode Node = node(EKind::Cast, E->getSubExpr());
    Node.Conversion = conversionOf(E->getCastKind());
    Node.Explicit = Syntax != ECastSyntax::Implicit;
    Node.Syntax = Syntax;
    return Node;
  }
  CNode of(const ImplicitCastExpr *E) {
    return cast(E, ECastSyntax::Implicit);
  }
  CNode of(const ObjCBridgedCastExpr *E) {
    return cast(E, ECastSyntax::ObjCBridged);
  }
  CNode of(const CXXStaticCastExpr *E) { return cast(E, ECastSyntax::Static); }
  CNode of(const CXXReinterpretCastExpr *E) {
    return cast(E, ECastSyntax::Reinterpret);
  }
  CNode of(const CXXDynamicCastExpr *E) {
    return cast(E, ECastSyntax::Dynamic);
  }
  CNode of(const CXXConstCastExpr *E) { return cast(E, ECastSyntax::Const); }
  CNode of(const CXXAddrspaceCastExpr *E) {
    return cast(E, ECastSyntax::Addrspace);
  }
  CNode of(const CXXFunctionalCastExpr *E) {
    return cast(E, ECastSyntax::Functional);
  }
  CNode of(const CStyleCastExpr *E) { return cast(E, ECastSyntax::CStyle); }
  CNode of(const BuiltinBitCastExpr *E) {
    return cast(E, ECastSyntax::BuiltinBitCast);
  }

  // ----- initializations ----------------------------------------------------
  CNode of(const InitListExpr *E) {
    // The syntactic form of braces that have a semantic one is told by it.
    if (E->isSyntacticForm() && E->getSemanticForm())
      return node(EKind::SyntacticForm);
    return node(EKind::InitList);
  }
  CNode of(const DesignatedInitExpr *) { return node(EKind::SyntacticForm); }
  CNode of(const DesignatedInitUpdateExpr *) {
    return node(EKind::DesignatedUpdate);
  }
  CNode of(const CXXParenListInitExpr *) { return node(EKind::ParenListInit); }
  CNode of(const ArrayInitLoopExpr *) { return node(EKind::ArrayInitLoop); }
  CNode of(const CXXThrowExpr *E) { return node(EKind::Throw, E->getSubExpr()); }
  CNode of(const CXXStdInitializerListExpr *E) {
    return node(EKind::InitializerList, E->getSubExpr());
  }
  CNode of(const CXXNewExpr *) { return node(EKind::New); }
  CNode of(const CompoundLiteralExpr *E) {
    return node(EKind::CompoundLiteral, E->getInitializer());
  }
  CNode of(const MaterializeTemporaryExpr *E) {
    return node(EKind::Temporary, E->getSubExpr());
  }

  // ----- calls --------------------------------------------------------------
  CNode of(const CallExpr *E) {
    // A builtin that doesn't evaluate its arguments (`__builtin_constant_p`,
    // `__builtin_assume`, `__assume`, ...), by the shared helper that the
    // other checks use, one list: its arguments are unevaluated operands.
    if (hasUnevaluatedOperands(E))
      return node(EKind::UnevaluatedOperand);
    return node(EKind::FunctionCall);
  }
  CNode of(const UserDefinedLiteral *) { return node(EKind::FunctionCall); }
  CNode of(const CXXOperatorCallExpr *E) {
    // Of an operator member function with an implicit object, the first
    // argument is the object (of a static one, evaluated and dropped), and
    // the parameters are given the rest; with an explicit object parameter,
    // the first argument is that parameter's.
    CNode Node = node(EKind::FunctionCall);
    const auto *Method = llvm::dyn_cast_or_null<CXXMethodDecl>(E->getCalleeDecl());
    if (Method && !Method->isExplicitObjectMemberFunction()) {
      Node.ArgumentShift = 1;
      if (Method->isInstance() && E->getNumArgs() > 0)
        Node.Operand = E->getArg(0);
    }
    return Node;
  }
  CNode of(const CXXMemberCallExpr *E) {
    // The object it is called on, given by a pointer through `->` or `->*`.
    CNode Node = node(EKind::FunctionCall, E->getImplicitObjectArgument());
    const Expr *Callee = E->getCallee()->IgnoreParens();
    if (const auto *Member = llvm::dyn_cast<MemberExpr>(Callee))
      Node.Arrow = Member->isArrow();
    else if (const auto *Binary = llvm::dyn_cast<BinaryOperator>(Callee))
      Node.Arrow = Binary->getOpcode() == BO_PtrMemI;
    return Node;
  }
  CNode of(const CUDAKernelCallExpr *) { return node(EKind::FunctionCall); }
  CNode of(const CXXConstructExpr *) { return node(EKind::Construction); }
  CNode of(const CXXTemporaryObjectExpr *) {
    return node(EKind::Construction);
  }
  CNode of(const CXXInheritedCtorInitExpr *) {
    return node(EKind::InheritedConstruction);
  }
  CNode of(const ObjCMessageExpr *) { return node(EKind::ObjCMessage); }
  CNode of(const ObjCArrayLiteral *) { return node(EKind::ObjCLiteral); }
  CNode of(const ObjCDictionaryLiteral *) { return node(EKind::ObjCLiteral); }
  CNode of(const ObjCBoxedExpr *) { return node(EKind::ObjCLiteral); }

  // ----- unevaluated --------------------------------------------------------
  CNode of(const UnaryExprOrTypeTraitExpr *E) {
    // The operand of `sizeof` of an array of variable length is evaluated.
    if ((E->getKind() == UETT_SizeOf || E->getKind() == UETT_CountOf) &&
        E->getTypeOfArgument()->isVariableArrayType())
      return node(EKind::EvaluatedQuery);
    return node(EKind::UnevaluatedOperand);
  }
  CNode of(const CXXTypeidExpr *E) {
    // Of a glvalue of a polymorphic class, its dynamic type is read.
    return node(E->isPotentiallyEvaluated() ? EKind::EvaluatedQuery
                                            : EKind::UnevaluatedOperand);
  }
  CNode of(const TypeTraitExpr *) { return node(EKind::UnevaluatedOperand); }
  CNode of(const SizeOfPackExpr *) { return node(EKind::UnevaluatedOperand); }
  CNode of(const RequiresExpr *) { return node(EKind::UnevaluatedOperand); }
  CNode of(const ConceptSpecializationExpr *) {
    return node(EKind::UnevaluatedOperand);
  }
  CNode of(const ExpressionTraitExpr *) {
    return node(EKind::UnevaluatedOperand);
  }
  CNode of(const ArrayTypeTraitExpr *) {
    return node(EKind::UnevaluatedOperand);
  }
  CNode of(const CXXUuidofExpr *) { return node(EKind::UnevaluatedOperand); }
  CNode of(const CXXNoexceptExpr *) { return node(EKind::UnevaluatedOperand); }
  CNode of(const CXXReflectExpr *) { return node(EKind::UnevaluatedOperand); }

  // ----- leaves -------------------------------------------------------------
  CNode of(const DeclRefExpr *E) {
    CNode Node = node(EKind::Name);
    Node.Declared = E->getDecl();
    Node.Arguments = E->template_arguments();
    return Node;
  }
  CNode of(const MemberExpr *E) {
    CNode Node = node(EKind::Member, E->getBase());
    Node.Declared = E->getMemberDecl();
    Node.Arrow = E->isArrow();
    Node.Arguments = E->template_arguments();
    return Node;
  }
  CNode of(const ObjCIvarRefExpr *E) {
    CNode Node = node(EKind::Ivar, E->getBase());
    Node.Declared = E->getDecl();
    Node.Arrow = E->isArrow();
    return Node;
  }
  CNode of(const CXXThisExpr *) { return node(EKind::This); }
  CNode of(const StringLiteral *) { return node(EKind::String); }
  CNode of(const ObjCStringLiteral *) { return node(EKind::String); }
  CNode of(const PredefinedExpr *) { return node(EKind::String); }
  CNode of(const CXXNullPtrLiteralExpr *) { return node(EKind::Null); }
  CNode of(const GNUNullExpr *) { return node(EKind::Null); }
  CNode of(const IntegerLiteral *) { return node(EKind::Literal); }
  CNode of(const FloatingLiteral *) { return node(EKind::Literal); }
  CNode of(const FixedPointLiteral *) { return node(EKind::Literal); }
  CNode of(const CharacterLiteral *) { return node(EKind::Literal); }
  CNode of(const ImaginaryLiteral *) { return node(EKind::Literal); }
  CNode of(const CXXBoolLiteralExpr *) { return node(EKind::Literal); }
  CNode of(const ObjCBoolLiteralExpr *) { return node(EKind::Literal); }
  CNode of(const ObjCSelectorExpr *) { return node(EKind::Literal); }
  CNode of(const ObjCProtocolExpr *) { return node(EKind::Literal); }
  CNode of(const ObjCEncodeExpr *) { return node(EKind::Literal); }
  CNode of(const ObjCAvailabilityCheckExpr *) { return node(EKind::Literal); }
  CNode of(const SourceLocExpr *) { return node(EKind::Literal); }
  CNode of(const EmbedExpr *) { return node(EKind::Literal); }
  CNode of(const AddrLabelExpr *) { return node(EKind::Literal); }
  CNode of(const ImplicitValueInitExpr *) { return node(EKind::Literal); }
  CNode of(const NoInitExpr *) { return node(EKind::Literal); }
  CNode of(const CXXScalarValueInitExpr *) { return node(EKind::Literal); }
  CNode of(const ArrayInitIndexExpr *) { return node(EKind::Literal); }
  CNode of(const VAArgExpr *) { return node(EKind::VariableArgument); }

  // ----- operations ---------------------------------------------------------
  CNode of(const UnaryOperator *E) {
    CNode Node = node(EKind::NotClassified, E->getSubExpr());
    Node.Unary = E->getOpcode();
    switch (E->getOpcode()) {
    case UO_PostInc:
    case UO_PostDec:
    case UO_PreInc:
    case UO_PreDec:
      Node.Kind = EKind::Increment;
      break;
    case UO_AddrOf:
      Node.Kind = EKind::AddressOf;
      break;
    case UO_Deref:
      Node.Kind = EKind::Dereference;
      break;
    case UO_Plus:
    case UO_Minus:
    case UO_Not:
      Node.Kind = EKind::UnaryArithmetic;
      break;
    case UO_LNot:
      Node.Kind = EKind::LogicalNot;
      break;
    case UO_Real:
    case UO_Imag:
      Node.Kind = EKind::RealImaginary;
      break;
    case UO_Extension:
      Node.Kind = EKind::Extension;
      break;
    // Only in what is dependent.
    case UO_Coawait:
      Node.Kind = EKind::Dependent;
      break;
    }
    return Node;
  }
  CNode binary(const BinaryOperator *E) {
    CNode Node = node(EKind::NotClassified, E->getLHS(), E->getRHS());
    Node.Binary = E->getOpcode();
    switch (E->getOpcode()) {
    case BO_PtrMemD:
    case BO_PtrMemI:
      Node.Kind = EKind::PointerToMember;
      break;
    case BO_Mul:
    case BO_Div:
    case BO_Rem:
      Node.Kind = EKind::Multiplicative;
      break;
    case BO_Add:
    case BO_Sub:
      Node.Kind = EKind::Additive;
      break;
    case BO_Shl:
    case BO_Shr:
      Node.Kind = EKind::Shift;
      break;
    case BO_Cmp:
    case BO_LT:
    case BO_GT:
    case BO_LE:
    case BO_GE:
    case BO_EQ:
    case BO_NE:
      Node.Kind = EKind::Comparison;
      break;
    case BO_And:
    case BO_Xor:
    case BO_Or:
      Node.Kind = EKind::Bitwise;
      break;
    case BO_LAnd:
    case BO_LOr:
      Node.Kind = EKind::Logical;
      break;
    case BO_Assign:
      Node.Kind = EKind::Assignment;
      break;
    case BO_MulAssign:
    case BO_DivAssign:
    case BO_RemAssign:
    case BO_AddAssign:
    case BO_SubAssign:
    case BO_ShlAssign:
    case BO_ShrAssign:
    case BO_AndAssign:
    case BO_XorAssign:
    case BO_OrAssign:
      Node.Kind = EKind::CompoundAssignment;
      break;
    case BO_Comma:
      Node.Kind = EKind::Comma;
      break;
    }
    return Node;
  }
  CNode of(const BinaryOperator *E) { return binary(E); }
  CNode of(const CompoundAssignOperator *E) { return binary(E); }
  CNode of(const ConditionalOperator *E) {
    return node(EKind::Conditional, E->getTrueExpr(), E->getFalseExpr());
  }
  CNode of(const BinaryConditionalOperator *E) {
    // `x ?: y`: the value of the true arm is x, evaluated once.
    return node(EKind::Conditional, E->getCommon(), E->getFalseExpr());
  }
  CNode of(const ArraySubscriptExpr *E) {
    return node(EKind::Subscript, E->getBase(), E->getIdx());
  }
  CNode of(const MatrixSubscriptExpr *) { return node(EKind::Vector); }
  CNode of(const MatrixSingleSubscriptExpr *) { return node(EKind::Vector); }
  CNode of(const MatrixElementExpr *) { return node(EKind::Vector); }
  CNode of(const ExtVectorElementExpr *) { return node(EKind::Vector); }
  CNode of(const ShuffleVectorExpr *) { return node(EKind::Vector); }
  CNode of(const ConvertVectorExpr *) { return node(EKind::Vector); }
  CNode of(const AsTypeExpr *) { return node(EKind::Vector); }
  CNode of(const AtomicExpr *) { return node(EKind::Atomic); }
  CNode of(const OffsetOfExpr *) { return node(EKind::OffsetOf); }
  CNode of(const CoawaitExpr *) { return node(EKind::Suspension); }
  CNode of(const CoyieldExpr *) { return node(EKind::Suspension); }
  CNode of(const CXXPseudoDestructorExpr *E) {
    return node(EKind::Destruction, E->getBase());
  }
  CNode of(const CXXDeleteExpr *E) {
    return node(EKind::Destruction, E->getArgument());
  }

  // ----- closures -----------------------------------------------------------
  CNode of(const LambdaExpr *) { return node(EKind::Lambda); }
  CNode of(const BlockExpr *) { return node(EKind::Block); }

  // ----- only in a template's pattern, or as the written form of what the
  // semantic one tells (a template argument's overload set) ---------------
  CNode of(const SubstNonTypeTemplateParmPackExpr *) {
    return node(EKind::Dependent);
  }
  CNode of(const RecoveryExpr *) { return node(EKind::Dependent); }
  CNode of(const ParenListExpr *) { return node(EKind::Dependent); }
  CNode of(const PackExpansionExpr *) { return node(EKind::Dependent); }
  CNode of(const UnresolvedMemberExpr *E) {
    CNode Node = node(EKind::Dependent);
    Node.WrittenName = E->getName();
    return Node;
  }
  CNode of(const UnresolvedLookupExpr *E) {
    CNode Node = node(EKind::Dependent);
    Node.WrittenName = E->getName();
    return Node;
  }
  CNode of(const FunctionParmPackExpr *) { return node(EKind::Dependent); }
  CNode of(const DependentScopeDeclRefExpr *) { return node(EKind::Dependent); }
  CNode of(const DependentCoawaitExpr *) { return node(EKind::Dependent); }
  CNode of(const CXXUnresolvedConstructExpr *) {
    return node(EKind::Dependent);
  }
  CNode of(const CXXFoldExpr *) { return node(EKind::Dependent); }
  CNode of(const CXXDependentScopeMemberExpr *) {
    return node(EKind::Dependent);
  }

  // ----- syntactic forms ------------------------------------------------------
  CNode of(const ObjCPropertyRefExpr *) { return node(EKind::SyntacticForm); }
  CNode of(const ObjCSubscriptRefExpr *) { return node(EKind::SyntacticForm); }

  // ----- not modelled -------------------------------------------------------
  CNode of(const SYCLUniqueStableNameExpr *) {
    return node(EKind::NotClassified);
  }
  CNode of(const OpenACCAsteriskSizeExpr *) {
    return node(EKind::NotClassified);
  }
  CNode of(const OMPIteratorExpr *) { return node(EKind::NotClassified); }
  CNode of(const OMPArrayShapingExpr *) { return node(EKind::NotClassified); }
  CNode of(const ArraySectionExpr *) { return node(EKind::NotClassified); }
  CNode of(const MSPropertySubscriptExpr *) {
    return node(EKind::NotClassified);
  }
  CNode of(const MSPropertyRefExpr *) { return node(EKind::NotClassified); }
  CNode of(const HLSLOutArgExpr *) { return node(EKind::NotClassified); }
  CNode of(const ObjCIsaExpr *) { return node(EKind::NotClassified); }
  CNode of(const ObjCIndirectCopyRestoreExpr *) {
    return node(EKind::NotClassified);
  }
  CNode of(const CXXExpansionSelectExpr *) {
    return node(EKind::NotClassified);
  }

private:
  [[maybe_unused]] const ASTContext &Context;
};

/// The type table (after the fourth audit): an overload for each class of
/// clang's list of types, the template deleted, so that a class clang adds
/// doesn't compile until it is classified. Each class is a level, a wrapper
/// looked through, a record, an array, a function, a leaf, only in a pattern,
/// or not classified; and its location holds an unevaluated expression, the
/// written arguments of a specialization, or neither.
struct CTypeClassifier {
  template <typename t_CType> CTypeNode of(const t_CType *) = delete;

  static CTypeNode make(EType Kind, ETypeLoc Location = ETypeLoc::Plain) {
    CTypeNode Node;
    Node.Kind = Kind;
    Node.Location = Location;
    return Node;
  }
  static CTypeNode level(ELevel Level) {
    CTypeNode Node = make(EType::Level);
    Node.Level = Level;
    return Node;
  }
  /// Sugar that stands for another type once it is known (deduced,
  /// substituted, not dependent); before that, only in a pattern.
  template <typename t_CType>
  static CTypeNode sugar(const t_CType *T,
                         ETypeLoc Location = ETypeLoc::Plain) {
    return make(T->isSugared() ? EType::Wrapper : EType::Dependent, Location);
  }

  // ----- levels -------------------------------------------------------------
  CTypeNode of(const PointerType *) { return level(ELevel::Pointer); }
  CTypeNode of(const LValueReferenceType *) {
    return level(ELevel::LValueReference);
  }
  CTypeNode of(const RValueReferenceType *) {
    return level(ELevel::RValueReference);
  }
  CTypeNode of(const MemberPointerType *) {
    return level(ELevel::MemberPointer);
  }
  CTypeNode of(const BlockPointerType *) { return level(ELevel::BlockPointer); }
  CTypeNode of(const ObjCObjectPointerType *) {
    return level(ELevel::ObjCObjectPointer);
  }

  // ----- wrappers: stand for another type -----------------------------------
  // The value an atomic holds (its object is the atomic's).
  CTypeNode of(const AtomicType *) { return make(EType::Wrapper); }
  // Names and spellings of a type: a typedef, a using-declaration, a type
  // parenthesized, a macro's qualifier, a predefined name (`__size_t`).
  CTypeNode of(const TypedefType *) { return make(EType::Wrapper); }
  CTypeNode of(const UsingType *) { return make(EType::Wrapper); }
  CTypeNode of(const ParenType *) { return make(EType::Wrapper); }
  CTypeNode of(const MacroQualifiedType *) { return make(EType::Wrapper); }
  CTypeNode of(const PredefinedSugarType *) { return make(EType::Wrapper); }
  // A type with attributes that don't change what it is (nullability,
  // `noderef`, BTF tags, `counted_by`).
  CTypeNode of(const AttributedType *) { return make(EType::Wrapper); }
  CTypeNode of(const BTFTagAttributedType *) { return make(EType::Wrapper); }
  CTypeNode of(const CountAttributedType *) { return make(EType::Wrapper); }
  // A parameter's type as adjusted (an array or function decayed to a
  // pointer, a calling convention).
  CTypeNode of(const AdjustedType *) { return make(EType::Wrapper); }
  CTypeNode of(const DecayedType *) { return make(EType::Wrapper); }
  // A template parameter replaced by its argument in an instantiation.
  CTypeNode of(const SubstTemplateTypeParmType *) {
    return make(EType::Wrapper);
  }
  // An Objective-C type parameter: its bound.
  CTypeNode of(const ObjCTypeParamType *) { return make(EType::Wrapper); }
  // Known once deduced or not dependent: `auto`, a deduced class template,
  // `decltype`, `typeof`, a type transformed (`__remove_const`), an element
  // of a pack, a specialization (an alias template's: what it aliases; a
  // class template's: the class).
  CTypeNode of(const AutoType *T) { return sugar(T); }
  CTypeNode of(const DeducedTemplateSpecializationType *T) { return sugar(T); }
  CTypeNode of(const DecltypeType *T) {
    return sugar(T, ETypeLoc::Unevaluated);
  }
  CTypeNode of(const TypeOfExprType *T) {
    return sugar(T, ETypeLoc::Unevaluated);
  }
  CTypeNode of(const TypeOfType *T) { return sugar(T); }
  CTypeNode of(const UnaryTransformType *T) { return sugar(T); }
  CTypeNode of(const PackIndexingType *T) { return sugar(T); }
  CTypeNode of(const TemplateSpecializationType *T) {
    return sugar(T, ETypeLoc::Specialization);
  }

  // ----- records and arrays: positions --------------------------------------
  CTypeNode of(const RecordType *) { return make(EType::Record); }
  CTypeNode of(const ConstantArrayType *) { return make(EType::Array); }
  CTypeNode of(const ArrayParameterType *) { return make(EType::Array); }
  CTypeNode of(const IncompleteArrayType *) { return make(EType::Array); }
  CTypeNode of(const VariableArrayType *) { return make(EType::Array); }

  // ----- functions ----------------------------------------------------------
  CTypeNode of(const FunctionProtoType *) { return make(EType::Function); }
  CTypeNode of(const FunctionNoProtoType *) { return make(EType::Function); }

  // ----- leaves: hold no level ----------------------------------------------
  CTypeNode of(const BuiltinType *) { return make(EType::Leaf); }
  CTypeNode of(const EnumType *) { return make(EType::Leaf); }
  CTypeNode of(const BitIntType *) { return make(EType::Leaf); }
  CTypeNode of(const ComplexType *) { return make(EType::Leaf); }
  CTypeNode of(const VectorType *) { return make(EType::Leaf); }
  CTypeNode of(const ExtVectorType *) { return make(EType::Leaf); }
  CTypeNode of(const ConstantMatrixType *) { return make(EType::Leaf); }
  // An integer with a behaviour on overflow.
  CTypeNode of(const OverflowBehaviorType *) { return make(EType::Leaf); }
  // An Objective-C object, only ever behind a pointer (the level).
  CTypeNode of(const ObjCObjectType *) { return make(EType::Leaf); }
  CTypeNode of(const ObjCInterfaceType *) { return make(EType::Leaf); }

  // ----- only in a template's pattern ---------------------------------------
  CTypeNode of(const TemplateTypeParmType *) { return make(EType::Dependent); }
  CTypeNode of(const DependentNameType *) { return make(EType::Dependent); }
  CTypeNode of(const DependentSizedArrayType *) {
    return make(EType::Dependent);
  }
  CTypeNode of(const DependentAddressSpaceType *) {
    return make(EType::Dependent);
  }
  CTypeNode of(const DependentBitIntType *) { return make(EType::Dependent); }
  CTypeNode of(const DependentSizedExtVectorType *) {
    return make(EType::Dependent);
  }
  CTypeNode of(const DependentVectorType *) { return make(EType::Dependent); }
  CTypeNode of(const DependentSizedMatrixType *) {
    return make(EType::Dependent);
  }
  CTypeNode of(const PackExpansionType *) { return make(EType::Dependent); }
  CTypeNode of(const SubstBuiltinTemplatePackType *) {
    return make(EType::Dependent);
  }
  CTypeNode of(const SubstTemplateTypeParmPackType *) {
    return make(EType::Dependent);
  }
  CTypeNode of(const InjectedClassNameType *) { return make(EType::Dependent); }
  CTypeNode of(const UnresolvedUsingType *) { return make(EType::Dependent); }

  // ----- not modelled: OpenCL pipes, HLSL -----------------------------------
  CTypeNode of(const PipeType *) { return make(EType::NotClassified); }
  CTypeNode of(const HLSLAttributedResourceType *) {
    return make(EType::NotClassified);
  }
  CTypeNode of(const HLSLInlineSpirvType *) {
    return make(EType::NotClassified);
  }
};

} // namespace

CNode classify(const Stmt *S, const ASTContext &Context) {
  CClassifier Classifier(Context);
  switch (S->getStmtClass()) {
  case Stmt::NoStmtClass:
    break;
#define ABSTRACT_STMT(Type)
#define STMT(Type, Base)                                                       \
  case Stmt::Type##Class:                                                      \
    return Classifier.of(llvm::cast<Type>(S));
#include "clang/AST/StmtNodes.inc"
  }
  return node(EKind::NotClassified);
}

CTypeNode classifyType(const Type *T) {
  CTypeClassifier Classifier;
  switch (T->getTypeClass()) {
#define ABSTRACT_TYPE(Class, Base)
#define TYPE(Class, Base)                                                      \
  case Type::Class:                                                            \
    return Classifier.of(llvm::cast<Class##Type>(T));
#include "clang/AST/TypeNodes.inc"
  }
  return CTypeNode();
}

ETypeLoc classifyTypeLoc(TypeLoc TL) {
  if (TL.isNull())
    return ETypeLoc::Plain;
  return classifyType(TL.getTypePtr()).Location;
}

QualType unwrapType(QualType T, const ASTContext &Context) {
  if (T.isNull() || classifyType(T.getTypePtr()).Kind != EType::Wrapper)
    return T;
  // An atomic stands for the value it holds, with its own qualifiers; every
  // other wrapper is sugar, one step of which keeps them.
  if (const auto *Atomic = llvm::dyn_cast<AtomicType>(T.getTypePtr()))
    return const_cast<ASTContext &>(Context).getQualifiedType( // NOLINT
        Atomic->getValueType(), T.getLocalQualifiers());
  return T.getSingleStepDesugaredType(Context);
}

QualType unwrapAll(QualType T, const ASTContext &Context) {
  for (int Depth = 0; !T.isNull() && Depth < 64; ++Depth) {
    const QualType Inner = unwrapType(T, Context);
    if (Inner == T)
      return T;
    T = Inner;
  }
  return T;
}

QualType levelPointee(QualType T) {
  if (T.isNull())
    return {};
  const Type *Pointer = T.getTypePtr();
  switch (classifyType(Pointer).Level) {
  case ELevel::Pointer:
    return llvm::cast<PointerType>(Pointer)->getPointeeType();
  case ELevel::LValueReference:
  case ELevel::RValueReference:
    return llvm::cast<ReferenceType>(Pointer)->getPointeeType();
  case ELevel::MemberPointer:
    return llvm::cast<MemberPointerType>(Pointer)->getPointeeType();
  case ELevel::BlockPointer:
    return llvm::cast<BlockPointerType>(Pointer)->getPointeeType();
  case ELevel::ObjCObjectPointer:
    return llvm::cast<ObjCObjectPointerType>(Pointer)->getPointeeType();
  case ELevel::None:
    return {};
  }
  return {};
}

QualType arrayElement(QualType T) {
  if (T.isNull() || classifyType(T.getTypePtr()).Kind != EType::Array)
    return {};
  return llvm::cast<ArrayType>(T.getTypePtr())->getElementType();
}

llvm::StringRef typeKindName(EType Kind) {
  switch (Kind) {
  case EType::Level:
    return "level";
  case EType::Wrapper:
    return "wrapper";
  case EType::Record:
    return "record";
  case EType::Array:
    return "array";
  case EType::Function:
    return "function";
  case EType::Leaf:
    return "leaf";
  case EType::Dependent:
    return "dependent";
  case EType::NotClassified:
    return "not-classified";
  }
  return "";
}

bool unevaluatedChild(const Stmt *Parent, const CNode &Node,
                      const Stmt *Child) {
  switch (classOf(Node.Kind)) {
  // Every operand of what isn't evaluated (also a builtin's call that
  // doesn't evaluate its arguments, classified so by the shared helper).
  case EClass::Unevaluated:
    return true;
  // What a selection doesn't select, by the shared helper (one list with the
  // other checks), and anything but its chosen operand.
  case EClass::Wrapper:
    if (Node.Kind != EKind::Selection)
      return false;
    return Child != Node.Operand ||
           isUnevaluatedOperandOf(DynTypedNode::create(*Child),
                                  DynTypedNode::create(*Parent));
  case EClass::Conversion:
  case EClass::Initialization:
  case EClass::Call:
  case EClass::Leaf:
  case EClass::Operation:
  case EClass::Statement:
  case EClass::Closure:
  case EClass::Dependent:
  case EClass::SyntacticForm:
  case EClass::NotClassified:
    return false;
  }
  return false;
}

EConversion conversionOf(CastKind Kind) {
  switch (Kind) {
  case CK_Dependent:
    return EConversion::Dependent;
  // The same object, or a pointer to it, as another type.
  case CK_BitCast:
  case CK_LValueBitCast:
  case CK_NoOp:
  case CK_BaseToDerived:
  case CK_DerivedToBase:
  case CK_UncheckedDerivedToBase:
  case CK_Dynamic:
  case CK_BaseToDerivedMemberPointer:
  case CK_DerivedToBaseMemberPointer:
  case CK_ReinterpretMemberPointer:
  case CK_CPointerToObjCPointerCast:
  case CK_BlockPointerToObjCPointerCast:
  case CK_AnyPointerToBlockPointerCast:
  case CK_ObjCObjectLValueCast:
  case CK_ARCProduceObject:
  case CK_ARCConsumeObject:
  case CK_ARCReclaimReturnedObject:
  case CK_ARCExtendBlockObject:
  case CK_CopyAndAutoreleaseBlockObject:
  case CK_AtomicToNonAtomic:
  case CK_NonAtomicToAtomic:
  case CK_AddressSpaceConversion:
    return EConversion::KeepObject;
  case CK_LValueToRValue:
    return EConversion::Load;
  case CK_LValueToRValueBitCast:
    return EConversion::BitCastLoad;
  case CK_ArrayToPointerDecay:
  case CK_FunctionToPointerDecay:
  case CK_BuiltinFnToFnPtr:
    return EConversion::Decay;
  case CK_IntegralToPointer:
    return EConversion::IntegerToPointer;
  case CK_PointerToIntegral:
    return EConversion::PointerToInteger;
  case CK_IntegralCast:
    return EConversion::Integral;
  case CK_NullToPointer:
  case CK_NullToMemberPointer:
  case CK_ZeroToOCLOpaqueType:
    return EConversion::Null;
  case CK_MemberPointerToBoolean:
  case CK_PointerToBoolean:
  case CK_IntegralToBoolean:
  case CK_FixedPointToBoolean:
  case CK_FloatingToBoolean:
  case CK_FloatingComplexToBoolean:
  case CK_IntegralComplexToBoolean:
    return EConversion::ToBoolean;
  case CK_ToVoid:
    return EConversion::ToVoid;
  case CK_UserDefinedConversion:
  case CK_ConstructorConversion:
    return EConversion::UserDefined;
  case CK_ToUnion:
    return EConversion::ToUnion;
  case CK_BooleanToSignedIntegral:
  case CK_MatrixCast:
  case CK_VectorSplat:
  case CK_IntegralToFloating:
  case CK_FloatingToFixedPoint:
  case CK_FixedPointToFloating:
  case CK_FixedPointCast:
  case CK_FixedPointToIntegral:
  case CK_IntegralToFixedPoint:
  case CK_FloatingToIntegral:
  case CK_FloatingCast:
  case CK_FloatingRealToComplex:
  case CK_FloatingComplexToReal:
  case CK_FloatingComplexCast:
  case CK_FloatingComplexToIntegralComplex:
  case CK_IntegralRealToComplex:
  case CK_IntegralComplexToReal:
  case CK_IntegralComplexCast:
  case CK_IntegralComplexToFloatingComplex:
  case CK_IntToOCLSampler:
    return EConversion::Numeric;
  case CK_HLSLVectorTruncation:
  case CK_HLSLMatrixTruncation:
  case CK_HLSLArrayRValue:
  case CK_HLSLElementwiseCast:
  case CK_HLSLAggregateSplatCast:
    return EConversion::NotClassified;
  }
  return EConversion::NotClassified;
}

EClass classOf(EKind Kind) {
  switch (Kind) {
  case EKind::Paren:
  case EKind::FullExpression:
  case EKind::BindTemporary:
  case EKind::OpaqueValue:
  case EKind::SubstitutedParameter:
  case EKind::DefaultArgument:
  case EKind::DefaultInitializer:
  case EKind::Selection:
  case EKind::PseudoObject:
  case EKind::Rewritten:
  case EKind::Extension:
  case EKind::StatementExpression:
    return EClass::Wrapper;
  case EKind::Cast:
    return EClass::Conversion;
  case EKind::DeclarationStatement:
  case EKind::InitList:
  case EKind::ParenListInit:
  case EKind::ArrayInitLoop:
  case EKind::Return:
  case EKind::Coreturn:
  case EKind::Throw:
  case EKind::InitializerList:
  case EKind::New:
  case EKind::Assignment:
  case EKind::CompoundAssignment:
  case EKind::CompoundLiteral:
  case EKind::Temporary:
  case EKind::DesignatedUpdate:
    return EClass::Initialization;
  case EKind::FunctionCall:
  case EKind::Construction:
  case EKind::InheritedConstruction:
  case EKind::ObjCMessage:
  case EKind::ObjCLiteral:
    return EClass::Call;
  case EKind::UnevaluatedOperand:
    return EClass::Unevaluated;
  case EKind::Name:
  case EKind::Member:
  case EKind::This:
  case EKind::String:
  case EKind::Null:
  case EKind::Literal:
  case EKind::VariableArgument:
  case EKind::Ivar:
    return EClass::Leaf;
  case EKind::Dereference:
  case EKind::AddressOf:
  case EKind::Subscript:
  case EKind::Additive:
  case EKind::Multiplicative:
  case EKind::Shift:
  case EKind::Bitwise:
  case EKind::Comparison:
  case EKind::Logical:
  case EKind::LogicalNot:
  case EKind::Comma:
  case EKind::Conditional:
  case EKind::Increment:
  case EKind::UnaryArithmetic:
  case EKind::RealImaginary:
  case EKind::PointerToMember:
  case EKind::Vector:
  case EKind::Atomic:
  case EKind::OffsetOf:
  case EKind::Suspension:
  case EKind::Destruction:
  case EKind::EvaluatedQuery:
    return EClass::Operation;
  case EKind::Statement:
    return EClass::Statement;
  case EKind::Lambda:
  case EKind::Block:
    return EClass::Closure;
  case EKind::Dependent:
    return EClass::Dependent;
  case EKind::SyntacticForm:
    return EClass::SyntacticForm;
  case EKind::NotClassified:
    return EClass::NotClassified;
  }
  return EClass::NotClassified;
}

llvm::StringRef className(EClass Class) {
  switch (Class) {
  case EClass::Wrapper:
    return "wrapper";
  case EClass::Conversion:
    return "conversion";
  case EClass::Initialization:
    return "initialization";
  case EClass::Call:
    return "call";
  case EClass::Unevaluated:
    return "unevaluated";
  case EClass::Leaf:
    return "leaf";
  case EClass::Operation:
    return "operation";
  case EClass::Statement:
    return "statement";
  case EClass::Closure:
    return "closure";
  case EClass::Dependent:
    return "dependent";
  case EClass::SyntacticForm:
    return "syntactic-form";
  case EClass::NotClassified:
    return "not-classified";
  }
  return "";
}

llvm::StringRef kindName(EKind Kind) {
  switch (Kind) {
#define KIND(Name)                                                             \
  case EKind::Name:                                                            \
    return #Name;
    KIND(Paren)
    KIND(FullExpression)
    KIND(BindTemporary)
    KIND(OpaqueValue)
    KIND(SubstitutedParameter)
    KIND(DefaultArgument)
    KIND(DefaultInitializer)
    KIND(Selection)
    KIND(PseudoObject)
    KIND(Rewritten)
    KIND(Extension)
    KIND(StatementExpression)
    KIND(Cast)
    KIND(DeclarationStatement)
    KIND(InitList)
    KIND(ParenListInit)
    KIND(ArrayInitLoop)
    KIND(Return)
    KIND(Coreturn)
    KIND(Throw)
    KIND(InitializerList)
    KIND(New)
    KIND(Assignment)
    KIND(CompoundAssignment)
    KIND(CompoundLiteral)
    KIND(Temporary)
    KIND(DesignatedUpdate)
    KIND(FunctionCall)
    KIND(Construction)
    KIND(InheritedConstruction)
    KIND(ObjCMessage)
    KIND(ObjCLiteral)
    KIND(UnevaluatedOperand)
    KIND(Name)
    KIND(Member)
    KIND(This)
    KIND(String)
    KIND(Null)
    KIND(Literal)
    KIND(VariableArgument)
    KIND(Ivar)
    KIND(Dereference)
    KIND(AddressOf)
    KIND(Subscript)
    KIND(Additive)
    KIND(Multiplicative)
    KIND(Shift)
    KIND(Bitwise)
    KIND(Comparison)
    KIND(Logical)
    KIND(LogicalNot)
    KIND(Comma)
    KIND(Conditional)
    KIND(Increment)
    KIND(UnaryArithmetic)
    KIND(RealImaginary)
    KIND(PointerToMember)
    KIND(Vector)
    KIND(Atomic)
    KIND(OffsetOf)
    KIND(Suspension)
    KIND(Destruction)
    KIND(EvaluatedQuery)
    KIND(Statement)
    KIND(Lambda)
    KIND(Block)
    KIND(Dependent)
    KIND(SyntacticForm)
    KIND(NotClassified)
#undef KIND
  }
  return "";
}

llvm::StringRef conversionName(EConversion Conversion) {
  switch (Conversion) {
  case EConversion::KeepObject:
    return "keep-object";
  case EConversion::Load:
    return "load";
  case EConversion::BitCastLoad:
    return "bit-cast-load";
  case EConversion::Decay:
    return "decay";
  case EConversion::IntegerToPointer:
    return "integer-to-pointer";
  case EConversion::PointerToInteger:
    return "pointer-to-integer";
  case EConversion::Integral:
    return "integral";
  case EConversion::Null:
    return "null";
  case EConversion::ToBoolean:
    return "to-boolean";
  case EConversion::ToVoid:
    return "to-void";
  case EConversion::UserDefined:
    return "user-defined";
  case EConversion::ToUnion:
    return "to-union";
  case EConversion::Numeric:
    return "numeric";
  case EConversion::Dependent:
    return "dependent";
  case EConversion::NotClassified:
    return "not-classified";
  }
  return "";
}

llvm::ArrayRef<EKind> allKinds() {
  static const EKind Kinds[] = {
      EKind::Paren,
      EKind::FullExpression,
      EKind::BindTemporary,
      EKind::OpaqueValue,
      EKind::SubstitutedParameter,
      EKind::DefaultArgument,
      EKind::DefaultInitializer,
      EKind::Selection,
      EKind::PseudoObject,
      EKind::Rewritten,
      EKind::Extension,
      EKind::StatementExpression,
      EKind::Cast,
      EKind::DeclarationStatement,
      EKind::InitList,
      EKind::ParenListInit,
      EKind::ArrayInitLoop,
      EKind::Return,
      EKind::Coreturn,
      EKind::Throw,
      EKind::InitializerList,
      EKind::New,
      EKind::Assignment,
      EKind::CompoundAssignment,
      EKind::CompoundLiteral,
      EKind::Temporary,
      EKind::DesignatedUpdate,
      EKind::FunctionCall,
      EKind::Construction,
      EKind::InheritedConstruction,
      EKind::ObjCMessage,
      EKind::ObjCLiteral,
      EKind::UnevaluatedOperand,
      EKind::Name,
      EKind::Member,
      EKind::This,
      EKind::String,
      EKind::Null,
      EKind::Literal,
      EKind::VariableArgument,
      EKind::Ivar,
      EKind::Dereference,
      EKind::AddressOf,
      EKind::Subscript,
      EKind::Additive,
      EKind::Multiplicative,
      EKind::Shift,
      EKind::Bitwise,
      EKind::Comparison,
      EKind::Logical,
      EKind::LogicalNot,
      EKind::Comma,
      EKind::Conditional,
      EKind::Increment,
      EKind::UnaryArithmetic,
      EKind::RealImaginary,
      EKind::PointerToMember,
      EKind::Vector,
      EKind::Atomic,
      EKind::OffsetOf,
      EKind::Suspension,
      EKind::Destruction,
      EKind::EvaluatedQuery,
      EKind::Statement,
      EKind::Lambda,
      EKind::Block,
      EKind::Dependent,
      EKind::SyntacticForm,
      EKind::NotClassified,
  };
  return Kinds;
}

} // namespace clang::tidy::malterlib::castaway
