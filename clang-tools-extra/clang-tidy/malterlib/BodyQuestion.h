//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// The one question of a function's body: what of a subject can be read after
// it, and by which way. A declaration that says something of what a body does
// with what it is given asks it with its subject and the ways it allows; the
// answer is the flow engine's (CVerification::judgeKept).
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_BODYQUESTION_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_BODYQUESTION_H

#include "clang/AST/Decl.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringRef.h"

namespace clang::tidy::malterlib::flow {

/// A way by which something leaves a body.
enum class EBodyWay : uint8_t {
  /// The function's result.
  Result,
  /// Held by the object that is the function's result.
  ResultObject,
  /// Given to a parameter of a function that is called.
  Parameter,
  /// Stored in the object the function is called on.
  ThisObject,
  /// Stored in any other object: what a parameter refers or points to, one that
  /// is reached through a pointer, a closure that leaves.
  OtherObject,
  /// Stored in a variable with static storage duration.
  Static,
  /// Thrown.
  Thrown,
  /// Held by a local of the body that can be read after the subject ends.
  Frame,
  /// It went somewhere that isn't followed. Not produced yet: that is silent.
  Untold,
};

/// Whether the parameter \p iParameter of \p Function is declared with the
/// annotation \p Word, on its first declaration or on a function it overrides.
bool parameterWord(const FunctionDecl *Function, unsigned iParameter,
                   llvm::StringRef Word);

/// What a question is about.
struct CBodySubject {
  enum class EWhat : uint8_t {
    /// What a parameter refers or points to.
    Parameter,
    /// The object the function is called on.
    Object,
    /// A member of it.
    Member,
    /// What its members point to.
    BehindMembers,
  };
  /// Only Parameter is answered yet.
  EWhat What = EWhat::Parameter;
  /// The parameter or the member.
  const ValueDecl *Of = nullptr;
  /// Whether it is about the subject itself, or a part it holds by value: its
  /// address.
  bool bAddress = true;
  /// Whether it is about what the subject holds. Not answered yet.
  bool bContent = false;
};

/// The ways that are allowed.
struct CAllowedWays {
  llvm::SmallVector<EBodyWay, 2> Ways;
  /// The annotations of the parameters it may be given to.
  llvm::SmallVector<llvm::StringRef, 2> ParameterWords;
  /// The parameters whose object, the one they refer or point to, may hold it.
  llvm::SmallVector<const ParmVarDecl *, 1> Into;

  bool allows(EBodyWay Way, const NamedDecl *To) const;
};

struct CBodyQuestion {
  CBodySubject Subject;
  CAllowedWays Allowed;
};

/// One place where a subject leaves by a way that isn't allowed.
struct CLeaving {
  EBodyWay Way = EBodyWay::Untold;
  /// What it is given to, or stored in: a parameter, a variable, a member. Null
  /// where no declaration names it.
  const NamedDecl *To = nullptr;
  /// The local that holds it (Frame).
  const VarDecl *Through = nullptr;
};

/// The question of a parameter by reference or pointer to const that isn't
/// declared `DMibKeepsArgument`, asked of the body of \p Function: it can leave by
/// the result only, where that is declared.
CBodyQuestion constParameterQuestion(const FunctionDecl *Function,
                                     const ParmVarDecl *Parameter);

} // namespace clang::tidy::malterlib::flow

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_BODYQUESTION_H
