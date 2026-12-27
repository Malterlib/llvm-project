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
#include "llvm/ADT/STLFunctionalExtras.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringRef.h"
#include <optional>

namespace clang::tidy::malterlib::flow {
struct CFunctionIR;
class CTypeSummary;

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
  /// It went somewhere that isn't followed. Only what is asked of a content
  /// (CBodySubject::bContent) says so; else that is silent.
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
    /// What a closure captures: each capture and what it refers to.
    Captures,
  };
  /// Parameter and Object are answered, and Captures as content.
  EWhat What = EWhat::Parameter;
  /// The parameter or the member; of Object, the member function.
  const ValueDecl *Of = nullptr;
  /// Whether it is about the subject itself, or a part it holds by value: its
  /// address.
  bool bAddress = true;
  /// Whether it is about what the subject holds too, wherever that is put. This
  /// is answered the other way round (contentLeaves): each instruction of the
  /// body is shown to hand nothing of it on, or it leaves there. Of Captures, of
  /// Object and of a Parameter that is copied into the result.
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
  /// What it is given to, or stored in: a parameter, the member function that is
  /// called on it, a variable, a member. Null where no declaration names it.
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

/// The question of what a closure captures, asked of its call operator
/// \p Operator: nothing that can refer to anything goes out of the body, whether
/// it is made of a capture or not, and no capture that can refer is given another
/// value.
CBodyQuestion capturesQuestion(const CXXMethodDecl *Operator);
/// The question of a member function \p Method of a class that is declared
/// `DMibKeepsContentWithin`: what the object holds, and an address of it or of a
/// part of it, is put only into the object; of a constructor or an assignment
/// also what it is given.
CBodyQuestion contentWithinQuestion(const CXXMethodDecl *Method);
/// The question of the parameter \p iParameter of \p Function that is declared
/// `DMibResultHoldsCopyOfArgument` where the result keeps its content within
/// itself: the argument is put only into the result.
CBodyQuestion contentIntoResultQuestion(const FunctionDecl *Function,
                                        unsigned iParameter);
/// THE answer to such a \p Question (CBodySubject::bContent) of the body \p IR:
/// every instruction by which something of the content leaves, or isn't shown to
/// stay. Each kind of instruction is named; what isn't harmless by its kind and its
/// operands leaves.
void contentLeaves(const CFunctionIR &IR, const CBodyQuestion &Question,
                   ASTContext &Context, CTypeSummary *Types,
                   llvm::SmallVectorImpl<CLeaving> &Out);

/// Whether every base and every member of an object of \p Class is of a class
/// for which \p OfContent is true, or of one that is declared both
/// `DMibKeepsContentWithin` and `DMibEndRunsContent`, or of one without any
/// function or friend function written in it, and of the latter two the same is
/// true; or is of no class and can refer to nothing. What any other class does
/// with what is put into an object of it is declared nowhere, and a function of
/// a base or of a member has the object around it by a cast.
bool holdsOnlyWithin(const CXXRecordDecl *Class,
                     llvm::function_ref<bool(const CXXRecordDecl *)> OfContent,
                     ASTContext &Context);

/// Of a class that is declared `DMibEndRunsContent`: whether the member \p Field
/// has to be run by its destructor. None where that can't be told: it can hold
/// something else than a callable.
std::optional<bool> runAtEnd(const FieldDecl *Field, ASTContext &Context);
/// Whether a way through the body \p IR of a destructor leaves it without running
/// the member \p Field of its object, other than one on which the member tells
/// that it is null, or a member declared `DMibTellsContentHeld` that the object
/// holds nothing any more, as they were when the destructor began.
bool endsWithoutRunning(const CFunctionIR &IR, const FieldDecl *Field,
                        ASTContext &Context);
/// What a member function does with a member declared `DMibTellsContentHeld`.
struct CTelling {
  /// A way through it puts what it is given into the object and leaves without the
  /// member saying so.
  bool bPutUntold = false;
  /// A way through it lets the member say so and puts nothing into the object.
  bool bToldEmpty = false;
};
/// That of \p Flag in the body \p IR of a member function.
CTelling tellingOf(const CFunctionIR &IR, const FieldDecl *Flag,
                   ASTContext &Context, CTypeSummary *Types);

} // namespace clang::tidy::malterlib::flow

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_BODYQUESTION_H
