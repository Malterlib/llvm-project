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

#include "clang/AST/DeclCXX.h"
#include "llvm/ADT/ArrayRef.h"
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
  /// Only Parameter and Object are answered yet.
  EWhat What = EWhat::Parameter;
  /// The parameter or the member; of Object, the member function.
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
  /// Whether it may be given to what the function is itself given to run in
  /// place, and what that gives be returned.
  bool bToGivenFunction = false;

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
  /// The subject, and where it leaves (null: at Anchor).
  const ValueDecl *Of = nullptr;
  const Stmt *At = nullptr;
  SourceLocation Anchor;
};

/// What is asked of one body, and the answers.
struct CBodyQuestions {
  llvm::ArrayRef<CBodyQuestion> Questions;
  llvm::SmallVectorImpl<CLeaving> &Out;
};

/// The question of a parameter by reference or pointer to const that isn't
/// declared `DMibKeepsArgument`, asked of the body of \p Function: it can leave by
/// the result only, where that is declared.
CBodyQuestion constParameterQuestion(const FunctionDecl *Function,
                                     const ParmVarDecl *Parameter);

/// Whether the object of \p Function is asked about as a parameter to const is
/// (constParameterQuestion): a const member function with a body of its own, not a
/// closure's; one with an explicit object parameter where that is to const and isn't
/// declared `DMibKeepsArgument`.
bool constObjectSubject(const FunctionDecl *Function);
/// The question of the object that the member function \p Method is called on:
/// what a parameter to const is asked, whether \p Method is const or declares it
/// of its object. An address of it, or of a part of it, can leave by the result
/// only, where that is declared; the object can hold its own. (Of an explicit
/// object parameter, that parameter is what it is about: Subject.Of.)
CBodyQuestion objectQuestion(const CXXMethodDecl *Method);

/// The question of the parameter \p iParameter of \p Function, a definition,
/// that is declared `DMibOnlyCompared`: no address of what it designates leaves
/// but by the result where that is declared, and it is given only to parameters
/// declared so, to const, or to what the function is given to run in place.
CBodyQuestion onlyComparedQuestion(const FunctionDecl *Function,
                                   unsigned iParameter);
/// The same of a parameter of \p Function, by which a container compares. What
/// it returns can be a part of what it is given, a key: the container's function
/// that calls it has that.
CBodyQuestion comparerQuestion(const FunctionDecl *Function,
                               unsigned iParameter);
/// The question of one declared `DMibLinkedBeside`: an address of it is kept
/// only in what a parameter declared `DMibUnlinksEntry` designates, the entry
/// that is linked, in itself, or, in a function of the link's own class, in the
/// link that it is called on. It is given only to parameters declared so or
/// `DMibOnlyCompared`, or to const.
CBodyQuestion linkedBesideQuestion(const FunctionDecl *Function,
                                   unsigned iParameter);

} // namespace clang::tidy::malterlib::flow

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_BODYQUESTION_H
