//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWLOWERING_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWLOWERING_H

#include "FlowIR.h"
#include "clang/AST/ASTContext.h"
#include "clang/AST/DeclObjC.h"
#include "clang/AST/ExprCXX.h"
#include "llvm/ADT/StringMap.h"
#include <map>
#include <optional>
#include <memory>
#include <string>
#include <vector>

namespace clang::tidy::malterlib::flow {

/// One root of the lowering (LOWERING.md §8): a function definition, the
/// call operator of a lambda that leaves, or the initializer of a variable
/// of static storage duration.
struct CRoot {
  ERootKind Kind = ERootKind::Function;
  const FunctionDecl *Function = nullptr;
  const LambdaExpr *Lambda = nullptr;
  const VarDecl *Variable = nullptr;
  /// Of a default argument, its parameter; of a default member initializer,
  /// its member; of either, the expression (a use's, which every use of one
  /// default shares).
  const ParmVarDecl *Parameter = nullptr;
  const FieldDecl *Field = nullptr;
  const Expr *Default = nullptr;
  /// Of a block, the block.
  const BlockExpr *Block = nullptr;
  /// Of an Objective-C method, the method.
  const ObjCMethodDecl *Method = nullptr;
};

/// What the lowerings of a translation unit counted (LOWERING.md §10).
struct CLoweringStats {
  /// Of each class of statement, how many were lowered to `unknown`.
  llvm::StringMap<unsigned> Unknown;
  /// Of each class of statement, how many had to be lowered on demand,
  /// because no CFG element evaluated them in their context.
  llvm::StringMap<unsigned> OnDemand;
  /// Of each class, an example of each counted above: where it is.
  llvm::StringMap<SourceLocation> Example;
  unsigned Roots = 0;
  unsigned Failed = 0;
  /// The roots refused because they contain a construct outside the
  /// supported subset (LOWERING.md §0): how many of each reason, and each
  /// refusal's reason and the location of the construct, in the function's
  /// own file range (CONTRACTS.md §5.14: what a "not analysed" diagnostic
  /// is reported at).
  llvm::StringMap<unsigned> Refused;
  /// Of them, those that would get the "not analysed" warning.
  llvm::StringMap<unsigned> RefusedWouldWarn;
  /// Whether the translation unit declares anything carrying one of this
  /// work's annotations (declaresAnnotated), once asked.
  std::optional<bool> bAnnotated;
  /// Each refusal: the construct (the function's name when it has none),
  /// of a construct in a default where the default is used, and why.
  struct CRefusedAt {
    SourceLocation At;
    SourceLocation Use;
    std::string Reason;
  };
  std::vector<CRefusedAt> RefusedAt;
  /// The roots that failed, where they are.
  std::vector<SourceLocation> FailedAt;
  /// The suspensions in the initialization of an aggregate, a closure or an
  /// array with a part of a class built before them, which their destroy
  /// ways don't end (LOWERING.md §5.6); of those, the ones with such a part
  /// with a destructor that isn't trivial; where the first few are.
  /// The calls and constructions below a constant clang has the value of
  /// (an immediate invocation) and in a `constexpr` variable's initializer:
  /// none of them runs (LOWERING.md §9).
  unsigned ConstantCalls = 0;
  unsigned SuspensionsInParts = 0;
  unsigned SuspensionsInPartsWithDestructor = 0;
  std::vector<SourceLocation> SuspensionsInPartsAt;
};

/// Every root in the translation unit of \p Context, each once, in the
/// order they are found.
/// With \p bWrittenDefaults, also each default argument where it is written,
/// of a function no call uses it in.
std::vector<CRoot> rootsOf(ASTContext &Context,
                           std::map<std::string, unsigned> *Skipped = nullptr,
                           bool bWrittenDefaults = false);

/// Whether \p Variable has thread storage duration, in any of its spellings
/// (`thread_local`, `__thread`, `_Thread_local`, `__declspec(thread)`,
/// OpenMP `threadprivate`): never static storage (CONTRACTS.md §2.5.0 after
/// the ninth audit). The one place that tells thread storage from static.
bool hasThreadStorage(const VarDecl *Variable);

/// Whether \p Lambda is called where it is written: not generic, not a
/// coroutine, and its closure is only the object of a call of its call
/// operator (LOWERING.md §6). Its body is then lowered in the function that
/// calls it, not as a root.
bool isCalledInPlace(const LambdaExpr *Lambda, ASTContext &Context);

/// Why \p Root is outside the supported subset, and where (LOWERING.md
/// §0); a null reason when everything in it is supported.
struct CRefusal {
  const char *Reason = nullptr;
  SourceLocation At;
  /// Of a construct in a default: where the default is used (the outermost
  /// use, at its expansion).
  SourceLocation AtUse;
  /// Whether the root would get the "not analysed" warning (the counts):
  /// a coroutine, or any root of a translation unit that declares something
  /// carrying one of this work's annotations (lowerRoot).
  bool bWouldWarn = false;
};
CRefusal refusalOf(const CRoot &Root, ASTContext &Context);
/// A reference the translation unit writes to a function, or to a data
/// member for a pointer to it (`&C::m`), that is not, where it is written,
/// the callee of a direct call or the actor binder's target (CONTRACTS.md
/// §2.0.3, §2.5.0 after the fifth audit: pointer formation is a naming
/// rule). Of a capture-less lambda converted to a function pointer, its call
/// operator.
struct CNamedReference {
  /// View: a non-const view of a declaration (`&slot`, a non-const reference
  /// bound to it) formed in the initializer of an object with static storage
  /// duration, where nothing consumes it (CONTRACTS.md §2.5.0, after the
  /// eighth audit); Named is the declaration viewed.
  enum class EKind : uint8_t { Function, Lambda, DataMember, View };
  EKind Kind = EKind::Function;
  const ValueDecl *Named = nullptr;
  /// The expression it is written as (the `&C::m` of a data member, the
  /// converted lambda of a conversion), and where it begins.
  const void *At = nullptr;
  SourceLocation Location;
};
/// Every such reference in \p Context's translation unit, by one traversal
/// with instantiations and implicit code (template arguments as written,
/// constant initializers, default arguments and default member initializers
/// once where written, lifetime-extended temporaries); not in unevaluated
/// operands, nor in a substituted template argument (reported where the
/// argument is written), nor in a system header. The bodies of the lambdas
/// among \p Roots that the traversal doesn't enter (written in `decltype`,
/// an unevaluated operand, a type an alias template's specialization stands
/// for, a default template argument) are entered too: a lambda's body is
/// code wherever it is written.
void namedReferences(ASTContext &Context, llvm::ArrayRef<CRoot> Roots,
                     llvm::function_ref<void(const CNamedReference &)> Each);
/// Whether \p Context's translation unit declares anything carrying one
/// of this work's annotations (`malterlib-…`) that \p Wanted accepts: a rule
/// warns every refused root then (CONTRACTS.md §5.14, §2.5.0 after the fifth
/// audit).
bool declaresAnnotated(ASTContext &Context,
                       llvm::function_ref<bool(const Decl *)> Wanted);
/// The root of the default \p Key (its expression, a `default`
/// instruction's Key) of \p Declared, a member or a parameter.
std::optional<CRoot> defaultRootOf(const Decl *Declared, const void *Key);
/// Whether a destructor of \p Class whose exception specification clang
/// hasn't computed is noexcept ([except.spec]/8): no base's or member's
/// destructor can throw.
bool destructorIsNoexcept(const CXXRecordDecl *Class);

/// What a cast of a kind does (LOWERING.md §9, the cast table).
enum class ECastClass : uint8_t {
  /// The same place or value, or a step of it (a base, a derived class, a
  /// qualification): seen as what it is.
  KeepsPlace,
  /// A place seen through another type: `ptr bits` of its address, so the
  /// object is taken (CONTRACTS.md §1.C.1); of a prvalue pointer, `ptr`.
  Reinterprets,
  /// A value converted (arithmetic, a truth value, a decay, a load).
  Value,
  /// Code that runs (a conversion function or constructor, a block copied).
  Call,
  /// Outside the supported subset (LOWERING.md §0).
  Refused,
};
/// THE CAST TABLE: one switch over clang's cast kinds, no default; of a
/// refused kind, \p Reason is set.
ECastClass castClassOf(CastKind Kind, const char **Reason = nullptr);

/// The IR of \p Root; null when it is refused (refusalOf, counted in
/// \p Stats as refused) or no CFG can be built of it (counted as failed).
std::unique_ptr<CFunctionIR> lowerRoot(const CRoot &Root, ASTContext &Context,
                                       CLoweringStats &Stats);

} // namespace clang::tidy::malterlib::flow

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWLOWERING_H
