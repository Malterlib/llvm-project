//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_CASTAWAYCONSTCHECK_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_CASTAWAYCONSTCHECK_H

#include "MalterlibCheck.h"
#include "NamingUtils.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/StringMap.h"
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace clang::tidy::malterlib {

/// Finds where const is taken away from what a declaration doesn't allow it
/// to be taken from (DMibCastsAwayConst): a cast that takes it away, a call
/// of a cast helper, a pointer made from an integer, a bit cast or a typed
/// copy of the bytes of a pointer to const into a pointer to non-const, a
/// pointer to const given to C variable arguments, a union of a pointer to
/// const with another member, and what is given to a parameter, or the
/// object of a const member function, declared to allow it. Decided on one
/// body's syntax tree against declarations, never a callee's body, by one
/// visitor over every node, each classified once (CastAwayConstClassifier).
///
/// For the user-facing documentation see:
/// https://clang.llvm.org/extra/clang-tidy/checks/malterlib/cast-away-const.html
class CastAwayConstCheck : public MalterlibCheck {
public:
  CastAwayConstCheck(StringRef Name, ClangTidyContext *Context);
  void storeCheckOptions(ClangTidyOptions::OptionMap &Opts) override;
  void registerMatchers(ast_matchers::MatchFinder *Finder) override;
  void check(const ast_matchers::MatchFinder::MatchResult &Result) override;
  void onStartOfTranslationUnit() override;
  std::optional<TraversalKind> getCheckTraversalKind() const override {
    return TK_AsIs;
  }

  /// A function and which of its parameters an option list names, by
  /// `Name` (every parameter) or `Name:Index`, or a field by `Class::Name`.
  struct CListedEntry {
    std::string Name;
    int Index = -1;
  };

private:
  /// Whether \p Text at \p Loc was reported in this translation unit: a
  /// template's instantiations report once at the written location.
  bool firstReport(SourceLocation Loc, const std::string &Text);
  /// Reports \p Text at \p Loc once (firstReport).
  void report(SourceLocation Loc, const std::string &Text,
              const SourceManager &SM, SourceLocation Note = {});

  /// The innermost declaration the visitor is in, whose instantiation the
  /// reports note (the match is the translation unit).
  const Decl *ReportScope = nullptr;

  /// Whether the check runs at all (`Enabled`, false unless the
  /// configuration or the options file turns it on): the framework's
  /// .clang-tidy files enable `malterlib-*`, and off it registers nothing.
  bool Enabled;
  /// The parameter lists of CastsAwayConstFunctions, ReadOnlyDeclarations.
  std::vector<CListedEntry> CastsAwayConstFunctions;
  std::vector<CListedEntry> ReadOnlyDeclarations;
  /// The copy functions (memcpy...) and the bit casts (std::bit_cast...).
  std::vector<StringRef> MemoryCopyFunctions;
  std::vector<StringRef> BitCastFunctions;
  /// The debug listing of every site (`list`), empty without one.
  std::string DebugSites;

  /// The reports made, by location and text.
  std::set<std::pair<unsigned, std::string>> Reported;
  /// The sites listed, by location and line, so a template's instantiations
  /// list each site once per outcome.
  std::set<std::string> Listed;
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
  friend class CCastAwayConstAnalysis;
};

} // namespace clang::tidy::malterlib

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_CASTAWAYCONSTCHECK_H
