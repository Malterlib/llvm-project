//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "BodyQuestion.h"
#include "ActorAnnotations.h"
#include "FlowRules.h"

namespace clang::tidy::malterlib::flow {

bool parameterWord(const FunctionDecl *Function, unsigned iParameter,
                   llvm::StringRef Word) {
  if (!Function || iParameter >= Function->getNumParams())
    return false;
  if (firstDeclarationParameterFact(Function, iParameter, Word))
    return true;
  const auto *Method = dyn_cast<CXXMethodDecl>(Function);
  return Method && llvm::any_of(Method->overridden_methods(),
                                [&](const CXXMethodDecl *Each) {
                                  return parameterWord(Each, iParameter, Word);
                                });
}

bool CAllowedWays::allows(EBodyWay Way, const NamedDecl *To) const {
  if (llvm::is_contained(Ways, Way))
    return true;
  const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(To);
  if (!Parameter)
    return false;
  if (Way == EBodyWay::OtherObject)
    return llvm::is_contained(Into, Parameter);
  const auto *Function = dyn_cast<FunctionDecl>(Parameter->getDeclContext());
  return Way == EBodyWay::Parameter && Function &&
         llvm::any_of(ParameterWords, [&](llvm::StringRef Word) {
           return parameterWord(Function, Parameter->getFunctionScopeIndex(),
                                Word);
         });
}

CBodyQuestion constParameterQuestion(const FunctionDecl *Function,
                                     const ParmVarDecl *Parameter) {
  CBodyQuestion Question;
  Question.Subject.Of = Parameter;
  // (What a parameter declared DMibStaticStorage designates has static storage
  // and never ends: wherever it is kept, or returned, it is no lifetime
  // question. Of an array of pointers declared so, that is what its elements
  // point to, not the array.)
  if (staticStorageOfDeclaration(Parameter))
    Question.Allowed.Ways = {EBodyWay::Result,     EBodyWay::ResultObject,
                             EBodyWay::Parameter,
                             EBodyWay::ThisObject, EBodyWay::OtherObject,
                             EBodyWay::Static,     EBodyWay::Thrown};
  else if (returnedAsDeclared(Function, Parameter))
    Question.Allowed.Ways = {EBodyWay::Result, EBodyWay::ResultObject};
  return Question;
}

bool constObjectSubject(const FunctionDecl *Function) {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Function);
  if (!Method || !Method->isUserProvided() || Method->isDeleted() ||
      Method->getParent()->isLambda())
    return false;
  if (Method->isExplicitObjectMemberFunction())
    return Method->getNumParams() &&
           carries(Method->getParamDecl(0), EAnnotation::KeepsArgument);
  return Method->isImplicitObjectMemberFunction() && Method->isConst();
}

CBodyQuestion objectQuestion(const CXXMethodDecl *Method) {
  CBodyQuestion Question;
  Question.Subject.What = CBodySubject::EWhat::Object;
  const bool bExplicit =
      Method->isExplicitObjectMemberFunction() && Method->getNumParams();
  Question.Subject.Of =
      bExplicit ? static_cast<const ValueDecl *>(Method->getParamDecl(0))
                : Method;
  Question.Allowed.Ways = {EBodyWay::ThisObject};
  if (bExplicit ? resultDesignatesParameter(Method, 0)
                : resultDesignatesObject(Method))
    Question.Allowed.Ways.append({EBodyWay::Result, EBodyWay::ResultObject});
  return Question;
}

CBodyQuestion onlyComparedQuestion(const FunctionDecl *Function,
                                   unsigned iParameter) {
  CBodyQuestion Question;
  Question.Subject.Of = Function->getParamDecl(iParameter);
  Question.Allowed.ParameterWords = {AnnotationOnlyCompared};
  Question.Allowed.bToGivenFunction = true;
  if (resultDesignatesParameter(Function, iParameter))
    Question.Allowed.Ways = {EBodyWay::Result, EBodyWay::ResultObject};
  return Question;
}

CBodyQuestion comparerQuestion(const FunctionDecl *Function,
                               unsigned iParameter) {
  CBodyQuestion Question = onlyComparedQuestion(Function, iParameter);
  Question.Allowed.Ways = {EBodyWay::Result, EBodyWay::ResultObject};
  return Question;
}

CBodyQuestion linkedBesideQuestion(const FunctionDecl *Function,
                                   unsigned iParameter) {
  CBodyQuestion Question;
  const ParmVarDecl *Parameter = Function->getParamDecl(iParameter);
  Question.Subject.Of = Parameter;
  Question.Allowed.ParameterWords = {AnnotationLinkedBeside,
                                     AnnotationOnlyCompared};
  if (resultDesignatesParameter(Function, iParameter))
    Question.Allowed.Ways = {EBodyWay::Result, EBodyWay::ResultObject};
  for (unsigned i = 0; i < Function->getNumParams(); ++i)
    if (i == iParameter || unlinksEntryParameter(Function, i))
      Question.Allowed.Into.push_back(Function->getParamDecl(i));
  const auto *Method = dyn_cast<CXXMethodDecl>(Function);
  const CXXRecordDecl *Link = Parameter->getType()->getPointeeCXXRecordDecl();
  if (Method && Link &&
      declaresSameEntity(Method->getParent(), Link))
    Question.Allowed.Ways.push_back(EBodyWay::ThisObject);
  return Question;
}

} // namespace clang::tidy::malterlib::flow
