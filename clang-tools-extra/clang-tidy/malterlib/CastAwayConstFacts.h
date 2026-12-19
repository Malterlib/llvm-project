//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_CASTAWAYCONSTFACTS_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_CASTAWAYCONSTFACTS_H

#include "clang/AST/ASTContext.h"
#include "clang/AST/Decl.h"
#include "clang/AST/Expr.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringMap.h"
#include <optional>
#include <string>
#include <vector>

namespace clang::tidy::malterlib {

class MalterlibCheck;

/// The configuration of malterlib-cast-away-const, as the check reads it:
/// whether it runs (its option `Enabled` set and the check named among the
/// run's checks), and its option lists (the built-in names edited by the
/// options file and the configuration).
struct CCastAwayConstOptions {
  bool bEnabled = false;
  std::string CastsAwayConstFunctions;
  std::string ReadOnlyDeclarations;
  std::string MemoryCopyFunctions;
  std::string BitCastFunctions;
  std::string AddressResultFunctions;
};

/// The configuration of malterlib-cast-away-const read through \p Check,
/// that check itself or another that asks its facts (the flow engine of the
/// annotation checks), whether or not malterlib-cast-away-const runs.
CCastAwayConstOptions castAwayConstOptions(MalterlibCheck &Check);
/// The configuration with the built-in lists alone (the check off): what a
/// run that reads no configuration of the check asks with.
CCastAwayConstOptions castAwayConstBuiltInOptions();

/// What malterlib-cast-away-const knows of declarations in one translation
/// unit: its option lists and what it has worked out of each declaration.
/// The check judges with it, and the flow engine's lowering asks the same
/// facts of it (castAwayConstCredited, castHelperParameter,
/// castAwayConstTrace), whether or not the check runs.
struct CCastAwayConstFacts {
  /// A function and which of its parameters an option list names, by
  /// `Name` (every parameter) or `Name:Index`, or a field by `Class::Name`.
  struct CListedEntry {
    std::string Name;
    int Index = -1;
  };

  explicit CCastAwayConstFacts(CCastAwayConstOptions Options);
  CCastAwayConstFacts(const CCastAwayConstFacts &) = delete;
  CCastAwayConstFacts &operator=(const CCastAwayConstFacts &) = delete;

  /// Forgets what was worked out (a new translation unit).
  void clear();

  CCastAwayConstOptions Options;
  /// The parameter lists of CastsAwayConstFunctions, ReadOnlyDeclarations.
  std::vector<CListedEntry> CastsAwayConstFunctions;
  std::vector<CListedEntry> ReadOnlyDeclarations;
  /// The copy functions (memcpy...) and the bit casts (std::bit_cast...).
  std::vector<llvm::StringRef> MemoryCopyFunctions;
  std::vector<llvm::StringRef> BitCastFunctions;
  /// The external functions whose integer result holds an address
  /// (AddressResultFunctions): the result counterpart of
  /// CastsAwayConstFunctions, credited as an integer declared
  /// DMibCastsAwayConst.
  std::vector<llvm::StringRef> AddressResultFunctions;

  /// Per translation unit, what the declarations tell, asked for every call:
  /// whether a declaration is declared so and credited; which parameters of
  /// a function are sites at a call; a cast helper's parameter.
  llvm::DenseMap<const Decl *, bool> CreditedCache;
  llvm::DenseMap<std::pair<const Decl *, unsigned>, bool> ParameterCache;
  llvm::DenseMap<const Decl *, int> HelperCache;
  llvm::DenseMap<const Decl *, bool> AnnotatedCache;
  /// Of each body, its locals written after their initializer.
  llvm::DenseMap<const Decl *, llvm::DenseSet<const VarDecl *>> WrittenCache;
  /// Of each body, whether it makes an integer narrower than a pointer from
  /// a pointer, or from an integer that may hold one (decision 3c without
  /// store tracking, after the third audit).
  llvm::DenseMap<const Decl *, bool> NarrowsCache;
  /// The record each option entry's qualifier names, through typedefs and
  /// aliases, in this translation unit (null for none).
  llvm::StringMap<const RecordDecl *> EntryRecords;
};

/// Whether \p D is declared DMibCastsAwayConst and credited: stated where it
/// counts, and not a misuse (PROPOSAL §2.1).
bool castAwayConstCredited(const Decl *D, CCastAwayConstFacts &Facts,
                           ASTContext &Context);

/// Of a cast helper \p Function (a parameter declared DMibReturnsPart()
/// whose type, without the const of what it designates, is its result type,
/// like `fg_RemoveQualifiers`), the index of that parameter.
std::optional<unsigned> castHelperParameter(const FunctionDecl *Function,
                                            CCastAwayConstFacts &Facts,
                                            ASTContext &Context);

/// What the operand of a cast that takes const away is traced back to by
/// the check's peeling (PROPOSAL §2.2, "Peeling", with the decisions of
/// CONTRACTS.md §2.12): the declarations whose own object it designates or
/// points to, and whether some way it can be made traces to none (a call's
/// result, a value of a struct member, a capture...). `this`, a null
/// pointer and an integer narrower than a pointer trace to no declaration
/// and are not untraced.
struct CCastAwayConstTrace {
  llvm::SmallVector<const ValueDecl *, 2> Declarations;
  /// Some way traces to no declaration, and the check reports the cast.
  bool bUntraced = false;
  /// Some way traces to no declaration that the check justifies as a place
  /// the function holds without const (a non-const reference a call gives):
  /// the check doesn't report the cast.
  bool bUntracedPlace = false;
};

/// The trace of \p Operand (a glvalue: the object it designates; a pointer:
/// what it points to; an integer: what the pointer it is made from points
/// to), written in the body \p Body (a function, a lambda's call operator, a
/// block; null outside one).
CCastAwayConstTrace castAwayConstTrace(const Expr *Operand, const Decl *Body,
                                       CCastAwayConstFacts &Facts,
                                       ASTContext &Context);

/// Whether the peeling of castAwayConstTrace follows the local \p Local, named
/// in its own body, to what its initializer designates or points to: a
/// reference bound once, a pointer local declared const or never written
/// after its initializer (PROPOSAL §2.2), not one declared DMibCastsAwayConst,
/// nor an init capture. The flow engine's lowering asks it of each local so
/// that a view held in such a local is followed as the trace follows it
/// (CONTRACTS.md §2.2 A5).
bool castAwayConstPeelsLocal(const VarDecl *Local, CCastAwayConstFacts &Facts,
                             ASTContext &Context);

} // namespace clang::tidy::malterlib

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_CASTAWAYCONSTFACTS_H
