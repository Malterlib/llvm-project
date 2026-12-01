//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "FlowContracts.h"
#include "ActorAnnotations.h"
#include "CoroutineUtils.h"
#include "AnnotationVerifier.h"
#include "TypeSummary.h"
#include "clang/AST/Attr.h"
#include "clang/AST/DeclCXX.h"
#include "clang/Basic/Builtins.h"

namespace clang::tidy::malterlib::flow {

CContractResolver::~CContractResolver() = default;

bool CDefaultContracts::resultMayRefer(QualType Result, QualType Given) const {
  if (Result.isNull() || Given.isNull())
    return true;
  if (Result->isVoidType())
    return false;
  if (!Types) {
    const QualType Type = Result.getNonReferenceType().getCanonicalType();
    if (Result->isReferenceType())
      return true;
    return !(Type->isArithmeticType() || Type->isEnumeralType() ||
             Type->isNullPtrType());
  }
  // What the argument gives: of a pointer or a reference what it points to,
  // of a value what it holds; the result (a reference is a view of what it
  // refers to) can refer to it when it can hold it (CONTRACTS.md §3.4).
  const QualType Gives =
      Given->isReferenceType() || Given->isAnyPointerType()
          ? Given->getPointeeType()
          : Given;
  if (Gives.isNull())
    return true;
  // A polymorphic class that isn't final can be of a derived class that
  // holds anything (S8b, T4).
  if (const auto *Class = Gives->getAsCXXRecordDecl();
      Class && Class->hasDefinition() &&
      Class->getDefinition()->isPolymorphic() &&
      !Class->getDefinition()->hasAttr<FinalAttr>())
    return Result->isReferenceType() || Result->isAnyPointerType() ||
           Types->canRefer(Result);
  if (Result->isReferenceType() || Result->isAnyPointerType()) {
    const QualType Pointee = Result->getPointeeType();
    return Pointee->isVoidType() || Types->relatedTo(Pointee, Gives) ||
           Types->canHold(Pointee, Gives) || Types->canHold(Gives, Pointee) ||
           Types->canHold(Result, Gives);
  }
  return Types->canHold(Result, Gives);
}

/// Whether a const view of \p Type can still change it: a class with a
/// `mutable` member, at any depth of its by-value members and bases.
static bool hasMutableParts(QualType Type) {
  const auto *Class = Type.isNull() ? nullptr : Type->getAsCXXRecordDecl();
  return Class && Class->hasDefinition() &&
         Class->getDefinition()->hasMutableFields();
}

/// What a parameter of type \p Type does with its argument.
static ETransfer transferOf(QualType Type) {
  if (Type.isNull())
    return ETransfer::Escape;
  if (const auto *Reference = Type->getAs<ReferenceType>()) {
    const QualType Pointee = Reference->getPointeeType();
    if ((Pointee.isConstQualified() && !hasMutableParts(Pointee)) ||
        Pointee->isFunctionType())
      return ETransfer::Read;
    return Type->isRValueReferenceType() ? ETransfer::Move : ETransfer::Mutate;
  }
  if (Type->isAnyPointerType() || Type->isBlockPointerType()) {
    const QualType Pointee = Type->getPointeeType();
    if (Pointee.isNull() ||
        (Pointee.isConstQualified() && !hasMutableParts(Pointee)) ||
        Pointee->isFunctionType())
      return ETransfer::Read;
    return ETransfer::Mutate;
  }
  return ETransfer::Copy;
}

/// Whether \p Callee is one of the language's own that give their argument:
/// the standard moves and forwards as clang knows them, `addressof`, or a
/// free function of the MoveFunctions or ForwardFunctions options.
static bool givesItsArgument(const FunctionDecl *Callee) {
  switch (Callee->getBuiltinID()) {
  case Builtin::BImove:
  case Builtin::BIforward:
  case Builtin::BImove_if_noexcept:
  case Builtin::BIforward_like:
  case Builtin::BIas_const:
  case Builtin::BIaddressof:
  case Builtin::BI__addressof:
  case Builtin::BI__builtin_addressof:
    return true;
  default:
    break;
  }
  return Callee->getNumParams() == 1 && isListedMoveOrForward(Callee);
}

CCallContract CDefaultContracts::contractOf(const FunctionDecl *Callee,
                                            unsigned nOperands,
                                            ECallForm Form) const {
  CCallContract Contract;
  if (!Callee) {
    Contract.Arguments.resize(nOperands);
    return Contract;
  }
  Contract.bResolved = true;
  const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
  QualType ResultType = Callee->getReturnType();
  if (Form == ECallForm::Construct && Method)
    ResultType = Method->getASTContext().getCanonicalTagType(Method->getParent());
  unsigned iOperand = 0;
  // The object: of a destructor what it ends, of a member function that
  // isn't const what it may change.
  if (Form == ECallForm::Destroy ||
      (Form == ECallForm::Call && Method &&
       Method->isImplicitObjectMemberFunction() && nOperands > 0)) {
    CArgumentContract Object;
    if (Form == ECallForm::Destroy)
      Object.Transfer = ETransfer::Mutate;
    else if (Method->getRefQualifier() == RQ_RValue &&
             !Method->getMethodQualifiers().hasConst())
      Object.Transfer = ETransfer::Move;
    else
      Object.Transfer =
          Method->getMethodQualifiers().hasConst() &&
                  !hasMutableParts(Method->getFunctionObjectParameterType())
              ? ETransfer::Read
              : ETransfer::Mutate;
    Object.bResultMayRefer =
        Form != ECallForm::Destroy &&
        resultMayRefer(ResultType, Method->getFunctionObjectParameterType());
    Contract.Arguments.push_back(Object);
    ++iOperand;
  }
  for (unsigned iParameter = 0; iOperand < nOperands;
       ++iOperand, ++iParameter) {
    CArgumentContract Argument;
    if (iParameter < Callee->getNumParams()) {
      const QualType Type = Callee->getParamDecl(iParameter)->getType();
      Argument.Transfer = transferOf(Type);
      Argument.bResultMayRefer = resultMayRefer(ResultType, Type);
    }
    // An argument with no parameter (C variadic) leaves: no declaration
    // tells what is done with it.
    Contract.Arguments.push_back(Argument);
  }
  if (Form == ECallForm::Call && nOperands == 1 && givesItsArgument(Callee)) {
    Contract.Result = EResult::Argument;
    Contract.ResultArgument = 0;
    Contract.Arguments[0].Transfer = ETransfer::Read;
  }
  // What may be kept beyond the call: an argument that leaves, one the
  // result (or the object made) or the object called on can hold; every
  // argument of an asynchronous callee or of one declared to keep a function;
  // one declared kept.
  const bool bKeepsAll = returnsMalterlibFuture(Callee) ||
                         keepsGivenFunction(Callee) ||
                         keepsGivenFunctionByClass(Callee);
  const bool bObject = Form == ECallForm::Call && Method &&
                       Method->isImplicitObjectMemberFunction() &&
                       nOperands > 0;
  const bool bObjectChanges =
      bObject && Contract.Arguments[0].Transfer != ETransfer::Read;
  for (unsigned i = 0; i < Contract.Arguments.size(); ++i) {
    CArgumentContract &Argument = Contract.Arguments[i];
    const unsigned iParameter = i - (bObject ? 1 : 0);
    const bool bParameter = !(bObject && i == 0);
    bool bHeldByObject = false;
    if (bParameter && bObjectChanges && iParameter < Callee->getNumParams())
      bHeldByObject = resultMayRefer(
          Method->getFunctionObjectParameterType(),
          Callee->getParamDecl(iParameter)->getType());
    // A closure called keeps itself only when the call is asynchronous (what
    // its result refers to is what it captured, not the closure).
    if (!bParameter && Method->getParent()->isLambda() &&
        Method->getOverloadedOperator() == OO_Call) {
      Argument.bMayKeep = bKeepsAll;
      continue;
    }
    Argument.bMayKeep =
        Argument.Transfer == ETransfer::Escape || Argument.bResultMayRefer ||
        bHeldByObject || bKeepsAll ||
        (bParameter && iParameter < Callee->getNumParams() &&
         keepsArgument(Callee, iParameter));
  }
  return Contract;
}

bool CDefaultContracts::resultMayReferTo(const FunctionDecl *Callee,
                                         ECallForm Form,
                                         QualType Object) const {
  if (!Callee || Object.isNull())
    return true;
  QualType ResultType = Callee->getReturnType();
  if (const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
      Form == ECallForm::Construct && Method)
    ResultType =
        Method->getASTContext().getCanonicalTagType(Method->getParent());
  if (Form == ECallForm::Destroy)
    return false;
  // As if it were given a pointer to the object.
  return resultMayRefer(ResultType,
                        Callee->getASTContext().getPointerType(Object));
}

} // namespace clang::tidy::malterlib::flow
