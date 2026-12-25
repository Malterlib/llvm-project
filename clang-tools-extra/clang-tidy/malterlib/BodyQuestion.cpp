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
#include "clang/AST/DeclCXX.h"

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
    Question.Allowed.Ways = {EBodyWay::Result};
  return Question;
}

} // namespace clang::tidy::malterlib::flow
