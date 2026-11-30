//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "FlowLowering.h"
#include "clang/AST/ASTContext.h"
#include "clang/AST/DeclCXX.h"
#include "clang/AST/DeclTemplate.h"
#include "clang/AST/Expr.h"
#include "clang/AST/ExprCXX.h"
#include "clang/AST/ExprObjC.h"
#include "clang/AST/StmtCXX.h"
#include "clang/Basic/SourceManager.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/SmallVector.h"
#include <optional>

namespace clang::tidy::malterlib::flow {

namespace {

/// What the lowering does with a class of statement or expression.
enum class ESupport : uint8_t {
  /// Lowered by the table (LOWERING.md §9).
  Supported,
  /// An `unknown` instruction over its operands (it transfers no control and
  /// declares no object).
  Unknown,
  /// The root that has one isn't lowered.
  Refused,
};

struct CClassSupport {
  ESupport Support = ESupport::Supported;
  const char *Reason = nullptr;
};

// A class the switch has no row for is a compile error, not a default.
#pragma clang diagnostic push
#pragma clang diagnostic error "-Wswitch"

/// THE SUPPORTED SUBSET (LOWERING.md §0), by class: one switch over every
/// statement and expression class, no default.
CClassSupport supportOf(const Stmt *S) {
  const CClassSupport Supported{ESupport::Supported, nullptr};
  const CClassSupport Unknown{ESupport::Unknown, nullptr};
  auto Refused = [](const char *Reason) {
    return CClassSupport{ESupport::Refused, Reason};
  };
  switch (S->getStmtClass()) {
  case Stmt::NoStmtClass:
    return Supported;
  // Statements.
  case Stmt::AttributedStmtClass:
  case Stmt::BreakStmtClass:
  case Stmt::CaseStmtClass:
  case Stmt::CompoundStmtClass:
  case Stmt::ContinueStmtClass:
  case Stmt::CoreturnStmtClass:
  case Stmt::CoroutineBodyStmtClass:
  case Stmt::CXXCatchStmtClass:
  case Stmt::CXXForRangeStmtClass:
  case Stmt::CXXTryStmtClass:
  case Stmt::DeclStmtClass:
  case Stmt::DefaultStmtClass:
  case Stmt::DoStmtClass:
  case Stmt::ForStmtClass:
  case Stmt::GotoStmtClass:
  case Stmt::IfStmtClass:
  case Stmt::LabelStmtClass:
  case Stmt::NullStmtClass:
  case Stmt::ReturnStmtClass:
  case Stmt::SwitchStmtClass:
  case Stmt::WhileStmtClass:
    return Supported;
  case Stmt::GCCAsmStmtClass:
  case Stmt::MSAsmStmtClass:
    return Unknown;
  case Stmt::IndirectGotoStmtClass:
    return Refused("an indirect goto");
  case Stmt::SEHExceptStmtClass:
  case Stmt::SEHFinallyStmtClass:
  case Stmt::SEHLeaveStmtClass:
  case Stmt::SEHTryStmtClass:
    return Refused("an SEH statement");
  case Stmt::ObjCAtCatchStmtClass:
  case Stmt::ObjCAtFinallyStmtClass:
  case Stmt::ObjCAtSynchronizedStmtClass:
  case Stmt::ObjCAtThrowStmtClass:
  case Stmt::ObjCAtTryStmtClass:
  case Stmt::ObjCAutoreleasePoolStmtClass:
  case Stmt::ObjCForCollectionStmtClass:
    return Refused("an Objective-C statement");
  case Stmt::CapturedStmtClass:
    return Refused("a captured statement");
  case Stmt::DeferStmtClass:
    return Refused("a defer statement");
  case Stmt::CXXExpansionStmtInstantiationClass:
  case Stmt::CXXExpansionStmtPatternClass:
  case Stmt::CXXExpansionSelectExprClass:
    return Refused("an expansion statement");
  case Stmt::MSDependentExistsStmtClass:
  case Stmt::MSPropertyRefExprClass:
  case Stmt::MSPropertySubscriptExprClass:
    return Refused("a Microsoft extension");
  case Stmt::SYCLKernelCallStmtClass:
  case Stmt::UnresolvedSYCLKernelCallStmtClass:
  case Stmt::SYCLUniqueStableNameExprClass:
    return Refused("SYCL");
  case Stmt::OMPCanonicalLoopClass:
  case Stmt::OMPIteratorExprClass:
  case Stmt::OMPArrayShapingExprClass:
  case Stmt::ArraySectionExprClass:
#define ABSTRACT_STMT(Type)
#define STMT(Type, Base)
#define OMPEXECUTABLEDIRECTIVE(Type, Base) case Stmt::Type##Class:
#include "clang/AST/StmtNodes.inc"
    return Refused("OpenMP");
  case Stmt::OpenACCAsteriskSizeExprClass:
#define ABSTRACT_STMT(Type)
#define STMT(Type, Base)
#define OPENACCCONSTRUCTSTMT(Type, Base) case Stmt::Type##Class:
#include "clang/AST/StmtNodes.inc"
    return Refused("OpenACC");
  // Expressions.
  case Stmt::ArrayInitIndexExprClass:
  case Stmt::ArrayInitLoopExprClass:
  case Stmt::ArraySubscriptExprClass:
  case Stmt::ArrayTypeTraitExprClass:
  case Stmt::AsTypeExprClass:
  case Stmt::BinaryConditionalOperatorClass:
  case Stmt::BinaryOperatorClass:
  case Stmt::BlockExprClass:
  case Stmt::BuiltinBitCastExprClass:
  case Stmt::CallExprClass:
  case Stmt::CharacterLiteralClass:
  case Stmt::ChooseExprClass:
  case Stmt::CompoundAssignOperatorClass:
  case Stmt::CompoundLiteralExprClass:
  case Stmt::ConceptSpecializationExprClass:
  case Stmt::ConditionalOperatorClass:
  case Stmt::ConstantExprClass:
  case Stmt::ConvertVectorExprClass:
  case Stmt::CoawaitExprClass:
  case Stmt::CoyieldExprClass:
  case Stmt::CStyleCastExprClass:
  case Stmt::CXXAddrspaceCastExprClass:
  case Stmt::CXXBindTemporaryExprClass:
  case Stmt::CXXBoolLiteralExprClass:
  case Stmt::CXXConstCastExprClass:
  case Stmt::CXXConstructExprClass:
  case Stmt::CXXDefaultArgExprClass:
  case Stmt::CXXDefaultInitExprClass:
  case Stmt::CXXDeleteExprClass:
  case Stmt::CXXDynamicCastExprClass:
  case Stmt::CXXFunctionalCastExprClass:
  case Stmt::CXXInheritedCtorInitExprClass:
  case Stmt::CXXMemberCallExprClass:
  case Stmt::CXXNewExprClass:
  case Stmt::CXXNoexceptExprClass:
  case Stmt::CXXNullPtrLiteralExprClass:
  case Stmt::CXXOperatorCallExprClass:
  case Stmt::CXXParenListInitExprClass:
  case Stmt::CXXPseudoDestructorExprClass:
  case Stmt::CXXReflectExprClass:
  case Stmt::CXXReinterpretCastExprClass:
  case Stmt::CXXRewrittenBinaryOperatorClass:
  case Stmt::CXXScalarValueInitExprClass:
  case Stmt::CXXStaticCastExprClass:
  case Stmt::CXXStdInitializerListExprClass:
  case Stmt::CXXTemporaryObjectExprClass:
  case Stmt::CXXThisExprClass:
  case Stmt::CXXThrowExprClass:
  case Stmt::CXXTypeidExprClass:
  case Stmt::CXXUuidofExprClass:
  case Stmt::DeclRefExprClass:
  case Stmt::EmbedExprClass:
  case Stmt::ExpressionTraitExprClass:
  case Stmt::ExprWithCleanupsClass:
  case Stmt::ExtVectorElementExprClass:
  case Stmt::FixedPointLiteralClass:
  case Stmt::FloatingLiteralClass:
  case Stmt::GenericSelectionExprClass:
  case Stmt::GNUNullExprClass:
  case Stmt::ImaginaryLiteralClass:
  case Stmt::ImplicitCastExprClass:
  case Stmt::ImplicitValueInitExprClass:
  case Stmt::InitListExprClass:
  case Stmt::IntegerLiteralClass:
  case Stmt::LambdaExprClass:
  case Stmt::MaterializeTemporaryExprClass:
  case Stmt::MatrixElementExprClass:
  case Stmt::MatrixSingleSubscriptExprClass:
  case Stmt::MatrixSubscriptExprClass:
  case Stmt::MemberExprClass:
  case Stmt::NoInitExprClass:
  case Stmt::OffsetOfExprClass:
  case Stmt::OpaqueValueExprClass:
  case Stmt::PackIndexingExprClass:
  case Stmt::ParenExprClass:
  case Stmt::PredefinedExprClass:
  case Stmt::PseudoObjectExprClass:
  case Stmt::RequiresExprClass:
  case Stmt::ShuffleVectorExprClass:
  case Stmt::SizeOfPackExprClass:
  case Stmt::SourceLocExprClass:
  case Stmt::StmtExprClass:
  case Stmt::StringLiteralClass:
  // `@encode`, a static literal as a string literal is.
  case Stmt::ObjCEncodeExprClass:
  case Stmt::SubstNonTypeTemplateParmExprClass:
  case Stmt::TypeTraitExprClass:
  case Stmt::UnaryExprOrTypeTraitExprClass:
  case Stmt::UnaryOperatorClass:
  case Stmt::UserDefinedLiteralClass:
  case Stmt::VAArgExprClass:
    return Supported;
  // An atomic builtin: an `unknown` over its operands (LOWERING.md §9).
  case Stmt::AtomicExprClass:
  // Objective-C expressions: an `unknown` over their operands.
  case Stmt::ObjCAvailabilityCheckExprClass:
  case Stmt::ObjCBoolLiteralExprClass:
  case Stmt::ObjCBridgedCastExprClass:
  case Stmt::ObjCIndirectCopyRestoreExprClass:
  case Stmt::ObjCIsaExprClass:
  case Stmt::ObjCIvarRefExprClass:
  case Stmt::ObjCMessageExprClass:
  case Stmt::ObjCPropertyRefExprClass:
  case Stmt::ObjCProtocolExprClass:
  case Stmt::ObjCSelectorExprClass:
  case Stmt::ObjCSubscriptRefExprClass:
#define ABSTRACT_STMT(Type)
#define STMT(Type, Base)
#define OBJCOBJECTLITERAL(Type, Base) case Stmt::Type##Class:
#include "clang/AST/StmtNodes.inc"
    return Unknown;
  case Stmt::AddrLabelExprClass:
    return Refused("the address of a label");
  case Stmt::DesignatedInitExprClass:
  case Stmt::DesignatedInitUpdateExprClass:
    return Refused("a designated initializer of an array element");
  case Stmt::CUDAKernelCallExprClass:
    return Refused("CUDA");
  case Stmt::HLSLOutArgExprClass:
    return Refused("HLSL");
  // Only in templated code, or in code with errors: never in a root.
  case Stmt::CXXDependentScopeMemberExprClass:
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
    return Refused("dependent or invalid code");
  }
  return Refused("an unclassified statement");
}

} // namespace

ECastClass castClassOf(CastKind Kind, const char **Reason) {
  auto Refused = [&](const char *Why) {
    if (Reason)
      *Reason = Why;
    return ECastClass::Refused;
  };
  switch (Kind) {
  case CK_NoOp:
  case CK_DerivedToBase:
  case CK_UncheckedDerivedToBase:
  case CK_BaseToDerived:
  case CK_Dynamic:
  case CK_ToUnion:
  case CK_AtomicToNonAtomic:
  case CK_NonAtomicToAtomic:
  case CK_BaseToDerivedMemberPointer:
  case CK_DerivedToBaseMemberPointer:
  case CK_NullToPointer:
  case CK_NullToMemberPointer:
  // Retain and release of an Objective-C object: the same pointer.
  case CK_ARCProduceObject:
  case CK_ARCConsumeObject:
  case CK_ARCReclaimReturnedObject:
    return ECastClass::KeepsPlace;
  case CK_BitCast:
  case CK_LValueBitCast:
  case CK_LValueToRValueBitCast:
  case CK_ReinterpretMemberPointer:
  case CK_IntegralToPointer:
  case CK_PointerToIntegral:
  case CK_CPointerToObjCPointerCast:
  case CK_BlockPointerToObjCPointerCast:
  case CK_AnyPointerToBlockPointerCast:
  case CK_ObjCObjectLValueCast:
    return ECastClass::Reinterprets;
  case CK_LValueToRValue:
  case CK_ArrayToPointerDecay:
  case CK_FunctionToPointerDecay:
  case CK_BuiltinFnToFnPtr:
  case CK_ToVoid:
  case CK_PointerToBoolean:
  case CK_MemberPointerToBoolean:
  case CK_IntegralToBoolean:
  case CK_FloatingToBoolean:
  case CK_FixedPointToBoolean:
  case CK_FloatingComplexToBoolean:
  case CK_IntegralComplexToBoolean:
  case CK_MatrixCast:
  case CK_VectorSplat:
  case CK_IntegralCast:
  case CK_IntegralToFloating:
  case CK_FloatingToFixedPoint:
  case CK_FixedPointToFloating:
  case CK_FixedPointCast:
  case CK_FixedPointToIntegral:
  case CK_IntegralToFixedPoint:
  case CK_FloatingToIntegral:
  case CK_BooleanToSignedIntegral:
  case CK_FloatingCast:
  case CK_FloatingRealToComplex:
  case CK_FloatingComplexToReal:
  case CK_FloatingComplexCast:
  case CK_FloatingComplexToIntegralComplex:
  case CK_IntegralRealToComplex:
  case CK_IntegralComplexToReal:
  case CK_IntegralComplexCast:
  case CK_IntegralComplexToFloatingComplex:
    return ECastClass::Value;
  case CK_UserDefinedConversion:
  case CK_ConstructorConversion:
  // A block copied to the heap.
  case CK_ARCExtendBlockObject:
  case CK_CopyAndAutoreleaseBlockObject:
    return ECastClass::Call;
  case CK_AddressSpaceConversion:
    return Refused("an address-space cast");
  case CK_ZeroToOCLOpaqueType:
  case CK_IntToOCLSampler:
    return Refused("OpenCL");
  case CK_HLSLVectorTruncation:
  case CK_HLSLMatrixTruncation:
  case CK_HLSLArrayRValue:
  case CK_HLSLElementwiseCast:
  case CK_HLSLAggregateSplatCast:
    return Refused("HLSL");
  case CK_Dependent:
    return Refused("dependent or invalid code");
  }
  return Refused("an unclassified cast");
}

#pragma clang diagnostic pop

namespace {

/// Whether a designator of \p Init (of braces) names an array element.
bool designatesElement(const Expr *Init) {
  const auto *Designated = dyn_cast_or_null<DesignatedInitExpr>(Init);
  if (!Designated)
    return false;
  for (const DesignatedInitExpr::Designator &Each : Designated->designators())
    if (Each.isArrayDesignator() || Each.isArrayRangeDesignator())
      return true;
  return false;
}

/// One root's statements, walked down (never up): the first construct
/// outside the supported subset.
class CSubsetWalk {
public:
  CSubsetWalk(ASTContext &Context) : Context(Context) {}

  CRefusal Found;
  void walk(const Stmt *Top);
  void refuse(const char *Reason, const Stmt *At) {
    if (!Found.Reason) {
      Found.Reason = Reason;
      Found.At = At ? At->getBeginLoc() : SourceLocation();
    }
  }
  /// The gotos and their targets, each with its innermost statement
  /// expression, compared at the end: a jump into or out of one.
  void checkGotos();

private:
  ASTContext &Context;
  /// What a jump may go to, innermost last: a loop, a `switch`, a statement
  /// expression, a function (an in-place lambda's body) boundary.
  enum class EScope : uint8_t { Loop, Switch, StatementExpression, Function };
  llvm::SmallVector<std::pair<EScope, const Stmt *>, 8> Scopes;
  llvm::DenseMap<const LabelDecl *, const Stmt *> LabelIn;
  llvm::SmallVector<std::pair<const GotoStmt *, const Stmt *>, 4> Gotos;
  /// What was walked (each node once, a default's expression too).
  llvm::DenseSet<const Stmt *> Seen;

  const Stmt *innermostExpression() const {
    for (auto It = Scopes.rbegin(); It != Scopes.rend(); ++It) {
      if (It->first == EScope::Function)
        return nullptr;
      if (It->first == EScope::StatementExpression)
        return It->second;
    }
    return nullptr;
  }
  /// Whether a statement expression lies between here and the innermost
  /// scope of a kind in \p Kinds (a function boundary ends the search).
  bool crossesExpression(std::initializer_list<EScope> Kinds) const {
    for (auto It = Scopes.rbegin(); It != Scopes.rend(); ++It) {
      if (It->first == EScope::StatementExpression)
        return true;
      if (It->first == EScope::Function || llvm::is_contained(Kinds, It->first))
        return false;
    }
    return false;
  }
};

void CSubsetWalk::walk(const Stmt *Top) {
  // Down, with an event on the way out to pop what a node pushed.
  struct CEvent {
    const Stmt *S;
    bool bLeave;
  };
  llvm::SmallVector<CEvent, 64> Work{{Top, false}};
  while (!Work.empty() && !Found.Reason) {
    const CEvent Event = Work.pop_back_val();
    const Stmt *S = Event.S;
    if (!S)
      continue;
    if (Event.bLeave) {
      Scopes.pop_back();
      continue;
    }
    // A node several parents share (a suspension's operand is also in its
    // common expression) once: the tree is a DAG.
    if (!Seen.insert(S).second)
      continue;
    const CClassSupport Support = supportOf(S);
    if (Support.Support == ESupport::Refused) {
      refuse(Support.Reason, S);
      return;
    }
    if (const auto *Cast = dyn_cast<CastExpr>(S)) {
      const char *Reason = nullptr;
      if (castClassOf(Cast->getCastKind(), &Reason) == ECastClass::Refused) {
        refuse(Reason, S);
        return;
      }
    }
    // Jumps out of or into a statement expression (a `goto` is compared at
    // the end, with its label's).
    if (isa<BreakStmt>(S) && crossesExpression({EScope::Loop, EScope::Switch}))
      refuse("a jump out of or into a statement expression", S);
    if (isa<ContinueStmt>(S) && crossesExpression({EScope::Loop}))
      refuse("a jump out of or into a statement expression", S);
    if (isa<SwitchCase>(S) && crossesExpression({EScope::Switch}))
      refuse("a jump out of or into a statement expression", S);
    if (isa<ReturnStmt, CoreturnStmt>(S) && innermostExpression())
      refuse("a jump out of or into a statement expression", S);
    if (const auto *Label = dyn_cast<LabelStmt>(S))
      LabelIn[Label->getDecl()] = innermostExpression();
    if (const auto *Goto = dyn_cast<GotoStmt>(S))
      Gotos.push_back({Goto, innermostExpression()});
    // An expansion statement is a declaration, not among the statement's
    // children.
    if (const auto *Declared = dyn_cast<DeclStmt>(S))
      for (const Decl *Each : Declared->decls())
        if (isa<CXXExpansionStmtDecl>(Each))
          refuse("an expansion statement", S);
    // A designated initializer of an array element (braces of a class can
    // hold one in a member's).
    if (const auto *List = dyn_cast<InitListExpr>(S))
      if (const InitListExpr *Written =
              List->isSyntacticForm() ? List : List->getSyntacticForm())
        for (const Expr *Init : Written->inits())
          if (designatesElement(Init))
            refuse("a designated initializer of an array element", Init);
    if (Found.Reason)
      return;
    // What a node opens for the jumps in it.
    std::optional<EScope> Opens;
    if (isa<ForStmt, WhileStmt, DoStmt, CXXForRangeStmt>(S))
      Opens = EScope::Loop;
    else if (isa<SwitchStmt>(S))
      Opens = EScope::Switch;
    else if (isa<StmtExpr>(S))
      Opens = EScope::StatementExpression;
    if (Opens) {
      Scopes.push_back({*Opens, S});
      Work.push_back({S, true});
    }
    // Into: a lambda's captures, and its body only where it is lowered in
    // place (any other lambda's body is a root of its own); a default
    // argument's or member initializer's expression (its use applies
    // the default's root, which must be lowered too); not a block's body (a
    // root of its own).
    if (const auto *Lambda = dyn_cast<LambdaExpr>(S)) {
      for (const Expr *Init : Lambda->capture_inits())
        Work.push_back({Init, false});
      if (isCalledInPlace(Lambda, Context)) {
        Scopes.push_back({EScope::Function, S});
        Work.push_back({S, true});
        Work.push_back({Lambda->getBody(), false});
      }
      continue;
    }
    const Expr *Default = nullptr;
    if (const auto *Initializer = dyn_cast<CXXDefaultInitExpr>(S))
      Default = Initializer->getExpr();
    else if (const auto *Argument = dyn_cast<CXXDefaultArgExpr>(S))
      Default = Argument->getExpr();
    if (Default) {
      Scopes.push_back({EScope::Function, S});
      Work.push_back({S, true});
      Work.push_back({Default, false});
      continue;
    }
    for (const Stmt *Child : S->children())
      Work.push_back({Child, false});
  }
}

void CSubsetWalk::checkGotos() {
  for (const auto &[Goto, In] : Gotos)
    if (const auto It = LabelIn.find(Goto->getLabel());
        It != LabelIn.end() && It->second != In)
      refuse("a jump out of or into a statement expression", Goto);
}

} // namespace

CRefusal refusalOf(const CRoot &Root, ASTContext &Context) {
  CSubsetWalk Walk(Context);
  const Decl *Owner = nullptr;
  switch (Root.Kind) {
  case ERootKind::Function:
  case ERootKind::Lambda:
    Owner = Root.Function;
    if (!Root.Function)
      break;
    // A function-try-block of a constructor or a destructor (an ordinary
    // function's is an ordinary `try`).
    if (const auto *Try =
            dyn_cast_or_null<CXXTryStmt>(Root.Function->getBody());
        Try && isa<CXXConstructorDecl, CXXDestructorDecl>(Root.Function))
      Walk.refuse("a function-try-block of a constructor or a destructor", Try);
    if (const auto *Constructor = dyn_cast<CXXConstructorDecl>(Root.Function))
      for (const CXXCtorInitializer *Initializer : Constructor->inits())
        Walk.walk(Initializer->getInit());
    Walk.walk(Root.Function->getBody());
    break;
  case ERootKind::VariableInitializer:
    Owner = Root.Variable;
    if (Root.Variable)
      Walk.walk(Root.Variable->getInit());
    break;
  case ERootKind::DefaultArgument:
  case ERootKind::DefaultInitializer:
    Owner = Root.Field ? static_cast<const Decl *>(Root.Field)
                       : static_cast<const Decl *>(Root.Parameter);
    Walk.walk(Root.Default);
    break;
  case ERootKind::Block:
    if (Root.Block) {
      Owner = Root.Block->getBlockDecl();
      Walk.walk(Root.Block->getBody());
    }
    break;
  case ERootKind::ObjCMethod:
    Owner = Root.Method;
    if (Root.Method)
      Walk.walk(Root.Method->getBody());
    break;
  }
  if (!Walk.Found.Reason)
    Walk.checkGotos();
  if (!Walk.Found.Reason)
    return {};
  // Where a "not analysed" diagnostic goes (CONTRACTS.md §5.14): the
  // construct, at its expansion for a macro's, inside the root's own file
  // range; else the root's own location.
  const SourceManager &SM = Context.getSourceManager();
  SourceLocation At = Walk.Found.At.isValid()
                          ? SM.getExpansionLoc(Walk.Found.At)
                          : SourceLocation();
  if (Owner) {
    const SourceRange Range = Owner->getSourceRange();
    const SourceLocation Begin = SM.getExpansionLoc(Range.getBegin());
    const SourceLocation End = SM.getExpansionLoc(Range.getEnd());
    if (!At.isValid() || SM.isBeforeInTranslationUnit(At, Begin) ||
        SM.isBeforeInTranslationUnit(End, At))
      At = SM.getExpansionLoc(Owner->getLocation());
  }
  Walk.Found.At = At;
  return Walk.Found;
}

} // namespace clang::tidy::malterlib::flow
