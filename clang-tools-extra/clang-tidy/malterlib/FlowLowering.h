//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWLOWERING_H
#define LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWLOWERING_H

#include "CastAwayConstFacts.h"
#include "FlowIR.h"
#include "clang/AST/ASTContext.h"
#include "clang/AST/DeclObjC.h"
#include "clang/AST/ExprCXX.h"
#include "clang/AST/ParentMapContext.h"
#include "llvm/ADT/BitVector.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/STLFunctionalExtras.h"
#include "llvm/ADT/StringMap.h"
#include <map>
#include <optional>
#include <memory>
#include <string>
#include <vector>

namespace clang::tidy::malterlib {
struct CListLists;
} // namespace clang::tidy::malterlib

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

/// The parents of \p Node: clang's parent map's, which the root finder gives
/// what it doesn't reach (a closure type only a template's type names).
template <typename NodeT>
DynTypedNodeList parentsOf(ASTContext &Context, const NodeT &Node) {
  return Context.getParents(Node);
}

/// Whether the object \p Call gives by value is a temporary consumed by the
/// same full expression: given to a parameter that runs it in place (before the
/// call returns, not at a scope's end), discarded as a statement, or the object
/// of a member function whose result isn't declared to hold a view of it
/// (`g_ActorSubscription(_Actor) / [...]`): nothing of it outlives the
/// expression.
bool temporaryResultConsumedInPlace(const CallExpr *Call, ASTContext &Context);
/// Whether what \p Callee is given for its parameter \p iParameter can only be
/// held by its result: the parameter declares nothing else (onlyGivenBack), and
/// no other argument can take it.
bool onlyResultHolds(const FunctionDecl *Callee, unsigned iParameter,
                     const ASTContext &Context);
/// Whether the full expression that \p Made is in uses it up: it is dropped, or
/// what is called on it, or a call that only gives it back, gives nothing that
/// can refer to it, through any number of these (R269).
bool usedUpInExpression(const Expr *Made, ASTContext &Context);
/// The local variable that holds \p Made, a call's result by value or the
/// temporary that a reference extends, or that is a container of the
/// configuration which it is put into, where each use of its name is only acted
/// on in an expression that uses that up; or null.
const VarDecl *heldByLocalActedOn(const Expr *Made, ASTContext &Context);
/// Whether \p Local is of the body, a function's or a closure's, that \p Made
/// is written in.
bool madeInBodyOf(const Expr *Made, const VarDecl *Local, ASTContext &Context);
/// Whether what a parameter of \p Callee declared DMibKeepsArgument keeps can
/// only be kept by the call's result: the function has no object, or one of a
/// class that holds nothing (a global helper made to be called).
bool resultKeepsForCallee(const FunctionDecl *Callee);

/// Why the flow engine leaves something out: a definition that isn't a root,
/// a root a rule doesn't verify, a part of a root that isn't walked or named,
/// an expression lowered to `unknown`, a finding that isn't reported
/// (CONTRACTS.md §2.5.0 after the ninth audit, NO SILENT EXCLUSION; LOWERING.md
/// §14). Each reason is on the closed list the language justifies
/// (exclusionJustified), or must never occur: what isn't justified is a
/// refused function with the "not analysed" warning instead.
enum class EExclusion : uint8_t {
  /// A template's pattern: its instantiations are the roots.
  TemplatedPattern,
  /// A templated pattern no instantiation was made of (a generic lambda's
  /// call operator never called): nothing can execute it.
  NeverInstantiated,
  /// An immediate (`consteval`) function: it never runs.
  ImmediateFunction,
  /// A lambda's static invoker: code generation fills its body, and a call
  /// through it is a call of the call operator.
  StaticInvoker,
  /// A specialization declared but never defined (not odr-used): it never
  /// runs.
  NeverDefined,
  /// A constant initializer (a `constexpr` variable's, or a static one's
  /// with constant initialization): the compiler evaluates it, none of it
  /// runs; the lowering takes its value (the naming rule still reads it).
  ConstantInitializer,
  /// The class of a lambda that no code uses and no traversal meets (clang
  /// makes one when it substitutes a template's signature for deduction):
  /// its call operator is never odr-used, so it never runs.
  NeverUsed,
  /// An invalid declaration: the translation unit has errors (CONTRACTS.md
  /// §5.6).
  InvalidDeclaration,
  /// A lambda called where it is written: lowered in the root that calls it.
  CalledInPlace,
  /// Code written in a system header (CONTRACTS.md §5.7): bodies there are
  /// not verified and a report could only point into the library.
  SystemHeaderCode,
  /// An unevaluated operand (`sizeof`, `alignof`, `noexcept`, `decltype`,
  /// `typeid` of a non-polymorphic operand, a requires-expression, a
  /// concept, a generic selection's other associations, a pack index's
  /// pattern): it defines no code. A lambda in it is a root of its own.
  UnevaluatedOperand,
  /// The discarded branch of `if constexpr`: never instantiated as code.
  DiscardedBranch,
  /// The compile-time branch of `if consteval`: it never runs at run time.
  CompileTimeBranch,
  /// The body of a lambda that isn't called in place, or of a block, in the
  /// walk of the root it is written in: a root of its own.
  OwnRoot,
  /// A substituted template argument: named where the argument is written.
  SubstitutedArgument,
  /// An expression lowered to `unknown` (LOWERING.md §0's rule: a class
  /// that runs no code that throws, jumps, suspends or makes an object;
  /// inline assembly, an atomic or a builtin whose effect isn't modelled, a
  /// block copied to the heap): its operands escape and its result is
  /// unknown, which proves nothing. A write it makes is not a sink (a stated
  /// limit).
  UnknownEffect,
  /// A finding already reported at the same place about the same
  /// declaration (a default member initializer verified in each constructor
  /// that runs it).
  SameFinding,
  /// A root no rule that runs has: a body-verifying rule has only the roots
  /// in the own body of a function carrying its annotation, where all its
  /// sinks are (SOLVER.md §9f), and no other rule runs.
  NoRuleHas,
  /// The call operator of a lambda written in a definition a compile that
  /// checks only some declarations (the plugin's traversal scope) leaves out:
  /// one a precompiled header made, a member of an explicit instantiation
  /// another file makes. Its lambda expression is reached where that
  /// definition is checked; here only a type names it or the walk of the
  /// declaration contexts finds it, and nothing reaches its body.
  OutsideScope,
  // Never to occur: each would leave something out without a word.
  /// An expression that depends on a template parameter, lowered to
  /// `unknown` in a root (the refusal walk refuses those).
  DependentInRoot,
  /// A finding or a reference with no location a report can be placed at.
  NoLocation,
  /// A finding of a row about a declaration without the row's annotation.
  NotAnnotated,
};
/// The text of \p Reason, and whether the language (or the contract) justifies
/// it: one case per reason, no default.
const char *exclusionText(EExclusion Reason);
bool exclusionJustified(EExclusion Reason);
/// The exclusions a run made, counted per reason and layer, and each listed
/// with where it is when asked for (the engine's debug mode).
struct CExclusions {
  struct CEach {
    const char *Layer;
    EExclusion Reason;
    SourceLocation At;
  };
  bool bList = false;
  std::map<std::pair<std::string, EExclusion>, unsigned> Counts;
  std::vector<CEach> Each;
  /// The definitions the root finder made roots of or recorded with a
  /// reason (a lambda's class standing for its call operators): what the
  /// accounting compares clang's own list of definitions with.
  llvm::DenseSet<const Decl *> Accounted;
  /// The lambdas the root finder took as called in place (CalledInPlace: a
  /// class, with its lambda); the classes of the lambdas whose expression a
  /// root's lowering lowered (Made: its maker is analysed and the lambda is
  /// reached there) and of those it inlined: one of the first that is made
  /// and not inlined was analysed nowhere, which fails the accounting. (A
  /// lambda whose maker no rule has, or is refused, or which never runs, is
  /// not made.)
  llvm::DenseMap<const Decl *, const LambdaExpr *> InPlace;
  llvm::DenseSet<const Decl *> Made;
  llvm::DenseSet<const Decl *> Inlined;
  void add(const char *Layer, EExclusion Reason, SourceLocation At,
           const Decl *Declared = nullptr) {
    ++Counts[{Layer, Reason}];
    if (bList)
      Each.push_back({Layer, Reason, At});
    if (Declared)
      Accounted.insert(Declared);
  }
  /// Adds what \p Other recorded, as if it had been recorded here.
  void merge(const CExclusions &Other) {
    for (const auto &[Key, Count] : Other.Counts)
      Counts[Key] += Count;
    Each.insert(Each.end(), Other.Each.begin(), Other.Each.end());
    Accounted.insert(Other.Accounted.begin(), Other.Accounted.end());
    for (const auto &[Class, Lambda] : Other.InPlace)
      InPlace.try_emplace(Class, Lambda);
    Made.insert(Other.Made.begin(), Other.Made.end());
    Inlined.insert(Other.Inlined.begin(), Other.Inlined.end());
  }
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
  /// What malterlib-cast-away-const knows of the translation unit's
  /// declarations, which the lowering asks at a cast that takes const away
  /// (CastAwayConstFacts.h); unset: the lowering's own, of the built-in
  /// lists.
  CCastAwayConstFacts *ConstFacts = nullptr;
  /// Whether the rule of the members that never change runs (CONTRACTS.md
  /// §2.1, §2.2): the lowering then records the facts only it reads
  /// (CFunctionIR::PeeledLocals, CInstruction::ConstTwins and
  /// HolderChanged).
  bool bFixedFacts = false;
  /// Whether a local given by reference or pointer to const is lent for the
  /// call by the callee's declaration alone, a body or not (the axiom checked
  /// in the callee: malterlib-actor-phase's KeptConstParameters, which then
  /// has the row ConstParameterKept); else, as before Assignment 91 item 3,
  /// only when no function the call can run has a body in the unit.
  bool bLentByDeclaration = false;
  /// Whether the root has the collection rule's rows (LocalEntries): the
  /// lowering then records what only that rule reads of the root's code, a
  /// subscript's constant offset (CInstruction::Offset). Per root, so that
  /// no other rule's verdict depends on it.
  bool bCollectionFacts = false;
  unsigned SuspensionsInParts = 0;
  unsigned SuspensionsInPartsWithDestructor = 0;
  std::vector<SourceLocation> SuspensionsInPartsAt;
  /// Where the refusal walk and the lowering record what they leave out
  /// (the engine's debug mode); none when null.
  CExclusions *Exclusions = nullptr;
};

/// Every root in the translation unit of \p Context, each once, in the
/// order they are found.
/// With \p bWrittenDefaults, also each default argument where it is written,
/// of a function no call uses it in, and each default member initializer no
/// constructor of the translation unit and no braces use.
/// Each definition that isn't a root is recorded in \p Exclusions with why.
/// With \p Annotated, every declaration the walk meets that carries one of
/// this work's annotations is added to it, once, in the order met.
/// With \p Within, only the roots in those definitions (each traversed with
/// the lambdas, blocks, local classes and defaults in it), not in the whole
/// translation unit (the body-verifying rules, SOLVER.md §9f).
/// With \p AsWritten, it is given what this gives while the bodies are asked as
/// they are written (CClosuresAsWritten), of the same walk: also the closures
/// that are lowered where they run, each where it is met. Their bodies aren't
/// given to the parent map (reachBody).
std::vector<CRoot> rootsOf(ASTContext &Context,
                           CExclusions *Exclusions = nullptr,
                           bool bWrittenDefaults = false,
                           std::vector<const Decl *> *Annotated = nullptr,
                           llvm::ArrayRef<const Decl *> Within = {},
                           std::vector<CRoot> *AsWritten = nullptr);

/// Gives clang's parent map what lies within \p Function, a lambda's call
/// operator whose body it doesn't reach: a closure type that only a template's
/// type names (a lambda written in an alias template or a default template
/// argument; what a precompiled header instantiated), which clang instantiates
/// where nothing in the translation unit's syntax is. Every walk up the syntax,
/// of the flow engine and of the checks' helpers, then judges it as the same
/// body anywhere else. From the outermost function around it that is unreached
/// too, so that what is written in that function has its lambda expressions
/// above it. Whether there was anything to give.
bool reachBody(const FunctionDecl *Function, ASTContext &Context);

/// Of the members that never change (SOLVER.md §9j): whether the code of
/// \p Root (its body, a constructor's initializers and the default member
/// initializers it runs, an initializer, a default) can hold one of the
/// rule's sinks: it names a member \p Set accepts (declared
/// `DMibSetInConstructor`), or makes a holder operation that changes one (the
/// lowering's HolderChanged fact), or names a member \p Const accepts (a
/// const member) and has a cast that can remove const or a cast helper's
/// call; or (\p Calls, the phase rows' entries unlinked by another list)
/// calls a function \p Calls accepts; or (\p Holds, the phase rows' holders)
/// names a declaration, an explicit `this` or a call whose type (or what it
/// refers or points to) \p Holds accepts, or has a cast that can remove const
/// to a type (or what it refers or points to) \p CastTo accepts; or (\p
/// FlagSink, the phase rows' holders of a phase flag) has a sink of the
/// closed list flow::EFlagSink (a call, a construction, a `new` or a
/// `delete`) that \p FlagSink accepts, \p FlagNamed asked besides of each
/// type \p Holds is asked of (the scan of a type-erased sink,
/// CFlowEngine::CFlagScan). Every sink of the rule is an instruction lowered
/// from such a name, holder operation, cast or call in the root's own code.
/// Of an init-capture \p Variable by reference bound to a local named whole,
/// `[&rp = p]`: that local (not a reference, not itself an init-capture),
/// which the phase rows take the init-capture as a by-reference capture of
/// (H3); else null.
const VarDecl *initCapturedLocal(const VarDecl *Variable);

bool rootMayChangeFixed(const CRoot &Root, ASTContext &Context,
                        CCastAwayConstFacts &Facts,
                        llvm::function_ref<bool(const FieldDecl *)> Set,
                        llvm::function_ref<bool(const FieldDecl *)> Const,
                        llvm::function_ref<bool(const FunctionDecl *)> Calls =
                            nullptr,
                        llvm::function_ref<bool(QualType)> Holds = nullptr,
                        llvm::function_ref<bool(QualType)> CastTo = nullptr,
                        llvm::function_ref<bool(const Expr *)> FlagSink = nullptr,
                        llvm::function_ref<bool(QualType)> FlagNamed = nullptr);

/// The debug mode's second, independent answer to rootMayChangeFixed's
/// question (the gate of the scoping): a plain walk of
/// EVERYTHING in the root's code, implicit code, every written and unwritten
/// type, and the default arguments and default member initializers it uses,
/// that answers whether it names a member \p Set accepts, makes a holder
/// operation that changes one, or names a member \p Const accepts and has a
/// cast that can remove const or a cast helper's call. A root it says yes for
/// that rootMayChangeFixed leaves out is a defect of the scoping.
bool rootNamesFixedPlainly(const CRoot &Root, ASTContext &Context,
                           CCastAwayConstFacts &Facts,
                           llvm::function_ref<bool(const FieldDecl *)> Set,
                           llvm::function_ref<bool(const FieldDecl *)> Const);

/// Whether \p Variable has thread storage duration, in any of its spellings
/// (`thread_local`, `__thread`, `_Thread_local`, `__declspec(thread)`,
/// OpenMP `threadprivate`): never static storage (CONTRACTS.md §2.5.0 after
/// the ninth audit). The one place that tells thread storage from static.
bool hasThreadStorage(const VarDecl *Variable);

/// The initializer an access of \p Variable runs, which the lowering splices
/// where it is named (LOWERING.md §5.9): of a namespace-scope or class-static
/// variable of thread storage with a dynamic initializer; else null. The
/// subset walk (refusalOf) walks it there too.
const Expr *splicedThreadLocalInitializer(const VarDecl *Variable);

/// The callback of a resume registration (CONTRACTS.md §1.C.5) by its shape,
/// `auto G = co_await fg_OnResume([&] { ... });`: of \p Declaration, a
/// single local of automatic storage made by `co_await` of a resume
/// function's call whose one argument is a lambda written there, neither
/// generic nor a coroutine, with its guard and its `co_await`; else null.
/// The lowering splices its body at the coroutine's suspensions where the
/// coroutine's promise is a resume promise and the guard has no other use;
/// the subset walk (refusalOf) walks the body of every one.
const LambdaExpr *registrationCallback(const DeclStmt *Declaration,
                                       const VarDecl **Guard = nullptr,
                                       const CoawaitExpr **Await = nullptr);

/// THE predicate of a lambda called where it is written: the call operator
/// its call names, or null. Not a coroutine, not one whose body names its
/// explicit object parameter (it can call the closure again through it), and
/// its closure is only the object of a call of its call operator (LOWERING.md
/// §6). Of a generic lambda, the specialization the call names; a closure
/// with several parents (a default member initializer's) is called in place
/// when every one calls it, each naming the same operator.
/// The outermost definition \p Within is written in: of a lambda's call
/// operator (one called in place, one that leaves, a specialization of a
/// generic one), the function, member or variable its closure is made in,
/// again of a lambda's; else \p Within itself.
const Decl *outermostDefinition(const Decl *Within);

/// Of the definition \p Outer (outermostDefinition: a function's body and
/// initializers, a member's or a variable's initializer), every closure written
/// in it included (a generic lambda's body as each specialization of its call
/// operator), each non-const view of the object the function acts on, or of a
/// data member reached from it, given to a call, with what the receiving
/// declaration says (CForeignView).
std::vector<CForeignView> foreignViews(const Decl *Outer, ASTContext &Context);

const CXXMethodDecl *inPlaceOperator(const LambdaExpr *Lambda,
                                     ASTContext &Context);

/// What a by-reference capture of \p Captured by \p Closure refers to in the
/// root of a lambda that leaves (the anchor of its `Captured` place): an
/// enclosing lambda's copy of it when one captured it by copy (named by that
/// closure's member), else the variable.
const ValueDecl *referredByCapture(const CXXRecordDecl *Closure,
                                   const ValueDecl *Captured);

/// Whether a specialization of the call operator template \p Operator is a
/// specialization of, other than \p Operator, stores into the variable
/// \p Captured or forms a view of it that isn't const by the const-view
/// condition (ConstViews): the specializations of a generic closure share
/// its captures by reference, so what one stores into such a capture another
/// reads (fix list 20).
bool changedByOtherSpecialization(const FunctionDecl *Operator,
                                  const VarDecl *Captured,
                                  ASTContext &Context);

/// Whether nothing a closure of the lambda class \p Closure runs changes the
/// variable \p Captured it captures by reference: no body of its call operator
/// (each specialization of a generic one), nor of a closure written in it, does
/// anything but load or discard it.
bool closureOnlyReads(const CXXRecordDecl *Closure, const VarDecl *Captured,
                      ASTContext &Context);

/// The operator whose body is lowered where \p Lambda is called
/// (inPlaceOperator), or null: not of a lambda whose call operator, result or
/// a parameter carries one of this work's annotations, which is a root of its
/// own, a call of it bound by its declaration.
const CXXMethodDecl *inlinedOperator(const LambdaExpr *Lambda,
                                     ASTContext &Context);

/// Whether \p Lambda's body is lowered where it is called: written there
/// (inlinedOperator), or named (splicedWhereCalled).
bool isCalledInPlace(const LambdaExpr *Lambda, ASTContext &Context);

/// The call operators whose bodies are lowered where \p Lambda is called
/// (isCalledInPlace): of a generic lambda each specialization that is called.
llvm::SmallVector<const CXXMethodDecl *, 1>
operatorsCalledInPlace(const LambdaExpr *Lambda, ASTContext &Context);

/// Which ways of giving a closure to a local that keeps it are told to keep it
/// there.
enum class EGivenWay {
  /// Only the closure itself, by its own name (localKeepingObject's pItself):
  /// where the rule judges a local of the body that is read (R248).
  Itself,
  /// Any, converted, as a copy or to a part of the local too: everywhere else,
  /// where only the order of the ends decides (R251 (b)).
  Any,
};

/// Whether \p Lambda is called in place, a part of the body it is written in
/// (the value rules' capture credits and the collection rule's D2 / D3 ask
/// it): called where it is written in any spelling (inPlaceOperator; one
/// with an explicit object parameter: the object of a call of its call
/// operator), given to a parameter declared DMibRunsGivenFunctionInPlace, to a
/// callable declared DMibGivenFunctionRunsArgumentInPlace or to a parameter of
/// a closure in place whose body only runs it in place, stored into a local
/// container only given to parameters declared DMibRunsHeldFunctionsInPlace, or
/// the initializer of a local variable of that body; and every name of what
/// holds it (the local, its explicit object parameter) the object of a call
/// of its call operator, or captured (not by an init capture) by a closure,
/// in that body or in the body of a closure written there that is itself in
/// place (never passed, stored or returned): a fact of the one function, the
/// greatest fixpoint over its closures, so a cycle is in place when the whole
/// cycle is. Never a coroutine lambda.
/// \p Way: how a local that keeps it is given it.
bool calledOnlyInPlace(const LambdaExpr *Lambda, ASTContext &Context,
                       EGivenWay Way = EGivenWay::Itself);

/// When a temporary ends (DEFINITION-2 2.2.5, 7.5.7).
struct CTemporaryEnd {
  /// The local variable it ends with: the reference that extends it, the
  /// std::initializer_list whose array it is, the variable of a closure an
  /// init-capture of which extends it, the range of a range-based `for` (what
  /// its initializer makes, in C++23).
  const VarDecl *Extending = nullptr;
  /// It never ends: a variable of static storage duration extends it.
  bool bNever = false;
  /// Without either: the full expression it ends with; null where that isn't in
  /// the same body (a default argument's temporary ends with the call's).
  const Stmt *Expression = nullptr;
};
/// THE answer to when the temporary \p Made ends, which the lowering ends it by
/// too: with its full expression, but for the forms that extend it, a closed
/// list.
CTemporaryEnd temporaryEnd(const Expr *Made, ASTContext &Context);

/// Whether \p Type is a pointer to an object of a class: of a parameter
/// declared DMibRunsGivenFunctionInPlace, the function object it points to is
/// what the function runs.
bool pointsToFunctionObject(QualType Type);

/// Whether \p Call calls a parameter declared
/// DMibGivenFunctionRunsArgumentInPlace (itself, forwarded, or through the
/// pointer it is): what every caller gave for it was verified
/// (givenFunctionRunsItsArgument) to run a callable it is given in place, so a
/// closure given to it is in place.
bool callsWhatRunsItsArgument(const CallExpr *Call);

/// Whether the callable \p Given, an argument bound to a parameter declared
/// DMibGivenFunctionRunsArgumentInPlace, runs every callable it is given in
/// place, by what its own body or declaration says: a closure of the body (its
/// parameters are only called, tested or given on in place), a function whose
/// parameters are declared DMibRunsGivenFunctionInPlace, a parameter declared
/// DMibGivenFunctionRunsArgumentInPlace. Where it can't be told it doesn't;
/// Keeps then is the parameter or the callable that doesn't say so, if any.
struct CGivenRunner {
  bool bRunsInPlace = false;
  const NamedDecl *Keeps = nullptr;
};
CGivenRunner givenFunctionRunsItsArgument(const Expr *Given,
                                          ASTContext &Context);

/// Each use in the body of \p Function of its parameter \p Parameter, declared
/// DMibRunsHeldFunctionsInPlace (a container of callables), that can keep a
/// callable the container holds: every use but calling or testing an element,
/// giving it to a parameter that runs it in place, and giving the container to
/// a parameter declared the same, also through a local made from an element.
llvm::SmallVector<const Expr *, 2>
heldFunctionsKeptBy(const ParmVarDecl *Parameter, const FunctionDecl *Function,
                    ASTContext &Context);

/// Whether \p Lambda is given to what runs it when the scope that makes it
/// ends, before its maker returns: a scope exit (`g_OnScopeExit / [...]`,
/// its explicit forms, `fg_OnScopeExit`; not the actor's, which dispatches
/// it), or the cleanup argument of an async destroy (asyncDestroyOf: a
/// parameter declared DMibRunsAtScopeEnd, or the table's).
bool runsAtScopeEnd(const LambdaExpr *Lambda, ASTContext &Context);

/// Whether \p Lambda is given to a parameter declared DMibKeepsArgument of a
/// constructor making a local variable, or of a non-static member function
/// called on one (not a reference): that object keeps it, and ends with the
/// function (KeptConstParameters).
bool keptByLocalObject(const LambdaExpr *Lambda, ASTContext &Context);
/// Of a closure that a local object is given to keep: whether that object stays
/// local (holderStaysLocal); when it doesn't, the closure can run after the
/// function. That it does says nothing of what the class of the object does with
/// the closure (R249). Nothing of any other closure.
std::optional<bool> localKeeperStays(const LambdaExpr *Lambda,
                                     ASTContext &Context);

/// Whether \p Lambda is kept by a local object, and that and each local it is
/// assigned to, also of a body around that this one is in place in, stays local
/// and is \p Allowed to hold it.
bool localsHoldingClosure(
    const Expr *Lambda, ASTContext &Context,
    llvm::function_ref<bool(llvm::ArrayRef<const VarDecl *>)> Allowed,
    EGivenWay Way = EGivenWay::Itself);

/// Whether \p Lambda is held only by locals that end before everything it
/// refers to by its captures (7.5.2), by scope and order of declaration. One
/// that a closure in place returns is held by what holds the result of each of
/// its calls.
bool keptByEndingLocals(const LambdaExpr *Lambda, ASTContext &Context,
                        EGivenWay Way = EGivenWay::Itself);

/// The same of what \p Lambda refers to by its capture \p Captured alone: each
/// capture is judged by itself, one that isn't told doesn't make the others
/// leave.
bool captureKeptByEndingLocals(const LambdaExpr *Lambda,
                               const ValueDecl *Captured, ASTContext &Context,
                               EGivenWay Way = EGivenWay::Itself);

/// Whether the local shared owner \p Owner is proven to be the only one of what
/// it owns, which then ends with its scope as a unique owner's does. Never yet
/// (R234): other code can have a share of it.
bool localOwnerStaysLocal(const VarDecl *Owner, ASTContext &Context);

/// Whether \p Lambda is given (as it is, or copied or moved into a parameter
/// by value) to a parameter declared DMibReturnsPart() or
/// DMibForwardsArgument (resultRefersToParameter) of a call whose result is
/// a class by value: the result contains it, and what is done with the
/// result is done with it (KeptConstParameters); it doesn't leave by that
/// alone.
bool givenIntoResult(const LambdaExpr *Lambda, ASTContext &Context);

/// Whether the result that \p Lambda is given into (givenIntoResult) initializes
/// a local variable or is assigned to one.
bool resultHeldByLocal(const LambdaExpr *Lambda, ASTContext &Context);

/// Whether \p Site, a closure written as an argument or what is in one, is only
/// held by what the call gives, and that is dropped: its parameter declares
/// nothing else, nothing beside it can take it, and nothing is called on the
/// result (FlowEntry.cpp).
bool heldByConsumedResult(const Stmt *Site, ASTContext &Context);

/// Whether the closure \p Lambda is stored into a local container that only
/// runs what it holds, and something it captures can end before that: in place,
/// but kept until the container ends (7.5.2).
bool endsAfterItsContainer(const LambdaExpr *Lambda, ASTContext &Context);

/// The local variables that keep \p Lambda's closure object, of a closure
/// that doesn't leave (KeptConstParameters' local lifetime): the local it
/// initializes or is assigned to, through what only makes or keeps it (a
/// `TCFunction` made of it), and each local a name of it is assigned to
/// (calledOnlyInPlace's names); the local object that keeps it
/// (keptByLocalObject); the local the result it is given into initializes
/// (givenIntoResult). Empty when nothing named keeps it (called where it is
/// written, given to a parameter that runs it in place or when the scope
/// ends): it ends with the full expression or the scope that makes it.
/// (In the order they are declared in: which is named first may not depend on
/// where they are in memory.)
llvm::SmallVector<const VarDecl *, 2> closureHolders(const LambdaExpr *Lambda,
                                                     ASTContext &Context);

/// Whether the coroutine closure \p Lambda runs to completion where it is
/// used (KeptConstParameters): called where it is written, or kept in a
/// local of that body whose every name is the object of a call, the result
/// of each the operand of a `co_await` there; or given to a parameter
/// declared DMibRunsGivenFunctionBeforeCompletion of a call whose result is
/// the operand of a `co_await` there. Its frame ends before the function
/// goes on.
bool awaitedWhereCalled(const LambdaExpr *Lambda, ASTContext &Context);

/// Whether the coroutine closure \p Lambda is the cleanup argument of an
/// async destroy (runsAtScopeEnd) whose awaiter is the operand of a
/// `co_await` (KeptConstParameters): the guard that gives runs it when the
/// scope ends and awaits it there, so its frame ends before that scope does.
bool awaitedAtScopeEnd(const LambdaExpr *Lambda, ASTContext &Context);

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
/// What the walk doesn't enter is recorded in \p Exclusions, with why.
CRefusal refusalOf(const CRoot &Root, ASTContext &Context,
                   CExclusions *Exclusions = nullptr);
/// What the walks of the whole translation unit find for a run of the engine
/// with the closures lowered where they run, kept for the run of the same rules
/// on the same unit after it, with the bodies as they are written
/// (runFlowEngine): what a walk finds doesn't rest on how the bodies are asked,
/// but for the closures lowered where they run, which are roots only as they
/// are written.
struct CUnitWalks {
  /// The roots there are as the bodies are written, in the order rootsOf gives
  /// them then, and the declarations it met that carry an annotation; none when
  /// the first run didn't look in the whole unit.
  std::optional<std::vector<CRoot>> Roots;
  std::vector<const Decl *> Annotated;
  /// Whether namedReferences has gone through the unit, and the bodies it goes
  /// into for Roots that it didn't go into for the roots of the first run.
  bool bNamed = false;
  std::vector<const FunctionDecl *> NotNamed;
};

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
  /// eighth audit), or in a template argument given to a template whose body
  /// isn't verified (written in a system header, or not seen); Named is the
  /// declaration viewed.
  enum class EKind : uint8_t { Function, Lambda, DataMember, View };
  EKind Kind = EKind::Function;
  const ValueDecl *Named = nullptr;
  /// The expression it is written as (the `&C::m` of a data member, the
  /// converted lambda of a conversion), and where it begins.
  const Stmt *At = nullptr;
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
/// \p Walks: of the first run of the engine, given what its second needs (its
/// Roots are there). Of the second, only the references in the bodies the first
/// didn't go into (NotNamed): any other the first has given.
void namedReferences(ASTContext &Context, llvm::ArrayRef<CRoot> Roots,
                     llvm::function_ref<void(const CNamedReference &)> Each,
                     CExclusions *Exclusions = nullptr,
                     CUnitWalks *Walks = nullptr);
/// An annotation of a row (FlowRules.h).
enum class EAnnotation : uint8_t;

/// Whether \p Context's translation unit declares anything carrying one
/// of this work's annotations (`malterlib-…`) that \p Wanted accepts: a rule
/// warns every refused root then (CONTRACTS.md §5.14, §2.5.0 after the fifth
/// audit).
/// With \p bConstMembers, a const member counts as carrying the language's
/// annotation (CONTRACTS.md §2.1).
/// Of a precompiled header that tells the rules its declarations are of
/// (headerRules), \p OfHeader is asked of each such rule instead of \p Wanted
/// of its declarations; null when any annotation is wanted.
bool declaresAnnotated(ASTContext &Context,
                       llvm::function_ref<bool(const Decl *)> Wanted,
                       llvm::function_ref<bool(EAnnotation)> OfHeader,
                       bool bConstMembers = false);
/// The root of the default \p Key (its expression, a `default`
/// instruction's Key) of \p Declared, a member or a parameter.
std::optional<CRoot> defaultRootOf(const Decl *Declared, const void *Key);
/// Whether a destructor of \p Class whose exception specification clang
/// hasn't computed is noexcept ([except.spec]/8): no base's or member's
/// destructor can throw.
bool destructorIsNoexcept(const CXXRecordDecl *Class);

/// Whether \p Callee is a builtin the lowering knows as giving its argument
/// back (`__builtin_launder`, `__builtin_assume_aligned`: the same pointer, by
/// the untyped result): it writes nothing through what it is given.
bool builtinGivesItsArgument(const FunctionDecl *Callee);

/// Whether a designator of \p Init (of braces) names an array element, which
/// the lowering refuses.
bool designatesElement(const Expr *Init);

/// The constant initializer of a `constexpr` variable or of one of static
/// storage with constant initialization, if it has one: the lowering takes its
/// value and lowers nothing of the initializer.
const APValue *constantInitializer(const VarDecl *Variable);
/// The value of the constant variable \p Variable, evaluated on the declaration
/// that has its initializer: the declaration a name refers to may have none (a
/// static data member's definition outside its class, an `extern` declaration);
/// none when no declaration has one that can be evaluated.
const APValue *constantValueOf(const VarDecl *Variable);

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

/// Of a root the engine lowers to solve: whether its solve is needed
/// (CFlowEngine::solveNeeded), asked of its IR as soon as every fact the
/// question reads is final (after devirtualize, with the blocks canonical
/// keeps: \p Kept). When the answer is no and \p bSkipUnneeded, the passes
/// after that point aren't run: the IR is fit for nothing else.
struct CNeedQuestion {
  llvm::function_ref<bool(const CFunctionIR &, const llvm::BitVector &Kept)>
      Needed;
  bool bSkipUnneeded = false;
  /// The answer, when the lowering got that far.
  std::optional<bool> Answer;
};

/// The body of the call operator \p Operator as it is written, which is what is
/// lowered where the closure runs: of a coroutine without its promise and
/// frame.
const Stmt *writtenBody(const FunctionDecl *Operator);

/// Adds to \p Out the calls that the body of \p Function evaluates on some way
/// through its flow graph (not those in code the graph leaves out). False when
/// it has none. (Without a function \p Initializer: an initializer, or the body
/// of \p Owner, an Objective-C method or a block.)
bool evaluatedCalls(const FunctionDecl *Function, const Stmt *Initializer,
                    ASTContext &Context, llvm::DenseSet<const CallExpr *> &Out,
                    const Decl *Owner = nullptr);

/// Whether \p Owner is a member function of a class declared to be a view of an
/// entry (DMibEntryView): its own members aren't what it views (6.5.6a).
bool viewsEntry(const Decl *Owner);

/// The IR of \p Root; null when it is refused (refusalOf, counted in
/// \p Stats as refused) or no CFG can be built of it (counted as failed).
/// \p Need: asked of the final lowering (CNeedQuestion).
std::unique_ptr<CFunctionIR> lowerRoot(const CRoot &Root, ASTContext &Context,
                                       CLoweringStats &Stats,
                                       CNeedQuestion *Need = nullptr);

} // namespace clang::tidy::malterlib::flow

#endif // LLVM_CLANG_TOOLS_EXTRA_CLANG_TIDY_MALTERLIB_FLOWLOWERING_H
