//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "FlowLowering.h"
#include "FlowRules.h"
#include "ASTSnapshot.h"
#include "ActorAnnotations.h"
#include "CalledPointers.h"
#include "AnnotationVerifier.h"
#include "ClosureBindings.h"
#include "CoroutineUtils.h"
#include "ExprEffects.h"
#include "FlowCells.h"
#include "ListEffects.h"
#include "LocalHolder.h"
#include "NamingUtils.h"
#include "OncePerTypeVisitor.h"
#include "StackSegments.h"
#include "ValueFlow.h"
#include "clang/AST/Attr.h"
#include "clang/AST/DeclCXX.h"
#include "clang/AST/DeclTemplate.h"
#include "clang/AST/Expr.h"
#include "clang/AST/ExprCXX.h"
#include "clang/AST/ExprConcepts.h"
#include "clang/AST/ExprObjC.h"
#include "clang/AST/ExprOpenMP.h"
#include "clang/AST/ParentMapContext.h"
#include "clang/AST/RecursiveASTVisitor.h"
#include "clang/AST/StmtCXX.h"
#include "clang/AST/StmtObjC.h"
#include "clang/AST/StmtOpenACC.h"
#include "clang/AST/StmtOpenMP.h"
#include "clang/AST/StmtSYCL.h"
#include "clang/Analysis/CFG.h"
#include "llvm/ADT/BitVector.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/PostOrderIterator.h"
#include "llvm/ADT/ScopeExit.h"
#include "llvm/ADT/Sequence.h"
#include <numeric>

// Every switch over a kind of clang's lists all of them, no default, so that
// one added there is an error here until it is lowered.
#pragma clang diagnostic error "-Wswitch"

namespace clang::tidy::malterlib::flow {

/// Whether what \p Call gives is the operand of a `co_await`, itself or in what
/// other calls that are given it or called on it give.
static bool coAwaited(const CallExpr *Call, ASTContext &Context);

namespace {

/// Whether a destructor of \p Class with no exception specification
/// computed yet is noexcept: no base's or member's destructor can throw.
bool implicitNoexcept(const CXXRecordDecl *Class);
/// The constant initializer of a `constexpr` variable or of one of static
/// storage with constant initialization, if it has one.
const APValue *constantInitializer(const VarDecl *Variable);
/// Of a name used without an odr-use because it is a constant, its value.
const APValue *nonOdrConstant(const Expr *E);
static const APValue *constantValueOf(const VarDecl *Variable);
/// What a builtin call is lowered as (LOWERING.md §9's builtin list).
enum class EBuiltin : uint8_t {
  /// A value computed from its operands (`compute`).
  Value,
  /// A call: with a known meaning, a library function's, or any other
  /// builtin's, by its declaration (able to throw unless clang declares it
  /// `nothrow`).
  Call,
};
EBuiltin builtinClassOf(unsigned Builtin, const ASTContext &Context);

/// Resume callbacks (CONTRACTS.md §1.C.5), declared here in ONE place until
/// they are annotations (stage 2): the resume functions, with the promise
/// they register with, and the awaiter types that resume through the
/// promise's handlers (`CFutureCoroutineContext::f_Resume` before
/// `Handle.resume()`: the second review of the model, §4.1).
/// Matched by their qualified names (hasQualifiedName).
const char *const ResumeFunctions[] = {"NMib::NConcurrency::fg_OnResume"};
const char *const ResumePromises[] = {
    "NMib::NConcurrency::CFutureCoroutineContext"};
const char *const ResumingAwaiters[] = {
    "NMib::NConcurrency::TCFutureAwaiter",
    "NMib::NConcurrency::TCBoundActorCallAwaiter",
    "NMib::NConcurrency::TCFuturePackAwaiter",
    "NMib::NConcurrency::CCoroutineYieldAwaiter",
    "NMib::NConcurrency::CCoroutineTransferOwnershipAwaiter",
    // An async generator's `co_yield`: its producer is resumed that way.
    "NMib::NConcurrency::NPrivate::TCAsyncGeneratorCoroutineContext::"
    "CYieldSuspender"};

/// Whether \p Awaiter's class resumes through the promise's handlers.
bool isResumingAwaiter(const CXXRecordDecl *Awaiter) {
  return hasQualifiedName(Awaiter, ResumingAwaiters);
}

/// A resume registration: the guard G, the callback written at the call of
/// the resume function, the `co_await` that initializes G, G's scope.
struct CRegistration {
  const VarDecl *Guard = nullptr;
  const LambdaExpr *Callback = nullptr;
  const CoroutineSuspendExpr *Await = nullptr;
  const DeclStmt *Declaration = nullptr;
  /// The closure, made once at the call, alive to G's end.
  COperand Closure;
};

/// Where the resume registrations' callbacks run, decided on the IR of a
/// first lowering of the root (CONTRACTS.md §1.C.5): at each suspension,
/// the guards whose `decl` reaches it on every way with no end between, in
/// the order made; the guards alive there on some ways only are refused.
struct CRegistrationDecisions {
  llvm::DenseMap<const CoroutineSuspendExpr *,
                 llvm::SmallVector<const VarDecl *, 2>>
      AliveAt;
  llvm::DenseSet<const VarDecl *> Refused;
};

/// \p E past the nodes that end a full expression, which the CFG doesn't
/// make elements of.
const Expr *pastFullExpression(const Expr *E) {
  while (E) {
    if (const auto *Full = dyn_cast<FullExpr>(E))
      E = Full->getSubExpr();
    else
      return E;
  }
  return E;
}

/// Whether \p Type is of a class whose destructor isn't trivial, which a
/// destructor call runs for.
const CXXDestructorDecl *destructorOf(QualType Type) {
  if (Type.isNull())
    return nullptr;
  Type = Type.getCanonicalType();
  while (const auto *Array = dyn_cast<ArrayType>(Type.getTypePtr()))
    Type = Array->getElementType().getCanonicalType();
  const auto *Class = Type->getAsCXXRecordDecl();
  if (!Class || !Class->hasDefinition() || Class->hasTrivialDestructor())
    return nullptr;
  return Class->getDestructor();
}

/// Whether \p Callee, or the function type \p Type when it is unknown, may
/// throw.
bool mayThrow(const FunctionDecl *Callee, QualType Type) {
  const FunctionProtoType *Proto = nullptr;
  // Declared not to throw: clang marks the library builtins so, as code
  // generation calls them.
  if (Callee && Callee->hasAttr<NoThrowAttr>())
    return false;
  if (Callee)
    Proto = Callee->getType()->getAs<FunctionProtoType>();
  else if (!Type.isNull()) {
    QualType Pointee = Type;
    if (const auto *Pointer = Type->getAs<PointerType>())
      Pointee = Pointer->getPointeeType();
    else if (const auto *Member = Type->getAs<MemberPointerType>())
      Pointee = Member->getPointeeType();
    else if (const auto *Reference = Type->getAs<ReferenceType>())
      Pointee = Reference->getPointeeType();
    Proto = Pointee->getAs<FunctionProtoType>();
  }
  if (!Proto)
    return true;
  // A destructor whose exception specification clang hasn't computed: as
  // the language computes it (noexcept unless a base's or a member's
  // destructor can throw, [except.spec]/8).
  if (const auto *Destructor = dyn_cast_or_null<CXXDestructorDecl>(Callee);
      Destructor && isUnresolvedExceptionSpec(Proto->getExceptionSpecType()))
    return !implicitNoexcept(Destructor->getParent());
  return !Proto->isNothrow();
}

bool implicitNoexcept(const CXXRecordDecl *Class) {
  if (!Class || !Class->hasDefinition())
    return false;
  Class = Class->getDefinition();
  auto Throws = [](QualType Type) {
    while (const ArrayType *Array = Type->getAsArrayTypeUnsafe())
      Type = Array->getElementType();
    const auto *Member = Type->getAsCXXRecordDecl();
    if (!Member || !Member->hasDefinition())
      return false;
    const CXXDestructorDecl *Destructor =
        Member->getDefinition()->getDestructor();
    return Destructor && mayThrow(Destructor, QualType());
  };
  for (const CXXBaseSpecifier &Base : Class->bases())
    if (Throws(Base.getType()))
      return false;
  for (const CXXBaseSpecifier &Base : Class->vbases())
    if (Throws(Base.getType()))
      return false;
  for (const FieldDecl *Field : Class->fields())
    if (Throws(Field->getType()))
      return false;
  return true;
}

/// The class of a statement, for the counters.
llvm::StringRef className(const Stmt *S) { return S->getStmtClassName(); }

/// Whether the expression \p E is of a type whose prvalues initialize an
/// object in place (LOWERING.md §4.2): a class or an array.
bool initializesObject(const Expr *E) {
  return E && E->isPRValue() &&
         (E->getType()->isRecordType() || E->getType()->isArrayType());
}

/// Whether braces of \p E's type make its elements, as of an array: a
/// vector, a complex number, a matrix, besides classes and arrays.
bool bracesMakeElements(const Expr *E) {
  return initializesObject(E) ||
         (E && E->isPRValue() &&
          (E->getType()->isVectorType() || E->getType()->isAnyComplexType() ||
           E->getType()->isConstantMatrixType()));
}

/// What a context is evaluating, as the lowering keeps it.
struct CContext {
  EContext Kind = EContext::Root;
  const Stmt *Anchor = nullptr;
  unsigned Parent = 0;
  /// The indexes of the subtrees evaluated in it, for the uses of their
  /// statements.
  llvm::SmallVector<const CEffectIndex *, 2> Indexes;
  /// The value `this` has.
  COperand This;
  /// Of an inlined lambda: the lambda, the call operator the call names (of
  /// a generic lambda the specialization, whose body and declarations are
  /// what is lowered), its closure's place, the register a return gives the
  /// call's result to.
  const LambdaExpr *Lambda = nullptr;
  const CXXMethodDecl *Operator = nullptr;
  COperand Closure;
  unsigned ResultRegister = 0;
  /// Of a closure's body, how many of its parameters were answered for
  /// (countBoundaries).
  unsigned nAnswered = 0;
  /// The result object of what the context evaluates: of a splice whose top
  /// is a class prvalue, where it is made; of an inlined lambda, the call's.
  COperand ResultObject;
  /// Of an inlined lambda that is named, or written in the body of one that is:
  /// this run of its body (runOf).
  unsigned Run = 0;
  /// Of an inlined lambda, the places of its parameters.
  llvm::DenseMap<const ValueDecl *, COperand> Parameters;
  /// Whether a name of a by-value parameter is of its copy in the frame.
  bool bParameterCopies = false;
  /// Of a default's use, the default's expression: the top of what it
  /// evaluates, whose parents are its use's (clang shares the expression
  /// among the uses).
  const Stmt *Top = nullptr;
  /// Its splice instance: the copy of code it lowers (LOWERING.md §5.13).
  /// A context that lowers a body or an initializer as code of its own, with
  /// its own full expressions (an inlined lambda: one called in place or a
  /// resume callback's copy; a static local's or a `thread_local`'s
  /// initializer), is an instance of its own, its index; any other (the
  /// root's, a coroutine's part, a default's use, an array's filler, a
  /// binding's use: parts of the full expression or of the code around them)
  /// is its parent's. The lowering's state about a statement or declaration
  /// of code that can be lowered more than once in one root is kept per
  /// instance.
  unsigned Instance = 0;
  // Moved, never copied, when a std::vector of them grows (its members'
  // moves don't say noexcept).
  CContext() = default;
  CContext(const CContext &) = default;
  CContext(CContext &&) noexcept = default;
  CContext &operator=(const CContext &) = default;
  CContext &operator=(CContext &&) noexcept = default;
};

/// A point where an exception can be thrown, or the coroutine destroyed
/// while suspended, whose landing the end of the lowering fills.
struct CChainSite {
  unsigned Block = 0;
  /// The block of its own that the exceptional or destroying edge goes to,
  /// which the chain fills: no edge is patched by its index.
  unsigned Landing = 0;
  /// The instruction it is thrown or suspended at, from which the objects
  /// alive are those before it; -1 at the block's start.
  int Instruction = -1;
  /// The `try` whose handlers it goes to, or null of the function's exit;
  /// the splice instance of the copy of it (CContext::Instance). A C++
  /// `try`, an `@try`, or the `@finally` of an `@try` (what its handlers
  /// throw, and what none of them catches, goes there first; triesOf).
  const Stmt *Try = nullptr;
  unsigned TryInstance = 0;
  /// Whether it is a destruction while suspended.
  bool bDestroy = false;
  /// Whether the exception reaches a `noexcept` boundary first: the
  /// function `std::terminate`s, nothing unwinds.
  bool bTerminates = false;
  /// The context of what throws.
  unsigned Context = 0;
  /// What throws.
  const Stmt *Source = nullptr;
};

/// Where an object the lowering made ends (LOWERING.md §5.11).
enum class EObjectEnd : uint8_t {
  /// A local: where its scope ends, as the CFG gives it.
  Scope,
  /// A temporary: at the end of its full expression.
  FullExpression,
  /// A temporary a reference extends: where the variable ends.
  Extended,
  /// What a frame's end or the object's owner ends: the coroutine's frame,
  /// `this` of a delegating constructor, a default's temporary its use ends.
  Owner,
};

/// What the lowering knows of an object whose lifetime it began (decl).
struct CObjectInfo {
  unsigned Place = 0;
  unsigned Order = 0;
  QualType Type;
  bool bLocal = false;
  /// The context it was made in.
  unsigned Context = 0;
  /// The `try` blocks it was made in, innermost first (triesOf).
  llvm::SmallVector<const Stmt *, 2> Tries;
  EObjectEnd End = EObjectEnd::Scope;
  /// Whether it is made only on some paths of its full expression (an arm
  /// of `?:`, the right of `&&` or `||`): its end is "if made".
  bool bMaybe = false;
  /// Whether an exception's way or a destruction while suspended destroys
  /// it: not a default's temporary, which its use's way does.
  bool bChain = true;
  /// Where it is made, which orders the destruction on an exception's way.
  SourceLocation Made;
  /// The statement that makes it.
  const Stmt *Source = nullptr;
  /// Of an allocation, the deallocation function and the storage.
  const FunctionDecl *Deallocate = nullptr;
  COperand Storage;
};

/// What a default hands to its use (LOWERING.md §5.3): the temporaries its
/// root makes that the use ends (each with whether it is made only on some
/// ways), and whether it can throw.
struct CDefaultSummary {
  llvm::SmallVector<std::tuple<const Expr *, QualType, bool>, 2> Temporaries;
  bool bThrows = false;
};
const CDefaultSummary &defaultSummary(const Expr *Use, ASTContext &Context);

class CLowering {
public:
  CLowering(const CRoot &Root, ASTContext &Context, CFunctionIR &IR,
            CLoweringStats &Stats,
            const CRegistrationDecisions *Decided = nullptr)
      : Root(Root), Context(Context), IR(IR), Stats(Stats),
        Exceptions(Context.getLangOpts().CXXExceptions), Decided(Decided) {}

  bool run();
  /// The question of the solve's need, asked of the final lowering.
  CNeedQuestion *Need = nullptr;
  /// Puts on each instruction which views of annotated declarations it forms
  /// are const by the const-view condition (CInstruction::ConstViews).
  void markConstViews();
  /// Puts on the IR the facts the rule of the members that never change
  /// reads (LOWERING.md §19): the locals malterlib-cast-away-const's peeling
  /// follows (PeeledLocals), the const twins of list A3 / A4 of
  /// each call (ConstTwins), the members a holder operation changes
  /// (HolderChanged).
  void markFixedFacts();
  /// Of each instruction a constructor runs for a member's default member
  /// initializer: that member (CInstruction::DefaultMember), for the members
  /// that never change and the phase rows.
  void markDefaultMembers();
  /// Of a first lowering that found resume registrations: where their
  /// callbacks run, which a second lowering splices.
  bool hasRegistrations() const { return !Registrations.empty(); }
  CRegistrationDecisions Decisions;

private:
  /// What malterlib-cast-away-const knows of declarations (the engine's, or
  /// the lowering's own of the built-in lists).
  CCastAwayConstFacts &constFacts() {
    if (Stats.ConstFacts)
      return *Stats.ConstFacts;
    if (!OwnConstFacts)
      OwnConstFacts =
          std::make_unique<CCastAwayConstFacts>(castAwayConstBuiltInOptions());
    return *OwnConstFacts;
  }
  std::unique_ptr<CCastAwayConstFacts> OwnConstFacts;
  /// The body the code of context \p Ctx is written in: the innermost lambda
  /// called in place, or the root's function, block or method.
  const Decl *bodyOf(unsigned Ctx) const;
  /// CInstruction::CastsAwayOperands of \p Made, by its callee's declaration
  /// (of a store, by the local it gives its value).
  uint32_t castsAwayOperands(const CInstruction &Made);
  /// Whether \p Declared is a local declared DMibCastsAwayConst and credited
  /// (malterlib-cast-away-const's own test).
  bool castsAwayLocal(const Decl *Declared);
  /// CInstruction::OperandTraced of \p Made, of its CastsAwayOperands.
  void traceCastsAwayOperands(CInstruction &Made);
  /// A `ptr unconst` of \p From, written as \p E, whose source operand is
  /// \p Operand: a cast that takes const away, or a cast helper's call.
  COperand unconsted(unsigned Ctx, const Expr *E, const Expr *Operand,
                     COperand From, QualType FromPointee, QualType ToPointee);
  // The parts of a root.
  bool lowerFunction(const FunctionDecl *Function, const Stmt *Body);
  bool lowerCoroutine(const FunctionDecl *Function,
                      const CoroutineBodyStmt *Coroutine);
  bool lowerInitializer(const VarDecl *Variable);
  void parameters(llvm::ArrayRef<const ParmVarDecl *> Parameters,
                  unsigned Ctx);
  void exits(llvm::ArrayRef<const ParmVarDecl *> Parameters);
  bool lowerDefault();
  bool lowerBody(const Decl *Owner, const Stmt *Body,
                 llvm::ArrayRef<const ParmVarDecl *> Parameters);
  /// The parameters of the root.
  llvm::SmallVector<const ParmVarDecl *, 4> rootParameters() const;
  /// A use of a default: one instruction applying its root (LOWERING.md
  /// §5.3).
  COperand applyDefault(unsigned Ctx, const Expr *Use, const Expr *Default,
                        const Decl *Declared, COperand This);
  void chains();
  /// Folds each local reference whose initializer's operand is a static
  /// place into that place (CONTRACTS.md §1.C.4): it has no slot.
  void foldReferences();
  /// `virtual` decided again after folding (dynamicTypeKnown).
  void devirtualize();
  /// Puts on each instruction its operands given to a parameter declared to
  /// cast away const and what they trace to (CastsAwayOperands,
  /// OperandTraced).
  void markCastsAway();
  /// The views discarded by a cast to `void` (CFunctionIR::Discards).
  void markDiscards();
  /// The blocks canonical keeps.
  llvm::BitVector keptBlocks() const;
  /// Marks the calls of functions that return twice (C4).
  void markReturnsTwice();
  void canonical();

  // Graphs.
  /// Whether a graph of the root, or of a part of it, couldn't be built.
  bool bGraphFailed = false;
  std::unique_ptr<CFG> graphOf(const Decl *Owner, const Stmt *Body,
                               bool bTemporaries);
  /// Lowers \p Graph in \p Ctx, from the current block; its exit goes to
  /// \p ExitTo, or of a block ending in `co_return` to \p CoreturnTo.
  void lowerGraph(const CFG &Graph, unsigned Ctx, unsigned ExitTo,
                  unsigned CoreturnTo = 0);
  /// Lowers \p S, which the CFG of its context leaves out, as a CFG of its
  /// own in \p Ctx, at the current block; continues after it. False when no
  /// CFG can be built of it.
  bool splice(const Stmt *S, unsigned Ctx, bool bTemporaries = true,
              const Decl *Owner = nullptr);
  unsigned context(EContext Kind, const Stmt *Anchor, unsigned Parent);
  void index(unsigned Ctx, const Stmt *Subtree);
  /// The `thread_local`s whose initializer the root splices (variablePlace):
  /// once, at the access lowered first; not again, also not inside it.
  llvm::DenseSet<const VarDecl *> SplicedThreadLocals;

  // Blocks and instructions.
  CInstruction &emit(EOp Op, unsigned Ctx, const Stmt *Source);
  /// The marks of the evaluations whose operands the language doesn't
  /// sequence that \p Source, evaluated in \p Ctx, is in (CInstruction::
  /// Unsequenced); each group numbered once per context.
  void sequencing(unsigned Ctx, const Stmt *Source, CInstruction &Made);
  llvm::DenseMap<std::pair<unsigned, const Stmt *>, unsigned> Groups;
  unsigned emitResult(EOp Op, unsigned Ctx, const Stmt *Source, bool bPlaces,
                      COperand Target, llvm::ArrayRef<COperand> Operands,
                      const Decl *Declaration = nullptr, uint8_t Kind = 0);
  void jump(unsigned To);
  void endWith(llvm::ArrayRef<CEdge> Successors,
               ETerminator Terminator = ETerminator::Goto,
               COperand Condition = {}, const Stmt *TerminatorStmt = nullptr);
  /// Ends the current block after a throwing instruction, and goes on in a
  /// new one.
  void throwing(unsigned Ctx, const Stmt *Source);
  /// THE one place that decides where an exception goes (LOWERING.md §5.6),
  /// for every source of one: a throwing instruction (\p Source in \p Ctx), a
  /// `try`'s dispatch when no handler matches (\p Past, the `try` itself,
  /// whose handlers it has passed), a default's use, a coroutine's ramp. The
  /// innermost `try` around it through the contexts it is evaluated in, or a
  /// `noexcept` boundary first: an in-place lambda's call operator, the
  /// root's own (of a coroutine, only on the ramp: what its body throws goes
  /// to `unhandled_exception`), where `std::terminate` is called.
  struct CRoute {
    const Stmt *Try = nullptr;
    /// The splice instance of the copy of Try (CChainSite::TryInstance).
    unsigned Instance = 0;
    bool bTerminates = false;
  };
  /// Where \p S begins (Stmt::getBeginLoc): of a chain of calls each begins where the
  /// first does, which each would go down to.
  SourceLocation beginOf(const Stmt *S) const;
  mutable llvm::DenseMap<const Stmt *, SourceLocation> Begins;
  /// The `try`s whose blocks \p S is in, innermost first, also through the
  /// statements the contexts it is in are evaluated for. Of each statement on the way
  /// up from one that was asked, which of TriesAround.
  llvm::ArrayRef<const Stmt *> triesOf(const Stmt *S) const;
  mutable std::deque<llvm::SmallVector<const Stmt *, 2>> TriesAround;
  mutable llvm::DenseMap<const Stmt *, unsigned> TriesAroundOf;
  /// Of a statement in a context, the next above it, up its uses, that is an operand
  /// in no order with others, or the last (sequencing). Until something is indexed.
  llvm::DenseMap<std::pair<unsigned, const Stmt *>,
                 std::pair<unsigned, const Stmt *>>
      UsesAbove;
  CRoute routeOf(unsigned Ctx, const Stmt *Source,
                 const Stmt *Past = nullptr) const;
  SourceLocation anchorOf(unsigned Ctx, const Stmt *S) const;

  // Places and values.
  COperand placeOperand(const CPlace &Place) {
    return {EOperand::Place, IR.place(Place)};
  }
  /// A root's place, anchored at a declaration, an expression or nothing as
  /// its kind is (CPlace::setAnchor asserts it).
  template <typename T> COperand rootPlace(ERoot Root, T *Anchor, unsigned Ctx = 0) {
    CPlace Place;
    Place.Root = Root;
    if constexpr (std::is_base_of_v<Decl, T>)
      Place.setAnchor(static_cast<const Decl *>(Anchor));
    else
      Place.setAnchor(static_cast<const Stmt *>(Anchor));
    Place.Context = Ctx;
    Place.Type = rootTypeOf(Place);
    return placeOperand(Place);
  }
  COperand rootPlace(ERoot Root, std::nullptr_t, unsigned Ctx = 0) {
    CPlace Place;
    Place.Root = Root;
    Place.Context = Ctx;
    return placeOperand(Place);
  }
  /// Of a root whose anchor is an expression, the type of its object.
  static QualType rootTypeOf(const CPlace &Place);
  COperand step(unsigned Ctx, const Stmt *Source, COperand Base, CStep Step);
  COperand fieldOf(unsigned Ctx, const Stmt *Source, COperand Base,
                   const ValueDecl *Member);
  /// The type of \p Place, by its root and steps; null where it can't be
  /// told.
  QualType placeType(const CPlace &Place) const;
  COperand baseOf(unsigned Ctx, const Stmt *Source, COperand Base,
                  const CXXRecordDecl *Class);
  COperand addressOf(unsigned Ctx, const Stmt *Source, COperand Place);
  COperand derefOf(unsigned Ctx, const Stmt *Source, COperand Value);
  COperand load(unsigned Ctx, const Stmt *Source, COperand Place);
  void store(unsigned Ctx, const Stmt *Source, COperand Place, COperand Value,
             EStore Kind);
  void declare(unsigned Ctx, const Stmt *Source, COperand Place, QualType Type,
               bool bLocal);
  /// Makes the temporary at \p Place, made by \p Source: `decl`, and where
  /// it ends, by the language's lifetime rules from \p Source upward
  /// (LOWERING.md §5.11).
  void makeTemporary(unsigned Ctx, const Stmt *Source, COperand Place,
                     QualType Type, const Stmt *WalkFrom = nullptr,
                     bool bMaybe = false);
  /// Registers the object \p Place made in \p Ctx by \p Source.
  unsigned registerObject(unsigned Ctx, const Stmt *Source, unsigned Place,
                          QualType Type, EObjectEnd End);
  /// Adds the objects \p Ending to the point's set, "if made" of those made
  /// on some paths; the caller completes the point (flushEnds).
  void endObjects(unsigned Ctx, llvm::ArrayRef<unsigned> Ending,
                  const Stmt *Source = nullptr);
  /// Adds \p Object, with \p Destructor, to the set of objects the point
  /// being lowered ends (LOWERING.md §5.11).
  void addEnd(unsigned Ctx, const Stmt *Source, COperand Object,
              const CXXDestructorDecl *Destructor, bool bMaybe);
  /// The point is complete: one `ends` of its set, with an exceptional edge
  /// when a destructor in it can throw.
  /// \p Kind: 0 on a normal way, 1 on an exception's way (whose
  /// destructors can't throw on: that terminates), 2 the caller's.
  void flushEnds(bool bEdges = true, uint8_t Kind = 0);
  /// The full expressions of initializers whose element doesn't end them:
  /// the store or construction that initializes does (initializerEnds).
  llvm::DenseSet<const Stmt *> InitializerKeys;
  /// The one rule for where an initializer's full expression ends.
  void initializerEnds();
  llvm::SmallVector<CEnd, 4> PendingEnds;
  unsigned PendingContext = 0;
  const Stmt *PendingSource = nullptr;
  /// Of a block that branches on part of a statement's condition, the
  /// condition, when it is a full expression no element ends (a logical
  /// operator's): its temporaries end on the edges that leave it.
  const Stmt *conditionKey(unsigned Ctx, const CFGBlock &Block);
  /// Whether \p To goes on evaluating the full expression \p Key.
  bool continuesIn(const CFGBlock &To, const Stmt *Key);
  /// THE ONE PLACE a constant becomes a value (an immediate invocation's, a
  /// `constexpr` variable's, a constant initialization's; CONTRACTS.md
  /// §2.5.0): one case per kind of constant. Into \p Into, when given, the
  /// value is stored (an object's members and elements each); without it,
  /// the value of a scalar. \p Written: the expression the constant is of,
  /// where a finding about a value it stores is reported. \p bForms: whether
  /// the functions and members it designates are formed here; not where a
  /// constant variable is read without an odr-use (they were formed where it
  /// was initialized, and what it gives there can't be told).
  COperand constantValue(unsigned Ctx, const Stmt *Source,
                         const APValue &Value, QualType Type,
                         COperand Into = {}, const Stmt *Written = nullptr,
                         bool bForms = true);
  /// THE ONE PLACE a function's address becomes a value (CONTRACTS.md
  /// §2.0.3): the `formfn` at \p Source, and the value.
  COperand functionValue(unsigned Ctx, const Stmt *Source,
                         const FunctionDecl *Function);
  /// What a constant lvalue designates: a function, or a place.
  COperand constantPlace(unsigned Ctx, const Stmt *Source,
                         const APValue &Value);
  /// A call of an immediate function: its value, or what can't be told.
  COperand immediateValue(unsigned Ctx, const Expr *E);
  /// What an operation of an atomic pointer (atomicPointerType) does to the
  /// slot \p Slot, as the plain accesses it stands for: a store, a load, an
  /// exchange (a load, then a store).
  enum class EAtomic : uint8_t {
    Load,
    Store,
    Exchange,
    CompareExchange,
    /// A step by \p Value, a number: what the slot held, or (StepNew) what it
    /// holds after.
    StepOld,
    StepNew,
  };
  /// \p Value: what is stored. \p Expected, of a comparison: the place of the
  /// expected value. A comparing exchange branches: the slot is given the value,
  /// or the expected value what the slot held.
  COperand atomicSlot(unsigned Ctx, const Expr *E, EAtomic Kind, COperand Slot,
                      COperand Value, COperand Expected);
  /// A call of a member function or operator of a `std::atomic<T *>` lowered so;
  /// none of one it isn't.
  std::optional<COperand> atomicCall(unsigned Ctx, const CallExpr *E);
  /// An atomic builtin: an `unknown` over \p Operands.
  COperand atomic(unsigned Ctx, const Expr *S,
                  llvm::ArrayRef<COperand> Operands);
  /// Of a call of the virtual \p Method on \p Object (written as
  /// \p Written), the object's dynamic class if it is known (then the call
  /// is `direct`, of overriderIn that class); else null.
  const CXXRecordDecl *dynamicTypeKnown(const CXXMethodDecl *Method,
                                        const Expr *Written,
                                        const COperand &Object) const;
  const CXXMethodDecl *overriderIn(const CXXMethodDecl *Method,
                                   const CXXRecordDecl *Class) const;
  /// Ends the locals a jump back before their declarations ends.
  void endJumpedBack(unsigned Ctx, const GotoStmt *Goto);
  /// Whether \p Parameter is the root's explicit object parameter taken by
  /// reference: the object, `This`.
  bool isObjectParameter(const ParmVarDecl *Parameter) const;
  /// Ends the temporaries whose full expression ends at \p At; of an
  /// initializer's (InitializerKeys), only from where it initializes
  /// (\p bInitialized).
  void endFullExpression(unsigned Ctx, const Stmt *At,
                         bool bInitialized = false);
  /// The `try`s around \p Source in \p Ctx, innermost first, through the
  /// contexts it is evaluated in (the call of an inlined lambda, the use of
  /// a default), and the function-try-block around a constructor's
  /// initializers.
  llvm::SmallVector<const Stmt *, 2> triesAt(unsigned Ctx,
                                             const Stmt *Source);
  /// A new block of its own for an exceptional or destroying edge from the
  /// current block, which the chain of \p Site fills.
  unsigned landing(CChainSite Site);
  COperand compute(unsigned Ctx, const Stmt *Source,
                   llvm::ArrayRef<COperand> Operands,
                   ECompute Kind = ECompute::Other);
  /// \p S lowered to `unknown`, recorded with why (LOWERING.md §14): its
  /// effect isn't modelled, or (never to occur) it depends on a template
  /// parameter, which the refusal walk refuses.
  COperand unknown(unsigned Ctx, const Stmt *S,
                   EExclusion Reason = EExclusion::UnknownEffect);

  // Expressions.
  const CEffectIndex::CUse *useOf(unsigned Ctx, const Stmt *S) const;
  COperand valueOf(unsigned Ctx, const Stmt *E);
  void lowerElement(unsigned Ctx, const Stmt *S);
  /// Whether \p S, an element, makes the temporary whose place is of \p
  /// Anchor, which isn't one.
  bool madeHere(const Stmt *S, const Stmt *Anchor);
  void suspensionStep(unsigned Ctx, const Expr *E);
  bool inBody(unsigned Ctx) const;
  /// Whether \p S is evaluated where the context's subtrees have it (the
  /// table's Unevaluated), true of one they don't have.
  /// The elements of \p Block in the order the language evaluates them:
  /// the CFG's, but a range-based `for`'s begin iterator made before its end
  /// one, which the CFG makes first.
  std::vector<CFGElement> languageOrder(const CFGBlock &Block) const;
  /// Puts the elements of the operands \p Order of the element \p Parent
  /// in that order.
  /// Of each statement, where in a block it is an element, in order.
  using CElementsOf =
      llvm::DenseMap<const Stmt *, llvm::SmallVector<unsigned, 1>>;
  void reorderOperands(std::vector<CFGElement> &Elements, CElementsOf &At,
                       unsigned Parent,
                       llvm::ArrayRef<const Stmt *> Order) const;
  bool evaluatedIn(unsigned Ctx, const Stmt *S) const {
    for (const CEffectIndex *Index : Contexts[Ctx].Indexes)
      if (!Index->usesOf(S).empty())
        return Index->evaluated(S);
    return true;
  }
  COperand lowerStmt(unsigned Ctx, const Stmt *S);
  void afterElement(unsigned Ctx, const Stmt *S);
  COperand resultObjectOf(unsigned Ctx, const Expr *E);
  COperand variablePlace(unsigned Ctx, const ValueDecl *Declared,
                         const Expr *Ref);
  /// The place that holds \p Variable itself, by its storage: of a
  /// reference, its slot, not what it is bound to.
  COperand slotOf(unsigned Ctx, const VarDecl *Variable) {
    if (hasThreadStorage(Variable))
      return rootPlace(ERoot::ThreadLocal, Variable);
    if (Variable->hasGlobalStorage())
      return rootPlace(ERoot::Global, Variable);
    return localPlace(Ctx, Variable);
  }
  /// Of a body lowered at each of its runs (splicedWhereCalled), the run that
  /// \p Declared, named in \p Ctx, is a local or parameter of: two runs have
  /// places of their own. 0 of any other variable.
  unsigned runOf(unsigned Ctx, const VarDecl *Declared) const {
    const auto *Of = dyn_cast_or_null<Decl>(Declared->getDeclContext());
    for (unsigned At = Ctx; At; At = scopeOf(At))
      if (Contexts[At].Kind == EContext::InlinedLambda &&
          Contexts[At].Operator == Of)
        return Contexts[At].Run;
    return 0;
  }
  /// Whether a body lowered in \p Ctx, of \p Lambda, can be one of several
  /// runs: that lambda is named, or \p Ctx is in a run.
  bool runWithin(unsigned Ctx, const LambdaExpr *Lambda) const {
    if (Lambda && !inlinedOperator(Lambda, Context))
      return true;
    for (unsigned At = Ctx; At; At = Contexts[At].Parent)
      if (Contexts[At].Run)
        return true;
    return false;
  }
  COperand localPlace(unsigned Ctx, const VarDecl *Variable,
                      ERoot Root = ERoot::Local) {
    return rootPlace(Root, Variable, runOf(Ctx, Variable));
  }
  COperand capturePlace(unsigned Ctx, const LambdaExpr *Lambda,
                        const ValueDecl *Captured, bool bRoot);
  /// Of a closure lowered where it runs, each of whose objects has the value it
  /// was made with (keepsCapturedValues): what its captures are in its body, by
  /// the closure, the run it is made in and the variable captured. A pointer or
  /// a number captured by copy is a variable of its own, a reference of its own
  /// what it is bound to: no members of the closure object.
  llvm::DenseMap<
      std::pair<std::pair<const CXXRecordDecl *, unsigned>, const ValueDecl *>,
      COperand>
      CapturedValues;
  /// Makes the capture \p Capture of \p Lambda, given \p Given, one of
  /// CapturedValues; false of one that is a member of the closure.
  /// Of each of CapturedValues that differs between copies of the closure
  /// (changedInCopies), a place holding what it was made with; and the start of
  /// a run, whose object has either.
  llvm::DenseMap<unsigned, COperand> MadeWith;
  void startOfRun(unsigned Inlined, const LambdaExpr *Lambda, const Expr *E);
  bool captureValue(unsigned Ctx, const LambdaExpr *Lambda,
                    const LambdaCapture &Capture, const Expr *Given);
  /// The variable of its own that a capture by copy is there; none of a
  /// reference, and of a closure that isn't one of these.
  COperand ownCapture(unsigned Ctx, const LambdaExpr *Lambda,
                      const LambdaCapture &Capture);
  /// The one of CapturedValues that \p Captured is in the body of the inlined
  /// lambda \p Ctx is of, or none.
  COperand capturedValue(unsigned Ctx, const LambdaExpr *Lambda,
                         const ValueDecl *Captured) const {
    return CapturedValues.lookup(
        {{Lambda->getLambdaClass(), Contexts[scopeOf(Ctx)].Run}, Captured});
  }
  const FieldDecl *captureField(const LambdaExpr *Lambda,
                                const ValueDecl *Captured) const;
  llvm::SmallVector<COperand, 4>
  argumentsOf(unsigned Ctx, const Stmt *Call, const CEffects &Of,
              llvm::SmallVectorImpl<const Stmt *> *Sources = nullptr);
  COperand call(unsigned Ctx, const CallExpr *E);
  /// The call by itself, without the closures it is given (runGiven).
  COperand callOf(unsigned Ctx, const CallExpr *E);
  /// Lowers the bodies of the closures that \p E gives to what runs them
  /// (splicedWhereCalled), each any number of times after the call, its
  /// parameters bound by nothing. Gives what the call does: \p Result, or, of a
  /// reference or pointer, what a body gave that function.
  COperand runGiven(unsigned Ctx, const CallExpr *E, COperand Result);
  /// Counts, of the run \p Inlined of a closure's body, what crosses into it
  /// that was answered by none or by two (CLoweringStats::Unknown).
  void countBoundaries(unsigned Inlined);
  /// `__builtin_malterlib_destroy(p, ppMemory)` (the fork's builtin under
  /// -fmalterlib-sized-destructors), given its two arguments \p Arguments.
  COperand malterlibDestroy(unsigned Ctx, const CallExpr *E,
                            llvm::ArrayRef<COperand> Arguments);
  /// \p Lambda's body lowered where \p E calls it: the body of \p Operator,
  /// the call operator \p E names (inPlaceOperator).
  /// \p iGiven: of a listed function that calls it with the arguments after it,
  /// the argument the closure is.
  COperand inlineLambda(unsigned Ctx, const CallExpr *E,
                        const LambdaExpr *Lambda, const CXXMethodDecl *Operator,
                        int iGiven = -1);
  COperand castOf(unsigned Ctx, const CastExpr *E);
  void suspensionRoles(const Stmt *Subtree);
  /// Counts \p Suspension when it is in the initialization of an aggregate,
  /// a closure or an array with a part of a class built before it.
  void partsBefore(const CoroutineSuspendExpr *Suspension);
  /// The function an await's operand calls directly (CInstruction::Awaited).
  const FunctionDecl *awaitedFunction(const Expr *Operand) const;
  unsigned conditionalRegister(unsigned Ctx, const Expr *Conditional);
  void storeInto(unsigned Ctx, const Stmt *Source, COperand Destination,
                 const Expr *Value, COperand Operand);
  /// An Objective-C expression that runs code, lowered as a call of code
  /// that isn't known (T13; ECall::Message, no function it calls is named
  /// but \p Method, when the expression says one): \p Given, each with the
  /// type of the parameter it is given to (null: by its own type), given to
  /// it by their types (a glvalue as its address); it can throw; a C++ class
  /// it returns by value is made in its result object.
  COperand unknownCode(unsigned Ctx, const Expr *S, const ObjCMethodDecl *Method,
                       llvm::ArrayRef<std::pair<const Expr *, QualType>> Given);

  // The per-class lowering, an overload for each concrete class (lowerStmt's
  // dispatch is generated from clang's list); the template is deleted so a
  // class without one doesn't compile.
  template <typename t_CStmt> COperand of(unsigned, const t_CStmt *) = delete;
#define ABSTRACT_STMT(Type)
#define STMT(Type, Base) COperand of(unsigned Ctx, const Type *S);
#include "clang/AST/StmtNodes.inc"

  const CRoot &Root;
  ASTContext &Context;
  CFunctionIR &IR;
  CLoweringStats &Stats;
  const bool Exceptions;
  const FunctionDecl *Function = nullptr;
  const CoroutineBodyStmt *Coroutine = nullptr;
  /// Of each constant clang has the value of, its operand, whose elements
  /// are skipped: the constant is lowered where its last one stands.
  llvm::DenseMap<const Stmt *, const ConstantExpr *> ConstantTops;
  /// The CFG element being lowered (anchorOf).
  const Stmt *CurrentElement = nullptr;
  std::vector<CContext> Contexts;
  /// Of each closure made here, the context its lambda expression was evaluated
  /// in last.
  llvm::DenseMap<const CXXRecordDecl *, unsigned> MadeIn;
  /// The context the names in the body of the inlined lambda \p Ctx is of are
  /// looked up in next: where the lambda is written, which isn't where it is
  /// called for one that is named (splicedWhereCalled); of any other context
  /// its parent.
  unsigned scopeOf(unsigned Ctx) const {
    const CContext &In = Contexts[Ctx];
    if (In.Kind == EContext::InlinedLambda && In.Lambda)
      if (const auto Found = MadeIn.find(In.Lambda->getLambdaClass());
          Found != MadeIn.end())
        return Found->second;
    return In.Parent;
  }
  std::vector<std::unique_ptr<CEffectIndex>> Indexes;
  llvm::DenseMap<const Stmt *, const CEffectIndex *> IndexOf;
  unsigned Current = 0;
  llvm::DenseMap<std::pair<unsigned, const Stmt *>, COperand> Values;
  llvm::DenseMap<std::pair<unsigned, const Stmt *>, COperand> ResultObjects;
  llvm::DenseMap<std::pair<unsigned, const Stmt *>, unsigned> Conditionals;
  /// The elements of the CFGs lowered, which are lowered where the CFG has
  /// them, not on demand.
  llvm::DenseSet<const Stmt *> Elements;
  /// The state kept per splice instance (CContext::Instance), by the
  /// instance and the key.
  template <typename t_CKey, typename t_CValue>
  using TCPerInstance =
      llvm::DenseMap<std::pair<unsigned, const t_CKey *>, t_CValue>;
  /// The entry of \p Key in \p Map of the copy of the code \p Ctx is
  /// evaluated in: of the innermost context from \p Ctx out whose instance has
  /// one (what an outer instance made, a nested one names); else the end.
  template <typename t_CMap, typename t_CKey>
  auto enclosingEntry(t_CMap &Map, unsigned Ctx, const t_CKey &Key) const
      -> decltype(Map.end()) {
    unsigned Last = ~0u;
    for (unsigned At = Ctx;; At = Contexts[At].Parent) {
      if (Contexts[At].Instance != Last) {
        Last = Contexts[At].Instance;
        if (const auto It = Map.find(typename t_CMap::key_type(Last, Key));
            It != Map.end())
          return It;
      }
      if (At == 0)
        return Map.end();
    }
  }
  /// The statements a splice lowers, which their CFG's elements leave out:
  /// a static local's initializer; each with, per splice instance, the
  /// context whose graph leaves it out (the splice's own graph lowers it), or
  /// ~0u: every context (what isn't evaluated, suspensionRoles).
  llvm::DenseMap<const Stmt *,
                 llvm::SmallVector<std::pair<unsigned, unsigned>, 1>>
      Skipped;
  bool skipped(unsigned Ctx, const Stmt *S) const {
    const auto It = Skipped.find(S);
    if (It == Skipped.end())
      return false;
    for (const auto &[Instance, Leaves] : It->second)
      if (Leaves == ~0u ||
          (Instance == Contexts[Ctx].Instance && Leaves == Ctx))
        return true;
    return false;
  }
  /// Records that \p S is left out by the graph of \p Ctx (~0u: every
  /// context); false when it already is in that instance, or everywhere.
  bool skip(const Stmt *S, unsigned Ctx) {
    auto &Leaving = Skipped[S];
    for (const auto &[Instance, Leaves] : Leaving)
      if (Leaves == ~0u || Ctx == ~0u || Instance == Contexts[Ctx].Instance)
        return false;
    Leaving.push_back({Ctx == ~0u ? ~0u : Contexts[Ctx].Instance, Ctx});
    return true;
  }
  /// Of each constructor initializer's expression, the initializer.
  llvm::DenseMap<const Expr *, const CXXCtorInitializer *> Initializers;
  /// The place each temporary a destructor is bound to, or materialized, was
  /// last made at, and the context it was made in.
  llvm::DenseMap<const Stmt *, COperand> Temporaries;
  llvm::DenseMap<const Stmt *, unsigned> TemporaryContexts;
  /// Of the parts of each suspension: its `await_ready` and `await_suspend`
  /// calls, the suspension.
  llvm::DenseMap<const Expr *, const CoroutineSuspendExpr *> ReadyOf;
  llvm::DenseMap<const Expr *, const CoroutineSuspendExpr *> SuspendOf;
  /// The suspension whose `await_suspend` is being lowered, between its
  /// `await_ready`'s step and its own (CInstruction::bSuspending).
  const CoroutineSuspendExpr *Suspending = nullptr;
  llvm::DenseMap<const CoroutineSuspendExpr *, unsigned> ResumeOf;
  /// The resume blocks the lowering went on in.
  llvm::DenseSet<unsigned> Entered;
  void enterResume(const CoroutineSuspendExpr *S);
  /// The calls the language makes that are written as calls.
  /// The range-based `for`s of the subtrees indexed, by their end
  /// declarations.
  llvm::DenseMap<const Stmt *, const CXXForRangeStmt *> RangeLoops;
  /// The dispatch block of each copy of each `try`.
  TCPerInstance<Stmt, unsigned> Dispatches;
  /// Of each `@try` with an `@finally` a graph was built
  /// for: the marker its body starts with in the graph and that body
  /// (graphOf); the statements of each one's body and handlers, by the
  /// `@try`s they are in (finallyRegions); the markers.
  llvm::DenseMap<const ObjCAtTryStmt *, std::pair<Stmt *, Stmt *>>
      FinallyMarkers;
  llvm::DenseMap<const Stmt *, llvm::SmallVector<const ObjCAtTryStmt *, 1>>
      FinallyRegion;
  llvm::DenseSet<const ObjCAtTryStmt *> FinallyRegionsMade;
  llvm::DenseSet<const Stmt *> MarkerSet;
  void finallyRegions(const ObjCAtTryStmt *Try);
  /// The `@finally` of \p Try, spliced here in a context of its own.
  void spliceFinally(unsigned Ctx, const ObjCAtTryStmt *Try);
  std::vector<CChainSite> Sites;
  std::vector<CObjectInfo> Objects;
  /// The object of each copy of each place: a local's place is its
  /// declaration's in every copy of its code.
  llvm::DenseMap<std::pair<unsigned, unsigned>, unsigned> ObjectOf;
  /// The object at \p Place of the copy of the code \p Ctx is evaluated in
  /// (enclosingEntry), or ~0u.
  unsigned objectOf(unsigned Ctx, unsigned Place) const {
    const auto It = enclosingEntry(ObjectOf, Ctx, Place);
    return It == ObjectOf.end() ? ~0u : It->second;
  }
  /// The temporaries whose full expression ends at each statement, and those
  /// a variable extends, of each copy.
  TCPerInstance<Stmt, llvm::SmallVector<unsigned, 2>> EndsAt;
  TCPerInstance<VarDecl, llvm::SmallVector<unsigned, 1>> ExtendedBy;
  /// The temporaries of each variable's initializer, which end with its
  /// declaration, of each copy.
  TCPerInstance<VarDecl, llvm::SmallVector<unsigned, 2>> EndsWith;
  /// The declarations the root is made of: its owner, the call operators of
  /// the lambdas it inlines.
  llvm::DenseSet<const Decl *> OwnDecls;
  /// Of a coroutine, the promise and the parameters' copies: the frame's,
  /// which its end ends.
  llvm::DenseSet<const VarDecl *> FrameVariables;
  /// Whether an exception from \p Site goes to `unhandled_exception`: from
  /// the body, or from the initial suspension's `await_resume`.
  bool goesToUnhandled(const CChainSite &Site) const;
  /// Of a coroutine: where an exception thrown out of its body goes, its
  /// final suspension, its teardown.
  unsigned Unhandled = 0;
  unsigned FinalSuspend = 0;
  unsigned Teardown = 0;
  /// The parameter copies of a coroutine.
  llvm::DenseMap<const ParmVarDecl *, const VarDecl *> Copies;
  /// The context of the coroutine's body.
  unsigned BodyContext = 0;
  /// The resume registrations of the coroutine (CONTRACTS.md §1.C.5).
  std::vector<CRegistration> Registrations;
  void findRegistrations(const CoroutineBodyStmt *Body);
  const CRegistration *registrationOf(const LambdaExpr *Callback) const {
    for (const CRegistration &Each : Registrations)
      if (Each.Callback == Callback)
        return &Each;
    return nullptr;
  }
  /// Lowers the callback of \p Registration once, in a context of its own
  /// in \p Ctx at \p Anchor; then on to \p Next, or the destroy way.
  void spliceCallback(unsigned Ctx, const CRegistration &Registration,
                      const Stmt *Anchor, unsigned Next);
  /// After the `suspend` of \p Suspension: the splices of the
  /// registrations alive on every way there, before its resume.
  unsigned resumeSplices(unsigned Ctx, const CoroutineSuspendExpr *Suspension,
                         unsigned Resume, bool &bDeclared);
  unsigned registrationResume(unsigned Ctx,
                              const CoroutineSuspendExpr *Suspension,
                              unsigned Resume);
  llvm::DenseMap<const CoroutineSuspendExpr *, unsigned> RegistrationSplices;
  /// The promise calls of the `co_return`s.
  llvm::DenseSet<const CallExpr *> CoreturnCalls;
  /// Of each `await_resume` call, the function the await's operand calls
  /// directly (CInstruction::Awaited).
  llvm::DenseMap<const Expr *, const FunctionDecl *> AwaitedOf;
  /// Of each call a `co_await` awaits directly, the type of the await's
  /// operand (CInstruction::AwaitedOperandType).
  llvm::DenseMap<const Expr *, QualType> AwaitedCalls;
  /// The decisions of a first lowering, null in it.
  const CRegistrationDecisions *Decided = nullptr;
  /// Of the first lowering: each suspension a callback may run at, with the
  /// block its `suspend` ends.
  llvm::SmallVector<std::pair<const CoroutineSuspendExpr *, unsigned>, 8>
      SuspendBlocks;
  /// Decides, on the first lowering's IR, where the callbacks run.
  void decideRegistrations();
  /// The chain sites of each block.
  llvm::DenseMap<unsigned, llvm::SmallVector<unsigned, 1>> SitesOf;
};

// Contexts and graphs.

unsigned CLowering::context(EContext Kind, const Stmt *Anchor,
                            unsigned Parent) {
  CContext Made;
  Made.Kind = Kind;
  Made.Anchor = Anchor;
  Made.Parent = Parent;
  if (!Contexts.empty()) {
    Made.This = Contexts[Parent].This;
    Made.bParameterCopies = Contexts[Parent].bParameterCopies;
    Made.Instance = Contexts[Parent].Instance;
  }
  // One case per kind, no default (CContext::Instance).
  switch (Kind) {
  case EContext::InlinedLambda:
  case EContext::StaticInitializer:
  case EContext::Finally:
    Made.Instance = Contexts.size();
    break;
  case EContext::Root:
  case EContext::DefaultArgument:
  case EContext::DefaultInitializer:
  case EContext::CoroutinePart:
  case EContext::Filler:
  case EContext::Binding:
    break;
  }
  IR.Contexts.push_back({Kind, Anchor, Parent});
  IR.Contexts.back().Instance = Made.Instance;
  Contexts.push_back(std::move(Made));
  if (const auto *Initializer = dyn_cast_or_null<CXXDefaultInitExpr>(Anchor))
    IR.Contexts.back().Declaration = Initializer->getField();
  return Contexts.size() - 1;
}

void CLowering::index(unsigned Ctx, const Stmt *Subtree) {
  // (What is above a statement can be told now where it wasn't.)
  UsesAbove.clear();
  if (!Subtree)
    return;
  const CEffectIndex *Index = nullptr;
  if (const auto It = IndexOf.find(Subtree); It != IndexOf.end())
    Index = It->second;
  else {
    Indexes.push_back(std::make_unique<CEffectIndex>(Subtree, Context));
    Index = Indexes.back().get();
    IndexOf[Subtree] = Index;
    suspensionRoles(Subtree);
  }
  Contexts[Ctx].Indexes.push_back(Index);
}

/// The options the graphs of the bodies lowered are built with.
static CFG::BuildOptions graphOptions(bool bTemporaries) {
  CFG::BuildOptions Options;
  Options.setAllAlwaysAdd();
  // The temporaries' ends are the lowering's, not the CFG's (LOWERING.md
  // §5.11).
  Options.AddImplicitDtors = bTemporaries;
  Options.AddTemporaryDtors = false;
  Options.OmitRepeatedSharedTemporaryDtors = true;
  Options.AddLifetime = bTemporaries;
  Options.AddInitializers = true;
  Options.AddCXXNewAllocator = true;
  Options.AddCXXDefaultInitExprInCtors = true;
  // A virtual base is made only by the most derived class's constructor.
  Options.AddVirtualBaseBranches = true;
  return Options;
}

std::unique_ptr<CFG> CLowering::graphOf(const Decl *Owner, const Stmt *Body,
                                        bool bTemporaries) {
  // buildFlowGraph's options, without its exception edges, which the
  // lowering makes for each instruction (LOWERING.md §5.6).
  const CFG::BuildOptions Options = graphOptions(bTemporaries);
  // Clang's graph has no
  // `@finally` (CFG.cpp builds none for a body with one): each `@try` with
  // one is built as the `@try` without it, its body starting with a marker
  // (a block of the graph is then in the body even when it is empty), and
  // the lowering splices the `@finally` on each way out of the body and the
  // handlers (LOWERING.md §5.14). The statement tree is put back as it was
  // right after the build (which asks for no parents).
  llvm::SmallVector<std::tuple<ObjCAtTryStmt *, Stmt *, Stmt *>, 2> Restore;
  {
    // (Each node once: the tree is a DAG, a suspension's operand is also in
    // its common expression.)
    llvm::SmallVector<const Stmt *, 32> Work{Body};
    llvm::DenseSet<const Stmt *> Seen;
    while (!Work.empty()) {
      const Stmt *S = Work.pop_back_val();
      if (!S || !Seen.insert(S).second)
        continue;
      // (A lambda's body is a graph of its own; its captures' initializers
      // are this one's.)
      if (const auto *Lambda = dyn_cast<LambdaExpr>(S)) {
        for (const Expr *Init : Lambda->capture_inits())
          Work.push_back(Init);
        continue;
      }
      if (const auto *Try = dyn_cast<ObjCAtTryStmt>(S);
          Try && Try->getFinallyStmt())
        Restore.push_back({const_cast<ObjCAtTryStmt *>(Try),
                           const_cast<Stmt *>(Try->getTryBody()),
                           const_cast<ObjCAtFinallyStmt *>(
                               Try->getFinallyStmt())});
      for (const Stmt *Child : S->children())
        Work.push_back(Child);
    }
  }
  for (const auto &[Try, TryBody, Finally] : Restore) {
    auto &[Marker, Wrapped] = FinallyMarkers[Try];
    if (!Marker) {
      Marker = IntegerLiteral::Create(Context, llvm::APInt(32, 0),
                                      Context.IntTy, TryBody->getBeginLoc());
      Stmt *Parts[] = {Marker, TryBody};
      Wrapped = CompoundStmt::Create(Context, Parts, FPOptionsOverride(),
                                     TryBody->getBeginLoc(),
                                     TryBody->getEndLoc());
      MarkerSet.insert(Marker);
    }
    Try->setTryBody(Wrapped);
    Try->setFinallyStmt(nullptr);
  }
  std::unique_ptr<CFG> Graph = buildGraph(Owner, Body, Context, Options);
  for (const auto &[Try, TryBody, Finally] : llvm::reverse(Restore)) {
    Try->setTryBody(TryBody);
    Try->setFinallyStmt(Finally);
  }
  // A part of the root clang can't build a graph for (an in-place lambda's
  // body, an expression): the root fails, whatever its fallback lowered
  // there (CONTRACTS.md §2.5.0 after the seventh audit: never analysed in
  // part without a word).
  if (!Graph)
    bGraphFailed = true;
  return Graph;
}

/// The data member a constant pointer to data member \p Pointer designates (a
/// field, or a member of an anonymous struct or union), when it is a member of
/// the class the pointer is a member pointer of or of a base of it; null when
/// \p Pointer isn't a constant expression without side effects, is null,
/// names a member function, or was converted from a derived class's member.
static const ValueDecl *constantMemberPointerField(const Expr *Pointer,
                                                   const ASTContext &Context) {
  if (Pointer->isValueDependent() || Pointer->isTypeDependent())
    return nullptr;
  Expr::EvalResult Result;
  if (!Pointer->EvaluateAsRValue(Result, Context) || Result.HasSideEffects ||
      !Result.Val.isMemberPointer() ||
      Result.Val.isMemberPointerToDerivedMember())
    return nullptr;
  const ValueDecl *Member = Result.Val.getMemberPointerDecl();
  return isa_and_nonnull<FieldDecl, IndirectFieldDecl>(Member) ? Member
                                                               : nullptr;
}

/// Of \p Parent, an evaluation of operands the language doesn't sequence
/// (C++17), the operand \p Child is: its index, or -1 when \p Child is
/// sequenced against the other operands (a callee, an object a member
/// function is called on, a sequenced operator's operand, braces).
static int unsequencedOperand(const Stmt *Parent, const Stmt *Child) {
  auto IndexIn = [&](llvm::ArrayRef<const Expr *> Operands) {
    for (unsigned i = 0; i < Operands.size(); ++i)
      if (Operands[i] == Child)
        return static_cast<int>(i);
    return -1;
  };
  if (const auto *Operator = dyn_cast<CXXOperatorCallExpr>(Parent)) {
    // Operator notation follows the built-in operator's sequencing.
    switch (Operator->getOperator()) {
    case OO_Equal:
    case OO_PlusEqual:
    case OO_MinusEqual:
    case OO_StarEqual:
    case OO_SlashEqual:
    case OO_PercentEqual:
    case OO_CaretEqual:
    case OO_AmpEqual:
    case OO_PipeEqual:
    case OO_LessLessEqual:
    case OO_GreaterGreaterEqual:
    case OO_LessLess:
    case OO_GreaterGreater:
    case OO_AmpAmp:
    case OO_PipePipe:
    case OO_Comma:
    case OO_ArrowStar:
      return -1;
    // The object called or indexed is sequenced before the arguments, which
    // aren't among themselves, a subscript's either ([expr.sub] of C++23).
    case OO_Subscript:
    case OO_Call: {
      llvm::SmallVector<const Expr *, 4> Arguments;
      for (unsigned i = 1; i < Operator->getNumArgs(); ++i)
        Arguments.push_back(Operator->getArg(i));
      return IndexIn(Arguments);
    }
    default:
      break;
    }
  }
  if (const auto *Call = dyn_cast<CallExpr>(Parent))
    return IndexIn(llvm::ArrayRef<const Expr *>(Call->getArgs(),
                                                Call->getNumArgs()));
  if (const auto *Construct = dyn_cast<CXXConstructExpr>(Parent)) {
    if (Construct->isListInitialization())
      return -1;
    return IndexIn(llvm::ArrayRef<const Expr *>(Construct->getArgs(),
                                                Construct->getNumArgs()));
  }
  if (const auto *New = dyn_cast<CXXNewExpr>(Parent)) {
    llvm::SmallVector<const Expr *, 4> Operands(New->placement_arguments());
    if (New->hasInitializer())
      Operands.push_back(New->getInitializer());
    return IndexIn(Operands);
  }
  if (const auto *Binary = dyn_cast<BinaryOperator>(Parent)) {
    if (Binary->isLogicalOp() || Binary->isCommaOp() ||
        Binary->isAssignmentOp() || Binary->isShiftOp() ||
        Binary->isPtrMemOp())
      return -1;
    return Child == Binary->getLHS() ? 0 : Child == Binary->getRHS() ? 1 : -1;
  }
  return -1;
}

void CLowering::sequencing(unsigned Ctx, const Stmt *Source,
                           CInstruction &Made) {
  // Up the uses from the instruction's statement, through the contexts it is
  // evaluated in (an inlined lambda's call, a splice's use).
  // (Those that say nothing are gone past once: each instruction of a chain of calls
  // would go up all of it.)
  llvm::SmallVector<std::pair<unsigned, const Stmt *>, 8> Path;
  const auto Reached = [&](unsigned In, const Stmt *At) {
    for (const auto &Each : Path)
      UsesAbove.try_emplace(Each, std::make_pair(In, At));
    Path.clear();
  };
  const Stmt *At = Source;
  for (unsigned In = Ctx; At;) {
    if (const auto Known = UsesAbove.find({In, At}); Known != UsesAbove.end()) {
      const auto [AboveIn, Above] = Known->second;
      Reached(AboveIn, Above);
      In = AboveIn;
      At = Above;
    }
    const CEffectIndex::CUse *Use = useOf(In, At);
    if (!Use || !Use->Parent) {
      if (!In || Contexts[In].Kind == EContext::Root) {
        Reached(In, At);
        break;
      }
      Path.push_back({In, At});
      At = Contexts[In].Anchor;
      In = Contexts[In].Parent;
      continue;
    }
    if (const int Operand = unsequencedOperand(Use->Parent, At); Operand >= 0) {
      Reached(In, At);
      const auto [It, bNew] = Groups.try_emplace(
          {In, Use->Parent}, static_cast<unsigned>(Groups.size() + 1));
      Made.Unsequenced.push_back({It->second, static_cast<unsigned>(Operand)});
    } else
      Path.push_back({In, At});
    At = Use->Parent;
  }
}

CInstruction &CLowering::emit(EOp Op, unsigned Ctx, const Stmt *Source) {
  // Made in place (an instruction is large); a block's first takes room for
  // several.
  auto &Instructions = IR.Blocks[Current].Instructions;
  if (Instructions.capacity() == 0)
    Instructions.reserve(8);
  CInstruction &Made = Instructions.emplace_back();
  Made.Op = Op;
  Made.Source = Source;
  Made.Anchor = anchorOf(Ctx, Source);
  Made.Context = Ctx;
  Made.bSuspending = Suspending != nullptr;
  sequencing(Ctx, Source, Made);
  return Made;
}

unsigned CLowering::emitResult(EOp Op, unsigned Ctx, const Stmt *Source,
                               bool bPlaces, COperand Target,
                               llvm::ArrayRef<COperand> Operands,
                               const Decl *Declaration, uint8_t Kind) {
  const unsigned Register = IR.registerOf(Source, bPlaces);
  CInstruction &Made = emit(Op, Ctx, Source);
  Made.Result = Register;
  Made.Target = Target;
  Made.Operands.assign(Operands.begin(), Operands.end());
  Made.Declaration = Declaration;
  Made.Kind = Kind;
  return Register;
}

void CLowering::endWith(llvm::ArrayRef<CEdge> Successors,
                        ETerminator Terminator, COperand Condition,
                        const Stmt *TerminatorStmt) {
  CBlock &Block = IR.Blocks[Current];
  Block.Terminator = Terminator;
  Block.Condition = Condition;
  Block.TerminatorStmt = TerminatorStmt;
  Block.Successors.assign(Successors.begin(), Successors.end());
}

void CLowering::jump(unsigned To) {
  endWith({{To, EEdge::Normal}});
  Current = To;
}

std::vector<CFGElement> CLowering::languageOrder(const CFGBlock &Block) const {
  std::vector<CFGElement> Elements(Block.begin(), Block.end());
  CElementsOf At;
  // The operands the language orders otherwise than the CFG: of a built-in
  // compound assignment, the right first (N17); of a lambda, its captures
  // in the closure's member order.
  for (unsigned iElement = 0; iElement < Elements.size(); ++iElement) {
    const auto Statement = Elements[iElement].getAs<CFGStmt>();
    if (!Statement)
      continue;
    llvm::SmallVector<const Stmt *, 4> Order;
    if (const auto *Assign =
            dyn_cast<CompoundAssignOperator>(Statement->getStmt()))
      Order = {Assign->getRHS(), Assign->getLHS()};
    else if (const auto *Lambda = dyn_cast<LambdaExpr>(Statement->getStmt()))
      for (const Expr *Init : Lambda->capture_inits())
        if (Init)
          Order.push_back(Init);
    if (Order.size() < 2)
      continue;
    // (Once for the block: it can have a closure in every statement.)
    if (At.empty())
      for (unsigned i = 0; i < Elements.size(); ++i)
        if (const auto Each = Elements[i].getAs<CFGStmt>())
          At[Each->getStmt()].push_back(i);
    reorderOperands(Elements, At, iElement, Order);
  }
  // The loops whose end declaration is in the block.
  llvm::SmallVector<const CXXForRangeStmt *, 2> Loops;
  for (const CFGElement &Element : Elements)
    if (const auto Statement = Element.getAs<CFGStmt>())
      if (const CXXForRangeStmt *Loop = RangeLoops.lookup(Statement->getStmt()))
        Loops.push_back(Loop);
  if (Loops.empty())
    return Elements;
  auto Index = [&](const Stmt *S) -> int {
    for (unsigned iElement = 0; iElement < Elements.size(); ++iElement)
      if (const auto Statement = Elements[iElement].getAs<CFGStmt>();
          Statement && Statement->getStmt() == S)
        return iElement;
    return -1;
  };
  // The statements under \p Root, to tell its elements.
  auto Under = [](const Stmt *Root) {
    llvm::DenseSet<const Stmt *> Found;
    llvm::SmallVector<const Stmt *, 16> Work{Root};
    while (!Work.empty()) {
      const Stmt *S = Work.pop_back_val();
      if (!S || !Found.insert(S).second)
        continue;
      if (const auto *Declaration = dyn_cast<DeclStmt>(S))
        for (const Decl *Declared : Declaration->decls())
          if (const auto *Variable = dyn_cast<VarDecl>(Declared))
            Work.push_back(Variable->getInit());
      for (const Stmt *Child : S->children())
        Work.push_back(Child);
    }
    return Found;
  };
  for (const CXXForRangeStmt *Loop : Loops) {
    const int End = Index(Loop->getEndStmt());
    const int Begin = Index(Loop->getBeginStmt());
    if (End < 0 || Begin < 0 || End > Begin)
      continue;
    // Each span: the elements of the declaration and its initializer.
    const llvm::DenseSet<const Stmt *> OfEnd = Under(Loop->getEndStmt());
    int First = End;
    while (First > 0) {
      const auto Statement = Elements[First - 1].getAs<CFGStmt>();
      if (!Statement || !OfEnd.contains(Statement->getStmt()))
        break;
      --First;
    }
    std::rotate(Elements.begin() + First, Elements.begin() + End + 1,
                Elements.begin() + Begin + 1);
  }
  return Elements;
}

void CLowering::reorderOperands(std::vector<CFGElement> &Elements,
                                CElementsOf &At, unsigned Parent,
                                llvm::ArrayRef<const Stmt *> Order) const {
  // The elements before the parent that are of each operand, put in the
  // language's order in the positions they had; only when no operand has a
  // way of its own (a conditional, a logical operator, a statement
  // expression), so that each is wholly in this block.
  llvm::SmallVector<llvm::DenseSet<const Stmt *>, 4> Under;
  for (const Stmt *Operand : Order) {
    llvm::DenseSet<const Stmt *> Found;
    llvm::SmallVector<const Stmt *, 16> Work{Operand};
    while (!Work.empty()) {
      const Stmt *S = Work.pop_back_val();
      if (!S || !Found.insert(S).second)
        continue;
      if (isa<AbstractConditionalOperator, StmtExpr, LambdaExpr>(S) ||
          (isa<BinaryOperator>(S) && cast<BinaryOperator>(S)->isLogicalOp()))
        return;
      for (const Stmt *Child : S->children())
        Work.push_back(Child);
    }
    Under.push_back(std::move(Found));
  }
  // (Each of the first operand it is of.)
  llvm::DenseSet<unsigned> Taken;
  llvm::SmallVector<unsigned, 8> Positions, From;
  for (const llvm::DenseSet<const Stmt *> &Operand : Under) {
    const size_t nBefore = From.size();
    for (const Stmt *Each : Operand)
      if (const auto Found = At.find(Each); Found != At.end())
        for (const unsigned Position : Found->second)
          if (Position < Parent && Taken.insert(Position).second)
            From.push_back(Position);
    std::sort(From.begin() + nBefore, From.end());
  }
  Positions = From;
  llvm::sort(Positions);
  if (Positions == From)
    return;
  llvm::SmallVector<CFGElement, 8> Moved;
  for (const unsigned Each : From)
    Moved.push_back(Elements[Each]);
  for (unsigned i = 0; i < Positions.size(); ++i)
    Elements[Positions[i]] = Moved[i];
  // (One that is an element again after the parent stays there.)
  for (const CFGElement &Each : Moved)
    llvm::erase_if(At[Each.castAs<CFGStmt>().getStmt()],
                   [&](unsigned Position) { return Taken.contains(Position); });
  for (unsigned i = 0; i < Positions.size(); ++i) {
    auto &Of = At[Moved[i].castAs<CFGStmt>().getStmt()];
    Of.insert(llvm::upper_bound(Of, Positions[i]), Positions[i]);
  }
}

/// The declarations whose code the root being lowered on this thread is
/// made of (its owner, the call operators of the lambdas it inlines): which
/// of the parents of a shared node is the root's (set by CLowering::run).
static thread_local const llvm::DenseSet<const Decl *> *RootDecls = nullptr;

/// Calls \p Each with the declarations \p Node is in, itself included, from the
/// inside, up to and including the first function, while it returns true.
static void eachDeclAround(DynTypedNode Node, ASTContext &Context,
                           llvm::function_ref<bool(const Decl *)> Each) {
  while (true) {
    if (const auto *D = Node.get<Decl>();
        D && (!Each(D) || isa<FunctionDecl, BlockDecl, ObjCMethodDecl>(D)))
      return;
    const auto Up = parentsOf(Context, Node);
    if (Up.empty())
      return;
    Node = Up[0];
  }
}

namespace {
/// Of each node that many instantiations of a template share, by the node and
/// the traversal its parents are asked in, the first of its parents that is in
/// each declaration (eachDeclAround). Made of the parents it had, all of them:
/// \p Parents and \p nParents tell that they are the same still.
struct CSharedNodes {
  struct CShared {
    const DynTypedNode *Parents = nullptr;
    size_t nParents = 0;
    llvm::DenseMap<const Decl *, unsigned> In;
  };
  llvm::DenseMap<std::pair<const void *, unsigned>, CShared> Of;
};
} // namespace

/// The first of \p Parents, those of \p Node, that is in the root's own code:
/// the first declaration its parents reach is one the root is made of.
static const DynTypedNode *rootParent(const DynTypedNode &Node,
                                      const DynTypedNodeList &Parents,
                                      ASTContext &Context) {
  // One of many instantiations is found by its declarations: each of them is a
  // root that asks for its own.
  constexpr size_t nMany = 8;
  if (Parents.size() < nMany || Parents.size() < RootDecls->size() ||
      !Node.getMemoizationData()) {
    for (const DynTypedNode &Each : Parents) {
      bool bRoot = false;
      eachDeclAround(Each, Context, [&](const Decl *D) {
        bRoot = RootDecls->contains(D);
        return !bRoot;
      });
      if (bRoot)
        return &Each;
    }
    return nullptr;
  }
  CSharedNodes::CShared &Shared =
      astCache<CSharedNodes>(Context)
          .Of[{Node.getMemoizationData(),
               Context.getParentMapContext().getTraversalKind()}];
  if (Shared.Parents != Parents.begin() || Shared.nParents != Parents.size()) {
    Shared.Parents = Parents.begin();
    Shared.nParents = Parents.size();
    Shared.In.clear();
    for (unsigned i = 0; i < Parents.size(); ++i)
      eachDeclAround(Parents[i], Context, [&](const Decl *D) {
        Shared.In.try_emplace(D, i);
        return true;
      });
  }
  unsigned First = Parents.size();
  for (const Decl *D : *RootDecls)
    if (const auto Found = Shared.In.find(D); Found != Shared.In.end())
      First = std::min(First, Found->second);
  return First < Parents.size() ? &Parents[First] : nullptr;
}

/// The parent of \p Node, of its \p Parents: of one a template's instantiation
/// shares with its pattern (clang keeps a subexpression that doesn't depend on
/// the arguments), the instantiation's, the last that isn't dependent.
static DynTypedNode parentOf(const DynTypedNode &Node,
                             const DynTypedNodeList &Parents,
                             ASTContext &Context) {
  if (Parents.size() == 1)
    return Parents[0];
  if (RootDecls)
    if (const DynTypedNode *Own = rootParent(Node, Parents, Context))
      return *Own;
  for (unsigned i = Parents.size(); i-- > 0;) {
    const auto *E = Parents[i].get<Expr>();
    if (!E || !E->isInstantiationDependent())
      return Parents[i];
  }
  return Parents[Parents.size() - 1];
}

/// The parent of \p Node for the walk of a view's formation (parentOf).
static DynTypedNode formationParent(const DynTypedNode &Node,
                                    ASTContext &Context) {
  const auto Parents = parentsOf(Context, Node);
  if (Parents.empty())
    return DynTypedNode();
  return parentOf(Node, Parents, Context);
}

/// Whether the number \p Number is a constant zero (a `ptradd` by it is no
/// step).
static bool constantZero(const Expr *Number, const ASTContext &Context) {
  if (Number->isValueDependent())
    return false;
  const std::optional<llvm::APSInt> Known =
      Number->getIntegerConstantExpr(Context);
  return Known && Known->isZero();
}

/// Whether \p Child is in a position of \p S that discards its value.
static bool discardsChild(const Stmt *S, const Stmt *Child) {
  if (!S || !Child)
    return false;
  if (isa<CompoundStmt>(S))
    return true;
  if (const auto *If = dyn_cast<IfStmt>(S))
    return Child == If->getThen() || Child == If->getElse();
  if (const auto *While = dyn_cast<WhileStmt>(S))
    return Child == While->getBody();
  if (const auto *Do = dyn_cast<DoStmt>(S))
    return Child == Do->getBody();
  if (const auto *For = dyn_cast<ForStmt>(S))
    return Child == For->getBody() || Child == For->getInit() ||
           Child == For->getInc();
  if (const auto *Range = dyn_cast<CXXForRangeStmt>(S))
    return Child == Range->getBody() || Child == Range->getInc();
  if (const auto *Switch = dyn_cast<SwitchStmt>(S))
    return Child == Switch->getBody();
  if (const auto *Case = dyn_cast<SwitchCase>(S))
    return Child == Case->getSubStmt();
  if (const auto *Label = dyn_cast<LabelStmt>(S))
    return Child == Label->getSubStmt();
  return false;
}

namespace {

/// THE condition of a const view (CONTRACTS.md §2.5.0, 2026-12-03; SOLVER.md
/// §9): a view of the declaration an expression names is const only where the
/// walk from that expression through its parents (of a slot's or a
/// collection's uses) meets one of the exemptions below; nothing else makes a
/// view const.
class COldFormation {
public:
  /// \p Root: the declaration whose code is judged (its body, member
  /// initializers or initializer), for the parents the translation unit's
  /// parent map doesn't have.
  explicit COldFormation(ASTContext &Context, const Decl *Root = nullptr)
      : Root(Root), Context(Context) {}

  /// Whether the view of \p Declared that \p E (naming it) forms is const.
  bool isConst(const Expr *E, const ValueDecl *Declared) {
    const QualType Type = Declared->getType().getNonReferenceType();
    return walk(E, Declared, Type->isRecordType(),
                staticStorageOfDeclaration(Declared) ||
                    staticStorageArray(Declared));
  }

  /// Whether the view of a slot that the call \p Call gives (a reference to
  /// it) forms where the call is, is const: walked from the call as from a
  /// name of an annotated pointer.
  bool isConstSlotResult(const Expr *Call) {
    return walk(Call, nullptr, false, false);
  }

  /// Whether the view of a slot the call \p Call gives, not const, is itself
  /// what a cast to `void` discards.
  bool discardedSlotResult(const Expr *Call) {
    Decided = nullptr;
    return !isConstSlotResult(Call) && Decided && discardedFrom();
  }

  /// Of the last isConst that reached `formsView`: the parent it decided at,
  /// and the view as that parent has it.
  const Stmt *Decided = nullptr;
  const Stmt *DecidedFrom = nullptr;

private:
  /// The walk from \p E up through its parents, of a slot or of a
  /// collection; \p bStatic: of a DMibStaticStorage declaration.
  bool walk(const Expr *E, const ValueDecl *Declared, bool bCollection,
            bool bStatic) {
    const Stmt *At = E;
    // A use climbed from more than 32 times forms a view that isn't const.
    for (int Depth = 0; Depth <= 32; ++Depth) {
      const DynTypedNode Parent = up(DynTypedNode::create(*At));
      if (const auto *Variable = Parent.get<VarDecl>()) {
        // The hidden range of a range-for over a collection: const, or a
        // loop variable that holds by value, loaded from the element, what
        // the collection stores.
        if (bCollection)
          if (const CXXForRangeStmt *Range = rangeOf(Variable))
            return cast<Expr>(At)->getType().isConstQualified() ||
                   storedByValue(Range->getLoopVariable(),
                                 creditedEntriesOf(Declared), Context);
        // (Of an array of pointers declared so, a loop variable that holds a
        // pointer by value, or a reference to const.)
        if (staticStorageArray(Declared))
          if (const CXXForRangeStmt *Range = rangeOf(Variable)) {
            const QualType Each = Range->getLoopVariable()->getType();
            return !Each->isReferenceType() ||
                   Each.getNonReferenceType().isConstQualified();
          }
        return Variable->getType()->isReferenceType() &&
               Variable->getType().getNonReferenceType().isConstQualified();
      }
      const Stmt *P = Parent.get<Stmt>();
      if (!P)
        return false;
      if (const auto *Up = dyn_cast<Expr>(P);
          Up && Up->isInstantiationDependent())
        return true;
      if (unevaluated(At) || discardsChild(P, At))
        return true;
      if (isa<ParenExpr, ExprWithCleanups, ConstantExpr>(P)) {
        At = P;
        continue;
      }
      // An element of an array of pointers declared so (staticStorageArray) is
      // the slot; the array as a pointer to its elements is a view of them,
      // const where they are.
      if (staticStorageArray(Declared)) {
        if (const auto *Element = dyn_cast<ArraySubscriptExpr>(P);
            Element && Element->getBase() == At) {
          At = P;
          continue;
        }
        if (const auto *Decay = dyn_cast<ImplicitCastExpr>(P);
            Decay && Decay->getCastKind() == CK_ArrayToPointerDecay) {
          if (Decay->getType()->getPointeeType().isConstQualified())
            return true;
          const Stmt *Above = above(Decay);
          while (isa_and_nonnull<ParenExpr>(Above))
            Above = above(Above);
          if (const auto *Added = dyn_cast_or_null<ImplicitCastExpr>(Above);
              Added && Added->getCastKind() == CK_NoOp)
            return Added->getType()->getPointeeType().isConstQualified();
          if (!isa_and_nonnull<ArraySubscriptExpr>(Above))
            return false;
          At = Decay;
          continue;
        }
      }
      if (const auto *Conditional = dyn_cast<AbstractConditionalOperator>(P);
          Conditional && Conditional->isGLValue() &&
          Conditional->getCond() != At) {
        if (!bCollection) {
          const Stmt *Above = above(Conditional);
          while (isa_and_nonnull<ParenExpr>(Above))
            Above = above(Above);
          if (const auto *Assign = dyn_cast_or_null<BinaryOperator>(Above);
              Assign && Assign->isAssignmentOp() &&
              Assign->getLHS()->IgnoreParens() == Conditional)
            return false;
        }
        At = Conditional;
        continue;
      }
      if (const auto *Cast = dyn_cast<ImplicitCastExpr>(P)) {
        if (Cast->getCastKind() == CK_LValueToRValue)
          return true;
        if (Cast->getCastKind() == CK_NoOp ||
            (bCollection &&
             (Cast->getCastKind() == CK_DerivedToBase ||
              Cast->getCastKind() == CK_UncheckedDerivedToBase))) {
          if (Cast->getType().isConstQualified())
            return true;
          At = Cast;
          continue;
        }
        return false;
      }
      if (bCollection) {
        if (const auto *Member = dyn_cast<MemberExpr>(P)) {
          const auto *Method =
              dyn_cast<CXXMethodDecl>(Member->getMemberDecl());
          const Stmt *Above = Member;
          while (isa_and_nonnull<ParenExpr>(above(Above)))
            Above = above(Above);
          const auto *Call = dyn_cast_or_null<CXXMemberCallExpr>(above(Above));
          // A member function called on it: the collection's sinks judge it.
          return Method && Call && Call->getCallee() == Above;
        }
        if (const auto *Call = dyn_cast<CallExpr>(P)) {
          const auto *Method =
              dyn_cast_or_null<CXXMethodDecl>(Call->getDirectCallee());
          if (Method && receiverOf(Call, Method).Object == At)
            return true;
          if (isRecognisedMoveOrForward(Call)) {
            At = Call;
            continue;
          }
        }
        if (const auto *Unary = dyn_cast<UnaryOperator>(P);
            Unary && Unary->getOpcode() != UO_AddrOf)
          return false;
        Decided = P;
        DecidedFrom = At;
        return formsView(At, Parent);
      }
      if (const auto *Binary = dyn_cast<BinaryOperator>(P)) {
        if (Binary->getOpcode() == BO_Comma) {
          if (Binary->getLHS() == At)
            return true;
          At = Binary;
          continue;
        }
        if ((Binary->getOpcode() == BO_Assign ||
             (bStatic && (Binary->getOpcode() == BO_AddAssign ||
                          Binary->getOpcode() == BO_SubAssign))) &&
            Binary->getLHS() == At) {
          At = Binary;
          continue;
        }
        return false;
      }
      if (const auto *Unary = dyn_cast<UnaryOperator>(P)) {
        if (bStatic && Unary->isIncrementDecrementOp()) {
          if (!Unary->isPrefix())
            return true;
          At = Unary;
          continue;
        }
        if (Unary->getOpcode() != UO_AddrOf)
          return false;
      }
      if (const auto *Call = dyn_cast<CallExpr>(P);
          Call && isRecognisedMoveOrForward(Call)) {
        At = Call;
        continue;
      }
      Decided = P;
      DecidedFrom = At;
      return formsView(At, Parent);
    }
    return false;
  }

public:
  /// Whether the view \p E forms, not const, is discarded: what decides is a
  /// cast to `void`, or its address under one.
  bool discarded(const Expr *E, const ValueDecl *Declared) {
    Decided = nullptr;
    if (isConst(E, Declared) || !Decided)
      return false;
    return discardedFrom();
  }

private:
  /// Of the last walk that reached `formsView`: whether its view is discarded.
  bool discardedFrom() {
    // From the view itself, through what keeps the same value (its address,
    // a conversion, parentheses, an arm of a conditional, the right side of a
    // comma, the value of a statement expression), to a cast to `void`; never
    // past a call, an overloaded operator or anything else that is given the
    // view and whose own result is what is discarded.
    const Stmt *At = DecidedFrom;
    for (int Depth = 0; At && Depth < 64; ++Depth) {
      const Stmt *Up = above(At);
      if (!Up)
        return false;
      if (const auto *Cast = dyn_cast<ExplicitCastExpr>(Up))
        if (Cast->getCastKind() == CK_ToVoid)
          return true;
      if (const auto *Conditional = dyn_cast<AbstractConditionalOperator>(Up);
          Conditional && Conditional->getCond() == At)
        return false;
      if (const auto *Binary = dyn_cast<BinaryOperator>(Up);
          Binary && !(Binary->isCommaOp() && Binary->getRHS() == At))
        return false;
      if (const auto *Compound = dyn_cast<CompoundStmt>(Up)) {
        const Stmt *Statement = above(Compound);
        if (!isa_and_nonnull<StmtExpr>(Statement) ||
            Compound->body_back() != At)
          return false;
        At = Statement;
        continue;
      }
      // (`__builtin_addressof`, the address as `&` is.)
      if (const auto *Call = dyn_cast<CallExpr>(Up);
          Call && Call->getBuiltinCallee() == Builtin::BI__builtin_addressof) {
        At = Up;
        continue;
      }
      if (!isa<ParenExpr, CastExpr, AbstractConditionalOperator, BinaryOperator,
               UnaryOperator, ExprWithCleanups, ConstantExpr>(Up))
        return false;
      if (const auto *Unary = dyn_cast<UnaryOperator>(Up);
          Unary && Unary->getOpcode() != UO_AddrOf)
        return false;
      At = Up;
    }
    return false;
  }

private:
  /// The parent of \p Node: the one it has in the root's own code (its body,
  /// member initializers or initializer, as written: of a braced list its
  /// semantic form); else the translation unit's.
  DynTypedNode up(const DynTypedNode &Node) {
    if (!Root)
      return formationParent(Node, Context);
    if (!bOwnParents) {
      bOwnParents = true;
      // Each node with the first parent it is met under, entered once (a
      // node can be a child of several, as an awaited operand is).
      std::function<void(const Stmt *)> Add = [&](const Stmt *S) {
        for (const Stmt *Child : S->children())
          if (Child &&
              OwnParents.try_emplace(Child, DynTypedNode::create(*S)).second)
            Add(Child);
        if (const auto *Statement = dyn_cast<DeclStmt>(S))
          for (const Decl *Declared : Statement->decls()) {
            OwnParents[Declared] = DynTypedNode::create(*S);
            if (const auto *Variable = dyn_cast<VarDecl>(Declared);
                Variable && Variable->getInit())
              OwnParents[Variable->getInit()] =
                  DynTypedNode::create(*Variable);
          }
      };
      if (const auto *Constructor = dyn_cast<CXXConstructorDecl>(Root))
        for (const CXXCtorInitializer *Init : Constructor->inits())
          if (Init->getInit())
            Add(Init->getInit());
      if (const Stmt *Body = Root->getBody())
        Add(Body);
      else if (const auto *Variable = dyn_cast<VarDecl>(Root);
                 Variable && Variable->getInit()) {
        OwnParents[Variable->getInit()] = DynTypedNode::create(*Variable);
        Add(Variable->getInit());
      } else if (const auto *Field = dyn_cast<FieldDecl>(Root);
                 Field && Field->getInClassInitializer())
        Add(Field->getInClassInitializer());
    }
    const void *Key = Node.get<Stmt>() ? static_cast<const void *>(Node.get<Stmt>())
                                       : static_cast<const void *>(Node.get<Decl>());
    const auto It = OwnParents.find(Key);
    return It == OwnParents.end() ? formationParent(Node, Context) : It->second;
  }
  const Decl *Root = nullptr;
  bool bOwnParents = false;
  llvm::DenseMap<const void *, DynTypedNode> OwnParents;
  /// The statement above \p S (a variable's: its declaration statement).
  const Stmt *above(const Stmt *S) {
    const DynTypedNode Parent = up(DynTypedNode::create(*S));
    if (Parent.get<VarDecl>())
      return up(Parent).get<Stmt>();
    return Parent.get<Stmt>();
  }
  const CXXForRangeStmt *rangeOf(const VarDecl *Variable) {
    const DynTypedNode Declaration = up(DynTypedNode::create(*Variable));
    const auto *Statement = Declaration.get<DeclStmt>();
    if (!Statement)
      return nullptr;
    const auto *Range = up(Declaration).get<CXXForRangeStmt>();
    return Range && Range->getRangeStmt() == Statement ? Range : nullptr;
  }
  bool unevaluated(const Stmt *S) {
    const Stmt *At = S;
    for (int Depth = 0; At && Depth < 256; ++Depth) {
      if (const auto *Trait = dyn_cast<UnaryExprOrTypeTraitExpr>(At);
          Trait && traitEvaluatesOperand(Trait))
        return false;
      if (isa<UnaryExprOrTypeTraitExpr, CXXNoexceptExpr, RequiresExpr>(At))
        return At != S;
      if (const auto *Typeid = dyn_cast<CXXTypeidExpr>(At);
          Typeid && At != S && !Typeid->isPotentiallyEvaluated())
        return true;
      At = above(At);
    }
    return false;
  }
  /// The innermost function \p S is in: a lambda's call operator, none of a
  /// block, else the function.
  const FunctionDecl *functionOf(const Stmt *S) {
    DynTypedNode Node = DynTypedNode::create(*S);
    for (int Depth = 0; Depth < 1024; ++Depth) {
      Node = up(Node);
      if (const auto *Lambda = Node.get<LambdaExpr>())
        return Lambda->getCallOperator();
      if (Node.get<BlockExpr>())
        return nullptr;
      if (const auto *Function = Node.get<FunctionDecl>())
        return Function;
      if (Node.get<Decl>() && !Node.get<VarDecl>() && !Node.get<DeclStmt>())
        return nullptr;
      if (!Node.get<Stmt>() && !Node.get<Decl>())
        return nullptr;
    }
    return nullptr;
  }
  static bool takesConst(const ParmVarDecl *Parameter) {
    const QualType Type = Parameter ? Parameter->getType() : QualType();
    return !Type.isNull() &&
           (!Type->isReferenceType() ||
            Type.getNonReferenceType().isConstQualified());
  }
  static const ParmVarDecl *boundParameter(const CallExpr *Call,
                                           const Expr *Argument) {
    llvm::SmallVector<const Expr *, 4> Arguments;
    if (const FunctionDecl *Target = bindActorCallArguments(Call, Arguments)) {
      for (unsigned i = 0; i < Arguments.size(); ++i)
        if (Arguments[i] == Argument)
          return Target->getParamDecl(i);
      return nullptr;
    }
    const FunctionDecl *Callee = Call->getDirectCallee();
    return Callee ? parameterOfArgument(Call, Callee, Argument) : nullptr;
  }
  /// `formsView`: what the first parent that isn't a step makes of it.
  bool formsView(const Stmt *E, const DynTypedNode &Parent) {
    auto NonConstReference = [](QualType Type) {
      return Type->isReferenceType() &&
             !Type.getNonReferenceType().isConstQualified();
    };
    if (const auto *Variable = Parent.get<VarDecl>())
      return Variable->getType()->isReferenceType() &&
             Variable->getType().getNonReferenceType().isConstQualified();
    const Stmt *P = Parent.get<Stmt>();
    if (!P)
      return false;
    if (const auto *Lambda = dyn_cast<LambdaExpr>(P)) {
      for (const auto &[Capture, Init] :
           llvm::zip(Lambda->captures(), Lambda->capture_inits())) {
        if (Init != E)
          continue;
        if (Capture.getCaptureKind() == LCK_ByRef &&
            !inPlaceOperator(Lambda, Context))
          return false;
        const auto *Variable = Capture.capturesVariable()
                                   ? dyn_cast<VarDecl>(Capture.getCapturedVar())
                                   : nullptr;
        return !(Variable && Variable->isInitCapture() &&
                 NonConstReference(Variable->getType()));
      }
      return true;
    }
    if (const auto *Call = dyn_cast<CallExpr>(P))
      return takesConst(boundParameter(Call, cast<Expr>(E)));
    if (const auto *Construct = dyn_cast<CXXConstructExpr>(P)) {
      for (unsigned i = 0; i < Construct->getNumArgs(); ++i)
        if (Construct->getArg(i) == E && Construct->getConstructor() &&
            i < Construct->getConstructor()->getNumParams()) {
          const QualType Type =
              Construct->getConstructor()->getParamDecl(i)->getType();
          return Type->isReferenceType() &&
                 Type.getNonReferenceType().isConstQualified();
        }
      return false;
    }
    if (const auto *Unary = dyn_cast<UnaryOperator>(P);
        Unary && Unary->getOpcode() == UO_AddrOf) {
      const auto *Cast = dyn_cast_or_null<ImplicitCastExpr>(above(Unary));
      return Cast && Cast->getCastKind() == CK_NoOp &&
             Cast->getType()->isPointerType() &&
             Cast->getType()->getPointeeType().isConstQualified();
    }
    if (const auto *Return = dyn_cast<ReturnStmt>(P)) {
      const FunctionDecl *Function = functionOf(Return);
      return !(Function && NonConstReference(Function->getReturnType()));
    }
    if (const auto *Return = dyn_cast<CoreturnStmt>(P)) {
      const FunctionDecl *Function = functionOf(Return);
      const QualType Given =
          Function ? declaredResultType(Function) : QualType();
      return !(!Given.isNull() && NonConstReference(Given));
    }
    if (const auto *Cast = dyn_cast<ExplicitCastExpr>(P))
      return Cast->getTypeAsWritten()->isVoidType() ||
             (Cast->getTypeAsWritten()->isReferenceType() &&
              Cast->getTypeAsWritten()
                  .getNonReferenceType()
                  .isConstQualified());
    return isa<UnaryExprOrTypeTraitExpr, CXXNoexceptExpr>(P);
  }
  ASTContext &Context;
};

/// Whether \p Declared carries one of this work's annotations.
bool annotatedDeclaration(const Decl *Declared) {
  if (!Declared)
    return false;
  for (const auto *Annotation : Declared->specific_attrs<AnnotateAttr>())
    if (Annotation->getAnnotation().starts_with("malterlib-"))
      return true;
  return false;
}

} // namespace

llvm::ArrayRef<const Stmt *> CLowering::triesOf(const Stmt *S) const {
  if (!S)
    return {};
  // The parents as the AST has them, implicit nodes included, whatever the
  // check's traversal is.
  TraversalKindScope AsIs(Context, TK_AsIs);
  // Up to one that is known: each statement on the way, and the `try` that what is
  // above it is in the block of, or null.
  llvm::SmallVector<std::pair<const Stmt *, const Stmt *>, 8> Path;
  if (TriesAround.empty())
    TriesAround.emplace_back();
  unsigned Of = 0;
  DynTypedNode Node = DynTypedNode::create(*S);
  const Stmt *Child = S;
  while (true) {
    if (Path.empty() || Path.back().first != Child) {
      if (const auto Known = TriesAroundOf.find(Child);
          Known != TriesAroundOf.end()) {
        Of = Known->second;
        break;
      }
      Path.push_back({Child, nullptr});
    }
    const auto Parents = parentsOf(Context, Node);
    if (Parents.empty())
      break;
    Node = parentOf(Node, Parents, Context);
    const auto *Parent = Node.get<Stmt>();
    if (!Parent) {
      if (Node.get<Decl>() && !Node.get<VarDecl>())
        break;
      continue;
    }
    if (const auto *Try = dyn_cast<CXXTryStmt>(Parent);
        Try && Child == Try->getTryBlock())
      Path.back().second = Try;
    // An `@try`: from its body, its dispatch; from a handler
    // of one with an `@finally`, that `@finally`, which runs on the way out
    // and throws on (LOWERING.md §5.14).
    if (const auto *Try = dyn_cast<ObjCAtTryStmt>(Parent)) {
      if (Child == Try->getTryBody())
        Path.back().second = Try;
      else if (isa<ObjCAtCatchStmt>(Child) && Try->getFinallyStmt())
        Path.back().second = Try->getFinallyStmt();
    }
    Child = Parent;
  }
  for (const auto &[Each, Try] : llvm::reverse(Path)) {
    if (Try) {
      llvm::SmallVector<const Stmt *, 2> Tries{Try};
      Tries.append(TriesAround[Of].begin(), TriesAround[Of].end());
      Of = TriesAround.size();
      TriesAround.push_back(std::move(Tries));
    }
    TriesAroundOf.try_emplace(Each, Of);
  }
  return TriesAround[Of];
}

/// The statement whose CFG element ends the full expression \p At: past
/// the nodes the CFG doesn't make elements of.
static const Stmt *endKey(const Stmt *At) {
  while (const auto *E = dyn_cast_or_null<Expr>(At))
    if (const auto *Full = dyn_cast<FullExpr>(E))
      At = Full->getSubExpr();
    else if (const auto *Parens = dyn_cast<ParenExpr>(E))
      At = Parens->getSubExpr();
    else
      break;
  return At;
}

/// Of a temporary made by \p Made: whether a reference variable of
/// automatic storage extends it, which; else the statement whose element
/// ends its full expression, and whether it is made only on some paths of
/// it. \p Initializer: the full expression is a constructor initializer's
/// or a default member initializer's, which ends at its CFGInitializer.
struct CFullExpressionEnd {
  const VarDecl *Extending = nullptr;
  bool bStatic = false;
  const Stmt *At = nullptr;
  bool bMaybe = false;
  /// Where the walk left the subtree with no parent (a splice's top), to go
  /// on from its context's anchor.
  bool bLeft = false;
  /// Of a variable's initializer, the variable: the CFG has a declaration
  /// of each declarator of a declaration statement of its own.
  const VarDecl *Variable = nullptr;
};

static CFullExpressionEnd fullExpressionEnd(const Stmt *Made,
                                            ASTContext &Context, bool bMaybe,
                                            const Stmt *Top,
                                            bool bExtension = true) {
  CFullExpressionEnd End;
  End.bMaybe = bMaybe;
  TraversalKindScope AsIs(Context, TK_AsIs);
  // Extended: through the nodes that are the same object, to a
  // materialization a variable extends. One an init-capture extends lives
  // as long as the closure: with the variable the closure initializes, or
  // to the end of the closure's full expression.
  bool bClosure = false;
  for (const Stmt *At = Made; At && bExtension;) {
    if (const auto *Temporary = dyn_cast<MaterializeTemporaryExpr>(At))
      if (const auto *Variable =
              dyn_cast_or_null<VarDecl>(Temporary->getExtendingDecl())) {
        if (Variable->isInitCapture()) {
          bClosure = true;
          break;
        }
        // A default argument bound to its reference parameter lives to the
        // end of the full expression of the call.
        if (isa<ParmVarDecl>(Variable))
          break;
        if (Variable->hasLocalStorage()) {
          End.Extending = Variable;
          // Made only on some paths of the initializer: an arm, a
          // suspension's await_suspend.
          End.bMaybe |=
              fullExpressionEnd(Made, Context, false, Top, false).bMaybe;
        } else
          End.bStatic = true;
        return End;
      }
    const auto Parents = parentsOf(Context, *At);
    if (Parents.empty())
      break;
    const auto *Parent =
        parentOf(DynTypedNode::create(*At), Parents, Context).get<Expr>();
    if (!Parent)
      break;
    const auto *Cast = dyn_cast<CastExpr>(Parent);
    if (!(isa<CXXBindTemporaryExpr, MaterializeTemporaryExpr, ParenExpr>(
              Parent) ||
          (Cast && (Cast->getCastKind() == CK_NoOp ||
                    Cast->getCastKind() == CK_DerivedToBase ||
                    Cast->getCastKind() == CK_UncheckedDerivedToBase))))
      break;
    At = Parent;
  }
  // The full expression: up through the expressions, an arm of `?:` or the
  // right of `&&` / `||` making it conditional.
  const Stmt *Child = Made;
  DynTypedNode Node = DynTypedNode::create(*Made);
  while (true) {
    const auto Parents = Child == Top && Node.get<Stmt>() == Top
                             ? DynTypedNodeList(Node)
                             : parentsOf(Context, Node);
    if (Child == Top && Node.get<Stmt>() == Top) {
      End.bLeft = true;
      End.At = Child;
      return End;
    }
    if (Parents.empty()) {
      End.bLeft = true;
      End.At = Child;
      return End;
    }
    Node = parentOf(Node, Parents, Context);
    if (const auto *Parent = Node.get<Expr>()) {
      if (const auto *Conditional = dyn_cast<ConditionalOperator>(Parent))
        End.bMaybe |= Child != Conditional->getCond();
      if (const auto *Binary = dyn_cast<BinaryConditionalOperator>(Parent))
        End.bMaybe |= Child == Binary->getFalseExpr();
      if (const auto *Logical = dyn_cast<BinaryOperator>(Parent);
          Logical && Logical->isLogicalOp())
        End.bMaybe |= Child == Logical->getRHS();
      // A suspension's await_suspend runs only when it isn't ready.
      if (const auto *Suspension = dyn_cast<CoroutineSuspendExpr>(Parent))
        End.bMaybe |= Child == Suspension->getSuspendExpr();
      Child = Parent;
      continue;
    }
    if (const auto *Variable = Node.get<VarDecl>()) {
      // An init-capture is a part of its lambda's closure, which is made in
      // the lambda's full expression.
      if (Variable->isInitCapture())
        continue;
      // The closure an extended array is a capture of, held by a variable.
      if (bClosure) {
        if (Variable->hasLocalStorage())
          End.Extending = Variable;
        else
          End.bStatic = true;
        return End;
      }
      // A variable's initializer ends with its declaration; in C++23 the
      // range of a range-based `for` extends what its initializer makes.
      for (const auto &Each : parentsOf(Context, *Variable))
        if (const auto *Declaration = Each.get<DeclStmt>()) {
          for (const auto &Up : parentsOf(Context, *Declaration))
            if (const auto *Loop = Up.get<CXXForRangeStmt>();
                Loop && Loop->getRangeStmt() == Declaration &&
                Context.getLangOpts().CPlusPlus23 &&
                Variable->hasLocalStorage()) {
              End.Extending = Variable;
              return End;
            }
          End.At = Declaration;
          End.Variable = Variable;
          return End;
        }
      End.bLeft = true;
      End.At = Child;
      return End;
    }
    if (Node.get<Decl>()) {
      // A default argument's or a default member initializer's expression:
      // its use's; a constructor initializer's: its own.
      End.bLeft = true;
      End.At = Child;
      return End;
    }
    if (!Node.get<Stmt>()) {
      // A constructor initializer.
      End.At = Child;
      return End;
    }
    // A statement: the full expression is the expression under it; of a
    // `return` or `co_return`, with what the statement does with it (the
    // promise's return_value is given it).
    if (isa<ReturnStmt, CoreturnStmt>(Node.get<Stmt>()))
      End.At = Node.get<Stmt>();
    else
      End.At = Child;
    return End;
  }
}

llvm::SmallVector<const Stmt *, 2>
CLowering::triesAt(unsigned Ctx, const Stmt *Source) {
  // From what it is in its context, then from where each context is
  // evaluated in the one around it.
  llvm::SmallVector<const Stmt *, 2> Tries;
  const Stmt *From = Source;
  for (unsigned At = Ctx;;) {
    for (const Stmt *Each : triesOf(From))
      if (!llvm::is_contained(Tries, Each))
        Tries.push_back(Each);
    if (At == 0)
      break;
    From = Contexts[At].Anchor;
    At = Contexts[At].Parent;
  }
  return Tries;
}

unsigned CLowering::landing(CChainSite Site) {
  Site.Landing = IR.block();
  IR.Blocks[Site.Landing].bLanding = true;
  SitesOf[Site.Block].push_back(Sites.size());
  Sites.push_back(Site);
  return Site.Landing;
}

CLowering::CRoute CLowering::routeOf(unsigned Ctx, const Stmt *Source,
                                     const Stmt *Past) const {
  CRoute Route;
  const Stmt *From = Source;
  for (unsigned At = Ctx;;) {
    for (const Stmt *Each : triesOf(From))
      if (Each == Past)
        continue;
      else if (const auto It = enclosingEntry(Dispatches, At, Each);
               It != Dispatches.end()) {
        Route.Try = Each;
        Route.Instance = It->first.first;
        return Route;
      }
    if (At == 0)
      break;
    // (A coroutine's goes to its promise: what awaits it gets it.)
    if (Contexts[At].Kind == EContext::InlinedLambda && Contexts[At].Operator &&
        !isa_and_nonnull<CoroutineBodyStmt>(Contexts[At].Operator->getBody()) &&
        !mayThrow(Contexts[At].Operator, QualType())) {
      Route.bTerminates = true;
      return Route;
    }
    From = Contexts[At].Anchor;
    At = Contexts[At].Parent;
  }
  // The root's own boundary: a coroutine's only on its ramp (the body's
  // exceptions go to `unhandled_exception`).
  if (Function &&
      (Root.Kind == ERootKind::Function || Root.Kind == ERootKind::Lambda) &&
      !mayThrow(Function, QualType())) {
    CChainSite Probe;
    Probe.Context = Ctx;
    Probe.Source = Source;
    Route.bTerminates = !Coroutine || !goesToUnhandled(Probe);
  }
  return Route;
}

void CLowering::throwing(unsigned Ctx, const Stmt *Source) {
  if (!Exceptions)
    return;
  IR.Blocks[Current].Instructions.back().bThrows = true;
  const CRoute Route = routeOf(Ctx, Source);
  CChainSite Site;
  Site.bTerminates = Route.bTerminates;
  Site.Block = Current;
  Site.Instruction = IR.Blocks[Current].Instructions.size() - 1;
  Site.Try = Route.Try;
  Site.TryInstance = Route.Instance;
  Site.Context = Ctx;
  Site.Source = Source;
  const unsigned Landing = landing(Site);
  const unsigned Next = IR.block();
  endWith({{Next, EEdge::Normal}, {Landing, EEdge::Exception}});
  Current = Next;
}

SourceLocation CLowering::beginOf(const Stmt *S) const {
  llvm::SmallVector<const Stmt *, 8> Path;
  SourceLocation Begin;
  for (const Stmt *At = S; At;) {
    if (const auto Known = Begins.find(At); Known != Begins.end()) {
      Begin = Known->second;
      break;
    }
    // (What begins where another does: that, the next.)
    const Stmt *Next = nullptr;
    if (At->getStmtClass() == Stmt::CXXMemberCallExprClass)
      Next = dyn_cast<MemberExpr>(cast<CXXMemberCallExpr>(At)->getCallee());
    else if (const auto *Member = dyn_cast<MemberExpr>(At))
      Next = Member->isImplicitAccess() ? nullptr : Member->getBase();
    else if (const auto *Cast = dyn_cast<ImplicitCastExpr>(At))
      Next = Cast->getSubExpr();
    else if (At->getStmtClass() == Stmt::BinaryOperatorClass)
      Next = cast<BinaryOperator>(At)->getLHS();
    if (!Next) {
      Begin = At->getBeginLoc();
      break;
    }
    Path.push_back(At);
    At = Next;
  }
  // (Without a place there: as it tells itself.)
  if (Begin.isInvalid())
    return S->getBeginLoc();
  for (const Stmt *Each : Path)
    Begins.try_emplace(Each, Begin);
  return Begin;
}

SourceLocation CLowering::anchorOf(unsigned Ctx, const Stmt *S) const {
  // A default's evaluation is reported where it is used.
  for (unsigned At = Ctx; At; At = Contexts[At].Parent)
    if (Contexts[At].Kind == EContext::DefaultArgument ||
        Contexts[At].Kind == EContext::DefaultInitializer) {
      SourceLocation Used = usedLocation(Contexts[At].Anchor);
      for (unsigned Outer = Contexts[At].Parent; Outer;
           Outer = Contexts[Outer].Parent)
        if (Contexts[Outer].Kind == EContext::DefaultArgument ||
            Contexts[Outer].Kind == EContext::DefaultInitializer)
          Used = usedLocation(Contexts[Outer].Anchor);
      if (Used.isValid())
        return Used;
    }
  if (S && beginOf(S).isValid())
    return beginOf(S);
  // What has no location (a value-initialization in braces): what uses it
  // (the braces), else the element being lowered, the nearest enclosing
  // statement that has one.
  for (const Stmt *At = S; At;) {
    const CEffectIndex::CUse *Use = useOf(Ctx, At);
    if (!Use || !Use->Parent)
      break;
    if (beginOf(Use->Parent).isValid())
      return beginOf(Use->Parent);
    At = Use->Parent;
  }
  if (CurrentElement && beginOf(CurrentElement).isValid())
    return beginOf(CurrentElement);
  for (unsigned At = Ctx; At; At = Contexts[At].Parent)
    if (Contexts[At].Anchor && Contexts[At].Anchor->getBeginLoc().isValid())
      return Contexts[At].Anchor->getBeginLoc();
  return IR.Owner ? IR.Owner->getLocation() : SourceLocation();
}

void CLowering::lowerGraph(const CFG &Graph, unsigned Ctx, unsigned ExitTo,
                           unsigned CoreturnTo) {
  // The `@try`s with an `@finally` of this graph, and the
  // blocks where their handlers' exceptions go (filled at the end).
  llvm::SmallVector<const ObjCAtTryStmt *, 2> FinallyTries;
  llvm::SmallVector<std::pair<const ObjCAtTryStmt *, unsigned>, 2>
      FinallyHandlers;
  // The IR block each CFG block starts in, by the CFG block's id (0: none).
  std::vector<unsigned> StartOf(Graph.getNumBlockIDs(), 0);
  struct CStart {
    const std::vector<unsigned> &Of;
    unsigned lookup(const CFGBlock *Block) const {
      return Of[Block->getBlockID()];
    }
  } Start{StartOf};
  // The blocks from the entry in reverse post order, so that what an element
  // uses was lowered before it; then the rest, which only an exception
  // reaches (a `try`'s dispatch and its handlers), the same way from each.
  std::vector<const CFGBlock *> Order;
  Order.reserve(Graph.size());
  std::vector<bool> Ordered(Graph.getNumBlockIDs(), false);
  auto Add = [&](const CFGBlock *From) {
    llvm::ReversePostOrderTraversal<const CFGBlock *> Reached(From);
    for (const CFGBlock *Block : Reached)
      if (!Ordered[Block->getBlockID()]) {
        Ordered[Block->getBlockID()] = true;
        Order.push_back(Block);
      }
  };
  Add(&Graph.getEntry());
  for (const CFGBlock *Block : llvm::reverse(Graph))
    if (Block && !Ordered[Block->getBlockID()])
      Add(Block);
  // (By doubling: also for the graph of each closure that is lowered in place.)
  if (const size_t nBlocks = IR.Blocks.size() + Order.size();
      nBlocks > IR.Blocks.capacity())
    IR.Blocks.reserve(std::max(nBlocks, 2 * IR.Blocks.capacity()));
  for (const CFGBlock *Block : Order) {
    if (Block == &Graph.getExit())
      StartOf[Block->getBlockID()] = ExitTo;
    else
      StartOf[Block->getBlockID()] = IR.block();
    for (const CFGElement &Element : *Block)
      if (const auto Statement = Element.getAs<CFGStmt>())
        Elements.insert(Statement->getStmt());
    if (const auto *Try =
            dyn_cast_or_null<CXXTryStmt>(Block->getTerminatorStmt()))
      Dispatches[{Contexts[Ctx].Instance, Try}] = Start.lookup(Block);
    // An `@try`'s dispatch; of one with an `@finally`, the
    // `@finally`'s too: the block where what its handlers throw, and what
    // none of them catches, goes (filled below, after the graph's blocks).
    if (const auto *Try =
            dyn_cast_or_null<ObjCAtTryStmt>(Block->getTerminatorStmt())) {
      Dispatches[{Contexts[Ctx].Instance, Try}] = Start.lookup(Block);
      if (const ObjCAtFinallyStmt *Finally = Try->getFinallyStmt()) {
        FinallyTries.push_back(Try);
        if (Exceptions) {
          const unsigned Handler = IR.block();
          Dispatches[{Contexts[Ctx].Instance, Finally}] = Handler;
          FinallyHandlers.push_back({Try, Handler});
        }
      }
    }
  }
  // The `@finally` regions each block is in: the body or a
  // handler of each `@try` with an `@finally` of this graph, by the
  // statements of the block (its elements, terminator and label; the
  // marker a body starts with); a block without statements is in those
  // every block it goes to is in (below). An edge from a block to one that
  // isn't in a region of it leaves that region.
  std::vector<llvm::SmallVector<const ObjCAtTryStmt *, 2>> RegionsOf(
      FinallyTries.empty() ? 0 : Graph.getNumBlockIDs());
  if (!FinallyTries.empty()) {
    for (const ObjCAtTryStmt *Try : FinallyTries)
      finallyRegions(Try);
    std::vector<bool> Statements(Graph.getNumBlockIDs(), false);
    for (const CFGBlock *Block : Order) {
      auto &In = RegionsOf[Block->getBlockID()];
      bool bAny = false;
      auto Note = [&](const Stmt *S) {
        if (!S)
          return;
        bAny = true;
        if (const auto It = FinallyRegion.find(S); It != FinallyRegion.end())
          for (const ObjCAtTryStmt *Try : It->second)
            if (llvm::is_contained(FinallyTries, Try) &&
                !llvm::is_contained(In, Try))
              In.push_back(Try);
      };
      for (const CFGElement &Element : *Block)
        if (const auto Statement = Element.getAs<CFGStmt>())
          Note(Statement->getStmt());
      Note(Block->getTerminatorStmt());
      Note(Block->getLabel());
      Statements[Block->getBlockID()] = bAny;
    }
    // (A block without statements is in the regions every block it goes to
    // is in: an edge out of a region is the last one before a block outside
    // it, which the exit always is. To a fixpoint from none.)
    for (bool bChanged = true; bChanged;) {
      bChanged = false;
      for (const CFGBlock *Block : llvm::reverse(Order)) {
        if (Statements[Block->getBlockID()] || Block == &Graph.getExit())
          continue;
        llvm::SmallVector<const ObjCAtTryStmt *, 2> In;
        bool bFirst = true;
        for (const CFGBlock::AdjacentBlock &Succ : Block->succs()) {
          const CFGBlock *To = Succ.getReachableBlock();
          if (!To)
            continue;
          const auto &Of = RegionsOf[To->getBlockID()];
          if (bFirst)
            In.assign(Of.begin(), Of.end());
          else
            llvm::erase_if(In, [&](const ObjCAtTryStmt *Try) {
              return !llvm::is_contained(Of, Try);
            });
          bFirst = false;
        }
        if (In != RegionsOf[Block->getBlockID()]) {
          RegionsOf[Block->getBlockID()] = std::move(In);
          bChanged = true;
        }
      }
    }
  }
  // The element variable of each fast enumeration of this
  // graph, `for (id x in c)`: made at each turn where the graph puts it (the
  // block the loop's statement ends, its head), it ends at the turn's end, as
  // a range-for's loop variable does (clang's graph ends none): on an edge
  // back to the head from inside the loop and on an edge out of the loop. The
  // loop's blocks by their statements (its element, its body, the loop
  // itself); a block without statements is in the loops every block it goes
  // to is in (to a fixpoint, as the `@finally` regions above).
  struct CForIn {
    const ObjCForCollectionStmt *Loop;
    const VarDecl *Element;
    const CFGBlock *Head;
    llvm::DenseSet<const Stmt *> Statements;
  };
  std::vector<CForIn> ForIns;
  for (const CFGBlock *Block : Order)
    if (const auto *Loop =
            dyn_cast_or_null<ObjCForCollectionStmt>(Block->getTerminatorStmt()))
      if (const auto *Declaration =
              dyn_cast_or_null<DeclStmt>(Loop->getElement());
          Declaration && Declaration->isSingleDecl())
        if (const auto *Element =
                dyn_cast<VarDecl>(Declaration->getSingleDecl())) {
          CForIn Each{Loop, Element, Block, {}};
          llvm::SmallVector<const Stmt *, 32> Work{Loop};
          while (!Work.empty()) {
            const Stmt *S = Work.pop_back_val();
            if (!S || !Each.Statements.insert(S).second)
              continue;
            // (Not the collection, evaluated once before the loop.)
            for (const Stmt *Child : S->children())
              if (!(S == Loop && Child == Loop->getCollection()))
                Work.push_back(Child);
          }
          ForIns.push_back(std::move(Each));
        }
  std::vector<llvm::SmallVector<unsigned, 1>> ForInOf(
      ForIns.empty() ? 0 : Graph.getNumBlockIDs());
  if (!ForIns.empty()) {
    std::vector<bool> Statements(Graph.getNumBlockIDs(), false);
    for (const CFGBlock *Block : Order) {
      auto &In = ForInOf[Block->getBlockID()];
      bool bAny = false;
      auto Note = [&](const Stmt *S) {
        if (!S)
          return;
        bAny = true;
        for (unsigned i = 0; i < ForIns.size(); ++i)
          if (ForIns[i].Statements.contains(S) && !llvm::is_contained(In, i))
            In.push_back(i);
      };
      for (const CFGElement &Element : *Block)
        if (const auto Statement = Element.getAs<CFGStmt>())
          Note(Statement->getStmt());
      Note(Block->getTerminatorStmt());
      Note(Block->getLabel());
      Statements[Block->getBlockID()] = bAny;
    }
    for (bool bChanged = true; bChanged;) {
      bChanged = false;
      for (const CFGBlock *Block : llvm::reverse(Order)) {
        if (Statements[Block->getBlockID()] || Block == &Graph.getExit())
          continue;
        llvm::SmallVector<unsigned, 1> In;
        bool bFirst = true;
        for (const CFGBlock::AdjacentBlock &Succ : Block->succs()) {
          const CFGBlock *To = Succ.getReachableBlock();
          if (!To)
            continue;
          const auto &Of = ForInOf[To->getBlockID()];
          if (bFirst)
            In.assign(Of.begin(), Of.end());
          else
            llvm::erase_if(In, [&](unsigned i) {
              return !llvm::is_contained(Of, i);
            });
          bFirst = false;
        }
        if (In != ForInOf[Block->getBlockID()]) {
          ForInOf[Block->getBlockID()] = std::move(In);
          bChanged = true;
        }
      }
    }
  }
  // The static locals whose initializers run once, as a splice of their own
  // where the declaration is: their elements here are left out.
  for (const CFGBlock *Block : Order)
    for (const CFGElement &Element : *Block)
      if (const auto Statement = Element.getAs<CFGStmt>())
        if (const auto *Declaration = dyn_cast<DeclStmt>(Statement->getStmt()))
          for (const Decl *Declared : Declaration->decls())
            if (const auto *Variable = dyn_cast<VarDecl>(Declared);
                Variable && Variable->isStaticLocal() && Variable->getInit()) {
              llvm::SmallVector<const Stmt *, 16> Work{Variable->getInit()};
              while (!Work.empty()) {
                const Stmt *S = Work.pop_back_val();
                if (!S || !skip(S, Ctx))
                  continue;
                for (const Stmt *Child : childrenOnce(S))
                  Work.push_back(Child);
                if (const auto *Default = dyn_cast<CXXDefaultArgExpr>(S))
                  Work.push_back(Default->getExpr());
              }
            }
  // From the current block into the entry.
  jump(Start.lookup(&Graph.getEntry()));
  for (const CFGBlock *Block : Order) {
    if (Block == &Graph.getExit())
      continue;
    Current = Start.lookup(Block);
    bool EndsInThrow = false;
    bool EndsInCoreturn = false;
    for (const CFGElement &Element : languageOrder(*Block)) {
      EndsInThrow = false;
      EndsInCoreturn = false;
      // The ends of one point (a scope's end: its variables' destructors and
      // lifetime ends, what they extend; a destructor's members and bases)
      // are one set; anything else completes the point.
      switch (Element.getKind()) {
      case CFGElement::LifetimeEnds:
      case CFGElement::AutomaticObjectDtor:
      case CFGElement::MemberDtor:
      case CFGElement::TemporaryDtor:
      case CFGElement::FullExprCleanup:
        break;
      case CFGElement::BaseDtor:
        if (Element.castAs<CFGBaseDtor>().getBaseSpecifier()->isVirtual())
          flushEnds();
        break;
      case CFGElement::Initializer:
      case CFGElement::NewAllocator:
      case CFGElement::LoopExit:
      case CFGElement::ScopeBegin:
      case CFGElement::ScopeEnd:
      case CFGElement::Statement:
      case CFGElement::Constructor:
      case CFGElement::CXXRecordTypedCall:
      case CFGElement::DeleteDtor:
      case CFGElement::CleanupFunction:
        flushEnds();
        break;
      }
      switch (Element.getKind()) {
      case CFGElement::Statement:
      case CFGElement::Constructor:
      case CFGElement::CXXRecordTypedCall: {
        const Stmt *S = Element.castAs<CFGStmt>().getStmt();
        // (The marker an `@try`'s body starts with, graphOf: nothing.)
        if (MarkerSet.contains(S))
          break;
        // Not what a static local's splice lowers, nor what isn't evaluated
        // (the operand of `noexcept`, `sizeof`, a requirement), which the CFG
        // has as elements (LOWERING.md §5.7).
        // The last element below a constant: the constant, in its place
        // (what it is given to, braces or a capture, takes its value when it
        // is complete, afterElement; found by the generated corpus).
        if (skipped(Ctx, S)) {
          if (const auto It = ConstantTops.find(S);
              It != ConstantTops.end() && !Values.count({Ctx, It->second}) &&
              !skipped(Ctx, It->second) && evaluatedIn(Ctx, It->second))
            valueOf(Ctx, It->second);
          break;
        }
        if (!evaluatedIn(Ctx, S))
          break;
        const Stmt *const Enclosing = CurrentElement;
        if (beginOf(S).isValid())
          CurrentElement = S;
        lowerElement(Ctx, S);
        CurrentElement = Enclosing;
        EndsInThrow = isa<CXXThrowExpr>(S) || isa<ObjCAtThrowStmt>(S);
        EndsInCoreturn = isa<CoreturnStmt>(S);
        // The temporaries whose full expression it ends.
        if (!EndsInThrow)
          endFullExpression(Ctx, S);
        break;
      }
      case CFGElement::Initializer: {
        const CXXCtorInitializer *Initializer =
            Element.castAs<CFGInitializer>().getInitializer();
        const Expr *Init = Initializer->getInit();
        if (!Init)
          break;
        COperand Into;
        if (Initializer->isDelegatingInitializer())
          Into = rootPlace(ERoot::This, nullptr);
        else if (Initializer->isBaseInitializer())
          Into = baseOf(Ctx, Init, rootPlace(ERoot::This, nullptr),
                        Initializer->getBaseClass()->getAsCXXRecordDecl());
        else if (const ValueDecl *Member = Initializer->getAnyMember())
          Into = fieldOf(Ctx, Init, rootPlace(ERoot::This, nullptr),
                         Initializer->isIndirectMemberInitializer()
                             ? static_cast<const ValueDecl *>(
                                   Initializer->getIndirectMember())
                             : Member);
        storeInto(Ctx, Init, Into, Init, valueOf(Ctx, Init));
        emit(EOp::InitDone, Ctx, Init).Target = Into;
        // The initializer is a full expression of its own, which ends after
        // the member is initialized (initializerEnds).
        endFullExpression(Ctx, Init, true);
        if (const auto *Default = dyn_cast<CXXDefaultInitExpr>(Init))
          endFullExpression(Ctx, Default->getExpr(), true);
        break;
      }
      case CFGElement::NewAllocator: {
        const CXXNewExpr *New =
            Element.castAs<CFGNewAllocator>().getAllocatorExpr();
        // Not in what isn't evaluated (a discarded branch of `if constexpr`,
        // the compile-time branch of `if consteval`), as a statement element.
        if (!evaluatedIn(Ctx, New))
          break;
        llvm::SmallVector<COperand, 4> Arguments{{EOperand::Number}};
        if (New->passAlignment())
          Arguments.push_back({EOperand::Number});
        // A placement argument as a call's: bound to a reference, its
        // address.
        for (const Expr *Placement : New->placement_arguments()) {
          COperand Given = valueOf(Ctx, Placement);
          if (Placement->isGLValue())
            Given = addressOf(Ctx, New, Given);
          Arguments.push_back(Given);
        }
        emitResult(EOp::Call, Ctx, New, false, {}, Arguments,
                   New->getOperatorNew(), static_cast<uint8_t>(ECall::Direct));
        if (mayThrow(New->getOperatorNew(), QualType()))
          throwing(Ctx, New);
        break;
      }
      case CFGElement::LifetimeEnds: {
        const VarDecl *Variable = Element.castAs<CFGLifetimeEnds>().getVarDecl();
        // The holding variables of a decomposition end with it, the last
        // first, which the CFG doesn't give (LOWERING.md §5.9).
        const Stmt *Trigger =
            Element.castAs<CFGLifetimeEnds>().getTriggerStmt();
        if (const auto *Decomposition = dyn_cast<DecompositionDecl>(Variable))
          for (const BindingDecl *Binding : Decomposition->bindings())
            if (const VarDecl *Holding = Binding->getHoldingVar())
              // One that holds what `get` gave by value is that object,
              // destroyed with the decomposition (N13).
              addEnd(Ctx, Trigger, slotOf(Ctx, Holding),
                     Holding->getType()->isReferenceType()
                         ? nullptr
                         : destructorOf(Holding->getType()),
                     false);
        addEnd(Ctx, Trigger, slotOf(Ctx, Variable), nullptr, false);
        // What it extends ends with it, destroyed (LOWERING.md §5.11).
        if (const auto It = ExtendedBy.find({Contexts[Ctx].Instance, Variable});
            It != ExtendedBy.end()) {
          const llvm::SmallVector<unsigned, 1> Ending = It->second;
          endObjects(Ctx, Ending, Trigger);
        }
        break;
      }
      case CFGElement::AutomaticObjectDtor: {
        const auto Destructor = Element.castAs<CFGAutomaticObjDtor>();
        const VarDecl *Variable = Destructor.getVarDecl();
        // A reference's temporary is destroyed where the reference ends
        // (LifetimeEnds), by its own type.
        if (Variable->getType()->isReferenceType())
          break;
        addEnd(Ctx, Destructor.getTriggerStmt(), localPlace(Ctx, Variable),
               destructorOf(Variable->getType().getNonReferenceType()), false);
        break;
      }
      case CFGElement::TemporaryDtor:
        // Not made (AddTemporaryDtors is off): the lowering ends temporaries.
        break;
      case CFGElement::MemberDtor: {
        const FieldDecl *Field = Element.castAs<CFGMemberDtor>().getFieldDecl();
        addEnd(Ctx, Function ? Function->getBody() : nullptr,
               fieldOf(Ctx, nullptr, rootPlace(ERoot::This, nullptr), Field),
               destructorOf(Field->getType()), false);
        break;
      }
      case CFGElement::BaseDtor: {
        const CXXBaseSpecifier *Base =
            Element.castAs<CFGBaseDtor>().getBaseSpecifier();
        // A virtual base only by the most derived class's destructor, which
        // the CFG doesn't branch on.
        unsigned Join = 0;
        if (Base->isVirtual()) {
          const unsigned Destroys = IR.block();
          Join = IR.block();
          endWith({{Destroys, EEdge::Normal}, {Join, EEdge::Normal}});
          Current = Destroys;
        }
        addEnd(Ctx, Function ? Function->getBody() : nullptr,
               baseOf(Ctx, nullptr, rootPlace(ERoot::This, nullptr),
                      Base->getType()->getAsCXXRecordDecl()),
               destructorOf(Base->getType()), false);
        if (Join) {
          flushEnds();
          jump(Join);
        }
        break;
      }
      case CFGElement::DeleteDtor: {
        const auto Destructor = Element.castAs<CFGDeleteDtor>();
        const CXXDeleteExpr *Delete = Destructor.getDeleteExpr();
        if (skipped(Ctx, Delete) || !evaluatedIn(Ctx, Delete))
          break;
        COperand Pointer = valueOf(Ctx, Delete->getArgument());
        // Of `delete[]`, every element (D16).
        if (Delete->isArrayForm())
          Pointer = {EOperand::Register,
                     emitResult(EOp::PtrAdd, Ctx, Delete, false, {},
                                {Pointer, {EOperand::Number}})};
        const COperand Object = derefOf(Ctx, Delete, Pointer);
        const CXXMethodDecl *Called =
            Destructor.getCXXRecordDecl()
                ? Destructor.getCXXRecordDecl()->getDestructor()
                : nullptr;
        // The destructor, called as `p->~D()` is, polymorphic or not
        // (D10): of one object of a class with a virtual destructor, the
        // known dynamic class's, else the dynamic class's (`virtual`); of
        // `delete[]`, each element's, statically. Its end is `delete`'s
        // `endlife` (no `ends`).
        if (Called && !Called->isTrivial()) {
          CInstruction &Call = emit(EOp::Call, Ctx, Delete);
          ECall Kind = ECall::Direct;
          if (Called->isVirtual() && !Delete->isArrayForm()) {
            if (const CXXMethodDecl *Overrider = overriderIn(
                    Called,
                    dynamicTypeKnown(Called, Delete->getArgument(), Object)))
              Called = Overrider;
            else
              Kind = ECall::Virtual;
          }
          Call.Kind = static_cast<uint8_t>(Kind);
          Call.Declaration = Called;
          Call.Operands.push_back(Object);
          if (mayThrow(Called, QualType()))
            throwing(Ctx, Delete);
        }
        break;
      }
      case CFGElement::CleanupFunction: {
        const auto Cleanup = Element.castAs<CFGCleanupFunction>();
        const COperand Variable = localPlace(Ctx, Cleanup.getVarDecl());
        emitResult(EOp::Call, Ctx, nullptr, false, {},
                   {addressOf(Ctx, nullptr, Variable)},
                   Cleanup.getFunctionDecl(),
                   static_cast<uint8_t>(ECall::Direct));
        if (mayThrow(Cleanup.getFunctionDecl(), QualType()))
          throwing(Ctx, Cleanup.getVarDecl()->getInit()
                            ? static_cast<const Stmt *>(
                                  Cleanup.getVarDecl()->getInit())
                            : nullptr);
        break;
      }
      case CFGElement::FullExprCleanup:
        // The lowering ends temporaries where their full expression does.
        break;
      case CFGElement::ScopeBegin:
      case CFGElement::ScopeEnd:
      case CFGElement::LoopExit:
        ++Stats.Unknown["CFGScopeElement"];
        break;
      }
    }
    flushEnds();
    // The block's edges, past the ones clang prunes.
    llvm::SmallVector<CEdge, 2> Successors;
    const Stmt *Terminator = Block->getTerminatorStmt();
    // A jump back before the declaration of a local that is in scope where
    // it jumps from ends it (the CFG doesn't: [stmt.jump]).
    if (const auto *Goto = dyn_cast_or_null<GotoStmt>(Terminator))
      endJumpedBack(Ctx, Goto);
    const Stmt *LeftCondition = conditionKey(Ctx, *Block);
    for (const CFGBlock::AdjacentBlock &Successor : Block->succs()) {
      const CFGBlock *To = Successor.getReachableBlock();
      if (!To)
        continue;
      unsigned Target = Start.lookup(To);
      if (To == &Graph.getExit() && CoreturnTo && EndsInCoreturn)
        Target = CoreturnTo;
      // The turns of the fast enumerations it ends: an edge
      // out of the loop, or back to its head from inside it. A loop in the
      // body or a handler of an `@try` with an `@finally` this edge leaves
      // ends its element first (made below, after the `@finally`'s blocks);
      // the others after the `@finally` runs (made here, before them).
      llvm::SmallVector<unsigned, 1> TurnsEnded, TurnsEndedFirst;
      if (!ForInOf.empty() && !EndsInThrow && !Block->hasNoReturnElement())
        for (const unsigned i : ForInOf[Block->getBlockID()]) {
          const bool bOut =
              !llvm::is_contained(ForInOf[To->getBlockID()], i);
          const bool bBack = To == ForIns[i].Head && Block != ForIns[i].Head;
          if (!bOut && !bBack)
            continue;
          bool bInLeftTry = false;
          if (!RegionsOf.empty())
            if (const auto It = FinallyRegion.find(ForIns[i].Loop);
                It != FinallyRegion.end())
              for (const ObjCAtTryStmt *Try : It->second)
                bInLeftTry |=
                    llvm::is_contained(RegionsOf[Block->getBlockID()], Try) &&
                    !llvm::is_contained(RegionsOf[To->getBlockID()], Try);
          (bInLeftTry ? TurnsEndedFirst : TurnsEnded).push_back(i);
        }
      auto EndTurns = [&](llvm::ArrayRef<unsigned> Turns) {
        for (const unsigned i : Turns) {
          const unsigned Saved = Current;
          const unsigned Ends = IR.block();
          Current = Ends;
          addEnd(Ctx, ForIns[i].Loop, slotOf(Ctx, ForIns[i].Element), nullptr,
                 false);
          flushEnds();
          endWith({{Target, EEdge::Normal}});
          Current = Saved;
          Target = Ends;
        }
      };
      EndTurns(TurnsEnded);
      // Out of the body or a handler of an `@try` with an
      // `@finally`: the `@finally` runs on the way, the innermost first (not
      // of a dispatch, whose edges are made below, nor of a block that ends
      // in a throw or a call that doesn't return).
      if (!RegionsOf.empty() && !EndsInThrow && !Block->hasNoReturnElement() &&
          !isa_and_nonnull<CXXTryStmt, ObjCAtTryStmt>(Terminator)) {
        const auto &Into = RegionsOf[To->getBlockID()];
        llvm::SmallVector<const ObjCAtTryStmt *, 2> Left;
        for (const ObjCAtTryStmt *Try : RegionsOf[Block->getBlockID()])
          if (!llvm::is_contained(Into, Try))
            Left.push_back(Try);
        // (Inner first: one in the region of another is inside it.)
        llvm::stable_sort(Left, [&](const ObjCAtTryStmt *A,
                                    const ObjCAtTryStmt *B) {
          const auto It = FinallyRegion.find(A);
          return It != FinallyRegion.end() && llvm::is_contained(It->second, B);
        });
        for (const ObjCAtTryStmt *Try : llvm::reverse(Left)) {
          const unsigned Saved = Current;
          const unsigned Runs = IR.block();
          Current = Runs;
          spliceFinally(Ctx, Try);
          jump(Target);
          Current = Saved;
          Target = Runs;
        }
      }
      EndTurns(TurnsEndedFirst);
      // Leaving a condition that no element ends (`if (a && f(T()))`): its
      // temporaries end on the way out.
      if (LeftCondition && !continuesIn(*To, LeftCondition))
        if (const auto It = EndsAt.find({Contexts[Ctx].Instance, LeftCondition});
            It != EndsAt.end() && !It->second.empty()) {
          const llvm::SmallVector<unsigned, 2> Ending = It->second;
          const unsigned Saved = Current;
          const unsigned Ends = IR.block();
          Current = Ends;
          endObjects(Ctx, Ending, LeftCondition);
          flushEnds();
          endWith({{Target, EEdge::Normal}});
          Current = Saved;
          Target = Ends;
        }
      Successors.push_back({Target, EEdge::Normal});
    }
    // A throw goes where its exception does (LOWERING.md §5.6), not where the
    // CFG takes it; a call that doesn't return goes nowhere (the CFG takes
    // it to the exit, past the ends of what is alive).
    if (EndsInThrow || Block->hasNoReturnElement()) {
      endWith({});
      continue;
    }
    if (const auto *Try = dyn_cast_or_null<CXXTryStmt>(Terminator)) {
      // The handlers; the exit the CFG gives a `try` without `catch (...)` is
      // where an exception no handler catches goes on to, made at the end.
      bool CatchesAll = false;
      for (unsigned iHandler = 0; iHandler < Try->getNumHandlers(); ++iHandler)
        CatchesAll |= !Try->getHandler(iHandler)->getExceptionDecl();
      // The handlers, by their label; not the edges clang gives on to the
      // exit or the enclosing `try`, which the chain below replaces.
      llvm::SmallVector<CEdge, 4> Handlers;
      for (const CFGBlock::AdjacentBlock &Successor : Block->succs())
        if (const CFGBlock *To = Successor.getReachableBlock();
            To && isa_and_nonnull<CXXCatchStmt>(To->getLabel()))
          Handlers.push_back({Start.lookup(To), EEdge::Normal});
      if (!CatchesAll) {
        // Where an exception no handler matches goes on to: routed as any
        // exception from the `try` (routeOf), past its own handlers.
        const CRoute Route = routeOf(Ctx, Try, Try);
        CChainSite Site;
        Site.Block = Current;
        Site.Try = Route.Try;
        Site.TryInstance = Route.Instance;
        Site.bTerminates = Route.bTerminates;
        Site.Context = Ctx;
        Site.Source = Try;
        Handlers.push_back({landing(Site), EEdge::Exception});
      }
      endWith(Handlers, ETerminator::Dispatch, {}, Try);
      continue;
    }
    // An `@try`'s dispatch: its handlers, by their label;
    // what none of them catches (none is `@catch (...)`) goes on as any
    // exception from the `@try`, or first to its `@finally`.
    if (const auto *Try = dyn_cast_or_null<ObjCAtTryStmt>(Terminator)) {
      bool CatchesAll = false;
      for (const ObjCAtCatchStmt *Catch : Try->catch_stmts())
        CatchesAll |= Catch->hasEllipsis();
      llvm::SmallVector<CEdge, 4> Handlers;
      for (const CFGBlock::AdjacentBlock &Successor : Block->succs())
        if (const CFGBlock *To = Successor.getReachableBlock();
            To && isa_and_nonnull<ObjCAtCatchStmt>(To->getLabel()))
          Handlers.push_back({Start.lookup(To), EEdge::Normal});
      if (!CatchesAll && Exceptions) {
        CChainSite Site;
        Site.Block = Current;
        Site.Context = Ctx;
        Site.Source = Try;
        if (const ObjCAtFinallyStmt *Finally = Try->getFinallyStmt()) {
          Site.Try = Finally;
          Site.TryInstance = Contexts[Ctx].Instance;
        } else {
          const CRoute Route = routeOf(Ctx, Try, Try);
          Site.Try = Route.Try;
          Site.TryInstance = Route.Instance;
          Site.bTerminates = Route.bTerminates;
        }
        Handlers.push_back({landing(Site), EEdge::Exception});
      }
      endWith(Handlers, ETerminator::Dispatch, {}, Try);
      continue;
    }
    // Of `if consteval`, only the branch that runs at run time (LOWERING.md
    // §5.7).
    if (const auto *If = dyn_cast_or_null<IfStmt>(Terminator);
        If && If->isConsteval() && Block->succ_size() == 2) {
      const CFGBlock *Runs = *(Block->succ_begin() +
                               (If->isNegatedConsteval() ? 0 : 1));
      llvm::SmallVector<CEdge, 1> Only;
      if (const CFGBlock *To = Runs ? Runs : nullptr)
        Only.push_back({Start.lookup(To), EEdge::Normal});
      endWith(Only);
      continue;
    }
    // The condition is the block's last element, what the branch decides by
    // (of `a && b` in an `if`, `b` in its own block).
    const Expr *Condition = nullptr;
    if (Terminator && !skipped(Ctx, Terminator) &&
        evaluatedIn(Ctx, Terminator)) {
      Condition = dyn_cast_or_null<Expr>(Block->getLastCondition());
      if (!Condition)
        Condition = dyn_cast_or_null<Expr>(
            Block->getTerminatorCondition(/*StripParens=*/false));
    }
    if (Condition && isa<SwitchStmt>(Terminator)) {
      endWith(Successors, ETerminator::Switch, valueOf(Ctx, Condition),
              Terminator);
      continue;
    }
    if (Condition && Block->succ_size() == 2 && Successors.size() == 2 &&
        !skipped(Ctx, Condition)) {
      endWith(Successors, ETerminator::Branch, valueOf(Ctx, Condition),
              Terminator);
      continue;
    }
    endWith(Successors);
  }
  // Where what the handlers of an `@try` with an `@finally`
  // throw, and what none of them catches, goes: a dispatch of the
  // `@finally` (the verifier's handlers of that exception), its body, then
  // the exception goes on as any from the `@try` itself.
  for (const auto &[Try, Handler] : FinallyHandlers) {
    const ObjCAtFinallyStmt *Finally = Try->getFinallyStmt();
    Current = Handler;
    const unsigned Runs = IR.block();
    endWith({{Runs, EEdge::Normal}}, ETerminator::Dispatch, {}, Finally);
    Current = Runs;
    spliceFinally(Ctx, Try);
    emit(EOp::Throw, Ctx, Finally);
    const unsigned Thrower = Current;
    throwing(Ctx, Finally);
    IR.Blocks[Thrower].Successors.erase(IR.Blocks[Thrower].Successors.begin());
  }
}

void CLowering::finallyRegions(const ObjCAtTryStmt *Try) {
  if (!FinallyRegionsMade.insert(Try).second)
    return;
  llvm::SmallVector<const Stmt *, 32> Work{Try->getTryBody()};
  for (const ObjCAtCatchStmt *Catch : Try->catch_stmts())
    Work.push_back(Catch);
  llvm::DenseSet<const Stmt *> Seen;
  while (!Work.empty()) {
    const Stmt *S = Work.pop_back_val();
    if (!S || !Seen.insert(S).second)
      continue;
    auto &Of = FinallyRegion[S];
    if (!llvm::is_contained(Of, Try))
      Of.push_back(Try);
    for (const Stmt *Child : S->children())
      Work.push_back(Child);
  }
  // The marker its body starts with is where that body is.
  if (const auto It = FinallyMarkers.find(Try); It != FinallyMarkers.end()) {
    const llvm::SmallVector<const ObjCAtTryStmt *, 1> Body =
        FinallyRegion.lookup(Try->getTryBody());
    FinallyRegion[It->second.first] = Body;
  }
}

void CLowering::spliceFinally(unsigned Ctx, const ObjCAtTryStmt *Try) {
  const ObjCAtFinallyStmt *Finally = Try->getFinallyStmt();
  const unsigned Own = context(EContext::Finally, Finally, Ctx);
  splice(Finally->getFinallyBody(), Own);
}

bool CLowering::splice(const Stmt *S, unsigned Ctx, bool bTemporaries,
                       const Decl *Owner) {
  std::unique_ptr<CFG> Graph = graphOf(Owner, S, bTemporaries);
  if (!Graph) {
    // What can't be built is lowered on demand, in order.
    if (const auto *E = dyn_cast<Expr>(S))
      valueOf(Ctx, E);
    return false;
  }
  index(Ctx, S);
  const unsigned After = IR.block();
  lowerGraph(*Graph, Ctx, After);
  Current = After;
  return true;
}

// Places.

COperand CLowering::step(unsigned Ctx, const Stmt *Source, COperand Base,
                         CStep Step) {
  switch (Base.Kind) {
  case EOperand::Place:
  case EOperand::Object: {
    CPlace Place = IR.Places[Base.Id];
    // A field of a base is the field: its declaration tells it, when that
    // base occurs once in the object (N6).
    if (Step.Kind == EStep::Field && !Place.Path.empty() &&
        Place.Path.back().Kind == EStep::Base) {
      CPlace Object = Place;
      while (!Object.Path.empty() && Object.Path.back().Kind == EStep::Base)
        Object.Path.pop_back();
      const auto *Field = dyn_cast_or_null<FieldDecl>(Step.Declaration);
      const QualType Type = placeType(Object);
      if (!Field || Type.isNull() ||
          uniqueBase(Type->getAsCXXRecordDecl(),
                     dyn_cast<CXXRecordDecl>(Field->getParent())))
        Place = Object;
    }
    Place.Path.push_back(Step);
    return placeOperand(Place);
  }
  case EOperand::None:
  case EOperand::Register:
  case EOperand::Address:
  case EOperand::Null:
  case EOperand::Function:
  case EOperand::Number:
  case EOperand::Unknown:
    break;
  }
  EOp Op = EOp::Field;
  switch (Step.Kind) {
  case EStep::Field:
    Op = EOp::Field;
    break;
  case EStep::Base:
    Op = EOp::Base;
    break;
  case EStep::Element:
    Op = EOp::Element;
    break;
  case EStep::Deref:
  case EStep::Any:
    Op = EOp::Deref;
    break;
  }
  const unsigned Register =
      emitResult(Op, Ctx, Source, true, Base, {}, Step.Declaration);
  IR.Blocks[Current].Instructions.back().Index = Step.Index;
  return {EOperand::Register, Register};
}

COperand CLowering::fieldOf(unsigned Ctx, const Stmt *Source, COperand Base,
                            const ValueDecl *Member) {
  // An anonymous struct or union's member is the chain of its members.
  if (const auto *Indirect = dyn_cast<IndirectFieldDecl>(Member)) {
    for (const NamedDecl *Link : Indirect->chain())
      Base = step(Ctx, Source, Base, {EStep::Field, Link, -1});
    return Base;
  }
  return step(Ctx, Source, Base, {EStep::Field, Member, -1});
}

QualType CLowering::placeType(const CPlace &Place) const {
  // From the root's declaration or recorded type, then the steps'.
  QualType Type;
  switch (Place.Root) {
  case ERoot::Local:
  case ERoot::Global:
  case ERoot::ThreadLocal:
  case ERoot::ParamReferent:
  case ERoot::Captured:
    // The roots whose anchor is a declaration.
    if (const auto *Declared = dyn_cast_or_null<ValueDecl>(
            Place.anchorDecl()))
      Type = Declared->getType().getNonReferenceType();
    break;
  case ERoot::Temporary:
  case ERoot::Heap:
  case ERoot::Exception:
  case ERoot::StaticLiteral:
  case ERoot::Synthetic:
  case ERoot::MakerObject:
    Type = Place.Type;
    break;
  case ERoot::This:
    if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Function))
      Type = Method->getFunctionObjectParameterType();
    else if (Root.Field)
      Type = Context.getCanonicalTagType(Root.Field->getParent());
    break;
  case ERoot::ReturnSlot:
    if (Function)
      Type = Function->getReturnType();
    break;
  }
  for (const CStep &Step : Place.Path) {
    if (Type.isNull())
      return {};
    switch (Step.Kind) {
    case EStep::Field:
      if (const auto *Member = dyn_cast_or_null<ValueDecl>(Step.Declaration))
        Type = Member->getType().getNonReferenceType();
      else
        return {};
      break;
    case EStep::Base:
      if (const auto *Class = dyn_cast_or_null<CXXRecordDecl>(Step.Declaration))
        Type = Context.getCanonicalTagType(Class);
      else
        return {};
      break;
    case EStep::Element:
      if (const ArrayType *Array = Context.getAsArrayType(Type))
        Type = Array->getElementType();
      break;
    case EStep::Deref:
      Type = Type->isAnyPointerType() ? Type->getPointeeType() : QualType();
      break;
    case EStep::Any:
      return {};
    }
  }
  return Type;
}

COperand CLowering::baseOf(unsigned Ctx, const Stmt *Source, COperand Base,
                           const CXXRecordDecl *Class) {
  return step(Ctx, Source, Base, {EStep::Base, Class, -1});
}

COperand CLowering::addressOf(unsigned Ctx, const Stmt *Source,
                              COperand Place) {
  switch (Place.Kind) {
  case EOperand::Place:
  case EOperand::Object:
    return {EOperand::Address, Place.Id};
  case EOperand::Register:
    return {EOperand::Register,
            emitResult(EOp::Addr, Ctx, Source, false, Place, {})};
  case EOperand::Function:
    return Place;
  case EOperand::None:
  case EOperand::Address:
  case EOperand::Null:
  case EOperand::Number:
  case EOperand::Unknown:
    break;
  }
  return {EOperand::Unknown};
}

COperand CLowering::derefOf(unsigned Ctx, const Stmt *Source, COperand Value) {
  switch (Value.Kind) {
  case EOperand::Address:
    return {EOperand::Place, Value.Id};
  case EOperand::Function:
    return Value;
  case EOperand::Register:
  case EOperand::Null:
  case EOperand::Unknown:
  case EOperand::Number:
    return {EOperand::Register,
            emitResult(EOp::Deref, Ctx, Source, true, Value, {})};
  case EOperand::None:
  case EOperand::Place:
  case EOperand::Object:
    break;
  }
  return {EOperand::Register,
          emitResult(EOp::Deref, Ctx, Source, true, {EOperand::Unknown}, {})};
}

COperand CLowering::load(unsigned Ctx, const Stmt *Source, COperand Place) {
  if (Place.Kind == EOperand::Function)
    return Place;
  return {EOperand::Register,
          emitResult(EOp::Load, Ctx, Source, false, Place, {})};
}

void CLowering::store(unsigned Ctx, const Stmt *Source, COperand Place,
                      COperand Value, EStore Kind) {
  CInstruction &Made = emit(EOp::Store, Ctx, Source);
  Made.Kind = static_cast<uint8_t>(Kind);
  Made.Target = Place;
  Made.Operands.push_back(Value);
  // The type the destination is written as: an assignment's or an
  // increment's operand (a place seen through a cast is `ptr bits`, but a
  // store checks its type too, CONTRACTS.md §1.C.1).
  if (const auto *Assignment = dyn_cast_or_null<BinaryOperator>(Source);
      Assignment && Assignment->isAssignmentOp()) {
    Made.Type = Assignment->getLHS()->getType();
    Made.OperandSources.push_back(Assignment->getRHS());
  }
  else if (const auto *Step = dyn_cast_or_null<UnaryOperator>(Source);
           Step && Step->isIncrementDecrementOp())
    Made.Type = Step->getSubExpr()->getType();
}

void CLowering::declare(unsigned Ctx, const Stmt *Source, COperand Place,
                        QualType Type, bool bLocal) {
  // A local, which ends where its scope does (the CFG's lifetime ends).
  if (bLocal) {
    emit(EOp::Decl, Ctx, Source).Target = Place;
    if (Place.Kind == EOperand::Place && objectOf(Ctx, Place.Id) == ~0u)
      registerObject(Ctx, Source, Place.Id, Type, EObjectEnd::Scope);
    return;
  }
  makeTemporary(Ctx, Source, Place, Type);
}

unsigned CLowering::registerObject(unsigned Ctx, const Stmt *Source,
                                   unsigned Place, QualType Type,
                                   EObjectEnd End) {
  CObjectInfo Info;
  Info.Place = Place;
  Info.Order = Objects.size();
  Info.Type = Type;
  Info.bLocal = End == EObjectEnd::Scope;
  Info.Context = Ctx;
  Info.End = End;
  Info.Made = anchorOf(Ctx, Source);
  Info.Source = Source;
  for (const Stmt *Try : triesAt(Ctx, Source))
    Info.Tries.push_back(Try);
  ObjectOf[{Contexts[Ctx].Instance, Place}] = Objects.size();
  Objects.push_back(std::move(Info));
  return Objects.size() - 1;
}

void CLowering::makeTemporary(unsigned Ctx, const Stmt *Source, COperand Place,
                              QualType Type, const Stmt *WalkFrom,
                              bool bMaybe) {
  // Once: a temporary bound and materialized is one object.
  if (Place.Kind != EOperand::Place || objectOf(Ctx, Place.Id) != ~0u)
    return;
  // A part of an object under construction is no object of its own: it
  // ends with the whole (LOWERING.md §5.11).
  const CPlace &Made = IR.Places[Place.Id];
  if (!Made.Path.empty())
    return;
  CInstruction &Decl = emit(EOp::Decl, Ctx, Source);
  Decl.Target = Place;
  const unsigned DeclBlock = Current;
  const unsigned DeclIndex = IR.Blocks[Current].Instructions.size() - 1;
  // A default's temporary is its use's, which ends it (a `decl` of kind 3:
  // it doesn't end in this root).
  if (Ctx == 0 && (Root.Kind == ERootKind::DefaultArgument ||
                   Root.Kind == ERootKind::DefaultInitializer)) {
    Decl.Kind = 3;
    const unsigned Object =
        registerObject(Ctx, Source, Place.Id, Type, EObjectEnd::Owner);
    Objects[Object].bChain = false;
    return;
  }
  // Where it ends: from what makes it, past the tops of the contexts to
  // where each is evaluated.
  const Stmt *From =
      Made.Root == ERoot::Temporary &&
              isa_and_nonnull<Stmt>(Made.anchorStmt())
          ? Made.anchorStmt()
          : Source;
  if (WalkFrom)
    From = WalkFrom;
  CFullExpressionEnd End;
  End.bMaybe = bMaybe;
  unsigned At = Ctx;
  for (;;) {
    End = fullExpressionEnd(From, Context, End.bMaybe, Contexts[At].Top);

    if (!End.bLeft || At == 0 || !Contexts[At].Anchor)
      break;
    // A static local's initializer runs on its own way, which its splice
    // ends.
    if (Contexts[At].Kind == EContext::StaticInitializer) {
      End.At = Contexts[At].Anchor;
      End.bLeft = false;
      break;
    }
    From = Contexts[At].Anchor;
    At = Contexts[At].Parent;
  }
  // Out of a default's own expression: its use's, which ends it.
  if (End.bLeft && At == 0 &&
      (Root.Kind == ERootKind::DefaultArgument ||
       Root.Kind == ERootKind::DefaultInitializer)) {
    IR.Blocks[DeclBlock].Instructions[DeclIndex].Kind = 3;
    const unsigned Object =
        registerObject(Ctx, Source, Place.Id, Type, EObjectEnd::Owner);
    Objects[Object].bChain = false;
    return;
  }
  // A registration's closure lives until its guard ends (CONTRACTS.md
  // §1.C.5).
  if (Made.Root == ERoot::Temporary)
    if (const auto *Materialized = dyn_cast_or_null<MaterializeTemporaryExpr>(
            Made.anchorStmt()))
      for (CRegistration &Each : Registrations)
        if (Materialized->getSubExpr()->IgnoreImplicit()->IgnoreParens() ==
            Each.Callback) {
          End.Extending = Each.Guard;
          End.bMaybe = false;
          Each.Closure = Place;
          IR.RegistrationClosures.push_back(Place.Id);
        }
  if (End.Extending) {
    const unsigned Object =
        registerObject(Ctx, Source, Place.Id, Type, EObjectEnd::Extended);
    Objects[Object].bMaybe = End.bMaybe;
    ExtendedBy[{Contexts[At].Instance, End.Extending}].push_back(Object);
    return;
  }
  if (End.bStatic) {
    // A variable of static storage duration extends it: it never ends, and
    // nothing in the root ends it (N12).
    const unsigned Object =
        registerObject(Ctx, Source, Place.Id, Type, EObjectEnd::Owner);
    Objects[Object].bChain = false;
    IR.Blocks[DeclBlock].Instructions[DeclIndex].Kind = 3;
    return;
  }
  const unsigned Object =
      registerObject(Ctx, Source, Place.Id, Type, EObjectEnd::FullExpression);
  Objects[Object].bMaybe = End.bMaybe;
  // Of the copy of the code whose lowering ends it: where the walk stopped.
  if (End.Variable)
    EndsWith[{Contexts[At].Instance, End.Variable}].push_back(Object);
  else if (End.At)
    EndsAt[{Contexts[At].Instance, endKey(End.At)}].push_back(Object);
}

void CLowering::endObjects(unsigned Ctx, llvm::ArrayRef<unsigned> Ending,
                           const Stmt *Source) {
  for (const unsigned Object : Ending) {
    const CObjectInfo &Info = Objects[Object];
    addEnd(Ctx, Source, {EOperand::Place, Info.Place}, destructorOf(Info.Type),
           Info.bMaybe);
  }
}

void CLowering::addEnd(unsigned Ctx, const Stmt *Source, COperand Object,
                       const CXXDestructorDecl *Destructor, bool bMaybe) {
  if (PendingEnds.empty()) {
    PendingContext = Ctx;
    PendingSource = Source;
  }
  // One entry an object: a variable's destructor and its lifetime's end are
  // one end.
  for (CEnd &End : PendingEnds)
    if (End.Object == Object) {
      if (Destructor)
        End.Destructor = Destructor;
      End.bMaybe &= bMaybe;
      return;
    }
  PendingEnds.push_back({Object, Destructor, bMaybe});
}

void CLowering::flushEnds(bool bEdges, uint8_t Kind) {
  if (PendingEnds.empty())
    return;
  // One `ends` of the objects of each set of `try` blocks they were made in,
  // innermost first: a jump out of a `try` ends what was made in it while in
  // it, so an exception from one of their destructors goes to its handler
  // with what was made outside it still alive; what was made outside it ends
  // after, an exception from its destructors going where its own making's
  // would (LOWERING.md §5.11).
  llvm::SmallVector<CEnd, 4> Pending = std::move(PendingEnds);
  PendingEnds.clear();
  auto TriesOf = [&](const CEnd &End) -> const CObjectInfo * {
    if (End.Object.Kind != EOperand::Place)
      return nullptr;
    const unsigned Object = objectOf(PendingContext, End.Object.Id);
    return Object == ~0u ? nullptr : &Objects[Object];
  };
  const llvm::SmallVector<const Stmt *, 2> SourceTries =
      triesAt(PendingContext, PendingSource);
  llvm::SmallVector<llvm::SmallVector<CEnd, 4>, 2> Groups;
  llvm::SmallVector<const CObjectInfo *, 2> GroupMade;
  // (A way with no exceptional edges, a destroy way, keeps its one `ends`.)
  const bool bSplit = bEdges && Exceptions;
  for (const CEnd &End : Pending) {
    const CObjectInfo *Info = TriesOf(End);
    // Made where the jump is (or not an object of the root's): the jump's.
    const bool bAsSource =
        !bSplit || !Info || Info->Tries.size() >= SourceTries.size();
    unsigned iGroup = 0;
    for (; iGroup < Groups.size(); ++iGroup) {
      const CObjectInfo *Other = GroupMade[iGroup];
      const bool bOtherAsSource =
          !Other || Other->Tries.size() >= SourceTries.size();
      if (bAsSource && bOtherAsSource)
        break;
      if (!bAsSource && !bOtherAsSource && Info->Tries == Other->Tries)
        break;
    }
    if (iGroup == Groups.size()) {
      Groups.emplace_back();
      GroupMade.push_back(bAsSource ? nullptr : Info);
    }
    Groups[iGroup].push_back(End);
  }
  // The innermost first: the jump's own, then by how many `try` blocks
  // around them, most first.
  llvm::SmallVector<unsigned, 2> Order(Groups.size());
  std::iota(Order.begin(), Order.end(), 0u);
  llvm::stable_sort(Order, [&](unsigned Left, unsigned Right) {
    auto Depth = [&](unsigned Group) -> size_t {
      return GroupMade[Group] ? GroupMade[Group]->Tries.size() : ~size_t(0);
    };
    return Depth(Left) > Depth(Right);
  });
  for (const unsigned iGroup : Order) {
    const Stmt *Source =
        GroupMade[iGroup] ? GroupMade[iGroup]->Source : PendingSource;
    const unsigned Ctx =
        GroupMade[iGroup] ? GroupMade[iGroup]->Context : PendingContext;
    CInstruction &Made = emit(EOp::Ends, Ctx, Source);
    Made.Kind = Kind;
    Made.Ends = std::move(Groups[iGroup]);
    // By object: the set states no order.
    llvm::sort(Made.Ends, [](const CEnd &Left, const CEnd &Right) {
      return std::make_pair(Left.Object.Kind, Left.Object.Id) <
             std::make_pair(Right.Object.Kind, Right.Object.Id);
    });
    bool bThrows = false;
    for (const CEnd &End : Made.Ends)
      bThrows |= End.Destructor &&
                 mayThrow(cast<FunctionDecl>(End.Destructor), QualType());
    // A destructor that throws: on to its landing (LOWERING.md §5.6).
    if (bThrows && Exceptions && bEdges)
      throwing(Ctx, Source);
  }
}

const Stmt *CLowering::conditionKey(unsigned Ctx, const CFGBlock &Block) {
  const Stmt *Condition = Block.getTerminatorCondition(false);
  if (!Condition || skipped(Ctx, Condition))
    return nullptr;
  const CFullExpressionEnd End =
      fullExpressionEnd(Condition, Context, false, Contexts[Ctx].Top);
  if (!End.At || End.Extending || End.bStatic || End.bLeft)
    return nullptr;
  const Stmt *Key = endKey(End.At);
  // Only the condition of a statement: any other full expression is an
  // element its paths meet at.
  TraversalKindScope AsIs(Context, TK_AsIs);
  DynTypedNode Node = DynTypedNode::create(*Key);
  for (;;) {
    const auto Parents = parentsOf(Context, Node);
    if (Parents.empty())
      return nullptr;
    Node = parentOf(Node, Parents, Context);
    if (!Node.get<FullExpr>() && !Node.get<ParenExpr>())
      break;
  }
  const Stmt *Owner = Node.get<Stmt>();
  const Expr *Of = nullptr;
  if (const auto *If = dyn_cast_or_null<IfStmt>(Owner))
    Of = If->getCond();
  else if (const auto *While = dyn_cast_or_null<WhileStmt>(Owner))
    Of = While->getCond();
  else if (const auto *Do = dyn_cast_or_null<DoStmt>(Owner))
    Of = Do->getCond();
  else if (const auto *For = dyn_cast_or_null<ForStmt>(Owner))
    Of = For->getCond();
  if (!Of || endKey(Of) != Key)
    return nullptr;
  return Key;
}

bool CLowering::continuesIn(const CFGBlock &To, const Stmt *Key) {
  const Stmt *First = nullptr;
  for (const CFGElement &Element : To) {
    if (const auto Statement = Element.getAs<CFGStmt>())
      First = Statement->getStmt();
    break;
  }
  if (!First && To.empty())
    First = To.getTerminatorCondition(false);
  if (!First)
    return false;
  TraversalKindScope AsIs(Context, TK_AsIs);
  DynTypedNode Node = DynTypedNode::create(*First);
  for (;;) {
    if (Node.get<Stmt>() == Key)
      return true;
    if (!Node.get<Expr>())
      return false;
    const auto Parents = parentsOf(Context, Node);
    if (Parents.empty())
      return false;
    Node = parentOf(Node, Parents, Context);
  }
}

void CLowering::endJumpedBack(unsigned Ctx, const GotoStmt *Goto) {
  const LabelStmt *Label = Goto->getLabel()->getStmt();
  const SourceManager &SM = Context.getSourceManager();
  if (!Label ||
      !SM.isBeforeInTranslationUnit(Label->getBeginLoc(), Goto->getBeginLoc()))
    return;
  // The locals made since: alive here and declared between the label and
  // the jump, the newest first.
  llvm::SmallVector<unsigned, 4> Ending;
  for (unsigned Object = 0; Object < Objects.size(); ++Object) {
    const CObjectInfo &Info = Objects[Object];
    if (Info.End != EObjectEnd::Scope)
      continue;
    const CPlace &Place = IR.Places[Info.Place];
    const auto *Variable =
        Place.Root == ERoot::Local
            ? dyn_cast_or_null<VarDecl>(Place.anchorDecl())
            : nullptr;
    if (!Variable || isa<ParmVarDecl>(Variable))
      continue;
    const SourceLocation At = Variable->getLocation();
    if (!SM.isBeforeInTranslationUnit(Label->getBeginLoc(), At) ||
        !SM.isBeforeInTranslationUnit(At, Goto->getBeginLoc()))
      continue;
    // In scope at the jump: its block encloses the jump.
    TraversalKindScope AsIs(Context, TK_AsIs);
    const Stmt *Scope = nullptr;
    for (DynTypedNode Node = DynTypedNode::create(*Variable);;) {
      const auto Parents = parentsOf(Context, Node);
      if (Parents.empty())
        break;
      Node = parentOf(Node, Parents, Context);
      if (const auto *Compound = Node.get<CompoundStmt>()) {
        Scope = Compound;
        break;
      }
    }
    // Not one the CFG ends on the way out of its scope.
    const bool bEnded = llvm::any_of(
        IR.Blocks[Current].Instructions, [&](const CInstruction &Made) {
          return Made.Op == EOp::Ends &&
                 llvm::any_of(Made.Ends, [&](const CEnd &End) {
                   return End.Object.Kind == EOperand::Place &&
                          End.Object.Id == Info.Place;
                 });
        });
    if (Scope && !bEnded &&
        !SM.isBeforeInTranslationUnit(Goto->getBeginLoc(),
                                      Scope->getBeginLoc()) &&
        SM.isBeforeInTranslationUnit(Goto->getBeginLoc(), Scope->getEndLoc()))
      Ending.push_back(Object);
  }
  for (const unsigned Object : Ending)
    addEnd(Ctx, Goto, {EOperand::Place, Objects[Object].Place},
           destructorOf(Objects[Object].Type), false);
  flushEnds();
}

void CLowering::initializerEnds() {
  // The one rule (L6, N16): the full expression of an initializer ends
  // after the store or construction that initializes, for every kind of
  // initializer. A variable's (a local's, a static local's) ends at its
  // declaration statement, whose element stores first (fullExpressionEnd);
  // a default argument's and a default member initializer's used in braces
  // are kept by their root and end with their use's full expression, after
  // the parameter or the member is initialized. The others end at an
  // element of their own expression, so they are registered here and that
  // element doesn't end them; where they initialize does: a constructor's
  // member and base initializers and the default member initializers it
  // runs (at their CFGInitializer), a global's initializer (its root, after
  // the store).
  if (const auto *Constructor = dyn_cast_or_null<CXXConstructorDecl>(Function))
    for (const CXXCtorInitializer *Initializer : Constructor->inits())
      if (const Expr *Init = Initializer->getInit()) {
        InitializerKeys.insert(endKey(Init));
        if (const auto *Default = dyn_cast<CXXDefaultInitExpr>(Init))
          InitializerKeys.insert(endKey(Default->getExpr()));
      }
  if (Root.Kind == ERootKind::VariableInitializer && Root.Variable &&
      Root.Variable->getInit())
    InitializerKeys.insert(endKey(Root.Variable->getInit()));
}

void CLowering::endFullExpression(unsigned Ctx, const Stmt *At,
                                  bool bInitialized) {
  if (Ctx == 0 && !bInitialized && At && InitializerKeys.contains(endKey(At)))
    return;
  // Of a declaration, each variable's initializer.
  if (const auto *Declaration = dyn_cast_or_null<DeclStmt>(At))
    for (const Decl *Declared : Declaration->decls())
      if (const auto *Variable = dyn_cast<VarDecl>(Declared))
        if (const auto It = EndsWith.find({Contexts[Ctx].Instance, Variable});
            It != EndsWith.end()) {
          const llvm::SmallVector<unsigned, 2> Ending = std::move(It->second);
          EndsWith.erase(It);
          endObjects(Ctx, Ending, At);
        }
  flushEnds();
  const auto It = EndsAt.find({Contexts[Ctx].Instance, endKey(At)});
  if (It == EndsAt.end())
    return;
  const llvm::SmallVector<unsigned, 2> Ending = std::move(It->second);
  EndsAt.erase(It);
  endObjects(Ctx, Ending, At);
  flushEnds();
}

COperand CLowering::compute(unsigned Ctx, const Stmt *Source,
                            llvm::ArrayRef<COperand> Operands,
                            ECompute Kind) {
  return {EOperand::Register,
          emitResult(EOp::Compute, Ctx, Source, false, {}, Operands, nullptr,
                     static_cast<uint8_t>(Kind))};
}

QualType CLowering::rootTypeOf(const CPlace &Place) {
  const ERoot Root = Place.Root;
  // The roots whose anchor is an expression; of the others it is a
  // declaration or nothing, and isn't looked at.
  const Expr *E = nullptr;
  switch (Root) {
  case ERoot::Temporary:
  case ERoot::StaticLiteral:
  case ERoot::Heap:
  case ERoot::Exception:
    E = dyn_cast_or_null<Expr>(Place.anchorStmt());
    break;
  case ERoot::Local:
  case ERoot::ParamReferent:
  case ERoot::This:
  case ERoot::Global:
  case ERoot::ThreadLocal:
  case ERoot::Captured:
  case ERoot::ReturnSlot:
  case ERoot::Synthetic:
  case ERoot::MakerObject:
    return {};
  }
  if (!E)
    return {};
  switch (Root) {
  case ERoot::Temporary:
  case ERoot::StaticLiteral:
    return E->getType();
  case ERoot::Heap:
    if (const auto *New = dyn_cast<CXXNewExpr>(E))
      return New->getAllocatedType();
    return {};
  case ERoot::Exception:
    if (const auto *Throw = dyn_cast<CXXThrowExpr>(E);
        Throw && Throw->getSubExpr())
      return Throw->getSubExpr()->getType().getNonReferenceType();
    return {};
  case ERoot::Local:
  case ERoot::ParamReferent:
  case ERoot::This:
  case ERoot::Global:
  case ERoot::ThreadLocal:
  case ERoot::Captured:
  case ERoot::ReturnSlot:
  case ERoot::Synthetic:
  case ERoot::MakerObject:
    return {};
  }
  return {};
}

COperand CLowering::unknown(unsigned Ctx, const Stmt *S, EExclusion Reason) {
  ++Stats.Unknown[className(S)];
  Stats.Example.try_emplace(className(S), anchorOf(Ctx, S));
  if (Stats.Exclusions)
    Stats.Exclusions->add("lowering", Reason, anchorOf(Ctx, S));
  llvm::SmallVector<COperand, 4> Operands;
  // Each operand's value, also of one written in parentheses (the value is
  // the expression's inside them: `"=r"((m_Value))`, `"=r"((*&m_Value))`).
  for (const Stmt *Child : S->children())
    if (const auto *E = dyn_cast_or_null<Expr>(Child)) {
      if (const COperand Found = Values.lookup({Ctx, E}))
        Operands.push_back(Found);
      else if (const COperand Inside = Values.lookup({Ctx, E->IgnoreParens()}))
        Operands.push_back(Inside);
    }
  // Every frame place the unlowered subtree names, by its address
  // (CONTRACTS.md §1.C.3): what it does to them can't be told.
  {
    llvm::SmallPtrSet<const VarDecl *, 8> Named;
    llvm::SmallVector<const Stmt *, 16> Work{S};
    while (!Work.empty()) {
      const Stmt *At = Work.pop_back_val();
      if (!At)
        continue;
      if (const auto *Lambda = dyn_cast<LambdaExpr>(At)) {
        for (const Expr *Init : Lambda->capture_inits())
          Work.push_back(Init);
        continue;
      }
      if (const auto *Ref = dyn_cast<DeclRefExpr>(At)) {
        const VarDecl *Variable = dyn_cast<VarDecl>(Ref->getDecl());
        if (const auto *Binding = dyn_cast<BindingDecl>(Ref->getDecl()))
          Variable = dyn_cast_or_null<VarDecl>(Binding->getDecomposedDecl());
        if (Variable && Variable->hasLocalStorage() &&
            OwnDecls.contains(dyn_cast<Decl>(Variable->getDeclContext())) &&
            Named.insert(Variable).second)
          Operands.push_back(addressOf(Ctx, S,
                                       Variable == Ref->getDecl()
                                           ? variablePlace(Ctx, Variable, Ref)
                                           : localPlace(Ctx, Variable)));
      }
      for (const Stmt *Child : At->children())
        Work.push_back(Child);
    }
  }
  const unsigned Register =
      emitResult(EOp::Unknown, Ctx, S,
                 isa<Expr>(S) && cast<Expr>(S)->isGLValue(), {}, Operands);
  IR.Blocks[Current].Instructions.back().ClassName = S->getStmtClassName();
  return {EOperand::Register, Register};
}

// Expressions.

const CEffectIndex::CUse *CLowering::useOf(unsigned Ctx,
                                            const Stmt *S) const {
  // In the subtrees the context evaluates, not past them: the top of a
  // splice is given to what its context says (ResultObject).
  // Of an operand listed by more than one parent (the operand of `co_await`
  // is also its common expression's), the use where it is evaluated.
  // (Of an element of braces with designators also in their syntactic
  // form, the operand of a `co_return`, whose promise call is given the
  // semantic form: the semantic form's use, which says where it is stored;
  // the designator's only gives it on to the syntactic form, which isn't
  // evaluated.)
  const CEffectIndex::CUse *Found = nullptr, *Designated = nullptr;
  for (const CEffectIndex *Index : Contexts[Ctx].Indexes)
    for (const CEffectIndex::CUse &Use : Index->usesOf(S)) {
      if (Use.Effect->Use != EUse::Unevaluated &&
          isa_and_nonnull<DesignatedInitExpr>(Use.Parent)) {
        if (!Designated)
          Designated = &Use;
        continue;
      }
      if (Use.Effect->Use != EUse::Unevaluated)
        return &Use;
      if (!Found)
        Found = &Use;
    }
  return Designated ? Designated : Found;
}

COperand CLowering::valueOf(unsigned Ctx, const Stmt *E) {
  if (!E)
    return {};
  // Each context evaluates its own subtrees.
  if (const auto It = Values.find({Ctx, E}); It != Values.end())
    return It->second;
  // No element evaluated it here: lower it now, its operands first (a node
  // the CFG never makes an element of is no surprise: parentheses, opaque
  // values, the forms that only give their operand on).
  if (stackNearlyExhausted())
    return withStack([&] { return valueOf(Ctx, E); });
  const auto *Logical = dyn_cast<BinaryOperator>(E);
  const bool Expected =
      isa<ParenExpr, OpaqueValueExpr, ImplicitCastExpr, FullExpr,
          CXXDefaultArgExpr, CXXDefaultInitExpr, SubstNonTypeTemplateParmExpr,
          CXXBindTemporaryExpr, MaterializeTemporaryExpr, ChooseExpr,
          GenericSelectionExpr, IntegerLiteral, FloatingLiteral,
          CharacterLiteral, CXXBoolLiteralExpr, CXXNullPtrLiteralExpr,
          GNUNullExpr, ConstantExpr>(E) ||
      (Logical && Logical->isLogicalOp());
  if (!Expected && !Elements.contains(E)) {
    ++Stats.OnDemand[className(E)];
    Stats.Example.try_emplace((llvm::Twine("ondemand ") + className(E)).str(),
                              anchorOf(Ctx, E));
    // A subtree the CFG leaves out (the operand of
    // `__builtin_dynamic_object_size`, the size of an array of variable
    // length in a type), as a CFG of its own in this context, where it is
    // needed, so that a conditional in it branches; unless a part of it was
    // lowered already, which a second evaluation would repeat.
    const bool Started = llvm::any_of(E->children(), [&](const Stmt *Child) {
      return Child && Values.count({Ctx, Child});
    });
    if (!Started)
      if (std::unique_ptr<CFG> Graph = graphOf(nullptr, E, false)) {
        const unsigned After = IR.block();
        lowerGraph(*Graph, Ctx, After);
        Current = After;
        if (const auto It = Values.find({Ctx, E}); It != Values.end())
          return It->second;
      }
  }
  if (!isa<OpaqueValueExpr>(E)) {
    const CEffects &Of = effectsOf(E, Context);
    llvm::SmallVector<const COperandEffect *, 4> Operands;
    for (const COperandEffect &Effect : Of.Operands)
      if (Effect.Use != EUse::Unevaluated && Effect.Use != EUse::Opaque &&
          Effect.Operand)
        Operands.push_back(&Effect);
    llvm::stable_sort(Operands, [](const COperandEffect *Left,
                                   const COperandEffect *Right) {
      return Left->Sequence < Right->Sequence;
    });
    // Not what runs at no point (below a constant, LOWERING.md §9).
    for (const COperandEffect *Effect : Operands)
      if (!Values.count({Ctx, Effect->Operand}) &&
          !skipped(Ctx, Effect->Operand) && !isa<LambdaExpr>(E) &&
          !isa<DeclStmt, CompoundStmt>(Effect->Operand))
        valueOf(Ctx, Effect->Operand);
  }
  lowerElement(Ctx, E);
  return Values.lookup({Ctx, E});
}

bool CLowering::madeHere(const Stmt *S, const Stmt *Anchor) {
  // The anchor of a temporary is the outermost node that has its object;
  // when that isn't an element of the CFG (parentheses, a full expression's
  // wrapper), the element below it makes it, unless a conditional between
  // them makes it on more than one way.
  if (!Anchor || Elements.contains(Anchor) || isa<CXXBindTemporaryExpr>(S))
    return false;
  TraversalKindScope AsIs(Context, TK_AsIs);
  for (const Stmt *At = S; At != Anchor;) {
    const auto Parents = parentsOf(Context, *At);
    if (Parents.empty())
      return false;
    const auto *Parent =
        parentOf(DynTypedNode::create(*At), Parents, Context).get<Stmt>();
    if (!Parent || isa<AbstractConditionalOperator>(Parent))
      return false;
    At = Parent;
  }
  return true;
}

void CLowering::lowerElement(unsigned Ctx, const Stmt *S) {
  if (stackNearlyExhausted())
    return withStack([&] { lowerElement(Ctx, S); });
  COperand Result = lowerStmt(Ctx, S);
  if (isa<Expr>(S))
    Values[{Ctx, S}] = Result;
  // A temporary made by what its place is of begins when that is done:
  // every temporary is made by an instruction of its own (LOWERING.md
  // §5.11).
  if (const auto It = ResultObjects.find({Ctx, S}); It != ResultObjects.end())
    if (const COperand Made = It->second; Made.Kind == EOperand::Place) {
      const CPlace &Place = IR.Places[Made.Id];
      if (Place.Root == ERoot::Temporary && Place.Path.empty() &&
          Place.Context == Ctx &&
          (Place.anchorKey() == S ||
           madeHere(S, Place.anchorStmt())))
        makeTemporary(Ctx, S, Made, cast<Expr>(S)->getType());
    }
  afterElement(Ctx, S);
  if (const auto *E = dyn_cast<Expr>(S))
    suspensionStep(Ctx, E);
}

void CLowering::suspensionStep(unsigned Ctx, const Expr *E) {
  // After `await_ready`: ready, it resumes at once; not, `await_suspend`
  // runs (LOWERING.md §5.2).
  if (const CoroutineSuspendExpr *Suspension = ReadyOf.lookup(E)) {
    const unsigned Resume = IR.block();
    const unsigned NotReady = IR.block();
    ResumeOf[Suspension] = Resume;
    endWith({{registrationResume(Ctx, Suspension, Resume), EEdge::Normal},
             {NotReady, EEdge::Normal}},
            ETerminator::Branch, Values.lookup({Ctx, E}), Suspension);
    Current = NotReady;
    Suspending = Suspension;
    return;
  }
  const CoroutineSuspendExpr *Suspension = SuspendOf.lookup(E);
  if (!Suspension)
    return;
  if (Suspending == Suspension)
    Suspending = nullptr;
  unsigned &Resume = ResumeOf[Suspension];
  if (!Resume)
    Resume = IR.block();
  // The registration's own `co_await`: its callback runs once, before its
  // `await_resume`, on every way there (CONTRACTS.md §1.C.5).
  const unsigned Ready = registrationResume(Ctx, Suspension, Resume);
  // A `bool` result: false resumes at once.
  if (E->getType()->isBooleanType()) {
    const unsigned Suspended = IR.block();
    endWith({{Suspended, EEdge::Normal}, {Ready, EEdge::Normal}},
            ETerminator::Branch, Values.lookup({Ctx, E}), Suspension);
    Current = Suspended;
  }
  ESuspend Kind = isa<CoyieldExpr>(Suspension) ? ESuspend::Yield
                                               : ESuspend::Await;
  if (Coroutine) {
    if (pastFullExpression(dyn_cast_or_null<Expr>(
            Coroutine->getInitSuspendStmt())) == Suspension)
      Kind = ESuspend::Initial;
    else if (pastFullExpression(dyn_cast_or_null<Expr>(
                 Coroutine->getFinalSuspendStmt())) == Suspension)
      Kind = ESuspend::Final;
  }
  emit(EOp::Suspend, Ctx, Suspension).Kind = static_cast<uint8_t>(Kind);
  // The way it is destroyed while suspended, a chain of its own.
  CChainSite Site;
  Site.Block = Current;
  Site.Instruction = IR.Blocks[Current].Instructions.size();
  Site.bDestroy = true;
  Site.Context = Ctx;
  Site.Source = Suspension;
  // The callbacks of the registrations alive on every way, before the
  // resume: on its only way after an awaiter that resumes through the
  // promise's handlers, on one of two ways after any other.
  const unsigned Suspended = Current;
  bool bDeclared = false;
  unsigned Spliced = Kind == ESuspend::Await || Kind == ESuspend::Yield
                         ? resumeSplices(Ctx, Suspension, Resume, bDeclared)
                         : Resume;
  // The registration's own: every way into its `await_resume` is through
  // its callback.
  if (Ready != Resume) {
    Spliced = Ready;
    bDeclared = true;
  }
  Current = Suspended;
  if (Spliced == Resume || bDeclared)
    endWith({{Spliced, EEdge::Normal}, {landing(Site), EEdge::Destroy}});
  else
    endWith({{Spliced, EEdge::Normal},
             {Resume, EEdge::Normal},
             {landing(Site), EEdge::Destroy}});
  Current = Resume;
  Entered.insert(Resume);
}

void CLowering::findRegistrations(const CoroutineBodyStmt *Body) {
  // A local G of automatic storage initialized by `co_await` of a resume
  // function's call whose argument is a lambda written there (not generic,
  // not a coroutine), G used nowhere else; the promise the function names;
  // no call of a function that returns twice (CONTRACTS.md §1.C.5).
  bool bPromise = false;
  if (const VarDecl *Promise = Body->getPromiseDecl())
    if (const auto *Class = Promise->getType()->getAsCXXRecordDecl();
        Class && Class->hasDefinition()) {
      auto Named = [](const CXXRecordDecl *Each) {
        return hasQualifiedName(Each, ResumePromises);
      };
      bPromise =
          Named(Class) || !Class->forallBases([&](const CXXRecordDecl *Base) {
            return !Named(Base);
          });
    }
  if (!bPromise)
    return;
  llvm::SmallVector<const Stmt *, 32> Work{Body->getBody()};
  llvm::DenseMap<const VarDecl *, unsigned> Uses;
  bool bReturnsTwice = false;
  std::vector<CRegistration> Found;
  while (!Work.empty()) {
    const Stmt *At = Work.pop_back_val();
    if (!At)
      continue;
    if (const auto *Lambda = dyn_cast<LambdaExpr>(At)) {
      for (const Expr *Init : Lambda->capture_inits())
        Work.push_back(Init);
      for (const LambdaCapture &Capture : Lambda->captures())
        if (Capture.capturesVariable())
          if (const auto *Variable =
                  dyn_cast<VarDecl>(Capture.getCapturedVar()))
            ++Uses[Variable];
      continue;
    }
    if (const auto *Ref = dyn_cast<DeclRefExpr>(At))
      if (const auto *Variable = dyn_cast<VarDecl>(Ref->getDecl()))
        ++Uses[Variable];
    if (const auto *Call = dyn_cast<CallExpr>(At))
      bReturnsTwice |= returnsTwice(Call->getDirectCallee());
    if (const auto *Declaration = dyn_cast<DeclStmt>(At)) {
      const VarDecl *Guard = nullptr;
      const CoawaitExpr *Await = nullptr;
      if (const LambdaExpr *Callback =
              registrationCallback(Declaration, &Guard, &Await)) {
        CRegistration Made;
        Made.Guard = Guard;
        Made.Callback = Callback;
        Made.Await = Await;
        Made.Declaration = Declaration;
        if (!Decided || !Decided->Refused.contains(Guard))
          Found.push_back(Made);
      }
    }
    for (const Stmt *Child : childrenOnce(At))
      Work.push_back(Child);
  }
  if (bReturnsTwice)
    return;
  // G has no other use.
  for (const CRegistration &Each : Found)
    if (!Uses.lookup(Each.Guard))
      Registrations.push_back(Each);
}

unsigned CLowering::registrationResume(unsigned Ctx,
                                       const CoroutineSuspendExpr *Suspension,
                                       unsigned Resume) {
  // Of a registration's own suspension, the one block of its callback on the
  // way into its `await_resume`; else the resume.
  for (const CRegistration &Each : Registrations)
    if (Each.Await == Suspension) {
      // (The iterator isn't kept across the splice, whose lowering can
      // insert into the map and so move its entries.)
      if (const auto It = RegistrationSplices.find(Suspension);
          It != RegistrationSplices.end())
        return It->second;
      const unsigned Splice = IR.block();
      RegistrationSplices[Suspension] = Splice;
      const unsigned Saved = Current;
      Current = Splice;
      spliceCallback(Ctx, Each, Suspension, Resume);
      Current = Saved;
      return Splice;
    }
  return Resume;
}

unsigned CLowering::resumeSplices(unsigned Ctx,
                                  const CoroutineSuspendExpr *Suspension,
                                  unsigned Resume, bool &bDeclared) {
  // The registrations alive on every way at the suspension, decided on the
  // IR (CONTRACTS.md §1.C.5): the first lowering records where each
  // suspension's `suspend` is, the second splices. A registration's own
  // `co_await` runs no earlier registration's callback (the framework
  // resumes it at once, not through the promise's handlers).
  bDeclared = false;
  bool bInBody = false;
  for (unsigned At = Ctx; At < Contexts.size(); At = Contexts[At].Parent) {
    bInBody |= At == BodyContext;
    if (At == 0)
      break;
  }
  if (!bInBody || Registrations.empty())
    return Resume;
  for (const CRegistration &Each : Registrations)
    if (Each.Await == Suspension)
      return Resume;
  if (!Decided) {
    SuspendBlocks.push_back({Suspension, Current});
    return Resume;
  }
  llvm::SmallVector<const CRegistration *, 2> Alive;
  if (const auto It = Decided->AliveAt.find(Suspension);
      It != Decided->AliveAt.end())
    for (const VarDecl *Guard : It->second)
      for (const CRegistration &Each : Registrations)
        if (Each.Guard == Guard)
          Alive.push_back(&Each);
  if (Alive.empty())
    return Resume;
  // Whether the awaiter resumes through the promise's handlers.
  if (const Expr *Common = Suspension->getCommonExpr())
    if (const auto *Awaiter =
            Common->getType().getNonReferenceType()->getAsCXXRecordDecl())
      bDeclared = isResumingAwaiter(Awaiter);
  // Each splice, the last made last.
  unsigned Next = Resume;
  for (auto It = Alive.rbegin(); It != Alive.rend(); ++It) {
    const unsigned Splice = IR.block();
    Current = Splice;
    spliceCallback(Ctx, **It, Suspension, Next);
    Next = Splice;
  }
  return Next;
}

void CLowering::decideRegistrations() {
  // A forward dataflow over the IR of the guards' places: may and must be
  // alive (a `decl` makes one; an `ends` or an `unwound` that lists it ends
  // it), on every edge.
  const unsigned nGuards = Registrations.size();
  llvm::DenseMap<unsigned, unsigned> GuardOf;
  for (unsigned Id = 0; Id < IR.Places.size(); ++Id) {
    const CPlace &Place = IR.Places[Id];
    if (Place.Root != ERoot::Local || !Place.Path.empty())
      continue;
    for (unsigned Guard = 0; Guard < nGuards; ++Guard)
      if (Place.anchorKey() == Registrations[Guard].Guard)
        GuardOf[Id] = Guard;
  }
  const unsigned nBlocks = IR.Blocks.size();
  std::vector<llvm::BitVector> MayIn(nBlocks, llvm::BitVector(nGuards));
  std::vector<llvm::BitVector> MustIn(nBlocks, llvm::BitVector(nGuards, true));
  std::vector<bool> Reached(nBlocks);
  MustIn[IR.Entry].reset();
  Reached[IR.Entry] = true;
  auto Apply = [&](unsigned Block, llvm::BitVector &May,
                   llvm::BitVector &Must) {
    auto Set = [&](const COperand &Operand, bool bAlive) {
      if (Operand.Kind != EOperand::Place)
        return;
      if (const auto It = GuardOf.find(Operand.Id); It != GuardOf.end()) {
        May[It->second] = bAlive || (May[It->second] && bAlive);
        Must[It->second] = bAlive;
      }
    };
    for (const CInstruction &Made : IR.Blocks[Block].Instructions) {
      if (Made.Op == EOp::Decl)
        Set(Made.Target, true);
      else if (Made.Op == EOp::Ends)
        for (const CEnd &End : Made.Ends)
          Set(End.Object, false);
      else if (Made.Op == EOp::Unwound)
        for (const COperand &Operand : Made.Operands)
          Set(Operand, false);
    }
  };
  llvm::SmallVector<unsigned, 32> Work{IR.Entry};
  while (!Work.empty()) {
    const unsigned Block = Work.pop_back_val();
    llvm::BitVector May = MayIn[Block], Must = MustIn[Block];
    Apply(Block, May, Must);
    for (const CEdge &Edge : IR.Blocks[Block].Successors) {
      const unsigned To = Edge.Block;
      bool bChanged = !Reached[To];
      if (!Reached[To]) {
        Reached[To] = true;
        MayIn[To] = May;
        MustIn[To] = Must;
      } else {
        llvm::BitVector NewMay = MayIn[To], NewMust = MustIn[To];
        NewMay |= May;
        NewMust &= Must;
        bChanged = NewMay != MayIn[To] || NewMust != MustIn[To];
        MayIn[To] = std::move(NewMay);
        MustIn[To] = std::move(NewMust);
      }
      if (bChanged)
        Work.push_back(To);
    }
  }
  // After each suspension's `suspend`: alive on every way, spliced; on some
  // ways only, the registration refused.
  for (const auto &[Suspension, Block] : SuspendBlocks) {
    if (!Reached[Block])
      continue;
    llvm::BitVector May = MayIn[Block], Must = MustIn[Block];
    Apply(Block, May, Must);
    auto &Alive = Decisions.AliveAt[Suspension];
    for (unsigned Guard = 0; Guard < nGuards; ++Guard)
      if (Must[Guard])
        Alive.push_back(Registrations[Guard].Guard);
      else if (May[Guard])
        Decisions.Refused.insert(Registrations[Guard].Guard);
    // In the order made.
    const SourceManager &SM = Context.getSourceManager();
    llvm::stable_sort(Alive, [&](const VarDecl *Left, const VarDecl *Right) {
      return SM.isBeforeInTranslationUnit(Left->getBeginLoc(),
                                          Right->getBeginLoc());
    });
  }
}

void CLowering::spliceCallback(unsigned Ctx, const CRegistration &Registration,
                               const Stmt *Anchor, unsigned Next) {
  // The callback's body as a lambda called in place: its by-copy captures
  // the registration closure's fields, its plain by-reference captures the
  // places they name. Its two ways out: on, and to the destroy way (it
  // returned an error and the coroutine ends).
  const LambdaExpr *Lambda = Registration.Callback;
  const CXXMethodDecl *Operator = Lambda->getCallOperator();
  OwnDecls.insert(Operator);
  const unsigned Inlined = context(EContext::InlinedLambda, Anchor, Ctx);
  Contexts[Inlined].Lambda = Lambda;
  Contexts[Inlined].Operator = Operator;
  Contexts[Inlined].Run = runWithin(Ctx, nullptr) ? Inlined : 0;
  Contexts[Inlined].Closure =
      Registration.Closure ? Registration.Closure : COperand{EOperand::Unknown};
  std::unique_ptr<CFG> Graph = graphOf(Operator, writtenBody(Operator), true);
  if (Graph) {
    index(Inlined, writtenBody(Operator));
    const unsigned After = IR.block();
    lowerGraph(*Graph, Inlined, After);
    Current = After;
  } else
    unknown(Ctx, Lambda);
  CChainSite Site;
  Site.Block = Current;
  Site.Instruction = IR.Blocks[Current].Instructions.size();
  Site.bDestroy = true;
  Site.Context = Ctx;
  Site.Source = Anchor;
  endWith({{Next, EEdge::Normal}, {landing(Site), EEdge::Destroy}});
}

bool CLowering::goesToUnhandled(const CChainSite &Site) const {
  if (!Coroutine || Site.bDestroy || Site.bTerminates)
    return false;
  if (inBody(Site.Context))
    return true;
  // [dcl.fct.def.coroutine]: the initial suspension's await_resume is in
  // the body's try.
  const auto *Initial =
      dyn_cast_or_null<CoroutineSuspendExpr>(pastFullExpression(
          dyn_cast_or_null<Expr>(Coroutine->getInitSuspendStmt())));
  if (!Initial || !Site.Source)
    return false;
  const Expr *Resume = Initial->getResumeExpr();
  llvm::SmallVector<const Stmt *, 8> Work{Resume};
  while (!Work.empty()) {
    const Stmt *S = Work.pop_back_val();
    if (!S)
      continue;
    if (S == Site.Source)
      return true;
    for (const Stmt *Child : childrenOnce(S))
      Work.push_back(Child);
  }
  return false;
}

bool CLowering::inBody(unsigned Ctx) const {
  for (unsigned At = Ctx;; At = Contexts[At].Parent) {
    if (At == BodyContext && BodyContext)
      return true;
    if (At == 0)
      return false;
  }
}

void CLowering::storeInto(unsigned Ctx, const Stmt *Source,
                          COperand Destination, const Expr *Value,
                          COperand Operand) {
  if (!Value || !Destination || !Operand)
    return;
  // A class or array was made at its result object already.
  if (initializesObject(Value) || Operand.Kind == EOperand::Object)
    return;
  if (Value->isGLValue())
    store(Ctx, Source, Destination, addressOf(Ctx, Source, Operand),
          EStore::Bind);
  else
    store(Ctx, Source, Destination, Operand, EStore::Init);
  // Of a default member initializer, the initializer where it is written.
  const Stmt *Written = Value;
  if (const auto *Default = dyn_cast<CXXDefaultInitExpr>(Value->IgnoreImplicit());
      Default && Default->getExpr())
    Written = Default->getExpr();
  IR.Blocks[Current].Instructions.back().OperandSources.assign(1, Written);
}

void CLowering::afterElement(unsigned Ctx, const Stmt *S) {
  const auto *E = dyn_cast<Expr>(S);
  if (!E)
    return;
  // What it is given to, past parents that only give it on and aren't
  // evaluated by an element of their own.
  const Expr *Given = E;
  const CEffectIndex::CUse *Use = useOf(Ctx, E);
  while (Use && Use->Effect->Use == EUse::Forward && isa<Expr>(Use->Parent) &&
         !Elements.contains(Use->Parent) &&
         !isa<AbstractConditionalOperator>(Use->Parent)) {
    Given = cast<Expr>(Use->Parent);
    Use = useOf(Ctx, Given);
  }
  if (!Use)
    return;
  // An arm of a conditional gives its register where the arm ends; of a
  // `?:` whose true arm is the opaque value, the common expression gives it
  // before the branch, which the false arm overrides.
  if (const auto *Conditional =
          dyn_cast<AbstractConditionalOperator>(Use->Parent)) {
    const auto *Binary = dyn_cast<BinaryConditionalOperator>(Conditional);
    const bool Arm = Given == Conditional->getTrueExpr() ||
                     Given == Conditional->getFalseExpr();
    const bool Common =
        Binary && Given == Binary->getCommon() &&
        Binary->getTrueExpr()->IgnoreParens() == Binary->getOpaqueValue();
    if ((Arm || Common) && !initializesObject(Conditional) &&
        !Conditional->getType()->isVoidType()) {
      const COperand Value = valueOf(Ctx, Given);
      CInstruction &Made = emit(EOp::Move, Ctx, Given);
      Made.Result = conditionalRegister(Ctx, Conditional);
      Made.Operands.push_back(Value);
      Made.bBinaryConditionalArm = Binary != nullptr;
    }
    return;
  }
  const CDestination &Into = Use->Effect->Into;
  if (Use->Effect->Use != EUse::Copy && Use->Effect->Use != EUse::Bind)
    return;
  // A part of an object made in place, stored when it is complete.
  switch (Into.Kind) {
  case EDestination::Field:
  case EDestination::Element:
  case EDestination::Base: {
    const auto *List = dyn_cast_or_null<Expr>(Into.Object);
    if (!List || !isa<InitListExpr, CXXParenListInitExpr>(List))
      return;
    const COperand Made = resultObjectOf(Ctx, List);
    COperand Part;
    if (Into.Kind == EDestination::Field && Into.Declaration)
      Part = fieldOf(Ctx, Given, Made, cast<ValueDecl>(Into.Declaration));
    else if (Into.Kind == EDestination::Element)
      Part = step(Ctx, Given, Made,
                  {EStep::Element, nullptr,
                   Into.Index < 8 ? static_cast<int>(Into.Index) : -1});
    else
      return;
    storeInto(Ctx, Given, Part, Given, valueOf(Ctx, Given));
    return;
  }
  case EDestination::Capture: {
    const auto *Lambda = dyn_cast_or_null<LambdaExpr>(Into.Object);
    if (!Lambda)
      return;
    const LambdaCapture &Capture = Lambda->capture_begin()[Into.Index];
    // A plain by-reference capture of a closure called in place: the
    // splice names the captured place, nothing loads the field, so it gets
    // nothing (CONTRACTS.md §1.C.2).
    if (Capture.capturesVariable() && Capture.getCaptureKind() == LCK_ByRef &&
        !(isa<VarDecl>(Capture.getCapturedVar()) &&
          cast<VarDecl>(Capture.getCapturedVar())->isInitCapture()) &&
        ((isCalledInPlace(Lambda, Context) &&
          !holdsItsReferences(Lambda->getLambdaClass(), Context)) ||
         registrationOf(Lambda)))
      return;
    const FieldDecl *Field = nullptr;
    if (Capture.capturesVariable())
      Field = captureField(Lambda, Capture.getCapturedVar());
    else {
      llvm::DenseMap<const ValueDecl *, FieldDecl *> Fields;
      FieldDecl *ThisField = nullptr;
      Lambda->getLambdaClass()->getCaptureFields(Fields, ThisField);
      Field = ThisField;
    }
    if (!Field)
      return;
    if (Capture.capturesVariable() && captureValue(Ctx, Lambda, Capture, Given))
      return;
    storeInto(Ctx, Given,
              fieldOf(Ctx, Given, resultObjectOf(Ctx, Lambda), Field), Given,
              valueOf(Ctx, Given));
    return;
  }
  case EDestination::None:
  case EDestination::Variable:
  case EDestination::Parameter:
  case EDestination::Designated:
  case EDestination::Return:
  case EDestination::Heap:
  case EDestination::Temporary:
  case EDestination::Thrown:
    return;
  }
}

unsigned CLowering::conditionalRegister(unsigned Ctx,
                                        const Expr *Conditional) {
  auto [It, Inserted] = Conditionals.try_emplace({Ctx, Conditional}, 0);
  if (Inserted) {
    It->second = IR.registerOf(Conditional, Conditional->isGLValue());
    IR.ConditionalRegisters.insert(It->second);
  }
  return It->second;
}

COperand CLowering::resultObjectOf(unsigned Ctx, const Expr *E) {
  if (const auto It = ResultObjects.find({Ctx, E}); It != ResultObjects.end())
    return It->second;
  auto Remember = [&](COperand Place) {
    ResultObjects[{Ctx, E}] = Place;
    return Place;
  };
  const CEffectIndex::CUse *Use = useOf(Ctx, E);
  if (!Use) {
    // The top of what the context evaluates.
    if (Contexts[Ctx].ResultObject)
      return Remember(Contexts[Ctx].ResultObject);
    if (const CXXCtorInitializer *Initializer = Initializers.lookup(E)) {
      const COperand Object = rootPlace(ERoot::This, nullptr);
      if (Initializer->isDelegatingInitializer())
        return Remember(Object);
      if (Initializer->isBaseInitializer())
        return Remember(baseOf(Ctx, E, Object,
                               Initializer->getBaseClass()->getAsCXXRecordDecl()));
      return Remember(fieldOf(
          Ctx, E, Object,
          Initializer->isIndirectMemberInitializer()
              ? static_cast<const ValueDecl *>(Initializer->getIndirectMember())
              : Initializer->getAnyMember()));
    }
    if (Root.Kind == ERootKind::VariableInitializer && Root.Variable &&
        E == Root.Variable->getInit())
      return Remember(slotOf(Ctx, Root.Variable));
    return Remember(rootPlace(ERoot::Temporary, E, Ctx));
  }
  const auto *Parent = dyn_cast<Expr>(Use->Parent);
  const CDestination &Into = Use->Effect->Into;
  switch (Use->Effect->Use) {
  case EUse::Forward:
    if (Parent && !isa<LambdaExpr>(Parent))
      return Remember(resultObjectOf(Ctx, Parent));
    // The value of a statement expression, through its compound statement.
    for (const CEffectIndex::CUse *Up = Use; Up && !isa<Expr>(Up->Parent);
         Up = useOf(Ctx, Up->Parent))
      if (const auto *Outer = useOf(Ctx, Up->Parent);
          Outer && isa<StmtExpr>(Outer->Parent))
        return Remember(resultObjectOf(Ctx, cast<Expr>(Outer->Parent)));
    return Remember(rootPlace(ERoot::Temporary, E, Ctx));
  case EUse::Copy:
  case EUse::Bind:
    switch (Into.Kind) {
    case EDestination::Variable:
      if (const auto *Variable = dyn_cast_or_null<VarDecl>(Into.Declaration))
        return Remember(slotOf(Ctx, Variable));
      break;
    case EDestination::Field:
      if (const auto *List = dyn_cast_or_null<Expr>(Into.Object);
          List && Into.Declaration)
        return Remember(fieldOf(Ctx, E, resultObjectOf(Ctx, List),
                                cast<ValueDecl>(Into.Declaration)));
      break;
    case EDestination::Base:
      if (const auto *List = dyn_cast_or_null<Expr>(Into.Object))
        if (const auto *Class = List->getType()->getAsCXXRecordDecl();
            Class && Into.Index < Class->getNumBases())
          return Remember(baseOf(
              Ctx, E, resultObjectOf(Ctx, List),
              Class->bases_begin()[Into.Index].getType()->getAsCXXRecordDecl()));
      break;
    case EDestination::Element:
      if (const auto *List = dyn_cast_or_null<Expr>(Into.Object)) {
        int Index = Into.Index < 8 ? static_cast<int>(Into.Index) : -1;
        // The filler, of every element it fills, and an element-wise copy.
        if (const auto *Init = dyn_cast<InitListExpr>(List);
            Init && Init->hasArrayFiller() && Into.Index >= Init->getNumInits())
          Index = -1;
        if (isa<ArrayInitLoopExpr>(List))
          Index = -1;
        return Remember(step(Ctx, E, resultObjectOf(Ctx, List),
                             {EStep::Element, nullptr, Index}));
      }
      break;
    case EDestination::Temporary:
      // A prvalue compound literal's initializer makes its result object.
      if (const auto *Literal =
              dyn_cast_or_null<CompoundLiteralExpr>(Into.Object);
          Literal && Literal->isPRValue() && !Literal->isFileScope())
        return Remember(resultObjectOf(Ctx, Literal));
      if (const auto *Made = dyn_cast_or_null<Expr>(Into.Object))
        return Remember(rootPlace(ERoot::Temporary, Made, Ctx));
      break;
    case EDestination::Parameter:
      return Remember(rootPlace(ERoot::Temporary, E, Ctx));
    case EDestination::Return:
      // `co_return v`: the parameter object of `return_value`, not what
      // the ramp returned.
      if (const auto *Coreturn = dyn_cast_or_null<CoreturnStmt>(Use->Parent)) {
        // The temporary the promise call materializes it in, when it does:
        // one object, not two (N7).
        if (const auto *Call = dyn_cast_or_null<CallExpr>(
                Coreturn->getPromiseCall()
                    ? Coreturn->getPromiseCall()->IgnoreImplicit()
                    : nullptr))
          for (const Expr *Argument : Call->arguments())
            if (const auto *Temporary = dyn_cast<MaterializeTemporaryExpr>(
                    Argument->IgnoreImpCasts());
                Temporary && Temporary->getSubExpr()->IgnoreParens() == E)
              return Remember(rootPlace(ERoot::Temporary, Temporary, Ctx));
        return Remember(rootPlace(ERoot::Temporary, E, Ctx));
      }
      if (Contexts[Ctx].Kind == EContext::InlinedLambda ||
          (Contexts[Ctx].Lambda && Contexts[Ctx].ResultObject))
        return Remember(Contexts[Ctx].ResultObject);
      for (unsigned At = Ctx; At; At = Contexts[At].Parent)
        if (Contexts[At].Kind == EContext::InlinedLambda)
          return Remember(Contexts[At].ResultObject);
      return Remember(rootPlace(ERoot::ReturnSlot, nullptr));
    case EDestination::Heap:
      if (const auto *New = dyn_cast_or_null<CXXNewExpr>(Into.Object)) {
        // The reserved placement form makes it where it is told.
        if (New->getOperatorNew() &&
            New->getOperatorNew()->isReservedGlobalPlacementOperator() &&
            New->getNumPlacementArgs() == 1)
          return Remember(
              derefOf(Ctx, New, valueOf(Ctx, New->getPlacementArg(0))));
        CPlace Place;
        Place.Root = ERoot::Heap;
        Place.setAnchor(New);
        Place.Context = Ctx;
        // A construction of the whole array makes every element; braces
        // make each element they name, of the array itself (D16).
        if (New->isArray() && !isa<InitListExpr, CXXParenListInitExpr>(E))
          Place.Path.push_back({EStep::Element, nullptr, -1});
        return Remember(placeOperand(Place));
      }
      break;
    case EDestination::Thrown:
      return Remember(rootPlace(ERoot::Exception, Into.Object, Ctx));
    case EDestination::Capture:
      if (const auto *Lambda = dyn_cast_or_null<LambdaExpr>(Into.Object)) {
        const LambdaCapture &Capture = Lambda->capture_begin()[Into.Index];
        llvm::DenseMap<const ValueDecl *, FieldDecl *> Fields;
        FieldDecl *ThisField = nullptr;
        Lambda->getLambdaClass()->getCaptureFields(Fields, ThisField);
        const FieldDecl *Field = Capture.capturesVariable()
                                     ? Fields.lookup(Capture.getCapturedVar())
                                     : ThisField;
        if (Field && Capture.capturesVariable())
          if (const COperand Own = ownCapture(Ctx, Lambda, Capture))
            return Remember(Own);
        if (Field)
          return Remember(
              fieldOf(Ctx, E, resultObjectOf(Ctx, Lambda), Field));
      }
      break;
    case EDestination::None:
    case EDestination::Designated:
      break;
    }
    break;
  case EUse::Access:
  case EUse::Update:
  case EUse::Write:
  case EUse::Dereference:
  case EUse::AddressOf:
  case EUse::CallObject:
  case EUse::Callee:
  case EUse::Condition:
  case EUse::Value:
  case EUse::Discarded:
  case EUse::Statement:
  case EUse::Unevaluated:
  case EUse::Opaque:
    break;
  }
  return Remember(rootPlace(ERoot::Temporary, E, Ctx));
}

const FieldDecl *CLowering::captureField(const LambdaExpr *Lambda,
                                         const ValueDecl *Captured) const {
  llvm::DenseMap<const ValueDecl *, FieldDecl *> Fields;
  FieldDecl *ThisField = nullptr;
  Lambda->getLambdaClass()->getCaptureFields(Fields, ThisField);
  return Fields.lookup(Captured);
}

COperand CLowering::capturePlace(unsigned Ctx, const LambdaExpr *Lambda,
                                 const ValueDecl *Captured, bool bRoot) {
  for (const LambdaCapture &Capture : Lambda->captures()) {
    if (!Capture.capturesVariable() || Capture.getCapturedVar() != Captured)
      continue;
    const FieldDecl *Field = captureField(Lambda, Captured);
    const COperand Closure =
        bRoot ? rootPlace(ERoot::This, nullptr) : Contexts[Ctx].Closure;
    // An init-capture is a member of the closure, by reference a reference
    // member: never the outer variable of its name.
    const auto *Init = dyn_cast<VarDecl>(Captured);
    // The explicit object parameter by reference is the enclosing function's
    // `This` (LOWERING.md §5.9): in the body of a lambda that leaves, the
    // closure's member that refers to it, as `[this]` is the member that
    // points to it.
    const auto *Self = dyn_cast<ParmVarDecl>(Captured);
    const bool bSelf = bRoot && Self && Self->isExplicitObjectParameter() &&
                       Self->getType()->isReferenceType() && Field;
    if (Capture.getCaptureKind() == LCK_ByRef &&
        !(Init && Init->isInitCapture()) && !bSelf &&
        (bRoot || !Field ||
         !holdsItsReferences(Lambda->getLambdaClass(), Context))) {
      // By reference: in the body of a lambda that leaves, what it refers
      // to (an enclosing lambda's copy of it, named by its member, when one
      // captured it by copy); inlined, the place the enclosing context names.
      if (bRoot)
        return rootPlace(ERoot::Captured,
                         referredByCapture(Lambda->getLambdaClass(), Captured));
      return variablePlace(scopeOf(Ctx), Captured, nullptr);
    }
    if (!Field)
      return {EOperand::Unknown};
    if (!bRoot)
      if (const COperand Own = capturedValue(Ctx, Lambda, Captured))
        return Own;
    COperand Place = fieldOf(Ctx, nullptr, Closure, Field);
    // An init capture by reference is a reference member.
    if (Field->getType()->isReferenceType())
      Place = derefOf(Ctx, nullptr, load(Ctx, nullptr, Place));
    return Place;
  }
  // An init capture is a member of its own.
  if (const auto *Variable = dyn_cast<VarDecl>(Captured);
      Variable && Variable->isInitCapture())
    for (const LambdaCapture &Capture : Lambda->captures())
      if (Capture.capturesVariable() && Capture.getCapturedVar() == Variable)
        return capturePlace(Ctx, Lambda, Variable, bRoot);
  return {};
}

/// Whether the captures of \p Lambda are those of CapturedValues.
static bool ownsCaptures(const LambdaExpr *Lambda, ASTContext &Context) {
  const CXXRecordDecl *Closure = Lambda->getLambdaClass();
  return splicedWhereCalled(Closure, Context) &&
         keepsCapturedValues(Closure, Context);
}

COperand CLowering::ownCapture(unsigned Ctx, const LambdaExpr *Lambda,
                               const LambdaCapture &Capture) {
  const auto *Variable = dyn_cast<VarDecl>(Capture.getCapturedVar());
  const FieldDecl *Field = Variable ? captureField(Lambda, Variable) : nullptr;
  if (!Field || !ownsCaptures(Lambda, Context))
    return {};
  const QualType Type = Field->getType();
  if (Type->isReferenceType() || Type->isArrayType() ||
      Type->isMemberPointerType())
    return {};
  const std::pair<std::pair<const CXXRecordDecl *, unsigned>, const ValueDecl *>
      Key{{Lambda->getLambdaClass(), Contexts[Ctx].Run}, Variable};
  if (const COperand Made = CapturedValues.lookup(Key))
    return Made;
  const COperand Own = rootPlace(ERoot::Local, Variable,
                                 context(EContext::Binding, Lambda, Ctx));
  CapturedValues[Key] = Own;
  return Own;
}

bool CLowering::captureValue(unsigned Ctx, const LambdaExpr *Lambda,
                             const LambdaCapture &Capture, const Expr *Given) {
  if (const COperand Own = ownCapture(Ctx, Lambda, Capture)) {
    // (An object was made there, resultObjectOf.)
    storeInto(Ctx, Given, Own, Given, valueOf(Ctx, Given));
    // (Whole from here; it ends with the closure object, whose end says so.)
    emit(EOp::InitDone, Ctx, Given).Target = Own;
    if (const auto *Variable = cast<VarDecl>(Capture.getCapturedVar());
        changedInCopies(Lambda->getLambdaClass(), Variable, Context)) {
      const COperand First = rootPlace(ERoot::Local, Variable,
                                       context(EContext::Binding, Lambda, Ctx));
      store(Ctx, Given, First, load(Ctx, Given, Own), EStore::Init);
      MadeWith[Own.Id] = First;
    }
    return true;
  }
  // Of a reference of an init capture what it is bound to. (A plain one is the
  // name, capturePlace.)
  const auto *Variable = dyn_cast<VarDecl>(Capture.getCapturedVar());
  const FieldDecl *Field = Variable ? captureField(Lambda, Variable) : nullptr;
  if (!Field || !Variable->isInitCapture() ||
      !Field->getType()->isReferenceType() || !ownsCaptures(Lambda, Context))
    return false;
  const COperand Bound = valueOf(Ctx, Given);
  if (Bound.Kind != EOperand::Place && Bound.Kind != EOperand::Register)
    return false;
  CapturedValues[{{Lambda->getLambdaClass(), Contexts[Ctx].Run}, Variable}] =
      Bound;
  return true;
}

void CLowering::startOfRun(unsigned Inlined, const LambdaExpr *Lambda,
                           const Expr *E) {
  // (Run by what is awaited, a coroutine or one that runs before the awaited
  // completes: other code can have run between. What blocks until it has run
  // lets none.)
  const auto *Given = cast<CallExpr>(E);
  const bool bLater =
      isa<CoroutineBodyStmt>(Contexts[Inlined].Operator->getBody()) ||
      llvm::any_of(
          closuresGivenTo(Given, Context), [&](const CClosureCall *Each) {
            return Each->bLater &&
                   (Each->Object ? Each->Object : Given->getArg(Each->iGiven))
                           ->getType()
                           ->getAsCXXRecordDecl() == Lambda->getLambdaClass();
          });
  if (bLater && coAwaited(Given, Context)) {
    emit(EOp::Suspend, Inlined, E).Kind =
        static_cast<uint8_t>(ESuspend::Initial);
    jump(IR.block());
  }
  if (MadeWith.empty())
    return;
  for (const LambdaCapture &Capture : Lambda->captures()) {
    if (!Capture.capturesVariable() || Capture.getCaptureKind() != LCK_ByCopy)
      continue;
    const COperand Own = capturePlace(Inlined, Lambda, Capture.getCapturedVar(),
                                      /*bRoot=*/false);
    if (Own.Kind != EOperand::Place)
      continue;
    const COperand First = MadeWith.lookup(Own.Id);
    if (!First)
      continue;
    const unsigned AsMade = IR.block();
    const unsigned After = IR.block();
    endWith({{After, EEdge::Normal}, {AsMade, EEdge::Normal}});
    Current = AsMade;
    store(Inlined, E, Own, load(Inlined, E, First), EStore::Init);
    jump(After);
    Current = After;
  }
}

COperand CLowering::variablePlace(unsigned Ctx, const ValueDecl *Declared,
                                  const Expr *Ref) {
  // The parameters of an inlined lambda, and its captures.
  for (unsigned At = Ctx;; At = scopeOf(At)) {
    const CContext &In = Contexts[At];
    if (In.Kind == EContext::InlinedLambda && In.Lambda) {
      if (const COperand Parameter = In.Parameters.lookup(Declared))
        return Parameter;
      // An init capture is a member of the closure, though its declaration
      // is in the call operator.
      const auto *Init = dyn_cast<VarDecl>(Declared);
      if (Init && Init->isInitCapture())
        if (const COperand Captured =
                capturePlace(At, In.Lambda, Declared, /*bRoot=*/false))
          return Captured;
      const DeclContext *Owner = Declared->getDeclContext();
      if (Owner == In.Operator)
        break;
      if (const COperand Captured =
              capturePlace(At, In.Lambda, Declared, /*bRoot=*/false))
        return Captured;
    }
    if (At == 0)
      break;
  }
  // In a block, what it captures: the variable itself (`__block`, or one that a
  // closure around the block captured by reference), or the block's member of
  // it, its copy or a reference's.
  if (Root.Kind == ERootKind::Block && Root.Block)
    if (const auto *Variable = dyn_cast<VarDecl>(Declared);
        Variable && Root.Block->getBlockDecl()->capturesVariable(Variable)) {
      if (!Variable->getType()->isReferenceType() &&
          !blockHasCopy(Root.Block->getBlockDecl(), Variable))
        return rootPlace(ERoot::Captured, Variable);
      COperand Place = step(0, Ref, rootPlace(ERoot::This, nullptr),
                            {EStep::Field, Variable, -1});
      if (Variable->getType()->isReferenceType())
        Place = derefOf(Ctx, Ref, load(Ctx, Ref, Place));
      return Place;
    }
  // In a lambda that leaves, its captures.
  if (Root.Kind == ERootKind::Lambda && Root.Lambda &&
      (Declared->getDeclContext() != Root.Function ||
       (isa<VarDecl>(Declared) && cast<VarDecl>(Declared)->isInitCapture())))
    if (const COperand Captured =
            capturePlace(0, Root.Lambda, Declared, /*bRoot=*/true))
      return Captured;
  if (const auto *Binding = dyn_cast<BindingDecl>(Declared)) {
    // The binding expression, per use (LOWERING.md §5.8).
    const Expr *Bound = Binding->getBinding();
    if (!Bound)
      return {EOperand::Unknown};
    const unsigned Use = context(EContext::Binding, Ref, Ctx);
    if (!splice(Bound, Use, /*bTemporaries=*/false))
      index(Use, Bound);
    return valueOf(Use, Bound);
  }
  const auto *Variable = dyn_cast<VarDecl>(Declared);
  if (!Variable)
    return {EOperand::Unknown};
  if (const auto *Parameter = dyn_cast<ParmVarDecl>(Variable)) {
    if (Contexts[Ctx].bParameterCopies)
      if (const VarDecl *Copy = Copies.lookup(Parameter))
        return variablePlace(Ctx, Copy, Ref);
    // The explicit object parameter taken by reference is the object, `This`
    // (O2; CONTRACTS.md §1); taken by value it is a local copy.
    if (isObjectParameter(Parameter))
      return rootPlace(ERoot::This, nullptr);
    // A reference to a function is the function, a value (#9): of a
    // parameter, the caller's, which can't be told.
    if (Parameter->getType()->isReferenceType() &&
        Parameter->getType()->getPointeeType()->isFunctionType())
      return {EOperand::Unknown};
    if (Parameter->getType()->isReferenceType())
      return localPlace(Ctx, Parameter, ERoot::ParamReferent);
    return localPlace(Ctx, Parameter);
  }
  // A reference of any storage is a slot holding the address of what it
  // refers to (N2).
  ERoot Storage = ERoot::Local;
  switch (Variable->getStorageDuration()) {
  case SD_Automatic:
  case SD_FullExpression:
    break;
  // Thread storage in every spelling, also those clang's storage duration
  // takes for static (hasThreadStorage).
  case SD_Thread:
  case SD_Static:
    Storage = hasThreadStorage(Variable) ? ERoot::ThreadLocal : ERoot::Global;
    break;
  // Not of a variable.
  case SD_Dynamic:
    return {EOperand::Unknown};
  }
  if (Storage != ERoot::Local) {
    const COperand Slot = rootPlace(Storage, Variable);
    // A namespace-scope or class-static `thread_local` with a dynamic
    // initializer: an access runs it the first time in each thread, as a
    // static local's runs once (the same `once` splice, with its exceptional
    // way; the seventh review's #7). ONCE IN A ROOT, at the access lowered
    // first: a later access is one after which it may have run, which an
    // access through the `once` join already is (the third lowering review's
    // D: spliced at every access, a chain of them each using the one before
    // twice was exponential). Not in its own initializer's root, nor in its
    // own initializer.
    const Expr *Init = splicedThreadLocalInitializer(Variable);
    if (Storage == ERoot::ThreadLocal && Init &&
        !(Root.Kind == ERootKind::VariableInitializer &&
          Root.Variable &&
          Root.Variable->getCanonicalDecl() == Variable->getCanonicalDecl()) &&
        SplicedThreadLocals.insert(Variable->getCanonicalDecl()).second) {
      const unsigned Once = context(EContext::StaticInitializer, Ref, Ctx);
      Contexts[Once].ResultObject = Slot;
      const unsigned First = IR.block();
      const unsigned After = IR.block();
      endWith({{First, EEdge::Normal}, {After, EEdge::Normal}},
              ETerminator::Once, Slot, Ref);
      Current = First;
      splice(Init, Once);
      storeInto(Ctx, Ref, Slot, Init, valueOf(Once, Init));
      endFullExpression(Once, Ref, true);
      jump(After);
    }
    if (Variable->getType()->isReferenceType())
      return Variable->getType()->getPointeeType()->isFunctionType()
                 ? load(Ctx, Ref, Slot)
                 : derefOf(Ctx, Ref, load(Ctx, Ref, Slot));
    return Slot;
  }
  // A variable of another root's function (a constant it uses without an
  // odr-use, from a lambda that leaves or a local class; review 6's #2): no
  // place of another root's frame is named here (the verifier checks it);
  // it is static data, whose constant value a read gives (castOf).
  if (!OwnDecls.contains(dyn_cast<Decl>(Variable->getDeclContext()))) {
    // A reference used so is bound to a constant place (it is usable in
    // constant expressions): that place, as in its own root, where it is
    // folded (CONTRACTS.md §1.C.4; a write through it from a lambda, a local
    // class or a block is a write of that place).
    if (const APValue *Bound =
            Variable->getType()->isReferenceType() &&
                    Variable->isUsableInConstantExpressions(Context)
                ? constantValueOf(Variable)
                : nullptr;
        Bound && Bound->isLValue() && !Bound->isNullPointer())
      if (const COperand Place = constantPlace(Ctx, Ref, *Bound);
          Place.Kind == EOperand::Place)
        return Place;
    const COperand Slot = rootPlace(ERoot::Global, Variable);
    if (Variable->getType()->isReferenceType())
      return derefOf(Ctx, Ref, load(Ctx, Ref, Slot));
    return Slot;
  }
  const COperand Local = localPlace(Ctx, Variable);
  // A reference names what it is bound to; one to a function is the
  // function, its slot's value (#9).
  if (Variable->getType()->isReferenceType() &&
      Variable->getType()->getPointeeType()->isFunctionType())
    return load(Ctx, Ref, Local);
  if (Variable->getType()->isReferenceType())
    return derefOf(Ctx, Ref, load(Ctx, Ref, Local));
  return Local;
}

llvm::SmallVector<COperand, 4>
CLowering::argumentsOf(unsigned Ctx, const Stmt *Call, const CEffects &Of,
                       llvm::SmallVectorImpl<const Stmt *> *Sources) {
  // A promise call the table treats as plumbing is a call by declaration
  // like any (CONTRACTS §1): its object and arguments bound in order.
  if (const auto *Promise = dyn_cast<CXXMemberCallExpr>(Call);
      Promise && isPromiseCall(Promise)) {
    llvm::SmallVector<COperand, 4> Arguments{
        valueOf(Ctx, Promise->getImplicitObjectArgument())};
    if (Sources)
      Sources->push_back(Promise->getImplicitObjectArgument());
    for (const Expr *Argument : Promise->arguments()) {
      COperand Given = valueOf(Ctx, Argument);
      if (Argument->isGLValue())
        Given = addressOf(Ctx, Call, Given);
      Arguments.push_back(Given);
      if (Sources)
        Sources->push_back(Argument);
    }
    return Arguments;
  }
  // In parameter order, the object first; by the table's destinations.
  struct COrdered {
    int Index;
    COperand Operand;
    const Stmt *Source;
  };
  llvm::SmallVector<COrdered, 4> Ordered;
  // A by-value explicit object is the argument its parameter is given, not
  // also the object (D10).
  llvm::DenseSet<const Expr *> Given;
  for (const COperandEffect &Effect : Of.Operands)
    if (const auto *Argument = dyn_cast_or_null<Expr>(Effect.Operand);
        Argument && (Effect.Use == EUse::Copy || Effect.Use == EUse::Bind) &&
        Effect.Into.Kind == EDestination::Parameter)
      Given.insert(Argument);
  for (const COperandEffect &Effect : Of.Operands) {
    const auto *Argument = dyn_cast_or_null<Expr>(Effect.Operand);
    if (!Argument)
      continue;
    if (Effect.Use == EUse::CallObject && Given.contains(Argument))
      continue;
    // Through a function pointer the object is an argument like any: of a
    // reference parameter its address, as `pk(x, q)` with `pk = kref` gives
    // it (the pairs of the second review).
    if (const auto *Called = dyn_cast<CallExpr>(Call);
        Effect.Use == EUse::CallObject && Called &&
        !Called->getDirectCallee() && !isa<CXXMemberCallExpr>(Called)) {
      COperand Object = valueOf(Ctx, Argument);
      if (Argument->isGLValue())
        Object = addressOf(Ctx, Call, Object);
      Ordered.push_back({-1, Object, Argument});
      continue;
    }
    if (Effect.Use == EUse::CallObject) {
      COperand Object = valueOf(Ctx, Argument);
      if (Effect.bPointee)
        Object = derefOf(Ctx, Call, Object);
      Ordered.push_back({-1, Object, Argument});
      continue;
    }
    // Given to a function named like an address-of helper (isAddressOfCall,
    // the effects pass's AddressOf use): its address, as its first argument.
    if (Effect.Use == EUse::AddressOf) {
      COperand Given = valueOf(Ctx, Argument);
      if (Argument->isGLValue())
        Given = addressOf(Ctx, Call, Given);
      Ordered.push_back({0, Given, Argument});
      continue;
    }
    if ((Effect.Use != EUse::Copy && Effect.Use != EUse::Bind) ||
        Effect.Into.Kind != EDestination::Parameter)
      continue;
    COperand Given = valueOf(Ctx, Argument);
    if (Argument->isGLValue())
      Given = addressOf(Ctx, Call, Given);
    Ordered.push_back({static_cast<int>(Effect.Into.Index), Given, Argument});
  }
  llvm::stable_sort(Ordered, [](const COrdered &Left, const COrdered &Right) {
    return Left.Index < Right.Index;
  });
  llvm::SmallVector<COperand, 4> Arguments;
  for (const COrdered &Each : Ordered) {
    Arguments.push_back(Each.Operand);
    if (Sources)
      Sources->push_back(Each.Source);
  }
  return Arguments;
}

/// The types of the argument \p Source as written, before the conversions
/// that give it to its parameter (CInstruction::OperandOwnTypes, CONTRACTS.md
/// §3.2): past parentheses, no-op, derived-to-base (also written as a cast)
/// and lvalue-to-rvalue conversions, an implicit one to `void *`, a
/// temporary, the implicit copy into a by-value parameter; of a conditional
/// each arm.
static llvm::SmallVector<QualType, 1> ownTypesOf(const Stmt *Source) {
  llvm::SmallVector<QualType, 1> Types;
  llvm::SmallVector<const Expr *, 2> Work;
  if (const auto *Argument = dyn_cast_or_null<Expr>(Source))
    Work.push_back(Argument);
  llvm::SmallPtrSet<const Expr *, 4> Seen;
  while (!Work.empty()) {
    const Expr *E = Work.pop_back_val()->IgnoreParens();
    if (!Seen.insert(E).second)
      continue;
    if (const auto *Cast = dyn_cast<CastExpr>(E);
        Cast && (Cast->getCastKind() == CK_NoOp ||
                 Cast->getCastKind() == CK_DerivedToBase ||
                 Cast->getCastKind() == CK_UncheckedDerivedToBase ||
                 Cast->getCastKind() == CK_LValueToRValue ||
                 (isa<ImplicitCastExpr>(Cast) &&
                  Cast->getCastKind() == CK_BitCast &&
                  Cast->getType()->isVoidPointerType()))) {
      Work.push_back(Cast->getSubExpr());
      continue;
    }
    if (const auto *Temporary = dyn_cast<MaterializeTemporaryExpr>(E)) {
      Work.push_back(Temporary->getSubExpr());
      continue;
    }
    if (const auto *Bind = dyn_cast<CXXBindTemporaryExpr>(E)) {
      Work.push_back(Bind->getSubExpr());
      continue;
    }
    if (const auto *Construct = dyn_cast<CXXConstructExpr>(E);
        Construct && Construct->getNumArgs() == 1 &&
        Construct->getConstructor() &&
        Construct->getConstructor()->isCopyOrMoveConstructor() &&
        !Construct->isListInitialization() &&
        Construct->getParenOrBraceRange().isInvalid()) {
      Work.push_back(Construct->getArg(0));
      continue;
    }
    if (const auto *Conditional = dyn_cast<AbstractConditionalOperator>(E)) {
      Work.push_back(Conditional->getTrueExpr());
      Work.push_back(Conditional->getFalseExpr());
      continue;
    }
    // A local reference or pointer by what it names where it is made once
    // and never assigned (localNamedSource); past `*` of
    // the address of an object, that object.
    if (const auto *Ref = dyn_cast<DeclRefExpr>(E))
      if (const auto *Local = dyn_cast<VarDecl>(Ref->getDecl());
          Local && !isa<ParmVarDecl>(Local) &&
          (Local->hasLocalStorage() || Local->isInitCapture()))
        if (const Expr *Named = localNamedSource(Local)) {
          Work.push_back(Named);
          continue;
        }
    if (const auto *Star = dyn_cast<UnaryOperator>(E);
        Star && Star->getOpcode() == UO_Deref) {
      // The pointer, through the local pointers that name what it points to.
      const Expr *Pointer = Star->getSubExpr()->IgnoreParenImpCasts();
      for (unsigned Depth = 0; Depth < 8; ++Depth) {
        const auto *Ref = dyn_cast<DeclRefExpr>(Pointer);
        const auto *Local = Ref ? dyn_cast<VarDecl>(Ref->getDecl()) : nullptr;
        const Expr *Named =
            Local && !isa<ParmVarDecl>(Local) && Local->hasLocalStorage()
                ? localNamedSource(Local)
                : nullptr;
        if (!Named)
          break;
        Pointer = Named->IgnoreParenImpCasts();
      }
      if (const auto *Address = dyn_cast<UnaryOperator>(Pointer);
          Address && Address->getOpcode() == UO_AddrOf) {
        Work.push_back(Address->getSubExpr());
        continue;
      }
    }
    if (!E->getType().isNull())
      Types.push_back(E->getType().getNonReferenceType());
  }
  return Types;
}

const FunctionDecl *CLowering::awaitedFunction(const Expr *Operand) const {
  // Through parentheses, temporaries and recognised moves, to a call.
  for (const Expr *E = Operand; E;) {
    E = E->IgnoreParenImpCasts();
    if (const auto *Temporary = dyn_cast<MaterializeTemporaryExpr>(E)) {
      E = Temporary->getSubExpr();
      continue;
    }
    if (const auto *Bind = dyn_cast<CXXBindTemporaryExpr>(E)) {
      E = Bind->getSubExpr();
      continue;
    }
    if (const auto *Construct = dyn_cast<CXXConstructExpr>(E);
        Construct && Construct->getNumArgs() == 1 &&
        Construct->getConstructor()->isCopyOrMoveConstructor()) {
      E = Construct->getArg(0);
      continue;
    }
    const auto *Call = dyn_cast<CallExpr>(E);
    if (!Call)
      return nullptr;
    const FunctionDecl *Callee = Call->getDirectCallee();
    if (Callee && Call->getNumArgs() == 1 &&
        CDefaultContracts().contractOf(Callee, 1, ECallForm::Call).Result ==
            EResult::Argument) {
      E = Call->getArg(0);
      continue;
    }
    return Callee;
  }
  return nullptr;
}

void CLowering::partsBefore(const CoroutineSuspendExpr *Suspension) {
  // Up through the expressions it is in: an operand of braces, parentheses
  // or a capture of an aggregate, closure or array with a part of a class
  // before it.
  TraversalKindScope AsIs(Context, TK_AsIs);
  auto OfClass = [&](const Expr *Part) {
    if (!Part)
      return 0;
    const QualType Type = Context.getBaseElementType(Part->getType());
    const auto *Class = Type->getAsCXXRecordDecl();
    if (!Class)
      return 0;
    return Class->hasDefinition() && !Class->hasTrivialDestructor() ? 2 : 1;
  };
  // Of the parts before \p Child, the most a part of a class has: 1 a
  // class, 2 one with a destructor; -1 if \p Child isn't one of them.
  auto Before = [&](llvm::ArrayRef<const Expr *> Parts, const Stmt *Child) {
    int Most = 0;
    for (const Expr *Part : Parts) {
      if (Part == Child)
        return Most;
      Most = std::max(Most, OfClass(Part));
    }
    return -1;
  };
  int Found = 0;
  DynTypedNode Node = DynTypedNode::create(*Suspension);
  while (true) {
    const Stmt *Child = Node.get<Stmt>();
    const auto Parents = parentsOf(Context, Node);
    if (!Child || Parents.empty())
      break;
    Node = parentOf(Node, Parents, Context);
    // An init-capture's initializer is its variable's, of the closure's.
    if (const auto *Variable = Node.get<VarDecl>();
        Variable && Variable->isInitCapture())
      for (const DynTypedNode &Each : parentsOf(Context, Node))
        if (Each.get<LambdaExpr>())
          Node = Each;
    const auto *Parent = Node.get<Expr>();
    if (!Parent)
      break;
    int Most = -1;
    if (const auto *List = dyn_cast<InitListExpr>(Parent);
        List && !isTransparentList(List) &&
        (List->getType()->isRecordType() || List->getType()->isArrayType())) {
      for (const InitListExpr *Form :
           {List, static_cast<const InitListExpr *>(List->getSyntacticForm()),
            static_cast<const InitListExpr *>(List->getSemanticForm())})
        if (Form && Most < 0)
          Most = Before({Form->getInits(), Form->getNumInits()}, Child);
    } else if (const auto *Parens = dyn_cast<CXXParenListInitExpr>(Parent)) {
      const llvm::ArrayRef<Expr *> Parts = Parens->getInitExprs();
      Most = Before({Parts.data(), Parts.size()}, Child);
    } else if (const auto *Lambda = dyn_cast<LambdaExpr>(Parent)) {
      llvm::SmallVector<const Expr *, 4> Parts(Lambda->capture_init_begin(),
                                               Lambda->capture_init_end());
      Most = Before(Parts, Child);
    }
    Found = std::max(Found, Most);
  }
  if (Found <= 0)
    return;
  ++Stats.SuspensionsInParts;
  if (Found == 2)
    ++Stats.SuspensionsInPartsWithDestructor;
  if (Stats.SuspensionsInPartsAt.size() < 4)
    Stats.SuspensionsInPartsAt.push_back(Suspension->getBeginLoc());
}

void CLowering::suspensionRoles(const Stmt *Subtree) {
  // The roles of the statements of the subtree the CFG doesn't tell: each
  // suspension's parts, each `co_return`'s promise call, each range-based
  // `for`'s end, what an assumption doesn't evaluate.
  llvm::SmallVector<const Stmt *, 32> Work{Subtree};
  llvm::DenseSet<const Stmt *> Seen;
  while (!Work.empty()) {
    const Stmt *S = Work.pop_back_val();
    if (!S || !Seen.insert(S).second)
      continue;
    for (const Stmt *Child : S->children())
      Work.push_back(Child);
    // Below a constant clang has the value of, and in a `constexpr`
    // variable's initializer, nothing runs (LOWERING.md §9).
    auto SkipBelow = [&](const Stmt *Top) {
      llvm::SmallVector<const Stmt *, 8> Below{Top};
      while (!Below.empty()) {
        const Stmt *Inner = Below.pop_back_val();
        if (!Inner || !skip(Inner, ~0u))
          continue;
        if (isa<CallExpr, CXXConstructExpr>(Inner))
          ++Stats.ConstantCalls;
        for (const Stmt *Child : Inner->children())
          Below.push_back(Child);
      }
    };
    if (const auto *Constant = dyn_cast<ConstantExpr>(S);
        Constant &&
        Constant->getResultStorageKind() != ConstantResultStorageKind::None) {
      SkipBelow(Constant->getSubExpr());
      ConstantTops[Constant->getSubExpr()] = Constant;
    }
    // A call of an immediate function outside a constant (a default's root):
    // nothing of its arguments runs either.
    if (const auto *Call = dyn_cast<CallExpr>(S);
        Call && Call->getDirectCallee() &&
        Call->getDirectCallee()->isImmediateFunction())
      for (const Stmt *Child : childrenOnce(Call))
        SkipBelow(Child);
    if (const auto *Declared = dyn_cast<DeclStmt>(S))
      for (const Decl *Each : Declared->decls())
        if (const auto *Variable = dyn_cast<VarDecl>(Each);
            constantInitializer(Variable))
          SkipBelow(Variable->getInit());
    // An assumption isn't evaluated (LOWERING.md §5.7).
    if (const auto *Attributed = dyn_cast<AttributedStmt>(S))
      for (const Attr *Attribute : Attributed->getAttrs())
        if (const auto *Assume = dyn_cast<CXXAssumeAttr>(Attribute)) {
          llvm::SmallVector<const Stmt *, 8> Assumed{Assume->getAssumption()};
          while (!Assumed.empty()) {
            const Stmt *Inner = Assumed.pop_back_val();
            if (!Inner || !skip(Inner, ~0u))
              continue;
            for (const Stmt *Child : childrenOnce(Inner))
              Assumed.push_back(Child);
          }
        }
    if (const auto *Suspension = dyn_cast<CoroutineSuspendExpr>(S)) {
      partsBefore(Suspension);
      if (const Expr *Ready = Suspension->getReadyExpr())
        ReadyOf[pastFullExpression(Ready)] = Suspension;
      if (const Expr *Suspend = Suspension->getSuspendExpr())
        SuspendOf[pastFullExpression(Suspend)] = Suspension;
      if (const Expr *Resume = Suspension->getResumeExpr())
        if (const FunctionDecl *Awaited =
                awaitedFunction(Suspension->getOperand()))
          AwaitedOf[pastFullExpression(Resume)] = Awaited;
      // The call a `co_await` awaits directly, as the verification of a kept
      // callable reads it (C2): its operand past these nodes only.
      if (const auto *Await = dyn_cast<CoawaitExpr>(Suspension);
          Await && Await->getOperand() &&
          !Await->getOperand()->isInstantiationDependent()) {
        const Expr *Operand = Await->getOperand();
        while (true) {
          if (const auto *Paren = dyn_cast<ParenExpr>(Operand))
            Operand = Paren->getSubExpr();
          else if (const auto *Implicit = dyn_cast<ImplicitCastExpr>(Operand))
            Operand = Implicit->getSubExpr();
          else if (const auto *Temporary =
                       dyn_cast<MaterializeTemporaryExpr>(Operand))
            Operand = Temporary->getSubExpr();
          else if (const auto *Bind = dyn_cast<CXXBindTemporaryExpr>(Operand))
            Operand = Bind->getSubExpr();
          else if (const auto *Cleanups = dyn_cast<ExprWithCleanups>(Operand))
            Operand = Cleanups->getSubExpr();
          else
            break;
        }
        // What is awaited must be the call's result itself: the awaiter is
        // made from it as it is (by `await_transform` and `operator co_await`
        // taking it, by reference or as their object), not from an object
        // converted from it (an `await_transform` taking another class).
        std::function<bool(const Expr *)> TakesOperand = [&](const Expr *E) {
          while (E) {
            if (const auto *Paren = dyn_cast<ParenExpr>(E))
              E = Paren->getSubExpr();
            else if (const auto *Implicit = dyn_cast<ImplicitCastExpr>(E))
              E = Implicit->getSubExpr();
            else if (const auto *Temporary = dyn_cast<MaterializeTemporaryExpr>(E))
              E = Temporary->getSubExpr();
            else if (const auto *Bind = dyn_cast<CXXBindTemporaryExpr>(E))
              E = Bind->getSubExpr();
            else if (const auto *Cleanups = dyn_cast<ExprWithCleanups>(E))
              E = Cleanups->getSubExpr();
            else
              break;
          }
          if (!E)
            return false;
          if (E == Operand)
            return true;
          const auto *Call = dyn_cast<CallExpr>(E);
          if (!Call)
            return false;
          if (const auto *Member = dyn_cast<CXXMemberCallExpr>(Call);
              Member && TakesOperand(Member->getImplicitObjectArgument()))
            return true;
          return llvm::any_of(Call->arguments(), TakesOperand);
        };
        if (isa<CallExpr>(Operand) && TakesOperand(Await->getCommonExpr()))
          AwaitedCalls[Operand] = Await->getOperand()->getType();
      }
    }
    // A `co_return`'s own promise call (row 8 (d) of CONTRACTS.md §1.C.2).
    if (const auto *Return = dyn_cast<CoreturnStmt>(S)) {
      if (const auto *Call = dyn_cast_or_null<CallExpr>(
              pastFullExpression(Return->getPromiseCall())))
        CoreturnCalls.insert(Call);
    }
    if (const auto *Loop = dyn_cast<CXXForRangeStmt>(S)) {
      if (Loop->getEndStmt())
        RangeLoops[Loop->getEndStmt()] = Loop;
      // The hidden iterators, for the rules (CFunctionIR::RangeLoopVariables).
      for (const DeclStmt *Hidden : {Loop->getBeginStmt(), Loop->getEndStmt()})
        if (Hidden && Hidden->isSingleDecl() && Loop->getLoopVariable())
          IR.RangeLoopVariables[Hidden->getSingleDecl()] =
              Loop->getLoopVariable();
    }
  }
}

/// The closures lowered where they run (splicedWhereCalled) that \p E is given
/// at an argument, with which: with \p bHandedOn the one a listed function
/// calls with the arguments after it, else those given to a parameter that runs
/// them.
static void closuresGiven(
    const CallExpr *E, ASTContext &Context, bool bHandedOn,
    llvm::SmallVectorImpl<std::pair<const CClosureCall *, const LambdaExpr *>>
        &Out) {
  for (const CClosureCall *Call : closuresGivenTo(E, Context)) {
    const CXXRecordDecl *Closure =
        (Call->Object ? Call->Object : E->getArg(Call->iGiven))
            ->getType()
            ->getAsCXXRecordDecl();
    if (Call->bArgumentsTold == bHandedOn &&
        splicedWhereCalled(Closure, Context))
      if (const LambdaExpr *Lambda = lambdaOfClosure(Closure, Context))
        Out.push_back({Call, Lambda});
  }
}

COperand CLowering::inlineLambda(unsigned Ctx, const CallExpr *E,
                                 const LambdaExpr *Lambda,
                                 const CXXMethodDecl *Operator, int iGiven) {
  OwnDecls.insert(Operator);
  const CEffects &Of = effectsOf(E, Context);
  llvm::SmallVector<COperand, 4> Arguments = argumentsOf(Ctx, E, Of);
  // (Of a function that hands them on: from the closure, a reference to it.)
  const bool bHandedOn = iGiven >= 0;
  // (Of a function object that holds it: the closure in it, given what the call
  // operator of that gets, of the same types.)
  const bool bErased = bHandedOn && isa<CXXOperatorCallExpr>(E) &&
                       E->getDirectCallee() &&
                       E->getDirectCallee()->getOverloadedOperator() == OO_Call;
  if (bErased) {
    if (!Arguments.empty())
      Arguments.front() = {EOperand::Unknown};
  } else if (bHandedOn) {
    Arguments.erase(Arguments.begin(),
                    Arguments.begin() +
                        std::min<size_t>(iGiven, Arguments.size()));
    if (!Arguments.empty())
      Arguments.front() = Arguments.front().Kind == EOperand::Object
                              ? Arguments.front()
                              : derefOf(Ctx, E, Arguments.front());
  }
  const unsigned Inlined = context(EContext::InlinedLambda, E, Ctx);
  // A static call operator has no object (and its lambda no capture): its
  // parameters are given the arguments from the first.
  // The explicit object parameter is given the closure.
  const bool bExplicit = Operator->isExplicitObjectMemberFunction();
  const unsigned First =
      bExplicit || (Operator->isStatic() && !bHandedOn) ? 0 : 1;
  {
    CContext &In = Contexts[Inlined];
    In.Lambda = Lambda;
    In.Operator = Operator;
    In.Run = Inlined;
    In.Closure = (First == 0 && !bExplicit) || Arguments.empty()
                     ? COperand{EOperand::Unknown}
                     : Arguments.front();
    if (!initializesObject(E) && !E->getType()->isVoidType()) {
      In.ResultRegister = IR.registerOf(E, E->isGLValue());
    }
  }
  // (Of an explicit object by reference, what that refers to; one written where
  // it is called is given as the place it is.)
  if (const COperand Object = Contexts[Inlined].Closure;
      bExplicit && !bHandedOn && Object.Kind != EOperand::Unknown &&
      Object.Kind != EOperand::Object && Object.Kind != EOperand::Place &&
      Operator->getParamDecl(0)->getType()->isReferenceType()) {
    const COperand Closure = derefOf(Ctx, E, Object);
    Contexts[Inlined].Closure = Closure;
  }
  // Not through `In`: resultObjectOf can lower (a placement argument), which
  // can add a context and move the others.
  if (initializesObject(E)) {
    const COperand ResultObject = resultObjectOf(Ctx, E);
    Contexts[Inlined].ResultObject = ResultObject;
  }
  // The parameters, given the arguments: a reference one is the place given,
  // a class one the object made for it, the rest stored.
  for (unsigned iParameter = 0; iParameter < Operator->getNumParams();
       ++iParameter) {
    const ParmVarDecl *Parameter = Operator->getParamDecl(iParameter);
    ++Contexts[Inlined].nAnswered;
    if (bExplicit && iParameter == 0) {
      const COperand Object = Contexts[Inlined].Closure;
      Contexts[Inlined].Parameters[Parameter] =
          Object.Kind == EOperand::Object ? COperand{EOperand::Place, Object.Id}
                                          : Object;
      continue;
    }
    COperand Given = iParameter + First < Arguments.size()
                         ? Arguments[iParameter + First]
                         : COperand{EOperand::Unknown};
    // (Handed on by reference: a parameter by value is given what it holds.)
    if (bHandedOn && iParameter + First >= Arguments.size()) {
      IR.Lent.insert(Parameter);
      parameters({Parameter}, Inlined);
      if (!Parameter->getType()->isReferenceType())
        Contexts[Inlined].Parameters[Parameter] =
            localPlace(Inlined, Parameter);
      continue;
    }
    if (bHandedOn && !bErased && !Parameter->getType()->isReferenceType() &&
        Given.Kind != EOperand::Object && Given.Kind != EOperand::Unknown) {
      const COperand Referred = derefOf(Inlined, E, Given);
      if (const auto *Class = Parameter->getType()->getAsCXXRecordDecl()) {
        // (A copy of it, which ends with the run.)
        const COperand Local = localPlace(Inlined, Parameter);
        const COperand From = addressOf(Inlined, E, Referred);
        CInstruction &Made = emit(EOp::Construct, Inlined, E);
        Made.Target = Local;
        for (const CXXConstructorDecl *Each : Class->ctors())
          if (Each->isCopyConstructor())
            Made.Declaration = Each;
        Made.Operands.push_back(From);
        Made.OperandSources.push_back(nullptr);
        Made.OperandOwnTypes.push_back({});
        declare(Inlined, E, Local, Parameter->getType(), true);
        Contexts[Inlined].Parameters[Parameter] = Local;
        continue;
      }
      Given = load(Inlined, E, Referred);
    }
    if (Parameter->getType()->isReferenceType())
      Contexts[Inlined].Parameters[Parameter] =
          Given.Kind == EOperand::Place || Given.Kind == EOperand::Object
              ? COperand{EOperand::Place, Given.Id}
              : derefOf(Inlined, E, Given);
    else if (Parameter->getType()->isRecordType() &&
             Given.Kind == EOperand::Object) {
      // (An object of its own, which ends when it returns.)
      const COperand Local = localPlace(Inlined, Parameter);
      declare(Inlined, E, Local, Parameter->getType(), true);
      store(Inlined, E, Local, Given, EStore::Init);
      Contexts[Inlined].Parameters[Parameter] = Local;
    } else {
      const COperand Local = localPlace(Inlined, Parameter);
      declare(Inlined, E, Local, Parameter->getType(), true);
      store(Inlined, E, Local, Given, EStore::Init);
      Contexts[Inlined].Parameters[Parameter] = Local;
    }
  }
  std::unique_ptr<CFG> Graph = graphOf(Operator, writtenBody(Operator), true);
  if (!Graph) {
    ++Stats.Unknown["InlinedLambdaWithoutCFG"];
    return unknown(Ctx, E);
  }
  if (Stats.Exclusions)
    Stats.Exclusions->Inlined.insert(Lambda->getLambdaClass());
  index(Inlined, writtenBody(Operator));
  startOfRun(Inlined, Lambda, E);
  const unsigned After = IR.block();
  lowerGraph(*Graph, Inlined, After);
  Current = After;
  // Its parameters of its own end when it returns.
  for (const ParmVarDecl *Parameter : Operator->parameters()) {
    const COperand Local = localPlace(Inlined, Parameter);
    if (Contexts[Inlined].Parameters.lookup(Parameter) == Local)
      addEnd(Inlined, E, Local, destructorOf(Parameter->getType()), false);
  }
  flushEnds();
  countBoundaries(Inlined);
  if (Contexts[Inlined].ResultObject)
    return Contexts[Inlined].ResultObject;
  if (Contexts[Inlined].ResultRegister)
    return {EOperand::Register, Contexts[Inlined].ResultRegister};
  return {};
}

COperand CLowering::call(unsigned Ctx, const CallExpr *E) {
  // The closure a listed function calls with the arguments after it, giving
  // back what it gives (`std::invoke`): that call.
  llvm::SmallVector<std::pair<const CClosureCall *, const LambdaExpr *>, 1>
      Given;
  closuresGiven(E, Context, /*bHandedOn=*/true, Given);
  if (Given.size() == 1) {
    const auto [Call, Lambda] = Given.front();
    if (const CXXMethodDecl *Operator = operatorsRun(Lambda, *Call).front())
      return inlineLambda(Ctx, E, Lambda, Operator, Call->iGiven);
  }
  const COperand Result = callOf(Ctx, E);
  return runGiven(Ctx, E, Result);
}

void CLowering::countBoundaries(unsigned Inlined) {
  const unsigned nParameters = Contexts[Inlined].Operator->getNumParams();
  if (Contexts[Inlined].nAnswered < nParameters)
    ++Stats.Unknown["ClosureParameterUnanswered"];
  else if (Contexts[Inlined].nAnswered > nParameters)
    ++Stats.Unknown["ClosureParameterAnsweredTwice"];
}

COperand CLowering::runGiven(unsigned Ctx, const CallExpr *E, COperand Result) {
  llvm::SmallVector<std::pair<const CClosureCall *, const LambdaExpr *>, 1>
      Given;
  closuresGiven(E, Context, /*bHandedOn=*/false, Given);
  // What a body gives is what the call gives when the function that runs it
  // declares so; else it refers to nothing (boundariesJudged).
  unsigned ResultOfRun = 0;
  if (!initializesObject(E) && !E->getType()->isVoidType() &&
      llvm::any_of(Given,
                   [](const auto &Each) { return givesResult(*Each.first); }))
    ResultOfRun = IR.registerOf(E, E->isGLValue());
  for (const auto &[Call, Lambda] : Given) {
    COperand Closure = valueOf(Ctx, Call->Object);
    if (Closure.Kind == EOperand::Object)
      Closure = {EOperand::Place, Closure.Id};
    const unsigned Again = IR.block();
    const unsigned After = IR.block();
    jump(Again);
    Current = Again;
    llvm::SmallVector<CEdge, 2> Edges{{After, EEdge::Normal}};
    llvm::SmallVector<std::pair<const CXXMethodDecl *, unsigned>, 1> Bodies;
    for (const CXXMethodDecl *Operator :
         operatorsCalledInPlace(Lambda, Context)) {
      Bodies.push_back({Operator, IR.block()});
      Edges.push_back({Bodies.back().second, EEdge::Normal});
    }
    endWith(Edges);
    for (const auto &[Operator, First] : Bodies) {
      Current = First;
      OwnDecls.insert(Operator);
      IR.Unbound.insert(Operator);
      const unsigned Inlined = context(EContext::InlinedLambda, E, Ctx);
      Contexts[Inlined].Lambda = Lambda;
      Contexts[Inlined].Operator = Operator;
      Contexts[Inlined].Run = Inlined;
      Contexts[Inlined].Closure = Closure;
      if (ResultOfRun && givesResult(*Call))
        Contexts[Inlined].ResultRegister = ResultOfRun;
      if (Operator->getReturnType()->isRecordType()) {
        const COperand Made =
            givesResult(*Call) && initializesObject(E)
                ? resultObjectOf(Ctx, E)
                : rootPlace(ERoot::Temporary, Call->Object, Inlined);
        Contexts[Inlined].ResultObject = Made;
      }
      // (The explicit object is the closure.)
      llvm::ArrayRef<ParmVarDecl *> Bound = Operator->parameters();
      if (Operator->isExplicitObjectMemberFunction()) {
        ++Contexts[Inlined].nAnswered;
        Contexts[Inlined].Parameters[Bound.front()] = Closure;
        Bound = Bound.drop_front();
      }
      parameters(
          llvm::ArrayRef<const ParmVarDecl *>(Bound.data(), Bound.size()),
          Inlined);
      // (Judged as the parameters of a function: IR.Unbound.)
      if (boundaryAnswer(EBoundary::Parameter, wayOf(*Call)) ==
          EAnswer::Declared)
        Contexts[Inlined].nAnswered += Bound.size();
      std::unique_ptr<CFG> Graph =
          graphOf(Operator, writtenBody(Operator), true);
      if (!Graph) {
        ++Stats.Unknown["InlinedLambdaWithoutCFG"];
        unknown(Ctx, E);
        jump(Again);
        continue;
      }
      if (Stats.Exclusions)
        Stats.Exclusions->Inlined.insert(Lambda->getLambdaClass());
      index(Inlined, writtenBody(Operator));
      startOfRun(Inlined, Lambda, E);
      const unsigned Done = IR.block();
      lowerGraph(*Graph, Inlined, Done);
      Current = Done;
      for (const ParmVarDecl *Parameter : Bound)
        if (!Parameter->getType()->isReferenceType())
          addEnd(Inlined, E, localPlace(Inlined, Parameter),
                 destructorOf(Parameter->getType()), false);
      flushEnds();
      countBoundaries(Inlined);
      endWith({{Again, EEdge::Normal, /*bRunsAgain=*/true}});
    }
    Current = After;
  }
  return ResultOfRun ? COperand{EOperand::Register, ResultOfRun} : Result;
}

COperand CLowering::callOf(unsigned Ctx, const CallExpr *E) {
  // A pseudo destructor ends a scalar's lifetime.
  if (const auto *Pseudo = dyn_cast<CXXPseudoDestructorExpr>(
          E->getCallee()->IgnoreParens())) {
    COperand Object = valueOf(Ctx, Pseudo->getBase());
    if (Pseudo->isArrow())
      Object = derefOf(Ctx, E, Object);
    emit(EOp::EndLife, Ctx, E).Target = Object;
    return {};
  }
  // A lambda called where it is written: the object of its call operator, or
  // of a static one the object evaluated and dropped, or of one with an
  // explicit object parameter the first argument (the same call
  // inPlaceOperator answers for).
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(E->getDirectCallee());
  const bool bExplicitObject = Method &&
                               Method->isExplicitObjectMemberFunction() &&
                               Method->getOverloadedOperator() == OO_Call &&
                               E->getNumArgs() > 0;
  const bool bStatic = Method && Method->isStatic() &&
                       isa<CXXOperatorCallExpr>(E);
  for (const COperandEffect &Effect : effectsOf(E, Context).Operands)
    if (bExplicitObject
            ? Effect.Operand == E->getArg(0)
            : Effect.Use == (bStatic ? EUse::Discarded : EUse::CallObject))
      for (const Expr *Object = dyn_cast<Expr>(Effect.Operand); Object;) {
        Object = Object->IgnoreParenImpCasts();
        if (const auto *Temporary = dyn_cast<MaterializeTemporaryExpr>(Object))
          Object = Temporary->getSubExpr();
        else if (const auto *Bind = dyn_cast<CXXBindTemporaryExpr>(Object))
          Object = Bind->getSubExpr();
        else if (const auto *Lambda = dyn_cast<LambdaExpr>(Object)) {
          if (const CXXMethodDecl *Operator = inlinedOperator(Lambda, Context))
            return inlineLambda(Ctx, E, Lambda, Operator);
          break;
        } else
          break;
      }
  // A closure in place that is named: its body here too (splicedWhereCalled).
  if (Method && Method->getParent()->isLambda() &&
      Method->getOverloadedOperator() == OO_Call &&
      splicedWhereCalled(Method->getParent(), Context) &&
      llvm::any_of(closureCalls(Method->getParent(), Context),
                   [&](const CClosureCall &Each) { return Each.Site == E; }))
    if (const LambdaExpr *Lambda =
            lambdaOfClosure(Method->getParent(), Context))
      return inlineLambda(Ctx, E, Lambda, Method);
  // A call of an immediate function outside a constant (in a default's
  // root, which is the declaration's expression, not a use's rewritten one):
  // never runs; its value, or what can't be told (review 6's #5). Its
  // arguments are skipped too (suspensionRoles).
  if (const FunctionDecl *Immediate = E->getDirectCallee();
      Immediate && Immediate->isImmediateFunction())
    return immediateValue(Ctx, E);
  const CEffects &Of = effectsOf(E, Context);
  // A builtin that doesn't evaluate its arguments gives a number; its
  // arguments are an unevaluated operand (recorded, LOWERING.md §14).
  if (hasUnevaluatedOperands(E)) {
    if (Stats.Exclusions)
      Stats.Exclusions->add("lowering", EExclusion::UnevaluatedOperand,
                            anchorOf(Ctx, E));
    return compute(Ctx, E, {});
  }
  // Clang's address-of is an address taken, as `&` (isBuiltinAddressOf). A
  // function only named like one
  // (isAddressOfCall: `addressof`, `__addressof`, `fg_AddressOf` in any
  // namespace) is a call given the ADDRESS of its argument (argumentsOf,
  // the effects pass's AddressOf use): the argument's object is taken, what
  // the call gives is a call's result.
  if (isBuiltinAddressOf(E))
    return addressOf(Ctx, E, valueOf(Ctx, E->getArg(0)));
  llvm::SmallVector<const Stmt *, 4> Sources;
  const llvm::SmallVector<COperand, 4> Arguments =
      argumentsOf(Ctx, E, Of, &Sources);
  const FunctionDecl *Callee = E->getDirectCallee();
  // An operation of an atomic pointer: an access of its slot.
  if (const std::optional<COperand> Accessed = atomicCall(Ctx, E))
    return *Accessed;
  if (Callee &&
      Callee->getBuiltinID() == Builtin::BI__builtin_malterlib_destroy &&
      Arguments.size() == 2)
    return malterlibDestroy(Ctx, E, Arguments);
  // A cast helper's call (a DMibReturnsPart() parameter whose type its
  // result is without const, `fg_RemoveQualifiers`): the step that takes the
  // const away from its argument, as a cast is (CONTRACTS.md §2.12 phase 2).
  // A free or static function only: its arguments are its parameters. The
  // helper's definition is the check's (castHelperParameter: the result is
  // the parameter's object without its const); the argument as given is
  // checked to be that object too, a glvalue for a reference result and a
  // pointer for a pointer result, before the call is lowered so.
  auto SameObject = [&](QualType From, QualType To) {
    return Context.hasSameUnqualifiedType(From, To);
  };
  if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
      Callee && (!Method || !Method->isImplicitObjectMemberFunction()))
    if (const std::optional<unsigned> Helper =
            castHelperParameter(Callee, constFacts(), Context);
        Helper && *Helper < Arguments.size() && *Helper < E->getNumArgs()) {
      const Expr *Argument = E->getArg(*Helper);
      const QualType Result = E->getCallReturnType(Context);
      if (Argument->isGLValue() && Result->isReferenceType() &&
          SameObject(Argument->getType(), Result.getNonReferenceType()))
        // (A glvalue argument is given as its address, argumentsOf.)
        return derefOf(Ctx, E,
                       unconsted(Ctx, E, Argument, Arguments[*Helper],
                                 Argument->getType(),
                                 Result.getNonReferenceType()));
      if (!Argument->isGLValue() && Result->isPointerType() &&
          Argument->getType()->isPointerType() &&
          SameObject(Argument->getType()->getPointeeType(),
                     Result->getPointeeType()))
        return unconsted(Ctx, E, Argument, Arguments[*Helper],
                         Argument->getType()->getPointeeType(),
                         Result->getPointeeType());
    }
  // A builtin, by its ID (LOWERING.md §9's builtin list, review 6's #10):
  // a value computation, a call with a known meaning (or a library
  // function's, a call like any), or else an `unknown` over its operands.
  if (const unsigned Builtin = Callee ? Callee->getBuiltinID() : 0)
    switch (builtinClassOf(Builtin, Context)) {
    case EBuiltin::Value:
      return compute(Ctx, E, Arguments);
    case EBuiltin::Call:
      break;
    }
  ECall Kind = ECall::Direct;
  COperand CalleeValue;
  if (!Callee) {
    Kind = ECall::Indirect;
    const Expr *Designator = E->getCallee()->IgnoreParens();
    if (const auto *Member = dyn_cast<BinaryOperator>(Designator);
        Member && Member->isPtrMemOp())
      CalleeValue = valueOf(Ctx, Member->getRHS());
    else
      CalleeValue = valueOf(Ctx, E->getCallee());
  } else if (const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
             Method && Method->isVirtual()) {
    // Qualified: the callee named; else, of a known dynamic class, its
    // overrider; else the dynamic class's (dynamicTypeKnown).
    const auto *Member = dyn_cast<MemberExpr>(E->getCallee()->IgnoreParens());
    const Expr *Written = nullptr;
    if (const auto *MemberCall = dyn_cast<CXXMemberCallExpr>(E))
      Written = MemberCall->getImplicitObjectArgument();
    else if (E->getNumArgs())
      Written = E->getArg(0);
    if (!Member || !Member->hasQualifier()) {
      if (const CXXMethodDecl *Overrider = overriderIn(
              Method, dynamicTypeKnown(Method, Written,
                                       Arguments.empty() ? COperand{}
                                                         : Arguments.front())))
        Callee = Overrider;
      else
        Kind = ECall::Virtual;
    }
  }
  COperand ResultObject;
  bool Places = false;
  if (initializesObject(E))
    ResultObject = resultObjectOf(Ctx, E);
  else
    Places = E->isGLValue();
  const unsigned Register =
      E->getType()->isVoidType() || ResultObject
          ? 0
          : IR.registerOf(E, Places);
  CInstruction &Made = emit(EOp::Call, Ctx, E);
  Made.Result = Register;
  Made.Kind = static_cast<uint8_t>(Kind);
  Made.Declaration = Callee;
  Made.Operands.assign(Arguments.begin(), Arguments.end());
  Made.OperandSources.assign(Sources.begin(), Sources.end());
  for (const Stmt *Source : Sources)
    Made.OperandOwnTypes.push_back(ownTypesOf(Source));
  Made.Awaited = AwaitedOf.lookup(E);
  Made.AwaitedOperandType = AwaitedCalls.lookup(E);
  // The name rule, of each operand as it is written
  // (DMibKeepsGivenFunction C1 (c), (d)).
  Made.JudgedName = callTargetName(E);
  if (!Made.JudgedName.empty())
    for (unsigned k = 0; k < Sources.size() && k < 32; ++k)
      if (const auto *Argument = dyn_cast_or_null<Expr>(Sources[k]);
          Argument && namedCalleeCredits(E, Made.JudgedName, Argument))
        Made.NameCredits |= 1u << k;
  if (unsigned iFirst = 0; const FunctionDecl *Target = actorCallTarget(E, iFirst)) {
    // The operands are the object, then the call's arguments: of an
    // operator call the object is its first argument already.
    Made.BoundTarget = Target;
    Made.BoundFirst = isa<CXXOperatorCallExpr>(E) ? iFirst : iFirst + 1;
    for (unsigned k = Made.BoundFirst; k < Sources.size() && k < 32; ++k)
      if (const auto *Argument = dyn_cast_or_null<Expr>(Sources[k]);
          Argument && Argument->isXValue() &&
          !Argument->getType().isConstQualified())
        Made.BoundMoved |= 1u << k;
  }
  if (const auto *MemberCall = dyn_cast<CXXMemberCallExpr>(E))
    Made.ObjectType = MemberCall->getObjectType();
  else if (const auto *Operator = dyn_cast<CXXOperatorCallExpr>(E);
           Operator && Operator->getNumArgs() > 0 &&
           isa_and_nonnull<CXXMethodDecl>(Callee))
    Made.ObjectType = Operator->getArg(0)->getType();
  Made.Target = ResultObject;
  Made.Callee = CalleeValue;
  // A `co_return`'s own promise call (the pass decides row 8 (d) on the IR).
  Made.bCoreturn = CoreturnCalls.contains(E);
  const COperand Object =
      isa_and_nonnull<CXXDestructorDecl>(Callee) && !Arguments.empty()
          ? Arguments.front()
          : COperand{};
  // Whether it can throw: by the callee's type as called; through `.*` or
  // `->*`, the member pointer's.
  QualType CalledType = E->getCallee()->getType();
  if (const auto *Member =
          dyn_cast<BinaryOperator>(E->getCallee()->IgnoreParens());
      Member && Member->isPtrMemOp())
    CalledType = Member->getRHS()->getType();
  if (mayThrow(Callee, CalledType))
    throwing(Ctx, E);
  // A destructor called explicitly ends its object's lifetime, as `delete`
  // does (D19).
  if (Object && Object.Kind != EOperand::Unknown)
    emit(EOp::EndLife, Ctx, E).Target = Object;
  if (ResultObject)
    return ResultObject.Kind == EOperand::Place
               ? COperand{EOperand::Object, ResultObject.Id}
               : ResultObject;
  if (!Register)
    return {};
  return {EOperand::Register, Register};
}

COperand CLowering::malterlibDestroy(unsigned Ctx, const CallExpr *E,
                                    llvm::ArrayRef<COperand> Arguments) {
  // It runs the destructor of the dynamic type of `*p` (by the deleting
  // destructor in its sized mode, which frees nothing), as the explicit
  // destructor call `p->~T()` does: the same call of T's virtual destructor
  // (its overrider when the dynamic type is known), which can throw as that
  // destructor can, and the end of the object's lifetime. Before it, it reads
  // the dynamic type for the address of the complete object
  // (`dynamic_cast<void *>(p)`), which it stores into `*ppMemory` after; it
  // gives the dynamic type's size, a number.
  const Expr *Written = E->getArg(0);
  const CXXRecordDecl *Class = Written->getType()->getPointeeCXXRecordDecl();
  const CXXDestructorDecl *Destructor =
      Class && Class->hasDefinition() ? Class->getDefinition()->getDestructor()
                                      : nullptr;
  const COperand Object = derefOf(Ctx, E, Arguments[0]);
  load(Ctx, E, Object);
  const COperand Complete = {
      EOperand::Register,
      emitResult(EOp::Pointer, Ctx, E, false, {}, {Arguments[0]}, nullptr,
                 static_cast<uint8_t>(EPointer::Dynamic))};
  if (Destructor) {
    ECall Kind = ECall::Direct;
    const FunctionDecl *Called = Destructor;
    if (Destructor->isVirtual()) {
      if (const CXXMethodDecl *Overrider = overriderIn(
              Destructor, dynamicTypeKnown(Destructor, Written, Arguments[0])))
        Called = Overrider;
      else
        Kind = ECall::Virtual;
    }
    CInstruction &Made = emit(EOp::Call, Ctx, E);
    Made.Kind = static_cast<uint8_t>(Kind);
    Made.Declaration = Called;
    Made.Operands.push_back(Object);
    Made.OperandSources.push_back(Written);
    Made.OperandOwnTypes.push_back(ownTypesOf(Written));
    Made.ObjectType = Written->getType()->getPointeeType();
    if (mayThrow(Called, Called->getType()))
      throwing(Ctx, E);
  } else {
    // A destructor clang didn't resolve (Sema requires a virtual one): what
    // can't be told, as a call by the builtin's declaration is.
    CInstruction &Made = emit(EOp::Call, Ctx, E);
    Made.Declaration = E->getDirectCallee();
    Made.Operands.push_back(Object);
    throwing(Ctx, E);
  }
  if (Object.Kind != EOperand::Unknown)
    emit(EOp::EndLife, Ctx, E).Target = Object;
  store(Ctx, E, derefOf(Ctx, E, Arguments[1]), Complete, EStore::Assign);
  return compute(Ctx, E, {});
}

const CXXRecordDecl *CLowering::dynamicTypeKnown(const CXXMethodDecl *Method,
                                                 const Expr *Written,
                                                 const COperand &Object) const {
  // THE ONE PLACE `virtual` is decided (LOWERING.md §3): the object's
  // dynamic class, when it is known:
  // - the method or its class is `final`: the method's class;
  // - the object's static class (as written, before any conversion to a
  //   base) is `final`: that class;
  // - the object is a complete object (a variable, a temporary, or a member
  //   or an element of one, then any steps to a base: not through a
  //   reference or a pointer): its class;
  // - it is `This` (or a base of it) in a constructor or a destructor of
  //   the method's class or of a class derived from it: the constructor's
  //   class, while the object is made or destroyed.
  if (Method->hasAttr<FinalAttr>() || Method->getParent()->hasAttr<FinalAttr>())
    return Method->getParent();
  if (Written) {
    QualType Static = Written->IgnoreParenImpCasts()->getType();
    if (Static->isPointerType())
      Static = Static->getPointeeType();
    if (const auto *Class = Static->getAsCXXRecordDecl();
        Class && Class->hasDefinition() &&
        Class->getDefinition()->hasAttr<FinalAttr>())
      return Class->getDefinition();
  }
  if ((Object.Kind != EOperand::Place && Object.Kind != EOperand::Object) ||
      Object.Id >= IR.Places.size())
    return nullptr;
  const CPlace &Place = IR.Places[Object.Id];
  // The complete object's type: the root's declared type, then each member
  // and element step; the base steps after the last of them don't change
  // the dynamic type.
  QualType Type;
  if (Place.Root == ERoot::Temporary)
    Type = Place.Type;
  // Of the roots whose anchor is a declaration.
  else if (Place.Root == ERoot::Local || Place.Root == ERoot::Global ||
           Place.Root == ERoot::ThreadLocal ||
           Place.Root == ERoot::ParamReferent ||
           Place.Root == ERoot::Captured)
    if (const auto *Declared = dyn_cast_or_null<ValueDecl>(
            Place.anchorDecl()))
      Type = Declared->getType();
  QualType Complete = Place.Root == ERoot::This ? QualType() : Type;
  // A by-value member or element: of its declared class whatever its root
  // (review 6's #12).
  bool bMember = false;
  for (const CStep &Step : Place.Path) {
    if (Step.Kind == EStep::Base) {
      if (const auto *Base = dyn_cast_or_null<CXXRecordDecl>(Step.Declaration))
        Type = Context.getCanonicalTagType(Base);
      continue;
    }
    if (Step.Kind == EStep::Field &&
        isa_and_nonnull<FieldDecl>(Step.Declaration))
      Type = cast<FieldDecl>(Step.Declaration)->getType();
    else if (Step.Kind == EStep::Element && !Type.isNull() &&
             Type->isArrayType())
      Type = Type->getAsArrayTypeUnsafe()->getElementType();
    else
      return nullptr;
    Complete = Type;
    bMember = true;
  }
  if (!Complete.isNull()) {
    if (Complete->isReferenceType())
      return nullptr;
    if (bMember)
      return Complete->getAsCXXRecordDecl();
    switch (Place.Root) {
    case ERoot::Local:
    case ERoot::Temporary:
    case ERoot::Global:
    case ERoot::ThreadLocal:
    case ERoot::This:
      return Complete->getAsCXXRecordDecl();
    case ERoot::ParamReferent:
    case ERoot::Captured:
    case ERoot::ReturnSlot:
    case ERoot::Heap:
    case ERoot::Exception:
    case ERoot::StaticLiteral:
    case ERoot::Synthetic:
    case ERoot::MakerObject:
      return nullptr;
    }
    return nullptr;
  }
  if (Place.Root != ERoot::This)
    return nullptr;
  const auto *Structor = dyn_cast_or_null<CXXMethodDecl>(Function);
  if (!isa_and_nonnull<CXXConstructorDecl, CXXDestructorDecl>(Structor))
    return nullptr;
  const CXXRecordDecl *Class = Structor->getParent();
  const CXXRecordDecl *Declaring = Method->getParent();
  if (Class->getCanonicalDecl() == Declaring->getCanonicalDecl() ||
      (Class->hasDefinition() && Class->isDerivedFrom(Declaring)))
    return Class;
  return nullptr;
}

const CXXMethodDecl *CLowering::overriderIn(const CXXMethodDecl *Method,
                                            const CXXRecordDecl *Class) const {
  // The method a virtual call runs on an object of the known \p Class.
  if (!Class || !Class->hasDefinition())
    return nullptr;
  return Method->getCorrespondingMethodInClass(Class->getDefinition());
}

EBuiltin builtinClassOf(unsigned Builtin, const ASTContext &Context) {
  switch (Builtin) {
  // Value computations: what they give is computed from their operands.
  case Builtin::BI__builtin_expect:
  case Builtin::BI__builtin_expect_with_probability:
  case Builtin::BI__builtin_unpredictable:
  case Builtin::BI__builtin_constant_p:
  case Builtin::BI__builtin_is_constant_evaluated:
  case Builtin::BI__builtin_object_size:
  case Builtin::BI__builtin_dynamic_object_size:
  case Builtin::BI__builtin_popcount:
  case Builtin::BI__builtin_popcountl:
  case Builtin::BI__builtin_popcountll:
  case Builtin::BI__builtin_popcountg:
  case Builtin::BI__builtin_clz:
  case Builtin::BI__builtin_clzl:
  case Builtin::BI__builtin_clzll:
  case Builtin::BI__builtin_clzs:
  case Builtin::BI__builtin_clzg:
  case Builtin::BI__builtin_ctz:
  case Builtin::BI__builtin_ctzl:
  case Builtin::BI__builtin_ctzll:
  case Builtin::BI__builtin_ctzs:
  case Builtin::BI__builtin_ctzg:
  case Builtin::BI__builtin_ffs:
  case Builtin::BI__builtin_ffsl:
  case Builtin::BI__builtin_ffsll:
  case Builtin::BI__builtin_parity:
  case Builtin::BI__builtin_parityl:
  case Builtin::BI__builtin_parityll:
  case Builtin::BI__builtin_bswap16:
  case Builtin::BI__builtin_bswap32:
  case Builtin::BI__builtin_bswap64:
  case Builtin::BI__builtin_bitreverse8:
  case Builtin::BI__builtin_bitreverse16:
  case Builtin::BI__builtin_bitreverse32:
  case Builtin::BI__builtin_bitreverse64:
  case Builtin::BI__builtin_rotateleft8:
  case Builtin::BI__builtin_rotateleft16:
  case Builtin::BI__builtin_rotateleft32:
  case Builtin::BI__builtin_rotateleft64:
  case Builtin::BI__builtin_rotateright8:
  case Builtin::BI__builtin_rotateright16:
  case Builtin::BI__builtin_rotateright32:
  case Builtin::BI__builtin_rotateright64:
  case Builtin::BI__builtin_abs:
  case Builtin::BI__builtin_labs:
  case Builtin::BI__builtin_llabs:
  case Builtin::BI__builtin_fabs:
  case Builtin::BI__builtin_fabsf:
  case Builtin::BI__builtin_fabsl:
  case Builtin::BI__builtin_isnan:
  case Builtin::BI__builtin_isinf:
  case Builtin::BI__builtin_isfinite:
  case Builtin::BI__builtin_isnormal:
  case Builtin::BI__builtin_signbit:
  case Builtin::BI__builtin_huge_val:
  case Builtin::BI__builtin_huge_valf:
  case Builtin::BI__builtin_huge_vall:
  case Builtin::BI__builtin_inf:
  case Builtin::BI__builtin_inff:
  case Builtin::BI__builtin_infl:
  case Builtin::BI__builtin_nan:
  case Builtin::BI__builtin_nanf:
  case Builtin::BI__builtin_nanl:
  case Builtin::BI__builtin_nans:
  case Builtin::BI__builtin_nansf:
  case Builtin::BI__builtin_nansl:
  case Builtin::BI__builtin_classify_type:
    return EBuiltin::Value;
  // Calls with a known meaning, by their contract or the lowering's own
  // handling: the moves and forwards (their argument), the address of
  // (lowered as `&`), the coroutine frame's, the variadic list's, the
  // allocation, the copy and fill of bytes, `launder` and `assume_aligned`
  // (their argument, by the untyped result), the ones that don't return.
  case Builtin::BImove:
  case Builtin::BIforward:
  case Builtin::BImove_if_noexcept:
  case Builtin::BIforward_like:
  case Builtin::BIas_const:
  case Builtin::BIaddressof:
  case Builtin::BI__addressof:
  case Builtin::BI__builtin_addressof:
  case Builtin::BI__builtin_coro_size:
  case Builtin::BI__builtin_coro_frame:
  case Builtin::BI__builtin_coro_free:
  case Builtin::BI__builtin_coro_noop:
  case Builtin::BI__builtin_coro_resume:
  case Builtin::BI__builtin_coro_destroy:
  case Builtin::BI__builtin_coro_done:
  case Builtin::BI__builtin_coro_promise:
  case Builtin::BI__builtin_coro_align:
  case Builtin::BI__builtin_va_start:
  case Builtin::BI__builtin_va_end:
  case Builtin::BI__builtin_va_copy:
  case Builtin::BI__builtin_alloca:
  case Builtin::BI__builtin_operator_new:
  case Builtin::BI__builtin_operator_delete:
  case Builtin::BI__builtin_memcpy:
  case Builtin::BI__builtin_memmove:
  case Builtin::BI__builtin_memset:
  case Builtin::BI__builtin_memcmp:
  case Builtin::BI__builtin_strlen:
  case Builtin::BI__builtin_launder:
  case Builtin::BI__builtin_assume_aligned:
  case Builtin::BI__builtin_unreachable:
  case Builtin::BI__builtin_trap:
  case Builtin::BI__builtin_debugtrap:
  case Builtin::BI__builtin_verbose_trap:
  case Builtin::BI__builtin_setjmp:
  case Builtin::BI__builtin_longjmp:
    return EBuiltin::Call;
  default:
    // A library function clang knows (`memcpy`, `malloc`, `printf`, their
    // `__builtin_` forms, the standard library's), one that returns twice
    // (C4 takes every object at it), and every other builtin the table
    // doesn't list: a call by its declaration, like any (the default
    // contract: what it is given escapes, its result may refer to it), able
    // to throw unless clang declares it `nothrow`. Nothing about a builtin
    // the table doesn't list is assumed.
    return EBuiltin::Call;
  }
}

/// The value of the constant variable \p Variable, evaluated on the
/// declaration that has its initializer: the declaration a name refers to may
/// have none (a static data member's definition outside its class, an
/// `extern` declaration); none when no declaration has one that can be
/// evaluated.
static const APValue *constantValueOf(const VarDecl *Variable) {
  const VarDecl *Initialized = nullptr;
  const Expr *Init = Variable ? Variable->getAnyInitializer(Initialized) : nullptr;
  if (!Init || !Initialized || Init->isValueDependent() || Init->containsErrors())
    return nullptr;
  return Initialized->evaluateValue();
}

const APValue *nonOdrConstant(const Expr *E) {
  // A name of a variable or a static member, used without an odr-use
  // because it is a constant: its value.
  E = E->IgnoreParens();
  NonOdrUseReason Reason = NOUR_None;
  const ValueDecl *Named = nullptr;
  if (const auto *Reference = dyn_cast<DeclRefExpr>(E)) {
    Reason = Reference->isNonOdrUse();
    Named = Reference->getDecl();
  } else if (const auto *Member = dyn_cast<MemberExpr>(E)) {
    Reason = Member->isNonOdrUse();
    Named = Member->getMemberDecl();
  }
  switch (Reason) {
  case NOUR_None:
  // Not evaluated: no element of it is lowered.
  case NOUR_Unevaluated:
  // Discarded: nothing reads it.
  case NOUR_Discarded:
    return nullptr;
  case NOUR_Constant: {
    const auto *Variable = dyn_cast_or_null<VarDecl>(Named);
    if (!Variable)
      return nullptr;
    const APValue *Value = constantValueOf(Variable);
    if (!Value || !Variable->getType()->isReferenceType())
      return Value;
    // A reference's constant is what it refers to, never what reading it
    // gives (CONTRACTS.md §2.5.0, U5): the value of that only when it is a
    // constant variable itself; otherwise the place is read.
    if (!Value->isLValue() || Value->isNullPointer() ||
        (Value->hasLValuePath() && !Value->getLValuePath().empty()))
      return nullptr;
    const auto *Referent = dyn_cast_or_null<VarDecl>(
        Value->getLValueBase().dyn_cast<const ValueDecl *>());
    if (!Referent || Referent->getType()->isReferenceType() ||
        !Referent->isUsableInConstantExpressions(Referent->getASTContext()))
      return nullptr;
    return constantValueOf(Referent);
  }
  }
  return nullptr;
}

uint32_t CLowering::castsAwayOperands(const CInstruction &Made) {
  // A local declared so, given its value (malterlib-cast-away-const credits
  // only a reference or a const pointer, which get it where they are
  // declared): the value it is given is a view the const may be taken away
  // from through it, as one given to a parameter declared so.
  if (Made.Op == EOp::Store) {
    if (Made.Operands.empty() || Made.Target.Kind != EOperand::Place)
      return 0;
    const CPlace &Into = IR.Places[Made.Target.Id];
    return Into.Root == ERoot::Local && Into.Path.empty() &&
                   castsAwayLocal(declarationNamed(Into))
               ? 1u
               : 0u;
  }
  if (Made.Op != EOp::Call && Made.Op != EOp::Construct)
    return 0;
  const auto *Callee = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
  if (!Callee)
    return 0;
  const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
  const unsigned Shift = Made.Op == EOp::Call && Method &&
                                 Method->isImplicitObjectMemberFunction()
                             ? 1
                             : 0;
  uint32_t Mask = 0;
  // The object of a const member function declared so.
  if (Shift && Method->isConst() && !Made.Operands.empty() &&
      castAwayConstCredited(Method, constFacts(), Context))
    Mask |= 1u;
  for (unsigned k = Shift; k < Made.Operands.size() && k < DiscardedResultBit;
       ++k)
    if (k - Shift < Callee->getNumParams() &&
        castAwayConstCredited(Callee->getParamDecl(k - Shift), constFacts(),
                              Context))
      Mask |= 1u << k;
  return Mask;
}

bool CLowering::castsAwayLocal(const Decl *Declared) {
  const auto *Local = dyn_cast_or_null<VarDecl>(Declared);
  return Local && Local->isLocalVarDecl() &&
         castAwayConstCredited(Local, constFacts(), Context);
}

void CLowering::traceCastsAwayOperands(CInstruction &Made) {
  for (unsigned k = 0; k < Made.Operands.size() && k < 32; ++k) {
    if (!((Made.CastsAwayOperands >> k) & 1))
      continue;
    const auto *Operand = dyn_cast_or_null<Expr>(
        k < Made.OperandSources.size() ? Made.OperandSources[k] : nullptr);
    if (!Operand)
      continue;
    const CCastAwayConstTrace Trace =
        castAwayConstTrace(Operand, bodyOf(Made.Context), constFacts(), Context);
    for (const ValueDecl *Declared : Trace.Declarations)
      Made.OperandTraced.push_back({k, Declared});
  }
}

COperand CLowering::unconsted(unsigned Ctx, const Expr *E,
                              const Expr *Operand, COperand From,
                              QualType FromPointee, QualType ToPointee) {
  // The view it forms is of the declarations malterlib-cast-away-const's
  // peeling traces the operand back to (CONTRACTS.md §2.12 phase 2).
  const CCastAwayConstTrace Trace =
      castAwayConstTrace(Operand, bodyOf(Ctx), constFacts(), Context);
  const unsigned Register =
      emitResult(EOp::Pointer, Ctx, E, false, {}, {From}, nullptr,
                 static_cast<uint8_t>(EPointer::Unconst));
  CInstruction &Made = IR.Blocks[Current].Instructions.back();
  Made.ObjectType = FromPointee;
  Made.Type = ToPointee;
  Made.Traced.assign(Trace.Declarations.begin(), Trace.Declarations.end());
  Made.bUntraced = Trace.bUntraced;
  Made.bUntracedPlace = Trace.bUntracedPlace;
  return {EOperand::Register, Register};
}

const Decl *CLowering::bodyOf(unsigned Ctx) const {
  for (unsigned At = Ctx; At; At = Contexts[At].Parent)
    if (Contexts[At].Kind == EContext::InlinedLambda && Contexts[At].Operator)
      return Contexts[At].Operator;
  if (Root.Function)
    return Root.Function;
  if (Root.Block)
    return Root.Block->getBlockDecl();
  return Root.Method;
}

COperand CLowering::castOf(unsigned Ctx, const CastExpr *E) {
  const Expr *Operand = E->getSubExpr();
  const COperand Value = valueOf(Ctx, Operand);
  // (Of `ptr bits` and `ptr dynamic`: the type the result points or refers
  // to, as written, in Type; the phase rows read its const.)
  auto Pointer = [&](EPointer Kind, const Decl *Class = nullptr) {
    if (Value.Kind == EOperand::Null)
      return Value;
    const COperand Made = {
        EOperand::Register,
        emitResult(EOp::Pointer, Ctx, E, false, {}, {Value}, Class,
                   static_cast<uint8_t>(Kind))};
    if ((Kind == EPointer::Bits || Kind == EPointer::Dynamic) &&
        E->getType()->isPointerType())
      IR.Blocks[Current].Instructions.back().Type =
          E->getType()->getPointeeType();
    return Made;
  };
  // A place seen through another type (CONTRACTS.md §1.C.1): `ptr bits` of
  // its address, so the pass takes the object (row 10).
  auto Reinterpreted = [&]() -> COperand {
    const COperand Address = addressOf(Ctx, E, Value);
    const COperand Bits = {
        EOperand::Register,
        emitResult(EOp::Pointer, Ctx, E, false, {}, {Address}, nullptr,
                   static_cast<uint8_t>(EPointer::Bits))};
    IR.Blocks[Current].Instructions.back().Type =
        E->getType().getNonReferenceType();
    return derefOf(Ctx, E, Bits);
  };
  // A cast that removes const: `ptr unconst`, with the types its operand and
  // its result point or refer to (CONTRACTS.md §2.5.0, "A cast that removes
  // const forms a view": the rules judge it by its pointee type).
  auto Unconsted = [&](COperand From, QualType FromPointee,
                       QualType ToPointee) -> COperand {
    return unconsted(Ctx, E, Operand, From, FromPointee, ToPointee);
  };
  // Whether a pointer or reference changes its pointee's const.
  auto Qualification = [&]() -> COperand {
    QualType From = Operand->getType();
    QualType To = E->getType();
    if (E->isGLValue() || Operand->isGLValue())
      return Value;
    if (!From->isPointerType() || !To->isPointerType())
      return Value;
    const bool WasConst = From->getPointeeType().isConstQualified();
    const bool IsConst = To->getPointeeType().isConstQualified();
    if (WasConst == IsConst)
      return Value;
    if (IsConst || Value.Kind == EOperand::Null)
      return Pointer(EPointer::Const);
    return Unconsted(Value, From->getPointeeType(), To->getPointeeType());
  };
  // THE CAST TABLE (castClassOf) by kind; a missing row is a compile error.
#pragma clang diagnostic push
#pragma clang diagnostic error "-Wswitch"
  switch (E->getCastKind()) {
  case CK_LValueToRValue:
    // A constant read without an odr-use is its value (review 6's #2); a
    // function or member it designates was formed where it was initialized
    // (reported there once), not here.
    if (const APValue *Constant = nonOdrConstant(Operand);
        Constant && !E->getType()->isRecordType())
      return constantValue(Ctx, E, *Constant, E->getType(), {}, nullptr,
                           false);
    // A part of a template parameter object (a class-type template
    // argument) is a constant: what it designates, as a constant's value
    // (its functions were formed where the argument is written).
    if (const Expr *Base = Operand->IgnoreParenImpCasts();
        !E->getType()->isRecordType()) {
      while (true) {
        if (const auto *Member = dyn_cast<MemberExpr>(Base);
            Member && !Member->isArrow())
          Base = Member->getBase()->IgnoreParenImpCasts();
        else if (const auto *Element = dyn_cast<ArraySubscriptExpr>(Base))
          Base = Element->getBase()->IgnoreParenImpCasts();
        else
          break;
      }
      Expr::EvalResult Evaluated;
      if (const auto *Named = dyn_cast<DeclRefExpr>(Base);
          Named && isa<TemplateParamObjectDecl>(Named->getDecl()) &&
          E->EvaluateAsRValue(Evaluated, Context) &&
          !Evaluated.HasSideEffects)
        return constantValue(Ctx, E, Evaluated.Val, E->getType(), {}, nullptr,
                             false);
    }
    return load(Ctx, E, Value);
  case CK_LValueToRValueBitCast:
    // The bits of a place read as another type.
    return load(Ctx, E, Reinterpreted());
  case CK_NoOp:
    // A glvalue cast to const: the same place; of a reference the const of
    // the view is the type's, which the rules read. One that removes const
    // says so, like the pointer forms (N18): the place through a pointer
    // made `unconst`.
    if (E->isGLValue() && Operand->isGLValue()) {
      if (Operand->getType().isConstQualified() &&
          !E->getType().isConstQualified() && isa<ExplicitCastExpr>(E))
        return derefOf(Ctx, E,
                       Unconsted(addressOf(Ctx, E, Value), Operand->getType(),
                                 E->getType()));
      return Value;
    }
    return Qualification();
  case CK_DerivedToBase:
  case CK_UncheckedDerivedToBase: {
    COperand At = Value;
    const bool OfPointer = !E->isGLValue();
    for (const CXXBaseSpecifier *Base : E->path()) {
      const auto *Class = Base->getType()->getAsCXXRecordDecl();
      if (OfPointer)
        At = At.Kind == EOperand::Address
                 ? addressOf(Ctx, E,
                             baseOf(Ctx, E, {EOperand::Place, At.Id}, Class))
                 : (At.Kind == EOperand::Null
                        ? At
                        : COperand{EOperand::Register,
                                   emitResult(EOp::Pointer, Ctx, E, false, {},
                                              {At}, Class,
                                              static_cast<uint8_t>(
                                                  EPointer::Base))});
      else
        At = baseOf(Ctx, E, At, Class);
    }
    return At;
  }
  case CK_BaseToDerived:
  case CK_Dynamic: {
    const auto *Class = E->getType()->getPointeeCXXRecordDecl();
    if (!Class)
      Class = E->getType()->getAsCXXRecordDecl();
    if (E->isGLValue()) {
      // A dynamic cast of a reference reads the object's dynamic type, as
      // of a pointer (D7).
      if (E->getCastKind() == CK_Dynamic)
        load(Ctx, E, Value);
      const COperand Address = addressOf(Ctx, E, Value);
      const COperand Derived = {
          EOperand::Register,
          emitResult(EOp::Pointer, Ctx, E, false, {}, {Address}, Class,
                     static_cast<uint8_t>(EPointer::Derived))};
      // A dynamic cast to a reference throws when it fails.
      if (E->getCastKind() == CK_Dynamic)
        throwing(Ctx, E);
      return derefOf(Ctx, E, Derived);
    }
    // A dynamic cast of a pointer reads the object's dynamic type, as
    // `typeid` does (N18), and gives null when it fails: its own kind.
    if (E->getCastKind() == CK_Dynamic) {
      if (Value.Kind != EOperand::Null)
        load(Ctx, E, derefOf(Ctx, E, Value));
      return Pointer(EPointer::Dynamic, Class);
    }
    return Pointer(EPointer::Derived, Class);
  }
  case CK_BitCast: {
    if (E->isGLValue())
      return Reinterpreted();
    // One that also removes const, or adds it, says so (D20).
    const QualType From = E->getSubExpr()->getType();
    const QualType To = E->getType();
    if (From->isAnyPointerType() && To->isAnyPointerType()) {
      const bool bFromConst = From->getPointeeType().isConstQualified();
      const bool bToConst = To->getPointeeType().isConstQualified();
      if (bFromConst != bToConst) {
        const COperand Bits = Pointer(EPointer::Bits);
        if (!bToConst)
          return Unconsted(Bits, From->getPointeeType(), To->getPointeeType());
        return {EOperand::Register,
                emitResult(EOp::Pointer, Ctx, E, false, {}, {Bits}, nullptr,
                           static_cast<uint8_t>(EPointer::Const))};
      }
    }
    return Pointer(EPointer::Bits);
  }
  case CK_LValueBitCast:
  case CK_ReinterpretMemberPointer:
  case CK_ObjCObjectLValueCast:
    // `reinterpret_cast<T &>(x)`, a C-style cast to a reference.
    if (E->isGLValue())
      return Reinterpreted();
    return Pointer(EPointer::Bits);
  case CK_CPointerToObjCPointerCast:
  case CK_BlockPointerToObjCPointerCast:
  case CK_AnyPointerToBlockPointerCast:
    return Pointer(EPointer::Bits);
  case CK_ArrayToPointerDecay: {
    // The base of a subscript, which steps the array itself: nothing made
    // here (N18).
    TraversalKindScope AsIs(Context, TK_AsIs);
    DynTypedNode Node = DynTypedNode::create(*E);
    for (;;) {
      const auto Parents = parentsOf(Context, Node);
      if (Parents.empty())
        break;
      Node = parentOf(Node, Parents, Context);
      if (Node.get<ParenExpr>())
        continue;
      if (const auto *Subscript = Node.get<ArraySubscriptExpr>();
          Subscript && Subscript->getBase()->IgnoreParens() == E)
        return Value;
      break;
    }
    return addressOf(Ctx, E, step(Ctx, E, Value, {EStep::Element, nullptr, 0}));
  }
  case CK_FunctionToPointerDecay:
  case CK_BuiltinFnToFnPtr: {
    // Named anywhere but as a direct callee, a function's pointer is formed.
    const CEffectIndex::CUse *Use = useOf(Ctx, E);
    const bool Callee = Use && Use->Effect->Use == EUse::Callee;
    if (Value.Kind == EOperand::Function && !Callee)
      return functionValue(Ctx, E, Value.Function);
    return Value;
  }
  case CK_NullToPointer:
  case CK_NullToMemberPointer:
    return {EOperand::Null};
  case CK_IntegralToPointer:
    return Pointer(EPointer::FromInt);
  case CK_PointerToIntegral:
    return Pointer(EPointer::ToInt);
  case CK_UserDefinedConversion:
  case CK_ConstructorConversion:
  case CK_AtomicToNonAtomic:
  case CK_NonAtomicToAtomic:
  case CK_ToUnion:
  case CK_ARCProduceObject:
  case CK_ARCConsumeObject:
  case CK_ARCReclaimReturnedObject:
    return Value;
  case CK_ToVoid:
    return {};
  case CK_BaseToDerivedMemberPointer:
  case CK_DerivedToBaseMemberPointer:
    return Value;
  case CK_PointerToBoolean:
    return compute(Ctx, E, {Value}, ECompute::Truth);
  // An integral conversion between integer types: a fact for the rules (a
  // thread parameter passed on through it, CONTRACTS.md §2.8).
  case CK_IntegralCast: {
    const COperand Converted = compute(Ctx, E, {Value});
    if (CInstruction &Made = IR.Blocks[Current].Instructions.back();
        Converted.Kind == EOperand::Register && Made.Op == EOp::Compute &&
        Made.Result == Converted.Id && E->getType()->isIntegerType() &&
        !E->getType()->isBooleanType() &&
        E->getSubExpr()->getType()->isIntegerType())
      Made.bIntegerConversion = true;
    return Converted;
  }
  case CK_MemberPointerToBoolean:
  case CK_IntegralToBoolean:
  case CK_FloatingToBoolean:
  case CK_FixedPointToBoolean:
  case CK_FloatingComplexToBoolean:
  case CK_IntegralComplexToBoolean:
  case CK_MatrixCast:
  case CK_VectorSplat:
  case CK_IntegralToFloating:
  case CK_FloatingToFixedPoint:
  case CK_FixedPointToFloating:
  case CK_FixedPointCast:
  case CK_FixedPointToIntegral:
  case CK_IntegralToFixedPoint:
  case CK_FloatingToIntegral:
  case CK_BooleanToSignedIntegral:
  case CK_FloatingCast:
  case CK_FloatingRealToComplex:
  case CK_FloatingComplexToReal:
  case CK_FloatingComplexCast:
  case CK_FloatingComplexToIntegralComplex:
  case CK_IntegralRealToComplex:
  case CK_IntegralComplexToReal:
  case CK_IntegralComplexCast:
  case CK_IntegralComplexToFloatingComplex:
    return compute(Ctx, E, {Value});
  // A block copied to the heap: code the IR doesn't have.
  case CK_ARCExtendBlockObject:
  case CK_CopyAndAutoreleaseBlockObject:
    return unknown(Ctx, E);
  case CK_Dependent:
  case CK_AddressSpaceConversion:
  case CK_ZeroToOCLOpaqueType:
  case CK_IntToOCLSampler:
  case CK_HLSLVectorTruncation:
  case CK_HLSLMatrixTruncation:
  case CK_HLSLArrayRValue:
  case CK_HLSLElementwiseCast:
  case CK_HLSLAggregateSplatCast:
    llvm_unreachable("refused by refusalOf");
  }
#pragma clang diagnostic pop
  return unknown(Ctx, E);
}

COperand CLowering::lowerStmt(unsigned Ctx, const Stmt *S) {
  switch (S->getStmtClass()) {
  case Stmt::NoStmtClass:
    return {};
#define ABSTRACT_STMT(Type)
#define STMT(Type, Base)                                                       \
  case Stmt::Type##Class:                                                      \
    return of(Ctx, cast<Type>(S));
#include "clang/AST/StmtNodes.inc"
  }
  return {};
}

// The per-class lowering (LOWERING.md §9).

// Structural statements: the CFG's blocks and terminators are them.
#define STRUCTURAL(Type)                                                       \
  COperand CLowering::of(unsigned, const Type *) { return {}; }
STRUCTURAL(WhileStmt)
STRUCTURAL(LabelStmt)
STRUCTURAL(AttributedStmt)
STRUCTURAL(SwitchStmt)
STRUCTURAL(CaseStmt)
STRUCTURAL(DefaultStmt)
STRUCTURAL(NullStmt)
STRUCTURAL(ContinueStmt)
STRUCTURAL(BreakStmt)
STRUCTURAL(IfStmt)
STRUCTURAL(GotoStmt)
STRUCTURAL(ForStmt)
STRUCTURAL(DoStmt)
STRUCTURAL(CompoundStmt)
STRUCTURAL(CXXTryStmt)
STRUCTURAL(CXXForRangeStmt)
// `@autoreleasepool`: the graph has its body in place; the
// pool's push and pop touch nothing of the program's.
STRUCTURAL(ObjCAutoreleasePoolStmt)
#undef STRUCTURAL

// `for (id Object in Collection)`, the element the graph puts
// in the loop's condition block: the loop's branch is the graph's (either
// way); the element is an Objective-C object pointer, never a view of a C++
// object, so what the enumeration gives it is no view; the collection, an
// Objective-C object, is given to the enumeration, code that isn't known,
// which keeps nothing of the program's C++ objects.
COperand CLowering::of(unsigned, const ObjCForCollectionStmt *) { return {}; }

// `@synchronized (Object) { ... }`, the element the graph puts
// after the object's evaluation, before the body: taking the lock is a call of
// code that isn't known given the object (ECall::Message, as a message send);
// it can throw. Its release at the body's end gives nothing more.
COperand CLowering::of(unsigned Ctx, const ObjCAtSynchronizedStmt *S) {
  const Expr *Object = S->getSynchExpr();
  COperand Value = valueOf(Ctx, Object);
  if (Object->isGLValue())
    Value = addressOf(Ctx, Object, Value);
  CInstruction &Made = emit(EOp::Call, Ctx, S);
  Made.Kind = static_cast<uint8_t>(ECall::Message);
  Made.Operands.push_back(Value);
  Made.OperandSources.push_back(Object);
  Made.OperandOwnTypes.push_back(ownTypesOf(Object));
  throwing(Ctx, S);
  return {};
}

// `@throw Object;`: a throw (LOWERING.md §5.6) of an
// Objective-C object pointer, a value that is no view: where it goes is the
// route of any exception from here. (`@throw;` is only in an `@catch`, which
// stays refused.)
// An `@try`: its dispatch is its graph's terminator (the
// handlers, lowerGraph); its `@finally` is spliced where it runs (graphOf).
COperand CLowering::of(unsigned, const ObjCAtTryStmt *) { return {}; }
COperand CLowering::of(unsigned, const ObjCAtFinallyStmt *) { return {}; }

// An `@catch`'s parameter: an Objective-C object pointer to
// what was thrown, which no rule follows (an object of the runtime's, no
// view of the program's), given by `catchparam`. No `decl`: clang's graph
// ends no `@catch` parameter (as it ends no exception object), so it has no
// lifetime in the IR.
COperand CLowering::of(unsigned Ctx, const ObjCAtCatchStmt *S) {
  if (const VarDecl *Parameter = S->getCatchParamDecl()) {
    const COperand Place = localPlace(Ctx, Parameter);
    emit(EOp::CatchParam, Ctx, S).Target = Place;
  }
  return {};
}

COperand CLowering::of(unsigned Ctx, const ObjCAtThrowStmt *S) {
  if (const Expr *Thrown = S->getThrowExpr())
    valueOf(Ctx, Thrown);
  emit(EOp::Throw, Ctx, S);
  if (Exceptions) {
    const unsigned Thrower = Current;
    throwing(Ctx, S);
    // Only the exceptional way leaves a throw.
    IR.Blocks[Thrower].Successors.erase(IR.Blocks[Thrower].Successors.begin());
  }
  return {};
}

// What isn't modelled, an `unknown` over its operands (LOWERING.md §9):
// inline assembly (not `asm goto`), the Objective-C expressions that run no
// code; what can throw, jump, suspend or make an object is refused.
#define UNKNOWN(Type)                                                          \
  COperand CLowering::of(unsigned Ctx, const Type *S) { return unknown(Ctx, S); }
UNKNOWN(MSAsmStmt)
UNKNOWN(GCCAsmStmt)
UNKNOWN(ObjCIvarRefExpr)
UNKNOWN(ObjCIsaExpr)
UNKNOWN(ObjCAvailabilityCheckExpr)
UNKNOWN(ObjCBridgedCastExpr)
#undef UNKNOWN

// Outside the supported subset: a root that has one is refused before it is
// lowered (refusalOf, LOWERING.md §0), so none is ever lowered.
#define REFUSED(Type)                                                          \
  COperand CLowering::of(unsigned, const Type *) {                             \
    llvm_unreachable("refused by refusalOf");                                  \
  }
REFUSED(IndirectGotoStmt)
REFUSED(ObjCSubscriptRefExpr)
REFUSED(ObjCPropertyRefExpr)
REFUSED(AddrLabelExpr)
REFUSED(SEHTryStmt)
REFUSED(SEHLeaveStmt)
REFUSED(SEHFinallyStmt)
REFUSED(SEHExceptStmt)
REFUSED(DeferStmt)
REFUSED(CapturedStmt)
REFUSED(CXXExpansionStmtInstantiation)
REFUSED(CXXExpansionStmtPattern)
REFUSED(CXXExpansionSelectExpr)
REFUSED(MSDependentExistsStmt)
REFUSED(MSPropertySubscriptExpr)
REFUSED(MSPropertyRefExpr)
REFUSED(SYCLKernelCallStmt)
REFUSED(UnresolvedSYCLKernelCallStmt)
REFUSED(SYCLUniqueStableNameExpr)
REFUSED(HLSLOutArgExpr)
REFUSED(CUDAKernelCallExpr)
REFUSED(DesignatedInitUpdateExpr)
REFUSED(DesignatedInitExpr)
REFUSED(ArraySectionExpr)
REFUSED(OMPCanonicalLoop)
REFUSED(OMPIteratorExpr)
REFUSED(OMPArrayShapingExpr)
REFUSED(OpenACCAsteriskSizeExpr)
REFUSED(SubstNonTypeTemplateParmPackExpr)
REFUSED(RecoveryExpr)
REFUSED(ParenListExpr)
REFUSED(PackExpansionExpr)
REFUSED(UnresolvedMemberExpr)
REFUSED(UnresolvedLookupExpr)
REFUSED(FunctionParmPackExpr)
REFUSED(DependentScopeDeclRefExpr)
REFUSED(DependentCoawaitExpr)
REFUSED(CXXUnresolvedConstructExpr)
REFUSED(CXXFoldExpr)
REFUSED(CXXDependentScopeMemberExpr)
#undef REFUSED
#define ABSTRACT_STMT(Type)
#define STMT(Type, Base)
#define OMPEXECUTABLEDIRECTIVE(Type, Base)                                     \
  COperand CLowering::of(unsigned, const Type *) {                             \
    llvm_unreachable("refused by refusalOf");                                  \
  }
#define OPENACCCONSTRUCTSTMT(Type, Base)                                       \
  COperand CLowering::of(unsigned, const Type *) {                             \
    llvm_unreachable("refused by refusalOf");                                  \
  }
#include "clang/AST/StmtNodes.inc"

// Numbers, which point nowhere: no instruction makes them.
#define NUMBER(Type)                                                           \
  COperand CLowering::of(unsigned, const Type *) {                             \
    return {EOperand::Number};                                                 \
  }
NUMBER(IntegerLiteral)
// (C++26 `#embed`: the elements of an array of numbers, which point nowhere.)
NUMBER(EmbedExpr)
NUMBER(FloatingLiteral)
NUMBER(FixedPointLiteral)
NUMBER(CharacterLiteral)
NUMBER(CXXBoolLiteralExpr)
NUMBER(TypeTraitExpr)
NUMBER(ArrayTypeTraitExpr)
NUMBER(ExpressionTraitExpr)
NUMBER(CXXNoexceptExpr)
NUMBER(RequiresExpr)
NUMBER(ConceptSpecializationExpr)
NUMBER(SizeOfPackExpr)
NUMBER(CXXReflectExpr)
NUMBER(ArrayInitIndexExpr)
#undef NUMBER

COperand CLowering::of(unsigned, const CXXScalarValueInitExpr *S) {
  // `T()` of a scalar is its zero: of a pointer, null.
  if (S->getType()->isPointerType() || S->getType()->isMemberPointerType() ||
      S->getType()->isNullPtrType() || S->getType()->isBlockPointerType())
    return {EOperand::Null};
  return {EOperand::Number};
}

COperand CLowering::of(unsigned, const CXXNullPtrLiteralExpr *) {
  return {EOperand::Null};
}
COperand CLowering::of(unsigned, const GNUNullExpr *) {
  return {EOperand::Null};
}
COperand CLowering::of(unsigned, const NoInitExpr *) { return {}; }

COperand CLowering::of(unsigned Ctx, const ImaginaryLiteral *S) {
  return compute(Ctx, S, {valueOf(Ctx, S->getSubExpr())});
}

COperand CLowering::of(unsigned Ctx, const ImplicitValueInitExpr *S) {
  if (S->getType()->isPointerType() || S->getType()->isMemberPointerType() ||
      S->getType()->isNullPtrType())
    return {EOperand::Null};
  if (initializesObject(S)) {
    const COperand Made = resultObjectOf(Ctx, S);
    store(Ctx, S, Made, {EOperand::Null}, EStore::Init);
    return Made.Kind == EOperand::Place ? COperand{EOperand::Object, Made.Id}
                                        : Made;
  }
  return {EOperand::Number};
}

COperand CLowering::of(unsigned Ctx, const OffsetOfExpr *S) {
  llvm::SmallVector<COperand, 2> Operands;
  for (unsigned iIndex = 0; iIndex < S->getNumExpressions(); ++iIndex)
    Operands.push_back(valueOf(Ctx, S->getIndexExpr(iIndex)));
  return compute(Ctx, S, Operands);
}

COperand CLowering::of(unsigned Ctx, const UnaryExprOrTypeTraitExpr *S) {
  // The sizes of a type of variable length are evaluated and read; an
  // operand of one is evaluated, not read: its size is its type's (D11).
  llvm::SmallVector<COperand, 2> Operands;
  for (const COperandEffect &Effect : effectsOf(S, Context).Operands)
    if (Effect.Use == EUse::Value) {
      const COperand Value = valueOf(Ctx, Effect.Operand);
      if (S->isArgumentType() || Effect.Operand != S->getArgumentExpr())
        Operands.push_back(Value);
    }
  return compute(Ctx, S, Operands);
}

// Static data.

COperand CLowering::of(unsigned Ctx, const StringLiteral *S) {
  // A statement of a string literal "flow-point: <label>" is a test point
  // of the solver's dump (SOLVER.md §8).
  if (S->isOrdinary() && S->getString().starts_with("flow-point:"))
    if (const CEffectIndex::CUse *Use = useOf(Ctx, S);
        Use &&
        (Use->Effect->Use == EUse::Statement ||
         (Use->Effect->Use == EUse::Forward &&
          isa_and_nonnull<CompoundStmt, LabelStmt, SwitchCase, AttributedStmt>(
              Use->Parent)))) {
      CInstruction &Point = emit(EOp::Point, Ctx, S);
      Point.Index = IR.PointLabels.size();
      IR.PointLabels.push_back(
          S->getString().drop_front(strlen("flow-point:")).trim().str());
    }
  return rootPlace(ERoot::StaticLiteral, S);
}
COperand CLowering::of(unsigned, const PredefinedExpr *S) {
  return rootPlace(ERoot::StaticLiteral, S);
}
COperand CLowering::of(unsigned, const ObjCEncodeExpr *S) {
  return rootPlace(ERoot::StaticLiteral, S);
}
COperand CLowering::of(unsigned, const CXXUuidofExpr *S) {
  return rootPlace(ERoot::StaticLiteral, S);
}
COperand CLowering::of(unsigned Ctx, const CXXTypeidExpr *S) {
  // A polymorphic operand's dynamic type is read; through a null pointer
  // dereferenced, `std::bad_typeid` is thrown.
  if (!S->isTypeOperand() && S->isPotentiallyEvaluated()) {
    load(Ctx, S, valueOf(Ctx, S->getExprOperand()));
    if (const auto *Deref =
            dyn_cast<UnaryOperator>(S->getExprOperand()->IgnoreParens());
        Deref && Deref->getOpcode() == UO_Deref)
      throwing(Ctx, S);
  }
  return rootPlace(ERoot::StaticLiteral, S);
}

// Names.

COperand CLowering::of(unsigned Ctx, const DeclRefExpr *S) {
  const ValueDecl *Declared = S->getDecl();
  if (const auto *Called = dyn_cast<FunctionDecl>(Declared)) {
    COperand Function;
    Function.Kind = EOperand::Function;
    Function.Function = Called;
    // A function named but not as a callee nor decayed (bound to a
    // reference, given to a reference parameter): its address becomes a
    // value (review 6's #9; the decay forms it itself).
    const CEffectIndex::CUse *Use = useOf(Ctx, S);
    const auto *Decay =
        Use ? dyn_cast_or_null<ImplicitCastExpr>(Use->Parent) : nullptr;
    const bool bDecayed =
        Decay && (Decay->getCastKind() == CK_FunctionToPointerDecay ||
                  Decay->getCastKind() == CK_BuiltinFnToFnPtr);
    const bool bAddressed =
        Use && isa_and_nonnull<UnaryOperator>(Use->Parent) &&
        cast<UnaryOperator>(Use->Parent)->getOpcode() == UO_AddrOf;
    if (Use && Use->Effect->Use != EUse::Callee && !bDecayed && !bAddressed &&
        !Called->getBuiltinID())
      return functionValue(Ctx, S, Called);
    return Function;
  }
  if (isa<EnumConstantDecl, NonTypeTemplateParmDecl>(Declared))
    return {EOperand::Number};
  if (isa<MSGuidDecl, TemplateParamObjectDecl, UnnamedGlobalConstantDecl>(
          Declared))
    return rootPlace(ERoot::Global, Declared);
  // A data member named for a pointer to it, `&C::m`: a number, as a
  // constant member pointer is (`formfn` is of functions only).
  if (isa<FieldDecl, IndirectFieldDecl>(Declared))
    return {EOperand::Number};
  return variablePlace(Ctx, Declared, S);
}

COperand CLowering::of(unsigned Ctx, const MemberExpr *S) {
  const ValueDecl *Member = S->getMemberDecl();
  if (isa<CXXMethodDecl>(Member)) {
    // Bound to its object, which the call takes (CXXMemberCallExpr); a
    // static one is a function.
    if (cast<CXXMethodDecl>(Member)->isStatic()) {
      COperand Function;
      Function.Kind = EOperand::Function;
      Function.Function = cast<CXXMethodDecl>(Member);
      return Function;
    }
    return {};
  }
  if (isa<EnumConstantDecl>(Member))
    return {EOperand::Number};
  // A static data member named through an object: the member access is what
  // names it, the anchor of what its spliced initializer does (a try around
  // the access).
  if (const auto *Variable = dyn_cast<VarDecl>(Member))
    return variablePlace(Ctx, Variable, S);
  COperand Base = valueOf(Ctx, S->getBase());
  if (S->isArrow())
    Base = derefOf(Ctx, S, Base);
  COperand Place = fieldOf(Ctx, S, Base, Member);
  // A data member of a member named and discarded (`(void)mp_M.mp_Count;`)
  // makes no instruction that reads its place: a point that names it, for the
  // rules that judge what is named (the representation of a collection).
  if (Place.Kind == EOperand::Place && IR.Places[Place.Id].Path.size() >= 2)
    if (const CEffectIndex::CUse *Use = useOf(Ctx, S);
        Use &&
        (Use->Effect->Use == EUse::Discarded ||
         Use->Effect->Use == EUse::Statement ||
         // (The last statement of a body: its value only where the
         // statement expression it ends gives it on.)
         (Use->Effect->Use == EUse::Forward &&
          isa_and_nonnull<CompoundStmt>(Use->Parent) &&
          llvm::none_of(parentsOf(Context, *Use->Parent),
                        [](const DynTypedNode &Node) {
                          return Node.get<StmtExpr>();
                        })))) {
      CInstruction &Point = emit(EOp::Point, Ctx, S);
      Point.Target = Place;
    }
  if (Member->getType()->isReferenceType())
    Place = derefOf(Ctx, S, load(Ctx, S, Place));
  return Place;
}

COperand CLowering::of(unsigned Ctx, const CXXThisExpr *S) {
  // A lambda's `this` is the one around it: of a lambda inlined, its
  // context's; of the lambda that leaves this root is, the object it
  // captured (LOWERING.md §6).
  unsigned At = Ctx;
  while (At && Contexts[At].Kind != EContext::DefaultInitializer) {
    // A lambda called in place that captured `*this` acts on its copy, the
    // closure's member (N5).
    if (Contexts[At].Kind == EContext::InlinedLambda && Contexts[At].Lambda &&
        Contexts[At].Closure)
      for (const LambdaCapture &Capture : Contexts[At].Lambda->captures())
        if (Capture.capturesThis() &&
            Capture.getCaptureKind() == LCK_StarThis) {
          llvm::DenseMap<const ValueDecl *, FieldDecl *> Fields;
          FieldDecl *ThisField = nullptr;
          Contexts[At].Lambda->getLambdaClass()->getCaptureFields(Fields,
                                                                  ThisField);
          if (ThisField)
            return addressOf(Ctx, S,
                             fieldOf(Ctx, S, Contexts[At].Closure, ThisField));
        }
    At = scopeOf(At);
  }
  if (At && Contexts[At].This)
    return Contexts[At].This;
  if (Root.Kind == ERootKind::Lambda && Root.Lambda) {
    llvm::DenseMap<const ValueDecl *, FieldDecl *> Fields;
    FieldDecl *ThisField = nullptr;
    Root.Lambda->getLambdaClass()->getCaptureFields(Fields, ThisField);
    if (ThisField) {
      const COperand Field =
          fieldOf(Ctx, S, rootPlace(ERoot::This, nullptr), ThisField);
      // `*this` captured is the copy; `this`, the pointer held.
      if (ThisField->getType()->isPointerType())
        return load(Ctx, S, Field);
      return addressOf(Ctx, S, Field);
    }
  }
  return Contexts[0].This ? Contexts[0].This
                          : COperand{EOperand::Address,
                                     IR.place(rootOnly(ERoot::This))};
}

// Forms that give their operand on.

COperand CLowering::of(unsigned Ctx, const ParenExpr *S) {
  return valueOf(Ctx, S->getSubExpr());
}
COperand CLowering::of(unsigned Ctx, const ConstantExpr *S) {
  // An immediate invocation, or any constant clang has the value of: that
  // value, and nothing below it runs (its elements are skipped,
  // suspensionRoles; LOWERING.md §9).
  if (S->getResultStorageKind() == ConstantResultStorageKind::None)
    return valueOf(Ctx, S->getSubExpr());
  const APValue Value = S->getAPValueResult();
  if (initializesObject(S)) {
    const COperand Made = resultObjectOf(Ctx, S);
    constantValue(Ctx, S, Value, S->getType(), Made, S);
    return Made.Kind == EOperand::Place ? COperand{EOperand::Object, Made.Id}
                                        : Made;
  }
  if (S->isGLValue())
    return constantPlace(Ctx, S, Value);
  return constantValue(Ctx, S, Value, S->getType());
}

COperand CLowering::immediateValue(unsigned Ctx, const Expr *E) {
  Expr::EvalResult Result;
  const bool bValue = !E->isValueDependent() &&
                      (E->isGLValue() ? E->EvaluateAsLValue(Result, Context)
                                      : E->EvaluateAsRValue(Result, Context)) &&
                      !Result.HasSideEffects;
  if (initializesObject(E)) {
    const COperand Made = resultObjectOf(Ctx, E);
    if (bValue)
      constantValue(Ctx, E, Result.Val, E->getType(), Made, E);
    else
      store(Ctx, E, Made, {EOperand::Unknown}, EStore::Init);
    return Made.Kind == EOperand::Place ? COperand{EOperand::Object, Made.Id}
                                        : Made;
  }
  if (!bValue)
    return {EOperand::Unknown};
  if (E->isGLValue())
    return constantPlace(Ctx, E, Result.Val);
  return constantValue(Ctx, E, Result.Val, E->getType());
}

COperand CLowering::functionValue(unsigned Ctx, const Stmt *Source,
                                  const FunctionDecl *Function) {
  // A lambda's static invoker stands for its call operator: what a call
  // through the pointer runs (its body is the operator's, which code
  // generation fills).
  if (const auto *Invoker = dyn_cast<CXXMethodDecl>(Function);
      Invoker && Invoker->isLambdaStaticInvoker()) {
    const CXXRecordDecl *Lambda = Invoker->getParent();
    if (const FunctionTemplateDecl *Template =
            Lambda->getDependentLambdaCallOperator()) {
      void *Position = nullptr;
      if (const TemplateArgumentList *Arguments =
              Invoker->getTemplateSpecializationArgs())
        if (FunctionDecl *Operator =
                const_cast<FunctionTemplateDecl *>(Template)
                    ->findSpecialization(Arguments->asArray(), Position))
          Function = Operator;
    } else if (const CXXMethodDecl *Operator = Lambda->getLambdaCallOperator())
      Function = Operator;
  }
  emit(EOp::FormFn, Ctx, Source).Declaration = Function;
  COperand Made{EOperand::Function};
  Made.Function = Function;
  return Made;
}

COperand CLowering::constantPlace(unsigned Ctx, const Stmt *Source,
                                  const APValue &Value) {
  // What a constant lvalue designates: a variable, a function, a static
  // literal, with the steps of its path.
  if (!Value.isLValue() || Value.isNullPointer())
    return {EOperand::Unknown};
  const APValue::LValueBase Base = Value.getLValueBase();
  COperand Place{EOperand::Unknown};
  if (const ValueDecl *Declared = Base.dyn_cast<const ValueDecl *>()) {
    if (const auto *Called = dyn_cast<FunctionDecl>(Declared)) {
      Place.Kind = EOperand::Function;
      Place.Function = Called;
      return Place;
    }
    Place = variablePlace(Ctx, Declared, nullptr);
  } else if (const Expr *Literal = Base.dyn_cast<const Expr *>())
    Place = rootPlace(ERoot::StaticLiteral, Literal);
  else
    return {EOperand::Unknown};
  if (!Value.hasLValuePath() || Value.isLValueOnePastTheEnd())
    return Place;
  // Each entry of the path is an array index or a base or member, which only
  // the type it steps from tells (the entry is a union of the two): an array's
  // element, else a base or a member.
  QualType Current = Base.getType();
  for (const APValue::LValuePathEntry &Entry : Value.getLValuePath()) {
    if (Place.Kind != EOperand::Place || Current.isNull())
      break;
    if (const ArrayType *Array = Context.getAsArrayType(Current)) {
      const uint64_t Index = Entry.getAsArrayIndex();
      Place = step(
          Ctx, Source, Place,
          {EStep::Element, nullptr, Index < 8 ? static_cast<int>(Index) : -1});
      Current = Array->getElementType();
      continue;
    }
    const Decl *Member = Entry.getAsBaseOrMember().getPointer();
    if (const auto *Field = dyn_cast_or_null<FieldDecl>(Member)) {
      Place = fieldOf(Ctx, Source, Place, Field);
      Current = Field->getType();
    } else if (const auto *Class = dyn_cast_or_null<CXXRecordDecl>(Member)) {
      Place = step(Ctx, Source, Place, {EStep::Base, Class, -1});
      Current = Context.getCanonicalTagType(Class);
    } else
      break;
  }
  return Place;
}

COperand CLowering::constantValue(unsigned Ctx, const Stmt *Source,
                                  const APValue &Value, QualType Type,
                                  COperand Into, const Stmt *Written,
                                  bool bForms) {
  // The value of a leaf, stored into the object when there is one (a
  // reference is bound).
  auto Leaf = [&](COperand Made) -> COperand {
    if (!Into)
      return Made;
    store(Ctx, Source, Into, Made,
          !Type.isNull() && Type->isReferenceType() ? EStore::Bind
                                                    : EStore::Init);
    if (Written)
      IR.Blocks[Current].Instructions.back().OperandSources.assign(1, Written);
    return Made;
  };
  const QualType Canonical =
      Type.isNull() ? QualType() : Type.getCanonicalType();
  // THE CONSTANT TABLE by kind; a missing row is a compile error. Every leaf
  // that designates a declaration keeps it: a function's or a member
  // function's address is formed (functionValue), a pointer to a data member
  // is formed (`formfn` of the member), a variable's address is its place.
#pragma clang diagnostic push
#pragma clang diagnostic error "-Wswitch"
  switch (Value.getKind()) {
  case APValue::None:
  case APValue::Indeterminate:
    return Leaf({EOperand::Unknown});
  case APValue::Int:
  case APValue::Float:
  case APValue::FixedPoint:
  case APValue::ComplexInt:
  case APValue::ComplexFloat:
  case APValue::AddrLabelDiff:
  case APValue::Vector:
  case APValue::Matrix:
    // Numbers, which point nowhere (a vector's and a matrix's elements are
    // of arithmetic types; a label difference is a number).
    return Leaf({EOperand::Number});
  case APValue::LValue: {
    if (Value.isNullPointer())
      return Leaf({EOperand::Null});
    const COperand Place = constantPlace(Ctx, Source, Value);
    // A function's address made a value by a constant: formed (#9; a
    // reference bound to a function too, review U9).
    if (Place.Kind == EOperand::Function)
      return Leaf(bForms ? functionValue(Ctx, Source, Place.Function)
                         : COperand{EOperand::Unknown});
    if (Place.Kind == EOperand::Unknown)
      return Leaf(Place);
    return Leaf(addressOf(Ctx, Source, Place));
  }
  case APValue::MemberPointer: {
    const ValueDecl *Member = Value.getMemberPointerDecl();
    if (!Member)
      return Leaf({EOperand::Null});
    // A pointer to a member function: the function's value, formed.
    if (const auto *Method = dyn_cast<CXXMethodDecl>(Member))
      return Leaf(bForms ? functionValue(Ctx, Source, Method)
                         : COperand{EOperand::Unknown});
    // A pointer to a data member: a number, as `&C::m` is, formed
    // (CONTRACTS.md §2.0.3); of a member of an anonymous member, the member.
    const ValueDecl *Field = Member;
    if (const auto *Indirect = dyn_cast<IndirectFieldDecl>(Member))
      Field = Indirect->getAnonField();
    if (isa<FieldDecl>(Field) && bForms)
      emit(EOp::FormFn, Ctx, Written ? Written : Source).Declaration = Field;
    return Leaf({EOperand::Number});
  }
  case APValue::Struct: {
    const auto *Class =
        Canonical.isNull() ? nullptr : Canonical->getAsCXXRecordDecl();
    if (!Into || !Class || !Class->hasDefinition())
      return Leaf({EOperand::Unknown});
    unsigned iBase = 0;
    for (const CXXBaseSpecifier &Base : Class->bases()) {
      if (iBase >= Value.getStructNumBases())
        break;
      if (const auto *BaseClass = Base.getType()->getAsCXXRecordDecl())
        constantValue(Ctx, Source, Value.getStructBase(iBase), Base.getType(),
                      step(Ctx, Source, Into, {EStep::Base, BaseClass, -1}),
                      Written, bForms);
      ++iBase;
    }
    for (const FieldDecl *Field : Class->fields())
      if (Field->getFieldIndex() < Value.getStructNumFields() &&
          !Field->isUnnamedBitField())
        constantValue(Ctx, Source, Value.getStructField(Field->getFieldIndex()),
                      Field->getType(), fieldOf(Ctx, Source, Into, Field),
                      Written, bForms);
    return {EOperand::Object};
  }
  case APValue::Union:
    if (!Into)
      return {EOperand::Unknown};
    if (const FieldDecl *Field = Value.getUnionField())
      constantValue(Ctx, Source, Value.getUnionValue(), Field->getType(),
                    fieldOf(Ctx, Source, Into, Field), Written, bForms);
    return {EOperand::Object};
  case APValue::Array: {
    const ArrayType *Array =
        Canonical.isNull() ? nullptr : Canonical->getAsArrayTypeUnsafe();
    if (!Into || !Array)
      return Leaf({EOperand::Unknown});
    const QualType Element = Array->getElementType();
    for (unsigned iElement = 0; iElement < Value.getArrayInitializedElts();
         ++iElement)
      constantValue(Ctx, Source, Value.getArrayInitializedElt(iElement),
                    Element,
                    step(Ctx, Source, Into,
                         {EStep::Element, nullptr,
                          iElement < 8 ? static_cast<int>(iElement) : -1}),
                    Written, bForms);
    if (Value.hasArrayFiller())
      constantValue(Ctx, Source, Value.getArrayFiller(), Element,
                    step(Ctx, Source, Into, {EStep::Element, nullptr, -1}),
                    Written, bForms);
    return {EOperand::Object};
  }
  }
#pragma clang diagnostic pop
  return {EOperand::Unknown};
}

const APValue *constantInitializer(const VarDecl *Variable) {
  // A `constexpr` variable's constant initializer, and that of every
  // variable of static storage with constant initialization (`constinit`,
  // a `const` one, any whose initializer is a constant expression: it is
  // initialized before anything runs; LOWERING.md §9, review 6's #7).
  if (!Variable || !Variable->getInit() ||
      Variable->getType()->isDependentType() ||
      Variable->getInit()->isValueDependent())
    return nullptr;
  if (!Variable->isConstexpr() &&
      !(Variable->hasGlobalStorage() && Variable->hasConstantInitialization()))
    return nullptr;
  if (const APValue *Value = Variable->getEvaluatedValue())
    return Value;
  return Variable->evaluateValue();
}
COperand CLowering::of(unsigned Ctx, const ExprWithCleanups *S) {
  return valueOf(Ctx, S->getSubExpr());
}
COperand CLowering::of(unsigned Ctx, const SubstNonTypeTemplateParmExpr *S) {
  return valueOf(Ctx, S->getReplacement());
}
COperand CLowering::of(unsigned Ctx, const CXXRewrittenBinaryOperator *S) {
  return valueOf(Ctx, S->getSemanticForm());
}
COperand CLowering::of(unsigned Ctx, const GenericSelectionExpr *S) {
  if (S->isResultDependent())
    return unknown(Ctx, S, EExclusion::DependentInRoot);
  return valueOf(Ctx, S->getResultExpr());
}
COperand CLowering::of(unsigned Ctx, const ChooseExpr *S) {
  if (S->isConditionDependent())
    return unknown(Ctx, S, EExclusion::DependentInRoot);
  return valueOf(Ctx, S->getChosenSubExpr());
}
COperand CLowering::of(unsigned Ctx, const PackIndexingExpr *S) {
  if (S->isInstantiationDependent())
    return unknown(Ctx, S, EExclusion::DependentInRoot);
  return valueOf(Ctx, S->getSelectedExpr());
}
COperand CLowering::unknownCode(
    unsigned Ctx, const Expr *S, const ObjCMethodDecl *Method,
    llvm::ArrayRef<std::pair<const Expr *, QualType>> Given) {
  llvm::SmallVector<COperand, 4> Arguments;
  llvm::SmallVector<const Stmt *, 4> Sources;
  // (Of a glvalue given for a reference to const, the address as a pointer
  // to const: by its type, only read.)
  for (const auto &[Each, Parameter] : Given) {
    COperand Value = valueOf(Ctx, Each);
    if (Each->isGLValue()) {
      Value = addressOf(Ctx, Each, Value);
      if (!Parameter.isNull() && Parameter->isReferenceType() &&
          Parameter.getNonReferenceType().isConstQualified()) {
        Value = {EOperand::Register,
                 emitResult(EOp::Pointer, Ctx, Each, false, {}, {Value},
                            nullptr, static_cast<uint8_t>(EPointer::Const))};
        IR.Blocks[Current].Instructions.back().Type =
            Parameter.getNonReferenceType();
      }
    }
    Arguments.push_back(Value);
    Sources.push_back(Each);
  }
  COperand ResultObject;
  bool Places = false;
  if (initializesObject(S))
    ResultObject = resultObjectOf(Ctx, S);
  else
    Places = S->isGLValue();
  const unsigned Register = S->getType()->isVoidType() || ResultObject
                                ? 0
                                : IR.registerOf(S, Places);
  CInstruction &Made = emit(EOp::Call, Ctx, S);
  Made.Result = Register;
  Made.Kind = static_cast<uint8_t>(ECall::Message);
  Made.Declaration = Method;
  Made.Operands.assign(Arguments.begin(), Arguments.end());
  Made.OperandSources.assign(Sources.begin(), Sources.end());
  for (const Stmt *Source : Sources)
    Made.OperandOwnTypes.push_back(ownTypesOf(Source));
  Made.Target = ResultObject;
  throwing(Ctx, S);
  if (ResultObject)
    return ResultObject.Kind == EOperand::Place
               ? COperand{EOperand::Object, ResultObject.Id}
               : ResultObject;
  if (!Register)
    return {};
  return {EOperand::Register, Register};
}

// The Objective-C expressions that run code, each a call of code that isn't
// known (T13, the coordinator's decisions of 2026-12-13 and 2026-12-16):
// a message send (its receiver, an instance's: of `super` or a class, none;
// its arguments), an array, dictionary or boxed literal (its elements, keys
// and values, the boxed value, given to the class's method that makes the
// object), and the literals that make or name an object of the runtime (a
// string, a selector, a protocol, a boolean), given nothing.
COperand CLowering::of(unsigned Ctx, const ObjCMessageExpr *S) {
  llvm::SmallVector<std::pair<const Expr *, QualType>, 4> Given;
  const ObjCMethodDecl *Method = S->getMethodDecl();
  if (const Expr *Receiver = S->getInstanceReceiver())
    Given.push_back({Receiver, QualType()});
  for (unsigned k = 0; k < S->getNumArgs(); ++k)
    Given.push_back({S->getArg(k), Method && k < Method->param_size()
                                       ? Method->parameters()[k]->getType()
                                       : QualType()});
  return unknownCode(Ctx, S, Method, Given);
}
COperand CLowering::of(unsigned Ctx, const ObjCArrayLiteral *S) {
  llvm::SmallVector<std::pair<const Expr *, QualType>, 4> Given;
  for (const Expr *Element : S->elements())
    Given.push_back({Element, QualType()});
  return unknownCode(Ctx, S, S->getArrayWithObjectsMethod(), Given);
}
COperand CLowering::of(unsigned Ctx, const ObjCDictionaryLiteral *S) {
  llvm::SmallVector<std::pair<const Expr *, QualType>, 4> Given;
  for (unsigned k = 0; k < S->getNumElements(); ++k) {
    const ObjCDictionaryElement Element = S->getKeyValueElement(k);
    Given.push_back({Element.Key, QualType()});
    Given.push_back({Element.Value, QualType()});
  }
  return unknownCode(Ctx, S, S->getDictWithObjectsMethod(), Given);
}
COperand CLowering::of(unsigned Ctx, const ObjCBoxedExpr *S) {
  llvm::SmallVector<std::pair<const Expr *, QualType>, 1> Given;
  if (const Expr *Boxed = S->getSubExpr())
    Given.push_back({Boxed, QualType()});
  return unknownCode(Ctx, S, S->getBoxingMethod(), Given);
}
COperand CLowering::of(unsigned Ctx, const ObjCStringLiteral *S) {
  return unknownCode(Ctx, S, nullptr, {});
}
COperand CLowering::of(unsigned Ctx, const ObjCSelectorExpr *S) {
  return unknownCode(Ctx, S, nullptr, {});
}
COperand CLowering::of(unsigned Ctx, const ObjCProtocolExpr *S) {
  return unknownCode(Ctx, S, nullptr, {});
}
COperand CLowering::of(unsigned Ctx, const ObjCBoolLiteralExpr *S) {
  return unknownCode(Ctx, S, nullptr, {});
}
// An argument of a message send whose parameter is an out-parameter of an
// object pointer under ARC (`&pError` for `NSError **`): the callee is given
// the address of a temporary that is copied back into the operand after the
// call; given the operand's address itself, what the callee writes is
// written there (the same writes, at the call).
COperand CLowering::of(unsigned Ctx, const ObjCIndirectCopyRestoreExpr *S) {
  return valueOf(Ctx, S->getSubExpr());
}
COperand CLowering::of(unsigned Ctx, const PseudoObjectExpr *S) {
  // The semantic expressions, in order; the result is the result expression.
  COperand Result;
  for (const Expr *Semantic : S->semantics()) {
    if (const auto *Opaque = dyn_cast<OpaqueValueExpr>(Semantic)) {
      Values[{Ctx, Opaque}] = valueOf(Ctx, Opaque->getSourceExpr());
      continue;
    }
    const COperand Value = valueOf(Ctx, Semantic);
    if (Semantic == S->getResultExpr())
      Result = Value;
  }
  return Result;
}
COperand CLowering::of(unsigned Ctx, const OpaqueValueExpr *S) {
  // The value of its source where it is bound, in this context; of an
  // element-wise copy, the source array.
  if (const Expr *Source = S->getSourceExpr())
    return valueOf(Ctx, Source);
  return {EOperand::Unknown};
}
COperand CLowering::of(unsigned Ctx, const CXXDefaultArgExpr *S) {
  // The default's root applied at its use (LOWERING.md §5.3).
  return applyDefault(Ctx, S, S->getExpr(), S->getParam(), {});
}
COperand CLowering::of(unsigned Ctx, const CXXDefaultInitExpr *S) {
  const Expr *Default = S->getExpr();
  if (!Default)
    return {};
  // In braces, its root applied with the braces' result object as `this`;
  // the root initializes the member itself. In a constructor the CFG
  // evaluates it (AddCXXDefaultInitExprInCtors).
  const CEffectIndex::CUse *Given = useOf(Ctx, S);
  const auto *List =
      Given ? dyn_cast_or_null<Expr>(Given->Effect->Into.Object) : nullptr;
  if (!isa_and_nonnull<InitListExpr, CXXParenListInitExpr>(List))
    return valueOf(Ctx, Default);
  const COperand This = addressOf(Ctx, S, resultObjectOf(Ctx, List));
  const COperand Made = applyDefault(Ctx, S, Default, S->getField(), This);
  return Made.Kind == EOperand::Object ? Made : COperand{};
}

// Operators.

COperand CLowering::of(unsigned Ctx, const UnaryOperator *S) {
  const Expr *Operand = S->getSubExpr();
  const COperand Value = valueOf(Ctx, Operand);
  switch (S->getOpcode()) {
  case UO_AddrOf:
    // Of a member, `&C::m`, a member pointer; of a function, its pointer,
    // formed (a direct call names its callee without `&`).
    if (Value.Kind == EOperand::Function)
      return functionValue(Ctx, S, Value.Function);
    if (Value.Kind == EOperand::Number && isa<DeclRefExpr>(Operand)) {
      // A pointer to a data member, formed (CONTRACTS.md §2.0.3).
      if (const auto *Field = dyn_cast<FieldDecl>(
              cast<DeclRefExpr>(Operand)->getDecl()))
        emit(EOp::FormFn, Ctx, S).Declaration = Field;
      return Value;
    }
    return addressOf(Ctx, S, Value);
  case UO_Deref:
    return derefOf(Ctx, S, Value);
  case UO_PreInc:
  case UO_PreDec:
  case UO_PostInc:
  case UO_PostDec: {
    const COperand Old = load(Ctx, S, Value);
    const COperand New =
        Operand->getType()->isPointerType() ||
                !atomicPointerType(Operand->getType()).isNull()
            ? COperand{EOperand::Register,
                       emitResult(EOp::PtrAdd, Ctx, S, false, {},
                                  {Old, {EOperand::Number}})}
            : compute(Ctx, S, {Old});
    store(Ctx, S, Value, New, EStore::Assign);
    return S->isPrefix() ? Value : Old;
  }
  case UO_Plus:
    if (Operand->getType()->isPointerType())
      return Value;
    return compute(Ctx, S, {Value});
  case UO_LNot:
    return compute(Ctx, S, {Value}, ECompute::Not);
  case UO_Minus:
  case UO_Not:
    return compute(Ctx, S, {Value});
  case UO_Real:
  case UO_Imag:
    if (S->isGLValue())
      return Value;
    return compute(Ctx, S, {Value});
  case UO_Extension:
    return Value;
  case UO_Coawait:
    return unknown(Ctx, S, EExclusion::DependentInRoot);
  }
  return unknown(Ctx, S);
}

COperand CLowering::of(unsigned Ctx, const BinaryOperator *S) {
  const Expr *Left = S->getLHS();
  const Expr *Right = S->getRHS();
  switch (S->getOpcode()) {
  case BO_Assign: {
    const COperand Place = valueOf(Ctx, Left);
    // Of a class, `operator=` is a call; a C struct is copied whole.
    COperand Value = valueOf(Ctx, Right);
    if (Right->isGLValue())
      Value = load(Ctx, S, Value);
    store(Ctx, S, Place, Value, EStore::Assign);
    return Place;
  }
  case BO_MulAssign:
  case BO_DivAssign:
  case BO_RemAssign:
  case BO_AddAssign:
  case BO_SubAssign:
  case BO_ShlAssign:
  case BO_ShrAssign:
  case BO_AndAssign:
  case BO_XorAssign:
  case BO_OrAssign: {
    const COperand Place = valueOf(Ctx, Left);
    const COperand Value = valueOf(Ctx, Right);
    const COperand Old = load(Ctx, S, Place);
    COperand New;
    if ((Left->getType()->isPointerType() ||
         !atomicPointerType(Left->getType()).isNull()) &&
        (S->getOpcode() == BO_AddAssign || S->getOpcode() == BO_SubAssign)) {
      New = {EOperand::Register,
             emitResult(EOp::PtrAdd, Ctx, S, false, {}, {Old, Value})};
      IR.Blocks[Current].Instructions.back().bZeroStep =
          constantZero(Right, Context);
    } else
      New = compute(Ctx, S, {Old, Value});
    store(Ctx, S, Place, New, EStore::Assign);
    return Place;
  }
  case BO_Add:
  case BO_Sub: {
    const COperand LeftValue = valueOf(Ctx, Left);
    const COperand RightValue = valueOf(Ctx, Right);
    if (S->getType()->isPointerType()) {
      // The pointer, either side, stepped by the number.
      const bool LeftPointer = Left->getType()->isPointerType();
      const COperand Stepped = {
          EOperand::Register,
          emitResult(EOp::PtrAdd, Ctx, S, false, {},
                     {LeftPointer ? LeftValue : RightValue,
                      LeftPointer ? RightValue : LeftValue})};
      IR.Blocks[Current].Instructions.back().bZeroStep =
          constantZero(LeftPointer ? Right : Left, Context);
      return Stepped;
    }
    return compute(Ctx, S, {LeftValue, RightValue});
  }
  case BO_Comma:
    return valueOf(Ctx, Right);
  case BO_PtrMemD:
  case BO_PtrMemI: {
    COperand Base = valueOf(Ctx, Left);
    if (S->getOpcode() == BO_PtrMemI)
      Base = derefOf(Ctx, S, Base);
    const COperand Member = valueOf(Ctx, Right);
    // A member function pointer: its call takes the base as its object.
    if (S->getType()->isSpecificPlaceholderType(BuiltinType::BoundMember))
      return {};
    // A constant pointer to a data member of the base's own class or of a
    // base of it is that member's field access (`x.*&C::m` is `x.m`).
    if (const ValueDecl *Field = constantMemberPointerField(Right, Context))
      return fieldOf(Ctx, S, Base, Field);
    // Some field of the member's type, as the pointer's value tells: always
    // an instruction, the member pointer its operand (LOWERING.md §9).
    // The base as an address: what the solver's `field` reads of a place
    // register too (the pair `c.*pm` / `pc->*pm`).
    if (Base.Kind == EOperand::Place || Base.Kind == EOperand::Object)
      Base = addressOf(Ctx, S, Base);
    const COperand Operands[] = {Member};
    const unsigned Register =
        emitResult(EOp::Field, Ctx, S, true, Base,
                   Member ? llvm::ArrayRef<COperand>(Operands)
                          : llvm::ArrayRef<COperand>(),
                   nullptr);
    IR.Blocks[Current].Instructions.back().Index = -1;
    return {EOperand::Register, Register};
  }
  case BO_LAnd:
  case BO_LOr: {
    llvm::SmallVector<COperand, 2> Operands{valueOf(Ctx, Left)};
    if (Values.count({Ctx, Right}))
      Operands.push_back(Values.lookup({Ctx, Right}));
    return compute(Ctx, S, Operands);
  }
  case BO_Mul:
  case BO_Div:
  case BO_Rem:
  case BO_Shl:
  case BO_Shr:
  case BO_EQ:
  case BO_NE: {
    // Of pointers, what branch refinement reads (SOLVER.md §5).
    const COperand LeftValue = valueOf(Ctx, Left);
    const COperand RightValue = valueOf(Ctx, Right);
    const auto PointerLike = [](const Expr *E) {
      const QualType Type = E->getType();
      return Type->isAnyPointerType() || Type->isBlockPointerType() ||
             Type->isNullPtrType();
    };
    return compute(Ctx, S, {LeftValue, RightValue},
                   !PointerLike(Left) && !PointerLike(Right)
                       ? ECompute::Other
                       : (S->getOpcode() == BO_EQ ? ECompute::Equal
                                                  : ECompute::NotEqual));
  }
  case BO_Cmp:
    // A comparison category object, its result object made of the
    // comparison's value (D6).
    if (initializesObject(S)) {
      const COperand Value =
          compute(Ctx, S, {valueOf(Ctx, Left), valueOf(Ctx, Right)});
      const COperand Made = resultObjectOf(Ctx, S);
      store(Ctx, S, Made, Value, EStore::Init);
      return Made.Kind == EOperand::Place ? COperand{EOperand::Object, Made.Id}
                                          : Made;
    }
    [[fallthrough]];
  case BO_LT:
  case BO_GT:
  case BO_LE:
  case BO_GE:
  case BO_And:
  case BO_Xor:
  case BO_Or:
    return compute(Ctx, S, {valueOf(Ctx, Left), valueOf(Ctx, Right)});
  }
  return unknown(Ctx, S);
}

COperand CLowering::of(unsigned Ctx, const CompoundAssignOperator *S) {
  return of(Ctx, static_cast<const BinaryOperator *>(S));
}

COperand CLowering::of(unsigned Ctx, const ConditionalOperator *S) {
  // The arms gave the register where they ended (afterElement); of a class,
  // each made the result object.
  if (initializesObject(S)) {
    const COperand Made = resultObjectOf(Ctx, S);
    return Made.Kind == EOperand::Place ? COperand{EOperand::Object, Made.Id}
                                        : Made;
  }
  if (S->getType()->isVoidType())
    return {};
  return {EOperand::Register, conditionalRegister(Ctx, S)};
}

COperand CLowering::of(unsigned Ctx, const BinaryConditionalOperator *S) {
  valueOf(Ctx, S->getCommon());
  if (initializesObject(S)) {
    const COperand Made = resultObjectOf(Ctx, S);
    return Made.Kind == EOperand::Place ? COperand{EOperand::Object, Made.Id}
                                        : Made;
  }
  if (S->getType()->isVoidType())
    return {};
  return {EOperand::Register, conditionalRegister(Ctx, S)};
}

COperand CLowering::of(unsigned Ctx, const ArraySubscriptExpr *S) {
  const Expr *Base = S->getBase();
  const Expr *Index = S->getIdx();
  const COperand IndexValue = valueOf(Ctx, Index);
  // A vector's element is the vector's place.
  if (Base->getType()->isVectorType())
    return valueOf(Ctx, Base);
  // A constant index below 8 is that element; any other (negative, wider than
  // any element the place model names, wider than 64 bits) is an element
  // that can't be told (-1), as a non-constant one is.
  int Constant = -1;
  if (std::optional<llvm::APSInt> Known =
          Index->getIntegerConstantExpr(Context);
      Known && Known->isNonNegative() && Known->getActiveBits() <= 3)
    Constant = static_cast<int>(Known->getZExtValue());
  // Of an array place, its element; else through the pointer stepped.
  if (const auto *Decay = dyn_cast<ImplicitCastExpr>(Base->IgnoreParens());
      Decay && Decay->getCastKind() == CK_ArrayToPointerDecay) {
    const COperand Array = valueOf(Ctx, Decay->getSubExpr());
    // An element-wise copy's index is each of them (LOWERING.md §5.4).
    if (isa<ArrayInitIndexExpr>(Index->IgnoreImpCasts()))
      Constant = -1;
    return step(Ctx, S, Array, {EStep::Element, nullptr, Constant});
  }
  const COperand Pointer = valueOf(Ctx, Base);
  if (Constant == 0)
    return derefOf(Ctx, S, Pointer);
  const COperand Stepped = {EOperand::Register,
                            emitResult(EOp::PtrAdd, Ctx, S, false, {},
                                       {Pointer, IndexValue})};
  // (Its constant offset, whatever its width, for the collection rule.)
  if (Stats.bCollectionFacts)
    if (std::optional<llvm::APSInt> Known =
            Index->getIntegerConstantExpr(Context);
        Known && Known->getSignificantBits() <= 64) {
      CInstruction &Made = IR.Blocks[Current].Instructions.back();
      Made.Offset = Known->isSigned()
                        ? Known->getSExtValue()
                        : static_cast<int64_t>(Known->getZExtValue());
      Made.bOffsetKnown = Known->isSigned() || Known->getActiveBits() <= 63;
    }
  return derefOf(Ctx, S, Stepped);
}

COperand CLowering::of(unsigned Ctx, const MatrixSubscriptExpr *S) {
  valueOf(Ctx, S->getRowIdx());
  valueOf(Ctx, S->getColumnIdx());
  return valueOf(Ctx, S->getBase());
}
COperand CLowering::of(unsigned Ctx, const MatrixSingleSubscriptExpr *S) {
  valueOf(Ctx, S->getRowIdx());
  return valueOf(Ctx, S->getBase());
}
COperand CLowering::of(unsigned Ctx, const MatrixElementExpr *S) {
  return valueOf(Ctx, S->getBase());
}
COperand CLowering::of(unsigned Ctx, const ExtVectorElementExpr *S) {
  const COperand Base = valueOf(Ctx, S->getBase());
  if (S->isGLValue())
    return Base;
  return compute(Ctx, S, {Base});
}
COperand CLowering::of(unsigned Ctx, const ShuffleVectorExpr *S) {
  llvm::SmallVector<COperand, 4> Operands;
  for (unsigned iExpr = 0; iExpr < S->getNumSubExprs(); ++iExpr)
    Operands.push_back(valueOf(Ctx, S->getExpr(iExpr)));
  return compute(Ctx, S, Operands);
}
COperand CLowering::of(unsigned Ctx, const ConvertVectorExpr *S) {
  return compute(Ctx, S, {valueOf(Ctx, S->getSrcExpr())});
}
COperand CLowering::of(unsigned Ctx, const AsTypeExpr *S) {
  return compute(Ctx, S, {valueOf(Ctx, S->getSrcExpr())});
}

// Casts.

COperand CLowering::of(unsigned Ctx, const ImplicitCastExpr *S) {
  return castOf(Ctx, S);
}
COperand CLowering::of(unsigned Ctx, const CXXStaticCastExpr *S) {
  return castOf(Ctx, S);
}
COperand CLowering::of(unsigned Ctx, const CXXReinterpretCastExpr *S) {
  return castOf(Ctx, S);
}
COperand CLowering::of(unsigned Ctx, const CXXDynamicCastExpr *S) {
  return castOf(Ctx, S);
}
COperand CLowering::of(unsigned Ctx, const CXXConstCastExpr *S) {
  return castOf(Ctx, S);
}
COperand CLowering::of(unsigned Ctx, const CXXAddrspaceCastExpr *S) {
  return castOf(Ctx, S);
}
COperand CLowering::of(unsigned Ctx, const CXXFunctionalCastExpr *S) {
  return castOf(Ctx, S);
}
COperand CLowering::of(unsigned Ctx, const CStyleCastExpr *S) {
  return castOf(Ctx, S);
}
COperand CLowering::of(unsigned Ctx, const BuiltinBitCastExpr *S) {
  // The source's bits read; what they point to can't be told.
  COperand Source = valueOf(Ctx, S->getSubExpr());
  if (S->getSubExpr()->isGLValue())
    Source = load(Ctx, S, Source);
  if (initializesObject(S)) {
    // The bits read are a computation (what a view leaves by, as of a
    // scalar result); the object they make holds what can't be told.
    compute(Ctx, S, {Source});
    const COperand Made = resultObjectOf(Ctx, S);
    store(Ctx, S, Made, {EOperand::Unknown}, EStore::Init);
    return Made.Kind == EOperand::Place ? COperand{EOperand::Object, Made.Id}
                                        : Made;
  }
  // A pointer's bits as an integer: its conversion to one, as
  // `reinterpret_cast` makes it (the cast it is, CK_PointerToIntegral).
  if (!S->getType()->isPointerType() &&
      S->getSubExpr()->getType()->isPointerType() &&
      S->getType()->isIntegerType())
    return {EOperand::Register,
            emitResult(EOp::Pointer, Ctx, S, false, {}, {Source}, nullptr,
                       static_cast<uint8_t>(EPointer::ToInt))};
  if (!S->getType()->isPointerType())
    return compute(Ctx, S, {Source});
  return {EOperand::Register,
          emitResult(EOp::Pointer, Ctx, S, false, {}, {Source}, nullptr,
                     static_cast<uint8_t>(EPointer::FromInt))};
}

// Calls.

COperand CLowering::of(unsigned Ctx, const CallExpr *S) { return call(Ctx, S); }
COperand CLowering::of(unsigned Ctx, const CXXMemberCallExpr *S) {
  return call(Ctx, S);
}
COperand CLowering::of(unsigned Ctx, const CXXOperatorCallExpr *S) {
  return call(Ctx, S);
}
COperand CLowering::of(unsigned Ctx, const UserDefinedLiteral *S) {
  return call(Ctx, S);
}

COperand CLowering::of(unsigned Ctx, const CXXPseudoDestructorExpr *S) {
  // Its call ends the lifetime (call); the base is evaluated.
  valueOf(Ctx, S->getBase());
  return {};
}

COperand CLowering::of(unsigned Ctx, const VAArgExpr *S) {
  // Reads the list and moves it on, as the builtin does.
  const COperand List = valueOf(Ctx, S->getSubExpr());
  // A class read: its result object is given what can't be told (the
  // seventh review's #3), as `__builtin_bit_cast` gives it.
  if (initializesObject(S)) {
    // The list's address before the call that reads it: addressOf can emit
    // (`addr` of a register), which can move the block's instructions.
    const COperand Address = addressOf(Ctx, S, List);
    CInstruction &Read = emit(EOp::Call, Ctx, S);
    Read.Kind = static_cast<uint8_t>(ECall::Direct);
    Read.Operands.push_back(Address);
    const COperand Made = resultObjectOf(Ctx, S);
    store(Ctx, S, Made, {EOperand::Unknown}, EStore::Init);
    return Made.Kind == EOperand::Place ? COperand{EOperand::Object, Made.Id}
                                        : Made;
  }
  const unsigned Register =
      emitResult(EOp::Call, Ctx, S, false, {}, {addressOf(Ctx, S, List)},
                 nullptr, static_cast<uint8_t>(ECall::Direct));
  return {EOperand::Register, Register};
}

COperand CLowering::atomicSlot(unsigned Ctx, const Expr *E, EAtomic Kind,
                              COperand Slot, COperand Value,
                              COperand Expected) {
  switch (Kind) {
  case EAtomic::Load:
    return load(Ctx, E, Slot);
  case EAtomic::Store:
    store(Ctx, E, Slot, Value, EStore::Assign);
    return {};
  case EAtomic::Exchange: {
    const COperand Held = load(Ctx, E, Slot);
    store(Ctx, E, Slot, Value, EStore::Assign);
    return Held;
  }
  case EAtomic::CompareExchange: {
    const COperand Held = load(Ctx, E, Slot);
    const unsigned Exchanged = IR.block();
    const unsigned Differed = IR.block();
    const unsigned After = IR.block();
    endWith({{Exchanged, EEdge::Normal}, {Differed, EEdge::Normal}});
    Current = Exchanged;
    store(Ctx, E, Slot, Value, EStore::Assign);
    jump(After);
    Current = Differed;
    if (Expected)
      store(Ctx, E, Expected, Held, EStore::Assign);
    jump(After);
    Current = After;
    return compute(Ctx, E, {});
  }
  case EAtomic::StepOld:
  case EAtomic::StepNew: {
    const COperand Held = load(Ctx, E, Slot);
    const COperand Stepped = {
        EOperand::Register,
        emitResult(EOp::PtrAdd, Ctx, E, false, {},
                   {Held, Value ? Value : COperand{EOperand::Number}})};
    store(Ctx, E, Slot, Stepped, EStore::Assign);
    return Kind == EAtomic::StepNew ? Stepped : Held;
  }
  }
  llvm_unreachable("an atomic operation");
}

std::optional<COperand> CLowering::atomicCall(unsigned Ctx,
                                              const CallExpr *E) {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(E->getDirectCallee());
  if (!Method || !Method->isImplicitObjectMemberFunction())
    return std::nullopt;
  const Expr *Object = nullptr;
  unsigned First = 0;
  if (const auto *Member = dyn_cast<CXXMemberCallExpr>(E))
    Object = Member->getImplicitObjectArgument();
  else if (isa<CXXOperatorCallExpr>(E) && E->getNumArgs() > 0) {
    Object = E->getArg(0);
    First = 1;
  }
  if (!Object)
    return std::nullopt;
  // (The operations may be a base's of the library's class.)
  Object = Object->IgnoreParenImpCasts();
  const bool bPointer = Object->getType()->isPointerType();
  if (atomicPointerType(bPointer ? Object->getType()->getPointeeType()
                                 : Object->getType())
          .isNull() ||
      (!bPointer && !Object->isGLValue()))
    return std::nullopt;
  const Expr *Argument =
      First < E->getNumArgs() ? E->getArg(First) : nullptr;
  const llvm::StringRef Name =
      Method->getIdentifier() ? Method->getName() : llvm::StringRef();
  auto Slot = [&] {
    const COperand Value = valueOf(Ctx, Object);
    return bPointer ? derefOf(Ctx, E, Value) : Value;
  };
  if (isa<CXXConversionDecl>(Method) || Name == "load")
    return atomicSlot(Ctx, E, EAtomic::Load, Slot(), {}, {});
  // A step of the pointer, as of a plain slot; `++a`, `a += n` give what it
  // holds then, `a++`, `a.fetch_add(n)` what it held.
  const OverloadedOperatorKind Operator = Method->getOverloadedOperator();
  if (Operator == OO_PlusPlus || Operator == OO_MinusMinus)
    return atomicSlot(Ctx, E,
                      Method->getNumParams() == 0 ? EAtomic::StepNew
                                                  : EAtomic::StepOld,
                      Slot(), {}, {});
  if (Argument && (Operator == OO_PlusEqual || Operator == OO_MinusEqual ||
                   Name == "fetch_add" || Name == "fetch_sub")) {
    const COperand Place = Slot();
    return atomicSlot(Ctx, E,
                      Method->getIdentifier() ? EAtomic::StepOld
                                              : EAtomic::StepNew,
                      Place, valueOf(Ctx, Argument), {});
  }
  if (!Argument || !Argument->getType()->isPointerType() ||
      Argument->isGLValue()) {
    // `compare_exchange_strong(Expected, pDesired)`: the expected value by
    // reference.
    if (Argument && Argument->isGLValue() &&
        Argument->getType()->isPointerType() &&
        Name.starts_with("compare_exchange_") && E->getNumArgs() > First + 1) {
      const COperand Place = Slot();
      const COperand Expected = valueOf(Ctx, Argument);
      return atomicSlot(Ctx, E, EAtomic::CompareExchange, Place,
                        valueOf(Ctx, E->getArg(First + 1)), Expected);
    }
    return std::nullopt;
  }
  if (Name == "store") {
    const COperand Place = Slot();
    return atomicSlot(Ctx, E, EAtomic::Store, Place, valueOf(Ctx, Argument),
                      {});
  }
  if (Name == "exchange") {
    const COperand Place = Slot();
    return atomicSlot(Ctx, E, EAtomic::Exchange, Place, valueOf(Ctx, Argument),
                      {});
  }
  if (Method->getOverloadedOperator() == OO_Equal) {
    const COperand Place = Slot();
    const COperand Value = valueOf(Ctx, Argument);
    atomicSlot(Ctx, E, EAtomic::Store, Place, Value, {});
    return Value;
  }
  // (A wait, a notification: a call of the library's function like any.)
  return std::nullopt;
}

COperand CLowering::of(unsigned Ctx, const AtomicExpr *S) {
  // Of a pointer, the accesses of its slot it stands for (atomicSlot).
  if (S->getOp() != AtomicExpr::AO__c11_atomic_init &&
      S->getPtr()->getType()->isPointerType() &&
      S->getValueType()->isPointerType()) {
    auto Slot = [&] { return derefOf(Ctx, S, valueOf(Ctx, S->getPtr())); };
    auto Pointed = [&](const Expr *E) {
      return derefOf(Ctx, S, valueOf(Ctx, E));
    };
    switch (S->getOp()) {
    case AtomicExpr::AO__c11_atomic_load:
    case AtomicExpr::AO__atomic_load_n:
      return atomicSlot(Ctx, S, EAtomic::Load, Slot(), {}, {});
    case AtomicExpr::AO__c11_atomic_store:
    case AtomicExpr::AO__atomic_store_n:
      return atomicSlot(Ctx, S, EAtomic::Store, Slot(),
                        valueOf(Ctx, S->getVal1()), {});
    case AtomicExpr::AO__c11_atomic_exchange:
    case AtomicExpr::AO__atomic_exchange_n:
      return atomicSlot(Ctx, S, EAtomic::Exchange, Slot(),
                        valueOf(Ctx, S->getVal1()), {});
    // The generic forms: the values by address.
    case AtomicExpr::AO__atomic_load:
      store(Ctx, S, Pointed(S->getVal1()),
            atomicSlot(Ctx, S, EAtomic::Load, Slot(), {}, {}),
            EStore::Assign);
      return {};
    case AtomicExpr::AO__atomic_store:
      return atomicSlot(Ctx, S, EAtomic::Store, Slot(),
                        load(Ctx, S, Pointed(S->getVal1())), {});
    case AtomicExpr::AO__atomic_exchange: {
      const COperand Given = load(Ctx, S, Pointed(S->getVal1()));
      store(Ctx, S, Pointed(S->getVal2()),
            atomicSlot(Ctx, S, EAtomic::Exchange, Slot(), Given, {}),
            EStore::Assign);
      return {};
    }
    case AtomicExpr::AO__c11_atomic_compare_exchange_strong:
    case AtomicExpr::AO__c11_atomic_compare_exchange_weak:
    case AtomicExpr::AO__atomic_compare_exchange_n:
      return atomicSlot(Ctx, S, EAtomic::CompareExchange, Slot(),
                        valueOf(Ctx, S->getVal2()), Pointed(S->getVal1()));
    case AtomicExpr::AO__atomic_compare_exchange:
      return atomicSlot(Ctx, S, EAtomic::CompareExchange, Slot(),
                        load(Ctx, S, Pointed(S->getVal2())),
                        Pointed(S->getVal1()));
    case AtomicExpr::AO__c11_atomic_fetch_add:
    case AtomicExpr::AO__c11_atomic_fetch_sub:
    case AtomicExpr::AO__atomic_fetch_add:
    case AtomicExpr::AO__atomic_fetch_sub:
      return atomicSlot(Ctx, S, EAtomic::StepOld, Slot(),
                        valueOf(Ctx, S->getVal1()), {});
    case AtomicExpr::AO__atomic_add_fetch:
    case AtomicExpr::AO__atomic_sub_fetch:
      return atomicSlot(Ctx, S, EAtomic::StepNew, Slot(),
                        valueOf(Ctx, S->getVal1()), {});
    // Arithmetic no pointer has, and the other languages' forms: what can't
    // be told, given its operands.
    default:
      break;
    }
  }
  // An atomic builtin: an `unknown` over its operands (what they name is
  // given to it; LOWERING.md §9), its result what can't be told.
  llvm::SmallVector<COperand, 4> Operands;
  for (unsigned iExpr = 0; iExpr < S->getNumSubExprs(); ++iExpr)
    if (const COperand Value = valueOf(Ctx, S->getSubExprs()[iExpr]))
      Operands.push_back(Value);
  return atomic(Ctx, S, Operands);
}

COperand CLowering::atomic(unsigned Ctx, const Expr *S,
                           llvm::ArrayRef<COperand> Operands) {
  // Counted by the builtin, of a call.
  std::string Counted = className(S).str();
  if (const auto *Call = dyn_cast<CallExpr>(S))
    if (const unsigned Builtin = Call->getBuiltinCallee())
      Counted = "builtin:" + std::string(Context.BuiltinInfo.getName(Builtin));
  ++Stats.Unknown[Counted];
  Stats.Example.try_emplace(Counted, anchorOf(Ctx, S));
  if (Stats.Exclusions)
    Stats.Exclusions->add("lowering", EExclusion::UnknownEffect,
                          anchorOf(Ctx, S));
  if (S->getType()->isVoidType() || initializesObject(S)) {
    CInstruction &Made = emit(EOp::Unknown, Ctx, S);
    Made.Operands.assign(Operands.begin(), Operands.end());
    Made.ClassName = S->getStmtClassName();
    // A class result: its result object holds what can't be told (an
    // `unknown` gives a result object unknown contents; the seventh
    // review's #3).
    if (!S->getType()->isVoidType()) {
      const COperand Result = resultObjectOf(Ctx, S);
      store(Ctx, S, Result, {EOperand::Unknown}, EStore::Init);
      return Result.Kind == EOperand::Place
                 ? COperand{EOperand::Object, Result.Id}
                 : Result;
    }
    return {};
  }
  const unsigned Register =
      emitResult(EOp::Unknown, Ctx, S, false, {}, Operands);
  IR.Blocks[Current].Instructions.back().ClassName = S->getStmtClassName();
  return {EOperand::Register, Register};
}

// Construction.

COperand CLowering::of(unsigned Ctx, const CXXConstructExpr *S) {
  const COperand Made = resultObjectOf(Ctx, S);
  // An atomic pointer made: its slot given its value, null by default (since
  // C++20; before, what can't be told).
  if (!atomicPointerType(S->getType()).isNull() &&
      (S->getNumArgs() == 0 || (S->getArg(0)->getType()->isPointerType() &&
                                !S->getArg(0)->isGLValue()) ||
       S->getArg(0)->getType()->isNullPtrType())) {
    store(Ctx, S, Made,
          S->getNumArgs() == 0 && !Context.getLangOpts().CPlusPlus20
              ? COperand{EOperand::Unknown}
          : S->getNumArgs() == 0 || S->getArg(0)->getType()->isNullPtrType()
              ? COperand{EOperand::Null}
              : valueOf(Ctx, S->getArg(0)),
          EStore::Init);
    return Made.Kind == EOperand::Place ? COperand{EOperand::Object, Made.Id}
                                        : Made;
  }
  llvm::SmallVector<const Stmt *, 4> Sources;
  const llvm::SmallVector<COperand, 4> Arguments =
      argumentsOf(Ctx, S, effectsOf(S, Context), &Sources);
  // Value-initialization of a class whose default constructor isn't
  // user-provided zero-initializes the object first ([dcl.init.general]/9):
  // the stores an ImplicitValueInitExpr makes, then the constructor
  // (`T()`, `T{}` of a non-aggregate, `new T()`, `m()` in a constructor).
  if (S->requiresZeroInitialization())
    store(Ctx, S, Made, {EOperand::Null}, EStore::Init);
  CInstruction &Construct = emit(EOp::Construct, Ctx, S);
  Construct.Target = Made;
  Construct.Declaration = S->getConstructor();
  Construct.Operands.assign(Arguments.begin(), Arguments.end());
  Construct.OperandSources.assign(Sources.begin(), Sources.end());
  for (const Stmt *Source : Sources)
    Construct.OperandOwnTypes.push_back(ownTypesOf(Source));
  switch (S->getConstructionKind()) {
  // The object, or a base subobject the result object is (LOWERING.md §7).
  case CXXConstructionKind::Complete:
  case CXXConstructionKind::NonVirtualBase:
  case CXXConstructionKind::VirtualBase:
    break;
  // `This` whole, by another constructor of the class.
  case CXXConstructionKind::Delegating:
    Construct.Kind = static_cast<uint8_t>(EConstruct::Delegating);
    break;
  }
  if (mayThrow(S->getConstructor(), QualType()))
    throwing(Ctx, S);
  return Made.Kind == EOperand::Place ? COperand{EOperand::Object, Made.Id}
                                      : Made;
}

COperand CLowering::of(unsigned Ctx, const SourceLocExpr *S) {
  switch (S->getIdentKind()) {
  // A number.
  case SourceLocIdentKind::Line:
  case SourceLocIdentKind::Column:
    return {EOperand::Number};
  // The address of a static string or of a static `source_location`
  // object.
  case SourceLocIdentKind::Function:
  case SourceLocIdentKind::FuncSig:
  case SourceLocIdentKind::File:
  case SourceLocIdentKind::FileName:
  case SourceLocIdentKind::SourceLocStruct:
    return addressOf(Ctx, S, rootPlace(ERoot::StaticLiteral, S));
  }
  return {EOperand::Unknown};
}

COperand CLowering::of(unsigned Ctx, const CXXTemporaryObjectExpr *S) {
  return of(Ctx, static_cast<const CXXConstructExpr *>(S));
}

COperand CLowering::of(unsigned Ctx, const CXXInheritedCtorInitExpr *S) {
  // The enclosing constructor's parameters, as they are: a reference one
  // the place it refers to, a by-value one its value (D11).
  const COperand Made = resultObjectOf(Ctx, S);
  llvm::SmallVector<COperand, 4> Arguments{addressOf(Ctx, S, Made)};
  if (Function)
    for (const ParmVarDecl *Parameter : Function->parameters()) {
      const COperand Place = variablePlace(Ctx, Parameter, nullptr);
      if (Parameter->getType()->isReferenceType() ||
          Parameter->getType()->isRecordType())
        Arguments.push_back(addressOf(Ctx, S, Place));
      else
        Arguments.push_back(load(Ctx, S, Place));
    }
  CInstruction &Construct = emit(EOp::Construct, Ctx, S);
  Construct.Target = Made;
  Construct.Declaration = S->getConstructor();
  Construct.Kind = static_cast<uint8_t>(EConstruct::Inherited);
  Construct.Operands.assign(Arguments.begin() + 1, Arguments.end());
  if (mayThrow(S->getConstructor(), QualType()))
    throwing(Ctx, S);
  return Made.Kind == EOperand::Place ? COperand{EOperand::Object, Made.Id}
                                      : Made;
}

COperand CLowering::of(unsigned Ctx, const InitListExpr *S) {
  // The syntactic form isn't evaluated; braces of one scalar, or that bind a
  // reference, are their element.
  if (S->isSyntacticForm() && S->getSemanticForm())
    return valueOf(Ctx, S->getSemanticForm());
  if (S->isGLValue() || isTransparentList(S) || !bracesMakeElements(S)) {
    if (S->getNumInits() == 1)
      return valueOf(Ctx, S->getInit(0));
    // Empty braces of a scalar value-initialize it: null of a pointer.
    if (S->getNumInits())
      return valueOf(Ctx, S->getInit(0));
    return S->getType()->isPointerType() || S->getType()->isNullPtrType() ||
                   S->getType()->isMemberPointerType()
               ? COperand{EOperand::Null}
               : COperand{EOperand::Number};
  }
  // Each element was stored, or made, where it was complete (afterElement);
  // the filler makes the rest (LOWERING.md §5.4).
  const COperand Made = resultObjectOf(Ctx, S);
  if (const Expr *Filler = S->getArrayFiller()) {
    const COperand Rest = step(Ctx, S, Made, {EStep::Element, nullptr, -1});
    if (isa<ImplicitValueInitExpr>(Filler) && !initializesObject(Filler))
      store(Ctx, S, Rest,
            Filler->getType()->isPointerType() ? COperand{EOperand::Null}
                                               : COperand{EOperand::Number},
            EStore::Init);
    else if (isa<ImplicitValueInitExpr>(Filler)) {
      // Of a class, its value-initialization, at each element.
      const unsigned Fill = context(EContext::Filler, S, Ctx);
      Contexts[Fill].ResultObject = Rest;
      lowerElement(Fill, Filler);
    } else {
      const unsigned Fill = context(EContext::Filler, S, Ctx);
      Contexts[Fill].ResultObject = Rest;
      if (!splice(Filler, Fill, /*bTemporaries=*/false))
        valueOf(Fill, Filler);
      else if (!initializesObject(Filler))
        store(Ctx, S, Rest, valueOf(Fill, Filler), EStore::Init);
    }
  }
  return Made.Kind == EOperand::Place ? COperand{EOperand::Object, Made.Id}
                                      : Made;
}

COperand CLowering::of(unsigned Ctx, const CXXParenListInitExpr *S) {
  const COperand Made = resultObjectOf(Ctx, S);
  if (const Expr *Filler = S->getArrayFiller()) {
    const COperand Rest = step(Ctx, S, Made, {EStep::Element, nullptr, -1});
    const unsigned Fill = context(EContext::Filler, S, Ctx);
    Contexts[Fill].ResultObject = Rest;
    if (!splice(Filler, Fill, /*bTemporaries=*/false))
      valueOf(Fill, Filler);
    else if (!initializesObject(Filler))
      store(Ctx, S, Rest, valueOf(Fill, Filler), EStore::Init);
  }
  return Made.Kind == EOperand::Place ? COperand{EOperand::Object, Made.Id}
                                      : Made;
}

COperand CLowering::of(unsigned Ctx, const ArrayInitLoopExpr *S) {
  // The subexpression's elements, once, at an unknown index (LOWERING.md
  // §5.4): the CFG has them.
  const COperand Made = resultObjectOf(Ctx, S);
  const Expr *Each = S->getSubExpr();
  const COperand Value = valueOf(Ctx, Each);
  if (!initializesObject(Each))
    store(Ctx, S, step(Ctx, S, Made, {EStep::Element, nullptr, -1}), Value,
          EStore::Init);
  return Made.Kind == EOperand::Place ? COperand{EOperand::Object, Made.Id}
                                      : Made;
}

COperand CLowering::of(unsigned Ctx, const CompoundLiteralExpr *S) {
  const COperand Value = valueOf(Ctx, S->getInitializer());
  if (S->isFileScope())
    return rootPlace(ERoot::StaticLiteral, S);
  // In C++ a prvalue, its result object made by its initializer
  // (resultObjectOf); in C an object of its own.
  const COperand Made = S->isPRValue() ? resultObjectOf(Ctx, S)
                                       : rootPlace(ERoot::Temporary, S, Ctx);
  storeInto(Ctx, S, Made, S->getInitializer(), Value);
  if (S->isPRValue())
    return Made.Kind == EOperand::Place ? COperand{EOperand::Object, Made.Id}
                                        : Made;
  return Made;
}

COperand CLowering::of(unsigned Ctx, const CXXStdInitializerListExpr *S) {
  // The list refers to its backing array, a temporary.
  const COperand Array = valueOf(Ctx, S->getSubExpr());
  const COperand Made = resultObjectOf(Ctx, S);
  store(Ctx, S, Made,
        addressOf(Ctx, S, step(Ctx, S, Array, {EStep::Element, nullptr, 0})),
        EStore::Init);
  return Made.Kind == EOperand::Place ? COperand{EOperand::Object, Made.Id}
                                      : Made;
}

COperand CLowering::of(unsigned Ctx, const MaterializeTemporaryExpr *S) {
  const Expr *Sub = S->getSubExpr();
  const COperand Value = valueOf(Ctx, Sub);
  const COperand Made = rootPlace(ERoot::Temporary, S, Ctx);
  Temporaries[S] = Made;
  TemporaryContexts[S] = Ctx;
  // A scalar is stored, then the object begins; a class or array was made
  // in place, and begins here unless it began where it was made.
  if (!initializesObject(Sub))
    store(Ctx, S, Made, Value, EStore::Init);
  makeTemporary(Ctx, S, Made, S->getType());
  return Made;
}

COperand CLowering::of(unsigned Ctx, const CXXBindTemporaryExpr *S) {
  const COperand Value = valueOf(Ctx, S->getSubExpr());
  const COperand Made = resultObjectOf(Ctx, S);
  Temporaries[S] = Made;
  TemporaryContexts[S] = Ctx;
  // A temporary's lifetime begins; one made in a variable is the variable,
  // one made as a part of an object under construction is that part.
  if (Made.Kind == EOperand::Place &&
      IR.Places[Made.Id].Root == ERoot::Temporary &&
      IR.Places[Made.Id].Path.empty() && IR.Places[Made.Id].anchorKey() == S)
    makeTemporary(Ctx, S, Made, S->getType());
  return Value;
}

COperand CLowering::of(unsigned Ctx, const LambdaExpr *S) {
  // The closure at its result object; its captures were stored where they
  // were complete (afterElement). One that isn't inlined is a root.
  if (Stats.Exclusions)
    Stats.Exclusions->Made.insert(S->getLambdaClass());
  MadeIn[S->getLambdaClass()] = Ctx;
  const COperand Made = resultObjectOf(Ctx, S);
  CInstruction &Closure = emit(EOp::MkClosure, Ctx, S);
  Closure.Target = Made;
  Closure.Declaration = S->getLambdaClass();
  if (!isCalledInPlace(S, Context)) {
    IR.Leaving.push_back(S);
    Closure.Kind = static_cast<uint8_t>(EClosure::Leaves);
  }
  return Made.Kind == EOperand::Place ? COperand{EOperand::Object, Made.Id}
                                      : Made;
}

COperand CLowering::of(unsigned Ctx, const BlockExpr *S) {
  // A closure that leaves (LOWERING.md §6): the block object made where it
  // is written (an object, N18), a member for each capture, by copy the
  // value, by reference what is captured; its body a root of its own.
  const COperand Made = rootPlace(ERoot::Temporary, S, Ctx);
  for (const BlockDecl::Capture &Capture : S->getBlockDecl()->captures()) {
    const VarDecl *Variable = Capture.getVariable();
    if (!Variable)
      continue;
    const COperand Place = variablePlace(Ctx, Variable, nullptr);
    const COperand Member =
        step(Ctx, S, Made, {EStep::Field, Variable, -1});
    if (blockHasCopy(S->getBlockDecl(), Variable))
      store(Ctx, S, Member, load(Ctx, S, Place), EStore::Init);
    else
      store(Ctx, S, Member, addressOf(Ctx, S, Place), EStore::Bind);
  }
  CInstruction &Closure = emit(EOp::MkClosure, Ctx, S);
  Closure.Target = Made;
  Closure.Declaration = S->getBlockDecl();
  Closure.Kind = static_cast<uint8_t>(EClosure::Leaves);
  makeTemporary(Ctx, S, Made, S->getType());
  return addressOf(Ctx, S, Made);
}

COperand CLowering::of(unsigned Ctx, const StmtExpr *S) {
  // The last statement's value, through labels and attributes.
  const Stmt *Last = S->getSubStmt()->body_back();
  while (Last) {
    if (const auto *Label = dyn_cast<LabelStmt>(Last))
      Last = Label->getSubStmt();
    else if (const auto *Attributed = dyn_cast<AttributedStmt>(Last))
      Last = Attributed->getSubStmt();
    else
      break;
  }
  if (const auto *Value = dyn_cast_or_null<Expr>(Last))
    return valueOf(Ctx, Value);
  return {};
}

COperand CLowering::of(unsigned Ctx, const CXXNewExpr *S) {
  // The allocation was its CFGNewAllocator element; the initializer made the
  // object at the heap place (resultObjectOf).
  if (const std::optional<const Expr *> Size = S->getArraySize())
    valueOf(Ctx, *Size);
  CPlace Place;
  Place.Root = ERoot::Heap;
  Place.setAnchor(S);
  Place.Context = Ctx;
  // A reserved placement `new` makes its object where its pointer points.
  const bool bPlaced =
      S->getOperatorNew() &&
      S->getOperatorNew()->isReservedGlobalPlacementOperator() &&
      S->getNumPlacementArgs() == 1;
  const COperand Placed =
      bPlaced ? valueOf(Ctx, S->getPlacementArg(0)) : COperand{};
  // A scalar initializer is stored (D16), also into a placed object.
  if (const Expr *Init = S->getInitializer(); Init && !S->isArray() &&
                                              !initializesObject(Init) &&
                                              !isa<CXXConstructExpr>(Init)) {
    const Expr *Value = Init;
    if (const auto *List = dyn_cast<ParenListExpr>(Init);
        List && List->getNumExprs() == 1)
      Value = List->getExpr(0);
    const COperand Initialized = valueOf(Ctx, Value);
    store(Ctx, S,
          bPlaced ? derefOf(Ctx, S, Placed)
                  : COperand{EOperand::Place, IR.place(Place)},
          Initialized, EStore::Init);
  }
  if (bPlaced)
    return Placed;
  if (S->isArray())
    Place.Path.push_back({EStep::Element, nullptr, 0});
  // A non-throwing allocation function gives null when it fails
  // (CONTRACTS.md §1.C.1).
  if (S->shouldNullCheckAllocation())
    return {EOperand::Register,
            emitResult(EOp::Pointer, Ctx, S, false, {},
                       {{EOperand::Address, IR.place(Place)}}, nullptr,
                       static_cast<uint8_t>(EPointer::OrNull))};
  return {EOperand::Address, IR.place(Place)};
}

COperand CLowering::of(unsigned Ctx, const CXXDeleteExpr *S) {
  // The destructor was its CFGDeleteDtor element; then the storage freed and
  // the object's lifetime ended.
  const COperand Pointer = valueOf(Ctx, S->getArgument());
  COperand Each = Pointer;
  if (S->isArrayForm())
    Each = {EOperand::Register, emitResult(EOp::PtrAdd, Ctx, S, false, {},
                                           {Pointer, {EOperand::Number}})};
  const COperand Object = derefOf(Ctx, S, Each);
  CInstruction &Ended = emit(EOp::EndLife, Ctx, S);
  Ended.Target = Object;
  Ended.bDeleted = true;
  // Through a virtual destructor the deallocation function is the dynamic
  // type's, chosen at run time by the deleting destructor ([expr.delete]):
  // what can't be told, over the pointer (the seventh review's #5).
  if (const CXXRecordDecl *Class = S->getDestroyedType()->getAsCXXRecordDecl();
      !S->isGlobalDelete() && Class && Class->hasDefinition() &&
      Class->getDestructor() && Class->getDestructor()->isVirtual()) {
    ++Stats.Unknown["operator delete of the dynamic type"];
    Stats.Example.try_emplace("operator delete of the dynamic type",
                              anchorOf(Ctx, S));
    if (Stats.Exclusions)
      Stats.Exclusions->add("lowering", EExclusion::UnknownEffect,
                            anchorOf(Ctx, S));
    CInstruction &Free = emit(EOp::Unknown, Ctx, S);
    Free.Operands.push_back(Pointer);
    Free.ClassName = S->getStmtClassName();
    return {};
  }
  CInstruction &Free = emit(EOp::Call, Ctx, S);
  Free.Kind = static_cast<uint8_t>(ECall::Direct);
  Free.Declaration = S->getOperatorDelete();
  // The pointer, and the size and the alignment of a sized or aligned
  // deallocation function (N10).
  Free.Operands.push_back(Pointer);
  if (S->getOperatorDelete())
    for (unsigned iParameter = 1;
         iParameter < S->getOperatorDelete()->getNumParams(); ++iParameter)
      Free.Operands.push_back({EOperand::Number});
  return {};
}

COperand CLowering::of(unsigned Ctx, const CXXThrowExpr *S) {
  if (const Expr *Thrown = S->getSubExpr()) {
    const COperand Value = valueOf(Ctx, Thrown);
    const COperand Made = rootPlace(ERoot::Exception, S, Ctx);
    storeInto(Ctx, S, Made, Thrown, Value);
    // The exception object: made here, memory, never ended in the IR
    // (LOWERING.md §5.6).
    emit(EOp::Decl, Ctx, S).Target = Made;
  }
  emit(EOp::Throw, Ctx, S).Target =
      S->getSubExpr() ? rootPlace(ERoot::Exception, S, Ctx) : COperand{};
  if (Exceptions) {
    const unsigned Thrower = Current;
    throwing(Ctx, S);
    // Only the exceptional way leaves a throw.
    IR.Blocks[Thrower].Successors.erase(IR.Blocks[Thrower].Successors.begin());
  }
  return {};
}

// Statements.

COperand CLowering::of(unsigned Ctx, const DeclStmt *S) {
  for (const Decl *Declared : S->decls()) {
    const auto *Variable = dyn_cast<VarDecl>(Declared);
    if (!Variable)
      continue;
    const COperand Slot = slotOf(Ctx, Variable);
    const Expr *Init = Variable->getInit();
    // A `constexpr` variable: its value, and nothing of its initializer
    // runs (its elements are skipped, suspensionRoles); a static one is
    // constant before anything runs.
    if (const APValue *Value = constantInitializer(Variable)) {
      if (Stats.Exclusions)
        Stats.Exclusions->add("lowering", EExclusion::ConstantInitializer,
                              Variable->getLocation());
      // Of a static or thread-local one, its value is stored where it is
      // declared too (it is the same value): what it holds, the functions
      // whose pointers it forms.
      if (Variable->hasGlobalStorage()) {
        constantValue(Ctx, S, *Value, Variable->getType(), Slot, Init);
        continue;
      }
      constantValue(Ctx, S, *Value, Variable->getType(), Slot, Init);
      declare(Ctx, S, Slot, Variable->getType(), true);
      continue;
    }
    // A static local's initializer runs once (LOWERING.md §5.9).
    if (Variable->isStaticLocal()) {
      if (!Init)
        continue;
      const unsigned Once = context(EContext::StaticInitializer, S, Ctx);
      Contexts[Once].ResultObject = Slot;
      const unsigned First = IR.block();
      const unsigned After = IR.block();
      endWith({{First, EEdge::Normal}, {After, EEdge::Normal}},
              ETerminator::Once, Slot, S);
      Current = First;
      splice(Init, Once);
      storeInto(Ctx, S, Slot, Init, valueOf(Once, Init));
      // Its temporaries end on its own way, after the store.
      endFullExpression(Once, S, true);
      jump(After);
      continue;
    }
    if (Init)
      storeInto(Ctx, S, Slot, Init, valueOf(Ctx, Init));
    if (!Variable->hasGlobalStorage())
      declare(Ctx, S, Slot, Variable->getType(), true);
  }
  return {};
}

COperand CLowering::of(unsigned Ctx, const CXXCatchStmt *S) {
  // The handler's parameter, made from the exception.
  if (const VarDecl *Parameter = S->getExceptionDecl()) {
    const COperand Place = localPlace(Ctx, Parameter);
    // By value of a class, its copy constructor copies the exception: the
    // one Sema chose (the variable's initializer, made when it isn't
    // trivial), else the first.
    const CXXConstructorDecl *Copy = nullptr;
    if (const auto *Chosen = dyn_cast_or_null<CXXConstructExpr>(
            Parameter->getInit() ? Parameter->getInit()->IgnoreImplicit()
                                 : nullptr))
      Copy = Chosen->getConstructor();
    else if (const auto *Class = Parameter->getType()->getAsCXXRecordDecl();
             Class && Class->hasDefinition())
      for (const CXXConstructorDecl *Constructor : Class->ctors())
        if (Constructor->isCopyConstructor() && !Constructor->isDeleted()) {
          Copy = Constructor;
          break;
        }
    emit(EOp::CatchParam, Ctx, S).Target = Place;
    if (Copy) {
      CInstruction &Made = emit(EOp::Construct, Ctx, S);
      Made.Target = Place;
      Made.Declaration = Copy;
      Made.Operands.push_back({EOperand::Unknown});
      // An exception from the copy calls std::terminate: no edge (N18).
    }
    declare(Ctx, S, Place, Parameter->getType(), true);
  }
  return {};
}

COperand CLowering::of(unsigned Ctx, const ReturnStmt *S) {
  const Expr *Value = S->getRetValue();
  COperand Returned;
  if (Value) {
    Returned = valueOf(Ctx, Value);
    if (Value->isGLValue() && !initializesObject(Value))
      Returned = addressOf(Ctx, S, Returned);
  }
  // In an inlined lambda, the call's result, then on after the call.
  for (unsigned At = Ctx;; At = Contexts[At].Parent) {
    if (Contexts[At].Kind == EContext::InlinedLambda) {
      if (Contexts[At].ResultRegister) {
        const COperand Given =
            Value && Value->isGLValue() ? valueOf(Ctx, Value) : Returned;
        CInstruction &Made = emit(EOp::Move, Ctx, S);
        Made.Result = Contexts[At].ResultRegister;
        Made.Operands.push_back(Given);
      } else if (Value && !Contexts[At].ResultObject && Contexts[At].Lambda &&
                 !cantRefer(Contexts[At].Operator->getReturnType(), Context))
        // (Given to nobody: boundariesJudged leaves such a body its own root.)
        ++Stats.Unknown["ClosureReturnUnanswered"];
      return {};
    }
    if (Contexts[At].Kind == EContext::CoroutinePart) {
      CInstruction &Made = emit(EOp::RampRet, Ctx, S);
      if (Returned)
        Made.Operands.push_back(Returned);
      return {};
    }
    if (At == 0)
      break;
  }
  CInstruction &Made = emit(EOp::Ret, Ctx, S);
  if (Returned) {
    Made.Operands.push_back(Returned);
    Made.OperandSources.push_back(Value);
  }
  return {};
}

COperand CLowering::of(unsigned Ctx, const CoreturnStmt *S) {
  // Its promise call was an element; then on to the final suspension.
  emit(EOp::Coret, Ctx, S);
  return {};
}

COperand CLowering::of(unsigned Ctx, const CoroutineBodyStmt *S) {
  return unknown(Ctx, S);
}

COperand CLowering::of(unsigned Ctx, const CoawaitExpr *S) {
  enterResume(S);
  return valueOf(Ctx, S->getResumeExpr());
}

COperand CLowering::of(unsigned Ctx, const CoyieldExpr *S) {
  enterResume(S);
  return valueOf(Ctx, S->getResumeExpr());
}

void CLowering::enterResume(const CoroutineSuspendExpr *S) {
  // Only when the suspension's resume block wasn't entered yet: once it
  // was, `await_resume` and what follows it are lowered from where they are
  // (a throwing await_resume moved on to a block after it).
  const auto It = ResumeOf.find(S);
  if (It == ResumeOf.end() || Current == It->second)
    return;
  const CBlock &Resume = IR.Blocks[It->second];
  if (Resume.Instructions.empty() && Resume.Successors.empty() &&
      !Entered.contains(It->second))
    jump(It->second);
}

// Roots.

bool CLowering::isObjectParameter(const ParmVarDecl *Parameter) const {
  return Parameter && Function && Parameter->isExplicitObjectParameter() &&
         Parameter->getType()->isReferenceType() &&
         Parameter->getDeclContext() == Function;
}

void CLowering::parameters(llvm::ArrayRef<const ParmVarDecl *> Parameters,
                           unsigned Ctx) {
  for (const ParmVarDecl *Parameter : Parameters) {
    // The object, `This`, which is not the root's to bind.
    if (isObjectParameter(Parameter))
      continue;
    CInstruction &Made = emit(EOp::Param, Ctx, nullptr);
    Made.Declaration = Parameter;
    Made.Index = Parameter->getFunctionScopeIndex();
    if (Parameter->getType()->isReferenceType())
      Made.Target = localPlace(Ctx, Parameter, ERoot::ParamReferent);
    else {
      // A by-value parameter is an object the root's exits end.
      // (Copied: the next `emit` can move the instruction `Made` is.)
      const COperand Target = localPlace(Ctx, Parameter);
      Made.Target = Target;
      // (Of a closure's body lowered where something runs it, a local there.)
      if (Ctx) {
        declare(Ctx, nullptr, Target, Parameter->getType(), true);
        continue;
      }
      emit(EOp::Decl, Ctx, nullptr).Target = Target;
      if (objectOf(Ctx, Target.Id) == ~0u) {
        const unsigned Object =
            registerObject(Ctx, nullptr, Target.Id, Parameter->getType(),
                           EObjectEnd::Owner);
        Objects[Object].bChain = false;
      }
    }
  }
}

void CLowering::exits(llvm::ArrayRef<const ParmVarDecl *> Parameters) {
  // The by-value parameters end at each exit, after the locals; of a
  // coroutine, when the ramp returns (LOWERING.md §5.1), so at the exit
  // only if the ramp didn't get there.
  for (const unsigned Exit : {IR.Exit, IR.UnwindExit}) {
    Current = Exit;
    // Destroyed after the function returns, wherever its ABI does it (in the
    // caller: no edge of this root's). A coroutine's unwind exit, from its
    // prologue or from `unhandled_exception` rethrowing, is an exception's
    // way: its places hold no object any more (LOWERING.md §5.6).
    if (Coroutine && Exit == IR.UnwindExit) {
      llvm::SmallVector<std::pair<std::string, unsigned>, 4> Unwound;
      for (const ParmVarDecl *Parameter : Parameters)
        if (!Parameter->getType()->isReferenceType()) {
          const COperand Place = rootPlace(ERoot::Local, Parameter);
          Unwound.push_back({placeText(IR, Place.Id), Place.Id});
        }
      if (!Unwound.empty()) {
        llvm::sort(Unwound);
        CInstruction &Made = emit(EOp::Unwound, 0, nullptr);
        for (const auto &Each : Unwound)
          Made.Operands.push_back({EOperand::Place, Each.second});
      }
    } else if (!Coroutine)
      for (const ParmVarDecl *Parameter : Parameters)
        if (!Parameter->getType()->isReferenceType())
          addEnd(0, nullptr, rootPlace(ERoot::Local, Parameter),
                 destructorOf(Parameter->getType()), false);
    flushEnds(/*bEdges=*/false, /*Kind=*/2);
    endWith({}, Exit == IR.Exit ? ETerminator::Return : ETerminator::Unwind);
  }
}

bool CLowering::lowerFunction(const FunctionDecl *Function, const Stmt *Body) {
  std::unique_ptr<CFG> Graph = graphOf(Function, Body, true);
  if (!Graph)
    return false;
  index(0, Body);
  if (const auto *Constructor = dyn_cast<CXXConstructorDecl>(Function))
    for (const CXXCtorInitializer *Initializer : Constructor->inits())
      if (const Expr *Init = Initializer->getInit()) {
        Initializers[Init] = Initializer;
        index(0, Init);
      }
  parameters(rootParameters(), 0);
  lowerGraph(*Graph, 0, IR.Exit);
  return true;
}

llvm::SmallVector<const ParmVarDecl *, 4> CLowering::rootParameters() const {
  llvm::SmallVector<const ParmVarDecl *, 4> Parameters;
  if (Function)
    Parameters.append(Function->param_begin(), Function->param_end());
  else if (Root.Method)
    Parameters.append(Root.Method->param_begin(), Root.Method->param_end());
  else if (Root.Block)
    Parameters.append(Root.Block->getBlockDecl()->param_begin(),
                      Root.Block->getBlockDecl()->param_end());
  return Parameters;
}

bool CLowering::lowerBody(const Decl *Owner, const Stmt *Body,
                          llvm::ArrayRef<const ParmVarDecl *> Parameters) {
  std::unique_ptr<CFG> Graph = graphOf(Owner, Body, true);
  if (!Graph)
    return false;
  index(0, Body);
  parameters(Parameters, 0);
  lowerGraph(*Graph, 0, IR.Exit);
  return true;
}

bool CLowering::lowerDefault() {
  // Once, with no locals of a caller: what it gives returned, of a class made
  // in the return slot; of a member initializer, stored into the member of
  // `This`, the object being initialized (LOWERING.md §5.3).
  const Expr *Default = Root.Default;
  IR.Key = Default;
  std::unique_ptr<CFG> Graph = graphOf(nullptr, Default, false);
  if (!Graph)
    return false;
  index(0, Default);
  COperand Member;
  if (Root.Field) {
    Contexts[0].This = {EOperand::Address,
                        IR.place(rootOnly(ERoot::This))};
    Member = fieldOf(0, Default, rootPlace(ERoot::This, nullptr), Root.Field);
    Contexts[0].ResultObject = Member;
  } else
    Contexts[0].ResultObject = rootPlace(ERoot::ReturnSlot, nullptr);
  const unsigned End = IR.block();
  lowerGraph(*Graph, 0, End);
  Current = End;
  const COperand Value = valueOf(0, Default);
  if (Root.Field)
    storeInto(0, Default, Member, Default, Value);
  else {
    COperand Returned = Value;
    if (Default->isGLValue())
      Returned = addressOf(0, Default, Value);
    CInstruction &Made = emit(EOp::Ret, 0, Default);
    if (Returned) {
      Made.Operands.push_back(Returned);
      Made.OperandSources.push_back(Default);
    }
  }
  jump(IR.Exit);
  return true;
}

const CDefaultSummary &defaultSummary(const Expr *Use, ASTContext &Context) {
  // Each default's once in a translation unit: its root lowered, what it
  // hands to its use read off its IR. Kept with the AST (astCache), not by
  // its context's address: the next translation unit's context and defaults
  // can be at the addresses of this one's, whose summaries name its nodes.
  struct CSummaries {
    llvm::DenseMap<const Expr *, std::unique_ptr<CDefaultSummary>> Of;
  };
  llvm::DenseMap<const Expr *, std::unique_ptr<CDefaultSummary>> &Summaries =
      bodyCache<CSummaries>(Context).Of;
  CRoot Root;
  if (const auto *Argument = dyn_cast<CXXDefaultArgExpr>(Use)) {
    Root.Kind = ERootKind::DefaultArgument;
    Root.Parameter = Argument->getParam();
    Root.Default = Argument->getExpr();
  } else if (const auto *Initializer = dyn_cast<CXXDefaultInitExpr>(Use)) {
    Root.Kind = ERootKind::DefaultInitializer;
    Root.Field = Initializer->getField();
    Root.Default = Initializer->getExpr();
  }
  if (const auto It = Summaries.find(Root.Default); It != Summaries.end())
    return *It->second;
  // The map grows while the default is lowered (the defaults it uses): the
  // summary is held by its pointer, not by the map's slot.
  CDefaultSummary &Summary =
      *(Summaries[Root.Default] = std::make_unique<CDefaultSummary>());
  CLoweringStats Stats;
  const std::unique_ptr<CFunctionIR> IR =
      Root.Default ? lowerRoot(Root, Context, Stats) : nullptr;
  if (!IR) {
    // Of a default that can't be lowered, all that can be said.
    Summary.bThrows = true;
    return Summary;
  }
  const CMakingOrder Making(*IR);
  llvm::DenseSet<const void *> Seen;
  // It throws to its use only when its root reaches its unwind exit (not
  // when what throws in it terminates or is caught in it).
  for (const CBlock &Block : IR->Blocks)
    for (const CEdge &Edge : Block.Successors)
      Summary.bThrows |= Edge.Block == IR->UnwindExit && IR->UnwindExit;
  for (const CBlock &Block : IR->Blocks)
    for (const CInstruction &Made : Block.Instructions) {
      if (Made.Op != EOp::Decl || Made.Kind != 3 ||
          Made.Target.Kind != EOperand::Place)
        continue;
      const CPlace &Place = IR->Places[Made.Target.Id];
      if (Place.Root != ERoot::Temporary || !Place.Path.empty() ||
          !Seen.insert(Place.anchorKey()).second)
        continue;
      Summary.Temporaries.push_back({dyn_cast_or_null<Expr>(Place.anchorStmt()),
                                     Place.Type,
                                     !Making.madeOnEveryWay(Made.Target.Id)});
    }
  return Summary;
}

COperand CLowering::applyDefault(unsigned Ctx, const Expr *Use,
                                 const Expr *Default, const Decl *Declared,
                                 COperand This) {
  // A context of its own for the use, whose temporaries are the default's
  // made at this use; the caller's CFG ends them.
  const unsigned Used = context(isa<CXXDefaultInitExpr>(Use)
                                    ? EContext::DefaultInitializer
                                    : EContext::DefaultArgument,
                                Use, Ctx);
  Contexts[Used].Top = Default;
  COperand ResultObject;
  if (initializesObject(Use))
    ResultObject = resultObjectOf(Ctx, Use);
  const bool Places = Use->isGLValue();
  const unsigned Register = !ResultObject && !Use->getType()->isVoidType() &&
                                    isa<CXXDefaultArgExpr>(Use)
                                ? IR.registerOf(Use, Places)
                                : 0;
  CInstruction &Made = emit(EOp::Default, Used, Use);
  Made.Declaration = Declared;
  Made.Key = Default;
  Made.Result = Register;
  Made.Target = ResultObject;
  if (This)
    Made.Operands.push_back(This);
  // What it makes that the caller ends, and whether it can throw: from the
  // default's own root, the temporaries it hands to the use (its `decl
  // kept` ones, "if made" where not made on every way), never from a second
  // reading of its expression (N7).
  const CDefaultSummary &Summary = defaultSummary(Use, Context);
  if (Summary.bThrows)
    throwing(Used, Use);
  for (const auto &[Anchor, Type, bMaybe] : Summary.Temporaries) {
    const COperand Place = rootPlace(ERoot::Temporary, Anchor, Used);
    Temporaries[Anchor] = Place;
    TemporaryContexts[Anchor] = Used;
    // One a reference member binds in braces is extended by the variable
    // the braces initialize, which its use's rewritten initializer names
    // (L5, CWG1815); the others end with the use's full expression.
    const auto *Materialized = dyn_cast<MaterializeTemporaryExpr>(Anchor);
    const auto *Extending =
        Materialized
            ? dyn_cast_or_null<VarDecl>(Materialized->getExtendingDecl())
            : nullptr;
    makeTemporary(Used, Use, Place, Type,
                  Extending && !isa<ParmVarDecl>(Extending) ? Anchor : Use,
                  bMaybe);
  }
  if (ResultObject)
    return ResultObject.Kind == EOperand::Place
               ? COperand{EOperand::Object, ResultObject.Id}
               : ResultObject;
  if (Register)
    return {EOperand::Register, Register};
  return {};
}

bool CLowering::lowerCoroutine(const FunctionDecl *Function,
                               const CoroutineBodyStmt *Body) {
  std::unique_ptr<CFG> Graph = graphOf(Function, Body->getBody(), true);
  if (!Graph)
    return false;
  index(0, Body);
  findRegistrations(Body);
  parameters(rootParameters(), 0);
  auto Part = [&](const Stmt *S) {
    if (!S)
      return;
    const unsigned Ctx = context(EContext::CoroutinePart, S, 0);
    splice(S, Ctx);
  };
  // The original by-value parameters end when the ramp returns.
  auto EndOriginals = [&] {
    for (const ParmVarDecl *Parameter : Function->parameters())
      if (!Parameter->getType()->isReferenceType())
        addEnd(0, nullptr, rootPlace(ERoot::Local, Parameter),
               destructorOf(Parameter->getType()), false);
    flushEnds();
  };
  // The prologue, in the language's order (LOWERING.md §5.1).
  Part(Body->getAllocate());
  // An allocation that gives null: the ramp returns
  // get_return_object_on_allocation_failure's result, nothing else runs.
  if (const Stmt *Failure = Body->getReturnStmtOnAllocFailure()) {
    const unsigned Allocated = IR.block();
    const unsigned Failed = IR.block();
    endWith({{Allocated, EEdge::Normal}, {Failed, EEdge::Normal}});
    Current = Failed;
    Part(Failure);
    EndOriginals();
    jump(IR.Exit);
    Current = Allocated;
  }
  // Each copy is of the next parameter of its name, in order (the elements
  // of a pack share one).
  llvm::DenseSet<const ParmVarDecl *> Copied;
  for (const Stmt *Move : Body->getParamMoves()) {
    if (const auto *Declaration = dyn_cast<DeclStmt>(Move))
      for (const Decl *Declared : Declaration->decls())
        if (const auto *Copy = dyn_cast<VarDecl>(Declared)) {
          FrameVariables.insert(Copy);
          for (const ParmVarDecl *Parameter : Function->parameters())
            if (Parameter->getName() == Copy->getName() &&
                Copied.insert(Parameter).second) {
              Copies[Parameter] = Copy;
              break;
            }
        }
    Part(Move);
  }
  Part(Body->getPromiseDeclStmt());
  // The frame's objects, which its end ends, not a chain.
  if (const auto *Promise =
          dyn_cast_or_null<DeclStmt>(Body->getPromiseDeclStmt()))
    for (const Decl *Declared : Promise->decls())
      if (const auto *Variable = dyn_cast<VarDecl>(Declared))
        FrameVariables.insert(Variable);
  // get_return_object, in the result declaration when there is one, else in
  // the return to the caller, which gives it.
  Part(Body->getResultDecl());
  Part(Body->getReturnStmt());
  // The ramp has returned: the result declaration ends, and so do the
  // original by-value parameters, whose copies the frame has (LOWERING.md
  // §5.1).
  if (const auto *Result = dyn_cast_or_null<DeclStmt>(Body->getResultDecl()))
    for (const Decl *Declared : Result->decls())
      if (const auto *Variable = dyn_cast<VarDecl>(Declared))
        addEnd(0, Result, rootPlace(ERoot::Local, Variable),
               destructorOf(Variable->getType()), false);
  EndOriginals();
  Part(Body->getInitSuspendStmt());
  // The body, its names of parameters those of their copies; what falls
  // off its end runs the fall-through handler, a `co_return` goes to the
  // final suspension, an exception to `unhandled_exception`.
  Teardown = IR.block();
  FinalSuspend = IR.block();
  Unhandled = IR.block();
  const unsigned FallThrough = IR.block();
  BodyContext = context(EContext::Root, Body->getBody(), 0);
  Contexts[BodyContext].bParameterCopies = true;
  Contexts[BodyContext].Indexes = Contexts[0].Indexes;
  lowerGraph(*Graph, BodyContext, FallThrough, FinalSuspend);
  // Falling off the end runs `return_void` in the body: an exception from it
  // goes to `unhandled_exception` too.
  Current = FallThrough;
  if (const Stmt *Handler = Body->getFallthroughHandler()) {
    const unsigned Ctx =
        context(EContext::CoroutinePart, Handler, BodyContext);
    splice(Handler, Ctx);
  }
  jump(FinalSuspend);
  Current = Unhandled;
  Part(Body->getExceptionHandler());
  jump(FinalSuspend);
  Current = FinalSuspend;
  Part(Body->getFinalSuspendStmt());
  jump(Teardown);
  // The frame's end: the promise, the copies, the deallocation.
  if (const auto *Promise = dyn_cast_or_null<DeclStmt>(Body->getPromiseDeclStmt()))
    for (const Decl *Declared : Promise->decls())
      if (const auto *Variable = dyn_cast<VarDecl>(Declared))
        addEnd(0, Promise, rootPlace(ERoot::Local, Variable),
               destructorOf(Variable->getType()), false);
  for (const Stmt *Move : Body->getParamMoves())
    if (const auto *Declaration = dyn_cast<DeclStmt>(Move))
      for (const Decl *Declared : Declaration->decls())
        if (const auto *Variable = dyn_cast<VarDecl>(Declared))
          addEnd(0, Move, rootPlace(ERoot::Local, Variable),
                 destructorOf(Variable->getType()), false);
  flushEnds();
  Part(Body->getDeallocate());
  jump(IR.Exit);
  // The frame's objects are the frame's: what leaves the coroutine with an
  // exception after the ramp leaves them (LOWERING.md §5.1).
  for (CBlock &Block : IR.Blocks)
    for (CInstruction &Made : Block.Instructions)
      if (Made.Op == EOp::Decl && Made.Target.Kind == EOperand::Place &&
          IR.Places[Made.Target.Id].Root == ERoot::Local &&
          IR.Places[Made.Target.Id].Path.empty() &&
          FrameVariables.contains(
              dyn_cast_or_null<VarDecl>(IR.Places[Made.Target.Id].anchorDecl())))
        Made.Kind = 2;
  return true;
}

bool CLowering::lowerInitializer(const VarDecl *Variable) {
  const Expr *Init = Variable->getInit();
  // A `constexpr` variable: its value, nothing of the initializer runs.
  if (const APValue *Value = constantInitializer(Variable)) {
    if (Stats.Exclusions)
      Stats.Exclusions->add("lowering", EExclusion::ConstantInitializer,
                            Variable->getLocation());
    constantValue(0, Init, *Value, Variable->getType(), slotOf(0, Variable));
    jump(IR.Exit);
    return true;
  }
  std::unique_ptr<CFG> Graph = graphOf(Variable, Init, true);
  if (!Graph)
    return false;
  index(0, Init);
  const unsigned End = IR.block();
  lowerGraph(*Graph, 0, End);
  // The value, at the end of the initializer, in the variable; then the full
  // expression's temporaries end (initializerEnds).
  Current = End;
  storeInto(0, Init, slotOf(0, Variable), Init, valueOf(0, Init));
  endFullExpression(0, Init, true);
  jump(IR.Exit);
  return true;
}

void CLowering::chains() {
  // The objects alive at the start of each block: a may-analysis over the
  // blocks, an object alive from its `decl` to its `scopeend`, `expire` or,
  // of a temporary, its `dtor` (LOWERING.md §5.2). An exception carries to
  // a `try`'s dispatch the objects made outside that `try`.
  const unsigned nObjects = Objects.size();
  const unsigned nBlocks = IR.Blocks.size();
  std::vector<llvm::BitVector> In(nBlocks, llvm::BitVector(nObjects));
  auto Apply = [&](const CInstruction &Instruction, llvm::BitVector &Alive) {
    if (Instruction.Op == EOp::Ends) {
      for (const CEnd &End : Instruction.Ends)
        if (End.Object.Kind == EOperand::Place)
          if (const unsigned Object =
                  objectOf(Instruction.Context, End.Object.Id);
              Object != ~0u)
            Alive.reset(Object);
      return;
    }
    // An explicit destructor call (`endlife`) is the program's: the
    // language still ends the object where its lifetime ends (N11).
    if (Instruction.Target.Kind != EOperand::Place ||
        (Instruction.Op != EOp::Decl && Instruction.Op != EOp::InitDone))
      return;
    if (const unsigned Object =
            objectOf(Instruction.Context, Instruction.Target.Id);
        Object != ~0u)
      Alive.set(Object);
  };
  // What the site of \p Index carries where it goes: the objects alive
  // before its instruction (of \p States, the may or the must states).
  auto AliveAt = [&](const CChainSite &Site,
                     const std::vector<llvm::BitVector> &States) {
    llvm::BitVector Alive = States[Site.Block];
    const auto &Instructions = IR.Blocks[Site.Block].Instructions;
    for (int iInstruction = 0;
         iInstruction < Site.Instruction &&
         iInstruction < static_cast<int>(Instructions.size());
         ++iInstruction)
      Apply(Instructions[iInstruction], Alive);
    return Alive;
  };
  // Whether the object \p Object ends on the way of \p Site.
  // The dispatch of the copy of the `try` \p Site goes to (routeOf found
  // it).
  auto DispatchOf = [&](const CChainSite &Site) {
    return Dispatches.lookup({Site.TryInstance, Site.Try});
  };
  auto Ends = [&](const CChainSite &Site, unsigned Object) {
    const CObjectInfo &Info = Objects[Object];
    if (!Info.bChain)
      return false;
    if (!Site.bDestroy && Site.Try)
      return llvm::is_contained(Info.Tries, Site.Try);
    // Destroyed while suspended, or out of the body to
    // `unhandled_exception`: everything but the frame's, which its end ends.
    if (Coroutine && (Site.bDestroy || goesToUnhandled(Site))) {
      const CPlace &Place = IR.Places[Info.Place];
      return !(
          Place.Root == ERoot::Local && Place.Path.empty() &&
          FrameVariables.contains(dyn_cast_or_null<VarDecl>(Place.anchorDecl())));
    }
    return true;
  };
  // From the entry, the blocks reached, then those whose start changed
  // (what a block the entry doesn't reach makes is alive nowhere).
  // The landings, which are filled after this, go on to the handlers (the
  // dispatches, which the sites carry to), a coroutine's
  // `unhandled_exception` and its teardown: those start as reached too.
  llvm::SmallVector<unsigned, 32> Work{IR.Entry};
  llvm::BitVector Queued(nBlocks);
  llvm::BitVector Seen(nBlocks);
  Queued.set(IR.Entry);
  Seen.set(IR.Entry);
  for (const unsigned Start : {Unhandled, Teardown})
    if (Start && Start < nBlocks && !Seen.test(Start)) {
      Seen.set(Start);
      Queued.set(Start);
      Work.push_back(Start);
    }
  auto Flow = [&](unsigned To, const llvm::BitVector &Alive) {
    llvm::BitVector Joined = In[To];
    Joined |= Alive;
    if (Joined != In[To] || !Seen.test(To)) {
      Seen.set(To);
      In[To] = std::move(Joined);
      if (!Queued.test(To)) {
        Queued.set(To);
        Work.push_back(To);
      }
    }
  };
  while (!Work.empty()) {
    const unsigned At = Work.pop_back_val();
    Queued.reset(At);
    llvm::BitVector Alive = In[At];
    for (const CInstruction &Instruction : IR.Blocks[At].Instructions)
      Apply(Instruction, Alive);
    for (const CEdge &Edge : IR.Blocks[At].Successors)
      if (Edge.Kind == EEdge::Normal)
        Flow(Edge.Block, Alive);
    for (const unsigned iSite : SitesOf.lookup(At)) {
      const CChainSite &Site = Sites[iSite];
      if (!Site.Try)
        continue;
      llvm::BitVector Carried = AliveAt(Site, In);
      for (unsigned Object : Carried.set_bits())
        if (Ends(Site, Object))
          Carried.reset(Object);
      Flow(DispatchOf(Site), Carried);
    }
  }
  // The objects alive on every path, the same way: what a chain ends of
  // the others, it ends "if made" (LOWERING.md §5.11).
  std::vector<llvm::BitVector> Must(nBlocks, llvm::BitVector(nObjects, true));
  llvm::BitVector Reached(nBlocks);
  Must[IR.Entry].reset();
  Reached.set(IR.Entry);
  Work.clear();
  Queued.reset();
  Work.push_back(IR.Entry);
  Queued.set(IR.Entry);
  auto FlowMust = [&](unsigned To, const llvm::BitVector &Alive) {
    llvm::BitVector Joined = Must[To];
    if (Reached.test(To))
      Joined &= Alive;
    else
      Joined = Alive;
    if (!Reached.test(To) || Joined != Must[To]) {
      Reached.set(To);
      Must[To] = std::move(Joined);
      if (!Queued.test(To)) {
        Queued.set(To);
        Work.push_back(To);
      }
    }
  };
  while (!Work.empty()) {
    const unsigned At = Work.pop_back_val();
    Queued.reset(At);
    llvm::BitVector Alive = Must[At];
    for (const CInstruction &Instruction : IR.Blocks[At].Instructions)
      Apply(Instruction, Alive);
    for (const CEdge &Edge : IR.Blocks[At].Successors)
      if (Edge.Kind == EEdge::Normal)
        FlowMust(Edge.Block, Alive);
    for (const unsigned iSite : SitesOf.lookup(At)) {
      const CChainSite &Site = Sites[iSite];
      if (!Site.Try)
        continue;
      llvm::BitVector Carried = AliveAt(Site, Must);
      for (unsigned Object : Carried.set_bits())
        if (Ends(Site, Object))
          Carried.reset(Object);
      FlowMust(DispatchOf(Site), Carried);
    }
  }
  // The frame's own places that hold an object, locals and temporaries, in the
  // order an `unwound` names them in, by their text; and of each object its
  // place there, ~0u of none. Once, for the first: every way out of a function
  // names all that are alive there.
  std::vector<unsigned> Unwinds;
  std::vector<unsigned> UnwindOf;
  auto IndexUnwinds = [&] {
    UnwindOf.assign(nObjects, ~0u);
    std::vector<std::pair<std::string, unsigned>> Texts;
    llvm::DenseMap<unsigned, unsigned> At;
    for (const CObjectInfo &Info : Objects) {
      const CPlace &Place = IR.Places[Info.Place];
      if (Place.Path.empty() &&
          (Place.Root == ERoot::Local || Place.Root == ERoot::Temporary) &&
          At.try_emplace(Info.Place, 0u).second)
        Texts.push_back({placeText(IR, Info.Place), Info.Place});
    }
    llvm::sort(Texts);
    for (const auto &Each : Texts) {
      At[Each.second] = Unwinds.size();
      Unwinds.push_back(Each.second);
    }
    for (unsigned Object = 0; Object < nObjects; ++Object)
      if (const auto Found = At.find(Objects[Object].Place); Found != At.end())
        UnwindOf[Object] = Found->second;
  };
  // Each landing (LOWERING.md §5.6): of an exception's way, ONE `unwound`
  // of the frame places whose scopes the way leaves, which hold no object
  // any more; no destructor, deallocation or cleanup is stated there. Of a
  // destruction while suspended (a normal way), ONE `ends` of what may be
  // alive, "if made" unless alive on every way. Then on to where it goes.
  for (const CChainSite &Site : Sites) {
    const llvm::BitVector Alive = AliveAt(Site, In);
    // Where it goes: the handlers of its `try`; out of a coroutine's body,
    // `unhandled_exception`; else out of the function; destroyed while
    // suspended, the frame's end.
    unsigned Target = IR.UnwindExit;
    if (Site.bTerminates) {
      if (!IR.Terminate) {
        IR.Terminate = IR.block();
        const unsigned Saved = Current;
        Current = IR.Terminate;
        endWith({}, ETerminator::Terminate);
        Current = Saved;
      }
      const unsigned Saved = Current;
      Current = Site.Landing;
      endWith({{IR.Terminate, EEdge::Normal}});
      Current = Saved;
      continue;
    }
    if (Site.bDestroy)
      // (Of a coroutine closure lowered into a body that is none, which nothing
      // of that body survives.)
      Target = Teardown ? Teardown : IR.UnwindExit;
    else if (Site.Try)
      Target = DispatchOf(Site);
    else if (goesToUnhandled(Site))
      Target = Unhandled;
    const unsigned Saved = Current;
    Current = Site.Landing;
    if (Site.bDestroy) {
      const llvm::BitVector Sure = Reached.test(Site.Block)
                                       ? AliveAt(Site, Must)
                                       : llvm::BitVector(nObjects);
      for (unsigned Object : Alive.set_bits())
        if (Ends(Site, Object))
          addEnd(Site.Context, Site.Source,
                 {EOperand::Place, Objects[Object].Place},
                 destructorOf(Objects[Object].Type), !Sure.test(Object));
      flushEnds(/*bEdges=*/false, /*Kind=*/1);
    } else {
      // The frame's own places: locals and temporaries. (The objects of two
      // copies of a local's code are of one place.)
      if (UnwindOf.empty() && nObjects)
        IndexUnwinds();
      llvm::BitVector Unwound(Unwinds.size());
      for (unsigned Object : Alive.set_bits())
        if (UnwindOf[Object] != ~0u && Ends(Site, Object))
          Unwound.set(UnwindOf[Object]);
      if (Unwound.any()) {
        CInstruction &Made = emit(EOp::Unwound, Site.Context, Site.Source);
        Made.Operands.reserve(Unwound.count());
        for (const unsigned Each : Unwound.set_bits())
          Made.Operands.push_back({EOperand::Place, Unwinds[Each]});
      }
    }
    endWith({{Target, EEdge::Normal}});
    Current = Saved;
  }
}

bool CLowering::run() {
  // The declarations the root is made of, for the parents of shared nodes.
  const llvm::DenseSet<const Decl *> *Outer = RootDecls;
  RootDecls = &OwnDecls;
  const llvm::scope_exit Restore([&] { RootDecls = Outer; });
  if (Root.Function)
    OwnDecls.insert(Root.Function);
  if (Root.Variable)
    OwnDecls.insert(Root.Variable);
  if (Root.Parameter)
    OwnDecls.insert(Root.Parameter);
  if (Root.Field)
    OwnDecls.insert(Root.Field);
  if (Root.Block)
    OwnDecls.insert(Root.Block->getBlockDecl());
  if (Root.Method)
    OwnDecls.insert(Root.Method);
  Contexts.clear();
  IR.Contexts.clear();
  context(EContext::Root, nullptr, 0);
  IR.Entry = IR.block();
  IR.Exit = IR.block();
  IR.UnwindExit = IR.block();
  Current = IR.Entry;
  bool Built = false;
  switch (Root.Kind) {
  case ERootKind::Function:
  case ERootKind::Lambda:
    Function = Root.Function;
    IR.Owner = Function;
    if (!Function || !Function->getBody())
      return false;
    IR.Result = Function->getReturnType();
    initializerEnds();
    if (const auto *Method = dyn_cast<CXXMethodDecl>(Function);
        Method &&
        (Method->isInstance() || Method->isExplicitObjectMemberFunction()))
      Contexts[0].This = {EOperand::Address,
                          IR.place(rootOnly(ERoot::This))};
    if (const auto *Body = dyn_cast<CoroutineBodyStmt>(Function->getBody())) {
      Coroutine = Body;
      Built = lowerCoroutine(Function, Body);
    } else
      Built = lowerFunction(Function, Function->getBody());
    break;
  case ERootKind::VariableInitializer:
    IR.Owner = Root.Variable;
    if (!Root.Variable || !Root.Variable->getInit())
      return false;
    initializerEnds();
    Built = lowerInitializer(Root.Variable);
    break;
  case ERootKind::DefaultArgument:
  case ERootKind::DefaultInitializer:
    IR.Owner = Root.Field ? static_cast<const Decl *>(Root.Field)
                          : static_cast<const Decl *>(Root.Parameter);
    if (!Root.Default)
      return false;
    if (!Root.Field && Root.Parameter)
      IR.Result = Root.Parameter->getType();
    Built = lowerDefault();
    break;
  case ERootKind::Block:
    // The block object is the closure, `This`; its captures its fields, by
    // reference `Captured` (LOWERING.md §6).
    if (!Root.Block || !Root.Block->getBody())
      return false;
    IR.Owner = Root.Block->getBlockDecl();
    IR.Result = Root.Block->getFunctionType()->getReturnType();
    Contexts[0].This = {EOperand::Address,
                        IR.place(rootOnly(ERoot::This))};
    Built = lowerBody(IR.Owner, Root.Block->getBody(), rootParameters());
    break;
  case ERootKind::ObjCMethod:
    if (!Root.Method || !Root.Method->getBody())
      return false;
    IR.Owner = Root.Method;
    IR.Result = Root.Method->getReturnType();
    Built = lowerBody(Root.Method, Root.Method->getBody(), rootParameters());
    break;
  }
  if (!Built)
    return false;
  exits(rootParameters());
  chains();
  if (!Decided && !Registrations.empty())
    decideRegistrations();
  foldReferences();
  devirtualize();
  markCastsAway();
  markDiscards();
  // The question of the solve's need (CNeedQuestion), of the final lowering
  // (not the first of a coroutine with resume registrations, lowered again):
  // what it reads is final here; the passes below only order the blocks
  // (canonical keeps the blocks keptBlocks gives), mark calls and views,
  // and name locals for the dump.
  if (Need && (Decided || Registrations.empty())) {
    Need->Answer = Need->Needed(IR, keptBlocks());
    if (!*Need->Answer && Need->bSkipUnneeded)
      return !bGraphFailed;
  }
  markReturnsTwice();
  canonical();
  IR.markAmbiguousLocals();
  markConstViews();
  if (Stats.bFixedFacts)
    markDefaultMembers();
  if (Stats.bFixedFacts)
    markFixedFacts();
  return !bGraphFailed;
}



void CLowering::markFixedFacts() {
  // A local reference with a slot and a pointer local, followed as the
  // peeling follows them to their initializer (CONTRACTS.md §2.2 A5, design
  // (b)): asked of the declaration, ONE condition with the trace.
  for (unsigned Id = 0; Id < IR.Places.size(); ++Id) {
    const CPlace &Each = IR.Places[Id];
    if (Each.Root != ERoot::Local || !Each.Path.empty())
      continue;
    const auto *Local =
        dyn_cast_or_null<VarDecl>(Each.anchorDecl());
    if (Local && !isa<ParmVarDecl>(Local) &&
        (Local->getType()->isReferenceType() ||
         Local->getType()->isPointerType()) &&
        castAwayConstPeelsLocal(Local, constFacts(), Context))
      IR.PeeledLocals.insert(Id);
  }
  // (Of a closure lowered where it runs, a pointer parameter given a value once
  // that is only read: a local made with that.)
  llvm::DenseMap<unsigned, std::pair<unsigned, bool>> GivenOnce;
  for (unsigned Id = 0; Id < IR.Places.size(); ++Id) {
    const CPlace &Each = IR.Places[Id];
    if (Each.Root == ERoot::Local && Each.Path.empty() && Each.Context &&
        Contexts[Each.Context].Run &&
        !IR.Unbound.contains(
            dyn_cast_or_null<CXXMethodDecl>(Contexts[Each.Context].Operator)) &&
        isa_and_nonnull<ParmVarDecl>(Each.anchorDecl()) &&
        cast<ParmVarDecl>(Each.anchorDecl())->getType()->isPointerType())
      GivenOnce[Id] = {0, false};
  }
  if (!GivenOnce.empty()) {
    auto Taken = [&](const COperand &Operand) {
      if (Operand.Kind == EOperand::Place ||
          Operand.Kind == EOperand::Address || Operand.Kind == EOperand::Object)
        if (const auto It = GivenOnce.find(Operand.Id); It != GivenOnce.end())
          It->second.second = true;
    };
    for (const CBlock &Block : IR.Blocks)
      for (const CInstruction &Made : Block.Instructions) {
        for (const COperand &Operand : Made.Operands)
          if (Made.Op != EOp::Unwound)
            Taken(Operand);
        Taken(Made.Callee);
        if (Made.Op == EOp::Store && Made.Target.Kind == EOperand::Place &&
            static_cast<EStore>(Made.Kind) == EStore::Init) {
          if (const auto It = GivenOnce.find(Made.Target.Id);
              It != GivenOnce.end())
            ++It->second.first;
        } else if (Made.Op != EOp::Load && Made.Op != EOp::Decl)
          Taken(Made.Target);
      }
    for (const auto &[Id, How] : GivenOnce)
      if (How.first == 1 && !How.second)
        IR.PeeledLocals.insert(Id);
  }
  for (CBlock &Block : IR.Blocks)
    for (CInstruction &Made : Block.Instructions) {
      if ((Made.Op != EOp::Call && Made.Op != EOp::Construct) ||
          !isa_and_nonnull<Expr>(Made.Source))
        continue;
      const auto *Written = cast<Expr>(Made.Source);
      if (Made.Op == EOp::Call)
        Made.ConstTwins = fixedConstTwins(Written, Context);
      // Each changed object as the operand it was lowered from.
      for (const auto &[Object, Fields] :
           holderChangedMembers(Written, Context))
        for (unsigned k = 0; k < Made.OperandSources.size(); ++k)
          if (const auto *Source =
                  dyn_cast_or_null<Expr>(Made.OperandSources[k]);
              Source && Source->IgnoreParenImpCasts() ==
                            Object->IgnoreParenImpCasts()) {
            for (const FieldDecl *Field : Fields)
              Made.HolderChanged.push_back({k, Field});
            break;
          }
    }
}

void CLowering::markDefaultMembers() {
  // The default member initializers a constructor runs: each expression of
  // one, and the initialization from it, by the member.
  llvm::DenseMap<const Stmt *, const FieldDecl *> DefaultOf;
  if (const auto *Constructor =
          dyn_cast_or_null<CXXConstructorDecl>(Root.Function))
    for (const CXXCtorInitializer *Initializer : Constructor->inits()) {
      const auto *Default =
          dyn_cast_or_null<CXXDefaultInitExpr>(Initializer->getInit());
      if (!Default || !Default->getExpr())
        continue;
      DefaultOf[Default] = Default->getField();
      llvm::SmallVector<const Stmt *, 16> Work{Default->getExpr()};
      while (!Work.empty()) {
        const Stmt *S = Work.pop_back_val();
        if (!S || !DefaultOf.try_emplace(S, Default->getField()).second)
          continue;
        for (const Stmt *Child : childrenOnce(S))
          Work.push_back(Child);
      }
    }
  if (DefaultOf.empty())
    return;
  for (CBlock &Block : IR.Blocks)
    for (CInstruction &Made : Block.Instructions)
      if (const auto Found =
              DefaultOf.find(static_cast<const Stmt *>(Made.Source));
          Found != DefaultOf.end())
        Made.DefaultMember = Found->second;
}

void CLowering::markConstViews() {
  // Of each place operand naming an annotated declaration: whether every
  // expression naming it in what the instruction lowers (the operand's own
  // expression where the IR keeps it) forms a const view. A local reference
  // folded into the declaration's place is named by its binding. None found:
  // not const.
  COldFormation Old(Context, Root.Function
                                 ? static_cast<const Decl *>(Root.Function)
                             : Root.Block ? Root.Block->getBlockDecl()
                                          : nullptr);
  llvm::DenseMap<const Expr *, bool> Verdicts;
  // 0: no naming found; 1: all const; -1: one isn't.
  std::function<int(const Stmt *, const ValueDecl *, int)> Search =
      [&](const Stmt *S, const ValueDecl *Declared, int Depth) -> int {
    if (!S || Depth > 8)
      return 0;
    int Found = 0;
    // Each node once: a node can be a child of several (an awaited operand
    // is the operand, and inside the awaiter, of a `co_await`).
    llvm::SmallVector<const Stmt *, 16> Work{S};
    llvm::DenseSet<const Stmt *> Seen;
    while (!Work.empty()) {
      const Stmt *At = Work.pop_back_val();
      if (!At || !Seen.insert(At).second)
        continue;
      const ValueDecl *Named = nullptr;
      if (const auto *Ref = dyn_cast<DeclRefExpr>(At))
        Named = Ref->getDecl();
      else if (const auto *Member = dyn_cast<MemberExpr>(At))
        Named = Member->getMemberDecl();
      // A structured binding names the member its binding designates.
      if (const auto *Binding = dyn_cast_or_null<BindingDecl>(Named))
        if (const auto *Bound = dyn_cast_or_null<MemberExpr>(
                Binding->getBinding() ? Binding->getBinding()->IgnoreImplicit()
                                      : nullptr))
          Named = Bound->getMemberDecl();
      if (Named && Named->getCanonicalDecl() == Declared->getCanonicalDecl()) {
        const auto *E = cast<Expr>(At);
        auto [It, bNew] = Verdicts.try_emplace(E, false);
        if (bNew)
          It->second = Old.isConst(E, Declared);
        if (!It->second)
          return -1;
        Found = 1;
      } else if (const auto *Variable = dyn_cast_or_null<VarDecl>(Named);
                 Variable && Variable->getType()->isReferenceType() &&
                 Variable->isLocalVarDecl() && Variable->getInit()) {
        // A local reference bound to it: its view was formed, and judged,
        // where the reference is bound (IR.Bindings).
        if (Search(Variable->getInit(), Declared, Depth + 1) != 0)
          Found = 1;
      }
      if (isa<BlockExpr>(At))
        continue;
      for (const Stmt *Child : childrenOnce(At))
        Work.push_back(Child);
    }
    return Found;
  };
  auto Const = [&](const COperand &Operand, const Stmt *Scope) {
    if (Operand.Kind != EOperand::Place && Operand.Kind != EOperand::Address &&
        Operand.Kind != EOperand::Object)
      return false;
    // (A coroutine's parameter is named in its body; its place is the
    // frame's copy of it.)
    const auto *Declared = dyn_cast_or_null<ValueDecl>(
        declaredAs(declarationNamed(IR.Places[Operand.Id])));
    return annotatedDeclaration(Declared) && Search(Scope, Declared, 0) > 0;
  };
  // Whether operand k of a direct call or a construct is a local variable
  // lent for the call alone (CInstruction::LentOperands): the condition for
  // a local bound to a parameter (`keptBeyondCall`), with the constness of
  // the view decided as ConstViews decides it. With bLentByDeclaration
  // (malterlib-actor-phase's KeptConstParameters), by the callee's
  // DECLARATION alone, whether a body of it (or of an override a call that
  // dispatches can run) is in the translation unit or not (Assignment 91
  // item 3, design B): a reference parameter not declared DMibKeepsArgument
  // keeps nothing (the axiom of RULES §0, then checked in the callee's own
  // body: ESite::ConstParameterKept; an override must be declared as what it
  // overrides; a const taken away there is malterlib-cast-away-const's).
  // Without it, no function the call can run has a body here: the callee,
  // and of a call that dispatches, every override of it the object can be
  // of.
  auto Lent = [&](const CInstruction &Made, unsigned k) {
    const COperand &Given = Made.Operands[k];
    if ((Made.Op != EOp::Call && Made.Op != EOp::Construct) ||
        (Made.Op == EOp::Call &&
         callNotNamed(static_cast<ECall>(Made.Kind))) ||
        Given.Kind != EOperand::Address || Given.Id >= IR.Places.size() ||
        IR.Places[Given.Id].Root != ERoot::Local ||
        ((Made.CastsAwayOperands >> k) & 1))
      return false;
    const auto *Callee = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
    const auto *Variable =
        dyn_cast_or_null<VarDecl>(declarationNamed(IR.Places[Given.Id]));
    if (!Callee || !Variable || !Variable->hasLocalStorage() ||
        Variable->getType()->isReferenceType() ||
        (!Stats.bLentByDeclaration &&
         !runsNoBodyHere(Made.Source, Callee, /*bDispatches=*/false)))
      return false;
    // The parameter it is bound to: of a member function with an implicit
    // object, operand 0 is the object.
    const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
    const unsigned Offset = Made.Op == EOp::Call && Method &&
                                    Method->isImplicitObjectMemberFunction()
                                ? 1
                                : 0;
    if (k < Offset || k - Offset >= Callee->getNumParams() ||
        !Callee->getParamDecl(k - Offset)->getType()->isReferenceType() ||
        (Stats.bLentByDeclaration ? keepsArgumentItself(Callee, k - Offset)
                                  : keepsArgument(Callee, k - Offset)))
      return false;
    const auto *Declared =
        dyn_cast<ValueDecl>(declaredAs(static_cast<const Decl *>(Variable)));
    if (!Declared ||
        Search(k < Made.OperandSources.size() && Made.OperandSources[k]
                   ? Made.OperandSources[k]
                   : Made.Source,
               Declared, 0) <= 0)
      return false;
    if (Stats.bLentByDeclaration || Made.Op != EOp::Call ||
        static_cast<ECall>(Made.Kind) != ECall::Virtual)
      return true;
    // (A call that dispatches runs the override of the class the object is.)
    return runsNoBodyHere(Made.Source, Callee, /*bDispatches=*/true);
  };
  for (CBlock &Block : IR.Blocks)
    for (CInstruction &Made : Block.Instructions) {
      for (unsigned k = 0; k < Made.Operands.size() && k < DiscardedResultBit;
           ++k)
        if (Lent(Made, k))
          Made.LentOperands |= 1u << k;
      // (Of an operand in CastsAwayOperands the bit is the formation's all
      // the same: the leaving row doesn't read it there, and the object of a
      // const member function declared so called on an annotated collection
      // is judged by the collection's sinks when its formation is const.)
      for (unsigned k = 0; k < Made.Operands.size() && k < DiscardedResultBit;
           ++k)
        if (Const(Made.Operands[k], k < Made.OperandSources.size() &&
                                        Made.OperandSources[k]
                                    ? Made.OperandSources[k]
                                    : Made.Source))
          Made.ConstViews |= 1u << k;
      if (Const(Made.Target, Made.Source))
        Made.ConstViews |= 1u << ConstTargetBit;
      if (Made.Op == EOp::Field)
        if (const auto *Member = dyn_cast_or_null<ValueDecl>(Made.Declaration);
            annotatedDeclaration(Member)) {
          // Lowered from a structured binding's expression, per use: the use
          // names the member.
          const Stmt *Scope = Made.Source;
          for (unsigned At = Made.Context, Steps = 0;
               At < Contexts.size() && Steps < 64; ++Steps) {
            if (Contexts[At].Kind == EContext::Binding) {
              Scope = Contexts[At].Anchor;
              break;
            }
            if (At == Contexts[At].Parent)
              break;
            At = Contexts[At].Parent;
          }
          if (Search(Scope, Member, 0) > 0)
            Made.ConstViews |= 1u << ConstSelfBit;
        }
      // A call giving a reference to a pointer: the view of the slot it may
      // give is formed where the call is (the rules decide whether it gives
      // one).
      if (Made.Op == EOp::Call)
        if (const auto *Call = dyn_cast_or_null<CallExpr>(Made.Source);
            Call && Call->getCallReturnType(Context)->isLValueReferenceType() &&
            Call->getCallReturnType(Context)
                .getNonReferenceType()
                ->isPointerType() &&
            Old.isConstSlotResult(Call))
          Made.ConstViews |= 1u << ConstResultBit;
        else if (Call && Call->getCallReturnType(Context)
                             ->isLValueReferenceType() &&
                 Call->getCallReturnType(Context)
                     .getNonReferenceType()
                     ->isPointerType() &&
                 Old.discardedSlotResult(Call))
          Made.ConstViews |= 1u << DiscardedResultBit;
    }
  // The slot a call gives, given on (its address, through conversions that
  // keep it) to a parameter declared DMibCastsAwayConst or as the object of a
  // const member function declared so: formed without the const bit there
  // too (CastsAwayOperands, CONTRACTS.md §2.12 phase 2).
  llvm::DenseMap<unsigned, llvm::SmallVector<std::pair<CInstruction *, unsigned>,
                                             2>>
      Users;
  for (CBlock &Block : IR.Blocks)
    for (CInstruction &Made : Block.Instructions) {
      for (unsigned k = 0; k < Made.Operands.size(); ++k)
        if (Made.Operands[k].Kind == EOperand::Register)
          Users[Made.Operands[k].Id].push_back({&Made, k});
      if (Made.Target.Kind == EOperand::Register)
        Users[Made.Target.Id].push_back({&Made, ConstTargetBit});
    }
  auto GivenToCastsAway = [&](unsigned Register) {
    llvm::SmallVector<unsigned, 4> Work{Register};
    llvm::DenseSet<unsigned> Seen;
    while (!Work.empty()) {
      const unsigned At = Work.pop_back_val();
      if (!Seen.insert(At).second)
        continue;
      for (const auto &[User, k] : Users.lookup(At)) {
        if (k < 32 && ((User->CastsAwayOperands >> k) & 1))
          return true;
        const bool bKeeps =
            ((User->Op == EOp::Addr || User->Op == EOp::Deref) &&
             k == ConstTargetBit) ||
            User->Op == EOp::Move ||
            (User->Op == EOp::Pointer &&
             static_cast<EPointer>(User->Kind) != EPointer::ToInt &&
             static_cast<EPointer>(User->Kind) != EPointer::FromInt);
        if (bKeeps && User->Result)
          Work.push_back(User->Result);
      }
    }
    return false;
  };
  for (CBlock &Block : IR.Blocks)
    for (CInstruction &Made : Block.Instructions)
      if (Made.Op == EOp::Call && ((Made.ConstViews >> ConstResultBit) & 1) &&
          Made.Result && GivenToCastsAway(Made.Result))
        Made.ConstViews &= ~(1u << ConstResultBit);
  // A local reference declared DMibCastsAwayConst: its binding is a view
  // the const may be taken away from (as a parameter declared so).
  for (CDiscard &Binding : IR.Bindings)
    Binding.bConst = !castsAwayLocal(Binding.Declared) &&
                     Const(Binding.Value, Binding.Source);
}

void CLowering::markCastsAway() {
  // Facts of each instruction alone, which the later passes don't change.
  for (CBlock &Block : IR.Blocks)
    for (CInstruction &Made : Block.Instructions) {
      Made.CastsAwayOperands = castsAwayOperands(Made);
      traceCastsAwayOperands(Made);
    }
}

void CLowering::markDiscards() {
  // The views discarded by a cast to `void`, which the lowering leaves out
  // (consumed on the spot, CONTRACTS.md §2.5.0, 2026-12-03): found in the
  // function's own statements.
  COldFormation Old(Context, Root.Function
                                 ? static_cast<const Decl *>(Root.Function)
                             : Root.Block ? Root.Block->getBlockDecl()
                                          : nullptr);
  if (const auto *Function = dyn_cast_or_null<FunctionDecl>(Root.Function);
      Function && Function->getBody()) {
    llvm::SmallVector<const Stmt *, 32> Work{Function->getBody()};
    llvm::DenseSet<const Stmt *> Seen;
    while (!Work.empty()) {
      const Stmt *At = Work.pop_back_val();
      if (!At || isa<LambdaExpr, BlockExpr>(At) || !Seen.insert(At).second)
        continue;
      const ValueDecl *Named = nullptr;
      if (const auto *Ref = dyn_cast<DeclRefExpr>(At))
        Named = Ref->getDecl();
      else if (const auto *Member = dyn_cast<MemberExpr>(At))
        Named = Member->getMemberDecl();
      if (Named && annotatedDeclaration(Named) &&
          Old.discarded(cast<Expr>(At), Named))
        IR.Discards.push_back({{}, At, false, Named});
      for (const Stmt *Child : At->children())
        Work.push_back(Child);
    }
  }
}

llvm::BitVector CLowering::keptBlocks() const {
  // Those reached from the entry, and the exits. (Canonical first passes
  // over the blocks that only go on to one other, which leaves out only
  // blocks without instructions.)
  llvm::BitVector Kept(IR.Blocks.size());
  llvm::SmallVector<unsigned, 32> Work{IR.Entry};
  Kept.set(IR.Entry);
  while (!Work.empty()) {
    const unsigned Block = Work.pop_back_val();
    for (const CEdge &Edge : IR.Blocks[Block].Successors)
      if (!Kept.test(Edge.Block)) {
        Kept.set(Edge.Block);
        Work.push_back(Edge.Block);
      }
  }
  Kept.set(IR.Exit);
  Kept.set(IR.UnwindExit);
  return Kept;
}

void CLowering::devirtualize() {
  // `virtual` decided again on the places folding made static (a folded
  // local reference's object, review 6's #12): dynamicTypeKnown asked on
  // the place after folding.
  for (CBlock &Block : IR.Blocks)
    for (CInstruction &Made : Block.Instructions) {
      if (Made.Op != EOp::Call ||
          static_cast<ECall>(Made.Kind) != ECall::Virtual ||
          Made.Operands.empty())
        continue;
      const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Made.Declaration);
      if (!Method)
        continue;
      const Expr *Written = nullptr;
      if (const auto *MemberCall =
              dyn_cast_or_null<CXXMemberCallExpr>(Made.Source))
        Written = MemberCall->getImplicitObjectArgument();
      else if (const auto *Call = dyn_cast_or_null<CallExpr>(Made.Source);
               Call && Call->getNumArgs())
        Written = Call->getArg(0);
      else if (const auto *Delete =
                   dyn_cast_or_null<CXXDeleteExpr>(Made.Source))
        Written = Delete->getArgument();
      if (const CXXMethodDecl *Overrider = overriderIn(
              Method, dynamicTypeKnown(Method, Written, Made.Operands[0]))) {
        Made.Kind = static_cast<uint8_t>(ECall::Direct);
        Made.Declaration = Overrider;
      }
    }
}

void CLowering::markReturnsTwice() {
  // A call with no call expression of its own: marked, for diagnostics.
  for (CBlock &Block : IR.Blocks)
    for (CInstruction &Made : Block.Instructions)
      if (Made.Op == EOp::Call)
        Made.bImplicit = !isa_and_nonnull<CallExpr>(Made.Source);
  for (CBlock &Block : IR.Blocks)
    for (CInstruction &Made : Block.Instructions)
      if (Made.Op == EOp::Call &&
          !callNotNamed(static_cast<ECall>(Made.Kind)))
        Made.bReturnsTwice =
            returnsTwice(dyn_cast_or_null<FunctionDecl>(Made.Declaration));
}

void CLowering::foldReferences() {
  // A local reference (automatic storage) bound once, by its declaration, to
  // a static place P (`store bind Local(r) [&P]`, LOWERING.md §2): every load
  // of its slot is &P, every `deref` of that load is P; its slot, its `decl`
  // and its ends go. A reference bound to a folded one becomes bound to a
  // static place, and folds with it. Again, until none is left.
  for (bool bChanged = true; bChanged;) {
    bChanged = false;
    // Of each local reference: its binds, and whether anything but its
    // binds, `decl`, loads and ends names its slot.
    struct CSlot {
      unsigned nBinds = 0;
      COperand Bound;
      bool bOther = false;
    };
    llvm::DenseMap<unsigned, CSlot> Slots;
    auto IsSlot = [&](unsigned Id) {
      const CPlace &Place = IR.Places[Id];
      if (Place.Root != ERoot::Local || !Place.Path.empty())
        return false;
      const auto *Variable =
          dyn_cast_or_null<VarDecl>(Place.anchorDecl());
      // A reference that carries an annotation is never folded: its binding
      // is a sink (CONTRACTS.md §2.5.0, U6).
      return Variable && !isa<ParmVarDecl>(Variable) &&
             Variable->getType()->isReferenceType() &&
             Variable->hasLocalStorage() && !Variable->isInitCapture() &&
             llvm::none_of(Variable->specific_attrs<AnnotateAttr>(),
                           [](const AnnotateAttr *Annotation) {
                             return Annotation->getAnnotation().starts_with(
                                 "malterlib-");
                           });
    };
    auto Other = [&](const COperand &Operand) {
      if ((Operand.Kind == EOperand::Place ||
           Operand.Kind == EOperand::Address ||
           Operand.Kind == EOperand::Object) &&
          IsSlot(Operand.Id))
        Slots[Operand.Id].bOther = true;
    };
    for (const CBlock &Block : IR.Blocks)
      for (const CInstruction &Made : Block.Instructions) {
        const bool bSlotTarget =
            Made.Target.Kind == EOperand::Place && IsSlot(Made.Target.Id);
        if (bSlotTarget && Made.Op == EOp::Store &&
            static_cast<EStore>(Made.Kind) == EStore::Bind &&
            Made.Operands.size() == 1) {
          CSlot &Slot = Slots[Made.Target.Id];
          ++Slot.nBinds;
          Slot.Bound = Made.Operands[0];
        } else if (!(bSlotTarget &&
                     (Made.Op == EOp::Load || Made.Op == EOp::Decl)))
          Other(Made.Target);
        Other(Made.Callee);
        // An `unwound` lists it as a frame place, which folding removes.
        if (Made.Op != EOp::Unwound)
          for (const COperand &Operand : Made.Operands)
            Other(Operand);
      }
    // The slots that fold, each to its place.
    llvm::DenseMap<unsigned, unsigned> Folded;
    for (const auto &[Slot, Each] : Slots)
      if (Each.nBinds == 1 && !Each.bOther &&
          Each.Bound.Kind == EOperand::Address && Each.Bound.Id != Slot)
        Folded[Slot] = Each.Bound.Id;
    if (Folded.empty())
      break;
    bChanged = true;
    // What a register that is replaced leads to: the loads of a slot, by it;
    // the steps from a register, and the slots bound to it.
    llvm::DenseMap<unsigned, llvm::SmallVector<unsigned, 2>> LoadsOf;
    llvm::DenseMap<unsigned, llvm::SmallVector<const CInstruction *, 1>>
        StepsFrom;
    llvm::DenseMap<unsigned, llvm::SmallVector<unsigned, 1>> BoundTo;
    auto CanFold = [](const CSlot &Slot) {
      return Slot.nBinds == 1 && !Slot.bOther;
    };
    for (const auto &[Slot, Each] : Slots)
      if (CanFold(Each) && Each.Bound.Kind == EOperand::Register)
        BoundTo[Each.Bound.Id].push_back(Slot);
    for (const CBlock &Block : IR.Blocks)
      for (const CInstruction &Made : Block.Instructions) {
        if (!Made.Result)
          continue;
        if (Made.Op == EOp::Load && Made.Target.Kind == EOperand::Place) {
          if (const auto It = Slots.find(Made.Target.Id);
              It != Slots.end() && CanFold(It->second))
            LoadsOf[Made.Target.Id].push_back(Made.Result);
        } else if ((Made.Op == EOp::Deref || Made.Op == EOp::Addr) &&
                   Made.Target.Kind == EOperand::Register)
          StepsFrom[Made.Target.Id].push_back(&Made);
      }
    // The loads of a folded slot give &P, their `deref`s P. How many slots a
    // slot is folded after, each bound to the one before, is its depth: the
    // bindings are recorded by it.
    llvm::DenseMap<unsigned, COperand> Replaced;
    llvm::DenseMap<unsigned, unsigned> Depths;
    llvm::SmallVector<std::pair<unsigned, unsigned>, 16> Slotted;
    for (const auto &[Slot, To] : Folded)
      Slotted.push_back({Slot, 0});
    while (!Slotted.empty()) {
      const auto [Slot, Depth] = Slotted.pop_back_val();
      Depths[Slot] = Depth;
      llvm::SmallVector<unsigned, 8> Registers;
      auto Give = [&](unsigned Register, EOperand Kind, unsigned Id) {
        Replaced[Register] = {Kind, Id};
        Registers.push_back(Register);
      };
      for (const unsigned Load : LoadsOf.lookup(Slot))
        Give(Load, EOperand::Address, Folded.lookup(Slot));
      while (!Registers.empty()) {
        const unsigned Register = Registers.pop_back_val();
        const COperand By = Replaced.lookup(Register);
        // `deref &P` is P, `addr P` is &P.
        for (const CInstruction *Step : StepsFrom.lookup(Register))
          if (!Replaced.count(Step->Result) &&
              By.Kind == (Step->Op == EOp::Deref ? EOperand::Address
                                                 : EOperand::Place))
            Give(Step->Result,
                 Step->Op == EOp::Deref ? EOperand::Place : EOperand::Address,
                 By.Id);
        if (By.Kind == EOperand::Address)
          for (const unsigned Bound : BoundTo.lookup(Register))
            if (By.Id != Bound && Folded.try_emplace(Bound, By.Id).second)
              Slotted.push_back({Bound, Depth + 1});
      }
    }
    llvm::SmallVector<std::pair<unsigned, CDiscard>, 8> Bindings;
    auto Rewrite = [&](COperand &Operand) {
      if (Operand.Kind == EOperand::Register)
        if (const auto It = Replaced.find(Operand.Id); It != Replaced.end())
          Operand = It->second;
    };
    for (CBlock &Block : IR.Blocks) {
      llvm::SmallVector<CInstruction, 8> Kept;
      for (CInstruction &Made : Block.Instructions) {
        // The slot's bind, `decl`, loads; the `deref`s of its loads. The bind
        // stays as the formation of a view where it is written (CONTRACTS.md
        // §2.5.0, 2026-12-03: bound, a leaving unless the const-view
        // condition makes it const).
        if (Made.Target.Kind == EOperand::Place &&
            Folded.count(Made.Target.Id) &&
            (Made.Op == EOp::Store || Made.Op == EOp::Decl ||
             Made.Op == EOp::Load)) {
          if (Made.Op == EOp::Store && !Made.Operands.empty()) {
            COperand Bound = Made.Operands[0];
            Rewrite(Bound);
            Bindings.push_back(
                {Depths.lookup(Made.Target.Id),
                 {Bound,
                  !Made.OperandSources.empty() && Made.OperandSources[0]
                      ? Made.OperandSources[0]
                      : Made.Source,
                  false,
                  dyn_cast_or_null<ValueDecl>(
                      declarationNamed(IR.Places[Made.Target.Id]))}});
          }
          continue;
        }
        if ((Made.Op == EOp::Deref || Made.Op == EOp::Addr) && Made.Result &&
            Replaced.count(Made.Result))
          continue;
        Rewrite(Made.Target);
        Rewrite(Made.Callee);
        for (COperand &Operand : Made.Operands)
          Rewrite(Operand);
        // Its ends: the slot isn't an object.
        if (Made.Op == EOp::Ends) {
          llvm::erase_if(Made.Ends, [&](const CEnd &End) {
            return End.Object.Kind == EOperand::Place &&
                   Folded.count(End.Object.Id);
          });
          if (Made.Ends.empty())
            continue;
        }
        if (Made.Op == EOp::Unwound) {
          llvm::erase_if(Made.Operands, [&](const COperand &Operand) {
            return Operand.Kind == EOperand::Place && Folded.count(Operand.Id);
          });
          if (Made.Operands.empty())
            continue;
        }
        Kept.push_back(std::move(Made));
      }
      Block.Instructions.assign(std::make_move_iterator(Kept.begin()),
                                std::make_move_iterator(Kept.end()));
      Rewrite(Block.Condition);
      // A landing left with nothing to unwind goes straight on.
      if (Block.bLanding && Block.Instructions.empty())
        Block.bLanding = false;
    }
    llvm::stable_sort(Bindings, llvm::less_first());
    for (auto &[Depth, Binding] : Bindings)
      IR.Bindings.push_back(Binding);
  }
}

void CLowering::canonical() {
  // Past the blocks that only go on to one other, then the blocks that run
  // in reverse post order from the entry, the exits last; those that can't
  // run are left out.
  const unsigned nBlocks = IR.Blocks.size();
  auto Through = [&](unsigned Block) {
    for (unsigned Steps = 0; Steps < nBlocks; ++Steps) {
      const CBlock &At = IR.Blocks[Block];
      if (Block == IR.Entry || Block == IR.Exit || Block == IR.UnwindExit ||
          !At.Instructions.empty() || At.Terminator != ETerminator::Goto ||
          At.Successors.size() != 1 ||
          At.Successors.front().Kind != EEdge::Normal ||
          At.Successors.front().Block == Block)
        return Block;
      Block = At.Successors.front().Block;
    }
    return Block;
  };
  for (CBlock &Block : IR.Blocks)
    for (CEdge &Edge : Block.Successors) {
      for (unsigned At = Edge.Block, To = Through(Edge.Block); At != To;
           At = IR.Blocks[At].Successors.front().Block)
        Edge.bRunsAgain |= IR.Blocks[At].Successors.front().bRunsAgain;
      Edge.Block = Through(Edge.Block);
    }
  llvm::SmallVector<unsigned, 32> Order;
  llvm::SmallVector<bool, 32> Seen(nBlocks, false);
  // An iterative depth-first walk; its post order, reversed.
  llvm::SmallVector<std::pair<unsigned, unsigned>, 32> Stack{{IR.Entry, 0}};
  Seen[IR.Entry] = true;
  llvm::SmallVector<unsigned, 32> Post;
  while (!Stack.empty()) {
    auto &[Block, Next] = Stack.back();
    const auto &Successors = IR.Blocks[Block].Successors;
    // The last successor first, so that the first comes first in the order.
    if (Next < Successors.size()) {
      const unsigned To = Successors[Successors.size() - 1 - Next++].Block;
      if (!Seen[To]) {
        Seen[To] = true;
        Stack.push_back({To, 0});
      }
      continue;
    }
    Post.push_back(Block);
    Stack.pop_back();
  }
  for (unsigned Block : llvm::reverse(Post))
    if (Block != IR.Exit && Block != IR.UnwindExit)
      Order.push_back(Block);
  Order.push_back(IR.Exit);
  Order.push_back(IR.UnwindExit);
  llvm::SmallVector<unsigned, 32> NewId(nBlocks, 0);
  for (unsigned iBlock = 0; iBlock < Order.size(); ++iBlock)
    NewId[Order[iBlock]] = iBlock;
  // Already in that order, none left out: the edges as they are.
  if (Order.size() == nBlocks &&
      llvm::all_of(llvm::seq<unsigned>(0, nBlocks),
                   [&](unsigned iBlock) { return Order[iBlock] == iBlock; })) {
    IR.Terminate = IR.Terminate && Seen[IR.Terminate] ? IR.Terminate : 0;
    return;
  }
  std::vector<CBlock> Blocks;
  Blocks.reserve(Order.size());
  for (unsigned Block : Order) {
    Blocks.push_back(std::move(IR.Blocks[Block]));
    for (CEdge &Edge : Blocks.back().Successors)
      Edge.Block = NewId[Edge.Block];
  }
  IR.Blocks = std::move(Blocks);
  IR.Entry = NewId[IR.Entry];
  IR.Exit = NewId[IR.Exit];
  IR.UnwindExit = NewId[IR.UnwindExit];
  IR.Terminate = IR.Terminate && Seen[IR.Terminate] ? NewId[IR.Terminate] : 0;
}

} // namespace

const VarDecl *initCapturedLocal(const VarDecl *Variable) {
  if (!Variable || !Variable->isInitCapture() ||
      !Variable->getType()->isLValueReferenceType() || !Variable->getInit())
    return nullptr;
  const auto *Bound = dyn_cast<DeclRefExpr>(Variable->getInit()->IgnoreParens());
  const auto *Local = Bound ? dyn_cast<VarDecl>(Bound->getDecl()) : nullptr;
  return Local && Local->hasLocalStorage() && !Local->isInitCapture() &&
                 !Local->getType()->isReferenceType()
             ? Local
             : nullptr;
}

const ValueDecl *referredByCapture(const CXXRecordDecl *Closure,
                                   const ValueDecl *Captured) {
  for (const DeclContext *At = Closure->getDeclContext(); At;) {
    const auto *Operator = dyn_cast<CXXMethodDecl>(At);
    if (!Operator || !Operator->getParent()->isLambda())
      break;
    const CXXRecordDecl *Enclosing = Operator->getParent();
    const LambdaCapture *Found = nullptr;
    for (const LambdaCapture &Capture : Enclosing->captures())
      if (Capture.capturesVariable() && Capture.getCapturedVar() == Captured)
        Found = &Capture;
    if (!Found)
      break;
    if (Found->getCaptureKind() == LCK_ByCopy) {
      llvm::DenseMap<const ValueDecl *, FieldDecl *> Fields;
      FieldDecl *ThisField = nullptr;
      Enclosing->getCaptureFields(Fields, ThisField);
      if (const FieldDecl *Copy = Fields.lookup(Captured))
        return Copy;
      break;
    }
    At = Enclosing->getDeclContext();
  }
  return Captured;
}

/// Whether the written type \p TL can hold code of the function it is written
/// in: an expression of its own (an array's size, `decltype`, `typeof`,
/// `noexcept(…)` of a function type, an attribute's argument, a template
/// argument, a qualifier's `decltype`) or another written type that can. One
/// case for each kind of type location and no default: a new kind fails to
/// compile until it is classified.
static bool typeLocMayHoldCode(TypeLoc TL) {
  switch (TL.getTypeLocClass()) {
  // Expressions of their own, or written types inside.
  case TypeLoc::Qualified:
  case TypeLoc::Adjusted:
  case TypeLoc::Decayed:
  case TypeLoc::ConstantArray:
  case TypeLoc::ArrayParameter:
  case TypeLoc::DependentSizedArray:
  case TypeLoc::IncompleteArray:
  case TypeLoc::VariableArray:
  case TypeLoc::Atomic:
  case TypeLoc::Attributed:
  case TypeLoc::BTFTagAttributed:
  case TypeLoc::BlockPointer:
  case TypeLoc::CountAttributed:
  case TypeLoc::Decltype:
  case TypeLoc::Auto:
  case TypeLoc::DeducedTemplateSpecialization:
  case TypeLoc::DependentAddressSpace:
  case TypeLoc::DependentBitInt:
  case TypeLoc::DependentName:
  case TypeLoc::DependentSizedExtVector:
  case TypeLoc::DependentVector:
  case TypeLoc::FunctionNoProto:
  case TypeLoc::FunctionProto:
  case TypeLoc::HLSLAttributedResource:
  case TypeLoc::MacroQualified:
  case TypeLoc::DependentSizedMatrix:
  case TypeLoc::MemberPointer:
  case TypeLoc::ObjCObjectPointer:
  case TypeLoc::ObjCObject:
  case TypeLoc::PackExpansion:
  case TypeLoc::PackIndexing:
  case TypeLoc::Paren:
  case TypeLoc::Pipe:
  case TypeLoc::Pointer:
  case TypeLoc::LValueReference:
  case TypeLoc::RValueReference:
  case TypeLoc::TemplateSpecialization:
  case TypeLoc::TypeOfExpr:
  case TypeLoc::TypeOf:
  case TypeLoc::UnaryTransform:
  // A name with a qualifier, which can be `decltype(…)::`.
  case TypeLoc::Enum:
  case TypeLoc::InjectedClassName:
  case TypeLoc::Record:
  case TypeLoc::Typedef:
  case TypeLoc::Using:
  case TypeLoc::UnresolvedUsing:
    return true;
  // Neither: a name or a builtin with nothing written inside.
  case TypeLoc::Builtin:
  case TypeLoc::BitInt:
  case TypeLoc::Complex:
  case TypeLoc::Vector:
  case TypeLoc::ExtVector:
  case TypeLoc::ConstantMatrix:
  case TypeLoc::HLSLInlineSpirv:
  case TypeLoc::ObjCInterface:
  case TypeLoc::ObjCTypeParam:
  case TypeLoc::OverflowBehavior:
  case TypeLoc::PredefinedSugar:
  case TypeLoc::SubstBuiltinTemplatePack:
  case TypeLoc::SubstTemplateTypeParmPack:
  case TypeLoc::SubstTemplateTypeParm:
  case TypeLoc::TemplateTypeParm:
    return false;
  }
  llvm_unreachable("every kind of type location is classified");
}

bool rootMayChangeFixed(const CRoot &Root, ASTContext &Context,
                        CCastAwayConstFacts &Facts,
                        llvm::function_ref<bool(const FieldDecl *)> Set,
                        llvm::function_ref<bool(const FieldDecl *)> Const,
                        llvm::function_ref<bool(const FunctionDecl *)> Calls,
                        llvm::function_ref<bool(QualType)> Holds,
                        llvm::function_ref<bool(QualType)> CastTo,
                        llvm::function_ref<bool(const Expr *)> FlagSink,
                        llvm::function_ref<bool(QualType)> FlagNamed) {
  // The code of the root: what lowerRoot lowers, and the default member
  // initializers a constructor runs (each a node of every constructor's).
  llvm::SmallVector<const Stmt *, 4> Code;
  switch (Root.Kind) {
  case ERootKind::Function:
  case ERootKind::Lambda:
    if (!Root.Function)
      return true;
    Code.push_back(Root.Function->getBody());
    if (const auto *Constructor = dyn_cast<CXXConstructorDecl>(Root.Function))
      for (const CXXCtorInitializer *Initializer : Constructor->inits()) {
        Code.push_back(Initializer->getInit());
        if (const auto *Default =
                dyn_cast_or_null<CXXDefaultInitExpr>(Initializer->getInit()))
          Code.push_back(Default->getExpr());
      }
    break;
  case ERootKind::VariableInitializer:
    Code.push_back(Root.Variable ? Root.Variable->getInit() : nullptr);
    break;
  case ERootKind::DefaultArgument:
  case ERootKind::DefaultInitializer:
    Code.push_back(Root.Default);
    break;
  case ERootKind::Block:
    Code.push_back(Root.Block ? Root.Block->getBody() : nullptr);
    break;
  case ERootKind::ObjCMethod:
    Code.push_back(Root.Method ? Root.Method->getBody() : nullptr);
    break;
  }
  struct CScan : TCVisitOnce<CScan> {
    ASTContext &Context;
    CCastAwayConstFacts &Facts;
    llvm::function_ref<bool(const FieldDecl *)> Set, Const;
    llvm::function_ref<bool(const FunctionDecl *)> Calls;
    llvm::function_ref<bool(QualType)> Holds, CastTo;
    llvm::function_ref<bool(const Expr *)> FlagSink;
    llvm::function_ref<bool(QualType)> FlagNamed;
    bool bSet = false, bConst = false, bCast = false, bHolder = false;
    CScan(ASTContext &Context, CCastAwayConstFacts &Facts,
          llvm::function_ref<bool(const FieldDecl *)> Set,
          llvm::function_ref<bool(const FieldDecl *)> Const,
          llvm::function_ref<bool(const FunctionDecl *)> Calls,
          llvm::function_ref<bool(QualType)> Holds,
          llvm::function_ref<bool(QualType)> CastTo,
          llvm::function_ref<bool(const Expr *)> FlagSink,
          llvm::function_ref<bool(QualType)> FlagNamed)
        : Context(Context), Facts(Facts), Set(Set), Const(Const),
          Calls(Calls), Holds(Holds), CastTo(CastTo), FlagSink(FlagSink),
          FlagNamed(FlagNamed) {}
    // A sink of a holder of a phase flag: one of the check's record (its
    // one test, a set lookup here).
    void flagSink(const Expr *E) {
      if (FlagSink && !bSet && FlagSink(E))
        bSet = true;
    }
    bool VisitCXXDeleteExpr(CXXDeleteExpr *E) {
      flagSink(E);
      return true;
    }
    bool VisitCXXNewExpr(CXXNewExpr *E) {
      flagSink(E);
      return true;
    }
    // A cast that can remove const to a type (or what it refers or points
    // to) CastTo accepts.
    void castTo(QualType Type) {
      if (!CastTo || bSet || Type.isNull() || Type->isDependentType())
        return;
      if (Type->isReferenceType() || Type->isPointerType())
        Type = Type->getPointeeType();
      bSet = CastTo(Type);
    }
    // Of \p Type, or what it refers or points to: what Holds accepts.
    void holds(QualType Type) {
      if (FlagNamed && !bSet && !Type.isNull() && FlagNamed(Type))
        bSet = true;
      if (!Holds || bSet || Type.isNull())
        return;
      Type = Type.getNonReferenceType();
      if (Type->isPointerType())
        Type = Type->getPointeeType();
      bSet = !Type->isDependentType() && Holds(Type);
    }
    bool VisitCXXThisExpr(CXXThisExpr *E) {
      if (!E->isImplicit())
        holds(E->getType());
      return true;
    }
    bool shouldVisitImplicitCode() const { return true; }
    // Each node once: an awaited operand is a child of its `co_await` and
    // of the awaiter's calls (a walk of every path is exponential).
    llvm::DenseSet<const Stmt *> Seen;
    bool TraverseStmt(Stmt *S, DataRecursionQueue *Queue = nullptr) {
      if (S && !Seen.insert(S).second)
        return true;
      return RecursiveASTVisitor<CScan>::TraverseStmt(S, Queue);
    }
    // The types WRITTEN in the code, which can hold its code (an array of
    // variable length's size: `char Buf[(m_Set = 4)]`, also in a `typedef`
    // or a cast), by the kinds that can (typeLocMayHoldCode); a written type
    // is walked as written, once. A type without its written location (of
    // an expression, a declaration's canonical type) holds none of the
    // function's code, and one that names another twice at each level would
    // be walked once per path.
    bool TraverseTypeLoc(TypeLoc TL, bool TraverseQualifier = true) {
      if (TL.isNull() || !typeLocMayHoldCode(TL))
        return true;
      return RecursiveASTVisitor<CScan>::TraverseTypeLoc(TL,
                                                         TraverseQualifier);
    }
    bool TraverseType(QualType, bool = true) { return true; }
    void named(const ValueDecl *Declared) {
      if (const auto *Field = dyn_cast_or_null<FieldDecl>(Declared)) {
        bSet = bSet || Set(Field);
        bConst = bConst || Const(Field);
      }
      if (Declared && !isa<FunctionDecl>(Declared))
        holds(Declared->getType());
    }
    bool VisitMemberExpr(MemberExpr *E) {
      named(E->getMemberDecl());
      return true;
    }
    bool VisitDeclRefExpr(DeclRefExpr *E) {
      named(E->getDecl());
      return true;
    }
    // A constant pointer to a data member applied with `.*` or `->*` names
    // the member, as its lowering does (constantMemberPointerField).
    bool VisitBinaryOperator(BinaryOperator *E) {
      if (!E->isPtrMemOp())
        return true;
      const ValueDecl *Member = constantMemberPointerField(E->getRHS(), Context);
      if (const auto *Indirect = dyn_cast_or_null<IndirectFieldDecl>(Member))
        Member = Indirect->getAnonField();
      named(Member);
      return true;
    }
    // A cast that can remove const, or a cast helper's call.
    bool VisitCXXConstCastExpr(CXXConstCastExpr *E) {
      bCast = true;
      castTo(E->getType());
      return true;
    }
    bool VisitCStyleCastExpr(CStyleCastExpr *E) {
      bCast = true;
      castTo(E->getType());
      return true;
    }
    bool VisitCXXFunctionalCastExpr(CXXFunctionalCastExpr *E) {
      bCast = true;
      castTo(E->getType());
      return true;
    }
    void holder(const Stmt *S) {
      if (bHolder)
        return;
      for (const auto &[Object, Fields] : holderChangedMembers(S, Context))
        for (const FieldDecl *Field : Fields)
          bHolder = bHolder || Set(Field);
    }
    bool VisitCallExpr(CallExpr *E) {
      if (const FunctionDecl *Callee = E->getDirectCallee();
          !bCast && Callee && castHelperParameter(Callee, Facts, Context))
        bCast = true;
      if (Calls && !bSet)
        if (const FunctionDecl *Callee = E->getDirectCallee();
            Callee && Calls(Callee))
          bSet = true;
      holds(E->getType());
      holder(E);
      flagSink(E);
      return true;
    }
    bool VisitCXXConstructExpr(CXXConstructExpr *E) {
      holder(E);
      flagSink(E);
      return true;
    }
    // A generic lambda called in place is lowered as the specialization the
    // call names (inPlaceOperator), whose body is the code that runs; the
    // lambda expression holds the pattern's.
    bool VisitLambdaExpr(LambdaExpr *E) {
      if (const CXXMethodDecl *Operator = inPlaceOperator(E, Context);
          Operator && Operator->getBody() != E->getBody())
        TraverseStmt(Operator->getBody());
      for (const CXXMethodDecl *Operator : operatorsCalledInPlace(E, Context))
        if (Operator->getBody() != E->getBody())
          TraverseStmt(Operator->getBody());
      return true;
    }
  } Scan(Context, Facts, Set, Const, Calls, Holds, CastTo, FlagSink, FlagNamed);
  for (const Stmt *Each : Code)
    if (Each)
      Scan.TraverseStmt(const_cast<Stmt *>(Each));
  return Scan.bSet || Scan.bHolder || (Scan.bConst && Scan.bCast);
}

bool rootNamesFixedPlainly(const CRoot &Root, ASTContext &Context,
                           CCastAwayConstFacts &Facts,
                           llvm::function_ref<bool(const FieldDecl *)> Set,
                           llvm::function_ref<bool(const FieldDecl *)> Const) {
  struct CPlain : TCVisitOnce<CPlain> {
    ASTContext &Context;
    CCastAwayConstFacts &Facts;
    llvm::function_ref<bool(const FieldDecl *)> Set, Const;
    bool bSet = false, bConst = false, bCast = false, bHolder = false;
    llvm::DenseSet<const void *> Seen;
    CPlain(ASTContext &Context, CCastAwayConstFacts &Facts,
           llvm::function_ref<bool(const FieldDecl *)> Set,
           llvm::function_ref<bool(const FieldDecl *)> Const)
        : Context(Context), Facts(Facts), Set(Set), Const(Const) {}
    bool shouldVisitImplicitCode() const { return true; }
    // Not into the instantiations of a template the code names (a generic
    // lambda's call operators are roots of their own), except the
    // specialization a generic lambda called in place is lowered as
    // (inPlaceOperator: the code that runs here).
    // Each statement and each type once (a DAG); a default's expression
    // where it is used.
    bool TraverseStmt(Stmt *S, DataRecursionQueue * = nullptr) {
      if (!S || !Seen.insert(S).second)
        return true;
      if (const auto *Argument = dyn_cast<CXXDefaultArgExpr>(S))
        TraverseStmt(const_cast<Expr *>(Argument->getExpr()));
      if (const auto *Initializer = dyn_cast<CXXDefaultInitExpr>(S))
        TraverseStmt(const_cast<Expr *>(Initializer->getExpr()));
      return RecursiveASTVisitor<CPlain>::TraverseStmt(S);
    }
    bool TraverseType(QualType T, bool TraverseQualifier = true) {
      if (T.isNull() || !Seen.insert(T.getAsOpaquePtr()).second)
        return true;
      return RecursiveASTVisitor<CPlain>::TraverseType(T, TraverseQualifier);
    }
    void named(const ValueDecl *Declared) {
      if (const auto *Indirect = dyn_cast_or_null<IndirectFieldDecl>(Declared))
        for (const NamedDecl *Each : Indirect->chain())
          named(dyn_cast<ValueDecl>(Each));
      if (const auto *Field = dyn_cast_or_null<FieldDecl>(Declared)) {
        bSet = bSet || Set(Field);
        bConst = bConst || Const(Field);
      }
    }
    bool VisitMemberExpr(MemberExpr *E) {
      named(E->getMemberDecl());
      return true;
    }
    bool VisitDeclRefExpr(DeclRefExpr *E) {
      named(E->getDecl());
      return true;
    }
    // A constant pointer to a data member applied with `.*` or `->*` names
    // the member, as its lowering does (constantMemberPointerField).
    bool VisitBinaryOperator(BinaryOperator *E) {
      if (!E->isPtrMemOp())
        return true;
      const ValueDecl *Member = constantMemberPointerField(E->getRHS(), Context);
      if (const auto *Indirect = dyn_cast_or_null<IndirectFieldDecl>(Member))
        Member = Indirect->getAnonField();
      named(Member);
      return true;
    }
    // The casts that can remove const: `const_cast`, and the C-style and
    // functional casts that can be one.
    bool VisitExplicitCastExpr(ExplicitCastExpr *E) {
      bCast = bCast || isa<CXXConstCastExpr, CStyleCastExpr,
                           CXXFunctionalCastExpr>(E);
      return true;
    }
    bool VisitCallExpr(CallExpr *E) {
      if (const FunctionDecl *Callee = E->getDirectCallee();
          Callee && castHelperParameter(Callee, Facts, Context))
        bCast = true;
      holder(E);
      return true;
    }
    bool VisitCXXConstructExpr(CXXConstructExpr *E) {
      holder(E);
      return true;
    }
    void holder(const Stmt *S) {
      for (const auto &[Object, Fields] : holderChangedMembers(S, Context))
        for (const FieldDecl *Field : Fields)
          bHolder = bHolder || Set(Field);
    }
    bool VisitLambdaExpr(LambdaExpr *E) {
      if (const CXXMethodDecl *Operator = inPlaceOperator(E, Context);
          Operator && Operator->getBody() != E->getBody())
        TraverseStmt(Operator->getBody());
      for (const CXXMethodDecl *Operator : operatorsCalledInPlace(E, Context))
        if (Operator->getBody() != E->getBody())
          TraverseStmt(Operator->getBody());
      return true;
    }
  } Plain(Context, Facts, Set, Const);
  switch (Root.Kind) {
  case ERootKind::Function:
  case ERootKind::Lambda:
    if (Root.Function) {
      Plain.TraverseStmt(const_cast<Stmt *>(Root.Function->getBody()));
      if (const auto *Constructor =
              dyn_cast<CXXConstructorDecl>(Root.Function))
        for (const CXXCtorInitializer *Initializer : Constructor->inits())
          Plain.TraverseStmt(const_cast<Expr *>(Initializer->getInit()));
    }
    break;
  case ERootKind::VariableInitializer:
    if (Root.Variable)
      Plain.TraverseStmt(const_cast<Expr *>(Root.Variable->getInit()));
    break;
  case ERootKind::DefaultArgument:
  case ERootKind::DefaultInitializer:
    Plain.TraverseStmt(const_cast<Expr *>(Root.Default));
    break;
  case ERootKind::Block:
    if (Root.Block)
      Plain.TraverseStmt(const_cast<Stmt *>(Root.Block->getBody()));
    break;
  case ERootKind::ObjCMethod:
    if (Root.Method)
      Plain.TraverseStmt(const_cast<Stmt *>(Root.Method->getBody()));
    break;
  }
  return Plain.bSet || Plain.bHolder || (Plain.bConst && Plain.bCast);
}

std::vector<CRoot> rootsOf(ASTContext &Context, CExclusions *Exclusions,
                           bool bWrittenDefaults,
                           std::vector<const Decl *> *Annotated,
                           llvm::ArrayRef<const Decl *> Within) {
  struct CFinder : RecursiveASTVisitor<CFinder> {
    ASTContext &Context;
    bool bWrittenDefaults = false;
    std::vector<CRoot> Roots;
    /// Each declaration met that carries one of this work's annotations
    /// (`malterlib-…`), once, in the order met.
    std::vector<const Decl *> *Annotated = nullptr;
    llvm::DenseSet<const Decl *> SeenAnnotated;
    /// Every declaration the traversal met.
    llvm::DenseSet<const Decl *> Reached;
    bool VisitDecl(Decl *D) {
      Reached.insert(D);
      if (Annotated && D->hasAttrs())
        for (const auto *Annotation : D->specific_attrs<AnnotateAttr>())
          if (Annotation->getAnnotation().starts_with("malterlib-")) {
            if (SeenAnnotated.insert(D).second)
              Annotated->push_back(D);
            break;
          }
      return true;
    }
    /// Each definition that isn't a root, once, with why (LOWERING.md §14).
    CExclusions *Exclusions = nullptr;
    llvm::DenseSet<const Decl *> SeenSkipped;
    void exclude(const Decl *Declared, EExclusion Reason) {
      if (Exclusions && SeenSkipped.insert(Declared).second)
        Exclusions->add("root finder", Reason, Declared->getLocation(),
                        Declared);
    }
    /// While in an operand clang doesn't evaluate (hasUnevaluatedOperands:
    /// `sizeof`, `noexcept`, a requires-expression, the argument of a
    /// builtin that doesn't evaluate it): a lambda called in place there is
    /// never run, not lowered where it is called.
    unsigned InUnevaluated = 0;
    /// In a constant initializer, which the compiler evaluates: a lambda
    /// called in place there isn't lowered (its value is the variable's).
    unsigned InConstant = 0;
    /// In the constant initializer of a variable whose value is a number, an
    /// enumerator, a bool or null (or an array of them): the value can't hold
    /// a closure nor lead to code, so nothing written in the initializer runs
    /// after the compiler evaluated it. A lambda there that captures has no
    /// default constructor (its closure is made only where it is written),
    /// so it is never called either, wherever it is called there.
    unsigned InClosedConstant = 0;
    /// \p Traverse of \p Variable, in its constant initializer if it has
    /// one: a variable, also a variable template's specialization (which the
    /// traversal doesn't take through TraverseVarDecl).
    bool inVariable(const VarDecl *Variable,
                    llvm::function_ref<bool()> Traverse) {
      const bool bConstant = !Variable->isTemplated() &&
                             constantInitializer(Variable) != nullptr;
      const QualType Held = Context.getBaseElementType(Variable->getType());
      const bool bClosed = bConstant && (Held->isArithmeticType() ||
                                         Held->isEnumeralType() ||
                                         Held->isNullPtrType());
      InConstant += bConstant;
      InClosedConstant += bClosed;
      const bool bDone = Traverse();
      InConstant -= bConstant;
      InClosedConstant -= bClosed;
      return bDone;
    }
    bool TraverseVarDecl(VarDecl *Variable) {
      return inVariable(Variable, [&] {
        return RecursiveASTVisitor<CFinder>::TraverseVarDecl(Variable);
      });
    }
    bool TraverseVarTemplateSpecializationDecl(
        VarTemplateSpecializationDecl *Variable) {
      return inVariable(Variable, [&] {
        return RecursiveASTVisitor<
            CFinder>::TraverseVarTemplateSpecializationDecl(Variable);
      });
    }
    /// In an assumption, which nothing evaluates and clang's parent map
    /// doesn't reach: every lambda there.
    unsigned InAssumption = 0;
    // `[[assume(e)]]`: `e` isn't evaluated, and the traversal doesn't reach
    // it through the attribute.
    bool VisitAttributedStmt(AttributedStmt *S) {
      for (const Attr *Each : S->getAttrs())
        if (const auto *Assume = dyn_cast<CXXAssumeAttr>(Each)) {
          ++InUnevaluated;
          ++InAssumption;
          ++InNeverRun;
          TraverseStmt(Assume->getAssumption());
          --InNeverRun;
          --InAssumption;
          --InUnevaluated;
        }
      return true;
    }
    bool TraverseStmt(Stmt *S, DataRecursionQueue *Queue = nullptr) {
      if (S && !SeenStmts.insert(S).second)
        return true;
      const bool bUnevaluated = S && hasUnevaluatedOperands(S);
      // (The size expression of a variable-length array is evaluated, also of
      // one written as a type.)
      const bool bNeverRun =
          bUnevaluated &&
          !traitEvaluatesOperand(dyn_cast<UnaryExprOrTypeTraitExpr>(S));
      InUnevaluated += bUnevaluated;
      InNeverRun += bNeverRun;
      // Its subtree now, not queued, so that the count holds for all of it.
      const bool bDone = RecursiveASTVisitor<CFinder>::TraverseStmt(
          S, bUnevaluated ? nullptr : Queue);
      InUnevaluated -= bUnevaluated;
      InNeverRun -= bNeverRun;
      return bDone;
    }
    /// While in the operand of an expression that doesn't evaluate it
    /// (hasUnevaluatedOperands): nothing written there runs, a closure neither,
    /// called there or not, nor what is written in its body. Not in a
    /// `decltype` there, whose closure type can be used elsewhere.
    unsigned InNeverRun = 0;
    /// THE ONE PLACE that says why a definition isn't a root (CONTRACTS.md
    /// §2.5.0 after the ninth audit): a function, a lambda's class (with the
    /// lambda, when it is met), a block, a variable whose initializer would
    /// be one, a parameter or member whose default a use in a pattern names.
    /// Every reason is on the closed list (exclusionJustified); a definition
    /// none applies to is a root, refused when the lowering can't take it.
    std::optional<EExclusion> notARoot(const Decl *Declared,
                                       const LambdaExpr *Lambda = nullptr) {
      if (const auto *Function = dyn_cast<FunctionDecl>(Declared)) {
        // Not a template's pattern, nor what is dependent in it: a member of
        // a local class of a lambda in a template's signature.
        if (Function->isTemplated() || Function->isDependentContext() ||
            Function->getType()->isDependentType() ||
            (isa<CXXMethodDecl>(Function) &&
             cast<CXXMethodDecl>(Function)->getParent()->isDependentType()))
          return EExclusion::TemplatedPattern;
        if (Function->isInvalidDecl())
          return EExclusion::InvalidDeclaration;
        if (Function->isImmediateFunction())
          return EExclusion::ImmediateFunction;
        // A lambda's static invoker: its body in the AST is empty, code
        // generation fills it (it calls the call operator). A call through
        // the pointer the conversion gives is an indirect call of it, by its
        // declaration (LOWERING.md §13, what code generation synthesizes;
        // the seventh review's #1).
        if (const auto *Method = dyn_cast<CXXMethodDecl>(Function);
            Method && Method->isLambdaStaticInvoker())
          return EExclusion::StaticInvoker;
        // A specialization of a generic lambda's call operator that clang
        // declared (in an unevaluated operand) but never defined.
        if (!Function->doesThisDeclarationHaveABody())
          return EExclusion::NeverDefined;
        return std::nullopt;
      }
      if (const auto *Class = dyn_cast<CXXRecordDecl>(Declared)) {
        if (Class->isDependentContext() || Class->isTemplated())
          return EExclusion::TemplatedPattern;
        if (Lambda && InAssumption)
          return EExclusion::UnevaluatedOperand;
        if (Lambda && InConstant &&
            (isCalledInPlace(Lambda, Context) ||
             (InClosedConstant && Lambda->capture_size() != 0)))
          return EExclusion::ConstantInitializer;
        if (Lambda && isCalledInPlace(Lambda, Context))
          return InUnevaluated ? EExclusion::UnevaluatedOperand
                               : EExclusion::CalledInPlace;
        if (Lambda && InNeverRun)
          return EExclusion::UnevaluatedOperand;
        return std::nullopt;
      }
      if (const auto *Block = dyn_cast<BlockDecl>(Declared))
        return Block->isDependentContext()
                   ? std::optional(EExclusion::TemplatedPattern)
               : InNeverRun ? std::optional(EExclusion::UnevaluatedOperand)
                            : std::nullopt;
      // A variable's initializer, a default argument's or a default member
      // initializer's use in a pattern.
      if (const auto *Variable = dyn_cast<VarDecl>(Declared))
        return Variable->isTemplated() ||
                       (Variable->getInit() &&
                        Variable->getInit()->isValueDependent())
                   ? std::optional(EExclusion::TemplatedPattern)
                   : std::nullopt;
      if (isa<FieldDecl>(Declared))
        return EExclusion::TemplatedPattern;
      return std::nullopt;
    }
    llvm::DenseSet<const Decl *> Seen;
    explicit CFinder(ASTContext &Context) : Context(Context) {}
    bool shouldVisitTemplateInstantiations() const { return true; }
    bool shouldVisitImplicitCode() const { return true; }
    bool shouldVisitLambdaBody() const { return true; }
    // The expressions of types are walked through their TypeLocs once, not
    // again through the types; a type without one, each once: types share
    // their parts, which a walk would repeat for each way to them.
    bool shouldWalkTypesOfTypeLocs() const { return false; }
    llvm::DenseSet<const Type *> SeenTypes;
    // A statement in several places (an opaque value's source, a default
    // argument), once.
    llvm::DenseSet<const Stmt *> SeenStmts;
    bool TraverseType(QualType Type, bool TraverseQualifier = true) {
      if (!Type.isNull() && !SeenTypes.insert(Type.getTypePtr()).second)
        return true;
      return RecursiveASTVisitor<CFinder>::TraverseType(Type, TraverseQualifier);
    }
    // A lambda's body is code wherever the lambda is written (CONTRACTS.md
    // §2.5.0 after the ninth audit), also in a type no written type names
    // but clang instantiates: what an alias template's specialization stands
    // for, and the template arguments of a specialization that aren't
    // written (a default template argument).
    bool unwritten(const TemplateSpecializationType *T) {
      if (T && T->isTypeAlias())
        TraverseType(T->getAliasedType());
      return true;
    }
    bool VisitTemplateSpecializationTypeLoc(TemplateSpecializationTypeLoc TL) {
      return unwritten(TL.getTypePtr());
    }
    bool VisitTemplateSpecializationType(TemplateSpecializationType *T) {
      return unwritten(T);
    }
    bool unwritten(const TemplateArgumentList *Arguments) {
      if (Arguments)
        for (const TemplateArgument &Argument : Arguments->asArray())
          TraverseTemplateArgument(Argument);
      return true;
    }
    bool VisitClassTemplateSpecializationDecl(
        ClassTemplateSpecializationDecl *Specialization) {
      return unwritten(&Specialization->getTemplateArgs());
    }
    bool VisitVarTemplateSpecializationDecl(
        VarTemplateSpecializationDecl *Specialization) {
      return unwritten(&Specialization->getTemplateArgs());
    }
    // A lambda's body runs where its closure is called, not where it is
    // written: in an operand that isn't evaluated, what a lambda not called
    // there holds is code like that of any other (a lambda written in
    // `decltype` or a default template argument, whose closure type is used).
    bool TraverseLambdaExpr(LambdaExpr *Lambda) {
      const unsigned Around = InUnevaluated;
      if (!isCalledInPlace(Lambda, Context))
        InUnevaluated = 0;
      const bool bDone =
          RecursiveASTVisitor<CFinder>::TraverseLambdaExpr(Lambda);
      InUnevaluated = Around;
      return bDone;
    }
    // `decltype`'s operand isn't evaluated either (a lambda written there is
    // still a root when it isn't called in place: its closure type can be
    // used).
    bool TraverseDecltypeTypeLoc(DecltypeTypeLoc TL, bool Qualifier = true) {
      const unsigned Around = InNeverRun;
      InNeverRun = 0;
      ++InUnevaluated;
      const bool bDone =
          RecursiveASTVisitor<CFinder>::TraverseDecltypeTypeLoc(TL, Qualifier);
      --InUnevaluated;
      InNeverRun = Around;
      return bDone;
    }
    bool TraverseDecltypeType(DecltypeType *T, bool Qualifier = true) {
      const unsigned Around = InNeverRun;
      InNeverRun = 0;
      ++InUnevaluated;
      const bool bDone =
          RecursiveASTVisitor<CFinder>::TraverseDecltypeType(T, Qualifier);
      --InUnevaluated;
      InNeverRun = Around;
      return bDone;
    }
    bool VisitFunctionDecl(FunctionDecl *Function) {
      unwritten(Function->getTemplateSpecializationArgs());
      // Of a specialization, its type as instantiated, which nothing written
      // has: the lambdas in its `decltype`s and its exception specification
      // (expressions that aren't evaluated).
      if (Function->getTemplateSpecializationArgs() ||
          Function->getInstantiatedFromMemberFunction()) {
        ++InUnevaluated;
        TraverseType(Function->getType());
        --InUnevaluated;
      }
      if (!Function->doesThisDeclarationHaveABody())
        return true;
      // A lambda's call operator is its lambda's (VisitLambdaExpr); one of
      // a closure no lambda expression is found for (clang instantiates a
      // closure type a default template argument names without one) is
      // taken at the end (Closures).
      if (const auto *Method = dyn_cast<CXXMethodDecl>(Function);
          Method && Method->getParent()->isLambda() &&
          Method->getOverloadedOperator() == OO_Call) {
        Closures.push_back(Method);
        return true;
      }
      return function(Function);
    }
    /// The call operators of closures, and the closures whose lambda
    /// expression was met.
    llvm::SmallVector<const CXXMethodDecl *, 8> Closures;
    /// A closure type used (a traversal doesn't enter a closure's class
    /// but through its lambda expression).
    void closure(const Type *T) {
      const auto *Class = T ? T->getAsCXXRecordDecl() : nullptr;
      if (!Class || !Class->isLambda() || Met.contains(Class))
        return;
      if (const FunctionTemplateDecl *Template =
              Class->getDependentLambdaCallOperator()) {
        for (const FunctionDecl *Specialization :
             snapshotOf(Template->specializations()))
          if (const auto *Method = dyn_cast<CXXMethodDecl>(Specialization))
            Closures.push_back(Method);
      } else if (const CXXMethodDecl *Operator =
                     Class->getLambdaCallOperator())
        Closures.push_back(Operator);
    }
    bool VisitRecordType(RecordType *T) {
      closure(T);
      return true;
    }
    bool VisitRecordTypeLoc(RecordTypeLoc TL) {
      closure(TL.getTypePtr());
      return true;
    }
    llvm::DenseSet<const CXXRecordDecl *> Met;
    /// Gives clang's parent map what lies within \p Function, a lambda's call
    /// operator whose body it doesn't reach: a closure type that only a
    /// template's type names (a lambda written in an alias template or a
    /// default template argument; what a precompiled header instantiated),
    /// which clang instantiates where nothing in the translation unit's syntax
    /// is. Every walk up the syntax, of the flow engine and of the checks'
    /// helpers, then judges it as the same body anywhere else. From the
    /// outermost function around it that is unreached too, so that what is
    /// written in that function has its lambda expressions above it.
    void reachBody(const FunctionDecl *Function) {
      TraversalKindScope AsIs(Context, TK_AsIs);
      auto Unreached = [&](const FunctionDecl *Each) {
        return Each->getBody() &&
               Context.getParents(*Each->getBody()).empty();
      };
      if (!Unreached(Function))
        return;
      const FunctionDecl *Outermost = Function;
      for (const DeclContext *Around = Function->getParent(); Around;
           Around = Around->getParent())
        if (const auto *Enclosing = dyn_cast<FunctionDecl>(Around);
            Enclosing && Unreached(Enclosing))
          Outermost = Enclosing;
      Context.getParentMapContext().addUnreachedDecl(
          const_cast<FunctionDecl *>(Outermost));
      // (What is in it can have more parents now, or some for the first time.)
      astCache<CSharedNodes>(Context).Of.clear();
    }
    /// Whether the traversal takes only some declarations of the translation
    /// unit (the plugin's scope: those it reports, not a precompiled
    /// header's, which were checked when the header was built).
    bool bScoped = false;
    /// \p Function as a root, or why it isn't one.
    bool function(const FunctionDecl *Function) {
      if (const std::optional<EExclusion> Reason = notARoot(Function)) {
        exclude(Function, *Reason);
        return true;
      }
      // A lambda's call operator that only a type names here or that the walk
      // of the declaration contexts finds, written in a definition the scoped
      // traversal leaves out (one a precompiled header made, its template
      // instantiated there with -fpch-instantiate-templates; a member of an
      // explicit instantiation another file makes): it belongs to that
      // definition, checked where it is, which reaches it through its lambda
      // expression, as a compile without the scope does here. Taken here, the
      // parent map wouldn't reach its body. One the traversal met itself, a
      // generic lambda's call operator instantiated here, stays a root.
      if (const auto *Method = dyn_cast<CXXMethodDecl>(Function);
          bScoped && Method && Method->getParent()->isLambda() &&
          Method->getOverloadedOperator() == OO_Call &&
          !Reached.contains(Function))
        if (const Decl *Outer = outermostDefinition(Function);
            isa_and_nonnull<FunctionDecl, VarDecl, FieldDecl>(Outer) &&
            !Reached.contains(Outer)) {
          exclude(Function, EExclusion::OutsideScope);
          return true;
        }
      if (!Seen.insert(Function).second)
        return true;
      CRoot Root;
      Root.Function = Function;
      if (const auto *Method = dyn_cast<CXXMethodDecl>(Function);
          Method && Method->getParent()->isLambda() &&
          Method->getOverloadedOperator() == OO_Call) {
        Root.Kind = ERootKind::Lambda;
        reachBody(Function);
      }
      Roots.push_back(Root);
      return true;
    }
    bool VisitLambdaExpr(LambdaExpr *Lambda) {
      Met.insert(Lambda->getLambdaClass());
      if (const std::optional<EExclusion> Reason =
              notARoot(Lambda->getLambdaClass(), Lambda)) {
        exclude(Lambda->getLambdaClass(), *Reason);
        if (Exclusions && *Reason == EExclusion::CalledInPlace)
          Exclusions->InPlace.try_emplace(Lambda->getLambdaClass(), Lambda);
        return true;
      }
      // Of a generic lambda, each instantiation of its call operator; the
      // pattern is recorded, as one never instantiated when none was made
      // (nothing can execute it, CONTRACTS.md §2.5.0 after the tenth audit).
      llvm::SmallVector<const FunctionDecl *, 2> Operators;
      if (const FunctionTemplateDecl *Template =
              Lambda->getDependentCallOperator()) {
        for (const FunctionDecl *Specialization :
             snapshotOf(Template->specializations()))
          Operators.push_back(Specialization);
        exclude(Template->getTemplatedDecl(),
                Operators.empty() ? EExclusion::NeverInstantiated
                                  : EExclusion::TemplatedPattern);
      } else
        Operators.push_back(Lambda->getCallOperator());
      for (const FunctionDecl *Operator : Operators) {
        if (const std::optional<EExclusion> Reason = notARoot(Operator)) {
          exclude(Operator, *Reason);
          continue;
        }
        if (Seen.insert(Operator).second) {
          CRoot Root;
          Root.Kind = ERootKind::Lambda;
          Root.Function = Operator;
          Root.Lambda = Lambda;
          reachBody(Operator);
          Roots.push_back(Root);
        }
      }
      return true;
    }
    // A default, once (each use applies it); a default member initializer
    // only of its uses in braces, which a constructor's CFG doesn't have.
    // A default is one root, of its declaration, however many uses clang
    // rewrote it for (D8).
    llvm::DenseSet<const Decl *> SeenDefaults;
    // What the traversal doesn't reach: a default's own expression (the
    // declaration's, not one clang rewrote for a use), and an array filler,
    // which can have uses of defaults in them.
    bool VisitCXXDefaultArgExpr(CXXDefaultArgExpr *Use) {
      // A use in a pattern.
      if (Use->getExpr() && Use->getExpr()->isValueDependent()) {
        exclude(Use->getParam(), EExclusion::TemplatedPattern);
        return true;
      }
      if (!Use->getExpr() || !SeenDefaults.insert(Use->getParam()).second)
        return true;
      CRoot Root;
      Root.Kind = ERootKind::DefaultArgument;
      Root.Parameter = Use->getParam();
      Root.Default = Use->getParam()->hasDefaultArg() &&
                             !Use->getParam()->hasUninstantiatedDefaultArg() &&
                             !Use->getParam()->hasUnparsedDefaultArg()
                         ? Use->getParam()->getDefaultArg()
                         : Use->getExpr();
      Roots.push_back(Root);
      TraverseStmt(const_cast<Expr *>(Root.Default));
      return true;
    }
    /// The default member initializers a constructor of the translation unit
    /// uses (lowered in it), and every one written (in the order met): one
    /// that neither a constructor nor braces use is a root where it is
    /// written, as a default argument no call uses is (CONTRACTS.md §2.0.2):
    /// the class may be made where this translation unit doesn't see it.
    llvm::DenseSet<const Decl *> UsedDefaults;
    std::vector<const FieldDecl *> WrittenDefaults;
    bool VisitFieldDecl(FieldDecl *Field) {
      if (Field->hasInClassInitializer() && Field->getInClassInitializer() &&
          !Field->getInClassInitializer()->isValueDependent() &&
          !Field->getParent()->isDependentContext())
        WrittenDefaults.push_back(Field);
      return true;
    }
    bool VisitInitListExpr(InitListExpr *List) {
      if (List->hasArrayFiller())
        TraverseStmt(List->getArrayFiller());
      return true;
    }
    bool VisitCXXDefaultInitExpr(CXXDefaultInitExpr *Use) {
      if (!Use->getExpr())
        return true;
      // A use in a pattern.
      if (Use->getExpr()->isValueDependent()) {
        exclude(Use->getField(), *notARoot(Use->getField()));
        return true;
      }
      TraversalKindScope AsIs(Context, TK_AsIs);
      // In braces; an array filler, which the parent map doesn't have, is
      // braces too. A constructor's use is lowered in the constructor.
      const auto Parents = parentsOf(Context, *Use);
      if (!Parents.empty() && !(Parents[0].get<InitListExpr>() ||
                                Parents[0].get<CXXParenListInitExpr>())) {
        UsedDefaults.insert(Use->getField());
        return true;
      }
      if (!SeenDefaults.insert(Use->getField()).second)
        return true;
      CRoot Root;
      Root.Kind = ERootKind::DefaultInitializer;
      Root.Field = Use->getField();
      Root.Default = Use->getField()->getInClassInitializer()
                         ? Use->getField()->getInClassInitializer()
                         : Use->getExpr();
      Roots.push_back(Root);
      TraverseStmt(const_cast<Expr *>(Root.Default));
      return true;
    }
    bool VisitBlockExpr(BlockExpr *Block) {
      if (const std::optional<EExclusion> Reason =
              notARoot(Block->getBlockDecl())) {
        exclude(Block->getBlockDecl(), *Reason);
        return true;
      }
      if (!Block->getBody() || !Seen.insert(Block->getBlockDecl()).second)
        return true;
      CRoot Root;
      Root.Kind = ERootKind::Block;
      Root.Block = Block;
      Roots.push_back(Root);
      return true;
    }
    bool VisitObjCMethodDecl(ObjCMethodDecl *Method) {
      if (!Method->hasBody() || !Method->getBody() ||
          !Seen.insert(Method).second)
        return true;
      CRoot Root;
      Root.Kind = ERootKind::ObjCMethod;
      Root.Method = Method;
      Roots.push_back(Root);
      return true;
    }
    bool VisitVarDecl(VarDecl *Variable) {
      // A default argument where it is written, also of a function no call
      // uses it in: what a rule judges where it is written (CONTRACTS.md
      // §2.0.2).
      if (const auto *Parameter = dyn_cast<ParmVarDecl>(Variable);
          bWrittenDefaults && Parameter && Parameter->hasDefaultArg() &&
          !Parameter->hasUninstantiatedDefaultArg() &&
          !Parameter->hasUnparsedDefaultArg() && Parameter->getDefaultArg() &&
          !Parameter->getDefaultArg()->isValueDependent() &&
          !Parameter->isTemplated() &&
          SeenDefaults.insert(Parameter).second) {
        CRoot Root;
        Root.Kind = ERootKind::DefaultArgument;
        Root.Parameter = Parameter;
        Root.Default = Parameter->getDefaultArg();
        Roots.push_back(Root);
        TraverseStmt(const_cast<Expr *>(Root.Default));
        return true;
      }
      if (!Variable->hasGlobalStorage() || Variable->isStaticLocal() ||
          !Variable->getInit() || isa<ParmVarDecl>(Variable))
        return true;
      if (const std::optional<EExclusion> Reason = notARoot(Variable)) {
        exclude(Variable, *Reason);
        return true;
      }
      if (!Seen.insert(Variable).second)
        return true;
      CRoot Root;
      Root.Kind = ERootKind::VariableInitializer;
      Root.Variable = Variable;
      Roots.push_back(Root);
      return true;
    }
  };
  CFinder Finder(Context);
  Finder.bWrittenDefaults = bWrittenDefaults;
  Finder.Exclusions = Exclusions;
  Finder.Annotated = Annotated;
  const std::vector<Decl *> Scope = Context.getTraversalScope();
  Finder.bScoped =
      Scope.size() != 1 || !isa<TranslationUnitDecl>(Scope.front());
  if (Within.empty())
    Finder.TraverseDecl(Context.getTranslationUnitDecl());
  for (const Decl *Each : Within)
    Finder.TraverseDecl(const_cast<Decl *>(Each));
  if (bWrittenDefaults)
    for (const FieldDecl *Field : Finder.WrittenDefaults)
      if (!Finder.UsedDefaults.contains(Field) &&
          Finder.SeenDefaults.insert(Field).second) {
        CRoot Root;
        Root.Kind = ERootKind::DefaultInitializer;
        Root.Field = Field;
        Root.Default = Field->getInClassInitializer();
        Finder.Roots.push_back(Root);
      }
  // The call operator of a closure whose lambda expression no traversal
  // meets: a closure type clang instantiates for a default template
  // argument, where the lambda is written in the template's parameter list.
  // Such a closure captures nothing (it is written outside any function).
  // Its body is traversed then (the traversal didn't enter it): the lambdas,
  // blocks and defaults in it, and the closure types it names, each in turn.
  // One written in the body of another such closure's call operator is met by
  // that body's traversal, with its lambda expression, so the outer one first.
  auto Take = [&](const CXXMethodDecl *Operator, auto &&Take) -> void {
    if (Finder.Met.contains(Operator->getParent()) ||
        !Operator->doesThisDeclarationHaveABody() ||
        Finder.Seen.contains(Operator))
      return;
    if (const auto *Around = dyn_cast<CXXMethodDecl>(
            Operator->getParent()->getDeclContext());
        Around && Around->getParent()->isLambda())
      Take(Around, Take);
    if (Finder.Met.contains(Operator->getParent()) ||
        Finder.Seen.contains(Operator))
      return;
    Finder.function(Operator);
    if (Finder.Seen.contains(Operator))
      Finder.TraverseStmt(const_cast<Stmt *>(Operator->getBody()));
  };
  for (size_t i = 0; i < Finder.Closures.size(); ++i)
    Take(Finder.Closures[i], Take);
  // The closures no traversal met, from the declaration contexts clang keeps
  // them in (a lambda's class is reached only through its lambda expression):
  // one whose call operator is used is a root like those found by type
  // above; one nothing uses never runs (clang makes such closures when it
  // substitutes a template's signature for deduction). Of the whole
  // translation unit only.
  if (Within.empty()) {
    // Each context with whether it is in a closure nothing uses (whose
    // functions, those of its local classes too, never run).
    llvm::SmallVector<std::pair<const DeclContext *, bool>, 64> Work;
    llvm::DenseSet<const Decl *> Walked;
    // In a compile that makes only some of the unit's definitions (madeHere),
    // what it makes; what a precompiled header has was looked at when it was
    // built.
    const auto Made = madeHere(Context);
    if (!Made)
      noteWholeUnitWalk(Context, "closures");
    auto OfHeader = [&](const Decl *Each) {
      return Made && Each->isFromASTFile();
    };
    if (Made)
      for (const Decl *Each : llvm::reverse(*Made)) {
        // The call operator of a closure of the header, which a unit makes
        // only of a generic one.
        if (const auto *Method = dyn_cast<CXXMethodDecl>(Each);
            Method && Method->getParent()->isLambda() &&
            Method->getParent()->isFromASTFile() && Method->isUsed())
          Take(Method, Take);
        if (const auto *In = dyn_cast<DeclContext>(Each);
            In && Walked.insert(Each).second)
          Work.push_back({In, false});
      }
    Work.push_back({Context.getTranslationUnitDecl(), false});
    while (!Work.empty()) {
      const auto [In, bInUnused] = Work.pop_back_val();
      for (const Decl *Each : declaredHere(In, !Made)) {
        if (const auto *Template = dyn_cast<FunctionTemplateDecl>(Each)) {
          for (const FunctionDecl *Function :
               snapshotOf(Template->specializations()))
            if (!OfHeader(Function) && Walked.insert(Function).second)
              Work.push_back({Function, bInUnused});
          Each = Template->getTemplatedDecl();
        } else if (const auto *Template = dyn_cast<ClassTemplateDecl>(Each)) {
          for (const auto *Class : snapshotOf(Template->specializations()))
            if (!OfHeader(Class) && Walked.insert(Class).second)
              Work.push_back({Class, bInUnused});
          Each = Template->getTemplatedDecl();
        } else if (const auto *Friend = dyn_cast<FriendDecl>(Each)) {
          Each = Friend->getFriendDecl();
          if (Each && OfHeader(Each))
            continue;
        }
        const auto *Inner = dyn_cast_or_null<DeclContext>(Each);
        if (!Inner || !Walked.insert(Each).second)
          continue;
        if (const auto *Function = dyn_cast<FunctionDecl>(Each);
            Function && bInUnused && Function->doesThisDeclarationHaveABody())
          Finder.exclude(Function, EExclusion::NeverUsed);
        const auto *Class = dyn_cast<CXXRecordDecl>(Each);
        if (!Class || !Class->isLambda() || Finder.Met.contains(Class)) {
          Work.push_back({Inner, bInUnused});
          continue;
        }
        llvm::SmallVector<const CXXMethodDecl *, 2> Operators;
        if (const FunctionTemplateDecl *Generic =
                Class->getDependentLambdaCallOperator()) {
          for (const FunctionDecl *Specialization :
               snapshotOf(Generic->specializations()))
            if (const auto *Method = dyn_cast<CXXMethodDecl>(Specialization))
              Operators.push_back(Method);
        } else if (const CXXMethodDecl *Operator =
                       Class->getLambdaCallOperator())
          Operators.push_back(Operator);
        bool bUsed = false;
        for (const CXXMethodDecl *Operator : Operators)
          bUsed |= Operator->isUsed() || Finder.Seen.contains(Operator);
        if (bUsed)
          for (const CXXMethodDecl *Operator : Operators)
            Take(Operator, Take);
        if (!bUsed)
          Finder.exclude(Class, EExclusion::NeverUsed);
        Work.push_back({Inner, bInUnused || !bUsed});
      }
    }
  }
  // Every closure class of the AST with a call operator that is used: also
  // one written where no traversal and no declaration context reaches it (a
  // lambda as a non-type template argument, the type of `decltype(lambda)`
  // as a type argument). Of the whole translation unit only.
  if (const auto Made = madeHere(Context); Within.empty())
    // (By index, the size read each turn: what is asked below can load types
    // from a precompiled header, which grows the list and can move it.)
    for (size_t iType = 0; iType < Context.getTypes().size(); ++iType) {
      const Type *Each = Context.getTypes()[iType];
      const auto *Class =
          isa<RecordType>(Each) ? Each->getAsCXXRecordDecl() : nullptr;
      if (!Class || (Made && Class->isFromASTFile()) || !Class->isLambda() ||
          Class->isDependentContext() || Finder.Met.contains(Class))
        continue;
      llvm::SmallVector<const CXXMethodDecl *, 2> Operators;
      if (const FunctionTemplateDecl *Generic =
              Class->getDependentLambdaCallOperator()) {
        for (const FunctionDecl *Specialization :
             snapshotOf(Generic->specializations()))
          if (const auto *Method = dyn_cast<CXXMethodDecl>(Specialization))
            Operators.push_back(Method);
      } else if (const CXXMethodDecl *Operator = Class->getLambdaCallOperator())
        Operators.push_back(Operator);
      for (const CXXMethodDecl *Operator : Operators)
        if (Operator->isUsed())
          Take(Operator, Take);
    }
  // Every root's definition is accounted for (CExclusions::Accounted).
  if (Exclusions)
    for (const CRoot &Root : Finder.Roots)
      for (const Decl *Declared :
           {static_cast<const Decl *>(Root.Function),
            static_cast<const Decl *>(Root.Method),
            static_cast<const Decl *>(Root.Block ? Root.Block->getBlockDecl()
                                                 : nullptr)})
        if (Declared)
          Exclusions->Accounted.insert(Declared);
  return std::move(Finder.Roots);
}

// One case per reason, no default: a reason added without its text and its
// justification doesn't compile.
#pragma clang diagnostic push
#pragma clang diagnostic error "-Wswitch"
const char *exclusionText(EExclusion Reason) {
  switch (Reason) {
  case EExclusion::TemplatedPattern:
    return "a templated pattern";
  case EExclusion::NeverInstantiated:
    return "a templated pattern never instantiated";
  case EExclusion::NeverUsed:
    return "a closure never used";
  case EExclusion::ConstantInitializer:
    return "a constant initializer";
  case EExclusion::ImmediateFunction:
    return "an immediate function";
  case EExclusion::StaticInvoker:
    return "a lambda's static invoker";
  case EExclusion::NeverDefined:
    return "a specialization never defined";
  case EExclusion::InvalidDeclaration:
    return "an invalid declaration";
  case EExclusion::CalledInPlace:
    return "a lambda called in place";
  case EExclusion::SystemHeaderCode:
    return "code in a system header";
  case EExclusion::UnevaluatedOperand:
    return "an unevaluated operand";
  case EExclusion::DiscardedBranch:
    return "a discarded branch";
  case EExclusion::CompileTimeBranch:
    return "the compile-time branch of if consteval";
  case EExclusion::OwnRoot:
    return "a root of its own";
  case EExclusion::SubstitutedArgument:
    return "a substituted template argument";
  case EExclusion::UnknownEffect:
    return "an expression lowered to unknown";
  case EExclusion::SameFinding:
    return "the same finding";
  case EExclusion::NoRuleHas:
    return "a root no rule that runs has a sink in";
  case EExclusion::OutsideScope:
    return "a lambda in a definition outside the traversal scope";
  case EExclusion::DependentInRoot:
    return "a dependent expression in a root";
  case EExclusion::NoLocation:
    return "no location";
  case EExclusion::NotAnnotated:
    return "a finding of no annotated declaration";
  }
  return "";
}

bool exclusionJustified(EExclusion Reason) {
  switch (Reason) {
  // What the language says doesn't run, or runs elsewhere, or is the same:
  // CONTRACTS.md §2.5.0's closed list (after the ninth audit), §5.6, §5.7.
  case EExclusion::TemplatedPattern:
  case EExclusion::NeverInstantiated:
  case EExclusion::NeverUsed:
  case EExclusion::ConstantInitializer:
  case EExclusion::ImmediateFunction:
  case EExclusion::StaticInvoker:
  case EExclusion::NeverDefined:
  case EExclusion::InvalidDeclaration:
  case EExclusion::CalledInPlace:
  case EExclusion::SystemHeaderCode:
  case EExclusion::UnevaluatedOperand:
  case EExclusion::DiscardedBranch:
  case EExclusion::CompileTimeBranch:
  case EExclusion::OwnRoot:
  case EExclusion::SubstitutedArgument:
  case EExclusion::UnknownEffect:
  case EExclusion::SameFinding:
  // No sink of any rule that runs is in it (a body-verifying rule's are all
  // in the functions carrying its annotation).
  case EExclusion::NoRuleHas:
  // Checked where its definition is (the plugin's scope).
  case EExclusion::OutsideScope:
    return true;
  // Never to occur.
  case EExclusion::DependentInRoot:
  case EExclusion::NoLocation:
  case EExclusion::NotAnnotated:
    return false;
  }
  return false;
}
#pragma clang diagnostic pop

bool hasThreadStorage(const VarDecl *Variable) {
  // `thread_local`, `__thread`, `_Thread_local` and `__declspec(thread)`
  // (getTLSKind; the storage duration knows only the first three), and an
  // OpenMP `threadprivate` variable, which getTLSKind knows only where
  // OpenMP uses TLS for it. On any declaration of the variable: a pragma
  // marks the declaration it follows.
  for (const VarDecl *Each : Variable->redecls())
    if (Each->getTLSKind() != VarDecl::TLS_None ||
        Each->hasAttr<OMPThreadPrivateDeclAttr>())
      return true;
  return false;
}

const Expr *splicedThreadLocalInitializer(const VarDecl *Variable) {
  // Not a static local's, whose declaration runs it (LOWERING.md §5.9).
  if (!Variable || Variable->isStaticLocal() ||
      (Variable->getStorageDuration() != SD_Thread &&
       Variable->getStorageDuration() != SD_Static) ||
      !hasThreadStorage(Variable))
    return nullptr;
  const VarDecl *Defined = nullptr;
  const Expr *Init = Variable->getAnyInitializer(Defined);
  if (!Init || !Defined || Defined->getTLSKind() != VarDecl::TLS_Dynamic ||
      Defined->hasConstantInitialization())
    return nullptr;
  return Init;
}

const LambdaExpr *registrationCallback(const DeclStmt *Declaration,
                                       const VarDecl **Guard,
                                       const CoawaitExpr **Await) {
  if (!Declaration || !Declaration->isSingleDecl())
    return nullptr;
  const auto *Made = dyn_cast<VarDecl>(Declaration->getSingleDecl());
  if (!Made || !Made->hasLocalStorage() || Made->isStaticLocal() ||
      Made->getType()->isReferenceType() || !Made->getInit())
    return nullptr;
  const auto *Awaited =
      dyn_cast<CoawaitExpr>(Made->getInit()->IgnoreImplicit()->IgnoreParens());
  const auto *Call =
      Awaited ? dyn_cast<CallExpr>(
                    Awaited->getOperand()->IgnoreImplicit()->IgnoreParens())
              : nullptr;
  const FunctionDecl *Callee = Call ? Call->getDirectCallee() : nullptr;
  if (!hasQualifiedName(Callee, ResumeFunctions) || Call->getNumArgs() != 1)
    return nullptr;
  const Expr *Argument = Call->getArg(0)->IgnoreImplicit();
  for (;;) {
    Argument = Argument->IgnoreParens()->IgnoreImplicit();
    if (const auto *Materialized =
            dyn_cast<MaterializeTemporaryExpr>(Argument)) {
      Argument = Materialized->getSubExpr();
      continue;
    }
    break;
  }
  const auto *Callback = dyn_cast<LambdaExpr>(Argument);
  if (!Callback || Callback->isGenericLambda() ||
      isa_and_nonnull<CoroutineBodyStmt>(
          Callback->getCallOperator()->getBody()))
    return nullptr;
  if (Guard)
    *Guard = Made;
  if (Await)
    *Await = Awaited;
  return Callback;
}

const Decl *outermostDefinition(const Decl *Within) {
  const Decl *Outer = Within;
  for (int Depth = 0; Depth < 64; ++Depth) {
    const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Outer);
    if (!Method || !Method->getParent()->isLambda())
      break;
    const CXXRecordDecl *Closure = Method->getParent();
    if (const Decl *In = Closure->getLambdaContextDecl();
        isa_and_nonnull<FieldDecl, VarDecl>(In) && !isa<ParmVarDecl>(In)) {
      Outer = In;
      break;
    }
    Outer = dyn_cast_or_null<Decl>(Closure->getDeclContext());
  }
  return Outer;
}

std::vector<CForeignView> foreignViews(const Decl *Outer, ASTContext &Context) {
  const CXXRecordDecl *Actor = nullptr;
  if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Outer))
    Actor = Method->getParent()->getCanonicalDecl();
  else if (const auto *Field = dyn_cast_or_null<FieldDecl>(Outer))
    Actor = cast<CXXRecordDecl>(Field->getParent())->getCanonicalDecl();
  struct CViews : TCVisitOnce<CViews> {
    ASTContext &Context;
    const CXXRecordDecl *Actor;
    std::vector<CForeignView> Views;
    llvm::DenseSet<const Stmt *> Seen;
    CViews(ASTContext &Context, const CXXRecordDecl *Actor)
        : Context(Context), Actor(Actor) {}
    bool shouldVisitImplicitCode() const { return true; }
    bool TraverseStmt(Stmt *S, DataRecursionQueue * = nullptr) {
      if (!S || !Seen.insert(S).second)
        return true;
      return RecursiveASTVisitor<CViews>::TraverseStmt(S);
    }
    // Every closure written in it is part of it: a generic lambda's body as
    // each specialization of its call operator.
    bool VisitLambdaExpr(LambdaExpr *E) {
      if (const CXXRecordDecl *Closure = E->getLambdaClass())
        if (const FunctionTemplateDecl *Template =
                Closure->getDependentLambdaCallOperator())
          for (const FunctionDecl *Specialization :
               snapshotOf(Template->specializations()))
            TraverseStmt(const_cast<Stmt *>(Specialization->getBody()));
      return true;
    }
    // Code the checks never verify: a callee declared in a system header
    // (SystemHeaderCode), whatever body it has, or one that isn't known.
    bool unverified(const FunctionDecl *Callee) const {
      return !Callee || Context.getSourceManager().isInSystemHeader(
                            Callee->getCanonicalDecl()->getLocation());
    }
    // What a parameter of \p Type is given is a non-const view: a pointer or
    // reference to non-const, or what the callee doesn't type (variadic).
    static bool nonConstView(QualType Type) {
      if (Type.isNull())
        return true;
      if (Type->isPointerType())
        return !Type->getPointeeType().isConstQualified();
      if (Type->isReferenceType())
        return !Type.getNonReferenceType().isConstQualified();
      return false;
    }
    // \p Argument, given as a non-const view: of the object the function
    // acts on or of a data member reached from it, through casts, `*` and
    // `&`; \p View carries what the receiving declaration says.
    void given(const Expr *Argument, CForeignView View) {
      llvm::SmallVector<const FieldDecl *, 2> Fields;
      const Expr *E = Argument;
      for (int Depth = 0; E && Depth < 32; ++Depth) {
        E = E->IgnoreParenImpCasts();
        if (const auto *Cast = dyn_cast<ExplicitCastExpr>(E)) {
          E = Cast->getSubExpr();
          continue;
        }
        if (const auto *Unary = dyn_cast<UnaryOperator>(E);
            Unary && (Unary->getOpcode() == UO_Deref ||
                      Unary->getOpcode() == UO_AddrOf)) {
          E = Unary->getSubExpr();
          continue;
        }
        if (const auto *Member = dyn_cast<MemberExpr>(E)) {
          const auto *Field = dyn_cast<FieldDecl>(Member->getMemberDecl());
          if (!Field)
            return;
          Fields.insert(Fields.begin(), Field);
          E = Member->getBase();
          continue;
        }
        break;
      }
      const auto *This = dyn_cast_or_null<CXXThisExpr>(E);
      const CXXRecordDecl *Of =
          This ? This->getType()->getPointeeCXXRecordDecl() : nullptr;
      if (!Actor || !Of || Of->getCanonicalDecl() != Actor)
        return;
      View.Fields = std::move(Fields);
      View.Location = Argument->getExprLoc();
      Views.push_back(std::move(View));
    }
    void arguments(const FunctionDecl *Callee,
                   const FunctionProtoType *Prototype,
                   llvm::ArrayRef<const Expr *> Arguments) {
      const unsigned nParameters =
          Callee ? Callee->getNumParams()
                 : (Prototype ? Prototype->getNumParams() : 0);
      for (unsigned k = 0; k < Arguments.size(); ++k) {
        const ParmVarDecl *Parameter =
            Callee && k < nParameters ? Callee->getParamDecl(k) : nullptr;
        const QualType Type =
            k >= nParameters ? QualType()
            : Parameter      ? Parameter->getType()
                             : Prototype->getParamType(k);
        if (!nonConstView(Type))
          continue;
        CForeignView View;
        View.bUnverifiedCode = unverified(Callee);
        View.bAnnotatedParameter =
            Parameter && hasAnnotation(Parameter, AnnotationActorEntries);
        given(Arguments[k], std::move(View));
      }
    }
    bool VisitCallExpr(CallExpr *Call) {
      const FunctionDecl *Callee = Call->getDirectCallee();
      const FunctionProtoType *Prototype = nullptr;
      if (!Callee) {
        // A call through a pointer or a reference: its type's parameters,
        // nothing that verifies them.
        const QualType CalleeType = Call->getCallee()->getType();
        const QualType FunctionType =
            CalleeType->isPointerType() ? CalleeType->getPointeeType()
            : CalleeType->isMemberFunctionPointerType()
                ? CalleeType->castAs<MemberPointerType>()->getPointeeType()
                : CalleeType;
        Prototype = FunctionType->getAs<FunctionProtoType>();
        if (!Prototype)
          return true;
      }
      llvm::ArrayRef<const Expr *> Arguments(Call->getArgs(),
                                             Call->getNumArgs());
      // The object of a non-const member function.
      if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
          Method && Method->isImplicitObjectMemberFunction()) {
        const Expr *Object = nullptr;
        if (const auto *MemberCall = dyn_cast<CXXMemberCallExpr>(Call))
          Object = MemberCall->getImplicitObjectArgument();
        else if (isa<CXXOperatorCallExpr>(Call) && !Arguments.empty()) {
          Object = Arguments.front();
          Arguments = Arguments.drop_front();
        }
        if (Object && !Method->isConst()) {
          CForeignView View;
          View.bUnverifiedCode = unverified(Method);
          // A member function of the object's own class (or a base of it).
          const CXXRecordDecl *ObjectClass =
              Object->getType()->isPointerType()
                  ? Object->getType()->getPointeeCXXRecordDecl()
                  : Object->getType()->getAsCXXRecordDecl();
          View.bOwnFunction =
              ObjectClass &&
              (ObjectClass->getCanonicalDecl() ==
                   Method->getParent()->getCanonicalDecl() ||
               (ObjectClass->hasDefinition() &&
                ObjectClass->isDerivedFrom(Method->getParent())));
          given(Object, std::move(View));
        }
      }
      arguments(Callee, Prototype, Arguments);
      return true;
    }
    bool VisitCXXConstructExpr(CXXConstructExpr *Construct) {
      const CXXConstructorDecl *Constructor = Construct->getConstructor();
      arguments(Constructor, nullptr,
                llvm::ArrayRef<const Expr *>(Construct->getArgs(),
                                             Construct->getNumArgs()));
      return true;
    }
  } Walk(Context, Actor);
  if (const auto *Function = dyn_cast_or_null<FunctionDecl>(Outer)) {
    Walk.TraverseStmt(const_cast<Stmt *>(Function->getBody()));
    if (const auto *Constructor = dyn_cast<CXXConstructorDecl>(Function))
      for (const CXXCtorInitializer *Initializer : Constructor->inits())
        Walk.TraverseStmt(const_cast<Expr *>(Initializer->getInit()));
  } else if (const auto *Field = dyn_cast_or_null<FieldDecl>(Outer))
    Walk.TraverseStmt(const_cast<Expr *>(Field->getInClassInitializer()));
  else if (const auto *Variable = dyn_cast_or_null<VarDecl>(Outer))
    Walk.TraverseStmt(const_cast<Expr *>(Variable->getInit()));
  return std::move(Walk.Views);
}

/// Whether \p Name, a name of a local variable in a closure's body, only reads
/// it: it is loaded or discarded, through parentheses, conditionals, what adds
/// const and a recognised move or forward. Everything else can change it out of
/// sight: a local reference to it, its address, a call it is lent to by
/// reference to const (whether that is one the cells pass lends a local to
/// isn't asked here).
static bool onlyReadsLocal(const Expr *Name, ASTContext &Context,
                           unsigned Depth = 0) {
  if (Depth >= 32)
    return false;
  TraversalKindScope AsIs(Context, TK_AsIs);
  // (Through every parent: a generic closure's specializations share what
  // doesn't depend on its parameters.)
  const auto Parents = parentsOf(Context, *Name);
  if (Parents.empty())
    return false;
  const Expr *At = Name;
  return llvm::all_of(Parents, [&](const DynTypedNode &Parent) {
    const auto *Above = Parent.get<Stmt>();
    if (!Above)
      return false;
    if (discardsChild(Above, At))
      return true;
    if (isa<ParenExpr, ExprWithCleanups, ConstantExpr>(Above))
      return onlyReadsLocal(cast<Expr>(Above), Context, Depth + 1);
    if (const auto *Conditional = dyn_cast<AbstractConditionalOperator>(Above);
        Conditional && Conditional->isGLValue() &&
        Conditional->getCond() != At)
      return onlyReadsLocal(Conditional, Context, Depth + 1);
    if (const auto *Cast = dyn_cast<ImplicitCastExpr>(Above)) {
      if (Cast->getCastKind() == CK_LValueToRValue)
        return true;
      return Cast->getCastKind() == CK_NoOp &&
             onlyReadsLocal(Cast, Context, Depth + 1);
    }
    // A recognised move or forward gives it back (by its declaration: a
    // function that only has the name can do anything).
    if (const auto *Call = dyn_cast<CallExpr>(Above);
        Call && isRecognisedMoveOrForward(Call) && Call->getArg(0) == At)
      return onlyReadsLocal(Call, Context, Depth + 1);
    const auto *Cast = dyn_cast<ExplicitCastExpr>(Above);
    return Cast && Cast->getCastKind() == CK_ToVoid;
  });
}

/// Whether the body of \p Function, or of a closure written in it, stores into
/// \p Captured or forms a view of it that isn't const by the const-view
/// condition; with \p bOnlyReads, does anything but read it (onlyReadsLocal).
static bool changesCaptured(const FunctionDecl *Function,
                            const VarDecl *Captured, ASTContext &Context,
                            bool bOnlyReads = false) {
  // Each name of it, and whether one is stored into (an assignment, a step):
  // the left side of an assignment is a store, not a view.
  struct CNames : TCVisitOnce<CNames> {
    const VarDecl *Captured;
    /// Each with the function whose body it is written in.
    llvm::SmallVector<std::pair<const DeclRefExpr *, const FunctionDecl *>, 4>
        Found;
    const FunctionDecl *In;
    bool bStored = false;
    CNames(const VarDecl *Captured, const FunctionDecl *In)
        : Captured(Captured), In(In) {}
    bool shouldVisitImplicitCode() const { return true; }
    bool names(const Expr *E) const {
      const auto *Named = dyn_cast<DeclRefExpr>(E->IgnoreParenImpCasts());
      return Named && Named->getDecl()->getCanonicalDecl() ==
                          Captured->getCanonicalDecl();
    }
    bool VisitDeclRefExpr(DeclRefExpr *E) {
      if (names(E))
        Found.push_back({E, In});
      return true;
    }
    bool VisitBinaryOperator(BinaryOperator *E) {
      if (E->isAssignmentOp() && names(E->getLHS()))
        bStored = true;
      return true;
    }
    bool VisitUnaryOperator(UnaryOperator *E) {
      if (E->isIncrementDecrementOp() && names(E->getSubExpr()))
        bStored = true;
      return true;
    }
    /// The names that only initialize a plain by-reference capture of a
    /// closure written in it: what that closure does with it is told by the
    /// names in its body.
    llvm::DenseSet<const Expr *> Captures;
    // A generic closure written in it: the bodies of its specializations.
    bool VisitLambdaExpr(LambdaExpr *E) {
      unsigned i = 0;
      for (const LambdaCapture &Capture : E->captures()) {
        const Expr *Init = E->capture_init_begin()[i++];
        if (Init && Capture.capturesVariable() &&
            Capture.getCaptureKind() == LCK_ByRef &&
            !Capture.getCapturedVar()->isInitCapture())
          Captures.insert(Init->IgnoreParenImpCasts());
      }
      if (const FunctionTemplateDecl *Template = E->getDependentCallOperator())
        for (const FunctionDecl *Each : snapshotOf(Template->specializations()))
          if (Each->getBody()) {
            const FunctionDecl *const Around = In;
            In = Each;
            TraverseStmt(const_cast<Stmt *>(Each->getBody()));
            In = Around;
          }
      return true;
    }
  };
  if (!Function->getBody())
    return false;
  CNames Names(Captured, Function);
  Names.TraverseStmt(const_cast<Stmt *>(Function->getBody()));
  if (Names.bStored)
    return true;
  return llvm::any_of(Names.Found, [&](const auto &Named) {
    if (Names.Captures.contains(Named.first))
      return false;
    return bOnlyReads ? !onlyReadsLocal(Named.first, Context)
                      : !COldFormation(Context, Named.second)
                             .isConst(Named.first, Captured);
  });
}

bool changedByOtherSpecialization(const FunctionDecl *Operator,
                                  const VarDecl *Captured,
                                  ASTContext &Context) {
  const FunctionTemplateDecl *Template =
      Operator ? Operator->getPrimaryTemplate() : nullptr;
  if (!Template || !Captured)
    return false;
  return llvm::any_of(
      snapshotOf(Template->specializations()), [&](const FunctionDecl *Each) {
        return Each->getCanonicalDecl() != Operator->getCanonicalDecl() &&
               changesCaptured(Each, Captured, Context);
      });
}

bool closureOnlyReads(const CXXRecordDecl *Closure, const VarDecl *Captured,
                      ASTContext &Context) {
  struct CReads {
    std::map<std::pair<const Decl *, const Decl *>, bool> Of;
  };
  if (!Closure || !Closure->isLambda() || !Captured)
    return false;
  const auto [It, bNew] =
      bodyCache<CReads>(Context).Of.try_emplace({Closure, Captured}, false);
  if (!bNew)
    return It->second;
  if (const FunctionTemplateDecl *Template =
          Closure->getDependentLambdaCallOperator())
    It->second = llvm::none_of(
        snapshotOf(Template->specializations()), [&](const FunctionDecl *Each) {
          return changesCaptured(Each, Captured, Context,
                                 /*bOnlyReads=*/true);
        });
  else if (const CXXMethodDecl *Operator = Closure->getLambdaCallOperator())
    It->second = Operator->getBody() &&
                 !changesCaptured(Operator, Captured, Context,
                                  /*bOnlyReads=*/true);
  return It->second;
}

/// The call \p Lambda is given to that runs it when the scope that makes it
/// ends (runsAtScopeEnd), or null; \p bAsyncDestroy: the cleanup argument of
/// an async destroy.
static const CallExpr *scopeEndCall(const LambdaExpr *Lambda,
                                    ASTContext &Context, bool &bAsyncDestroy) {
  bAsyncDestroy = false;
  if (!Lambda)
    return nullptr;
  // Through what only makes or keeps the closure object, to the call it is
  // given to.
  TraversalKindScope AsIs(Context, TK_AsIs);
  DynTypedNode Node = DynTypedNode::create(*Lambda);
  const Expr *Given = Lambda;
  for (int Depth = 0; Depth < 8; ++Depth) {
    const auto Parents = parentsOf(Context, Node);
    if (Parents.size() != 1)
      return nullptr;
    Node = Parents[0];
    const auto *Made = Node.get<Expr>();
    if (const auto *Call = dyn_cast_or_null<CallExpr>(Made)) {
      if (scopeExitOperand(Call) == Lambda) {
        // (Not the actor's scope exit, which dispatches it.)
        bool bRuns;
        if (const auto *Operator = dyn_cast<CXXOperatorCallExpr>(Call))
          bRuns = isScopeExitHelper(Operator->getArg(0), /*AlsoActor=*/false);
        else if (const CMemberCall Member = memberCallOf(Call))
          bRuns = isScopeExitHelper(Member->getImplicitObjectArgument(),
                                    /*AlsoActor=*/false);
        else
          bRuns = !calleeName(Call).contains("Actor");
        return bRuns ? Call : nullptr;
      }
      const CAsyncDestroyFunction Destroy =
          asyncDestroyOf(Call->getDirectCallee());
      bAsyncDestroy = Destroy.Function && Destroy.Cleanup &&
                      *Destroy.Cleanup < Call->getNumArgs() &&
                      Call->getArg(*Destroy.Cleanup) == Given;
      return bAsyncDestroy ? Call : nullptr;
    }
    if (!Made || !isa<MaterializeTemporaryExpr, CXXBindTemporaryExpr,
                      ImplicitCastExpr, ParenExpr, ExprWithCleanups,
                      CXXConstructExpr, CXXFunctionalCastExpr>(Made))
      return nullptr;
    Given = Made;
  }
  return nullptr;
}

CTemporaryEnd temporaryEnd(const Expr *Made, ASTContext &Context) {
  const CFullExpressionEnd End =
      fullExpressionEnd(Made, Context, /*bMaybe=*/false, /*Top=*/nullptr);
  // (Of a declaration or a `return`, the expression in it.)
  const Stmt *Within = End.bLeft ? nullptr : End.At;
  if (Within && End.Variable)
    Within = End.Variable->getInit();
  else if (const auto *Return = dyn_cast_or_null<ReturnStmt>(Within))
    Within = Return->getRetValue();
  return {End.Extending, End.bStatic, Within};
}

bool runsAtScopeEnd(const LambdaExpr *Lambda, ASTContext &Context) {
  bool bAsyncDestroy;
  return scopeEndCall(Lambda, Context, bAsyncDestroy) != nullptr;
}

bool localOwnerStaysLocal(const VarDecl *Owner, ASTContext &Context);

/// The local object that keeps \p Lambda (keptByLocalObject), itself or a part
/// of it, or null. \p pItself: whether it gets the closure itself: by its own
/// name, a parameter declared to keep its argument of a function or constructor
/// of its own, with no conversion on the way that keeps it. Only then is it
/// told to stay there: given converted, as a copy or to a part of a local, what
/// keeps it can give it out, in its own body, a later function or a destructor,
/// until 7.2.1g holds the class to that (R230, R248). Only the question whether
/// it stays asks that; who holds it is said all the same, which other rules
/// ask. \p pBeside: of a parameter that is declared to keep only a copy, what
/// the same call is given for others that it is declared to keep: a copy can be
/// put into that too (R239).
static const VarDecl *
localKeepingObject(const Expr *Lambda, ASTContext &Context,
                   bool *pItself = nullptr,
                   llvm::SmallVectorImpl<const Expr *> *pBeside = nullptr) {
  if (!Lambda)
    return nullptr;
  auto LocalObject = [&](const Expr *Object) -> const VarDecl * {
    // (What a local owner gives by `->` or `*`, the object it owns: held by
    // the owner, which ends with its scope when it and every owner that
    // shares it stays local.)
    if (Object)
      if (const auto *Access =
              dyn_cast<CXXOperatorCallExpr>(Object->IgnoreParenImpCasts());
          Access && Access->getNumArgs() == 1 &&
          (Access->getOperator() == OO_Arrow ||
           Access->getOperator() == OO_Star)) {
        const auto *Named =
            dyn_cast<DeclRefExpr>(Access->getArg(0)->IgnoreParenImpCasts());
        const auto *Owner =
            Named ? dyn_cast<VarDecl>(Named->getDecl()) : nullptr;
        const EOwnerKind Kind =
            Owner ? ownerKindOf(Owner->getType(), Context) : EOwnerKind::None;
        if (Owner && Owner->hasLocalStorage() &&
            !Owner->getType()->isReferenceType() && !Owner->isStaticLocal() &&
            (Kind == EOwnerKind::Unique ||
             ((Kind == EOwnerKind::Shared || Kind == EOwnerKind::SharedBuffer) &&
              localOwnerStaysLocal(Owner, Context))))
          return Owner;
        return nullptr;
      }
    // (Not a pointer variable, which is no holder: what it points to, when
    // that is a local's own storage, or by declaration a part of a local: an
    // element of a list.)
    if (const VarDecl *Local = localObjectOf(Object, Context))
      return Local;
    llvm::SmallVector<const VarDecl *, 2> Designated;
    bool bUntold = !Object;
    if (Object)
      designatedVariables(Object, !Object->getType()->isPointerType(), Context,
                          Designated, &bUntold);
    return !bUntold && Designated.size() == 1 &&
                   Designated[0]->hasLocalStorage() &&
                   !isa<ParmVarDecl>(Designated[0])
               ? Designated[0]
               : nullptr;
  };
  TraversalKindScope AsIs(Context, TK_AsIs);
  DynTypedNode Node = DynTypedNode::create(*Lambda);
  const Expr *Given = Lambda;
  // Whether what is given on is made of it by a conversion that keeps it.
  bool bConverted = false;
  auto Beside = [&](const FunctionDecl *Callee,
                    llvm::ArrayRef<const Expr *> Arguments, unsigned iGiven) {
    if (!pBeside || iGiven >= Callee->getNumParams() ||
        keepsArgument(Callee, iGiven) || !keepsCopyOfArgument(Callee, iGiven))
      return;
    for (unsigned i = 0; i < Arguments.size() && i < Callee->getNumParams();
         ++i) {
      // (A number that is narrower than an address, or a value of such, takes
      // nothing.)
      QualType Into = Callee->getParamDecl(i)->getType().getNonReferenceType();
      if (Into->isPointerType())
        Into = Into->getPointeeType();
      if (i != iGiven && keepsArgument(Callee, i) &&
          (!isIndependentType(Into, Context) ||
           (Into->isIntegralOrEnumerationType() &&
            Context.getTypeSize(Into) >=
                Context.getTypeSize(Context.VoidPtrTy))))
        pBeside->push_back(Arguments[i]);
    }
  };
  for (int Depth = 0; Depth < 8; ++Depth) {
    const auto Parents = parentsOf(Context, Node);
    if (Parents.size() != 1)
      return nullptr;
    Node = Parents[0];
    const auto *Made = Node.get<Expr>();
    // (A closure that a call gives, in a local of its own.)
    if (const auto *Local = Node.get<VarDecl>();
        Local && isa<CallExpr>(Lambda) && Local->hasLocalStorage() &&
        !Local->getType()->isReferenceType()) {
      if (pItself)
        *pItself = !bConverted;
      return Local;
    }
    // The parameter it is given to, of the object that keeps it.
    auto KeptAt = [&](const FunctionDecl *Callee, unsigned iParameter) {
      const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
      return Callee && iParameter < Callee->getNumParams() &&
             (keepsValueOf(Callee, iParameter) ||
              // (A function object that is listed keeps what it is made of or
              // assigned, whatever its functions declare.)
              ((isa_and_nonnull<CXXConstructorDecl>(Method) ||
                (Method && Method->getOverloadedOperator() == OO_Equal)) &&
               isSynchronousFunctionType(
                   Context.getCanonicalTagType(Method->getParent()), Context)));
    };
    if (const auto *Construct = dyn_cast_or_null<CXXConstructExpr>(Made);
        Construct && !Construct->isElidable()) {
      for (unsigned k = 0; k < Construct->getNumArgs(); ++k)
        if (Construct->getArg(k) == Given) {
          // (A conversion that holds it, `TCFunction` made of it: what is
          // done with that object is done with it.)
          if (!KeptAt(Construct->getConstructor(), k))
            break;
          // (The variable it initializes, through the cleanups of the
          // temporaries made for its arguments.)
          const Expr *Initializer = Construct;
          auto Holders = parentsOf(Context, *Initializer);
          for (int Up = 0; Up < 4 && Holders.size() == 1; ++Up) {
            const auto *Cleanups = Holders[0].get<ExprWithCleanups>();
            if (!Cleanups)
              break;
            Initializer = Cleanups;
            Holders = parentsOf(Context, *Initializer);
          }
          const auto *Local =
              Holders.size() == 1 ? Holders[0].get<VarDecl>() : nullptr;
          if (Local && Local->hasLocalStorage() &&
              !Local->getType()->isReferenceType()) {
            if (pItself)
              *pItself =
                  !bConverted && keepsArgument(Construct->getConstructor(), k);
            Beside(Construct->getConstructor(),
                   llvm::ArrayRef<const Expr *>(Construct->getArgs(),
                                                Construct->getNumArgs()),
                   k);
            return Local;
          }
          // (A temporary holder that keeps it, a function object made of the
          // closure whose constructor declares so: what it is given to
          // decides, as for one that declares nothing.)
          bConverted |= keepsArgument(Construct->getConstructor(), k);
          break;
        }
      Given = Construct;
      continue;
    }
    if (const auto *Call = dyn_cast_or_null<CallExpr>(Made)) {
      const auto *Method =
          dyn_cast_or_null<CXXMethodDecl>(Call->getDirectCallee());
      if (!Method || !Method->isImplicitObjectMemberFunction())
        return nullptr;
      const Expr *Object = nullptr;
      unsigned First = 0;
      if (const auto *Member = dyn_cast<CXXMemberCallExpr>(Call))
        Object = Member->getImplicitObjectArgument();
      else if (isa<CXXOperatorCallExpr>(Call) && Call->getNumArgs() > 0) {
        Object = Call->getArg(0);
        First = 1;
      }
      for (unsigned k = First; k < Call->getNumArgs(); ++k)
        if (Call->getArg(k) == Given) {
          if (!KeptAt(Method, k - First))
            return nullptr;
          const VarDecl *Local = LocalObject(Object);
          if (Local && pItself) {
            const auto *Named =
                dyn_cast<DeclRefExpr>(Object->IgnoreParenImpCasts());
            *pItself = !bConverted && Named &&
                       !Named->getDecl()->getType()->isReferenceType() &&
                       keepsArgument(Method, k - First);
          }
          if (Local)
            Beside(Method,
                   llvm::ArrayRef<const Expr *>(Call->getArgs() + First,
                                                Call->getNumArgs() - First),
                   k - First);
          return Local;
        }
      return nullptr;
    }
    if (!Made || !isa<MaterializeTemporaryExpr, CXXBindTemporaryExpr,
                      ImplicitCastExpr, ParenExpr, ExprWithCleanups,
                      CXXConstructExpr, CXXFunctionalCastExpr>(Made))
      return nullptr;
    Given = Made;
  }
  return nullptr;
}

/// ownerNamedBy of an owner that owns it until its scope ends; else null.
static const VarDecl *owningLocal(const Expr *Value, bool bPlace,
                                  ASTContext &Context) {
  llvm::SmallVector<const CXXRecordDecl *, 2> Through;
  const VarDecl *Owner = ownerNamedBy(Value, bPlace, Context, Through);
  return Owner && ownsOneObject(Owner, Context) &&
                 llvm::all_of(Through,
                              [&](const CXXRecordDecl *Class) {
                                return onlyReachedThrough(Owner, Class, Context);
                              })
             ? Owner
             : nullptr;
}

/// Whether the local \p Keeper of a closure ends before \p Variable of a
/// function around that closure does: with the call, and the closure is written
/// where the variable is in scope (as holderEndsBefore, of a closure in the
/// operand of a `co_await` too, which has more than one parent).
static bool endsWithinScope(const VarDecl *Keeper, const VarDecl *Variable,
                            ASTContext &Context) {
  const LambdaExpr *Closure = nullptr;
  for (const DeclContext *Within = Keeper->getDeclContext();
       Within != Variable->getDeclContext();) {
    const auto *Operator = dyn_cast<CXXMethodDecl>(Within);
    if (!Operator || !Operator->getParent()->isLambda())
      return false;
    Closure = lambdaOfClosure(Operator->getParent(), Context);
    if (!Closure)
      return false;
    Within = Operator->getParent()->getDeclContext();
  }
  if (!Closure)
    return false;
  // The scope: the statement its declaration statement is in.
  TraversalKindScope AsIs(Context, TK_AsIs);
  auto Parents = parentsOf(Context, *Variable);
  const auto *Declaration =
      Parents.size() == 1 ? Parents[0].get<DeclStmt>() : nullptr;
  if (!Declaration)
    return false;
  Parents = parentsOf(Context, *Declaration);
  const Stmt *Scope = Parents.size() == 1 ? Parents[0].get<Stmt>() : nullptr;
  const SourceManager &SM = Context.getSourceManager();
  return Scope &&
         SM.isBeforeInTranslationUnit(Variable->getLocation(),
                                      Closure->getBeginLoc()) &&
         SM.isBeforeInTranslationUnit(Closure->getBeginLoc(),
                                      Scope->getEndLoc());
}

/// Whether \p Variable is in the closure \p Lambda itself: an init capture of
/// it, or a parameter or a local of its body or of a closure written there.
static bool ofClosureItself(const VarDecl *Variable, const LambdaExpr *Lambda) {
  for (const DeclContext *Within = Variable->getDeclContext(); Within;
       Within = Within->getParent())
    if (const auto *Operator = dyn_cast<CXXMethodDecl>(Within);
        Operator && Operator->getParent() == Lambda->getLambdaClass())
      return true;
  return false;
}

/// Whether everything the closure \p Lambda refers to by its captures ends
/// after the local \p Keeper, by any name: a capture by reference or of a
/// pointer, what it designates (designatedVariables); a copy of an object that
/// can refer to others, a closure too, what those are. What isn't told counts
/// as ending first.
static bool capturesOutlive(const LambdaExpr *Lambda, const VarDecl *Keeper,
                            ASTContext &Context, unsigned Depth = 0,
                            const ValueDecl *Only = nullptr) {
  if (Depth > 8)
    return false;
  auto VariableOutlives = [&](const VarDecl *Variable) {
    // (A parameter ends after every local of its function; a closure's ends
    // with its call, before what is declared around the closure.)
    if (isa<ParmVarDecl>(Variable) &&
        Variable->getDeclContext()->Encloses(Keeper->getDeclContext()))
      return true;
    // (What is the closure's own isn't something it refers to: a pointer it
    // captures by reference that its body points there.)
    return !Variable->hasLocalStorage() || ofClosureItself(Variable, Lambda) ||
           holderEndsBefore(Keeper, Variable, Context) ||
           endsWithinScope(Keeper, Variable, Context);
  };
  auto DesignatedOutlives = [&](const Expr *Value, bool bPlace,
                                bool bOnlyTold) {
    // (What a local owner owns ends with it.)
    if (const VarDecl *Owner = owningLocal(Value, bPlace, Context))
      return VariableOutlives(Owner);
    llvm::SmallVector<const VarDecl *, 4> Designated;
    bool bUntold = false;
    bool bPart = false;
    designatedVariables(Value, bPlace, Context, Designated, &bUntold,
                        /*pPointedTo=*/nullptr, &bPart);
    // (A part that a function gives can end before what it is of.)
    bUntold |= bPart;
    return (bOnlyTold || !bUntold) &&
           llvm::all_of(Designated, [&](const VarDecl *Variable) {
             // (A pointer parameter pointed elsewhere designates more than
             // what the caller gave.)
             llvm::SmallVector<const Expr *, 2> Assigned;
             if (!bOnlyTold && !bPlace && isa<ParmVarDecl>(Variable) &&
                 Variable->getType()->isPointerType())
               heldValues(Variable, Value, Context, Assigned);
             return Assigned.empty() && VariableOutlives(Variable);
           });
  };
  auto CopyOutlives = [&](const Expr *Value) {
    // The object copied, through the copy or move.
    while (true) {
      Value = Value->IgnoreImplicit()->IgnoreParens();
      if (const auto *Move = dyn_cast<CallExpr>(Value);
          Move && Move->getNumArgs() == 1 && Move->getDirectCallee() &&
          isListedMoveOrForward(Move->getDirectCallee())) {
        Value = Move->getArg(0);
        continue;
      }
      const auto *Copy = dyn_cast<CXXConstructExpr>(Value);
      if (!Copy || Copy->getNumArgs() == 0 ||
          !Copy->getConstructor()->isCopyOrMoveConstructor())
        break;
      Value = Copy->getArg(0);
    }
    const Expr *Made = Value;
    if (const auto *Name = dyn_cast<DeclRefExpr>(Value)) {
      const auto *Variable = dyn_cast<VarDecl>(Name->getDecl());
      if (!Variable)
        return false;
      // (What an object refers to outlives it, by its own rule.)
      if (!Variable->getType()->isReferenceType() && VariableOutlives(Variable))
        return true;
      // One that isn't changed refers to what it was made with.
      const CXXRecordDecl *Class = Variable->getType()->getAsCXXRecordDecl();
      Made = Variable->getType().isConstQualified() ||
                     (Class && Class->isLambda())
                 ? Variable->getInit()
                 : nullptr;
      if (!Made)
        return false;
      Made = Made->IgnoreImplicit()->IgnoreParens();
    }
    if (const auto *Inner = dyn_cast<LambdaExpr>(Made))
      return capturesOutlive(Inner, Keeper, Context, Depth + 1);
    llvm::SmallVector<CView, 4> Views;
    viewsMadeIn(Made, Views);
    return !Views.empty() && llvm::all_of(Views, [&](const CView &Each) {
      return DesignatedOutlives(Each.Value, Each.bPlace, false);
    });
  };
  auto Initializer = Lambda->capture_init_begin();
  for (const LambdaCapture &Each : Lambda->captures()) {
    const Expr *Value = *Initializer++;
    if (Each.capturesThis() || Each.capturesVLAType() ||
        (Only && (!Each.capturesVariable() || Each.getCapturedVar() != Only)))
      continue;
    if (!Value || !Each.capturesVariable())
      return false;
    const ValueDecl *Captured = Each.getCapturedVar();
    const QualType Type = Captured->getType();
    if (Each.getCaptureKind() == LCK_ByRef || Type->isReferenceType()) {
      // (By copy of a reference: the object it is bound to is copied.)
      const bool bCopied = Each.getCaptureKind() == LCK_ByCopy &&
                           !cast<VarDecl>(Captured)->isInitCapture();
      if (!bCopied) {
        if (!DesignatedOutlives(Value, /*bPlace=*/true, false))
          return false;
        // A pointer captured by reference: what it is told to point to.
        if (Type.getNonReferenceType()->isPointerType() &&
            !DesignatedOutlives(Value, /*bPlace=*/false, true))
          return false;
        continue;
      }
    }
    const QualType Copied = Type.getNonReferenceType();
    if (!canReferBack(Copied, Context))
      continue;
    // (A copy of a shared owner keeps what it owns.)
    if (const EOwnerKind Kind = ownerKindOf(Copied, Context);
        Each.getCaptureKind() == LCK_ByCopy &&
        (Kind == EOwnerKind::Shared || Kind == EOwnerKind::SharedBuffer))
      continue;
    if (!(Copied->isPointerType()
              ? DesignatedOutlives(Value, /*bPlace=*/false, false)
              : CopyOutlives(Value)))
      return false;
  }
  return true;
}

/// Whether what keeps \p Name, a name of a closure given to the object that
/// keeps it (localKeepingObject), is told to have a copy of the closure and not
/// its address, by the first function on the way that is given it: one that takes
/// it by value or copies it, one that declares it (DMibKeepsCopyOfArgument), or
/// the constructor or assignment of a listed function object. Any other can keep
/// the closure itself, a parameter of a template's own type that is declared
/// DMibKeepsArgument too.
static bool keptAsCopy(const Expr *Name, ASTContext &Context) {
  TraversalKindScope AsIs(Context, TK_AsIs);
  const Expr *Given = Name;
  for (int Depth = 0; Depth < 8; ++Depth) {
    const auto Parents = parentsOf(Context, *Given);
    const auto *Made = Parents.size() == 1 ? Parents[0].get<Expr>() : nullptr;
    if (!Made)
      return false;
    auto CopiedBy = [&](const FunctionDecl *Callee, const auto *Of,
                        unsigned Offset) {
      for (unsigned k = Offset; Callee && k < Of->getNumArgs(); ++k)
        if (Of->getArg(k) == Given) {
          if (k - Offset >= Callee->getNumParams())
            return false;
          const QualType Type = Callee->getParamDecl(k - Offset)->getType();
          const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
          const auto *Constructor = dyn_cast<CXXConstructorDecl>(Callee);
          return (!Type->isReferenceType() && !Type->isPointerType()) ||
                 keepsCopyOfArgument(Callee, k - Offset) ||
                 (Constructor && Constructor->isCopyOrMoveConstructor()) ||
                 ((Constructor ||
                   (Method && Method->getOverloadedOperator() == OO_Equal)) &&
                  isSynchronousFunctionType(
                      Context.getCanonicalTagType(Method->getParent()),
                      Context));
        }
      return false;
    };
    if (const auto *Construct = dyn_cast<CXXConstructExpr>(Made)) {
      if (!Construct->isElidable())
        return CopiedBy(Construct->getConstructor(), Construct, 0);
    } else if (const auto *Call = dyn_cast<CallExpr>(Made))
      return CopiedBy(Call->getDirectCallee(), Call,
                      isa<CXXOperatorCallExpr>(Call) ? 1 : 0);
    else if (!isa<MaterializeTemporaryExpr, CXXBindTemporaryExpr,
                  ImplicitCastExpr, ParenExpr, ExprWithCleanups,
                  CXXFunctionalCastExpr>(Made))
      return false;
    Given = Made;
  }
  return false;
}

/// Whether \p Lambda refers to nothing but locals named by its captures that end
/// after the local \p Keeper, and to what a parameter or `this` names: by what is
/// written only, which can be asked while it is worked out what runs in place
/// (capturesOutlive asks for the order of a body).
static bool plainCapturesOutlive(const LambdaExpr *Lambda, const VarDecl *Keeper,
                                 ASTContext &Context) {
  return llvm::all_of(Lambda->captures(), [&](const LambdaCapture &Each) {
    if (Each.capturesThis() || Each.capturesVLAType())
      return true;
    const auto *Variable = dyn_cast<VarDecl>(Each.getCapturedVar());
    if (!Variable || Variable->isInitCapture())
      return false;
    const QualType Type = Variable->getType();
    if (Each.getCaptureKind() == LCK_ByCopy)
      return !canReferBack(Type.getNonReferenceType(), Context);
    return !Type->isReferenceType() && !Type->isPointerType() &&
           (!Variable->hasLocalStorage() ||
            holderEndsBefore(Keeper, Variable, Context) ||
            endsWithinScope(Keeper, Variable, Context));
  });
}

/// The closure in place that returns \p Lambda, as it is, or null.
static const CXXMethodDecl *returnedByClosureInPlace(const LambdaExpr *Lambda,
                                                     ASTContext &Context) {
  TraversalKindScope AsIs(Context, TK_AsIs);
  DynTypedNode Node = DynTypedNode::create(*Lambda);
  bool bReturned = false;
  for (int Depth = 0; Depth < 64; ++Depth) {
    const auto Parents = parentsOf(Context, Node);
    if (Parents.empty())
      return nullptr;
    // (A closure's body is its call operator's and its expression's.)
    if (bReturned)
      for (const DynTypedNode &Each : Parents)
        if (const auto *Operator = Each.get<CXXMethodDecl>())
          return Operator->getParent()->isLambda() &&
                         closureInPlace(Operator->getParent(), Context)
                     ? Operator
                     : nullptr;
    if (Parents.size() != 1 && !bReturned)
      return nullptr;
    Node = Parents[0];
    if (bReturned) {
      if (!Node.get<Stmt>() || Node.get<LambdaExpr>())
        return nullptr;
      continue;
    }
    if (Node.get<ReturnStmt>())
      bReturned = true;
    else if (const auto *Above = Node.get<Expr>();
             !Above || !isa<MaterializeTemporaryExpr, CXXBindTemporaryExpr,
                            ImplicitCastExpr, ParenExpr, ExprWithCleanups>(
                           Above))
      return nullptr;
  }
  return nullptr;
}

namespace {
/// Of each closure and local that holds it, whether everything the closure
/// refers to ends after that local (capturesOutlive).
struct COutlives {
  llvm::DenseMap<std::pair<const LambdaExpr *, const VarDecl *>, bool> Of;
};
} // namespace

bool keptByEndingLocals(const LambdaExpr *Lambda, ASTContext &Context,
                        EGivenWay Way) {
  if (!Lambda)
    return false;
  auto Kept = [&](const Expr *Object) {
    return localsHoldingClosure(
        Object, Context, [&](llvm::ArrayRef<const VarDecl *> Holders) {
          return llvm::all_of(Holders, [&](const VarDecl *Holder) {
            // (Each closure and local once: all its calls ask the same.)
            auto &Known = bodyCache<COutlives>(Context).Of;
            const std::pair<const LambdaExpr *, const VarDecl *> Key{Lambda,
                                                                     Holder};
            if (const auto It = Known.find(Key); It != Known.end())
              return It->second;
            const bool bOutlive = capturesOutlive(Lambda, Holder, Context);
            bodyCache<COutlives>(Context).Of[Key] = bOutlive;
            return bOutlive;
          });
        },
        Way);
  };
  const CXXMethodDecl *Operator = returnedByClosureInPlace(Lambda, Context);
  if (!Operator)
    return Kept(Lambda);
  const auto Calls = closureCalls(Operator->getParent(), Context);
  return !Calls.empty() && llvm::all_of(Calls, [&](const CClosureCall &Each) {
    return Each.Site && Kept(Each.Site);
  });
}

bool captureKeptByEndingLocals(const LambdaExpr *Lambda,
                               const ValueDecl *Captured, ASTContext &Context,
                               EGivenWay Way) {
  return Lambda && Captured &&
         localsHoldingClosure(
             Lambda, Context,
             [&](llvm::ArrayRef<const VarDecl *> Holders) {
               return llvm::all_of(Holders, [&](const VarDecl *Holder) {
                 return capturesOutlive(Lambda, Holder, Context, 0, Captured);
               });
             },
             Way);
}

std::optional<bool> localKeeperStays(const LambdaExpr *Lambda,
                                     ASTContext &Context) {
  const VarDecl *Keeper = localKeepingObject(Lambda, Context);
  if (!Keeper)
    return std::nullopt;
  return holderStaysLocal(Keeper, Context, EHolds::Kept, Lambda);
}

bool keptByLocalObject(const LambdaExpr *Lambda, ASTContext &Context) {
  // (A local that is returned, moved from, copied into another object or
  // assigned to keeps it beyond the function.)
  bool bItself = false;
  const VarDecl *Keeper = localKeepingObject(Lambda, Context, &bItself);
  // (And it ends before what the closure refers to, 7.5.2.)
  return Keeper && bItself &&
         holderStaysLocal(Keeper, Context, EHolds::Kept, Lambda) &&
         capturesOutlive(Lambda, Keeper, Context);
}

/// Whether what \p Made gives, when it is the operand of a `co_await`, is
/// what the value the `co_await` gives holds, by declarations only: the
/// promise's `await_transform` declared to give back its argument
/// (DMibForwardsArgument, DMibReturnsPart()), an `operator co_await` and the
/// awaiter's `await_resume` declared in the object form (DMibReturnsPart(),
/// DMibReturnsReachable()); an `await_resume` giving nothing (void) gives
/// nothing of it. Not awaited: true.
static bool awaitGivesBack(const Expr *Made, ASTContext &Context) {
  TraversalKindScope AsIs(Context, TK_AsIs);
  const CoawaitExpr *Await = nullptr;
  DynTypedNode Node = DynTypedNode::create(*Made);
  for (int Depth = 0; Depth < 12 && !Await; ++Depth) {
    const auto Parents = parentsOf(Context, Node);
    for (const DynTypedNode &Parent : Parents)
      if ((Await = Parent.get<CoawaitExpr>()))
        break;
    if (Await || Parents.size() != 1)
      break;
    Node = Parents[0];
    const auto *Holder = Node.get<Expr>();
    if (!Holder ||
        !isa<MaterializeTemporaryExpr, CXXBindTemporaryExpr, ImplicitCastExpr,
             ParenExpr, ExprWithCleanups, CXXConstructExpr,
             CXXFunctionalCastExpr, OpaqueValueExpr>(Holder))
      return true;
  }
  if (!Await)
    return true;
  // What gives the awaiter, from the awaiter down to the operand.
  const Expr *Each = Await->getCommonExpr();
  for (int Depth = 0; Each && Depth < 8; ++Depth) {
    Each = Each->IgnoreImplicit();
    if (const auto *Opaque = dyn_cast<OpaqueValueExpr>(Each)) {
      Each = Opaque->getSourceExpr();
      continue;
    }
    const auto *Call = dyn_cast<CallExpr>(Each);
    const auto *Callee =
        Call ? dyn_cast_or_null<FunctionDecl>(Call->getCalleeDecl()) : nullptr;
    if (!Callee)
      break;
    // (What can be an object with static storage instead says of none that it is
    // awaited.)
    if (returnsPartOrStatic(Callee))
      return false;
    const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
    if (Method && Method->getOverloadedOperator() == OO_Coawait &&
        Method->isImplicitObjectMemberFunction()) {
      if (!resultDesignatesObject(Method))
        return false;
      const auto *Member = dyn_cast<CXXMemberCallExpr>(Call);
      Each = Member               ? Member->getImplicitObjectArgument()
             : Call->getNumArgs() ? Call->getArg(0)
                                  : nullptr;
      continue;
    }
    // A member function declared to give back a view of its object
    // (`.f_Wrap()`): what it is called on.
    if (Method && !isa<CXXOperatorCallExpr>(Call) &&
        Method->isImplicitObjectMemberFunction() &&
        resultDesignatesObject(Method)) {
      const auto *Member = dyn_cast<CXXMemberCallExpr>(Call);
      Each = Member ? Member->getImplicitObjectArgument() : nullptr;
      continue;
    }
    // `await_transform(operand)` of the promise, a free `operator co_await`:
    // its one argument.
    const unsigned First = isa<CXXOperatorCallExpr>(Call) && Method ? 1 : 0;
    if (Call->getNumArgs() != First + 1 ||
        !resultDesignatesParameter(Callee, 0))
      return false;
    Each = Call->getArg(First);
  }
  // What the `co_await` gives.
  const Expr *Resume = Await->getResumeExpr();
  Resume = Resume ? Resume->IgnoreImplicit() : nullptr;
  const auto *Call = dyn_cast_or_null<CXXMemberCallExpr>(Resume);
  const CXXMethodDecl *Method = Call ? Call->getMethodDecl() : nullptr;
  return Method && (Method->getReturnType()->isVoidType() ||
                    (resultDesignatesObject(Method) &&
                     !returnsPartOrStatic(Method)));
}

/// The call whose result \p Lambda is given into (givenIntoResult), or null:
/// awaited, only through what is declared to give it back (awaitGivesBack).
/// \p pOnlyCopied: whether the result only holds a copy of it
/// (DMibResultHoldsCopyOfArgument).
static const CallExpr *resultGivenInto(const LambdaExpr *Lambda,
                                       ASTContext &Context,
                                       bool *pOnlyCopied = nullptr) {
  if (!Lambda)
    return nullptr;
  // Through what only makes or keeps the closure object (a copy or move into
  // a parameter by value too), to the call it is given to.
  TraversalKindScope AsIs(Context, TK_AsIs);
  DynTypedNode Node = DynTypedNode::create(*Lambda);
  const Expr *Given = Lambda;
  for (int Depth = 0; Depth < 8; ++Depth) {
    const auto Parents = parentsOf(Context, Node);
    if (Parents.size() != 1)
      return nullptr;
    Node = Parents[0];
    const auto *Made = Node.get<Expr>();
    if (const auto *Call = dyn_cast_or_null<CallExpr>(Made)) {
      const FunctionDecl *Callee = Call->getDirectCallee();
      const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
      const unsigned Offset = isa<CXXOperatorCallExpr>(Call) && Method &&
                                      Method->isImplicitObjectMemberFunction()
                                  ? 1
                                  : 0;
      for (unsigned k = Offset; Callee && k < Call->getNumArgs(); ++k)
        if (Call->getArg(k) == Given) {
          if (pOnlyCopied)
            *pOnlyCopied = k - Offset < Callee->getNumParams() &&
                           !resultDesignatesParameter(Callee, k - Offset);
          return k - Offset < Callee->getNumParams() &&
                         (resultDesignatesParameter(Callee, k - Offset) ||
                          resultHoldsCopyOfParameter(Callee, k - Offset)) &&
                         !Callee->getReturnType()->isReferenceType() &&
                         !Callee->getReturnType()->isPointerType() &&
                         awaitGivesBack(Call, Context)
                     ? Call
                     : nullptr;
        }
      return nullptr;
    }
    if (!Made || !isa<MaterializeTemporaryExpr, CXXBindTemporaryExpr,
                      ImplicitCastExpr, ParenExpr, CXXConstructExpr>(Made))
      return nullptr;
    Given = Made;
  }
  return nullptr;
}

static const VarDecl *initializedLocal(const Expr *Made, ASTContext &Context);

/// Whether the copy of `*this` that \p Lambda captures can refer to anything.
static bool copiedThisRefersBack(const LambdaExpr *Lambda,
                                 ASTContext &Context) {
  llvm::DenseMap<const ValueDecl *, FieldDecl *> Captures;
  FieldDecl *This = nullptr;
  Lambda->getLambdaClass()->getCaptureFields(Captures, This);
  return !This || canReferBack(This->getType(), Context);
}

namespace {
/// Of each local that results are put into, whether what it is given at any
/// time stays (copiedResultStays).
struct CResultLocals {
  llvm::DenseMap<const VarDecl *, bool> Stays;
};
} // namespace

static bool resultLocalStays(const VarDecl *Local, const Expr *Since,
                             ASTContext &Context);

/// Whether what the result of \p Call holds, a copy of \p Given
/// (DMibResultHoldsCopyOfArgument), stays in the local that is made of it: the
/// result is a holder as any, what is done with that local, a member copied out
/// of it too, is done with what it holds. A result that no local is made of is
/// the holder itself (resultContentStays), also where it is put whole: stored,
/// returned or thrown, it leaves. (The keep rule asks there too, but can only
/// tell what a function object holds when its constructor declares it.)
static bool copiedResultStays(const CallExpr *Call, const Expr *Given,
                              ASTContext &Context) {
  const VarDecl *Local = initializedLocal(Call, Context);
  // (None: the call itself is what holds it, and what is done with that, a
  // member read at once, given on, put into an aggregate, is done with what it
  // holds. A local that gets it that way ends no later than what the closure
  // refers to.)
  if (!Local) {
    llvm::SmallVector<const VarDecl *, 4> Referred;
    if (const auto *Lambda = dyn_cast<LambdaExpr>(Given)) {
      for (const LambdaCapture &Each : Lambda->captures()) {
        // (No local tells how long the object lasts.)
        if (Each.capturesThis() &&
            (Each.getCaptureKind() == LCK_This ||
             copiedThisRefersBack(Lambda, Context)))
          return false;
        if (Each.capturesVariable()) {
          const ValueDecl *Named = Each.getCapturedVar();
          const auto *Binding = dyn_cast<BindingDecl>(Named);
          const auto *Captured = dyn_cast_or_null<VarDecl>(
              Binding ? Binding->getDecomposedDecl() : Named);
          if (Captured && Captured->hasLocalStorage() &&
              (Each.getCaptureKind() == LCK_ByRef ||
               canReferBack(Named->getType(), Context)))
            Referred.push_back(Captured);
        }
      }
    } else {
      // (A name of anything but a local variable: nothing tells how long what
      // it holds lasts.)
      const auto *Name = dyn_cast<DeclRefExpr>(Given);
      const auto *Named = Name ? dyn_cast<VarDecl>(Name->getDecl()) : nullptr;
      if (!Named || !Named->hasLocalStorage())
        return false;
      Referred.push_back(Named);
    }
    return llvm::all_of(Referred, [&](const VarDecl *Each) {
      return resultContentStays(Call, Each, Context);
    });
  }
  // The local ends before what the closure refers to: one that it is assigned
  // to can be declared around that.
  if (!endsBeforeReferents(Local, Given, Context))
    return false;
  // (Whatever the order is, asked once for all the results that are put into
  // it; else by what is done with it after this one.)
  auto &Known = bodyCache<CResultLocals>(Context).Stays;
  auto It = Known.find(Local);
  if (It == Known.end()) {
    const bool bStays = resultLocalStays(Local, nullptr, Context);
    It = Known.try_emplace(Local, bStays).first;
  }
  return It->second || resultLocalStays(Local, Given, Context);
}

/// Whether what \p Local is given at \p Since (null: at any time) stays.
/// Assigned to another local, that one holds it too: it stays there, and ends
/// no later.
static bool resultLocalStays(const VarDecl *Local, const Expr *Since,
                             ASTContext &Context) {
  if (resultLeftByCopy(Local, Since, Context))
    return false;
  llvm::SmallVector<const VarDecl *, 2> Held{Local};
  // (Of each, the one of the first copies that it is a copy of. What leaves by
  // that one is asked at any time, so it is the same for every result that is
  // put into Local before it is copied: asked once.)
  llvm::SmallVector<const VarDecl *, 2> CopyOf{nullptr};
  for (unsigned i = 0; i < Held.size(); ++i) {
    llvm::SmallVector<const VarDecl *, 2> CopiedInto;
    if (!holderStaysLocal(Held[i], Context, EHolds::OfResult,
                          i == 0 ? Since : nullptr, &CopiedInto)) {
      if (CopyOf[i])
        resultLeavesByCopy(Local, CopyOf[i], Context);
      return false;
    }
    for (const VarDecl *Each : CopiedInto) {
      if (llvm::is_contained(Held, Each))
        continue;
      const VarDecl *First = CopyOf[i] ? CopyOf[i] : Each;
      if (!endsBeforeOfResult(Each, Local, Context)) {
        resultLeavesByCopy(Local, First, Context);
        return false;
      }
      Held.push_back(Each);
      CopyOf.push_back(First);
    }
  }
  return true;
}

bool givenIntoResult(const LambdaExpr *Lambda, ASTContext &Context) {
  bool bOnlyCopied = false;
  const CallExpr *Call = resultGivenInto(Lambda, Context, &bOnlyCopied);
  return Call && (!bOnlyCopied || copiedResultStays(Call, Lambda, Context));
}

/// Whether \p Call, given \p Given as an argument or as the object it is
/// called on, hands its await on: its callee declares that its result refers
/// to it (DMibReturnsPart(), DMibForwardsArgument), to nothing else, and it is
/// given no other future, also inside another object or behind a pointer:
/// awaiting what a function of several gives says of none that it has completed
/// (R63, R151 (c), R195).
static bool handsAwaitOn(const CallExpr *Call, const Expr *Given,
                         const ASTContext &Context) {
  const FunctionDecl *Callee = Call->getDirectCallee();
  // (Awaiting what can be an object with static storage instead says nothing of
  // what the call is given.)
  if (!Callee || returnsPartOrStatic(Callee))
    return false;
  const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
  const bool bObject = Method && Method->isImplicitObjectMemberFunction();
  const bool bOperator = isa<CXXOperatorCallExpr>(Call);
  const unsigned Offset = bOperator && bObject ? 1 : 0;
  // (Of a member function called by name, \p Given is no argument: its
  // object.)
  std::optional<unsigned> At;
  bool bGivenObject = bObject && !bOperator;
  for (unsigned k = 0; k < Call->getNumArgs(); ++k)
    if (Call->getArg(k) == Given) {
      bGivenObject = k < Offset;
      if (!bGivenObject)
        At = k - Offset;
    }
  if (At ? *At >= Callee->getNumParams() ||
               !resultRefersToParameter(Callee, *At)
         : !bGivenObject || !resultDesignatesObject(Callee))
    return false;
  if (bObject && !bGivenObject) {
    // (The object a member function is called on is given by its address; the
    // own one, `this`, hides no other future: R195 (c).)
    const auto *Member = dyn_cast<CXXMemberCallExpr>(Call);
    const Expr *Object = bOperator ? Call->getArg(0)
                         : Member  ? Member->getImplicitObjectArgument()
                                   : nullptr;
    if (!Object || resultDesignatesObject(Callee) ||
        (!isa<CXXThisExpr>(Object->IgnoreParenImpCasts()) &&
         leadsToAwaitable(Context.getLValueReferenceType(
                              Method->getFunctionObjectParameterType()),
                          Context)))
      return false;
  }
  for (unsigned k = 0; k < Callee->getNumParams(); ++k)
    if ((!At || k != *At) &&
        (resultRefersToParameter(Callee, k) ||
         leadsToAwaitable(Callee->getParamDecl(k)->getType(), Context)))
      return false;
  // (Nor one given past the parameters.)
  for (unsigned k = Offset + Callee->getNumParams(); k < Call->getNumArgs();
       ++k)
    if (leadsToAwaitable(Call->getArg(k)->getType(), Context))
      return false;
  return true;
}

/// Whether \p Made, through what only makes or keeps its result (a
/// temporary, a conversion, parentheses, a call declared to give it back),
/// is the operand of a `co_await`. Not when that call can give back another of
/// what it is given instead: which is awaited can't be told then (R63).
static bool awaitedResult(const Expr *Made, ASTContext &Context) {
  DynTypedNode Node = DynTypedNode::create(*Made);
  for (int Depth = 0; Depth < 12; ++Depth) {
    const auto Parents = parentsOf(Context, Node);
    if (Parents.empty())
      return false;
    if (llvm::any_of(Parents, [](const DynTypedNode &Parent) {
          return Parent.get<CoawaitExpr>() != nullptr;
        }))
      return true;
    if (Parents.size() != 1)
      return false;
    const Expr *Below = Node.get<Expr>();
    Node = Parents[0];
    const auto *Holder = Node.get<Expr>();
    // (The result's own `operator co_await`, which the `co_await` calls.)
    if (const auto *Member = dyn_cast_or_null<CXXMemberCallExpr>(Holder);
        Member && Member->getMethodDecl() &&
        Member->getMethodDecl()->getOverloadedOperator() == OO_Coawait)
      continue;
    // A member function of the result declared to return only after its
    // object has completed (DMibWaitsForCompletion), called on it in the same
    // full expression (the member access on the result, the call of that
    // member): read like the result awaited where it is made.
    if (const auto *Access = dyn_cast_or_null<MemberExpr>(Holder);
        Access && Below &&
        Access->getBase()->IgnoreImplicit() == Below->IgnoreImplicit() &&
        waitsForCompletion(dyn_cast<CXXMethodDecl>(Access->getMemberDecl())))
      return true;
    // A member function of the result declared to give back a view of its
    // object (`.f_Wrap()`, DMibReturnsPart() in the object form), called on
    // it: what is awaited is that view, the call's own result awaited.
    // (The member access on it, then the call of that member.)
    if (const auto *Access = dyn_cast_or_null<MemberExpr>(Holder);
        Access && Below && Access->getBase()->IgnoreImplicit() ==
                               Below->IgnoreImplicit() &&
        isa<CXXMethodDecl>(Access->getMemberDecl()) &&
        resultDesignatesObject(cast<CXXMethodDecl>(Access->getMemberDecl())) &&
        !returnsPartOrStatic(cast<CXXMethodDecl>(Access->getMemberDecl())))
      continue;
    if (const auto *Member = dyn_cast_or_null<CXXMemberCallExpr>(Holder);
        Member && Below && Member->getMethodDecl() &&
        resultDesignatesObject(Member->getMethodDecl()) &&
        Member->getCallee()->IgnoreImplicit() == Below->IgnoreImplicit() &&
        handsAwaitOn(Member, Member->getCallee(), Context))
      continue;
    // Given to a parameter declared to give back what it is given
    // (DMibReturnsPart(), DMibForwardsArgument) of any call, an operator too
    // (the exception transformer, `fg_Dispatch(...) % "Failed"`): what is
    // awaited holds the result, by the declaration.
    if (const auto *Call = dyn_cast_or_null<CallExpr>(Holder);
        Call && Below && handsAwaitOn(Call, Below, Context))
      continue;
    // An arm of a conditional that is awaited or waited for (3.2.5).
    if (const auto *Either = dyn_cast_or_null<ConditionalOperator>(Holder);
        Either && Below && Either->getCond() != Below)
      continue;
    if (!Holder ||
        !isa<MaterializeTemporaryExpr, CXXBindTemporaryExpr, ImplicitCastExpr,
             ParenExpr, ExprWithCleanups, CXXConstructExpr,
             CXXFunctionalCastExpr, OpaqueValueExpr>(Holder))
      return false;
  }
  return false;
}

bool viewsEntry(const Decl *Owner) {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Owner);
  return Method &&
         llvm::any_of(Method->getParent()->specific_attrs<AnnotateAttr>(),
                      [](const AnnotateAttr *Each) {
                        return Each->getAnnotation() == "malterlib-entry-view";
                      });
}

bool awaitedAtScopeEnd(const LambdaExpr *Lambda, ASTContext &Context) {
  bool bAsyncDestroy;
  const CallExpr *Destroy = scopeEndCall(Lambda, Context, bAsyncDestroy);
  if (!Destroy || !bAsyncDestroy)
    return false;
  TraversalKindScope AsIs(Context, TK_AsIs);
  return awaitedResult(Destroy, Context);
}

/// Whether \p Above gives what its operand \p Given is: a conditional of which
/// it is an arm, a comma of which it is the right side, a recognised move or
/// forward.
static bool givesItsOperand(const Expr *Above, const Expr *Given) {
  if (const auto *Either = dyn_cast<ConditionalOperator>(Above))
    return Either->getCond() != Given;
  if (const auto *Comma = dyn_cast<BinaryOperator>(Above))
    return Comma->getOpcode() == BO_Comma && Comma->getRHS() == Given;
  const auto *Call = dyn_cast<CallExpr>(Above);
  return Call && Call->getNumArgs() == 1 && Call->getArg(0) == Given &&
         Call->getDirectCallee() &&
         isListedMoveOrForward(Call->getDirectCallee());
}

/// The one node above \p Of in code that runs: a node that doesn't depend on
/// the parameters of a generic closure is shared by its pattern, whose calls
/// name no call operator, and its instantiations. None when it can't be told.
static std::optional<DynTypedNode> parentThatRuns(const Expr *Of,
                                                  ASTContext &Context) {
  std::optional<DynTypedNode> Found;
  const auto Parents = parentsOf(Context, *Of);
  for (const DynTypedNode &Each : Parents) {
    if (const auto *Above = Each.get<Expr>();
        Parents.size() > 1 && Above && Above->isTypeDependent())
      continue;
    if (Found)
      return std::nullopt;
    Found = Each;
  }
  return Found;
}

/// (Declared above.)
static bool coAwaited(const CallExpr *Call, ASTContext &Context) {
  const Expr *At = Call;
  for (int Depth = 0; Depth < 32; ++Depth) {
    const std::optional<DynTypedNode> Parent = parentThatRuns(At, Context);
    // (Not told: other code can have run.)
    if (!Parent || Parent->get<CoawaitExpr>())
      return true;
    At = Parent->get<Expr>();
    if (!At || isa<LambdaExpr>(At))
      return false;
  }
  return true;
}

/// Whether \p Object, a closure or a name of one, is the object of a call of
/// its call operator whose result is awaited there.
static bool calledAndAwaited(const Expr *Object, ASTContext &Context) {
  const Expr *Given = Object;
  for (int Depth = 0; Depth < 8; ++Depth) {
    const std::optional<DynTypedNode> Node = parentThatRuns(Given, Context);
    if (!Node)
      return false;
    if (const auto *Call = Node->get<CXXOperatorCallExpr>())
      return Call->getOperator() == OO_Call && Call->getNumArgs() > 0 &&
             Call->getArg(0) == Given && awaitedResult(Call, Context);
    const auto *Holder = Node->get<Expr>();
    if (!Holder || !isa<MaterializeTemporaryExpr, CXXBindTemporaryExpr,
                        ImplicitCastExpr, ParenExpr>(Holder))
      return false;
    Given = Holder;
  }
  return false;
}

/// Whether \p Lambda is run to completion where it is made (called there and
/// the result awaited, or given to a parameter that finishes it before the
/// call returns or its awaited result is there), or else the local variable it
/// initializes, whose every name decides (awaitedWhereCalled).
static std::pair<bool, const VarDecl *>
awaitedWhereMade(const LambdaExpr *Lambda, ASTContext &Context) {
  TraversalKindScope AsIs(Context, TK_AsIs);
  if (calledAndAwaited(Lambda, Context))
    return {true, nullptr};
  // Given to a parameter declared DMibRunsGivenFunctionBeforeCompletion of a
  // call whose result is awaited; or the initializer of a local.
  DynTypedNode Node = DynTypedNode::create(*Lambda);
  const Expr *Given = Lambda;
  const VarDecl *Local = nullptr;
  for (int Depth = 0; Depth < 8 && !Local; ++Depth) {
    const auto Parents = parentsOf(Context, Node);
    if (Parents.size() != 1)
      return {false, nullptr};
    Node = Parents[0];
    if ((Local = Node.get<VarDecl>()))
      break;
    const auto *Made = Node.get<Expr>();
    if (const auto *Call = dyn_cast_or_null<CallExpr>(Made)) {
      const FunctionDecl *Callee = Call->getDirectCallee();
      const unsigned Offset = isa<CXXOperatorCallExpr>(Call) &&
                                      isa_and_nonnull<CXXMethodDecl>(Callee)
                                  ? 1
                                  : 0;
      for (unsigned k = Offset; Callee && k < Call->getNumArgs(); ++k)
        if (Call->getArg(k) == Given)
          return {runsToCompletionParameter(Callee, k - Offset) ||
                      (runsBeforeCompletionParameter(Callee, k - Offset) &&
                       awaitedResult(Call, Context)),
                  nullptr};
      return {false, nullptr};
    }
    if (!Made || !isa<MaterializeTemporaryExpr, CXXBindTemporaryExpr,
                      ImplicitCastExpr, ParenExpr, ExprWithCleanups,
                      CXXConstructExpr, CXXFunctionalCastExpr>(Made))
      return {false, nullptr};
    Given = Made;
  }
  if (!Local || !Local->isLocalVarDecl() || Local->isStaticLocal() ||
      Local->getType()->isReferenceType())
    return {false, nullptr};
  if (!cast<Decl>(Local->getDeclContext())->getBody())
    return {false, nullptr};
  return {false, Local};
}

namespace {
/// How the closure object of a lambda expression is held where it is made
/// (calledOnlyInPlace).
enum class EInPlaceHolder {
  /// Nothing that keeps it in place: it leaves.
  None,
  /// Called where it is written.
  Called,
  /// Given to a parameter declared DMibRunsGivenFunctionInPlace or
  /// DMibRunsGivenFunctionToCompletion.
  GivenInPlace,
  /// Given to a parameter of a local closure's call operator: in place when
  /// that closure is and its body only runs that parameter in place
  /// (inPlaceOf's dependency, CInPlaceOfFunction::ParameterInPlace).
  GivenToClosure,
  /// The initializer of a local variable of the body it is written in, or
  /// what is assigned to one (assignedHolder).
  Local,
  /// Stored as an element of a local container (containerHolder), whose every
  /// use decides (heldFunctionUse).
  Container,
};

static bool blockUnderConstruction(const BlockDecl *Block) {
  // A block written in a constructor's member initializer that captures
  // `this`: the constructor is refused (refusalOf), nothing in it is verified,
  // and what is written in the block is judged as it was, by its closures'
  // declarations.
  const auto *Constructor =
      Block->capturesCXXThis()
          ? dyn_cast_or_null<CXXConstructorDecl>(Block->getDeclContext())
          : nullptr;
  if (!Constructor)
    return false;
  const SourceManager &SM = Block->getASTContext().getSourceManager();
  for (const CXXCtorInitializer *Initializer : Constructor->inits())
    if (Initializer->getInit() &&
        !SM.isBeforeInTranslationUnit(Block->getCaretLocation(),
                                      Initializer->getInit()->getBeginLoc()) &&
        !SM.isBeforeInTranslationUnit(Initializer->getInit()->getEndLoc(),
                                      Block->getCaretLocation()))
      return true;
  return false;
}

/// The body \p Context is in, through the blocks written there (the body of an
/// Objective-C block is a part of the function or method it is written in, as a
/// closure's is; outside any, the outermost block's own): null when it is
/// none's.
static const Decl *bodyThroughBlocks(const DeclContext *Context) {
  const Decl *Outermost = nullptr;
  while (const auto *Block = dyn_cast_or_null<BlockDecl>(Context)) {
    if (blockUnderConstruction(Block))
      return nullptr;
    Outermost = Block;
    Context = Block->getDeclContext();
  }
  const Decl *Body = isa_and_nonnull<FunctionDecl, ObjCMethodDecl>(Context)
                         ? cast<Decl>(Context)
                         : Outermost;
  return Body && Body->getBody() ? Body : nullptr;
}

/// The local variable \p Given (a closure, or a name of what holds one) is
/// assigned to, through what only makes or keeps the closure object (a
/// conversion into the variable's type): `fRecursive = fFind;`,
/// `fRecursive = [&] {...};` with a local `TCFunction fRecursive`. The
/// assignment keeps a copy in that local as its initializer would; null when
/// \p Given is anything else or the variable isn't a local object (a
/// reference, a pointer, a static).
static const VarDecl *assignedHolder(const Expr *Given, ASTContext &Context) {
  for (int Depth = 0; Given && Depth < 8; ++Depth) {
    const auto Parents = parentsOf(Context, *Given);
    if (Parents.size() != 1)
      return nullptr;
    const auto *Made = Parents[0].get<Expr>();
    if (const auto *Assign = dyn_cast_or_null<CXXOperatorCallExpr>(Made)) {
      if (Assign->getOperator() != OO_Equal || Assign->getNumArgs() != 2 ||
          Assign->getArg(1) != Given)
        return nullptr;
      const auto *Named =
          dyn_cast<DeclRefExpr>(Assign->getArg(0)->IgnoreParenImpCasts());
      const auto *Local = Named ? dyn_cast<VarDecl>(Named->getDecl()) : nullptr;
      if (!Local || !Local->isLocalVarDecl() || Local->isStaticLocal() ||
          Local->getType()->isReferenceType() ||
          Local->getType()->isPointerType())
        return nullptr;
      return bodyThroughBlocks(Local->getDeclContext()) ? Local : nullptr;
    }
    if (!Made ||
        !isa<MaterializeTemporaryExpr, CXXBindTemporaryExpr, ImplicitCastExpr,
             ParenExpr, CXXConstructExpr, CXXFunctionalCastExpr>(Made))
      return nullptr;
    Given = Made;
  }
  return nullptr;
}

/// A name of what holds a closure: where it is, and whether it is used as
/// a closure in place may be.
struct CInPlaceUse {
  /// The object of a call of its call operator, or captured (not by an init
  /// capture) by a closure: the closures in Within decide.
  bool bAccepted = false;
  /// The parameter of a closure's call operator the name is given to: the use
  /// is accepted when that closure is in place and runs the parameter in place
  /// (CInPlaceOfFunction::ParameterInPlace).
  const ParmVarDecl *GivenTo = nullptr;
  /// The local object whose keeping parameter the name is given to: the use
  /// is accepted when that object is destroyed before the closure named is
  /// and stays local.
  const VarDecl *KeptBy = nullptr;
  /// The name given to it.
  const Expr *KeptAt = nullptr;
  /// The locals that a copy of it can be put into beside that.
  llvm::SmallVector<const VarDecl *, 1> Beside;
  /// The closures written in the body the name is declared in whose body or
  /// capture list the name is in, outermost first.
  llvm::SmallVector<const LambdaExpr *, 2> Within;
};

/// Of each function that is no lambda's call operator, whether each closure
/// written in it (in a closure written in it too) is called in place.
struct CInPlaceOfFunction {
  llvm::DenseMap<const LambdaExpr *, bool> InPlace;
  /// Of each closure given to a parameter of a closure's call operator: that
  /// parameter, which it is in place with.
  llvm::DenseMap<const LambdaExpr *, const ParmVarDecl *> GivenTo;
  /// Of each parameter (not the explicit object) of the call operator of a
  /// closure written here, a generic one's specializations each: whether the
  /// body only runs what it is given in place. Each use calls or tests it,
  /// gives it to a parameter that runs it in place (declared so, or of a
  /// closure in place by this same map: a closure given itself included), or is
  /// in a closure written there that is in place.
  llvm::DenseMap<const ParmVarDecl *, bool> ParameterInPlace;
  /// The lambda expression of each closure class written here.
  llvm::DenseMap<const CXXRecordDecl *, const LambdaExpr *> OfClass;
  /// Of each closure that isn't called in place, whether it has run to
  /// completion before the body goes on (awaitedWhereCalled's fact, decided in
  /// this fixpoint): what it calls or captures doesn't leave by that.
  llvm::DenseMap<const LambdaExpr *, bool> Awaited;
  /// Of each closure held by a local (EInPlaceHolder::Local), the local
  /// variables that are names of it: the one it initializes or is assigned
  /// to, and each one a name of it is assigned to (closureHolders).
  llvm::DenseMap<const LambdaExpr *, llvm::SmallVector<const VarDecl *, 2>>
      Holders;
};

/// Whether \p Name is the object an assignment stores into, a statement of
/// a block whose result is discarded (`fRecursive = fFind;`): what it held is
/// replaced, nothing of it is given.
static bool assignedObject(const Expr *Name, ASTContext &Context) {
  const auto Parents = parentsOf(Context, *Name);
  const auto *Assign =
      Parents.size() == 1 ? Parents[0].get<CXXOperatorCallExpr>() : nullptr;
  if (!Assign || Assign->getOperator() != OO_Equal ||
      Assign->getNumArgs() != 2 || Assign->getArg(0) != Name)
    return false;
  const Expr *Result = Assign;
  for (int Depth = 0; Depth < 4; ++Depth) {
    const auto Above = parentsOf(Context, *Result);
    if (Above.size() != 1)
      return false;
    if (const auto *Cleanups = Above[0].get<ExprWithCleanups>()) {
      Result = Cleanups;
      continue;
    }
    // (A statement of a block: not `return fRecursive = ...;`.)
    return Above[0].get<CompoundStmt>() != nullptr;
  }
  return false;
}

/// The analyses of calledOnlyInPlace, by function and by whether a generic
/// lambda's call operator is followed into the template's pattern instead of
/// its specializations.
struct CInPlaceAnalyses {
  /// By the way that closures are given to what keeps them, too.
  llvm::DenseMap<const Decl *, CInPlaceOfFunction> Of[2][2];
};
} // namespace

/// Whether \p Lambda's call operator is a coroutine (of a generic lambda: the
/// pattern or a specialization).
static bool coroutineLambda(const LambdaExpr *Lambda) {
  const CXXMethodDecl *Operator = Lambda->getCallOperator();
  if (!Operator)
    return false;
  if (isa_and_nonnull<CoroutineBodyStmt>(Operator->getBody()))
    return true;
  if (const FunctionTemplateDecl *Generic = Lambda->getDependentCallOperator())
    for (const FunctionDecl *Each : snapshotOf(Generic->specializations()))
      if (isa_and_nonnull<CoroutineBodyStmt>(Each->getBody()))
        return true;
  return false;
}

static bool awaitedResult(const Expr *Made, ASTContext &Context);

/// Whether what \p Call gives, which holds a view of what it was given
/// (DMibReturnsPart(), DMibForwardsArgument), stays in the function: a
/// temporary the full expression consumes or awaits, or a local that doesn't
/// leave. What it was given follows it.
static bool resultStaysLocal(const CallExpr *Call, ASTContext &Context) {
  if (temporaryResultConsumedInPlace(Call, Context))
    return true;
  TraversalKindScope AsIs(Context, TK_AsIs);
  // (Awaited: only where what the `co_await` gives is known by declarations.)
  if (awaitedResult(Call, Context))
    return awaitGivesBack(Call, Context);
  const Expr *Made = Call;
  for (int Depth = 0; Depth < 8; ++Depth) {
    const auto Parents = parentsOf(Context, *Made);
    if (Parents.size() != 1)
      return false;
    if (const auto *Local = Parents[0].get<VarDecl>()) {
      if (!Local->isLocalVarDecl() || Local->isStaticLocal())
        return false;
      if (holderStaysLocal(Local, Context))
        return true;
      // (Also in copies that end no later than it.)
      llvm::SmallVector<const VarDecl *, 2> Copies;
      return holderStaysLocal(Local, Context, EHolds::Kept, nullptr, &Copies) &&
             llvm::all_of(Copies, [&](const VarDecl *Each) {
               return holderEndsBefore(Each, Local, Context) &&
                      holderStaysLocal(Each, Context);
             });
    }
    const auto *Above = Parents[0].get<Expr>();
    if (!isa_and_nonnull<MaterializeTemporaryExpr, CXXBindTemporaryExpr,
                         ImplicitCastExpr, ParenExpr, ExprWithCleanups>(
            Above) &&
        !(isa_and_nonnull<CXXConstructExpr>(Above) &&
          cast<CXXConstructExpr>(Above)
              ->getConstructor()
              ->isCopyOrMoveConstructor()))
      return false;
    Made = Above;
  }
  return false;
}

/// Whether \p Name, a name of a closure object, has its ADDRESS given (taken
/// with `&` or `__builtin_addressof`, cast to another pointer) to a parameter
/// that is a pointer or a reference to const and declares that it isn't given
/// back (DMibNotGivenBack) or is run in place. To one that declares nothing the
/// closure leaves, as by a reference: it can be copied out, and no body reports
/// that (R168 (a)). Not of an object that holds one (holderStaysLocal).
static bool addressGivenToConstParameter(const Expr *Name, ASTContext &Context) {
  if (!vocabulary().KeptConstParameters)
    return false;
  if (const CXXRecordDecl *Class =
          Name->getType().getNonReferenceType()->getAsCXXRecordDecl();
      Class && !Class->isLambda())
    return false;
  TraversalKindScope AsIs(Context, TK_AsIs);
  const Expr *Given = Name;
  bool bAddress = false;
  for (int Depth = 0; Depth < 10; ++Depth) {
    const auto Parents = parentsOf(Context, *Given);
    if (Parents.size() != 1)
      return false;
    const auto *Parent = Parents[0].get<Expr>();
    if (!Parent)
      return false;
    if (const auto *Operator = dyn_cast<UnaryOperator>(Parent);
        Operator && Operator->getOpcode() == UO_AddrOf) {
      bAddress = true;
      Given = Parent;
      continue;
    }
    if (const auto *Call = dyn_cast<CallExpr>(Parent);
        Call && Call->getBuiltinCallee() &&
        (Call->getBuiltinCallee() == Builtin::BI__builtin_addressof ||
         Call->getBuiltinCallee() == Builtin::BI__addressof ||
         Call->getBuiltinCallee() == Builtin::BIaddressof)) {
      bAddress = true;
      Given = Parent;
      continue;
    }
    if (isa<ImplicitCastExpr, ParenExpr, ExplicitCastExpr,
            MaterializeTemporaryExpr, CXXBindTemporaryExpr>(Parent)) {
      Given = Parent;
      continue;
    }
    const auto *Call = dyn_cast<CallExpr>(Parent);
    const FunctionDecl *Callee = Call ? Call->getDirectCallee() : nullptr;
    if (!bAddress || !Callee)
      return false;
    const unsigned Offset = isa<CXXOperatorCallExpr>(Call) &&
                                    isa<CXXMethodDecl>(Callee) &&
                                    cast<CXXMethodDecl>(Callee)
                                        ->isImplicitObjectMemberFunction()
                                ? 1
                                : 0;
    for (unsigned k = Offset; k < Call->getNumArgs(); ++k)
      if (Call->getArg(k) == Given) {
        if (k - Offset >= Callee->getNumParams())
          return false;
        const QualType Type = Callee->getParamDecl(k - Offset)->getType();
        return (Type->isPointerType() || Type->isReferenceType()) &&
               Type->getPointeeType().isConstQualified() &&
               !keepsArgument(Callee, k - Offset) &&
               (notGivenBackParameter(Callee, k - Offset) ||
                runsInPlaceParameter(Callee, k - Offset));
      }
    return false;
  }
  return false;
}

static bool awaitedResult(const Expr *Made, ASTContext &Context);
static bool givenToInPlaceParameter(const Expr *Name, ASTContext &Context,
                                    bool bResultToo);

bool resultKeepsForCallee(const FunctionDecl *Callee) {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
  if (!Callee || isa<CXXConstructorDecl>(Callee))
    return false;
  // A static member function has no object; an object of a class without any
  // member holds nothing.
  return !Method || Method->isStatic() ||
         (Method->getParent()->hasDefinition() &&
          Method->getParent()->isEmpty());
}

/// Whether the statement \p Around, which the expression \p Held is a child of,
/// drops its value: a statement of its own, not what the statement tests,
/// returns or gives (as clang's ParentMap::isConsumedExpr tells them apart). No
/// for a statement that isn't listed.
static bool dropsValue(const Stmt *Around, const Stmt *Held,
                       ASTContext &Context) {
  for (int Up = 0; Around && Up < 16; ++Up) {
    switch (Around->getStmtClass()) {
    case Stmt::IfStmtClass:
      return cast<IfStmt>(Around)->getCond() != Held;
    case Stmt::ForStmtClass:
      return cast<ForStmt>(Around)->getCond() != Held;
    case Stmt::WhileStmtClass:
      return cast<WhileStmt>(Around)->getCond() != Held;
    case Stmt::DoStmtClass:
      return cast<DoStmt>(Around)->getCond() != Held;
    case Stmt::SwitchStmtClass:
      return cast<SwitchStmt>(Around)->getCond() != Held;
    case Stmt::CXXForRangeStmtClass:
      return cast<CXXForRangeStmt>(Around)->getBody() == Held;
    case Stmt::CaseStmtClass:
      if (cast<CaseStmt>(Around)->getSubStmt() != Held)
        return false;
      break;
    case Stmt::DefaultStmtClass:
    case Stmt::LabelStmtClass:
    case Stmt::AttributedStmtClass:
      break;
    case Stmt::CompoundStmtClass: {
      // (The last one of a statement expression is its value.)
      const auto Parents = parentsOf(Context, *Around);
      return Parents.size() != 1 || !Parents[0].get<StmtExpr>() ||
             cast<CompoundStmt>(Around)->body_back() != Held;
    }
    default:
      return false;
    }
    // (What a label or an attribute is on: where that is.)
    const auto Parents = parentsOf(Context, *Around);
    Held = Around;
    Around = Parents.size() == 1 ? Parents[0].get<Stmt>() : nullptr;
  }
  return false;
}

/// Whether the value of \p Above, an expression that \p Held is an operand of,
/// is the one of \p Held, dropped where that is: the last operand of a comma,
/// an arm of a conditional.
static bool dropsAsOperand(const Expr *Above, const Expr *Held) {
  if (const auto *Comma = dyn_cast<BinaryOperator>(Above))
    return Comma->getOpcode() == BO_Comma && Comma->getRHS() == Held;
  const auto *Either = dyn_cast<ConditionalOperator>(Above);
  return Either && Either->getCond() != Held;
}
static bool firstOfComma(const Expr *Above, const Expr *Held) {
  const auto *Comma = dyn_cast<BinaryOperator>(Above);
  return Comma && Comma->getOpcode() == BO_Comma && Comma->getLHS() == Held;
}

bool onlyResultHolds(const FunctionDecl *Callee, unsigned iParameter,
                     const ASTContext &Context) {
  if (!onlyGivenBack(Callee, iParameter) || Callee->isVariadic())
    return false;
  // (Another argument that is written through, called with it, or an object
  // that can hold where to put it: to const, not one that owns what it holds, a
  // string.)
  return llvm::none_of(Callee->parameters(), [&](const ParmVarDecl *Each) {
    // (One that is only given back too takes nothing.)
    if (Each->getFunctionScopeIndex() == iParameter ||
        (Each->getType()->isReferenceType() &&
         Each->getType()->getPointeeType().isConstQualified() &&
         onlyGivenBack(Callee, Each->getFunctionScopeIndex())))
      return false;
    const QualType Type = Each->getType();
    const bool bIndirect = Type->isReferenceType() || Type->isPointerType();
    const QualType Given = bIndirect ? Type->getPointeeType() : Type;
    return (bIndirect && !Given.isConstQualified()) ||
           holdsCallableAnywhere(Given, Context) ||
           (bIndirect ? copySharesPointees(Given, Context)
                      : canReferBack(Given, Context));
  });
}

static const VarDecl *elementOfLocal(const Expr *Element);

/// Whether \p Object, which a member function is called on, is a temporary of
/// the same full expression.
static bool temporaryObject(const Expr *Object) {
  for (int Depth = 0; Object && Depth < 16; ++Depth) {
    Object = Object->IgnoreParens();
    if (isa<MaterializeTemporaryExpr>(Object) || Object->isPRValue())
      return !Object->getType()->isPointerType();
    if (const auto *Cast = dyn_cast<ImplicitCastExpr>(Object))
      Object = Cast->getSubExpr();
    // (What a member function of it gives back of it.)
    else if (const auto *Call = dyn_cast<CXXOperatorCallExpr>(Object);
             Call && Call->getNumArgs() > 0)
      Object = Call->getArg(0);
    else
      return false;
  }
  return false;
}

bool usedUpInExpression(const Expr *Made, ASTContext &Context) {
  TraversalKindScope AsIs(Context, TK_AsIs);
  const Expr *Held = Made;
  for (int Up = 0; Up < 32; ++Up) {
    // (Nothing that can refer to it is left.)
    if (Held != Made && !Held->isGLValue() &&
        !canReferBack(Held->getType(), Context))
      return true;
    const auto Above = parentsOf(Context, *Held);
    if (Above.size() != 1)
      return false;
    const auto *Consumer = Above[0].get<Expr>();
    if (!Consumer)
      return dropsValue(Above[0].get<Stmt>(), Held, Context);
    if (const auto *Cast = dyn_cast<ExplicitCastExpr>(Consumer);
        (Cast && Cast->getType()->isVoidType()) || firstOfComma(Consumer, Held))
      return true;
    if (isa<ImplicitCastExpr, ParenExpr, MaterializeTemporaryExpr,
            CXXBindTemporaryExpr, ExprWithCleanups>(Consumer) ||
        dropsAsOperand(Consumer, Held)) {
      Held = Consumer;
      continue;
    }
    // Called on it, or a part of it.
    if (const auto *Access = dyn_cast<MemberExpr>(Consumer)) {
      const auto *Method = dyn_cast<CXXMethodDecl>(Access->getMemberDecl());
      if (!Method) {
        Held = Access;
        continue;
      }
      const auto Calls = parentsOf(Context, *Access);
      Held = Calls.size() == 1 ? Calls[0].get<CXXMemberCallExpr>() : nullptr;
      if (!Held)
        return false;
      continue;
    }
    const auto *Call = dyn_cast<CallExpr>(Consumer);
    const FunctionDecl *Callee = Call ? Call->getDirectCallee() : nullptr;
    if (!Callee)
      return false;
    const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
    const unsigned Offset = isa<CXXOperatorCallExpr>(Call) && Method &&
                                    Method->isImplicitObjectMemberFunction()
                                ? 1
                                : 0;
    bool bOnly = Offset && Call->getArg(0) == Held;
    for (unsigned k = Offset; k < Call->getNumArgs(); ++k)
      if (Call->getArg(k) == Held)
        // (Or given to a member function of another temporary, which says
        // nothing of it: that can hold it no longer, and what it gives is
        // followed.)
        bOnly = k - Offset < Callee->getNumParams() &&
                (onlyResultHolds(Callee, k - Offset, Context) ||
                 (Offset && temporaryObject(Call->getArg(0)) &&
                  declaresNoKeeping(Callee, k - Offset)));
    if (!bOnly)
      return false;
    Held = Call;
  }
  return false;
}

/// Whether each name of \p Local is acted on, not given, copied or captured, in
/// an expression that uses up what that gives.
static bool onlyActedOn(const VarDecl *Local, ASTContext &Context) {
  return eachName(Local, Context, [&](const DeclRefExpr *Name) {
    const Expr *Use = Name;
    do {
      const auto On = parentsOf(Context, *Use);
      Use = On.size() == 1 ? On[0].get<Expr>() : nullptr;
    } while (isa_and_nonnull<ImplicitCastExpr, ParenExpr>(Use));
    const auto *Operator = dyn_cast_or_null<CXXOperatorCallExpr>(Use);
    return (Operator ? Operator->getArg(0)->IgnoreParenImpCasts() == Name
                     : isa_and_nonnull<MemberExpr>(Use)) &&
           usedUpInExpression(Name, Context);
  });
}

const VarDecl *heldByLocalActedOn(const Expr *Made, ASTContext &Context) {
  TraversalKindScope AsIs(Context, TK_AsIs);
  auto Own = [&](const VarDecl *Local) {
    return Local && Local->isLocalVarDecl() && Local->hasLocalStorage() &&
                   onlyActedOn(Local, Context)
               ? Local
               : nullptr;
  };
  // (What a reference is bound to, as long as that lives.)
  const ValueDecl *Extended = nullptr;
  for (int Up = 0; Up < 16; ++Up) {
    const auto Above = parentsOf(Context, *Made);
    if (Above.size() != 1)
      return nullptr;
    if (const auto *Local = Above[0].get<VarDecl>())
      return !Local->getType()->isReferenceType() || Extended == Local
                 ? Own(Local)
                 : nullptr;
    const auto *Held = Above[0].get<Expr>();
    // Put into a container: assigned to an element, or given to it.
    if (const auto *Call = dyn_cast_or_null<CallExpr>(Held)) {
      const VarDecl *Into = nullptr;
      if (const auto *Assign = dyn_cast<CXXOperatorCallExpr>(Call);
          Assign && Assign->getOperator() == OO_Equal &&
          Assign->getNumArgs() == 2 && Assign->getArg(1) == Made)
        Into = elementOfLocal(Assign->getArg(0));
      else if (const auto *Member = dyn_cast<CXXMemberCallExpr>(Call))
        if (const auto *Name = dyn_cast<DeclRefExpr>(
                Member->getImplicitObjectArgument()->IgnoreParenImpCasts()))
          Into = dyn_cast<VarDecl>(Name->getDecl());
      return Into && isListedContainer(Into->getType(), Context) &&
                     usedUpInExpression(Call, Context)
                 ? Own(Into)
                 : nullptr;
    }
    // (Also converted by a constructor that is given it alone: an owner of a
    // class into one of its base.)
    const auto *Copy = dyn_cast_or_null<CXXConstructExpr>(Held);
    if (!(Copy ? Copy->getNumArgs() > 0 && Copy->getArg(0) == Made &&
                     llvm::all_of(llvm::drop_begin(Copy->arguments()),
                                  [](const Expr *Each) {
                                    return isa<CXXDefaultArgExpr>(Each);
                                  })
               : isa_and_nonnull<ImplicitCastExpr, ParenExpr,
                                 MaterializeTemporaryExpr, CXXBindTemporaryExpr,
                                 ExprWithCleanups>(Held)))
      return nullptr;
    if (const auto *Temporary = dyn_cast<MaterializeTemporaryExpr>(Held))
      Extended = Temporary->getExtendingDecl();
    Made = Held;
  }
  return nullptr;
}

bool madeInBodyOf(const Expr *Made, const VarDecl *Local, ASTContext &Context) {
  DynTypedNode At = DynTypedNode::create(*Made);
  while (true) {
    const auto Parents = parentsOf(Context, At);
    if (Parents.empty())
      return false;
    At = Parents[0];
    if (const auto *Lambda = At.get<LambdaExpr>()) {
      const auto *Of = dyn_cast<CXXMethodDecl>(Local->getDeclContext());
      return Of && Of->getParent() == Lambda->getLambdaClass();
    }
    if (const auto *Body = At.get<Decl>();
        isa_and_nonnull<FunctionDecl, ObjCMethodDecl, BlockDecl>(Body))
      return cast<Decl>(Local->getDeclContext())->getCanonicalDecl() ==
             Body->getCanonicalDecl();
  }
}

bool temporaryResultConsumedInPlace(const CallExpr *Call, ASTContext &Context) {
  TraversalKindScope AsIs(Context, TK_AsIs);
  const Expr *Held = Call;
  for (int Up = 0; Up < 16; ++Up) {
    const auto Above = parentsOf(Context, *Held);
    if (Above.size() != 1)
      return false;
    // Discarded: a statement of its own.
    const auto *Consumer = Above[0].get<Expr>();
    if (!Consumer)
      return dropsValue(Above[0].get<Stmt>(), Held, Context);
    if (const auto *Cast = dyn_cast<ExplicitCastExpr>(Consumer);
        (Cast && Cast->getType()->isVoidType()) || firstOfComma(Consumer, Held))
      return true;
    if (isa<ImplicitCastExpr, ParenExpr, MaterializeTemporaryExpr,
            CXXBindTemporaryExpr, ExprWithCleanups>(Consumer) ||
        dropsAsOperand(Consumer, Held)) {
      Held = Consumer;
      continue;
    }
    // (Converted to a function object by its converting constructor: the
    // temporary that makes is the one given on.)
    if (const auto *Convert = dyn_cast<CXXConstructExpr>(Consumer);
        Convert && Convert->getNumArgs() == 1 &&
        Convert->getArg(0)->IgnoreParenImpCasts() ==
            Held->IgnoreParenImpCasts()) {
      Held = Consumer;
      continue;
    }
    // The object of a member function: the temporary ends with the full
    // expression, and what the function gives back holds a view of it only by
    // its declaration (or, a pointer or reference, where it declares nothing).
    const CXXMethodDecl *OnIt = nullptr;
    const CallExpr *Outer = dyn_cast<CallExpr>(Consumer);
    if (const auto *Access = dyn_cast<MemberExpr>(Consumer)) {
      OnIt = dyn_cast<CXXMethodDecl>(Access->getMemberDecl());
      const auto Calls = parentsOf(Context, *Access);
      Outer = Calls.size() == 1 ? Calls[0].get<CXXMemberCallExpr>() : nullptr;
      if (!OnIt || !Outer)
        return false;
    } else if (const auto *Operator = dyn_cast<CXXOperatorCallExpr>(Consumer);
               Operator && Operator->getNumArgs() > 0 &&
               Operator->getArg(0) == Held)
      if (const auto *Method =
              dyn_cast_or_null<CXXMethodDecl>(Operator->getDirectCallee());
          Method && Method->isImplicitObjectMemberFunction())
        OnIt = Method;
    if (OnIt) {
      if (OnIt->isStatic())
        return false;
      const QualType Result = OnIt->getReturnType();
      if (!resultDesignatesObject(OnIt) && !returnsReachableOfObject(OnIt) &&
          !Result->isPointerType() && !Result->isReferenceType())
        return true;
      Held = Outer;
      continue;
    }
    // Given to a parameter that runs it in place (before the call returns:
    // not at the scope's end, which holds it as long as that scope).
    const FunctionDecl *Target = Outer ? Outer->getDirectCallee() : nullptr;
    const unsigned Shift =
        Target && isa<CXXOperatorCallExpr>(Outer) &&
                isa<CXXMethodDecl>(Target) &&
                cast<CXXMethodDecl>(Target)->isImplicitObjectMemberFunction()
            ? 1
            : 0;
    for (unsigned k = Shift; Target && k < Outer->getNumArgs() &&
                             k - Shift < Target->getNumParams();
         ++k)
      if (Outer->getArg(k) == Held && runsInPlaceParameter(Target, k - Shift))
        return true;
    return false;
  }
  return false;
}

/// Whether \p Name, a name of a closure object (its address or itself), is
/// given to a parameter declared DMibKeepsArgument of a function without an
/// object that can keep it (resultKeepsForCallee) that
/// returns an object by value that can hold a view (a filter made of what it
/// is given): the result keeps it, and the result is a temporary that the same
/// full expression consumes, given to a parameter that runs it in place or
/// discarded: nothing outlives the expression.
static bool givenToKeepingFunctionOfTemporary(const Expr *Name,
                                              ASTContext &Context) {
  TraversalKindScope AsIs(Context, TK_AsIs);
  const Expr *Given = Name;
  for (int Depth = 0; Depth < 10; ++Depth) {
    const auto Parents = parentsOf(Context, *Given);
    if (Parents.size() != 1)
      return false;
    const auto *Parent = Parents[0].get<Expr>();
    if (!Parent)
      return false;
    if (const auto *Operator = dyn_cast<UnaryOperator>(Parent);
        Operator && Operator->getOpcode() == UO_AddrOf) {
      Given = Parent;
      continue;
    }
    if (isa<ImplicitCastExpr, ParenExpr, MaterializeTemporaryExpr,
            CXXBindTemporaryExpr>(Parent)) {
      Given = Parent;
      continue;
    }
    const auto *Call = dyn_cast<CallExpr>(Parent);
    const FunctionDecl *Callee = Call ? Call->getDirectCallee() : nullptr;
    if (!resultKeepsForCallee(Callee))
      return false;
    bool bKept = false;
    const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
    const unsigned Offset = isa<CXXOperatorCallExpr>(Call) && Method &&
                                    Method->isImplicitObjectMemberFunction()
                                ? 1
                                : 0;
    for (unsigned k = Offset;
         k < Call->getNumArgs() && k - Offset < Callee->getNumParams(); ++k)
      if (Call->getArg(k) == Given && keepsArgument(Callee, k - Offset))
        bKept = true;
    if (!bKept || Call->isLValue() || Call->isXValue())
      return false;
    const QualType Result = Call->getType();
    if (!Result->isRecordType() || !canReferBack(Result, Context))
      return false;
    return temporaryResultConsumedInPlace(Call, Context);
  }
  return false;
}

/// The locals that hold what \p Keeper is given at \p Since (null: at any
/// time): it, and each that it is assigned to; false when it leaves one.
static bool localsHolding(const VarDecl *Keeper, const Expr *Since,
                          ASTContext &Context,
                          llvm::SmallVectorImpl<const VarDecl *> &Out) {
  Out.push_back(Keeper);
  llvm::SmallPtrSet<const VarDecl *, 8> Asked{Keeper};
  for (unsigned i = 0; i < Out.size(); ++i) {
    llvm::SmallVector<const VarDecl *, 2> CopiedInto;
    // (Where the others are given it isn't one place: every use counts.)
    if (!holderStaysLocal(Out[i], Context, EHolds::Kept,
                          i == 0 ? Since : nullptr, &CopiedInto))
      return false;
    for (const VarDecl *Each : CopiedInto)
      if (Asked.insert(Each).second)
        Out.push_back(Each);
  }
  return true;
}

/// The locals that \p Targets, what a copy of a closure can be put into
/// (localKeepingObject's pBeside), are told to be, added to \p Out; false when
/// one isn't told, which counts as static.
static bool targetLocals(llvm::ArrayRef<const Expr *> Targets,
                         ASTContext &Context,
                         llvm::SmallVectorImpl<const VarDecl *> &Out) {
  return llvm::all_of(Targets, [&](const Expr *Target) {
    llvm::SmallVector<const VarDecl *, 2> Locals;
    bool bUntold = false;
    if (!Target->isGLValue() && !Target->getType()->isPointerType())
      return false;
    designatedVariables(Target, Target->isGLValue(), Context, Locals, &bUntold);
    if (bUntold || Locals.empty() ||
        !llvm::all_of(Locals, [](const VarDecl *Each) {
          return Each->hasLocalStorage();
        }))
      return false;
    Out.append(Locals.begin(), Locals.end());
    return true;
  });
}

bool localsHoldingClosure(
    const Expr *Lambda, ASTContext &Context,
    llvm::function_ref<bool(llvm::ArrayRef<const VarDecl *>)> Allowed,
    EGivenWay Way) {
  bool bItself = false;
  llvm::SmallVector<const Expr *, 1> Targets;
  const VarDecl *Keeper =
      localKeepingObject(Lambda, Context, &bItself, &Targets);
  if (!Keeper || (!bItself && Way == EGivenWay::Itself))
    return false;
  llvm::SmallVector<const VarDecl *, 1> Beside;
  if (!targetLocals(Targets, Context, Beside))
    return false;
  for (const VarDecl *Each : Beside) {
    llvm::SmallVector<const VarDecl *, 2> Locals;
    if (!localsHolding(Each, nullptr, Context, Locals) || !Allowed(Locals))
      return false;
  }
  // (Whatever the order is, asked once for all the closures it is given; when
  // that isn't allowed, by what is done with it after this one.)
  struct CAtAnyTime {
    struct CHolders {
      bool bStays = false;
      llvm::SmallVector<const VarDecl *, 2> Locals;
    };
    llvm::DenseMap<const VarDecl *, CHolders> Of;
  };
  auto &Known = bodyCache<CAtAnyTime>(Context).Of;
  auto It = Known.find(Keeper);
  if (It == Known.end()) {
    CAtAnyTime::CHolders Holders;
    Holders.bStays = localsHolding(Keeper, nullptr, Context, Holders.Locals);
    It = Known.try_emplace(Keeper, std::move(Holders)).first;
  }
  if (It->second.bStays) {
    const llvm::SmallVector<const VarDecl *, 2> Locals = It->second.Locals;
    if (Allowed(Locals))
      return true;
  }
  llvm::SmallVector<const VarDecl *, 4> Locals;
  return localsHolding(Keeper, Lambda, Context, Locals) && Allowed(Locals);
}

// (No proof is taken yet that a local shared owner is the only one: a view of a
// local that is put into what it owns is reported, R234.)
bool localOwnerStaysLocal(const VarDecl *, ASTContext &) { return false; }

static bool givenToInPlaceParameter(const Expr *Name, ASTContext &Context,
                                    bool bResultToo = false);
static bool calledName(const Expr *Name, ASTContext &Context,
                       unsigned Depth = 0);

/// Whether \p Name, a name of a callable, is only tested: a const member
/// function or conversion giving a number (`if (_fUpdate)`,
/// `!_f.f_IsEmpty()`) keeps nothing of it.
static bool testedName(const Expr *Name, ASTContext &Context) {
  const Expr *Below = Name;
  for (int Depth = 0; Depth < 6; ++Depth) {
    const std::optional<DynTypedNode> Up = parentThatRuns(Below, Context);
    if (!Up)
      return false;
    const auto *Parent = Up->get<Expr>();
    if (!Parent)
      return false;
    if (isa<ImplicitCastExpr, ParenExpr>(Parent)) {
      Below = Parent;
      continue;
    }
    const auto *Access = dyn_cast<MemberExpr>(Parent);
    const auto *Method =
        Access ? dyn_cast<CXXMethodDecl>(Access->getMemberDecl()) : nullptr;
    return Method &&
           Access->getBase()->IgnoreImplicit() == Below->IgnoreImplicit() &&
           Method->isConst() && !isa<CXXConstructorDecl>(Method) &&
           Method->getReturnType().getCanonicalType()->isArithmeticType();
  }
  return false;
}

/// The parameter of a closure's call operator that \p Given, a closure
/// written as an argument of the call or a name of one, is given to, through
/// what only makes or keeps it: a local closure, one written there, a parameter
/// that is given one (`_fSelf(_fSelf)`). Null otherwise. What the
/// closure's body does with the parameter is inPlaceOf's question.
static const ParmVarDecl *calleeClosureParameter(const Expr *Given,
                                                 ASTContext &Context) {
  TraversalKindScope AsIs(Context, TK_AsIs);
  for (int Depth = 0; Depth < 8; ++Depth) {
    const std::optional<DynTypedNode> Up = parentThatRuns(Given, Context);
    if (!Up)
      return nullptr;
    const auto *Made = Up->get<Expr>();
    if (const auto *Call = dyn_cast_or_null<CXXOperatorCallExpr>(Made)) {
      if (Call->getOperator() != OO_Call || Call->getNumArgs() < 2)
        return nullptr;
      const auto *Method =
          dyn_cast_or_null<CXXMethodDecl>(Call->getDirectCallee());
      if (!Method || !Method->getParent()->isLambda())
        return nullptr;
      // (An explicit object parameter is the first of the operator's own.)
      const unsigned First = Method->isExplicitObjectMemberFunction() ? 0 : 1;
      for (unsigned k = 1; k < Call->getNumArgs(); ++k)
        if (Call->getArg(k) == Given)
          return k - First < Method->getNumParams()
                     ? Method->getParamDecl(k - First)
                     : nullptr;
      return nullptr;
    }
    if (!Made || !(givesItsOperand(Made, Given) ||
                   isa<MaterializeTemporaryExpr, CXXBindTemporaryExpr,
                       ImplicitCastExpr, ParenExpr, ExprWithCleanups,
                       CXXConstructExpr, CXXFunctionalCastExpr>(Made)))
      return nullptr;
    Given = Made;
  }
  return nullptr;
}

/// \p Given without what only makes, keeps, moves or forwards it.
static const Expr *withoutForwarding(const Expr *Given) {
  for (int Depth = 0; Given && Depth < 12; ++Depth) {
    const Expr *Below = Given->IgnoreParenImpCasts();
    if (const auto *Temporary = dyn_cast<MaterializeTemporaryExpr>(Below))
      Below = Temporary->getSubExpr();
    else if (const auto *Bind = dyn_cast<CXXBindTemporaryExpr>(Below))
      Below = Bind->getSubExpr();
    else if (const auto *Cleanups = dyn_cast<ExprWithCleanups>(Below))
      Below = Cleanups->getSubExpr();
    else if (const auto *Cast = dyn_cast<CXXFunctionalCastExpr>(Below))
      Below = Cast->getSubExpr();
    else if (const auto *Call = dyn_cast<CallExpr>(Below);
             Call && Call->getNumArgs() == 1 && Call->getDirectCallee() &&
             isListedMoveOrForward(Call->getDirectCallee()))
      Below = Call->getArg(0);
    if (Below == Given)
      return Given;
    Given = Below;
  }
  return Given;
}

/// The parameter named by \p Named, through forwarding and a dereference, that
/// is declared DMibGivenFunctionRunsArgumentInPlace; null otherwise.
static const ParmVarDecl *runsItsArgumentParameter(const Expr *Named) {
  Named = Named ? withoutForwarding(Named) : nullptr;
  if (const auto *Deref = dyn_cast_or_null<UnaryOperator>(Named);
      Deref && Deref->getOpcode() == UO_Deref)
    Named = withoutForwarding(Deref->getSubExpr());
  const auto *Name = dyn_cast_or_null<DeclRefExpr>(Named);
  const auto *Parameter =
      Name ? dyn_cast<ParmVarDecl>(Name->getDecl()) : nullptr;
  const auto *Function =
      Parameter ? dyn_cast<FunctionDecl>(Parameter->getDeclContext()) : nullptr;
  return Function && givenFunctionRunsArgumentParameter(
                         Function, Parameter->getFunctionScopeIndex())
             ? Parameter
             : nullptr;
}

bool callsWhatRunsItsArgument(const CallExpr *Call) {
  if (!Call)
    return false;
  if (const auto *Operator = dyn_cast<CXXOperatorCallExpr>(Call))
    return Operator->getOperator() == OO_Call && Operator->getNumArgs() > 0 &&
           runsItsArgumentParameter(Operator->getArg(0));
  return !isa<CXXMemberCallExpr>(Call) &&
         runsItsArgumentParameter(Call->getCallee());
}

/// Whether \p Given is an argument (not the object) of a call of a callable
/// parameter declared DMibGivenFunctionRunsArgumentInPlace
/// (callsWhatRunsItsArgument), at a parameter that can hold a callable: what
/// every caller gave for it was verified to run it in place.
static bool givenToWhatRunsIt(const CallExpr *Call, const Expr *Given,
                              ASTContext &Context) {
  if (!callsWhatRunsItsArgument(Call))
    return false;
  const FunctionDecl *Callee = Call->getDirectCallee();
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
  const unsigned Offset = isa<CXXOperatorCallExpr>(Call) ? 1 : 0;
  const unsigned Own =
      Method && Method->isExplicitObjectMemberFunction() ? 0 : Offset;
  for (unsigned k = Offset; k < Call->getNumArgs(); ++k)
    if (Call->getArg(k) == Given)
      return !Callee || (k - Own < Callee->getNumParams() &&
                         holdsCallableAnywhere(Callee->getParamDecl(k - Own)
                                                   ->getType()
                                                   .getNonReferenceType(),
                                               Context));
  return false;
}

/// The scope \p At is written in: the nearest statement above it that
/// declares variables of its own or is a block; null when it can't be told.
static const Stmt *scopeAbove(const DynTypedNode &At, ASTContext &Context) {
  DynTypedNode Node = At;
  for (int Depth = 0; Depth < 256; ++Depth) {
    const auto Parents = parentsOf(Context, Node);
    if (Parents.size() != 1)
      return nullptr;
    Node = Parents[0];
    if (const auto *Scope = Node.get<Stmt>();
        isa_and_nonnull<CompoundStmt, IfStmt, SwitchStmt, WhileStmt, DoStmt,
                        ForStmt, CXXForRangeStmt, CXXCatchStmt, StmtExpr,
                        LambdaExpr, BlockExpr>(Scope))
      return Scope;
  }
  return nullptr;
}

/// Whether \p Stored, given to an element of the local container
/// \p Container, is written in the scope the container is declared in (its own
/// block, no nested one): everything it names outlives every use of the
/// container, which the closures it holds are run by.
static bool storedInScopeOf(const Expr *Stored, const VarDecl *Container,
                            ASTContext &Context) {
  const Stmt *Scope = scopeAbove(DynTypedNode::create(*Container), Context);
  return Scope && isa<CompoundStmt>(Scope) &&
         scopeAbove(DynTypedNode::create(*Stored), Context) == Scope;
}

/// The init capture \p Name, a name of what holds a closure, initializes (a
/// copy of it, or a reference to it, that lives as long as the capturing
/// closure), or null.
static const VarDecl *initCaptureOf(const Expr *Name, ASTContext &Context) {
  for (int Depth = 0; Depth < 6; ++Depth) {
    const auto Parents = parentsOf(Context, *Name);
    if (Parents.size() != 1)
      return nullptr;
    if (const auto *Variable = Parents[0].get<VarDecl>())
      return Variable->isInitCapture() ? Variable : nullptr;
    const auto *Above = Parents[0].get<Expr>();
    if (!isa_and_nonnull<MaterializeTemporaryExpr, CXXBindTemporaryExpr,
                         ImplicitCastExpr, ParenExpr, ExprWithCleanups>(
            Above) &&
        !(isa_and_nonnull<CXXConstructExpr>(Above) &&
          cast<CXXConstructExpr>(Above)
              ->getConstructor()
              ->isCopyOrMoveConstructor()))
      return nullptr;
    Name = Above;
  }
  return nullptr;
}

/// Whether the expression \p Made is a statement of its own, its result
/// discarded.
static bool discardedResult(const Expr *Made, ASTContext &Context) {
  for (int Depth = 0; Depth < 6; ++Depth) {
    const auto Parents = parentsOf(Context, *Made);
    if (Parents.size() != 1)
      return false;
    if (Parents[0].get<CompoundStmt>())
      return true;
    const auto *Above = Parents[0].get<Expr>();
    if (!isa_and_nonnull<ExprWithCleanups, CXXBindTemporaryExpr,
                         MaterializeTemporaryExpr, ParenExpr>(Above))
      return false;
    Made = Above;
  }
  return false;
}

/// The local variable whose element \p Element designates (`V[Key]`, an
/// accessor declared to give what its object holds), or null.
static const VarDecl *elementOfLocal(const Expr *Element) {
  bool bElement = false;
  for (int Depth = 0; Element && Depth < 8; ++Depth) {
    Element = Element->IgnoreParenImpCasts();
    if (const auto *Subscript = dyn_cast<CXXOperatorCallExpr>(Element);
        Subscript && Subscript->getOperator() == OO_Subscript &&
        Subscript->getNumArgs() > 0) {
      Element = Subscript->getArg(0);
      bElement = true;
      continue;
    }
    if (const auto *Subscript = dyn_cast<ArraySubscriptExpr>(Element)) {
      Element = Subscript->getBase();
      bElement = true;
      continue;
    }
    if (const auto *Call = dyn_cast<CXXMemberCallExpr>(Element)) {
      const CXXMethodDecl *Method = Call->getMethodDecl();
      if (!Method || !resultDesignatesObject(Method) ||
          returnsPartOrStatic(Method))
        return nullptr;
      Element = Call->getImplicitObjectArgument();
      bElement = true;
      continue;
    }
    const auto *Name = dyn_cast<DeclRefExpr>(Element);
    const auto *Local = Name ? dyn_cast<VarDecl>(Name->getDecl()) : nullptr;
    return bElement && Local && Local->isLocalVarDecl() &&
                   !Local->isStaticLocal() && Local->hasLocalStorage() &&
                   !Local->getType()->isReferenceType() &&
                   !Local->getType()->isPointerType()
               ? Local
               : nullptr;
  }
  return nullptr;
}

/// Whether an object of \p Type does nothing with a callable stored in it but
/// hold it and end it: a closed list (R265). A function type of the
/// configuration, and an array or a container of the configuration whose
/// elements are on the list. Every other class can give the callable out, when
/// it ends or in any function of it, whether or not it shows what it holds.
static bool onlyHoldsCallable(QualType Type, const ASTContext &Context) {
  llvm::SmallVector<StringRef, 8> Functions;
  for (const StringRef Each : vocabulary().SynchronousFunctionTypes.names())
    if (Each.contains("::"))
      Functions.push_back(Each);
  for (int Depth = 0; Depth < 16; ++Depth) {
    Type = Context.getBaseElementType(Type).getCanonicalType();
    if (matchesTypeName(Type, Functions, Context))
      return true;
    if (!isListedContainer(Type, Context))
      return false;
    // (One element type, told by the configuration or by the container itself.)
    llvm::SmallVector<QualType, 4> Elements;
    bool bGuessed = false;
    elementTypesOf(Type, Context, Elements, &bGuessed);
    if (bGuessed || Elements.size() != 1)
      return false;
    Type = Elements[0];
  }
  return false;
}

static const VarDecl *storedIntoContainer(const Expr *Given,
                                          ASTContext &Context);

/// storedIntoContainer, where the container only holds the closure
/// (onlyHoldsCallable).
static const VarDecl *containerHolder(const Expr *Given, ASTContext &Context) {
  const VarDecl *Local = storedIntoContainer(Given, Context);
  return Local && onlyHoldsCallable(Local->getType(), Context) ? Local
                                                               : nullptr;
}

/// The local container \p Given (a closure, or a name of what holds one) is
/// stored into as an element, by a statement of the container's own scope
/// (storedInScopeOf): assigned to an element (`Handlers[Key] = [&] {...};`),
/// given to a parameter of a member function of it declared DMibKeepsArgument
/// (`Handlers.f_Insert([&] {...});`), or written in the list that initializes
/// it. Null otherwise.
static const VarDecl *storedIntoContainer(const Expr *Given,
                                          ASTContext &Context) {
  const Expr *Stored = Given;
  const VarDecl *Assigned = nullptr;
  bool bInList = false;
  for (int Depth = 0; Depth < 12; ++Depth) {
    const auto Parents = parentsOf(Context, *Given);
    if (Parents.size() != 1)
      return nullptr;
    if (const auto *Local = Parents[0].get<VarDecl>())
      return bInList && !Assigned && Local->isLocalVarDecl() &&
                     !Local->isStaticLocal() &&
                     !Local->getType()->isReferenceType() &&
                     !Local->getType()->isPointerType() &&
                     storedInScopeOf(Stored, Local, Context)
                 ? Local
                 : nullptr;
    const auto *Made = Parents[0].get<Expr>();
    if (const auto *Assign = dyn_cast_or_null<CXXOperatorCallExpr>(Made)) {
      if (Assign->getOperator() != OO_Equal || Assign->getNumArgs() != 2 ||
          Assign->getArg(1) != Given)
        return nullptr;
      const VarDecl *Local = elementOfLocal(Assign->getArg(0));
      if (!Local || (Assigned && Assigned != Local))
        return nullptr;
      if (discardedResult(Assign, Context))
        return storedInScopeOf(Stored, Local, Context) ? Local : nullptr;
      // (`Handlers[A] = Handlers[B] = [&] {...};`: another element of it.)
      Assigned = Local;
      Given = Assign;
      continue;
    }
    if (const auto *Call = dyn_cast_or_null<CXXMemberCallExpr>(Made)) {
      if (Assigned)
        return nullptr;
      const auto *Named = dyn_cast<DeclRefExpr>(
          Call->getImplicitObjectArgument()->IgnoreParenImpCasts());
      const auto *Local = Named ? dyn_cast<VarDecl>(Named->getDecl()) : nullptr;
      const CXXMethodDecl *Method = Call->getMethodDecl();
      if (!Local || !Method || !Local->isLocalVarDecl() ||
          Local->isStaticLocal() || Local->getType()->isReferenceType() ||
          !discardedResult(Call, Context))
        return nullptr;
      for (unsigned k = 0; k < Call->getNumArgs() && k < Method->getNumParams();
           ++k)
        if (Call->getArg(k) == Given)
          return keepsArgument(Method, k) &&
                         storedInScopeOf(Stored, Local, Context)
                     ? Local
                     : nullptr;
      return nullptr;
    }
    // (What the inner assignment gives, on to the outer one.)
    if (Assigned &&
        isa_and_nonnull<MaterializeTemporaryExpr, CXXBindTemporaryExpr,
                        ImplicitCastExpr, ParenExpr>(Made)) {
      Given = Made;
      continue;
    }
    if (!Made || Assigned ||
        !isa<MaterializeTemporaryExpr, CXXBindTemporaryExpr, ImplicitCastExpr,
             ParenExpr, ExprWithCleanups, CXXConstructExpr,
             CXXFunctionalCastExpr, InitListExpr, CXXStdInitializerListExpr>(
            Made))
      return nullptr;
    bInList = bInList || isa<InitListExpr, CXXStdInitializerListExpr>(Made);
    Given = Made;
  }
  return nullptr;
}

/// What a use of a container of callables, or of what is reached through it,
/// does with the callables it holds (heldFunctionUse).
struct CHeldFunctionUse {
  /// Runs them, or keeps nothing of them.
  bool bAccepted = false;
  /// A local variable made from it (an iterator, a reference or a copy of an
  /// element, a range-for's), or a structured binding's: accepted when every
  /// use of that is.
  const VarDecl *Local = nullptr;
};

/// Follows \p Name, a name of a container of callables or of what was reached
/// through one, up to what is done with it: an element called, tested or given
/// to a parameter that runs it in place, the container given to a parameter
/// declared DMibRunsHeldFunctionsInPlace, a number read of it, a result
/// discarded: nothing is kept. Everything else isn't accepted.
static CHeldFunctionUse heldFunctionUse(const Expr *Name, ASTContext &Context) {
  TraversalKindScope AsIs(Context, TK_AsIs);
  const CHeldFunctionUse Accepted{true, nullptr};
  const CHeldFunctionUse Kept{false, nullptr};
  // A type nothing of a callable can be kept in: a number, nothing at all.
  auto HoldsNothing = [](QualType Type) {
    Type = Type.getCanonicalType();
    return Type->isArithmeticType() || Type->isEnumeralType() ||
           Type->isVoidType() || Type->isNullPtrType();
  };
  // Whether an argument beside what is followed can receive a callable the
  // container holds: written through (a non-const reference or pointer), or
  // itself called with one (a callable not declared to be kept by the object,
  // which is what is stored).
  auto CanReceive = [&](const FunctionDecl *Callee, unsigned iParameter) {
    if (iParameter >= Callee->getNumParams())
      return true;
    const QualType Type = Callee->getParamDecl(iParameter)->getType();
    if ((Type->isLValueReferenceType() || Type->isPointerType()) &&
        !Type->getPointeeType().isConstQualified())
      return true;
    // (An object can hold where to copy it to.)
    return (holdsCallableAnywhere(Type.getNonReferenceType(), Context) ||
            canReferBack(Type.getNonReferenceType(), Context)) &&
           !Type->isPointerType() && !keepsArgument(Callee, iParameter);
  };
  const Expr *Held = Name;
  for (int Depth = 0; Depth < 24; ++Depth) {
    const auto Parents = parentsOf(Context, *Held);
    if (Parents.size() != 1)
      return Kept;
    if (const auto *Local = Parents[0].get<VarDecl>())
      return Local->hasLocalStorage() && !isa<ParmVarDecl>(Local) &&
                     !Local->isInitCapture()
                 ? CHeldFunctionUse{true, Local}
                 : Kept;
    const auto *Above = Parents[0].get<Expr>();
    if (!Above) {
      // (A statement of its own: the result is discarded. Never a `return`, a
      // `throw`'s operand is an expression, and so is a capture's closure.)
      return isa_and_nonnull<CompoundStmt, ForStmt, IfStmt, WhileStmt, DoStmt,
                             CXXForRangeStmt, LabelStmt, CaseStmt, DefaultStmt,
                             AttributedStmt>(Parents[0].get<Stmt>())
                 ? Accepted
                 : Kept;
    }
    if (isa<ImplicitCastExpr, ParenExpr, MaterializeTemporaryExpr,
            CXXBindTemporaryExpr, ExprWithCleanups, ArraySubscriptExpr>(
            Above)) {
      Held = Above;
    } else if (const auto *Unary = dyn_cast<UnaryOperator>(Above)) {
      Held = Unary;
    } else if (const auto *Binary = dyn_cast<BinaryOperator>(Above)) {
      // (A comparison is a number; a pointer stepped stays one into it.)
      if (!HoldsNothing(Binary->getType()) && !Binary->isAdditiveOp())
        return Kept;
      if (Binary->isAssignmentOp())
        return Kept;
      Held = Binary;
    } else if (const auto *Member = dyn_cast<MemberExpr>(Above)) {
      const auto *Method = dyn_cast<CXXMethodDecl>(Member->getMemberDecl());
      if (!Method) {
        if (!isa<FieldDecl>(Member->getMemberDecl()))
          return Kept;
        Held = Member;
      } else {
        const auto Calls = parentsOf(Context, *Member);
        const auto *Call =
            Calls.size() == 1 ? Calls[0].get<CXXMemberCallExpr>() : nullptr;
        if (!Call)
          return Kept;
        if (Method->getOverloadedOperator() == OO_Call)
          return Accepted;
        for (unsigned k = 0; k < Call->getNumArgs(); ++k)
          if (CanReceive(Method, k))
            return Kept;
        Held = Call;
      }
    } else if (const auto *Construct = dyn_cast<CXXConstructExpr>(Above)) {
      // A copy (of an element, an iterator, the container given by value).
      if (!Construct->getConstructor()->isCopyOrMoveConstructor())
        return Kept;
      Held = Construct;
    } else if (const auto *Call = dyn_cast<CallExpr>(Above)) {
      const FunctionDecl *Callee = Call->getDirectCallee();
      const auto *Operator = dyn_cast<CXXOperatorCallExpr>(Call);
      const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
      // Called through a pointer to a function, or the object of a call.
      if (Call->getCallee()->IgnoreParenImpCasts() ==
          Held->IgnoreParenImpCasts())
        return Accepted;
      if (!Callee)
        return Kept;
      if (Operator && Call->getNumArgs() > 0 && Call->getArg(0) == Held) {
        switch (Operator->getOperator()) {
        case OO_Call:
          return Accepted;
        case OO_Subscript:
        case OO_Star:
        case OO_Arrow:
        case OO_PlusPlus:
        case OO_MinusMinus:
        case OO_EqualEqual:
        case OO_ExclaimEqual:
        case OO_Exclaim:
        // (What it held is replaced; the result names it.)
        case OO_Equal:
          Held = Call;
          break;
        default:
          return Kept;
        }
        if (HoldsNothing(Held->getType()))
          return Accepted;
        continue;
      }
      // An element copied into another of the same local container.
      if (const auto *Named = dyn_cast<DeclRefExpr>(Name);
          Named && Operator && Operator->getOperator() == OO_Equal &&
          Call->getNumArgs() == 2 && Call->getArg(1) == Held &&
          elementOfLocal(Call->getArg(0)) == Named->getDecl()) {
        Held = Call;
        continue;
      }
      if (Operator && HoldsNothing(Call->getType()) &&
          Operator->isComparisonOp())
        return Accepted;
      const unsigned Offset =
          Operator && Method && Method->isImplicitObjectMemberFunction() ? 1
                                                                         : 0;
      // Moved or forwarded: what is done with that.
      if (Call->getNumArgs() == 1 && Call->getArg(0) == Held &&
          isListedMoveOrForward(Callee)) {
        Held = Call;
        continue;
      }
      for (unsigned k = Offset; k < Call->getNumArgs(); ++k)
        if (Call->getArg(k) == Held)
          return k - Offset < Callee->getNumParams() &&
                         (runsHeldFunctionsParameter(Callee, k - Offset) ||
                          // (What runs it can also give it back.)
                          ((runsInPlaceParameter(Callee, k - Offset) ||
                            runsToCompletionParameter(Callee, k - Offset)) &&
                           (!canReferBack(
                                Callee->getReturnType().getNonReferenceType(),
                                Context) ||
                            temporaryResultConsumedInPlace(Call, Context))))
                     ? Accepted
                     : Kept;
      return Kept;
    } else {
      // (Captured: the closure is judged where it is; its own uses are names
      // of the same variable.)
      return Kept;
    }
    if (HoldsNothing(Held->getType()))
      return Accepted;
  }
  return Kept;
}

/// The variables and bindings that an expression names.
struct CNamedInValue : TCVisitOnce<CNamedInValue> {
  llvm::SmallVector<const ValueDecl *, 4> Named;
  bool VisitDeclRefExpr(DeclRefExpr *E) {
    if (isa<VarDecl, BindingDecl>(E->getDecl()))
      Named.push_back(E->getDecl());
    return true;
  }
};

/// Whether \p Lambda captures something of the body it is written in, or of one
/// around that which runs it as its own: the body of a closure called where it
/// is written is part of the body around it. Of an init capture, what its
/// initializer names; yes when that names nothing.
static bool capturesOfBodyAround(const LambdaExpr *Lambda,
                                 ASTContext &Context) {
  llvm::SmallPtrSet<const DeclContext *, 4> Bodies;
  const DeclContext *Body = Lambda->getLambdaClass()->getDeclContext();
  while (Body && Bodies.insert(Body).second) {
    const auto *Operator = dyn_cast<CXXMethodDecl>(Body);
    if (!Operator || !Operator->getParent()->isLambda() ||
        // (R264: one with an explicit object parameter stays silent until the
        // callee's body answers.)
        Operator->isExplicitObjectMemberFunction() ||
        !inPlaceOperator(lambdaOfClosure(Operator->getParent(), Context),
                         Context))
      break;
    Body = Operator->getParent()->getDeclContext();
  }
  auto OfBody = [&](const ValueDecl *Each) {
    return Bodies.contains(Each->getDeclContext());
  };
  return llvm::any_of(Lambda->captures(), [&](const LambdaCapture &Each) {
    if (!Each.capturesVariable())
      return false;
    const ValueDecl *Captured = Each.getCapturedVar();
    if (!Lambda->isInitCapture(&Each))
      return OfBody(Captured);
    const auto *Made = dyn_cast<VarDecl>(Captured);
    CNamedInValue Names;
    if (Made && Made->getInit())
      Names.TraverseStmt(const_cast<Expr *>(Made->getInit()));
    return Names.Named.empty() || llvm::any_of(Names.Named, OfBody);
  });
}

/// Whether the closure \p Lambda, written as the argument of \p Call for its
/// parameter \p iParameter, a reference declared DMibReturnsPart() or
/// DMibForwardsArgument, leaves, whatever is done with the result (R252): that
/// the callee keeps it isn't verified for every such parameter yet, and is
/// judged here, where the closure captures something of the body it is written
/// in (capturesOfBodyAround; not one written in a closure that is called later:
/// R262). ONE condition, to be taken out when the callee's body answers
/// (7.2.1f).
static bool judgedWhereGiven(const LambdaExpr *Lambda, const CallExpr *Call,
                             unsigned iParameter, ASTContext &Context) {
  const FunctionDecl *Callee = Call->getDirectCallee();
  return vocabulary().KeptConstParameters && Callee &&
         iParameter < Callee->getNumParams() &&
         Callee->getParamDecl(iParameter)->getType()->isReferenceType() &&
         resultRefersToParameter(Callee, iParameter) &&
         capturesOfBodyAround(Lambda, Context);
}

/// How \p Lambda's closure object is held where it is made, and the local
/// variable that holds it (EInPlaceHolder::Local).
static std::pair<EInPlaceHolder, const VarDecl *>
inPlaceHolder(const LambdaExpr *Lambda, ASTContext &Context) {
  // (A coroutine's frame outlives the call that starts it.)
  if (coroutineLambda(Lambda))
    return {EInPlaceHolder::None, nullptr};
  // Called where it is written, in any spelling (also one whose body is a
  // root of its own, being annotated: inPlaceOperator, not only
  // inlinedOperator).
  if (inPlaceOperator(Lambda, Context))
    return {EInPlaceHolder::Called, nullptr};
  const CXXMethodDecl *Operator = Lambda->getCallOperator();
  const bool bExplicitObject =
      Operator && Operator->isExplicitObjectMemberFunction();
  // The initializer of a local variable, through what only makes or keeps
  // the closure object; an argument bound to a parameter declared
  // DMibRunsGivenFunctionInPlace (the declaration says it runs there); or,
  // of one with an explicit object parameter (which inlinedOperator doesn't
  // splice), the object of a call of its call operator.
  TraversalKindScope AsIs(Context, TK_AsIs);
  DynTypedNode Node = DynTypedNode::create(*Lambda);
  const Expr *Given = Lambda;
  const VarDecl *Local = nullptr;
  for (int Depth = 0; Depth < 8 && !Local; ++Depth) {
    const auto Parents = parentsOf(Context, Node);
    if (Parents.empty())
      return {EInPlaceHolder::None, nullptr};
    Node = Parents[0];
    if ((Local = Node.get<VarDecl>()))
      break;
    const auto *Made = Node.get<Expr>();
    if (const auto *Call = dyn_cast_or_null<CallExpr>(Made)) {
      // (Assigned to a local, which keeps it as an initializer would.)
      if (const VarDecl *Assigned = assignedHolder(Given, Context))
        return {EInPlaceHolder::Local, Assigned};
      // (Stored into a local container.)
      if (const VarDecl *Container = containerHolder(Lambda, Context);
          Container && !Container->getType()->isPointerType() &&
          holderStaysLocal(Container, Context, EHolds::Kept, Lambda))
        return {EInPlaceHolder::Container, Container};
      if (givenToWhatRunsIt(Call, Given, Context))
        return {EInPlaceHolder::GivenInPlace, nullptr};
      const FunctionDecl *Callee = Call->getDirectCallee();
      const bool bOperator = isa<CXXOperatorCallExpr>(Call) &&
                             isa_and_nonnull<CXXMethodDecl>(Callee);
      if (bExplicitObject && bOperator &&
          cast<CXXOperatorCallExpr>(Call)->getOperator() == OO_Call &&
          Call->getNumArgs() > 0 && Call->getArg(0) == Given)
        return {EInPlaceHolder::Called, nullptr};
      const unsigned Offset = bOperator ? 1 : 0;
      for (unsigned k = Offset; Callee && k < Call->getNumArgs(); ++k)
        if (Call->getArg(k) == Given)
          return {k - Offset >= Callee->getNumParams() ? EInPlaceHolder::None
                  : runsInPlaceParameter(Callee, k - Offset) ||
                          runsToCompletionParameter(Callee, k - Offset)
                      ? EInPlaceHolder::GivenInPlace
                  : resultRefersToParameter(Callee, k - Offset) &&
                          resultStaysLocal(Call, Context) &&
                          !judgedWhereGiven(Lambda, Call, k - Offset, Context)
                      ? EInPlaceHolder::GivenInPlace
                  // (Into a result that only holds a copy of it: that one
                  // stays, DMibResultHoldsCopyOfArgument.)
                  : resultHoldsCopyOfParameter(Callee, k - Offset) &&
                          !resultRefersToParameter(Callee, k - Offset) &&
                          copiedResultStays(Call, Lambda, Context)
                      ? EInPlaceHolder::GivenInPlace
                  : calleeClosureParameter(Lambda, Context)
                      ? EInPlaceHolder::GivenToClosure
                      : EInPlaceHolder::None,
                  nullptr};
      return {EInPlaceHolder::None, nullptr};
    }
    if (Parents.size() != 1 || !Made ||
        !isa<MaterializeTemporaryExpr, CXXBindTemporaryExpr, ImplicitCastExpr,
             ParenExpr, ExprWithCleanups, CXXConstructExpr,
             CXXFunctionalCastExpr>(Made)) {
      // (An element of the list that initializes a local container.)
      if (isa_and_nonnull<InitListExpr, CXXStdInitializerListExpr>(Made))
        if (const VarDecl *Container = containerHolder(Lambda, Context))
          return {EInPlaceHolder::Container, Container};
      return {EInPlaceHolder::None, nullptr};
    }
    Given = Made;
  }
  if (!Local || !Local->isLocalVarDecl() || Local->isStaticLocal() ||
      Local->getType()->isPointerType())
    return {EInPlaceHolder::None, nullptr};
  if (!bodyThroughBlocks(Local->getDeclContext()))
    return {EInPlaceHolder::None, nullptr};
  return {EInPlaceHolder::Local, Local};
}

/// The body the lambda of the class \p Closure is written in that is no
/// lambda's call operator (through the closures it is written in): a function,
/// an Objective-C method, a block that is in neither; or null: a lambda outside
/// any.
static const Decl *outermostBody(const CXXRecordDecl *Closure) {
  const DeclContext *Around = Closure->getDeclContext();
  const Decl *Outermost = nullptr;
  while (true) {
    while (const auto *Block = dyn_cast_or_null<BlockDecl>(Around)) {
      if (blockUnderConstruction(Block))
        return nullptr;
      Outermost = Block;
      Around = Block->getDeclContext();
    }
    if (const auto *Method = dyn_cast_or_null<ObjCMethodDecl>(Around))
      return Method;
    const auto *Function = dyn_cast_or_null<FunctionDecl>(Around);
    // (Written in a closure that is in no function, a default member
    // initializer's: the outermost closure's call operator is the body it is
    // written in.)
    if (!Function)
      return Outermost;
    const auto *Method = dyn_cast<CXXMethodDecl>(Function);
    if (!Method || !Method->getParent()->isLambda())
      return Function;
    Outermost = Function;
    // (A closure that no lambda expression above its body makes, one a type
    // names, is written in no body: its declaration context, the function
    // whose instantiation named it, is not where it is written.)
    if (!lambdaOfCallOperator(Method, Method->getASTContext()))
      return Function;
    Around = Method->getParent()->getDeclContext();
  }
}

/// Whether what \p Callee gives can be what the closure that it runs for its
/// parameter \p iParameter gives, and it doesn't declare that
/// (DMibReturnsGivenFunctionResult): then nothing follows that result.
static bool givesUntoldResult(const FunctionDecl *Callee, unsigned iParameter,
                              ASTContext &Context) {
  const QualType Result = Callee->getReturnType();
  return !Result->isVoidType() && !cantRefer(Result, Context) &&
         !listedInPlaceCallee(Callee, iParameter);
}

/// Whether \p Name, a name of a closure object, is the object of a call of
/// its call operator: through every parent (a generic lambda's
/// specialization shares what doesn't depend on its parameters with the
/// pattern).
/// Whether \p Name, a name of a closure object, is given as an argument to a
/// parameter that runs it in place or to completion (declared, or of
/// InPlaceCallees): it doesn't leave by that giving; what the callee does
/// with it is its own verification.
/// Whether the result of \p Call is held by a local that is only acted on and
/// ends before the closure object that \p Name names (R269).
static bool resultEndsBefore(const CallExpr *Call, const Expr *Name,
                             ASTContext &Context) {
  const auto *Named = dyn_cast<DeclRefExpr>(Name);
  const auto *Object = Named ? dyn_cast<VarDecl>(Named->getDecl()) : nullptr;
  const VarDecl *Holder = Object && Object->hasLocalStorage()
                              ? heldByLocalActedOn(Call, Context)
                              : nullptr;
  return Holder && holderEndsBefore(Holder, Object, Context);
}

static bool givenToInPlaceParameter(const Expr *Name, ASTContext &Context,
                                    bool bResultToo) {
  const Expr *Given = Name;
  // (Its address, `&fContext`: a parameter that is a pointer to a function
  // object and is declared to run it in place.)
  bool bAddress = false;
  bool bMoved = false;
  for (int Depth = 0; Depth < 8; ++Depth) {
    const std::optional<DynTypedNode> Up = parentThatRuns(Given, Context);
    if (!Up)
      return false;
    const auto *Parent = Up->get<Expr>();
    if (!Parent)
      return false;
    if (isa<ImplicitCastExpr, ParenExpr, MaterializeTemporaryExpr,
            CXXBindTemporaryExpr>(Parent) ||
        givesItsOperand(Parent, Given)) {
      bMoved |= isa<CallExpr>(Parent);
      Given = Parent;
      continue;
    }
    // Converted into a temporary type-erased holder made at the argument: its
    // converting constructor declares that it keeps the argument
    // (DMibKeepsArgument, as for any holder); the holder lives only as long
    // as the call it is bound to a parameter of (what runs it in place).
    // A copy or move of the closure into a parameter that takes it by value
    // is the initialization of that parameter: it runs the copy in place.
    if (const auto *Construct = dyn_cast<CXXConstructExpr>(Parent);
        Construct && Construct->getConstructor()->isCopyOrMoveConstructor() &&
        Construct->getNumArgs() == 1 && Construct->getArg(0) == Given) {
      Given = Parent;
      continue;
    }
    if (const auto *Construct = dyn_cast<CXXConstructExpr>(Parent);
        Construct && !Construct->getConstructor()->isCopyOrMoveConstructor()) {
      // (Whether its converting constructor declares that it keeps the
      // argument (DMibKeepsArgument) or says nothing, nothing is kept beyond
      // the object, which lives only as long as the call it is bound to a
      // parameter of that runs it in place, as a closure written there.)
      bool bGiven = false;
      for (unsigned k = 0; k < Construct->getNumArgs(); ++k)
        bGiven = bGiven || Construct->getArg(k) == Given;
      if (!bGiven)
        return false;
      Given = Parent;
      continue;
    }
    if (const auto *Operator = dyn_cast<UnaryOperator>(Parent);
        Operator && Operator->getOpcode() == UO_AddrOf && !bAddress) {
      bAddress = true;
      Given = Parent;
      continue;
    }
    const auto *Call = dyn_cast<CallExpr>(Parent);
    if (Call && !bAddress &&
        (Call->getBuiltinCallee() == Builtin::BI__builtin_addressof ||
         Call->getBuiltinCallee() == Builtin::BI__addressof ||
         Call->getBuiltinCallee() == Builtin::BIaddressof)) {
      bAddress = true;
      Given = Parent;
      continue;
    }
    // (Given to a callable declared to run what it is given in place.)
    if (Call && !bAddress && givenToWhatRunsIt(Call, Given, Context))
      return true;
    const FunctionDecl *Callee = Call ? Call->getDirectCallee() : nullptr;
    if (!Callee)
      return false;
    const unsigned Offset = isa<CXXOperatorCallExpr>(Call) &&
                                    isa<CXXMethodDecl>(Callee) &&
                                    cast<CXXMethodDecl>(Callee)
                                        ->isImplicitObjectMemberFunction()
                                ? 1
                                : 0;
    for (unsigned k = Offset; k < Call->getNumArgs(); ++k)
      if (Call->getArg(k) == Given)
        return k - Offset < Callee->getNumParams() &&
               !((bAddress || bMoved) &&
                 givesUntoldResult(Callee, k - Offset, Context)) &&
               (!bAddress ||
                (runsInPlaceParameter(Callee, k - Offset) &&
                 pointsToFunctionObject(
                     Callee->getParamDecl(k - Offset)->getType()))) &&
               (runsInPlaceParameter(Callee, k - Offset) ||
                runsToCompletionParameter(Callee, k - Offset) ||
                // (Run before the future the call gives has completed, which
                // the call's result is awaited or waited for in the full
                // expression: awaitedResult.)
                (runsBeforeCompletionParameter(Callee, k - Offset) &&
                 awaitedResult(Call, Context)) ||
                (bResultToo && resultRefersToParameter(Callee, k - Offset) &&
                 (resultStaysLocal(Call, Context) ||
                  resultEndsBefore(Call, Name, Context))) ||
                (bResultToo &&
                 resultHoldsCopyOfParameter(Callee, k - Offset) &&
                 !resultRefersToParameter(Callee, k - Offset) &&
                 copiedResultStays(Call, Name, Context)));
    return false;
  }
  return false;
}

static bool calledName(const Expr *Name, ASTContext &Context,
                       unsigned Depth) {
  if (Depth >= 8)
    return false;
  const auto Parents = parentsOf(Context, *Name);
  if (Parents.empty())
    return false;
  for (const DynTypedNode &Each : Parents) {
    const auto *Parent = Each.get<Expr>();
    if (!Parent)
      return false;
    if (isa<ImplicitCastExpr, ParenExpr>(Parent) ||
        givesItsOperand(Parent, Name)) {
      if (!calledName(Parent, Context, Depth + 1))
        return false;
      continue;
    }
    // (Its address compared: no use of it.)
    if (const auto *Address = dyn_cast<UnaryOperator>(Parent);
        Address && Address->getOpcode() == UO_AddrOf) {
      const std::optional<DynTypedNode> Up = parentThatRuns(Address, Context);
      const Stmt *Above = Up ? Up->get<Stmt>() : nullptr;
      while (isa_and_nonnull<ImplicitCastExpr, ParenExpr>(Above)) {
        const auto Next = parentThatRuns(cast<Expr>(Above), Context);
        Above = Next ? Next->get<Stmt>() : nullptr;
      }
      const auto *Compared = dyn_cast_or_null<BinaryOperator>(Above);
      if (!Compared || !Compared->isComparisonOp())
        return false;
      continue;
    }
    if (const auto *Call = dyn_cast<CXXOperatorCallExpr>(Parent)) {
      if (Call->getOperator() != OO_Call || Call->getNumArgs() == 0 ||
          Call->getArg(0) != Name)
        return false;
      continue;
    }
    // (The call in a generic closure's pattern, whose arguments depend on its
    // parameters.)
    if (const auto *Call = dyn_cast<CallExpr>(Parent);
        Call && Call->isTypeDependent() && Call->getCallee() == Name)
      continue;
    // (`f.operator ()(...)` of a call operator with an explicit object
    // parameter: a plain call given the object first.)
    if (const auto *Call = dyn_cast<CallExpr>(Parent);
        Call && !isa<CXXMemberCallExpr>(Call)) {
      const auto *Method =
          dyn_cast_or_null<CXXMethodDecl>(Call->getDirectCallee());
      if (!Method || !Method->isExplicitObjectMemberFunction() ||
          Method->getOverloadedOperator() != OO_Call ||
          Call->getNumArgs() == 0 || Call->getArg(0) != Name)
        return false;
      continue;
    }
    const auto *Member = dyn_cast<MemberExpr>(Parent);
    const auto *Method =
        Member ? dyn_cast<CXXMethodDecl>(Member->getMemberDecl()) : nullptr;
    if (!Method || Method->getOverloadedOperator() != OO_Call)
      return false;
    const auto Above = parentsOf(Context, *Member);
    if (Above.empty() || llvm::any_of(Above, [](const DynTypedNode &Call) {
          return !Call.get<CXXMemberCallExpr>();
        }))
      return false;
  }
  return true;
}

/// Whether each closure written in \p Function is called in place: the
/// greatest fixpoint of calledOnlyInPlace's rule over them all.
static CInPlaceOfFunction inPlaceOf(const Decl *Function, bool bPatterns,
                                    EGivenWay Way, ASTContext &Context) {
  TraversalKindScope AsIs(Context, TK_AsIs);
  // Every lambda expression of the body, the closures' bodies included: of a
  // generic lambda the specializations' bodies (the pattern's, dependent, has
  // calls that name no call operator), or the pattern's when there is none
  // or bPatterns. With each name, the closures it is in.
  struct CWalk : TCVisitOnce<CWalk> {
    ASTContext &Context;
    bool bPatterns;
    /// The names to record (the second walk), by declaration, each with the
    /// closures it may hold.
    const llvm::DenseMap<const ValueDecl *,
                         llvm::SmallVector<const LambdaExpr *, 1>> *Names =
        nullptr;
    /// The first walk: each local variable a name of another is assigned to
    /// (assignedHolder), by the name's declaration.
    llvm::SmallVector<std::pair<const ValueDecl *, const VarDecl *>, 2>
        Assigned;
    /// The second walk: the parameters of the closures' call operators.
    const llvm::DenseSet<const ParmVarDecl *> *Parameters = nullptr;
    /// The names of coroutine closures: called and awaited, or captured by
    /// reference (awaitedWhereCalled).
    const llvm::DenseSet<const ValueDecl *> *Coroutines = nullptr;
    /// The containers closures are stored into (containerHolder).
    const llvm::DenseSet<const ValueDecl *> *Containers = nullptr;
    /// The first walk: the containers a name is stored into (containerHolder).
    llvm::SmallVector<const VarDecl *, 2> StoredInto;
    /// (Of the walk before this one, StoredAt.)
    const llvm::DenseMap<const ValueDecl *, llvm::SmallVector<const Expr *, 1>>
        *StoredFrom = nullptr;
    /// Of each of those, what is stored.
    llvm::DenseMap<const ValueDecl *, llvm::SmallVector<const Expr *, 1>>
        StoredAt;
    llvm::SmallVector<const LambdaExpr *, 8> Lambdas;
    llvm::DenseMap<const ValueDecl *, llvm::SmallVector<CInPlaceUse, 4>> Uses;
    /// The closures whose body is being walked, each with the function that
    /// body is of.
    llvm::SmallVector<std::pair<const LambdaExpr *, const DeclContext *>, 4>
        Stack;
    /// The closure whose capture's initializer is being walked.
    const LambdaExpr *CaptureOf = nullptr;
    /// Whether that capture is by reference.
    bool bCaptureByReference = false;
    const Decl *Outer;
    EGivenWay Way;
    CWalk(ASTContext &Context, bool bPatterns, const Decl *Outer, EGivenWay Way)
        : Context(Context), bPatterns(bPatterns), Outer(Outer), Way(Way) {}
    bool shouldVisitImplicitCode() const { return true; }
    bool walkBody(const LambdaExpr *E, const FunctionDecl *Operator) {
      if (!Operator || !Operator->getBody())
        return true;
      Stack.push_back({E, Operator});
      const bool bGoOn = TraverseStmt(const_cast<Stmt *>(Operator->getBody()));
      Stack.pop_back();
      return bGoOn;
    }
    // (The copies of the parameters into a coroutine's frame, and its other
    // implicit code, name them without using them.)
    bool TraverseCoroutineBodyStmt(CoroutineBodyStmt *S) {
      return TraverseStmt(S->getBody());
    }
    // (A block's body is walked as a closure's is, written in the function:
    // the block leaves, so a name declared outside it that it uses isn't
    // called in place, and a name declared in it is the block's own.)
    bool TraverseBlockDecl(BlockDecl *D) {
      Stack.push_back({nullptr, D});
      const bool bGoOn =
          TCVisitOnce<CWalk>::TraverseBlockDecl(D);
      Stack.pop_back();
      return bGoOn;
    }
    bool TraverseLambdaExpr(LambdaExpr *E) {
      if (!Names)
        Lambdas.push_back(E);
      for (unsigned i = 0; i < E->capture_size(); ++i) {
        const LambdaCapture *Capture = E->capture_begin() + i;
        if (E->isInitCapture(Capture)) {
          // (A new variable made of it: a name not called. It lives as long
          // as this closure does, which must be in place for it to be.)
          if (!TraverseDecl(Capture->getCapturedVar()))
            return false;
          if (Names && Names->contains(Capture->getCapturedVar())) {
            CInPlaceUse Held;
            Held.bAccepted = true;
            Held.Within.push_back(E);
            Uses[Capture->getCapturedVar()].push_back(std::move(Held));
          }
          continue;
        }
        if (Expr *Init = E->capture_init_begin()[i]) {
          const LambdaExpr *Outside = CaptureOf;
          const bool bOutside = bCaptureByReference;
          CaptureOf = E;
          bCaptureByReference = Capture->getCaptureKind() == LCK_ByRef;
          const bool bGoOn = TraverseStmt(Init);
          CaptureOf = Outside;
          bCaptureByReference = bOutside;
          if (!bGoOn)
            return false;
        }
      }
      const FunctionTemplateDecl *Generic = E->getDependentCallOperator();
      bool bWalked = false;
      if (Generic && !bPatterns)
        for (const FunctionDecl *Each : snapshotOf(Generic->specializations()))
          if (Each->getBody()) {
            bWalked = true;
            if (!walkBody(E, Each))
              return false;
          }
      if (!bWalked)
        return walkBody(E, E->getCallOperator());
      return true;
    }
    /// Whether \p E, a name of a parameter of a closure's call operator, is
    /// used as one that is run in place is: called, tested, given to a
    /// parameter that runs it in place, or captured by a closure that is in
    /// place.
    void parameterUse(const DeclRefExpr *E, CInPlaceUse &Use) {
      Use.bAccepted = CaptureOf || calledName(E, Context) ||
                      givenToInPlaceParameter(E, Context, false) ||
                      testedName(E, Context);
      if (Use.bAccepted)
        return;
      Use.GivenTo = calleeClosureParameter(E, Context);
      Use.bAccepted = Use.GivenTo != nullptr;
    }
    /// Whether \p E, a name of what holds a closure, is used as one in place
    /// may be.
    void closureUse(const DeclRefExpr *E, CInPlaceUse &Use) {
      // (Copied by an init capture: the closure that captures it decides.)
      if (const VarDecl *Copy = initCaptureOf(E, Context)) {
        Use.bAccepted = Names->contains(Copy);
        return;
      }
      // (Assigned to a local or stored into a local container: a name of the
      // closure too, whose uses decide.)
      Use.bAccepted = CaptureOf || calledName(E, Context) ||
                      testedName(E, Context) ||
                      givenToInPlaceParameter(E, Context, true) ||
                      assignedHolder(E, Context) ||
                      assignedObject(E, Context) || containerHolder(E, Context);
      if (Use.bAccepted)
        return;
      if (addressGivenToConstParameter(E, Context) ||
          givenToKeepingFunctionOfTemporary(E, Context)) {
        Use.bAccepted = true;
        return;
      }
      bool bItself = false;
      llvm::SmallVector<const Expr *, 1> Beside;
      if (const VarDecl *Keeper =
              localKeepingObject(E, Context, &bItself, &Beside);
          Keeper && (bItself || (Way == EGivenWay::Any &&
                                 targetLocals(Beside, Context, Use.Beside)))) {
        Use.bAccepted = true;
        Use.KeptBy = Keeper;
        Use.KeptAt = E;
        return;
      }
      Use.GivenTo = calleeClosureParameter(E, Context);
      Use.bAccepted = Use.GivenTo != nullptr;
    }
    bool VisitDeclRefExpr(DeclRefExpr *E) {
      if (!Names) {
        if (const VarDecl *Holder = assignedHolder(E, Context))
          Assigned.push_back({E->getDecl(), Holder});
        else if (const VarDecl *Copy = initCaptureOf(E, Context))
          Assigned.push_back({E->getDecl(), Copy});
        else if (const VarDecl *Container = containerHolder(E, Context)) {
          Assigned.push_back({E->getDecl(), Container});
          StoredInto.push_back(Container);
          StoredAt[Container].push_back(E);
        }
        return true;
      }
      const auto *Parameter = dyn_cast<ParmVarDecl>(E->getDecl());
      const bool bParameter = Parameter && Parameters->contains(Parameter);
      if (!bParameter && !Names->contains(E->getDecl()))
        return true;
      const ValueDecl *Name = E->getDecl();
      CInPlaceUse Use;
      if (bParameter)
        parameterUse(E, Use);
      else if (Coroutines->contains(Name))
        Use.bAccepted =
            CaptureOf ? bCaptureByReference : calledAndAwaited(E, Context);
      else if (Containers->contains(Name)) {
        // (Followed only as far as one expression goes: a variable made from
        // it isn't a name whose uses are walked here.)
        const CHeldFunctionUse Held = heldFunctionUse(E, Context);
        // (By every way it goes from where it is stored: holderStaysLocal.)
        const auto *Local = dyn_cast<VarDecl>(Name);
        const auto Stored =
            StoredFrom ? StoredFrom->find(Name) : decltype(StoredFrom->end()){};
        Use.bAccepted =
            CaptureOf || (Held.bAccepted && !Held.Local) ||
            (Local && StoredFrom && Stored != StoredFrom->end() &&
             llvm::all_of(Stored->second, [&](const Expr *At) {
               return holderStaysLocal(Local, Context, EHolds::Kept, At);
             }));
      } else
        closureUse(E, Use);
      // The closures between the function the name is declared in and the
      // name.
      const DeclContext *Declared = Name->getDeclContext();
      unsigned First = 0;
      if (dyn_cast<Decl>(Declared) != Outer) {
        First = Stack.size() + 1;
        for (unsigned i = 0; i < Stack.size(); ++i)
          if (Stack[i].second == Declared)
            First = i + 1;
      }
      if (First > Stack.size())
        Use.bAccepted = false;
      else
        for (unsigned i = First; i < Stack.size(); ++i) {
          if (Stack[i].first)
            Use.Within.push_back(Stack[i].first);
          else
            Use.bAccepted = false;
        }
      if (CaptureOf)
        Use.Within.push_back(CaptureOf);
      Uses[Name].push_back(std::move(Use));
      return true;
    }
    bool walk() {
      if (!TraverseStmt(const_cast<Stmt *>(Outer->getBody())))
        return false;
      // (A local of a statement expression in a constructor's initializer.)
      if (const auto *Constructor = dyn_cast<CXXConstructorDecl>(Outer))
        for (const CXXCtorInitializer *Initializer : Constructor->inits())
          if (!TraverseStmt(const_cast<Expr *>(Initializer->getInit())))
            return false;
      return true;
    }
  };
  CInPlaceOfFunction Result;
  if (!Function->getBody())
    return Result;
  CWalk Walk(Context, bPatterns, Function, Way);
  Walk.walk();
  // How each is held, and the names of what holds it: the local, and its
  // call operator's explicit object parameter (the closure itself, in its
  // body).
  llvm::DenseMap<const ValueDecl *, llvm::SmallVector<const LambdaExpr *, 1>>
      Names;
  auto Name = [&](const ValueDecl *Of, const LambdaExpr *Lambda) {
    auto &Lambdas = Names[Of];
    if (llvm::is_contained(Lambdas, Lambda))
      return false;
    Lambdas.push_back(Lambda);
    return true;
  };
  auto EachObjectParameter =
      [](const LambdaExpr *Lambda,
         llvm::function_ref<void(const ParmVarDecl *)> Each) {
        const CXXMethodDecl *Operator = Lambda->getCallOperator();
        if (!Operator || !Operator->isExplicitObjectMemberFunction())
          return;
        Each(Operator->getParamDecl(0));
        if (const FunctionTemplateDecl *Generic =
                Lambda->getDependentCallOperator())
          for (const FunctionDecl *Of : snapshotOf(Generic->specializations()))
            if (Of->getNumParams() > 0)
              Each(Of->getParamDecl(0));
      };
  llvm::DenseSet<const ParmVarDecl *> Parameters;
  auto AddParameters = [&](const CXXMethodDecl *Operator) {
    for (unsigned i = Operator->isExplicitObjectMemberFunction() ? 1 : 0;
         i < Operator->getNumParams(); ++i) {
      // (A number holds no callable: nothing asks for it.)
      const QualType Type = Operator->getParamDecl(i)->getType();
      if (Type.getNonReferenceType()->isArithmeticType() ||
          Type.getNonReferenceType()->isEnumeralType())
        continue;
      Parameters.insert(Operator->getParamDecl(i));
      Result.ParameterInPlace[Operator->getParamDecl(i)] = true;
    }
  };
  llvm::DenseSet<const ValueDecl *> Coroutines;
  llvm::DenseSet<const ValueDecl *> Containers(Walk.StoredInto.begin(),
                                               Walk.StoredInto.end());
  for (const LambdaExpr *Lambda : Walk.Lambdas) {
    Result.OfClass[Lambda->getLambdaClass()] = Lambda;
    if (const CXXMethodDecl *Operator = Lambda->getCallOperator())
      AddParameters(Operator);
    if (const FunctionTemplateDecl *Generic =
            Lambda->getDependentCallOperator())
      for (const FunctionDecl *Each : snapshotOf(Generic->specializations()))
        AddParameters(cast<CXXMethodDecl>(Each));
    const auto [Holder, Local] = inPlaceHolder(Lambda, Context);
    Result.InPlace[Lambda] = Holder != EInPlaceHolder::None;
    if (Holder == EInPlaceHolder::Container)
      Containers.insert(Local);
    // Run to completion before the body goes on: where it is made, or, a
    // coroutine closure kept in a local, by every name of that.
    if (Holder == EInPlaceHolder::None) {
      const auto [bAwaited, Kept] = awaitedWhereMade(Lambda, Context);
      const bool bKept = Kept && coroutineLambda(Lambda);
      Result.Awaited[Lambda] = bAwaited || bKept;
      if (bKept) {
        Coroutines.insert(Kept);
        Name(Kept, Lambda);
      }
      // (Its explicit object parameter is one more name of it: by it the body
      // can give it away.)
      if ((bAwaited || bKept) && coroutineLambda(Lambda))
        EachObjectParameter(Lambda, [&](const ParmVarDecl *Object) {
          Coroutines.insert(Object);
          Name(Object, Lambda);
        });
    }
    if (Holder == EInPlaceHolder::GivenToClosure)
      Result.GivenTo[Lambda] = calleeClosureParameter(Lambda, Context);
    if (Holder == EInPlaceHolder::None)
      continue;
    if (Local)
      Name(Local, Lambda);
    EachObjectParameter(
        Lambda, [&](const ParmVarDecl *Object) { Name(Object, Lambda); });
  }
  // A local a name is assigned to holds what that name holds (a recursion
  // through a local `TCFunction` assigned after the closure is made).
  for (bool bChanged = !Walk.Assigned.empty(); bChanged;) {
    bChanged = false;
    for (const auto &[From, To] : Walk.Assigned) {
      const auto It = Names.find(From);
      if (It == Names.end())
        continue;
      const llvm::SmallVector<const LambdaExpr *, 1> Held = It->second;
      for (const LambdaExpr *Lambda : Held)
        bChanged |= Name(To, Lambda);
    }
  }
  for (const auto &[Held, Lambdas] : Names)
    if (const auto *Local = dyn_cast<VarDecl>(Held);
        Local && !isa<ParmVarDecl>(Local) && !Coroutines.contains(Local))
      for (const LambdaExpr *Lambda : Lambdas)
        Result.Holders[Lambda].push_back(Local);
  // Given to a parameter of a closure's call operator: run in place there when
  // that closure is in place and its body runs that parameter in place.
  auto RunByClosure = [&](const ParmVarDecl *Parameter) {
    const LambdaExpr *Of = Result.OfClass.lookup(
        cast<CXXMethodDecl>(Parameter->getDeclContext())->getParent());
    return Of && Result.InPlace.lookup(Of) &&
           Result.ParameterInPlace.lookup(Parameter);
  };
  CWalk Uses(Context, bPatterns, Function, Way);
  if (!Names.empty() || !Parameters.empty()) {
    Uses.Names = &Names;
    Uses.Parameters = &Parameters;
    Uses.Coroutines = &Coroutines;
    Uses.Containers = &Containers;
    Uses.StoredFrom = &Walk.StoredAt;
    Uses.walk();
  }
  // A closure doesn't make what it calls or captures leave when it is in
  // place or has run to completion before the body goes on.
  auto Stays = [&](const LambdaExpr *Within) {
    return Result.InPlace.lookup(Within) || Result.Awaited.lookup(Within);
  };
  auto NameAccepted = [&](const ValueDecl *Held, const CInPlaceUse &Use) {
    if (!Use.bAccepted || (Use.GivenTo && !RunByClosure(Use.GivenTo)))
      return false;
    if (Coroutines.contains(Held))
      return llvm::all_of(Use.Within, Stays);
    return (!Use.KeptBy ||
            // (One that keeps a copy ends before what the closure refers to,
            // whatever the end of what is named is, 7.5.2.)
            ((holderEndsBefore(Use.KeptBy, Held, Context) ||
              (keptAsCopy(Use.KeptAt, Context) &&
               llvm::all_of(Names.lookup(Held), [&](const LambdaExpr *Each) {
                 return plainCapturesOutlive(Each, Use.KeptBy, Context);
               }))) &&
             holderStaysLocal(Use.KeptBy, Context, EHolds::Kept, Use.KeptAt) &&
             llvm::all_of(Use.Beside, [&](const VarDecl *Each) {
               return holderEndsBefore(Each, Held, Context) &&
                      holderStaysLocal(Each, Context);
             }))) &&
           llvm::all_of(Use.Within, [&](const LambdaExpr *Within) {
             // (In a container: one that ends no later than what is named.)
             if (Stays(Within)) {
               const auto [Holder, Container] = inPlaceHolder(Within, Context);
               return Holder != EInPlaceHolder::Container ||
                      holderEndsBefore(Container, Held, Context);
             }
             // (Kept by a local object that is destroyed no later than what is
             // named: nothing it keeps outlives it.)
             bool bItself = false;
             const VarDecl *Keeper =
                 localKeepingObject(Within, Context, &bItself);
             if (!bItself && Way == EGivenWay::Itself && Keeper)
               return false;
             llvm::SmallVector<const VarDecl *, 2> Copies;
             // (Given into a call's result, which holds it: where that goes is
             // followed, and with it the reference to this one.)
             if (!Keeper &&
                 llvm::any_of(Within->captures(),
                              [&](const LambdaCapture &Each) {
                                return Each.capturesVariable() &&
                                       Each.getCapturedVar() == Held &&
                                       Each.getCaptureKind() == LCK_ByRef;
                              }) &&
                 givenIntoResult(Within, Context))
               return true;
             return Keeper && holderEndsBefore(Keeper, Held, Context) &&
                    holderStaysLocal(Keeper, Context, EHolds::Kept, Within,
                                     &Copies) &&
                    llvm::all_of(Copies, [&](const VarDecl *Each) {
                      return holderEndsBefore(Each, Held, Context);
                    });
           });
  };
  // (What a closure is given lives for that call: a closure written in its
  // body that uses it must be in place itself, nothing less.)
  auto ParameterAccepted = [&](const CInPlaceUse &Use) {
    return Use.bAccepted && (!Use.GivenTo || RunByClosure(Use.GivenTo)) &&
           llvm::all_of(Use.Within, [&](const LambdaExpr *Within) {
             return Result.InPlace.lookup(Within);
           });
  };
  // Each name: called or captured, in this body or in closures that are
  // themselves in place. Assumed in place until a use shows otherwise, so a
  // cycle (a closure calling itself through what holds it, or given itself) is
  // in place when the whole cycle is.
  for (bool bChanged = true; bChanged;) {
    bChanged = false;
    auto Clear = [&](bool &bFact) {
      bChanged = bChanged || bFact;
      bFact = false;
    };
    for (const auto &[Held, Lambdas] : Names) {
      const auto It = Uses.Uses.find(Held);
      if (It == Uses.Uses.end() ||
          llvm::all_of(It->second, [&](const CInPlaceUse &Use) {
            return NameAccepted(Held, Use);
          }))
        continue;
      for (const LambdaExpr *Lambda : Lambdas) {
        Clear(Result.InPlace[Lambda]);
        if (Coroutines.contains(Held))
          Clear(Result.Awaited[Lambda]);
      }
    }
    for (const ParmVarDecl *Parameter : Parameters)
      if (const auto It = Uses.Uses.find(Parameter);
          It != Uses.Uses.end() && !llvm::all_of(It->second, ParameterAccepted))
        Clear(Result.ParameterInPlace[Parameter]);
    for (const auto &[Given, Parameter] : Result.GivenTo)
      if (!RunByClosure(Parameter))
        Clear(Result.InPlace[Given]);
  }
  return Result;
}

/// The in-place analysis of the function \p Outer that has what \p Has
/// tells (the specializations' walk first, then the patterns'), or null.
static const CInPlaceOfFunction *
inPlaceAnalysisWith(const Decl *Outer, ASTContext &Context,
                    llvm::function_ref<bool(const CInPlaceOfFunction &)> Has,
                    EGivenWay Way = EGivenWay::Itself) {
  const unsigned iWay = static_cast<unsigned>(Way);
  // (A lambda of a generic lambda's pattern: the analysis that walks the
  // patterns.)
  for (const bool bPatterns : {false, true}) {
    auto &Analyses = bodyCache<CInPlaceAnalyses>(Context).Of[iWay][bPatterns];
    auto It = Analyses.find(Outer);
    if (It == Analyses.end()) {
      CInPlaceOfFunction Analysis = inPlaceOf(Outer, bPatterns, Way, Context);
      It = bodyCache<CInPlaceAnalyses>(Context)
               .Of[iWay][bPatterns]
               .try_emplace(Outer, std::move(Analysis))
               .first;
    }
    if (Has(It->second))
      return &It->second;
  }
  return nullptr;
}

bool endsAfterItsContainer(const LambdaExpr *Lambda, ASTContext &Context) {
  const auto [Holder, Container] = inPlaceHolder(Lambda, Context);
  return Holder == EInPlaceHolder::Container &&
         !capturesOutlive(Lambda, Container, Context);
}

/// The one of the function \p Lambda is written in that has it.
static const CInPlaceOfFunction *
inPlaceAnalysisOf(const LambdaExpr *Lambda, const Decl *Outer,
                  ASTContext &Context, EGivenWay Way = EGivenWay::Itself) {
  return inPlaceAnalysisWith(
      Outer, Context,
      [&](const CInPlaceOfFunction &Each) {
        return Each.InPlace.contains(Lambda);
      },
      Way);
}

bool pointsToFunctionObject(QualType Type) {
  return Type->isPointerType() && Type->getPointeeType()->isRecordType();
}

/// Of the closure class \p Closure, made in the body that gives it: the first
/// parameter that can hold a callable and that the closure's body doesn't only
/// run in place (CInPlaceOfFunction::ParameterInPlace); its call operator where
/// that can't be told or is a coroutine, whose body goes on after the call has
/// returned. Null when it runs every one so.
static const NamedDecl *closureKeepsItsArgument(const CXXRecordDecl *Closure,
                                                ASTContext &Context) {
  const CXXMethodDecl *Written = Closure->getLambdaCallOperator();
  if (!Written)
    return Closure;
  llvm::SmallVector<const CXXMethodDecl *, 4> Operators;
  if (const FunctionTemplateDecl *Generic =
          Written->getDescribedFunctionTemplate()) {
    // (One no call instantiated has no code that runs.)
    for (const FunctionDecl *Each : snapshotOf(Generic->specializations()))
      if (Each->getBody())
        Operators.push_back(cast<CXXMethodDecl>(Each));
  } else
    Operators.push_back(Written);
  const Decl *Outer = outermostBody(Closure);
  const CInPlaceOfFunction *Analysis =
      Outer ? inPlaceAnalysisWith(Outer, Context,
                                  [&](const CInPlaceOfFunction &Each) {
                                    return Each.OfClass.contains(Closure);
                                  })
            : nullptr;
  for (const CXXMethodDecl *Operator : Operators)
    for (unsigned i = Operator->isExplicitObjectMemberFunction() ? 1 : 0;
         i < Operator->getNumParams(); ++i) {
      const ParmVarDecl *Parameter = Operator->getParamDecl(i);
      if (!holdsCallableAnywhere(Parameter->getType().getNonReferenceType(),
                                 Context))
        continue;
      if (!Analysis || isa_and_nonnull<CoroutineBodyStmt>(Operator->getBody()))
        return Operator;
      if (!Analysis->ParameterInPlace.lookup(Parameter))
        return Parameter;
    }
  return nullptr;
}

/// Of the function \p Function, given to be run with a callable: the first
/// parameter that can hold one and isn't declared to run it
/// in place; null when each is.
static const NamedDecl *functionKeepsItsArgument(const FunctionDecl *Function,
                                                 ASTContext &Context) {
  for (unsigned i = 0; i < Function->getNumParams(); ++i) {
    const ParmVarDecl *Parameter = Function->getParamDecl(i);
    const QualType Type = Parameter->getType().getNonReferenceType();
    if (!runsInPlaceParameter(Function, i) &&
        (Type->isDependentType() || holdsCallableAnywhere(Type, Context)))
      return Parameter;
  }
  return Function->isVariadic() ? Function : nullptr;
}

CGivenRunner givenFunctionRunsItsArgument(const Expr *Given,
                                          ASTContext &Context) {
  // Through what only makes or keeps the callable: a function object made of
  // it, its address.
  for (int Depth = 0; Depth < 8; ++Depth) {
    Given = withoutForwarding(Given);
    if (const auto *Construct = dyn_cast<CXXConstructExpr>(Given);
        Construct && Construct->getNumArgs() >= 1 &&
        llvm::all_of(
            llvm::drop_begin(Construct->arguments()),
            [](const Expr *Each) { return isa<CXXDefaultArgExpr>(Each); })) {
      Given = Construct->getArg(0);
      continue;
    }
    if (const auto *Address = dyn_cast<UnaryOperator>(Given);
        Address && (Address->getOpcode() == UO_AddrOf ||
                    Address->getOpcode() == UO_Deref)) {
      Given = Address->getSubExpr();
      continue;
    }
    if (const auto *Default = dyn_cast<CXXDefaultArgExpr>(Given)) {
      Given = Default->getExpr();
      continue;
    }
    // (A lambda converted to a pointer to a function.)
    if (const auto *Conversion = dyn_cast<CXXMemberCallExpr>(Given);
        Conversion &&
        isa_and_nonnull<CXXConversionDecl>(Conversion->getMethodDecl()) &&
        Conversion->getMethodDecl()->getParent()->isLambda()) {
      Given = Conversion->getImplicitObjectArgument();
      continue;
    }
    break;
  }
  if (Given->isNullPointerConstant(Context, Expr::NPC_ValueDependentIsNotNull))
    return {true, nullptr};
  if (runsItsArgumentParameter(Given))
    return {true, nullptr};
  if (const auto *Lambda = dyn_cast<LambdaExpr>(Given)) {
    const NamedDecl *Keeps =
        closureKeepsItsArgument(Lambda->getLambdaClass(), Context);
    return {!Keeps, Keeps};
  }
  const auto *Name = dyn_cast<DeclRefExpr>(Given);
  if (const auto *Function =
          Name ? dyn_cast<FunctionDecl>(Name->getDecl()) : nullptr) {
    const NamedDecl *Keeps = functionKeepsItsArgument(Function, Context);
    return {!Keeps, Keeps};
  }
  // A callable whose type or declaration says it: a closure held by a local
  // variable of the body, a pointer to a function declared with its parameters
  // (D28), an object of a class whose call operators are declared so. A
  // parameter says it only by its own declaration (above).
  const QualType Type = Given->getType();
  const CXXRecordDecl *Class = Type->getAsCXXRecordDecl();
  const auto *Variable = Name ? dyn_cast<VarDecl>(Name->getDecl()) : nullptr;
  if (Class && Class->isLambda()) {
    if (!Variable || !Variable->isLocalVarDecl())
      return {false, Variable};
    const NamedDecl *Keeps = closureKeepsItsArgument(Class, Context);
    return {!Keeps, Keeps};
  }
  if (Type->isFunctionPointerType()) {
    const auto *Member = dyn_cast<MemberExpr>(Given);
    const ValueDecl *Declared = Name     ? Name->getDecl()
                                : Member ? Member->getMemberDecl()
                                         : nullptr;
    const llvm::ArrayRef<const ParmVarDecl *> Written =
        declaredPointerParameters(Declared);
    const auto *Prototype = Type->getPointeeType()->getAs<FunctionProtoType>();
    if (!Prototype)
      return {false, Declared};
    for (unsigned i = 0; i < Prototype->getNumParams(); ++i)
      if (holdsCallableAnywhere(
              Prototype->getParamType(i).getNonReferenceType(), Context) &&
          !(i < Written.size() &&
            llvm::any_of(
                Written[i]->specific_attrs<AnnotateAttr>(),
                [](const AnnotateAttr *Attribute) {
                  return Attribute->getAnnotation() ==
                         AnnotationRunsGivenFunctionInPlace;
                })))
        return {false, Declared};
    return {true, nullptr};
  }
  if (Class && Class->hasDefinition()) {
    llvm::SmallVector<const NamedDecl *, 4> Found;
    lookupMember(Class, Context.DeclarationNames.getCXXOperatorName(OO_Call),
                 /*NonStatic=*/false, Found);
    for (const NamedDecl *Each : Found) {
      const FunctionDecl *Operator = Each->getAsFunction();
      if (!Operator)
        return {false, Each};
      if (const NamedDecl *Keeps = functionKeepsItsArgument(Operator, Context))
        return {false, Keeps};
    }
    return {!Found.empty(), Class};
  }
  return {false, Variable};
}

/// Collects into \p Kept each use of the container of callables \p Container
/// (or of a local made from one of its elements) in \p Body that keeps what it
/// holds, or can (heldFunctionUse).
static void heldFunctionsKept(const VarDecl *Container, const Stmt *Body,
                              ASTContext &Context,
                              llvm::DenseSet<const VarDecl *> &Seen,
                              llvm::SmallVectorImpl<const Expr *> &Kept) {
  if (!Seen.insert(Container).second)
    return;
  struct CUses : TCVisitOnce<CUses> {
    const VarDecl *Container;
    ASTContext *Context;
    llvm::DenseSet<const VarDecl *> *Seen;
    llvm::SmallVectorImpl<const Expr *> *Kept;
    const Stmt *Body;
    llvm::SmallVector<const LambdaExpr *, 4> Enclosing;
    bool shouldVisitImplicitCode() const { return true; }
    bool TraverseLambdaExpr(LambdaExpr *E) {
      // (The capture itself is no use: the uses in the closure's body are, and
      // the closure must be in place.)
      Enclosing.push_back(E);
      const bool bGoOn = TCVisitOnce<CUses>::TraverseLambdaExpr(E);
      Enclosing.pop_back();
      return bGoOn;
    }
    bool VisitDeclRefExpr(DeclRefExpr *E) {
      const ValueDecl *Named = E->getDecl();
      // (A structured binding is a name of an element of its variable.)
      if (const auto *Binding = dyn_cast<BindingDecl>(Named))
        Named = Binding->getDecomposedDecl();
      if (Named != Container)
        return true;
      const auto Parents = parentsOf(*Context, *E);
      const auto *Closure =
          Parents.size() == 1 ? Parents[0].get<LambdaExpr>() : nullptr;
      const bool bInPlace =
          llvm::all_of(Enclosing, [&](const LambdaExpr *Each) {
            return Each->getLambdaClass()->Encloses(
                       Container->getDeclContext()) ||
                   calledOnlyInPlace(Each, *Context) ||
                   awaitedWhereCalled(Each, *Context);
          });
      if (Closure && bInPlace)
        return true;
      const CHeldFunctionUse Use =
          Closure ? CHeldFunctionUse() : heldFunctionUse(E, *Context);
      if (!bInPlace || !Use.bAccepted)
        Kept->push_back(E);
      else if (Use.Local)
        heldFunctionsKept(Use.Local, Body, *Context, *Seen, *Kept);
      return true;
    }
  } Uses;
  Uses.Container = Container;
  Uses.Context = &Context;
  Uses.Seen = &Seen;
  Uses.Kept = &Kept;
  Uses.Body = Body;
  Uses.TraverseStmt(const_cast<Stmt *>(Body));
}

llvm::SmallVector<const Expr *, 2>
heldFunctionsKeptBy(const ParmVarDecl *Parameter, const FunctionDecl *Function,
                    ASTContext &Context) {
  llvm::SmallVector<const Expr *, 2> Kept;
  llvm::DenseSet<const VarDecl *> Seen;
  if (Function->getBody()) {
    TraversalKindScope AsIs(Context, TK_AsIs);
    heldFunctionsKept(Parameter, Function->getBody(), Context, Seen, Kept);
  }
  return Kept;
}

bool calledOnlyInPlace(const LambdaExpr *Lambda, ASTContext &Context,
                       EGivenWay Way) {
  if (!Lambda)
    return false;
  // Called where it is written, given to a parameter that runs it in place,
  // or kept in a local; and every name of what holds it (that local, its
  // explicit object parameter) the object of a call of its call operator or
  // captured (not by an init capture), in the body that names it or in the
  // body of a closure written there that is itself in place.
  const Decl *Outer = outermostBody(Lambda->getLambdaClass());
  if (!Outer) {
    const auto [Holder, Local] = inPlaceHolder(Lambda, Context);
    return Holder == EInPlaceHolder::Called ||
           Holder == EInPlaceHolder::GivenInPlace;
  }
  const CInPlaceOfFunction *Analysis =
      inPlaceAnalysisOf(Lambda, Outer, Context, Way);
  return Analysis && Analysis->InPlace.lookup(Lambda);
}

bool awaitedWhereCalled(const LambdaExpr *Lambda, ASTContext &Context) {
  if (!Lambda)
    return false;
  // Decided with the closures in place, in the one fixpoint: called or given
  // where the result is awaited, or a coroutine closure whose every name is.
  const Decl *Outer = outermostBody(Lambda->getLambdaClass());
  if (!Outer)
    return awaitedWhereMade(Lambda, Context).first;
  const CInPlaceOfFunction *Analysis =
      inPlaceAnalysisOf(Lambda, Outer, Context);
  return Analysis && Analysis->Awaited.lookup(Lambda);
}

/// The local variable \p Made initializes, through what only makes or keeps
/// its object (a temporary, a conversion into the variable's type), or is
/// assigned to (assignedHolder); null when it is anything else.
static const VarDecl *initializedLocal(const Expr *Made, ASTContext &Context) {
  TraversalKindScope AsIs(Context, TK_AsIs);
  const Expr *Given = Made;
  for (int Depth = 0; Given && Depth < 8; ++Depth) {
    const auto Parents = parentsOf(Context, *Given);
    if (Parents.size() != 1)
      return nullptr;
    if (const auto *Local = Parents[0].get<VarDecl>())
      return Local->hasLocalStorage() ? Local : nullptr;
    const auto *Above = Parents[0].get<Expr>();
    if (isa_and_nonnull<CXXOperatorCallExpr>(Above))
      return assignedHolder(Given, Context);
    if (!Above || !isa<MaterializeTemporaryExpr, CXXBindTemporaryExpr,
                       ImplicitCastExpr, ParenExpr, ExprWithCleanups,
                       CXXConstructExpr, CXXFunctionalCastExpr>(Above))
      return nullptr;
    Given = Above;
  }
  return nullptr;
}

bool resultHeldByLocal(const LambdaExpr *Lambda, ASTContext &Context) {
  const CallExpr *Call = resultGivenInto(Lambda, Context);
  return Call && initializedLocal(Call, Context);
}

llvm::SmallVector<const VarDecl *, 2> closureHolders(const LambdaExpr *Lambda,
                                                     ASTContext &Context) {
  llvm::SmallVector<const VarDecl *, 2> Holders;
  if (!Lambda)
    return Holders;
  auto Add = [&](const VarDecl *Local) {
    if (Local && !llvm::is_contained(Holders, Local))
      Holders.push_back(Local);
  };
  Add(initializedLocal(Lambda, Context));
  if (const Decl *Outer = outermostBody(Lambda->getLambdaClass()))
    if (const CInPlaceOfFunction *Analysis =
            inPlaceAnalysisOf(Lambda, Outer, Context))
      if (const auto Found = Analysis->Holders.find(Lambda);
          Found != Analysis->Holders.end())
        for (const VarDecl *Local : Found->second)
          Add(Local);
  Add(localKeepingObject(Lambda, Context));
  if (const CallExpr *Call = resultGivenInto(Lambda, Context))
    Add(initializedLocal(Call, Context));
  // (The analysis keeps the names by their addresses.)
  declaredFirst(Holders, Context);
  return Holders;
}

/// Whether the body of \p Operator, a call operator with an explicit object
/// parameter, names that parameter.
static bool namesExplicitObjectParameter(const CXXMethodDecl *Operator) {
  struct CNames : TCVisitOnce<CNames> {
    const ValueDecl *Object = nullptr;
    bool bFound = false;
    bool shouldVisitImplicitCode() const { return true; }
    bool VisitDeclRefExpr(DeclRefExpr *E) {
      bFound = bFound || E->getDecl() == Object;
      return !bFound;
    }
  } Names;
  if (Operator->getNumParams() == 0 || !Operator->getBody())
    return true;
  Names.Object = Operator->getParamDecl(0);
  Names.TraverseStmt(Operator->getBody());
  return Names.bFound;
}

const CXXMethodDecl *inPlaceOperator(const LambdaExpr *Lambda,
                                     ASTContext &Context) {
  if (!Lambda)
    return nullptr;
  // The call operator as written: of a generic lambda the template's
  // pattern, whose specializations are what a call names.
  const CXXMethodDecl *Pattern = Lambda->getCallOperator();
  const FunctionTemplateDecl *Generic = Lambda->getDependentCallOperator();
  if (!Pattern)
    return nullptr;
  const bool bExplicitObject = Pattern->isExplicitObjectMemberFunction();
  // The operator a call names: the call operator, or a specialization of the
  // generic one.
  auto Operator = [&](const Decl *Callee) -> const CXXMethodDecl * {
    const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
    if (!Method)
      return nullptr;
    if (Method == Pattern && !Generic)
      return Method;
    if (Generic && Method->getPrimaryTemplate() == Generic)
      return Method;
    return nullptr;
  };
  // Up through the temporary and the casts to the call of its operator, as
  // the AST has them, implicit nodes included, whatever the check's
  // traversal is. A node with several parents (a default member
  // initializer's lambda, in the initializer and in a use's rewritten copy)
  // is called in place when it is by every one, each naming the same
  // operator, so that every use of the initializer decides alike (O1).
  const CXXMethodDecl *Named = nullptr;
  auto Names = [&](const CXXMethodDecl *Called) {
    if (!Called || (Named && Named != Called))
      return false;
    Named = Called;
    return true;
  };
  TraversalKindScope AsIs(Context, TK_AsIs);
  std::function<bool(const DynTypedNode &, const Expr *)> Up =
      [&](const DynTypedNode &Node, const Expr *Object) {
        const auto Parents = parentsOf(Context, Node);
        if (Parents.empty())
          return false;
        for (const DynTypedNode &Each : Parents) {
          const auto *Parent = Each.get<Expr>();
          if (!Parent)
            return false;
          if (isa<MaterializeTemporaryExpr, CXXBindTemporaryExpr,
                  ImplicitCastExpr, ParenExpr>(Parent)) {
            if (!Up(Each, Parent))
              return false;
            continue;
          }
          if (const auto *Call = dyn_cast<CXXOperatorCallExpr>(Parent)) {
            if (!(Call->getOperator() == OO_Call && Call->getNumArgs() > 0 &&
                  Call->getArg(0) == Object &&
                  Names(Operator(Call->getDirectCallee()))))
              return false;
            continue;
          }
          if (const auto *Member = dyn_cast<MemberExpr>(Parent)) {
            if (Member->getBase() != Object || bExplicitObject ||
                !Names(Operator(Member->getMemberDecl())))
              return false;
            const auto Calls = parentsOf(Context, *Member);
            if (Calls.empty() ||
                !llvm::all_of(Calls, [](const DynTypedNode &Call) {
                  return Call.get<CXXMemberCallExpr>() != nullptr;
                }))
              return false;
            continue;
          }
          // (`[](this auto &&) { ... }.operator()()`: a plain call given the
          // object first.)
          if (const auto *Call = dyn_cast<CallExpr>(Parent);
              Call && bExplicitObject) {
            if (!(Call->getNumArgs() > 0 && Call->getArg(0) == Object &&
                  Names(Operator(Call->getDirectCallee()))))
              return false;
            continue;
          }
          return false;
        }
        return true;
      };
  if (!Up(DynTypedNode::create(*Lambda), Lambda) || !Named)
    return nullptr;
  // Not one whose body names its explicit object parameter: it can call the
  // closure again through it, a call no splice of the body stands for.
  if (bExplicitObject && namesExplicitObjectParameter(Named))
    return nullptr;
  // Not a coroutine, which can outlive the call that starts it; not a
  // specialization clang didn't define.
  if (!Named->doesThisDeclarationHaveABody() ||
      isa_and_nonnull<CoroutineBodyStmt>(Named->getBody()) ||
      isa_and_nonnull<CoroutineBodyStmt>(Pattern->getBody()))
    return nullptr;
  return Named;
}

const CXXMethodDecl *inlinedOperator(const LambdaExpr *Lambda,
                                     ASTContext &Context) {
  const CXXMethodDecl *Operator = inPlaceOperator(Lambda, Context);
  if (!Operator)
    return nullptr;
  // A lambda whose call operator, result or a parameter carries one of this
  // work's annotations is a root of its own, and a call of it is bound by
  // its declaration (SOLVER.md §9): its body is verified as
  // a function's.
  auto Annotated = [](const Decl *Declared) {
    return llvm::any_of(Declared->specific_attrs<AnnotateAttr>(),
                        [](const AnnotateAttr *Annotation) {
                          return Annotation->getAnnotation().starts_with(
                              "malterlib-");
                        });
  };
  const CXXMethodDecl *Pattern = Lambda->getCallOperator();
  if (Annotated(Pattern) ||
      llvm::any_of(Pattern->parameters(), [&](const ParmVarDecl *Parameter) {
        return Annotated(Parameter);
      }))
    return nullptr;
  return Operator;
}

const Stmt *writtenBody(const FunctionDecl *Operator) {
  const Stmt *Body = Operator->getBody();
  if (const auto *Coroutine = dyn_cast_or_null<CoroutineBodyStmt>(Body))
    return Coroutine->getBody();
  return Body;
}

bool evaluatedCalls(const FunctionDecl *Function, const Stmt *Initializer,
                    ASTContext &Context, llvm::DenseSet<const CallExpr *> &Out,
                    const Decl *Owner) {
  // (A body with an `@finally` has no graph of clang's own: graphOf.)
  Stmt *Body =
      const_cast<Stmt *>(Function ? writtenBody(Function) : Initializer);
  const std::unique_ptr<CFG> Graph =
      Body ? CFG::buildCFG(Function ? Function : Owner, Body, &Context,
                           graphOptions(true))
           : nullptr;
  if (!Graph)
    return false;
  if (const auto *Constructor = dyn_cast_or_null<CXXConstructorDecl>(Function))
    for (const CXXCtorInitializer *Each : Constructor->inits())
      if (Each->isWritten())
        evaluatedCalls(nullptr, Each->getInit(), Context, Out);
  llvm::SmallVector<const CFGBlock *, 16> Work{&Graph->getEntry()};
  llvm::BitVector Reached(Graph->getNumBlockIDs());
  Reached.set(Graph->getEntry().getBlockID());
  while (!Work.empty()) {
    const CFGBlock *Block = Work.pop_back_val();
    for (const CFGElement &Element : *Block)
      if (const std::optional<CFGStmt> Evaluated = Element.getAs<CFGStmt>())
        if (const auto *Call = dyn_cast<CallExpr>(Evaluated->getStmt()))
          Out.insert(Call);
    for (const CFGBlock::AdjacentBlock &Next : Block->succs())
      if (const CFGBlock *To = Next.getReachableBlock();
          To && !Reached.test(To->getBlockID())) {
        Reached.set(To->getBlockID());
        Work.push_back(To);
      }
  }
  return true;
}

bool isCalledInPlace(const LambdaExpr *Lambda, ASTContext &Context) {
  return Lambda && (inlinedOperator(Lambda, Context) ||
                    splicedWhereCalled(Lambda->getLambdaClass(), Context));
}

llvm::SmallVector<const CXXMethodDecl *, 1>
operatorsCalledInPlace(const LambdaExpr *Lambda, ASTContext &Context) {
  llvm::SmallVector<const CXXMethodDecl *, 1> Operators;
  if (const CXXMethodDecl *Operator = inlinedOperator(Lambda, Context))
    Operators.push_back(Operator);
  else if (splicedWhereCalled(Lambda->getLambdaClass(), Context))
    return operatorsRun(Lambda,
                        closureCalls(Lambda->getLambdaClass(), Context));
  return Operators;
}

// The builtins builtinClassOf calls with a known meaning that give their
// argument (LOWERING.md §9's builtin list).
bool builtinGivesItsArgument(const FunctionDecl *Callee) {
  switch (Callee ? Callee->getBuiltinID() : 0) {
  case Builtin::BI__builtin_launder:
  case Builtin::BI__builtin_assume_aligned:
    return true;
  default:
    return false;
  }
}

bool destructorIsNoexcept(const CXXRecordDecl *Class) {
  return implicitNoexcept(Class);
}

std::unique_ptr<CFunctionIR> lowerRoot(const CRoot &Root, ASTContext &Context,
                                       CLoweringStats &Stats,
                                       CNeedQuestion *Need) {
  ++Stats.Roots;
  // Outside the supported subset: refused, with its reason and where
  // (LOWERING.md §0).
  if (const CRefusal Refusal = refusalOf(Root, Context, Stats.Exclusions);
      Refusal.Reason) {
    ++Stats.Refused[Refusal.Reason];
    if (!Stats.bAnnotated)
      Stats.bAnnotated = declaresAnnotated(
          Context, [](const Decl *) { return true; }, nullptr);
    if (Refusal.bWouldWarn || *Stats.bAnnotated)
      ++Stats.RefusedWouldWarn[Refusal.Reason];
    Stats.RefusedAt.push_back({Refusal.At, Refusal.AtUse, Refusal.Reason});
    return nullptr;
  }
  auto IR = std::make_unique<CFunctionIR>();
  IR->Kind = Root.Kind;
  IR->bLentByDeclaration = Stats.bLentByDeclaration;
  // What the debug accounting records is of the IR returned: the first
  // lowering's is kept aside until it is known to be that one.
  CExclusions *const Exclusions = Stats.Exclusions;
  std::optional<CExclusions> FirstExclusions;
  if (Exclusions) {
    FirstExclusions.emplace();
    FirstExclusions->bList = Exclusions->bList;
    Stats.Exclusions = &*FirstExclusions;
  }
  CLowering Lowering(Root, Context, *IR, Stats);
  Lowering.Need = Need;
  bool bBuilt = Lowering.run();
  Stats.Exclusions = Exclusions;
  // A coroutine with resume registrations: lowered again with where their
  // callbacks run, decided on the first IR (CONTRACTS.md §1.C.5), with what
  // the first was given (the facts of the members that never change, which
  // run() marks on the IR, and the accounting); its counts are the first's.
  if (bBuilt && Lowering.hasRegistrations()) {
    auto Again = std::make_unique<CFunctionIR>();
    Again->Kind = Root.Kind;
    Again->bLentByDeclaration = Stats.bLentByDeclaration;
    CLoweringStats Unused;
    Unused.ConstFacts = Stats.ConstFacts;
    Unused.bFixedFacts = Stats.bFixedFacts;
    Unused.bLentByDeclaration = Stats.bLentByDeclaration;
    Unused.bCollectionFacts = Stats.bCollectionFacts;
    Unused.Exclusions = Exclusions;
    CLowering Second(Root, Context, *Again, Unused, &Lowering.Decisions);
    Second.Need = Need;
    bBuilt = Second.run();
    IR = std::move(Again);
  } else if (FirstExclusions)
    Exclusions->merge(*FirstExclusions);
  if (!bBuilt) {
    ++Stats.Failed;
    const SourceLocation At = IR->Owner ? Context.getSourceManager().getExpansionLoc(
                                              IR->Owner->getLocation())
                                        : SourceLocation();
    Stats.FailedAt.push_back(At);
    // A root that isn't lowered is refused like one outside the subset, with
    // its reason, where its function is named (CONTRACTS.md §5.14, §2.5.0
    // after the seventh audit): never skipped without a word.
    const char *Reason = "code clang can't build a control-flow graph for";
    ++Stats.Refused[Reason];
    if (!Stats.bAnnotated)
      Stats.bAnnotated = declaresAnnotated(
          Context, [](const Decl *) { return true; }, nullptr);
    if (*Stats.bAnnotated)
      ++Stats.RefusedWouldWarn[Reason];
    Stats.RefusedAt.push_back({At, SourceLocation(), Reason});
    return nullptr;
  }
  return IR;
}

} // namespace clang::tidy::malterlib::flow
