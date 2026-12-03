//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// The new engine of one translation unit for the rows of a rule: every root
// lowered, refused or solved once, the rows verified on the solver's states
// (FlowRules), and the solved roots kept for the credit queries.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWENGINE_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWENGINE_H

#include "FlowLowering.h"
#include "FlowRules.h"
#include "llvm/ADT/DenseMap.h"
#include <functional>
#include <memory>
#include <optional>

namespace clang::tidy::malterlib::flow {

/// Which engine decides a rule (the checks' `Engine` option).
enum class EEngine : uint8_t { Old, New, Both };

/// Reads the option's text: `old`, `new` or `both`; anything else is `old`.
EEngine engineOf(llvm::StringRef Text);

/// The rules the new engine verifies when a check's `Engine` option isn't
/// given (the default of the checks' `NewEngineRules` option): annotation
/// names separated by `;`. A rule is named by any of its annotations.
inline constexpr llvm::StringLiteral DefaultNewEngineRules = "";

/// Which engine decides each rule of a check: `Engine` (`old`, `new`, `both`)
/// when it is given decides every rule alike (what the gates use); otherwise
/// each rule named in `NewEngineRules` is the new engine's and every other
/// the old engine's.
class CEngineSelection {
public:
  CEngineSelection(llvm::StringRef EngineOption,
                   llvm::StringRef NewEngineRules);
  /// The engine of the rule \p Annotation is of.
  EEngine of(EAnnotation Annotation) const;
  /// Whether any of \p Annotations is decided by the new engine (alone or
  /// with the old one).
  bool anyNew(llvm::ArrayRef<EAnnotation> Annotations) const;

private:
  std::optional<EEngine> Forced;
  llvm::SmallVector<std::string, 4> NewRules;
};

/// A refused root a rule needs (CONTRACTS.md §5.14).
struct CRefusedRoot {
  const Decl *Owner = nullptr;
  /// The refused construct, and what it is; of a construct in a default,
  /// where the default is used.
  SourceLocation At;
  SourceLocation Use;
  std::string Reason;
};

class CFlowEngine {
public:
  CFlowEngine(ASTContext &Context, llvm::ArrayRef<CRow> Rows,
              llvm::ArrayRef<llvm::StringRef> FutureTypes);
  ~CFlowEngine();

  /// Every root of the translation unit a rule verifies (notVerified):
  /// refused (a rule that needs its body, by \p Rows, gets \p Refused
  /// once), or lowered, solved, its rows verified (\p Report). Once per
  /// translation unit; later calls do nothing.
  void run(std::function<void(const CRowFinding &)> Report,
           std::function<void(const CRefusedRoot &)> Refused);

  /// Where the run records what it leaves out, with why (the check's debug
  /// mode, LOWERING.md §14); none when null.
  CExclusions *Exclusions = nullptr;
  /// Whether the translation unit declares anything carrying an annotation
  /// of the rows (declaresAnnotated), when the caller has asked it already;
  /// the run asks it otherwise.
  std::optional<bool> Annotated;

  /// Whether \p Owner's root was refused.
  bool refused(const Decl *Owner) const { return Refusals.count(Owner); }
  /// The credit query of the captures (captureCredits): of each member of a
  /// closure the roots stored into, whether every value it was given is
  /// static or null.
  const CCaptureCredits &captureCredits() const { return Credits; }

  const CRowContracts &contracts() const { return Contracts; }

  class CDefaults;

private:
  ASTContext &Context;
  llvm::ArrayRef<CRow> Rows;
  CTypeSummary *Types = nullptr;
  std::unique_ptr<CTypeSummary> OwnTypes;
  CRowContracts Contracts;
  CLoweringStats Lowering;
  std::unique_ptr<CDefaults> Defaults;
  CCaptureCredits Credits;
  llvm::DenseSet<const Decl *> Refusals;
  bool bRun = false;
};

/// The declaration a root is of: its function, variable, member or
/// parameter.
const Decl *ownerOf(const CRoot &Root);
/// THE ONE PLACE that says why a root isn't verified by a rule (LOWERING.md
/// §14): code written in a system header (CONTRACTS.md §5.7), an invalid
/// declaration, a template's pattern; the roots the old engine verifies.
std::optional<EExclusion> notVerified(const CRoot &Root,
                                      const SourceManager &SM);

} // namespace clang::tidy::malterlib::flow

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWENGINE_H
