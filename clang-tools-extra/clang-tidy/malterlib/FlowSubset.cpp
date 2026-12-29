//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "ActorAnnotations.h"
#include "CoroutineUtils.h"
#include "FlowLowering.h"
#include "FlowRules.h"
#include "OncePerTypeVisitor.h"
#include "clang/AST/APValue.h"
#include "clang/AST/ASTContext.h"
#include "clang/AST/Attr.h"
#include "clang/AST/DeclCXX.h"
#include "clang/AST/DeclTemplate.h"
#include "clang/AST/Expr.h"
#include "clang/AST/ExprCXX.h"
#include "clang/AST/ExprConcepts.h"
#include "clang/AST/ExprObjC.h"
#include "clang/AST/RecursiveASTVisitor.h"
#include "clang/AST/StmtCXX.h"
#include "clang/AST/StmtObjC.h"
#include "clang/Basic/SourceManager.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/SetVector.h"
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
/// statement and expression class, no default. A class is `unknown` only if
/// it can't throw, jump, suspend or initialize an object (review 6's #3,
/// #4): what can is supported by the table, or refused.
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
  // (`@autoreleasepool`, `@synchronized`, `for (id x in c)`
  // and `@throw` are lowered: `@try`, `@catch` and `@finally`,
  // the `@finally` spliced on each way out, LOWERING.md §5.14.)
  case Stmt::ObjCAtCatchStmtClass:
  case Stmt::ObjCAtFinallyStmtClass:
  case Stmt::ObjCAtTryStmtClass:
  case Stmt::ObjCAtSynchronizedStmtClass:
  case Stmt::ObjCAtThrowStmtClass:
  case Stmt::ObjCAutoreleasePoolStmtClass:
  case Stmt::ObjCForCollectionStmtClass:
    return Supported;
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
  // Objective-C expressions that run no code and make no object: an
  // `unknown` over their operands.
  case Stmt::ObjCAvailabilityCheckExprClass:
  case Stmt::ObjCBridgedCastExprClass:
  case Stmt::ObjCIsaExprClass:
  case Stmt::ObjCIvarRefExprClass:
    return Unknown;
  // An Objective-C message send, and the literals: calls of code that isn't
  // known (T13; the coordinator's decisions of 2026-12-13 and 2026-12-16),
  // each lowered as a call (ECall::Message) that can throw, given its
  // receiver and arguments, or its elements, keys and values, or the boxed
  // value (CLowering::unknownCode); an out-parameter's copy-restore under
  // ARC, as the operand's address given.
  case Stmt::ObjCMessageExprClass:
  case Stmt::ObjCArrayLiteralClass:
  case Stmt::ObjCDictionaryLiteralClass:
  case Stmt::ObjCBoxedExprClass:
  case Stmt::ObjCStringLiteralClass:
  case Stmt::ObjCSelectorExprClass:
  case Stmt::ObjCProtocolExprClass:
  case Stmt::ObjCBoolLiteralExprClass:
  case Stmt::ObjCIndirectCopyRestoreExprClass:
    return Supported;
  // A property or a subscript as written (its syntactic form: the lowering
  // reads a pseudo-object's semantic form, message sends): outside the
  // subset (F6 names them).
  case Stmt::ObjCPropertyRefExprClass:
  case Stmt::ObjCSubscriptRefExprClass:
    return Refused("an Objective-C property or subscript expression");
  // C++26 `#embed`: the elements of an array of numbers (bytes, or the
  // element type's integers), which point nowhere and run nothing: a number
  // standing for each of them (an array of numbers has no cell that holds
  // anything but numbers).
  case Stmt::EmbedExprClass:
    return Supported;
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
  /// Of the root of a default member initializer of a local class: the
  /// function the class is local to. Aggregate initialization evaluates the
  /// initializer in that function's frame, so it can name that function's
  /// automatic variables, which are no place of the default's own root.
  const DeclContext *EnclosingFunction = nullptr;
  /// While walking what runs before the object has its value (a
  /// constructor's member initializers, a default member initializer).
  bool bUnderConstruction = false;
  /// Of a function's or a lambda's root that isn't a template's pattern: a
  /// closure in it that clang leaves dependent isn't one of a template, and
  /// isn't analysed with it.
  bool bConcreteRoot = false;
  /// Refuses a variably modified \p Type at \p At, and walks its size
  /// expressions (evaluated there) for what they refer to.
  void variablyModified(QualType Type, const Stmt *At);
  void walk(const Stmt *Top);
  /// Keeps the FIRST refused construct in source order (CONTRACTS.md
  /// §2.5.0): where the "not analysed" warning goes, the construct itself
  /// wherever it is written (in a default too), so that a NOLINT on the
  /// first refused line reaches it; the walk meets them in another order.
  void refuse(const char *Reason, const Stmt *At) {
    refuse(Reason, At, currentUse());
  }
  void refuse(const char *Reason, const Stmt *At, SourceLocation Use) {
    const SourceLocation Location = At ? At->getBeginLoc() : SourceLocation();
    if (Found.Reason) {
      const SourceManager &SM = Context.getSourceManager();
      const SourceLocation New = SM.getExpansionLoc(Location);
      const SourceLocation Kept = SM.getExpansionLoc(Found.At);
      if (!New.isValid() || (Kept.isValid() &&
                             !SM.isBeforeInTranslationUnit(New, Kept)))
        return;
    }
    Found.Reason = Reason;
    Found.At = Location;
    Found.AtUse = Use;
  }
  /// Inside a default used here: the use, the outermost one (review 6's
  /// #14), where a construct of it, outside the function, is reported.
  SourceLocation currentUse() const {
    for (const auto &[Kind, Entered] : Scopes) {
      if (Kind != EScope::Function)
        continue;
      if (const auto *Argument = dyn_cast<CXXDefaultArgExpr>(Entered))
        return Argument->getUsedLocation();
      if (const auto *Initializer = dyn_cast<CXXDefaultInitExpr>(Entered))
        return Initializer->getUsedLocation();
    }
    return {};
  }
  /// Whether an initializer has a suspension.
  static bool suspends(const Stmt *Init);
  /// Where what the walk leaves out is recorded (the engine's debug mode).
  CExclusions *Exclusions = nullptr;
  /// THE ONE PLACE that says why a part of \p S isn't walked (CONTRACTS.md
  /// §2.5.0 after the ninth audit, LOWERING.md §14): a lambda's body that
  /// isn't lowered in place and a block's body are roots of their own; an
  /// unevaluated operand, a pack index's pattern, a discarded branch of
  /// `if constexpr` and the compile-time branch of `if consteval` define no
  /// code that runs.
  std::optional<EExclusion> notWalked(const Stmt *S) const {
    if (const auto *Lambda = dyn_cast<LambdaExpr>(S)) {
      if (isCalledInPlace(Lambda, Context) || Callbacks.contains(Lambda))
        return std::nullopt;
      // A generic lambda never called: its pattern, which nothing executes.
      if (const FunctionTemplateDecl *Template =
              Lambda->getDependentCallOperator();
          Template && Template->specializations().empty())
        return EExclusion::NeverInstantiated;
      return EExclusion::OwnRoot;
    }
    // The arguments of a builtin that doesn't evaluate them.
    if (const auto *Call = dyn_cast<CallExpr>(S);
        Call && hasUnevaluatedOperands(Call))
      return EExclusion::UnevaluatedOperand;
    if (isa<BlockExpr>(S))
      return EExclusion::OwnRoot;
    // Not the operand of `sizeof` of an array of variable length, which is
    // evaluated (traitEvaluatesOperand).
    if (const auto *Trait = dyn_cast<UnaryExprOrTypeTraitExpr>(S))
      return traitEvaluatesOperand(Trait)
                 ? std::nullopt
                 : std::optional(EExclusion::UnevaluatedOperand);
    if (isa<PackIndexingExpr, CXXNoexceptExpr, RequiresExpr,
            ConceptSpecializationExpr, GenericSelectionExpr>(S))
      return EExclusion::UnevaluatedOperand;
    if (const auto *Typeid = dyn_cast<CXXTypeidExpr>(S))
      return Typeid->isPotentiallyEvaluated()
                 ? std::nullopt
                 : std::optional(EExclusion::UnevaluatedOperand);
    if (const auto *If = dyn_cast<IfStmt>(S)) {
      if (If->isConsteval())
        return EExclusion::CompileTimeBranch;
      if (If->isConstexpr() && If->getNondiscardedCase(Context))
        return EExclusion::DiscardedBranch;
    }
    return std::nullopt;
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
  struct CGoto {
    const GotoStmt *Goto;
    const Stmt *In;
    SourceLocation AtUse;
  };
  llvm::SmallVector<CGoto, 4> Gotos;
  /// What was walked (each node once, a default's expression too).
  llvm::DenseSet<const Stmt *> Seen;
  /// The size expressions of variably modified types met, walked next.
  llvm::SmallVector<const Stmt *, 2> Pending;
  /// The callbacks of the resume registrations met (registrationCallback),
  /// whose bodies the lowering splices into the coroutine.
  llvm::SmallPtrSet<const LambdaExpr *, 2> Callbacks;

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

/// A jump out of \p Finally's block: a `return` or
/// `co_return`, a `break` or `continue` of a statement around the block, a
/// `goto` to a label outside it. The lowering splices the block on each way
/// out of its `@try` (LOWERING.md §5.14), and such a jump leaves that
/// splice; none of the review's or the framework's code has one.
static const Stmt *jumpOutOf(const ObjCAtFinallyStmt *Finally) {
  llvm::DenseSet<const LabelDecl *> Labels;
  struct CAt {
    const Stmt *S;
    unsigned Loops;
    unsigned Switches;
  };
  llvm::SmallVector<CAt, 16> Work{{Finally->getFinallyBody(), 0, 0}};
  llvm::SmallVector<CAt, 16> Jumps;
  llvm::DenseSet<const Stmt *> Seen;
  while (!Work.empty()) {
    const CAt At = Work.pop_back_val();
    if (!At.S || isa<LambdaExpr, BlockExpr>(At.S) || !Seen.insert(At.S).second)
      continue;
    if (const auto *Label = dyn_cast<LabelStmt>(At.S))
      Labels.insert(Label->getDecl());
    if (isa<ReturnStmt, CoreturnStmt, BreakStmt, ContinueStmt, GotoStmt>(At.S))
      Jumps.push_back(At);
    const bool bLoop = isa<ForStmt, WhileStmt, DoStmt, CXXForRangeStmt,
                           ObjCForCollectionStmt>(At.S);
    const bool bSwitch = isa<SwitchStmt>(At.S);
    for (const Stmt *Child : At.S->children())
      Work.push_back({Child, At.Loops + (bLoop ? 1u : 0u),
                      At.Switches + (bSwitch ? 1u : 0u)});
  }
  for (const CAt &At : Jumps) {
    if (isa<ReturnStmt, CoreturnStmt>(At.S))
      return At.S;
    if (isa<BreakStmt>(At.S) && At.Loops + At.Switches == 0)
      return At.S;
    if (isa<ContinueStmt>(At.S) && At.Loops == 0)
      return At.S;
    if (const auto *Goto = dyn_cast<GotoStmt>(At.S);
        Goto && !Labels.contains(Goto->getLabel()))
      return At.S;
  }
  return nullptr;
}

void CSubsetWalk::walk(const Stmt *Top) {
  // Down, with an event on the way out to pop what a node pushed.
  struct CEvent {
    const Stmt *S;
    bool bLeave;
  };
  // The walk goes on past a refusal, for the declarations referred to;
  // only the first refusal is kept.
  llvm::SmallVector<CEvent, 64> Work{{Top, false}};
  while (!Work.empty() || !Pending.empty()) {
    if (!Pending.empty()) {
      for (const Stmt *Size : Pending)
        Work.push_back({Size, false});
      Pending.clear();
    }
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
    if (Support.Support == ESupport::Refused)
      refuse(Support.Reason, S);
    if (const auto *Finally = dyn_cast<ObjCAtFinallyStmt>(S))
      if (const Stmt *Jump = jumpOutOf(Finally))
        refuse("a jump out of an @finally block", Jump);
    // An expression clang left depending on a template parameter in a
    // definition that isn't a template's pattern (its instantiations are
    // the roots): nothing lowers it (CONTRACTS.md §2.5.0 after the ninth
    // audit: an instantiated function is never a dependent body).
    if (const auto *E = dyn_cast<Expr>(S); E && E->isInstantiationDependent())
      refuse("an expression that depends on a template parameter", S);
    if (const auto *Cast = dyn_cast<CastExpr>(S)) {
      const char *Reason = nullptr;
      if (castClassOf(Cast->getCastKind(), &Reason) == ECastClass::Refused)
        refuse(Reason, S);
    }
    // A variably modified type: its sizes are evaluated where a declaration,
    // a cast, `sizeof` or a compound literal of it is (review U8); none is
    // lowered.
    if (const auto *E = dyn_cast<Expr>(S); E && !E->getType().isNull())
      variablyModified(E->getType(), S);
    if (const auto *Cast = dyn_cast<ExplicitCastExpr>(S))
      variablyModified(Cast->getTypeAsWritten(), S);
    if (const auto *Size = dyn_cast<UnaryExprOrTypeTraitExpr>(S))
      variablyModified(Size->getTypeOfArgument(), S);
    if (const auto *Declared = dyn_cast<DeclStmt>(S))
      for (const Decl *Each : Declared->decls()) {
        if (const auto *Value = dyn_cast<ValueDecl>(Each))
          variablyModified(Value->getType(), S);
        if (const auto *Name = dyn_cast<TypedefNameDecl>(Each))
          variablyModified(Name->getUnderlyingType(), S);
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
    // `asm goto` jumps (review 6's #3).
    if (const auto *Asm = dyn_cast<GCCAsmStmt>(S); Asm && Asm->isAsmGoto())
      refuse("an asm goto", S);
    if (const auto *Goto = dyn_cast<GotoStmt>(S))
      Gotos.push_back({Goto, innermostExpression(), currentUse()});
    // An automatic variable of the function a local class is in, named in a
    // default member initializer of the class (not a constant read without
    // an odr-use): in the default's own root, and where a use applies it.
    if (const auto *Named = dyn_cast<DeclRefExpr>(S))
      if (const auto *Variable = dyn_cast<VarDecl>(Named->getDecl());
          Variable && Variable->hasLocalStorage() &&
          Named->isNonOdrUse() != NOUR_Constant) {
        const DeclContext *Function = Variable->getParentFunctionOrMethod();
        bool bForeign = Function && Function == EnclosingFunction;
        for (const auto &[Kind, Entered] : Scopes)
          if (const auto *Use = dyn_cast<CXXDefaultInitExpr>(Entered);
              Kind == EScope::Function && Use &&
              Use->getField()->getParent()->getParentFunctionOrMethod() ==
                  Function)
            bForeign = Function != nullptr;
        if (bForeign)
          refuse("a local variable of the enclosing function in a default "
                 "member initializer",
                 S);
      }
    // A namespace-scope or class-static `thread_local` with a dynamic
    // initializer, named here: an access runs the initializer, which the
    // lowering splices where it is named (variablePlace), so it is walked
    // here too, as code of this root (each once).
    {
      const ValueDecl *Named = nullptr;
      if (const auto *Ref = dyn_cast<DeclRefExpr>(S))
        Named = Ref->getDecl();
      else if (const auto *Member = dyn_cast<MemberExpr>(S))
        Named = Member->getMemberDecl();
      if (const Expr *Init =
              splicedThreadLocalInitializer(dyn_cast_or_null<VarDecl>(Named))) {
        Scopes.push_back({EScope::Function, S});
        Work.push_back({S, true});
        Work.push_back({Init, false});
      }
      // A binding of a decomposition of static or thread storage: the
      // lowering splices its binding expression where it is named, which
      // names the decomposition or a holding variable (whose initializer is
      // spliced as above when it is a dynamic `thread_local`'s).
      if (const auto *Binding = dyn_cast_or_null<BindingDecl>(Named))
        if (const auto *Decomposed =
                dyn_cast_or_null<VarDecl>(Binding->getDecomposedDecl());
            Decomposed && !Decomposed->hasLocalStorage())
          if (const Expr *Bound = Binding->getBinding())
            Work.push_back({Bound, false});
    }
    // A block that captures `this` while the object is made: the hand-out of
    // a closure under initialization is decided for lambdas only.
    if (const auto *Block = dyn_cast<BlockExpr>(S);
        Block && bUnderConstruction && Block->getBlockDecl()->capturesCXXThis())
      refuse("a block capturing this while the object is made", S);
    // An expansion statement is a declaration, not among the statement's
    // children. A static or thread-local local whose initializer suspends
    // is ill-formed, though clang accepts it (review 6's #11).
    if (const auto *Declared = dyn_cast<DeclStmt>(S))
      for (const Decl *Each : Declared->decls()) {
        if (isa<CXXExpansionStmtDecl>(Each))
          refuse("an expansion statement", S);
        if (const auto *Variable = dyn_cast<VarDecl>(Each);
            Variable && Variable->hasGlobalStorage() && Variable->getInit() &&
            suspends(Variable->getInit()))
          refuse("a suspension in a static local's initializer", S);
      }
    // A resume registration: the lowering splices its callback's body into
    // the coroutine (spliceCallback), so it is walked as code of this root.
    if (const LambdaExpr *Callback =
            registrationCallback(dyn_cast<DeclStmt>(S)))
      Callbacks.insert(Callback);
    // A designated initializer of an array element (braces of a class can
    // hold one in a member's).
    if (const auto *List = dyn_cast<InitListExpr>(S))
      if (const InitListExpr *Written =
              List->isSyntacticForm() ? List : List->getSyntacticForm())
        for (const Expr *Init : Written->inits())
          if (designatesElement(Init))
            refuse("a designated initializer of an array element", Init);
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
    // What of it isn't walked, and why (notWalked, the one place): the walk
    // below enters exactly the rest.
    if (Exclusions)
      if (const std::optional<EExclusion> Reason = notWalked(S))
        Exclusions->add("refusal walk", *Reason, S->getBeginLoc());
    // Into: a lambda's captures, and its body only where it is lowered in
    // place (any other lambda's body is a root of its own); a default
    // argument's or member initializer's expression (its use applies
    // the default's root, which must be lowered too); not a block's body (a
    // root of its own).
    if (const auto *Lambda = dyn_cast<LambdaExpr>(S)) {
      // (A closure clang leaves dependent in a function that is none: in a
      // member function of a local class of a lambda written in a type, which
      // clang can't generate code for either. Nothing could verify it, so the
      // function isn't credited.)
      if (bConcreteRoot && Lambda->getLambdaClass()->isDependentContext())
        refuse("a lambda that clang leaves dependent, in a local class of a "
               "lambda written in a type",
               S);
      for (const Expr *Init : Lambda->capture_inits())
        Work.push_back({Init, false});
      // The body of the operator the call names (of a generic lambda the
      // specialization, not the pattern the lambda expression holds).
      llvm::SmallVector<const CXXMethodDecl *, 1> Operators =
          operatorsCalledInPlace(Lambda, Context);
      if (Operators.empty() && Callbacks.contains(Lambda))
        Operators.push_back(Lambda->getCallOperator());
      if (!Operators.empty()) {
        Scopes.push_back({EScope::Function, S});
        Work.push_back({S, true});
        for (const CXXMethodDecl *Operator : Operators)
          Work.push_back({writtenBody(Operator), false});
      }
      continue;
    }
    // Of a pack index (C++26), what it selects: the pack's pattern and the
    // index aren't evaluated (an instantiation keeps the pattern, which
    // depends on the pack).
    if (const auto *Indexing = dyn_cast<PackIndexingExpr>(S)) {
      if (!Indexing->isInstantiationDependent())
        Work.push_back({Indexing->getSelectedExpr(), false});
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
    // Not into what isn't evaluated: an unevaluated operand, a discarded
    // `if constexpr` branch, the compile-time branch of `if consteval`.
    if (const auto *Trait = dyn_cast<UnaryExprOrTypeTraitExpr>(S);
        Trait && !traitEvaluatesOperand(Trait))
      continue;
    // The arguments of a builtin that doesn't evaluate them.
    if (const auto *Call = dyn_cast<CallExpr>(S);
        Call && hasUnevaluatedOperands(Call))
      continue;
    if (isa<CXXNoexceptExpr, RequiresExpr, ConceptSpecializationExpr>(S))
      continue;
    if (const auto *Typeid = dyn_cast<CXXTypeidExpr>(S)) {
      if (Typeid->isPotentiallyEvaluated())
        Work.push_back({Typeid->getExprOperand(), false});
      continue;
    }
    if (const auto *Selection = dyn_cast<GenericSelectionExpr>(S)) {
      if (!Selection->isResultDependent())
        Work.push_back({Selection->getResultExpr(), false});
      continue;
    }
    if (const auto *If = dyn_cast<IfStmt>(S);
        If && (If->isConstexpr() || If->isConsteval())) {
      Work.push_back({If->getInit(), false});
      if (If->getConditionVariableDeclStmt())
        Work.push_back({If->getConditionVariableDeclStmt(), false});
      Work.push_back({If->getCond(), false});
      if (If->isConsteval())
        Work.push_back(
            {If->isNonNegatedConsteval() ? If->getElse() : If->getThen(),
             false});
      else if (const std::optional<const Stmt *> Taken =
                   If->getNondiscardedCase(Context))
        Work.push_back({*Taken, false});
      else {
        Work.push_back({If->getThen(), false});
        Work.push_back({If->getElse(), false});
      }
      continue;
    }
    // A `co_return` of an operand its promise call is given: the call is
    // what runs (the lowering lowers it, CLowering::of(CoreturnStmt)); the
    // written operand, of braces the syntactic form with its designators
    // (`co_return {.m_A = 1}`), is the call's argument there (the real-code
    // edit audit's A23 refused as "a designated initializer of
    // an array element").
    if (const auto *Coreturn = dyn_cast<CoreturnStmt>(S);
        Coreturn && Coreturn->getPromiseCall()) {
      Work.push_back({Coreturn->getPromiseCall(), false});
      continue;
    }
    // An Objective-C property or subscript access, a pseudo-object: what
    // runs are its semantic expressions (the message sends the lowering
    // lowers, CLowering::of(PseudoObjectExpr)); its syntactic form is only
    // their spelling.
    if (const auto *Pseudo = dyn_cast<PseudoObjectExpr>(S)) {
      for (const Expr *Semantic : Pseudo->semantics())
        Work.push_back({Semantic, false});
      continue;
    }
    for (const Stmt *Child : childrenOnce(S))
      Work.push_back({Child, false});
  }
}

void CSubsetWalk::variablyModified(QualType Type, const Stmt *At) {
  if (Type.isNull() || !Type->isVariablyModifiedType())
    return;
  refuse("a variably modified type", At);
  // Its size expressions, each walked once (by `walk`'s visited set).
  for (int Steps = 0; !Type.isNull() && Steps < 64; ++Steps) {
    Type = Type.getCanonicalType();
    if (const auto *Variable = Context.getAsVariableArrayType(Type)) {
      if (Variable->getSizeExpr())
        Pending.push_back(Variable->getSizeExpr());
      Type = Variable->getElementType();
    } else if (const ArrayType *Array = Context.getAsArrayType(Type))
      Type = Array->getElementType();
    else if (Type->isPointerType() || Type->isReferenceType() ||
             Type->isMemberPointerType() || Type->isBlockPointerType())
      Type = Type->getPointeeType();
    else
      break;
  }
}

bool CSubsetWalk::suspends(const Stmt *Init) {
  // A suspension in the initializer (down only; not into a lambda's body).
  llvm::SmallVector<const Stmt *, 16> Below{Init};
  llvm::DenseSet<const Stmt *> Visited;
  while (!Below.empty()) {
    const Stmt *At = Below.pop_back_val();
    if (!At || !Visited.insert(At).second)
      continue;
    if (isa<CoroutineSuspendExpr>(At))
      return true;
    if (isa<LambdaExpr>(At))
      continue;
    for (const Stmt *Child : At->children())
      Below.push_back(Child);
  }
  return false;
}

void CSubsetWalk::checkGotos() {
  for (const CGoto &Each : Gotos)
    if (const auto It = LabelIn.find(Each.Goto->getLabel());
        It != LabelIn.end() && It->second != Each.In)
      refuse("a jump out of or into a statement expression", Each.Goto,
             Each.AtUse);
}

} // namespace

/// Whether a refused root is a coroutine (the "not analysed" warning of a
/// crediting check; the rest is decided by the translation unit,
/// declaresAnnotated).
static bool isCoroutineRoot(const Decl *Owner) {
  const auto *Function = dyn_cast_or_null<FunctionDecl>(Owner);
  return Function && isa_and_nonnull<CoroutineBodyStmt>(Function->getBody());
}

std::optional<CRoot> defaultRootOf(const Decl *Declared, const void *Key) {
  CRoot Root;
  Root.Default = static_cast<const Expr *>(Key);
  if (const auto *Field = dyn_cast_or_null<FieldDecl>(Declared)) {
    Root.Kind = ERootKind::DefaultInitializer;
    Root.Field = Field;
  } else if (const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(Declared)) {
    Root.Kind = ERootKind::DefaultArgument;
    Root.Parameter = Parameter;
  } else
    return std::nullopt;
  if (!Root.Default)
    return std::nullopt;
  return Root;
}

CRefusal refusalOf(const CRoot &Root, ASTContext &Context,
                   CExclusions *Exclusions) {
  CSubsetWalk Walk(Context);
  Walk.Exclusions = Exclusions;
  const Decl *Owner = nullptr;
  switch (Root.Kind) {
  case ERootKind::Function:
  case ERootKind::Lambda:
    Owner = Root.Function;
    if (!Root.Function)
      break;
    Walk.bConcreteRoot = !Root.Function->isDependentContext();
    for (const ParmVarDecl *Parameter : Root.Function->parameters()) {
      // A parameter's variably modified type is evaluated at the entry.
      Walk.variablyModified(Parameter->getOriginalType(), nullptr);
    }
    // A function-try-block of a constructor or a destructor (an ordinary
    // function's is an ordinary `try`).
    if (const auto *Try =
            dyn_cast_or_null<CXXTryStmt>(Root.Function->getBody());
        Try && isa<CXXConstructorDecl, CXXDestructorDecl>(Root.Function))
      Walk.refuse("a function-try-block of a constructor or a destructor", Try);
    if (const auto *Constructor = dyn_cast<CXXConstructorDecl>(Root.Function))
      for (const CXXCtorInitializer *Initializer : Constructor->inits()) {
        Walk.bUnderConstruction = true;
        Walk.walk(Initializer->getInit());
        Walk.bUnderConstruction = false;
      }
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
    if (Root.Field) {
      Walk.EnclosingFunction =
          Root.Field->getParent()->getParentFunctionOrMethod();
      Walk.bUnderConstruction = true;
    }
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
  Walk.checkGotos();
  if (!Walk.Found.Reason)
    return {};
  // Where a "not analysed" diagnostic goes (CONTRACTS.md §5.14, §2.5.0
  // after the third audit): the construct itself, at its expansion for a
  // macro's, wherever it is written (inside a default argument or a default
  // member initializer too); the root's own location only when the construct
  // has none.
  const SourceManager &SM = Context.getSourceManager();
  SourceLocation At = Walk.Found.At.isValid()
                          ? SM.getExpansionLoc(Walk.Found.At)
                          : SourceLocation();
  if (!At.isValid() && Owner)
    At = SM.getExpansionLoc(Owner->getLocation());
  Walk.Found.At = At;
  if (Walk.Found.AtUse.isValid())
    Walk.Found.AtUse = SM.getExpansionLoc(Walk.Found.AtUse);
  Walk.Found.bWouldWarn = isCoroutineRoot(Owner);
  return Walk.Found;
}

namespace {

/// The declarations the constant \p Value of type \p Type holds a non-const
/// view of (a pointer or a reference to it that isn't to const): the variable
/// it designates, or the member the path to it ends in; in a class, a union or
/// an array, of each member. One case for each kind of value and no default.
void viewedByConstant(const APValue &Value, QualType Type,
                      llvm::SmallVectorImpl<const ValueDecl *> &Viewed) {
  switch (Value.getKind()) {
  case APValue::LValue: {
    if (Type.isNull() || !(Type->isPointerType() || Type->isReferenceType()) ||
        Type->getPointeeType().isConstQualified())
      return;
    const auto *Slot =
        Value.getLValueBase().dyn_cast<const ValueDecl *>();
    if (!Slot)
      return;
    if (const auto *Object = dyn_cast<TemplateParamObjectDecl>(Slot);
        !Object && Value.hasLValuePath()) {
      QualType At = Slot->getType().getNonReferenceType();
      for (const APValue::LValuePathEntry &Step : Value.getLValuePath()) {
        if (const ArrayType *Array = At->getAsArrayTypeUnsafe()) {
          At = Array->getElementType();
          continue;
        }
        const Decl *Member = Step.getAsBaseOrMember().getPointer();
        if (const auto *Field = dyn_cast_or_null<FieldDecl>(Member)) {
          Slot = Field;
          At = Field->getType().getNonReferenceType();
        } else if (const auto *Base = dyn_cast_or_null<CXXRecordDecl>(Member))
          At = Base->getASTContext().getCanonicalTagType(Base);
        else
          return;
      }
    }
    Viewed.push_back(Slot);
    return;
  }
  case APValue::Struct: {
    const auto *Record =
        Type.isNull() ? nullptr : Type->getAsCXXRecordDecl();
    if (!Record)
      return;
    unsigned iBase = 0;
    for (const CXXBaseSpecifier &Base : Record->bases())
      if (iBase < Value.getStructNumBases())
        viewedByConstant(Value.getStructBase(iBase++), Base.getType(), Viewed);
    for (const FieldDecl *Field : Record->fields())
      if (Field->getFieldIndex() < Value.getStructNumFields())
        viewedByConstant(Value.getStructField(Field->getFieldIndex()),
                         Field->getType(), Viewed);
    return;
  }
  case APValue::Union:
    if (const FieldDecl *Field = Value.getUnionField())
      viewedByConstant(Value.getUnionValue(), Field->getType(), Viewed);
    return;
  case APValue::Array: {
    const ArrayType *Array =
        Type.isNull() ? nullptr : Type->getAsArrayTypeUnsafe();
    const QualType Element = Array ? Array->getElementType() : QualType();
    for (unsigned i = 0; i < Value.getArrayInitializedElts(); ++i)
      viewedByConstant(Value.getArrayInitializedElt(i), Element, Viewed);
    if (Value.hasArrayFiller())
      viewedByConstant(Value.getArrayFiller(), Element, Viewed);
    return;
  }
  // No address of an object; a pointer to a member is reported where it is
  // written.
  case APValue::None:
  case APValue::Indeterminate:
  case APValue::Int:
  case APValue::Float:
  case APValue::FixedPoint:
  case APValue::ComplexInt:
  case APValue::ComplexFloat:
  case APValue::Vector:
  case APValue::Matrix:
  case APValue::MemberPointer:
  case APValue::AddrLabelDiff:
    return;
  }
}

/// The same of the template argument \p Argument, each with the position of
/// the argument it is in (\p iArgument; of a pack, of the pack's elements from
/// there on, as they are written).
void viewedByArgument(
    const TemplateArgument &Argument, unsigned iArgument,
    llvm::SmallVectorImpl<std::pair<const ValueDecl *, unsigned>> &Viewed) {
  llvm::SmallVector<const ValueDecl *, 1> Held;
  switch (Argument.getKind()) {
  case TemplateArgument::Declaration: {
    const QualType Type = Argument.getParamTypeForDecl();
    const ValueDecl *Declared = Argument.getAsDecl();
    if (const auto *Object = dyn_cast<TemplateParamObjectDecl>(Declared))
      viewedByConstant(Object->getValue(), Object->getType(), Held);
    else if ((Type->isPointerType() || Type->isReferenceType()) &&
             !Type->getPointeeType().isConstQualified())
      Held.push_back(Declared);
    break;
  }
  case TemplateArgument::StructuralValue:
    viewedByConstant(Argument.getAsStructuralValue(),
                     Argument.getStructuralValueType(), Held);
    break;
  case TemplateArgument::Pack:
    for (const TemplateArgument &Each : Argument.pack_elements())
      viewedByArgument(Each, iArgument++, Viewed);
    break;
  // None names an object; one not yet substituted is of a pattern, whose
  // instantiations are visited.
  case TemplateArgument::Null:
  case TemplateArgument::Type:
  case TemplateArgument::NullPtr:
  case TemplateArgument::Integral:
  case TemplateArgument::Template:
  case TemplateArgument::TemplateExpansion:
  case TemplateArgument::Expression:
    break;
  }
  for (const ValueDecl *Slot : Held)
    Viewed.push_back({Slot, iArgument});
}

/// The class template specializations a type is made of (what an alias
/// template's specialization stands for).
class CSpecializationsOf : public OncePerTypeVisitor<CSpecializationsOf> {
public:
  bool VisitTemplateSpecializationType(TemplateSpecializationType *T) {
    if (T->isTypeAlias())
      TraverseType(T->getAliasedType());
    return found(T->getAsCXXRecordDecl());
  }
  bool VisitRecordType(RecordType *T) { return found(T->getAsCXXRecordDecl()); }
  bool found(const CXXRecordDecl *Record) {
    if (const auto *Class =
            dyn_cast_or_null<ClassTemplateSpecializationDecl>(Record))
      Found.insert(Class);
    return true;
  }
  llvm::SmallSetVector<const ClassTemplateSpecializationDecl *, 2> Found;
};

/// The traversal of namedReferences.
class CNamingVisitor : public TCVisitOnce<CNamingVisitor> {
  using CBase = RecursiveASTVisitor<CNamingVisitor>;

public:
  explicit CNamingVisitor(ASTContext &Context) : Context(Context) {}
  bool shouldVisitTemplateInstantiations() const { return true; }
  bool shouldVisitImplicitCode() const { return true; }

  /// Each statement once: a suspension's operand is also in its common
  /// expression, and with implicit code each nested `co_await` is visited
  /// through every part that shares it (an exponential walk of nested
  /// awaits).
  llvm::DenseSet<const Stmt *> SeenStmts;
  bool TraverseStmt(Stmt *S, DataRecursionQueue *Queue = nullptr) {
    if (S && !SeenStmts.insert(S).second)
      return true;
    return CBase::TraverseStmt(S, Queue);
  }
  // What is written in a type is walked through its TypeLoc once, not again
  // through the type; a type without one, each once: types share their
  // parts, which a walk would repeat for each way to them (as rootsOf).
  bool shouldWalkTypesOfTypeLocs() const { return false; }
  llvm::DenseSet<const Type *> SeenTypes;
  bool TraverseType(QualType Type, bool TraverseQualifier = true) {
    if (!Type.isNull() && !SeenTypes.insert(Type.getTypePtr()).second)
      return true;
    return CBase::TraverseType(Type, TraverseQualifier);
  }
  /// The functions whose bodies the traversal entered.
  bool VisitFunctionDecl(FunctionDecl *Function) {
    Entered.insert(Function);
    return true;
  }
  llvm::DenseSet<const FunctionDecl *> Entered;

  // THE ONE PLACE where the naming rule leaves something out (CONTRACTS.md
  // §2.5.0 after the ninth audit, LOWERING.md §14), each with its reason:
  // what isn't evaluated (a lambda's body in it is entered from the roots,
  // namedReferences), a substituted template argument (written, and
  // reported, at the argument), a template's pattern (its instantiations
  // are visited, each reference where it is written in the pattern), a
  // discarded statement of `if constexpr`; and, in namedReferences, what is
  // written in a system header.
  bool notNamed(EExclusion Reason, SourceLocation At) {
    if (Exclusions)
      Exclusions->add("naming", Reason, At);
    return true;
  }
  CExclusions *Exclusions = nullptr;
  bool TraverseUnaryExprOrTypeTraitExpr(UnaryExprOrTypeTraitExpr *E) {
    if (traitEvaluatesOperand(E))
      return RecursiveASTVisitor<CNamingVisitor>::TraverseUnaryExprOrTypeTraitExpr(
          E);
    return notNamed(EExclusion::UnevaluatedOperand, E->getBeginLoc());
  }
  bool TraverseCXXNoexceptExpr(CXXNoexceptExpr *E) {
    return notNamed(EExclusion::UnevaluatedOperand, E->getBeginLoc());
  }
  bool TraverseDecltypeTypeLoc(DecltypeTypeLoc TL, bool = false) {
    return notNamed(EExclusion::UnevaluatedOperand, TL.getBeginLoc());
  }
  bool TraverseRequiresExpr(RequiresExpr *E) {
    return notNamed(EExclusion::UnevaluatedOperand, E->getBeginLoc());
  }
  bool TraverseConceptSpecializationExpr(ConceptSpecializationExpr *E) {
    return notNamed(EExclusion::UnevaluatedOperand, E->getBeginLoc());
  }
  bool TraverseCXXTypeidExpr(CXXTypeidExpr *E) {
    return E->isPotentiallyEvaluated()
               ? CBase::TraverseCXXTypeidExpr(E)
               : notNamed(EExclusion::UnevaluatedOperand, E->getBeginLoc());
  }
  bool TraverseSubstNonTypeTemplateParmExpr(SubstNonTypeTemplateParmExpr *E) {
    return notNamed(EExclusion::SubstitutedArgument, E->getBeginLoc());
  }
  bool TraverseDecl(Decl *D) {
    if (D && isa<FunctionDecl, VarDecl, CXXRecordDecl>(D) && D->isTemplated() &&
        !isa<ParmVarDecl>(D))
      return notNamed(EExclusion::TemplatedPattern, D->getLocation());
    return CBase::TraverseDecl(D);
  }
  // The objects with static storage duration whose value the lowering takes
  // as a constant without lowering what it is made of: a temporary extended by
  // a variable with static storage duration and constant initialization (a
  // static or namespace-scope reference, a static data member, a variable
  // template, a structured binding of such, an initializer_list's array) and
  // a file-scope compound literal. A view formed in them is kept, nothing
  // consumes it (CONTRACTS.md §2.5.0 after the eighth audit). The other
  // constant initializers are lowered as values that keep what they name,
  // and dynamic ones as roots: a view there is a leaving already (one
  // finding).
  bool TraverseMaterializeTemporaryExpr(MaterializeTemporaryExpr *E) {
    const auto *Extending = dyn_cast_or_null<VarDecl>(E->getExtendingDecl());
    const bool bStatic = E->getStorageDuration() == SD_Static && Extending &&
                         Extending->getInit() &&
                         !Extending->getInit()->isValueDependent() &&
                         Extending->hasConstantInitialization();
    InStatic += bStatic;
    const bool bDone = CBase::TraverseMaterializeTemporaryExpr(E);
    InStatic -= bStatic;
    return bDone;
  }
  bool TraverseCompoundLiteralExpr(CompoundLiteralExpr *E) {
    InStatic += E->isFileScope();
    const bool bDone = CBase::TraverseCompoundLiteralExpr(E);
    InStatic -= E->isFileScope();
    return bDone;
  }
  // A discarded statement of `if constexpr`: not evaluated.
  bool TraverseIfStmt(IfStmt *S) {
    if (!S->isConstexpr())
      return CBase::TraverseIfStmt(S);
    const std::optional<Stmt *> Taken = S->getNondiscardedCase(Context);
    if (!Taken)
      return CBase::TraverseIfStmt(S);
    notNamed(EExclusion::DiscardedBranch, S->getBeginLoc());
    return TraverseStmt(S->getInit()) &&
           TraverseDecl(S->getConditionVariable()) &&
           TraverseStmt(S->getCond()) && (!*Taken || TraverseStmt(*Taken));
  }

  bool VisitCallExpr(CallExpr *Call) {
    boundArguments(Call->getDirectCallee(),
                   llvm::ArrayRef(Call->getArgs(), Call->getNumArgs()));
    // The callee of a direct call, where it is written.
    if (const Expr *Callee = Call->getCallee())
      if (const Expr *Named = Callee->IgnoreParenImpCasts();
          isa<DeclRefExpr, MemberExpr>(Named))
        Excluded.insert(Named);
    // The actor binder's target: `Actor(&C::f, …)`, `.f_Bind<&C::f>(…)`.
    unsigned iFirst = 0;
    if (actorCallTarget(Call, iFirst)) {
      auto Exclude = [&](const Expr *Given) {
        if (!Given)
          return;
        Given = pastOverloadSelection(Given);
        if (const auto *Address = dyn_cast<UnaryOperator>(Given);
            Address && Address->getOpcode() == UO_AddrOf)
          Given = Address->getSubExpr()->IgnoreParenImpCasts();
        Excluded.insert(Given);
      };
      if (iFirst >= 1 && iFirst - 1 < Call->getNumArgs())
        Exclude(Call->getArg(iFirst - 1));
      if (const auto *Member = dyn_cast<CXXMemberCallExpr>(Call))
        if (const auto *Callee = dyn_cast_or_null<MemberExpr>(
                Member->getCallee()->IgnoreParenImpCasts());
            Callee && Callee->getNumTemplateArgs() >= 1)
          Exclude(Callee->getTemplateArgs()[0].getSourceExpression());
    }
    return true;
  }
  // A view of a slot formed in a template argument is given to the template (a
  // view given to a parameter that isn't const): it leaves where the
  // specialization of a function is named, whose body is another function's. Of
  // a class or a variable that isn't written in a system header its definition,
  // which each unit that uses it has, judges what it does with it.
  // By the specialization's own arguments, however they are written: a
  // template's parameter given on (`fg_System<t_pSlot>()`) is found where its
  // instantiation names the other.
  bool unverifiedBody(const Decl *Specialization) const {
    const SourceManager &SM = Context.getSourceManager();
    const Decl *Defined = Specialization;
    if (const auto *Class = dyn_cast<CXXRecordDecl>(Specialization))
      if (const CXXRecordDecl *Definition = Class->getDefinition())
        Defined = Definition;
    return SM.isInSystemHeader(SM.getExpansionLoc(Defined->getLocation()));
  }
  /// The views in \p Arguments, given to a template by the naming at \p E (or
  /// of a type at \p Location), with the arguments \p Written there.
  void givenToTemplate(const TemplateArgumentList *Arguments,
                       llvm::ArrayRef<TemplateArgumentLoc> Written,
                       const Expr *E, SourceLocation Location) {
    if (!Arguments)
      return;
    llvm::SmallVector<std::pair<const ValueDecl *, unsigned>, 1> Viewed;
    for (unsigned i = 0; i < Arguments->size(); ++i)
      viewedByArgument(Arguments->get(i), i, Viewed);
    for (const auto &[Slot, iArgument] : Viewed) {
      const Expr *At = E;
      if (iArgument < Written.size())
        switch (Written[iArgument].getArgument().getKind()) {
        case TemplateArgument::Expression:
          At = Written[iArgument].getSourceExpression();
          break;
        // Only an expression names a slot.
        case TemplateArgument::Null:
        case TemplateArgument::Type:
        case TemplateArgument::Declaration:
        case TemplateArgument::NullPtr:
        case TemplateArgument::Integral:
        case TemplateArgument::StructuralValue:
        case TemplateArgument::Template:
        case TemplateArgument::TemplateExpansion:
        case TemplateArgument::Pack:
          break;
        }
      Given.push_back({CNamedReference::EKind::View, Slot, At,
                       At ? At->getBeginLoc() : Location});
    }
  }
  void functionNamed(const FunctionDecl *Function,
                     llvm::ArrayRef<TemplateArgumentLoc> Written,
                     const Expr *E) {
    const TemplateArgumentList *Own = Function->getTemplateSpecializationArgs();
    // (Of a member function of a class that is verified: what the class is
    // given.)
    const auto *Method = dyn_cast<CXXMethodDecl>(Function);
    const auto *Class = Method ? dyn_cast<ClassTemplateSpecializationDecl>(
                                     Method->getParent())
                               : nullptr;
    if ((!Own && !Class) || Function->isTemplated())
      return;
    givenToTemplate(Own, Written, E, E->getBeginLoc());
    if (Class && !Function->isImplicit() && !Function->isDefaulted() &&
        !unverifiedBody(Class))
      givenToTemplate(&Class->getTemplateArgs(), {}, E, E->getBeginLoc());
  }
  bool VisitCXXConstructExpr(CXXConstructExpr *E) {
    boundArguments(E->getConstructor(),
                   llvm::ArrayRef(E->getArgs(), E->getNumArgs()));
    functionNamed(E->getConstructor(), {}, E);
    return true;
  }
  bool VisitTemplateSpecializationTypeLoc(TemplateSpecializationTypeLoc TL) {
    const TemplateSpecializationType *T = TL.getTypePtr();
    if (T->isDependentType())
      return true;
    CSpecializationsOf Specializations;
    Specializations.TraverseType(QualType(T, 0));
    llvm::SmallVector<TemplateArgumentLoc, 4> Written;
    if (!T->isTypeAlias())
      for (unsigned i = 0; i < TL.getNumArgs(); ++i)
        Written.push_back(TL.getArgLoc(i));
    const CXXRecordDecl *Own = T->getAsCXXRecordDecl();
    for (const ClassTemplateSpecializationDecl *Class : Specializations.Found)
      // (What the arguments written here name is visited where it is
      // written.)
      if ((Class == Own || T->isTypeAlias()) && unverifiedBody(Class))
        givenToTemplate(&Class->getTemplateArgs(), Written, nullptr,
                        TL.getTemplateNameLoc());
    return true;
  }
  bool VisitDeclRefExpr(DeclRefExpr *E) {
    if (const auto *Function = dyn_cast<FunctionDecl>(E->getDecl())) {
      Found.push_back(
          {CNamedReference::EKind::Function, Function, E, E->getBeginLoc()});
      functionNamed(Function, E->template_arguments(), E);
    } else if (const auto *Variable =
                   dyn_cast<VarTemplateSpecializationDecl>(E->getDecl());
               Variable && unverifiedBody(Variable))
      givenToTemplate(&Variable->getTemplateArgs(), E->template_arguments(), E,
                      E->getBeginLoc());
    return true;
  }
  bool VisitMemberExpr(MemberExpr *E) {
    if (const auto *Variable =
            dyn_cast<VarTemplateSpecializationDecl>(E->getMemberDecl());
        Variable && unverifiedBody(Variable))
      givenToTemplate(&Variable->getTemplateArgs(), E->template_arguments(), E,
                      E->getBeginLoc());
    if (const auto *Function = dyn_cast<FunctionDecl>(E->getMemberDecl()))
      functionNamed(Function, E->template_arguments(), E);
    const auto *Method = dyn_cast<CXXMethodDecl>(E->getMemberDecl());
    if (!Method)
      return true;
    // A capture-less lambda's conversion to a function pointer: its call
    // operator, where the lambda is converted.
    if (isa<CXXConversionDecl>(Method) && Method->getParent()->isLambda()) {
      if (const CXXMethodDecl *Operator =
              Method->getParent()->getLambdaCallOperator())
        Converted.push_back({CNamedReference::EKind::Lambda, Operator,
                             E->getBase(), E->getBase()->getBeginLoc()});
      return true;
    }
    Found.push_back(
        {CNamedReference::EKind::Function, Method, E, E->getBeginLoc()});
    return true;
  }
  /// The declaration \p E designates as a place: a variable, or a member of
  /// an object (not a pointer to a member, `&C::m`).
  static const ValueDecl *slotOf(const Expr *E) {
    E = E->IgnoreParens();
    // A glvalue seen as const.
    while (const auto *Cast = dyn_cast<ImplicitCastExpr>(E)) {
      if (Cast->getCastKind() != CK_NoOp)
        break;
      E = Cast->getSubExpr()->IgnoreParens();
    }
    if (const auto *Ref = dyn_cast<DeclRefExpr>(E)) {
      const auto *Variable = dyn_cast<VarDecl>(Ref->getDecl());
      // A reference bound to a slot is that slot (a local reference used in
      // a constant initializer is usable in constant expressions).
      if (Variable && Variable->getType()->isReferenceType() &&
          Variable->getInit())
        if (const ValueDecl *Bound = slotOf(Variable->getInit()))
          return Bound;
      return Variable;
    }
    // `*&slot`.
    if (const auto *Deref = dyn_cast<UnaryOperator>(E);
        Deref && Deref->getOpcode() == UO_Deref)
      if (const auto *Address =
              dyn_cast<UnaryOperator>(Deref->getSubExpr()->IgnoreParenImpCasts());
          Address && Address->getOpcode() == UO_AddrOf)
        return slotOf(Address->getSubExpr());
    if (const auto *Member = dyn_cast<MemberExpr>(E))
      return dyn_cast<FieldDecl>(Member->getMemberDecl());
    return nullptr;
  }
  /// A view bound to a reference of type \p Type that isn't to const.
  void boundView(QualType Type, const Expr *Bound) {
    if (!InStatic || !Bound || !Type->isLValueReferenceType() ||
        Type.getNonReferenceType().isConstQualified())
      return;
    if (const ValueDecl *Slot = slotOf(Bound))
      Views.push_back({CNamedReference::EKind::View, Slot, Bound,
                       Bound->getBeginLoc()});
  }
  bool VisitVarDecl(VarDecl *D) {
    if (D->getType()->isReferenceType() && D->getInit())
      boundView(D->getType(), D->getInit());
    return true;
  }
  bool VisitInitListExpr(InitListExpr *E) {
    // A reference member of braces bound to the slot.
    if (!InStatic || !E->isSemanticForm())
      return true;
    if (const auto *Record = E->getType()->getAsRecordDecl()) {
      unsigned i = 0;
      for (const FieldDecl *Field : Record->fields()) {
        if (i >= E->getNumInits())
          break;
        boundView(Field->getType(), E->getInit(i++));
      }
    }
    return true;
  }
  void boundArguments(const FunctionDecl *Callee,
                      llvm::ArrayRef<const Expr *> Arguments) {
    // Given to a function declared DMibDropsAnnotation: the user's explicit
    // word (Assignment 91 item 2).
    if (!InStatic || !Callee || dropsAnnotation(Callee))
      return;
    for (unsigned i = 0; i < Arguments.size() && i < Callee->getNumParams(); ++i)
      boundView(Callee->getParamDecl(i)->getType(), Arguments[i]);
  }
  bool VisitCastExpr(CastExpr *E) {
    // A view made const where it is formed is none, by the const-view
    // condition (CONTRACTS.md §2.5.0, 2026-12-03): the address IMMEDIATELY
    // converted by an implicit conversion to a pointer to const.
    if (!isa<ImplicitCastExpr>(E) || E->getCastKind() != CK_NoOp ||
        !E->getType()->isPointerType() ||
        !E->getType()->getPointeeType().isConstQualified())
      return true;
    if (const auto *Address = dyn_cast<UnaryOperator>(E->getSubExpr());
        Address && Address->getOpcode() == UO_AddrOf)
      MadeConst.insert(Address);
    return true;
  }
  bool VisitUnaryOperator(UnaryOperator *E) {
    if (E->getOpcode() != UO_AddrOf)
      return true;
    // A view of a slot formed in a static initializer (also one of a const
    // reference to it, which a cast can make non-const: only a conversion to
    // a pointer to const where it is formed makes it none, MadeConst).
    if (InStatic)
      if (const ValueDecl *Slot = slotOf(E->getSubExpr()))
        Views.push_back(
            {CNamedReference::EKind::View, Slot, E, E->getBeginLoc()});
    // A pointer to a data member.
    if (const auto *Ref =
            dyn_cast<DeclRefExpr>(E->getSubExpr()->IgnoreParens());
        Ref && isa<FieldDecl, IndirectFieldDecl>(Ref->getDecl())) {
      const ValueDecl *Member = Ref->getDecl();
      if (const auto *Indirect = dyn_cast<IndirectFieldDecl>(Member))
        Member = Indirect->getAnonField();
      Converted.push_back(
          {CNamedReference::EKind::DataMember, Member, E, E->getBeginLoc()});
    }
    return true;
  }

  ASTContext &Context;
  llvm::DenseSet<const Expr *> Excluded;
  std::vector<CNamedReference> Found;
  std::vector<CNamedReference> Converted;
  /// While in the initializer of an object with static storage duration.
  unsigned InStatic = 0;
  std::vector<CNamedReference> Views;
  llvm::DenseSet<const Expr *> MadeConst;
  /// The views given to a template whose body isn't verified (of a type
  /// naming the template through an alias, with no expression: At null).
  std::vector<CNamedReference> Given;
};

} // namespace

void namedReferences(ASTContext &Context, llvm::ArrayRef<CRoot> Roots,
                     llvm::function_ref<void(const CNamedReference &)> Each,
                     CExclusions *Exclusions, CUnitWalks *Walks) {
  CNamingVisitor Visitor(Context);
  Visitor.Exclusions = Exclusions;
  const bool bSecond = Walks && Walks->bNamed;
  if (!bSecond)
    Visitor.TraverseAST(Context);
  // A lambda's body is code wherever the lambda is written (CONTRACTS.md
  // §2.5.0 after the ninth audit): of each lambda's call operator the root
  // finder found that the traversal didn't enter, its body.
  auto Enter = [&](const FunctionDecl *Operator) {
    if (!Visitor.Entered.contains(Operator))
      Visitor.TraverseStmt(const_cast<Stmt *>(Operator->getBody()));
  };
  if (bSecond)
    llvm::for_each(Walks->NotNamed, Enter);
  else
    for (const CRoot &Root : Roots)
      if (Root.Kind == ERootKind::Lambda && Root.Function)
        Enter(Root.Function);
  if (Walks && Walks->Roots && !bSecond) {
    Walks->bNamed = true;
    for (const CRoot &Root : *Walks->Roots)
      if (Root.Kind == ERootKind::Lambda && Root.Function &&
          !Visitor.Entered.contains(Root.Function))
        Walks->NotNamed.push_back(Root.Function);
  }
  const SourceManager &SM = Context.getSourceManager();
  auto Wanted = [&](const CNamedReference &Reference) {
    if (!Reference.At || !Reference.Named || Reference.Location.isInvalid())
      return !Visitor.notNamed(EExclusion::NoLocation, Reference.Location);
    if (SM.isInSystemHeader(SM.getExpansionLoc(Reference.Location)))
      return !Visitor.notNamed(EExclusion::SystemHeaderCode,
                               Reference.Location);
    return true;
  };
  for (const CNamedReference &Reference : Visitor.Found)
    if (!Visitor.Excluded.contains(static_cast<const Expr *>(Reference.At)) &&
        Wanted(Reference))
      Each(Reference);
  for (const CNamedReference &Reference : Visitor.Converted)
    if (Wanted(Reference))
      Each(Reference);
  for (const CNamedReference &Reference : Visitor.Views)
    if (!Visitor.MadeConst.contains(static_cast<const Expr *>(Reference.At)) &&
        Wanted(Reference))
      Each(Reference);
  for (const CNamedReference &Reference : Visitor.Given)
    if (Reference.Location.isInvalid())
      Visitor.notNamed(EExclusion::NoLocation, Reference.Location);
    else if (SM.isInSystemHeader(SM.getExpansionLoc(Reference.Location)))
      Visitor.notNamed(EExclusion::SystemHeaderCode, Reference.Location);
    else
      Each(Reference);
}

namespace {

/// The traversal of declaresAnnotated.
class CAnnotatedVisitor : public TCVisitOnce<CAnnotatedVisitor> {
public:
  CAnnotatedVisitor(llvm::function_ref<bool(const Decl *)> Wanted,
                    bool bConstMembers)
      : Wanted(Wanted), bConstMembers(bConstMembers) {}
  // A lambda's call operator and its parameters are in its class, which only
  // implicit code reaches.
  bool shouldVisitImplicitCode() const { return true; }
  // Each statement and type once: with implicit code a nested `co_await` is
  // reached through every part that shares it (exponential), and types share
  // their parts (as rootsOf and namedReferences).
  bool shouldWalkTypesOfTypeLocs() const { return false; }
  llvm::DenseSet<const Stmt *> SeenStmts;
  llvm::DenseSet<const Type *> SeenTypes;
  bool TraverseStmt(Stmt *S, DataRecursionQueue *Queue = nullptr) {
    if (S && !SeenStmts.insert(S).second)
      return true;
    return RecursiveASTVisitor<CAnnotatedVisitor>::TraverseStmt(S, Queue);
  }
  bool TraverseType(QualType Type, bool TraverseQualifier = true) {
    if (!Type.isNull() && !SeenTypes.insert(Type.getTypePtr()).second)
      return true;
    return RecursiveASTVisitor<CAnnotatedVisitor>::TraverseType(
        Type, TraverseQualifier);
  }
  bool VisitDecl(Decl *D) {
    // A const member carries the language's annotation (CONTRACTS.md §2.1).
    if (const auto *Field = dyn_cast<FieldDecl>(D);
        bConstMembers && Field && Field->getType().isConstQualified() &&
        Wanted(D)) {
      bFound = true;
      return false;
    }
    for (const auto *Annotation : D->specific_attrs<AnnotateAttr>()) {
      if (!Annotation->getAnnotation().starts_with("malterlib-"))
        continue;
      if (Wanted(D)) {
        bFound = true;
        return false;
      }
    }
    return true;
  }
  llvm::function_ref<bool(const Decl *)> Wanted;
  bool bConstMembers = false;
  bool bFound = false;
};

} // namespace

bool declaresAnnotated(ASTContext &Context,
                       llvm::function_ref<bool(const Decl *)> Wanted,
                       llvm::function_ref<bool(EAnnotation)> OfHeader,
                       bool bConstMembers) {
  CAnnotatedVisitor Visitor(Wanted, bConstMembers);
  Visitor.TraverseAST(Context);
  if (Visitor.bFound)
    return true;
  // Also those the traversal scope leaves out, a precompiled header's: an
  // annotated declaration is a fact wherever it is declared. The header tells
  // which rules its declarations are of, or else each is read.
  bool bFound = false;
  if (const std::optional<uint64_t> Rules =
          headerRules(Context, bConstMembers)) {
    if (!OfHeader)
      return *Rules & HeaderRuleAny;
    forEachAnnotation([&](EAnnotation Annotation) {
      if (!bFound &&
          (*Rules & (uint64_t(1) << static_cast<unsigned>(Annotation))))
        bFound = OfHeader(Annotation);
    });
    return bFound;
  }
  eachAnnotatedOutsideScope(Context, bConstMembers, [&](const Decl *D) {
    bFound = Wanted(D);
    return !bFound;
  });
  return bFound;
}

} // namespace clang::tidy::malterlib::flow
