//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "FlowRules.h"
#include "ASTSnapshot.h"
#include "ActorAnnotations.h"
#include "AnnotationVerifier.h"
#include "CheckedAccess.h"
#include "CoroutineUtils.h"
#include "FlowLowering.h"
#include "ListEffects.h"
#include "MalterlibOptions.h"
#include "NamingUtils.h"
#include "StackSegments.h"
#include "StorageModel.h"
#include "TypeSummary.h"
#include "clang/AST/ASTLambda.h"
#include "clang/AST/DeclCXX.h"
#include "clang/Basic/Builtins.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/ScopeExit.h"
#include "llvm/Support/SaveAndRestore.h"
#include <algorithm>
#include <map>

namespace clang::tidy::malterlib::flow {

llvm::ArrayRef<CRow> staticStorageRows() {
  // CONTRACTS.md §2.5: (1) source, (2) sink at every site of §2.0.2, (3)
  // call, (4) leaving.
  static const CRow Rows[] = {
      {EAnnotation::StaticStorage, ECell::Source, ESite::Load},
      {EAnnotation::StaticStorage, ECell::Source, ESite::CallResult},
      {EAnnotation::StaticStorage, ECell::Source, ESite::AwaitResult},
      {EAnnotation::StaticStorage, ECell::Sink, ESite::Store},
      {EAnnotation::StaticStorage, ECell::Sink, ESite::Argument},
      {EAnnotation::StaticStorage, ECell::Sink, ESite::Return},
      {EAnnotation::StaticStorage, ECell::Sink, ESite::Coreturn},
      {EAnnotation::StaticStorage, ECell::Sink, ESite::BoundArgument},
      {EAnnotation::StaticStorage, ECell::Call, ESite::CallParameter},
      {EAnnotation::StaticStorage, ECell::Leaving, ESite::MutableViewEscapes},
      {EAnnotation::StaticStorage, ECell::Leaving, ESite::PointerFormation},
  };
  return Rows;
}

llvm::ArrayRef<CRow> actorEntriesOfRows() {
  // CONTRACTS.md §2.3: (1) sources, judged as value forms by the proof (the
  // solver makes nothing of them), (2) sinks at every site of §2.0.2 and of
  // the collections, (3) call, (4) leaving.
  constexpr EAnnotation A = EAnnotation::ActorEntriesOf;
  constexpr ESynthetic G = ESynthetic::Static;
  constexpr EProof P = EProof::EntryOf;
  static const CRow Rows[] = {
      {A, ECell::Source, ESite::Load, G, P},
      {A, ECell::Source, ESite::CallResult, G, P},
      {A, ECell::Source, ESite::CollectionElement, G, P},
      {A, ECell::Source, ESite::MemberElement, G, P},
      {A, ECell::Sink, ESite::Store, G, P},
      {A, ECell::Sink, ESite::Argument, G, P},
      {A, ECell::Sink, ESite::Return, G, P},
      {A, ECell::Sink, ESite::BoundArgument, G, P},
      {A, ECell::Sink, ESite::CollectionConstruct, G, P},
      {A, ECell::Sink, ESite::CollectionAssign, G, P},
      {A, ECell::Sink, ESite::CollectionCall, G, P},
      {A, ECell::Sink, ESite::SlotResult, G, P},
      {A, ECell::Call, ESite::CallParameter, G, P},
      {A, ECell::Leaving, ESite::MutableViewEscapes, G, P},
      {A, ECell::Leaving, ESite::PointerFormation, G, P},
  };
  return Rows;
}

llvm::ArrayRef<CRow> threadLocalRows() {
  // CONTRACTS.md §2.8: (1) a call gives the data of its thread, judged as a
  // value form by the proof (the solver makes nothing of it), (2) each
  // `return`, (3) as (1); (4) n/a.
  constexpr ESynthetic G = ESynthetic::Static;
  constexpr EProof P = EProof::ThreadLocal;
  static const CRow Rows[] = {
      {EAnnotation::ReturnsThreadLocal, ECell::Source, ESite::CallResult, G, P},
      {EAnnotation::ReturnsThreadLocal, ECell::Sink, ESite::Return, G, P},
      {EAnnotation::ReturnsGivenThreadLocal, ECell::Source, ESite::CallResult,
       G, P},
      {EAnnotation::ReturnsGivenThreadLocal, ECell::Sink, ESite::Return, G, P},
      {EAnnotation::ReturnsThreadLocal, ECell::Leaving, ESite::FunctionLeaves,
       G, P},
      {EAnnotation::ReturnsGivenThreadLocal, ECell::Leaving,
       ESite::FunctionLeaves, G, P},
  };
  return Rows;
}

llvm::ArrayRef<CRow> returnsPartRows() {
  // CONTRACTS.md §2.9: (2) each `return` of the function's own body; (1),
  // (3) and (4) are n/a for the verification.
  static const CRow Rows[] = {
      {EAnnotation::ReturnsPart, ECell::Sink, ESite::Return,
       ESynthetic::Static, EProof::Part},
  };
  return Rows;
}

llvm::ArrayRef<CRow> notGivenBackRows() {
  // (2) each `return` of the function's own body, and each write in it
  // where the caller can read what is written after the call, for each
  // parameter declared so; (1), (3) and (4) are n/a for the verification.
  static const CRow Rows[] = {
      {EAnnotation::NotGivenBack, ECell::Sink, ESite::Return,
       ESynthetic::Static, EProof::NotGivenBack},
      {EAnnotation::NotGivenBack, ECell::Sink, ESite::Kept,
       ESynthetic::Static, EProof::NotGivenBack},
  };
  return Rows;
}

llvm::ArrayRef<CRow> keepsGivenFunctionRows() {
  // CONTRACTS.md §2.6: (1) the kept parameter's value carries Kept(f) in the
  // annotated body (a coroutine's taken by value); (2) it may only be given
  // to what vouches (C1) or called and awaited in one full expression (C2);
  // (4) every other flow is reported at the use. (3), the credit, is the
  // crediting checks'.
  constexpr EAnnotation A = EAnnotation::KeepsGivenFunction;
  constexpr ESynthetic G = ESynthetic::Static;
  constexpr EProof P = EProof::KeepsGivenFunction;
  static const CRow Rows[] = {
      {A, ECell::Source, ESite::KeptParameter, G, P},
      {A, ECell::Sink, ESite::Vouched, G, P},
      {A, ECell::Sink, ESite::AwaitedCall, G, P},
      {A, ECell::Leaving, ESite::LetGo, G, P},
  };
  return Rows;
}

llvm::ArrayRef<CRow> runsInPlaceRows() {
  // (1) the parameter's value carries Kept(f) in the annotated body; (2) it may
  // only be called or given to a parameter declared the same; (4) every other
  // flow is reported at the use.
  constexpr EAnnotation A = EAnnotation::RunsGivenFunctionInPlace;
  constexpr ESynthetic G = ESynthetic::Static;
  constexpr EProof P = EProof::RunsGivenFunctionInPlace;
  static const CRow Rows[] = {
      {A, ECell::Source, ESite::KeptParameter, G, P},
      {A, ECell::Sink, ESite::InPlaceCall, G, P},
      {A, ECell::Leaving, ESite::LetGo, G, P},
  };
  return Rows;
}

llvm::ArrayRef<CRow> fixedMemberRows() {
  // CONTRACTS.md §2.1, §2.2: (2) a change of the member, or of a part of it
  // by containment, outside the constructors and the destructor of its class
  // acting on `This`; a holder operation; (4) a non-const view that leaves.
  // (1) and (3), the credit, are the crediting check's.
  constexpr ESynthetic G = ESynthetic::Static;
  constexpr EProof P = EProof::NeverChanges;
  static const CRow Rows[] = {
      {EAnnotation::SetInConstructor, ECell::Sink, ESite::Changed, G, P},
      {EAnnotation::SetInConstructor, ECell::Sink, ESite::HolderChanged, G, P},
      {EAnnotation::SetInConstructor, ECell::Leaving, ESite::FixedViewLeaves, G,
       P},
      {EAnnotation::ConstMember, ECell::Sink, ESite::Changed, G, P},
      {EAnnotation::ConstMember, ECell::Leaving, ESite::FixedViewLeaves, G, P},
  };
  return Rows;
}

llvm::ArrayRef<CRow> keptArgumentRows() {
  static const CRow Rows[] = {
      {EAnnotation::KeepsArgument, ECell::Leaving, ESite::ConstParameterKept,
       ESynthetic::Static, EProof::StaticOrNull},
  };
  return Rows;
}

llvm::ArrayRef<CRow> entryClearedRows() {
  // (2) each removal from the member it names; its stores and loads are the
  // entries rows' (verifiedEntriesOf).
  static const CRow Rows[] = {
      {EAnnotation::ActorEntryCleared, ECell::Sink, ESite::Removal,
       ESynthetic::Static, EProof::Cleared},
  };
  return Rows;
}

llvm::ArrayRef<CRow> actorEntriesRows() {
  // (2) each removal from the member, by the sinks of EntriesLost; (4) each
  // changeable view of it that leaves what the solver follows.
  static const CRow Rows[] = {
      {EAnnotation::ActorEntries, ECell::Sink, ESite::EntriesLost,
       ESynthetic::Static, EProof::Phases},
      {EAnnotation::ActorEntries, ECell::Leaving, ESite::EntriesHandedOut,
       ESynthetic::Static, EProof::Phases},
  };
  return Rows;
}

llvm::StringRef annotationName(EAnnotation Annotation) {
  switch (Annotation) {
  case EAnnotation::StaticStorage:
    return "DMibStaticStorage";
  case EAnnotation::ActorEntriesOf:
    return "DMibActorEntriesOf";
  case EAnnotation::ReturnsThreadLocal:
    return "DMibReturnsThreadLocal";
  case EAnnotation::ReturnsGivenThreadLocal:
    return "DMibReturnsGivenThreadLocal";
  case EAnnotation::ReturnsPart:
    return "DMibReturnsPart";
  case EAnnotation::NotGivenBack:
    return "DMibNotGivenBack";
  case EAnnotation::KeepsGivenFunction:
    return "DMibKeepsGivenFunction";
  case EAnnotation::RunsGivenFunctionInPlace:
    return "DMibRunsGivenFunctionInPlace";
  case EAnnotation::SetInConstructor:
    return "DMibSetInConstructor";
  case EAnnotation::ConstMember:
    return "const";
  // Provisional (the owner's to confirm); the one place the name is
  // spelled in this module's code.
  case EAnnotation::ActorEntryCleared:
    return "DMibActorEntryCleared";
  case EAnnotation::ActorEntries:
    return "DMibActorEntries";
  case EAnnotation::KeepsArgument:
    return "DMibKeepsArgument";
  }
  return "";
}

llvm::ArrayRef<EAnnotation> ruleAnnotations(EAnnotation Annotation) {
  static const EAnnotation Static[] = {EAnnotation::StaticStorage};
  static const EAnnotation Entries[] = {EAnnotation::ActorEntriesOf};
  static const EAnnotation ThreadLocal[] = {
      EAnnotation::ReturnsThreadLocal, EAnnotation::ReturnsGivenThreadLocal};
  static const EAnnotation Part[] = {EAnnotation::ReturnsPart};
  static const EAnnotation NotGivenBack[] = {EAnnotation::NotGivenBack};
  static const EAnnotation Keeps[] = {EAnnotation::KeepsGivenFunction};
  static const EAnnotation InPlace[] = {EAnnotation::RunsGivenFunctionInPlace};
  static const EAnnotation Fixed[] = {EAnnotation::SetInConstructor,
                                      EAnnotation::ConstMember};
  static const EAnnotation Cleared[] = {EAnnotation::ActorEntryCleared};
  static const EAnnotation PhaseRule[] = {EAnnotation::ActorEntries};
  static const EAnnotation KeptArgument[] = {EAnnotation::KeepsArgument};
  switch (Annotation) {
  case EAnnotation::StaticStorage:
    return Static;
  case EAnnotation::ActorEntriesOf:
    return Entries;
  case EAnnotation::ReturnsThreadLocal:
  case EAnnotation::ReturnsGivenThreadLocal:
    return ThreadLocal;
  case EAnnotation::ReturnsPart:
    return Part;
  case EAnnotation::NotGivenBack:
    return NotGivenBack;
  case EAnnotation::KeepsGivenFunction:
    return Keeps;
  case EAnnotation::RunsGivenFunctionInPlace:
    return InPlace;
  case EAnnotation::SetInConstructor:
  case EAnnotation::ConstMember:
    return Fixed;
  case EAnnotation::ActorEntryCleared:
    return Cleared;
  case EAnnotation::ActorEntries:
    return PhaseRule;
  case EAnnotation::KeepsArgument:
    return KeptArgument;
  }
  return {};
}

/// Whether \p Callee gives back what it is given, by its declaration: the
/// standard moves and forwards as clang knows them, or a function of the
/// MoveFunctions or ForwardFunctions options.
static bool givesItsArgumentBack(const FunctionDecl *Callee) {
  if (!Callee || Callee->getNumParams() != 1)
    return false;
  switch (Callee->getBuiltinID()) {
  case Builtin::BImove:
  case Builtin::BIforward:
  case Builtin::BImove_if_noexcept:
  case Builtin::BIforward_like:
  case Builtin::BIas_const:
    return true;
  default:
    break;
  }
  return isListedMoveOrForward(Callee);
}

/// Whether \p Rows has a row of \p Cell at \p Site of \p Annotation.
static bool hasRow(llvm::ArrayRef<CRow> Rows, EAnnotation Annotation,
                   ECell Cell, ESite Site, const CRow **Found = nullptr) {
  for (const CRow &Row : Rows)
    if (Row.Annotation == Annotation && Row.Cell == Cell && Row.Site == Site) {
      if (Found)
        *Found = &Row;
      return true;
    }
  return false;
}

/// Whether \p Declared is a parameter by reference or pointer to const (what
/// it designates is const) of a function with a body of its own, not
/// declared `DMibKeepsArgument`: the axiom of RULES §0 holds of it, and is
/// checked in that body (EAnnotation::KeepsArgument).
static bool keptArgumentSubject(const Decl *Declared) {
  const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(Declared);
  const auto *Function =
      Parameter ? dyn_cast<FunctionDecl>(Parameter->getDeclContext()) : nullptr;
  if (!Function || Function->isImplicit() || Function->isDefaulted() ||
      Function->isDeleted())
    return false;
  const QualType Type = Parameter->getType();
  const QualType Pointee = Type->isReferenceType() ? Type.getNonReferenceType()
                           : Type->isPointerType() ? Type->getPointeeType()
                                                   : QualType();
  return !Pointee.isNull() && Pointee.isConstQualified() &&
         !Pointee->isFunctionType() && !Pointee->isDependentType() &&
         !keepsArgument(Function, Parameter->getFunctionScopeIndex());
}

bool carries(const Decl *Declared, EAnnotation Annotation) {
  Declared = declaredAs(Declared);
  if (!Declared)
    return false;
  switch (Annotation) {
  case EAnnotation::StaticStorage:
    return (staticStorageOfDeclaration(Declared) &&
            !staticStorageMisuse(Declared)) ||
           staticStorageSlotReference(Declared);
  case EAnnotation::ActorEntriesOf:
    // Declared so, Member resolved, and not a misuse (§4); also a pointer
    // declared DMibActorEntryCleared, whose stores and loads these rows
    // verify and credit as of one declared DMibActorEntriesOf.
    return verifiedEntriesOf(Declared) != nullptr;
  // A pointer member declared so, not a misuse (§4).
  case EAnnotation::ActorEntryCleared:
    return creditedEntryCleared(Declared) != nullptr;
  // On the first declaration, not a misuse (§4: a lambda, a coroutine, both
  // on one function), not of a function still on ThreadLocalFunctions of the
  // check that runs (§2.8). A defaulted or deleted function has no body.
  case EAnnotation::ReturnsThreadLocal:
    return isa<FunctionDecl>(Declared) &&
           returnsThreadLocal(cast<FunctionDecl>(Declared));
  case EAnnotation::ReturnsGivenThreadLocal:
    return isa<FunctionDecl>(Declared) &&
           returnsGivenThreadLocal(cast<FunctionDecl>(Declared));
  // The function itself or a parameter of it, as the old engine verifies it
  // (its misuses are reported at the declaration by both engines, §4).
  case EAnnotation::ReturnsPart:
    return isa<FunctionDecl>(Declared) &&
           returnsPart(cast<FunctionDecl>(Declared));
  // A parameter by reference or pointer to const not declared
  // DMibKeepsArgument: the axiom is checked on it.
  case EAnnotation::KeepsArgument:
    return keptArgumentSubject(Declared);
  // A parameter declared so, not a misuse (§4); a function with one.
  case EAnnotation::NotGivenBack:
    if (const auto *Parameter = dyn_cast<ParmVarDecl>(Declared))
      return isa_and_nonnull<FunctionDecl>(Parameter->getDeclContext()) &&
             notGivenBackParameter(
                 cast<FunctionDecl>(Parameter->getDeclContext()),
                 Parameter->getFunctionScopeIndex());
    if (const auto *Function = dyn_cast<FunctionDecl>(Declared)) {
      for (unsigned i = 0; i < Function->getNumParams(); ++i)
        if (notGivenBackParameter(Function, i))
          return true;
    }
    return false;
  // A function whose body the old engine verifies (keepsGivenFunctionVerified:
  // declared so in the function or the parameter form, or covered by the
  // class form only where that doesn't trust it), with the parameter it keeps
  // told (keptFunctionParameters); a parameter so kept.
  case EAnnotation::KeepsGivenFunction:
    if (const auto *Parameter = dyn_cast<ParmVarDecl>(Declared)) {
      const auto *Function =
          dyn_cast_or_null<FunctionDecl>(Parameter->getDeclContext());
      return Function && carries(Function, Annotation) &&
             llvm::is_contained(keptFunctionParameters(Function), Parameter);
    }
    if (const auto *Function = dyn_cast<FunctionDecl>(Declared))
      return keepsGivenFunctionVerified(Function, Function->getASTContext()) &&
             !keptFunctionParameters(Function).empty();
    return false;
  // A parameter declared so, not a misuse (§4); a function with one.
  case EAnnotation::RunsGivenFunctionInPlace:
    if (const auto *Parameter = dyn_cast<ParmVarDecl>(Declared))
      return isa_and_nonnull<FunctionDecl>(Parameter->getDeclContext()) &&
             runsInPlaceParameter(
                 cast<FunctionDecl>(Parameter->getDeclContext()),
                 Parameter->getFunctionScopeIndex());
    if (const auto *Function = dyn_cast<FunctionDecl>(Declared))
      for (unsigned i = 0; i < Function->getNumParams(); ++i)
        if (runsInPlaceParameter(Function, i))
          return true;
    return false;
  // A member the old engine verifies: declared so, or const, and neither
  // `mutable` nor a reference (decision D2: such a member is neither verified
  // nor credited).
  case EAnnotation::SetInConstructor:
    return isa<FieldDecl>(Declared) &&
           isVerifiedFixedField(cast<FieldDecl>(Declared));
  case EAnnotation::ConstMember:
    return isa<FieldDecl>(Declared) &&
           isVerifiedConstField(cast<FieldDecl>(Declared));
  // A member declared so whose class is a listed container (not a misuse).
  case EAnnotation::ActorEntries:
    return isa<FieldDecl>(Declared) &&
           !cast<FieldDecl>(Declared)->getType()->isDependentType() &&
           annotatedPhases(Declared, AnnotationActorEntries).has_value() &&
           !unlistedCollection(cast<FieldDecl>(Declared));
  }
  return false;
}

/// Whether \p Declared is written with the annotation \p Kind itself, on
/// this declaration.
static bool writtenWith(const Decl *Declared, llvm::StringRef Kind) {
  return Declared && llvm::any_of(Declared->specific_attrs<AnnotateAttr>(),
                                  [&](const AnnotateAttr *Annotation) {
                                    return Annotation->getAnnotation() == Kind;
                                  });
}

bool declaredWith(const Decl *Declared, EAnnotation Annotation) {
  switch (Annotation) {
  case EAnnotation::StaticStorage:
    return carries(Declared, Annotation);
  case EAnnotation::ActorEntriesOf:
    return entriesOfName(Declared).has_value() ||
           entryClearedName(Declared).has_value();
  // A member written so (on any other declaration a misuse).
  case EAnnotation::ActorEntryCleared:
    return isa_and_nonnull<FieldDecl>(Declared) &&
           entryClearedName(Declared).has_value();
  // A function written so, a template's pattern too: what is verified is
  // decided on each instantiation.
  case EAnnotation::ReturnsThreadLocal:
    return isa_and_nonnull<FunctionDecl>(Declared) &&
           writtenWith(Declared, AnnotationReturnsThreadLocal);
  case EAnnotation::ReturnsGivenThreadLocal:
    return isa_and_nonnull<FunctionDecl>(Declared) &&
           writtenWith(Declared, AnnotationReturnsGivenThreadLocal);
  // A function or a parameter written so.
  case EAnnotation::ReturnsPart:
    return isa_and_nonnull<FunctionDecl, ParmVarDecl>(Declared) &&
           writtenWith(Declared, AnnotationReturnsPart);
  // A parameter written so.
  case EAnnotation::NotGivenBack:
    return isa_and_nonnull<ParmVarDecl>(Declared) &&
           writtenWith(Declared, AnnotationNotGivenBack);
  // What the axiom is checked on.
  case EAnnotation::KeepsArgument:
    return keptArgumentSubject(Declared);
  // A function or a parameter written so, or what the rows verify.
  case EAnnotation::KeepsGivenFunction:
    return (isa_and_nonnull<FunctionDecl, ParmVarDecl>(Declared) &&
            writtenWith(Declared, AnnotationKeepsGivenFunction)) ||
           carries(Declared, Annotation);
  // A parameter written so.
  case EAnnotation::RunsGivenFunctionInPlace:
    return isa_and_nonnull<ParmVarDecl>(Declared) &&
           writtenWith(Declared, AnnotationRunsGivenFunctionInPlace);
  case EAnnotation::SetInConstructor:
  case EAnnotation::ConstMember:
    return carries(Declared, Annotation);
  // Also a class template's member of a type that depends on its parameters,
  // written so: what it follows is decided on each instantiation, whose
  // member functions are the class's own code (R-F).
  case EAnnotation::ActorEntries:
    return carries(Declared, Annotation) ||
           (isa_and_nonnull<FieldDecl>(Declared) &&
            cast<FieldDecl>(Declared)->getType()->isDependentType() &&
            writtenWith(Declared, AnnotationActorEntries));
  }
  return false;
}

/// The variable the by-copy capture member \p Field of a lambda copies (an
/// init capture's own variable), else null.
static const VarDecl *capturedVariable(const FieldDecl *Field) {
  const auto *Closure =
      Field ? dyn_cast<CXXRecordDecl>(Field->getParent()) : nullptr;
  if (!Closure || !Closure->isLambda())
    return nullptr;
  llvm::DenseMap<const ValueDecl *, FieldDecl *> Captures;
  FieldDecl *ThisCapture = nullptr;
  Closure->getCaptureFields(Captures, ThisCapture);
  for (const auto &[Captured, Member] : Captures)
    if (Member == Field)
      return dyn_cast<VarDecl>(Captured);
  return nullptr;
}

/// The declaration a capture is declared by, at a boundary (Assignment 91
/// item 4): the captured variable; of an init capture, the declaration its
/// initializer loads (a variable, a parameter, a member), else none (a value
/// form is not inferred).
static const ValueDecl *captureDeclaration(const VarDecl *Captured) {
  if (!Captured)
    return nullptr;
  if (!Captured->isInitCapture())
    return Captured;
  const Expr *Init = Captured->getInit();
  if (const auto *Cleanups = dyn_cast_or_null<ExprWithCleanups>(Init))
    Init = Cleanups->getSubExpr();
  if (const auto *Construct = dyn_cast_or_null<CXXConstructExpr>(Init);
      Construct && Construct->getNumArgs() == 1)
    Init = Construct->getArg(0);
  Init = Init ? Init->IgnoreParenImpCasts() : nullptr;
  if (const auto *Ref = dyn_cast_or_null<DeclRefExpr>(Init))
    return Ref->getDecl();
  if (const auto *Member = dyn_cast_or_null<MemberExpr>(Init))
    return Member->getMemberDecl();
  return nullptr;
}

namespace {
/// Of each closure class, whether it is called in place (calledOnlyInPlace).
struct CClosuresInPlace {
  llvm::DenseMap<const CXXRecordDecl *, bool> Of;
};
} // namespace

/// Whether the lambda \p Closure is a part of the body it is written in
/// (calledOnlyInPlace): what the maker's solve gives its captures is its
/// own; else a capture is a boundary, decided by its declaration.
static bool closureInPlace(const CXXRecordDecl *Closure, ASTContext &Context) {
  if (!Closure || !Closure->isLambda())
    return false;
  auto [It, bNew] =
      astCache<CClosuresInPlace>(Context).Of.try_emplace(Closure, false);
  if (bNew) {
    const LambdaExpr *Lambda =
        lambdaOfCallOperator(Closure->getLambdaCallOperator(), Context);
    // (Where that can't tell it, a lambda in a constructor's initializer: the
    // expression the class is the parent map's parent of.)
    if (!Lambda) {
      TraversalKindScope AsIs(Context, TK_AsIs);
      for (const DynTypedNode &Parent :
           Context.getParents(DynTypedNode::create(*Closure)))
        if ((Lambda = Parent.get<LambdaExpr>()))
          break;
    }
    const bool bInPlace = calledOnlyInPlace(Lambda, Context);
    astCache<CClosuresInPlace>(Context).Of[Closure] = bInPlace;
    return bInPlace;
  }
  return It->second;
}

bool CRowContracts::loadSource(const Decl *Declared, ESynthetic &Kind,
                               bool bMember) const {
  // A capture by copy of a closure that can't change it, made only with
  // what is static (of one by reference the address it holds names what it
  // refers to already): a lambda's member whose call operator is const, a
  // block's by-copy capture (a member named by its variable; a block can't
  // change its copies).
  // Of a closure called in place (a part of the maker's body), what the
  // maker's solve gave it; of one that leaves, what the captured variable is
  // DECLARED to be (a boundary, Assignment 91 item 4).
  if (const auto *Field = dyn_cast_or_null<FieldDecl>(Declared);
      Field && Field->getParent()->isLambda() &&
      !Field->getType()->isReferenceType()) {
    const auto *Closure = dyn_cast<CXXRecordDecl>(Field->getParent());
    const CXXMethodDecl *Operator =
        Closure ? Closure->getLambdaCallOperator() : nullptr;
    if (Operator && Operator->isConst()) {
      if (closureInPlace(Closure, Operator->getASTContext())) {
        if (Captures)
          if (const auto It = Captures->Static.find(Field);
              It != Captures->Static.end() && It->second) {
            Kind = ESynthetic::Static;
            return true;
          }
      } else if (const ValueDecl *Source =
                     captureDeclaration(capturedVariable(Field)))
        for (const CRow &Row : Rows)
          if (Row.Cell == ECell::Source && Row.Site == ESite::Load &&
              Row.Proof == EProof::StaticOrNull &&
              carries(Source, Row.Annotation)) {
            Kind = Row.Gives;
            return true;
          }
    }
  }
  if (const auto *Variable = dyn_cast_or_null<VarDecl>(Declared);
      Captures && Variable && bMember &&
      !Variable->getType()->isReferenceType())
    if (const auto It = Captures->Static.find(Variable);
        It != Captures->Static.end() && It->second) {
      Kind = ESynthetic::Static;
      return true;
    }
  // Only the rows whose sources the solver makes (a `Synthetic` place).
  for (const CRow &Row : Rows)
    if (Row.Cell == ECell::Source && Row.Site == ESite::Load &&
        Row.Proof == EProof::StaticOrNull && !isa<FunctionDecl>(Declared) &&
        carries(Declared, Row.Annotation)) {
      Kind = Row.Gives;
      return true;
    }
  return false;
}

bool CRowContracts::callSource(const FunctionDecl *Callee, bool bAwaited,
                               ESynthetic &Kind) const {
  for (const CRow &Row : Rows) {
    if (Row.Cell != ECell::Source || Row.Proof != EProof::StaticOrNull ||
        Row.Site != (bAwaited ? ESite::AwaitResult : ESite::CallResult) ||
        !carries(Callee, Row.Annotation))
      continue;
    // An awaited coroutine gives what it returned only when its result is a
    // future (no `await_transform` body is read).
    if (bAwaited && !returnsMalterlibFuture(Callee))
      continue;
    Kind = Row.Gives;
    return true;
  }
  return false;
}

bool isStaticPlace(const CFlowSolver &Solver, unsigned Place) {
  // Up the path to the root: each step containment.
  unsigned At = Place;
  for (int Parent = Solver.parentOf(At); Parent >= 0;
       At = static_cast<unsigned>(Parent), Parent = Solver.parentOf(At)) {
    const CStep &Step = Solver.place(At).Path.back();
    switch (Step.Kind) {
    case EStep::Field:
      // A member that isn't a reference (what it refers to is reached by
      // leaving containment); of a wildcard member, any member.
      if (const auto *Field = dyn_cast_or_null<FieldDecl>(Step.Declaration);
          Field && Field->getType()->isReferenceType())
        return false;
      break;
    case EStep::Base:
    case EStep::Element:
      break;
    case EStep::Any:
      // Somewhere inside, or a pointer into it stepped by a number:
      // contained; somewhere reached through a pointer, or in a listed
      // collection's representation (3): not.
      if (Step.Index == 1 || Step.Index == 3)
        return false;
      break;
    case EStep::Deref:
      return false;
    }
  }
  const CPlace &Root = Solver.place(At);
  switch (Root.Root) {
  case ERoot::Global:
  case ERoot::StaticLiteral:
    return true;
  case ERoot::Synthetic:
    return static_cast<ESynthetic>(Root.Context) == ESynthetic::Static;
  case ERoot::ParamReferent:
    // What a reference parameter annotated so refers to.
    return carries(Root.anchorDecl(),
                   EAnnotation::StaticStorage);
  case ERoot::Local:
  case ERoot::This:
  case ERoot::ThreadLocal:
  case ERoot::Temporary:
  case ERoot::Heap:
  case ERoot::Captured:
  case ERoot::ReturnSlot:
  case ERoot::Exception:
  case ERoot::MakerObject:
    return false;
  }
  return false;
}

bool isStaticOrNull(const CFlowSolver &Solver, const CValue &Value) {
  if (Value.Targets.empty())
    return false;
  for (const CTarget Target : Value.Targets)
    switch (Target.kind()) {
    case ETarget::Null:
      break;
    case ETarget::Place:
      if (!isStaticPlace(Solver, Target.id()))
        return false;
      break;
    case ETarget::Uninit:
    case ETarget::Function:
    case ETarget::Unknown:
      return false;
    }
  return true;
}

namespace {

/// The verification query of one root (verifyRows).
class CVerification {
public:
  CVerification(llvm::ArrayRef<CRow> Rows, CFlowSolver &Solver,
                ASTContext &Context, CTypeSummary *Types,
                std::function<void(const CRowFinding &)> Report,
                CCaptureCredits *Credits)
      : Rows(Rows), Solver(Solver), IR(Solver.ir()), Context(Context),
        Types(Types), Report(std::move(Report)), Credits(Credits) {
    for (unsigned Block = 0; Block < IR.Blocks.size(); ++Block)
      for (unsigned Index = 0; Index < IR.Blocks[Block].Instructions.size();
           ++Index) {
        const CInstruction &Each = IR.Blocks[Block].Instructions[Index];
        if (Each.Result)
          Definitions[Each.Result].push_back({Block, Index});
        if (Each.Op == EOp::Load && Each.Target.Kind == EOperand::Place)
          TemporaryLoaded.insert(Each.Target.Id);
        if (Each.Op == EOp::Store && !Each.Operands.empty())
          Stores.push_back(&Each);
        if ((Each.Target.Kind == EOperand::Place ||
             Each.Target.Kind == EOperand::Address ||
             Each.Target.Kind == EOperand::Object) &&
            !((Each.Op == EOp::Load || Each.Op == EOp::Store) &&
              Each.Target.Kind == EOperand::Place)) {
          NamedOtherwise.insert(Each.Target.Id);
          AddressLeaves.insert(Each.Target.Id);
        }
        // A comparison or a truth test gives only a truth value, and an
        // actor call's argument its target reads (by value or by reference to
        // const) is read: the address goes no further.
        const bool bTruth = Each.Op == EOp::Compute &&
                            static_cast<ECompute>(Each.Kind) != ECompute::Other;
        for (unsigned iOperand = 0; iOperand < Each.Operands.size();
             ++iOperand)
          if (const COperand &Operand = Each.Operands[iOperand];
              Operand.Kind == EOperand::Place ||
              Operand.Kind == EOperand::Address ||
              Operand.Kind == EOperand::Object) {
            NamedOtherwise.insert(Operand.Id);
            if (Each.Op == EOp::Move && Each.Result &&
                Operand.Kind == EOperand::Place)
              MovedPlaces[Each.Result].push_back(Operand.Id);
            else if (!bTruth && !boundArgumentRead(Each, iOperand))
              AddressLeaves.insert(Operand.Id);
          }
        if (Each.Op == EOp::Default && Each.Result)
          Defaults.insert(Each.Result);
        if (Each.Op == EOp::MkClosure &&
            static_cast<EClosure>(Each.Kind) == EClosure::Leaves &&
            Each.Target.Kind == EOperand::Place)
          LeavingClosures.insert(Each.Target.Id);
        // The uses of each temporary, for the kept bound calls.
        for (unsigned iOperand = 0; iOperand < Each.Operands.size();
             ++iOperand)
          if (const COperand &Operand = Each.Operands[iOperand];
              Operand.Kind == EOperand::Place ||
              Operand.Kind == EOperand::Address ||
              Operand.Kind == EOperand::Object)
            Uses[Operand.Id].push_back({Block, Index, iOperand});
        // The uses of each register, and what writes each place whole.
        for (unsigned iOperand = 0; iOperand < Each.Operands.size();
             ++iOperand)
          if (Each.Operands[iOperand].Kind == EOperand::Register)
            RegisterUses[Each.Operands[iOperand].Id].push_back(
                {Block, Index, iOperand});
        if (Each.Target.Kind == EOperand::Register)
          RegisterUses[Each.Target.Id].push_back({Block, Index, TargetOperand});
        if ((Each.Op == EOp::Call || Each.Op == EOp::Construct ||
             Each.Op == EOp::Store || Each.Op == EOp::Default) &&
            (Each.Target.Kind == EOperand::Place ||
             Each.Target.Kind == EOperand::Object))
          Writes[Each.Target.Id].push_back(&Each);
        // A default member initializer applied to an object given as its
        // operand.
        if (Each.Op == EOp::Default && !Each.Operands.empty() &&
            (Each.Operands[0].Kind == EOperand::Address ||
             Each.Operands[0].Kind == EOperand::Place))
          Writes[Each.Operands[0].Id].push_back(&Each);
      }
    // A place moved into a register (a glvalue conditional's arm): its
    // address leaves where the register goes other than to a load, followed
    // through further moves (a store through it, an argument, a field of it
    // included).
    for (const auto &[Register, Places] : MovedPlaces) {
      llvm::SmallVector<unsigned, 4> Work{Register};
      llvm::DenseSet<unsigned> Followed{Register};
      bool bLeaves = false;
      while (!Work.empty() && !bLeaves)
        for (const CUse &Use : RegisterUses.lookup(Work.pop_back_val())) {
          const CInstruction &User =
              IR.Blocks[Use.Block].Instructions[Use.Index];
          if (User.Op == EOp::Load && Use.Operand == TargetOperand)
            continue;
          if (User.Op == EOp::Move && User.Result &&
              Use.Operand != TargetOperand) {
            if (Followed.insert(User.Result).second)
              Work.push_back(User.Result);
            continue;
          }
          bLeaves = true;
          break;
        }
      if (bLeaves)
        AddressLeaves.insert(Places.begin(), Places.end());
    }
    // Of each temporary, how often the IR writes it (a store, a construction
    // or a call's result object into it), and whether its address goes
    // anywhere but a call (a reference bound to it, a capture).
    for (const CBlock &Made : IR.Blocks)
      for (const CInstruction &Each : Made.Instructions) {
        if ((Each.Op == EOp::Store || Each.Op == EOp::Construct ||
             Each.Op == EOp::Call) &&
            Each.Target.Kind == EOperand::Place)
          ++TemporaryWrites[Each.Target.Id];
        if (Each.Op != EOp::Call && Each.Op != EOp::Construct)
          for (const COperand &Operand : Each.Operands)
            if (Operand.Kind == EOperand::Address)
              TemporaryAddressKept.insert(Operand.Id);
      }
    // A default given to a reference parameter is given as its address.
    for (bool bMore = true; bMore;) {
      bMore = false;
      for (const CBlock &Made : IR.Blocks)
        for (const CInstruction &Each : Made.Instructions)
          if (Each.Op == EOp::Addr && Each.Result &&
              Each.Target.Kind == EOperand::Register &&
              Defaults.contains(Each.Target.Id))
            bMore |= Defaults.insert(Each.Result).second;
    }
  }

  void visit(unsigned Block, unsigned Index, CState &S);

private:
  /// The sink rows' annotation \p Declared carries, if any, at \p Site.
  bool sinkOf(const Decl *Declared, ESite Site, EAnnotation &Annotation) const;
  /// Reports \p Declared Unproven at operand \p iOperand of \p Instruction
  /// unless \p bProven (the row of \p Annotation's proof).
  void prove(EAnnotation Annotation, bool bProven,
             const CInstruction &Instruction, unsigned iOperand,
             const NamedDecl *Declared);
  /// THE proof of the static-storage rows (CONTRACTS.md §2.5, §2.5.0 after
  /// the fifth audit): whether \p Operand is proven static or null by the
  /// specification's closed list alone, evaluated on VALUE FORMS through the
  /// registers that make it (their definitions in the IR): null; the address
  /// of a place of static storage and its containment steps (a member that
  /// isn't a reference, a base, an element, a pointer stepped by a number);
  /// what a load of a declaration annotated so gives (its declaration says,
  /// whatever cell or memory it is in), after it has its value; the result
  /// of a call of a function annotated on its result (awaited too) when no
  /// object or argument is under initialization; a conditional or comma of
  /// such (every arm, reached or not); an implicit conversion that keeps the
  /// value (to a base, adding const); the result of a lambda called in
  /// place. What the solver knows a cell holds is never read: from the solver
  /// only the places an operand designates, for `hasItsValue`.
  /// Of each register asked, its answer, or false while it is being asked
  /// (a register defined through itself proves nothing).
  using CProofs = llvm::DenseMap<unsigned, bool>;
  bool proven(const COperand &Operand, CState &S, CProofs &Seen);
  bool proven(const COperand &Operand, CState &S) {
    CProofs Seen;
    return proven(Operand, S, Seen);
  }
  /// What reading the place(s) \p Designated designates gives, proven: the
  /// declarations it names, each annotated so (a load source), and each
  /// place having its value; or, of a temporary of the same full expression
  /// (written once, its address given only to calls, never loaded here), the
  /// value it was made with.
  bool loadProven(const COperand &Designated, CState &S, CProofs &Seen);
  /// Of a register a recognised move or forward defines (its contract gives
  /// its argument), that argument; else null.
  const COperand *movedArgument(const COperand &Operand) const;
  /// Whether \p Declared is a source of a row at \p Site (CONTRACTS.md §2.5
  /// (1)): a declaration annotated so loaded, a function annotated on its
  /// result called, a coroutine annotated so whose result is a future
  /// awaited.
  bool sourceOf(const Decl *Declared, ESite Site) const {
    for (const CRow &Row : Rows)
      if (Row.Cell == ECell::Source && Row.Site == Site &&
          Row.Proof == EProof::StaticOrNull &&
          carries(Declared, Row.Annotation) &&
          (Site != ESite::AwaitResult ||
           returnsMalterlibFuture(cast<FunctionDecl>(Declared))))
        return true;
    return false;
  }
  /// The places \p Operand designates by its form (the IR's places, their
  /// steps, an address, a dereference of one, a conversion, the arms of a
  /// conditional, the result of a recognised move or forward); a loaded or
  /// computed value designates none here.
  void formPlaces(const COperand &Operand, llvm::SmallVectorImpl<unsigned> &Out,
                  llvm::DenseSet<unsigned> &Seen) {
    switch (Operand.Kind) {
    case EOperand::Place:
    case EOperand::Address:
    case EOperand::Object:
      Out.push_back(Operand.Id);
      return;
    case EOperand::Register:
      break;
    case EOperand::None:
    case EOperand::Null:
    case EOperand::Function:
    case EOperand::Number:
    case EOperand::Unknown:
      return;
    }
    if (!Seen.insert(Operand.Id).second)
      return;
    const auto It = Definitions.find(Operand.Id);
    if (It == Definitions.end())
      return;
    for (const auto &[Block, Index] : It->second) {
      const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
      switch (Made.Op) {
      case EOp::Deref:
      case EOp::Addr:
        formPlaces(Made.Target, Out, Seen);
        break;
      case EOp::Pointer:
        if (static_cast<EPointer>(Made.Kind) != EPointer::FromInt &&
            static_cast<EPointer>(Made.Kind) != EPointer::ToInt)
          formPlaces(Made.Operands.empty() ? Made.Target : Made.Operands[0],
                     Out, Seen);
        break;
      case EOp::Move:
        for (const COperand &Arm : Made.Operands)
          formPlaces(Arm, Out, Seen);
        break;
      case EOp::Call:
        // A recognised move or forward designates what its argument
        // designates: a store through its result is a store into that.
        if (const COperand *Moved = movedArgument(Operand))
          formPlaces(*Moved, Out, Seen);
        break;
      case EOp::Field:
      case EOp::Base:
      case EOp::Element: {
        llvm::SmallVector<unsigned, 2> Bases;
        formPlaces(Made.Target, Bases, Seen);
        const CStep Step{Made.Op == EOp::Field  ? EStep::Field
                         : Made.Op == EOp::Base ? EStep::Base
                                                : EStep::Element,
                         Made.Declaration, Made.Index};
        for (const unsigned Base : Bases)
          Out.push_back(Solver.stepped(Base, {Step}));
        break;
      }
      // (D1c, only for the fresh-key index: a constant capture of a
      // closure's root, its `this` capture, designates what it points to:
      // every load of it gives the same pointer.)
      case EOp::Load:
        if (bThroughConstantCaptures && Made.Target.Kind == EOperand::Place &&
            constantCapture(Made.Target.Id))
          Out.push_back(
              Solver.stepped(Made.Target.Id, {{EStep::Deref, nullptr, -1}}));
        break;
      default:
        break;
      }
    }
  }
  /// Of the fresh-key index (D1c): formPlaces designates through the loads of
  /// a constant capture (constantCapture).
  bool bThroughConstantCaptures = false;
  /// Whether \p Place is a constant capture of the closure whose root this
  /// is (D1c): a pointer member of the closure, `This.Field(F)`, that every
  /// load in the root reads unchanged: the `this` capture (it can't be named,
  /// so never written), or a by-copy capture that no instruction of the root
  /// writes, takes the address of or names other than by a load of it.
  bool constantCapture(unsigned Place);
  llvm::DenseMap<unsigned, bool> ConstantCaptures;
  /// Whether every place \p Operand designates by its form has its value
  /// (hasItsValue).
  bool givenValue(const COperand &Operand, CState &S) {
    llvm::SmallVector<unsigned, 2> Places;
    llvm::DenseSet<unsigned> Seen;
    formPlaces(Operand, Places, Seen);
    return llvm::all_of(Places, [&](unsigned Place) {
      return itsValue(S, Place);
    });
  }
  /// THE state a proof reads (hasItsValue), recorded while localProven
  /// decides its set: the places asked, whose answers are its cache key.
  bool itsValue(const CState &S, unsigned Place) {
    if (ItsValueAsked && !llvm::is_contained(*ItsValueAsked, Place))
      ItsValueAsked->push_back(Place);
    return Solver.hasItsValue(S, Place);
  }
  llvm::SmallVector<unsigned, 4> *ItsValueAsked = nullptr;
  /// The instructions defining each register.
  llvm::DenseMap<unsigned, llvm::SmallVector<std::pair<unsigned, unsigned>, 1>>
      Definitions;
  /// The temporaries a `load` reads in this root (one extended by a
  /// reference, read where it is used): never judged by what they were made
  /// with.
  llvm::DenseSet<unsigned> TemporaryLoaded;
  /// The values stored into each place the IR names directly; the places a
  /// store initializes.
  llvm::DenseMap<unsigned, llvm::SmallVector<COperand, 1>> StoresInto;
  llvm::DenseSet<unsigned> Initialized;
  /// The values each place is initialized with (by its declaration): read
  /// before the object has a value, the object itself proves nothing there
  /// (`int const *p = p;`).
  llvm::DenseMap<unsigned, llvm::SmallVector<COperand, 1>> Initializers;
  unsigned InitializedNow = ~0u;
  llvm::SmallVector<const CInstruction *, 16> Stores;
  /// Fills StoresInto, Initialized and Initializers, once, when the solver
  /// has its places: every place each store designates by its target's form
  /// (by name, or through a register of places: a conditional, a reference a
  /// lambda called in place returns, a recognised move or forward).
  void storesByPlace() {
    if (bStoresByPlace)
      return;
    bStoresByPlace = true;
    for (const CInstruction *Each : Stores) {
      llvm::SmallVector<unsigned, 2> Places;
      llvm::DenseSet<unsigned> Seen;
      formPlaces(Each->Target, Places, Seen);
      for (const unsigned Place : Places) {
        StoresInto[Place].push_back(Each->Operands[0]);
        if (Each->Target.Kind == EOperand::Place &&
            static_cast<EStore>(Each->Kind) != EStore::Assign) {
          Initialized.insert(Place);
          Initializers[Place].push_back(Each->Operands[0]);
        }
      }
    }
  }
  bool bStoresByPlace = false;
  /// THE proof of a cell-kind scalar frame object (CONTRACTS.md §2.5.0, the
  /// correction after the fifth audit): a local, a lifetime-extended
  /// temporary or a by-copy field of a lambda called in place whose address
  /// is never taken (the pass's EXACT, the unsequenced row included), with an
  /// initializer or without one (CONTRACTS.md §2.5.0, after the sixth
  /// audit), and into which EVERY store anywhere in the root stores a proven
  /// value form, is proven where it is read; one read from another such
  /// object counts by the same rule, a cycle is proven when nothing unproven
  /// enters it. No flow: order, loops, joins and conditions play no part;
  /// only a read before any store (localCandidate: the solver's states) is
  /// no proof. Decided once per root, as the greatest set that holds (\p S,
  /// the state of the first sink that asks, for `hasItsValue`).
  bool localProven(unsigned Place, CState &S);
  bool localCandidate(unsigned Place) const;
  /// Of the entries rule: localCandidate, or a local the cells pass takes
  /// only where it binds it to a declared owner's parameter with a const
  /// twin (P6, design (b)).
  bool entryCandidate(unsigned Place) const;
  /// The value conditions of a local candidate (localCandidate's): given its
  /// value where it is made or declared without an initializer, not a
  /// parameter, no read before a store.
  bool givenValueWhereMade(unsigned Place) const;
  /// The credit of `DMibRunsGivenFunctionInPlace` in the entries rule
  /// (CONTRACTS.md §2.3 "Usability on real actors", P3; SOLVER.md §9c): a
  /// closure written at an argument bound to a parameter declared so is
  /// judged as a lambda called in place there, zero or more times. Its
  /// by-reference capture of a local is proven by ALL the local's stores:
  /// those of the root that made it (recorded there, inPlaceCapture, as
  /// CCaptureCredits::InPlaceEntryOf) and those of the closure's own root.
  /// Whether the closure temporary \p Closure is given, as it is, to one
  /// parameter declared so of a direct or virtual call or a construction
  /// (keptInPlaceGiven) and named nowhere else but where it is made and its
  /// captures are stored.
  bool inPlaceClosure(unsigned Closure) const;
  /// At the store of a by-reference capture into such a closure: records
  /// the entry the captured local is proven to be by all its stores, when
  /// that store is the only thing that takes its address.
  void inPlaceCapture(const CInstruction &Instruction, const FieldDecl *Field,
                      unsigned Closure, CState &S);
  /// While inPlaceCapture decides: the local it accepts as a candidate.
  unsigned InPlaceTaken = ~0u;
  /// In the root of such a closure: \p Place is a by-reference capture
  /// (`Captured`) the maker recorded, and nothing here but a load or a store
  /// names it or a part of it.
  bool inPlaceCaptured(unsigned Place) const;
  /// Whether operand \p iOperand of \p Instruction is bound to a `T &`
  /// parameter of a declared owner's member function (the object's own type)
  /// with a const twin (P6).
  bool ownerConstTwinArgument(const CInstruction &Instruction,
                              unsigned iOperand) const;
  /// A by-copy capture of the closure whose call operator this root is (its
  /// member, `This` stepped to it) (CONTRACTS.md §2.5.0, after the sixth
  /// audit).
  bool captureCandidate(unsigned Place) const;
  /// Proven by all its stores: where the closure was made (in the roots
  /// solved before: CCaptureCredits::Proven) and in this root, when nothing
  /// here but a load or a store names it; of a const call operator, when
  /// nothing here lets its address leave (AddressLeaves) or the member is
  /// const.
  bool captureProven(unsigned Place, CState &S, CProofs &Seen);
  /// The places an instruction names other than as a load's or a store's
  /// target (what may take their address).
  llvm::DenseSet<unsigned> NamedOtherwise;
  /// Of NamedOtherwise, those named other than by a comparison, a truth test
  /// or as an argument an actor call's target reads (boundArgumentRead):
  /// where their address may leave the root. A place moved into a register
  /// (a glvalue conditional's arm) leaves only where that register, followed
  /// through further moves, is used other than as what a load reads.
  llvm::DenseSet<unsigned> AddressLeaves;
  /// The places moved into each register (for AddressLeaves).
  llvm::DenseMap<unsigned, llvm::SmallVector<unsigned, 2>> MovedPlaces;
  /// localProven's sets, each with what it was decided under: the places
  /// whose "has its value" the proofs asked, and the answers (the part of
  /// the asker's state they read; another state with the same answers gets
  /// the same set).
  struct CProvenLocals {
    llvm::SmallVector<unsigned, 4> Asked;
    llvm::SmallVector<bool, 4> Answers;
    llvm::DenseSet<unsigned> Proven;
  };
  std::vector<CProvenLocals> ProvenLocals;
  /// While a set of ProvenLocals is decided: the objects assumed proven.
  const llvm::DenseSet<unsigned> *AssumedLocals = nullptr;

  // `DMibReturnsThreadLocal`, `DMibReturnsGivenThreadLocal` (CONTRACTS.md
  // §2.8, SOLVER.md §9d): what a `return` gives, proven to be data of the
  // calling thread or, with bGivenThread, of the thread the arguments name,
  // on value forms alone.
  bool bGivenThread = false;
  /// \p Operand's value is thread-local data of the thread the root's
  /// annotation says: null; a place rooted at a `thread_local` variable
  /// reached by containment (the calling thread only); of a register, every
  /// definition: a load proven (threadLocalLoaded), a member that isn't a
  /// reference, a base, an array element, `*`, `&`, a conditional's arms (not
  /// a lambda's result: a lambda called in place returns no declared
  /// result), a pointer cast to a base, a derived class, other bytes or to
  /// const (never one removing const, through an integer, dynamic, or
  /// stepped by a number), a call that gives it (threadLocalCall).
  bool threadLocalProven(const COperand &Operand, CState &S, CProofs &Seen);
  /// threadLocalProven of the register \p Operand, from its definitions
  /// \p Defined.
  bool threadLocalDefined(const COperand &Operand,
                          llvm::ArrayRef<std::pair<unsigned, unsigned>> Defined,
                          CState &S, CProofs &Seen);
  /// What reading the place(s) \p Designated designates gives, proven: a
  /// local proven by all its stores, a local reference's binding, a
  /// temporary of the same full expression's initializer.
  bool threadLocalLoaded(const COperand &Designated, CState &S, CProofs &Seen,
                         std::pair<unsigned, unsigned> At);
  /// The register \p Operand that the call or construction \p Made defines
  /// is thread-local data: a recognised move or forward of what is; with
  /// nothing under initialization, a call of a function annotated the same
  /// way, of one still on ThreadLocalFunctions given nothing but its object
  /// (the calling thread) or given the thread (the given thread), or of a
  /// `DMibReturnsPart` function whose every part is (§2.9 (3)).
  bool threadLocalCall(const CInstruction &Made, const COperand &Operand,
                       CState &S, CProofs &Seen);
  /// \p Operand is one of the root function's own parameters passed on: the
  /// parameter (never stored into) as it is, or through a conditional's
  /// arms, a conversion, a recognised move, a local whose every store is.
  /// \p Seen: of each local asked, false while it is being decided (met
  /// again, a cycle, which proves nothing), then its answer (met again on
  /// another way to it, a diamond: that answer).
  bool threadParameterPassed(const COperand &Operand,
                             llvm::DenseMap<unsigned, bool> &Seen);
  /// The one function the callee \p Callee of an indirect call can be: every
  /// store into the locals it is loaded from (each proven by all its stores)
  /// names it; null when there are several, or what it is can't be told.
  const FunctionDecl *calledFunction(const COperand &Callee);
  /// The value the one initializing store into the temporary \p Place
  /// gives it; null when there isn't exactly one.
  const COperand *temporaryInitializer(unsigned Place) const;
  /// The local \p Place is proven by all its stores, by threadLocalProven.
  /// The local \p Place read at the instruction \p At is proven by the
  /// stores that REACH it (the old engine's condition for this rule,
  /// CONTRACTS.md §2.8 after its first audit): a local the old engine
  /// tracks (threadLocalTracked), each store reaching the read proven; one
  /// a way without a store reaches, or an exceptional way (judged by every
  /// store of the local), as the old engine has them.
  bool threadLocalReaching(unsigned Place, std::pair<unsigned, unsigned> At,
                           CState &S, CProofs &Seen);
  /// The old engine's tracked local (isTrackedLocal): its address never
  /// taken (localCandidate), no closure made with it (by copy or by
  /// reference), no local reference bound to it. Of a parameter by value
  /// (\p bParameter), the same but for being given its value by a store.
  bool threadLocalTracked(unsigned Place, bool bParameter = false);
  /// THE reaching-stores pass of this rule's roots (list D's proof asks, and
  /// list E's step of a pointer that may be null, partNullStepped): the
  /// stores of ONE tracked local that reach a read of it, found by a search
  /// backwards from the read, over the blocks reachable from the entry, along
  /// each way until a store that replaces the local (a store
  /// into it alone; one into it among several places is added and the way
  /// goes on). A store is identified by the instruction; ReachingEntry
  /// stands for a way back to the entry on which nothing was stored,
  /// ReachingAll for an exceptional edge on the way (judged by every store
  /// of the local: the old engine's handlers see what the whole `try`
  /// stores). This is the gen / kill solution of reaching definitions over
  /// the blocks (the meet over all paths, which is its fixpoint), computed
  /// only for the local asked and from the sparse index below, so its cost
  /// is the region between the read and the stores that reach it, not the
  /// root's locals times its blocks.
  const CInstruction *const ReachingEntry =
      reinterpret_cast<const CInstruction *>(uintptr_t(1));
  const CInstruction *const ReachingAll =
      reinterpret_cast<const CInstruction *>(uintptr_t(2));
  void reachingStores(unsigned Place, std::pair<unsigned, unsigned> At,
                      llvm::SmallVectorImpl<const CInstruction *> &Out);
  /// The pass's index, built once per root on the first read asked: each
  /// store of each place in block and instruction order, whether it replaces
  /// the place; each block's predecessors (and whether by an exceptional
  /// edge); the blocks reachable from the entry; the places a closure, a
  /// lambda called in place or a folded local reference names (which the
  /// old engine doesn't track).
  struct CReachingStore {
    unsigned Block = 0;
    unsigned Index = 0;
    const CInstruction *Made = nullptr;
    bool bReplaces = false;
  };
  void reachingIndex();
  bool bReachingIndex = false;
  llvm::DenseMap<unsigned, llvm::SmallVector<CReachingStore, 2>> ReachingStoresOf;
  std::vector<llvm::SmallVector<std::pair<unsigned, bool>, 2>> ReachingPredecessors;
  std::vector<bool> ReachingReached;
  llvm::DenseSet<unsigned> UntrackedPlaces;
  llvm::DenseSet<unsigned> BoundPlaces;
  /// The reaching search over \p Stores (one place's, in block and
  /// instruction order) back from \p At (reachingStores' body).
  void reachingIn(llvm::ArrayRef<CReachingStore> Stores,
                  std::pair<unsigned, unsigned> At,
                  llvm::SmallVectorImpl<const CInstruction *> &Out);

  // The phase rows' fresh-key credit (SOLVER.md §9l, "THE
  // FRESH KEY"): of a member declared to lose entries by the calls that added
  // them (Owner), a removal by a key the root made fresh for that collection
  // of that object, unchanged since, judged per removal.
  /// Whether the key \p Key a removal from the solver's place \p Collection
  /// is given (in \p S) is such a key: every place it designates is.
  bool entriesFreshKey(const COperand &Key, unsigned Collection, CState &S);
  /// Whether every write of the place \p Place reaching \p At (the root's
  /// local, or a by-copy capture of a closure) makes it a key fresh for one
  /// collection, \p Collection (-1: not yet known; set by the first): a call
  /// of FreshKeyFunctions given it (CListFact::bFreshKey) that makes the
  /// place, or a copy or move of such a key; of a capture, also the value
  /// it was made with (CCaptureCredits::FreshKeyOf).
  bool freshKeyOrigin(unsigned Place, std::pair<unsigned, unsigned> At,
                      int &Collection, unsigned Depth);
  /// The member \p Place is on the root's own object (entriesPlace: `this`,
  /// a closure's `this` capture or a capture the maker proves the own
  /// object, an own-object parameter, through the own actor's members), the
  /// member itself (no element of it), else null.
  const FieldDecl *freshKeyOwnMember(unsigned Place) const;
  /// \p Place past its trailing base steps (the object they are of).
  unsigned withoutBases(unsigned Place) const;
  /// One write of freshKeyOrigin.
  bool freshKeyWrite(const CReachingStore &Write, unsigned Place,
                     int &Collection, unsigned Depth);
  /// Whether \p Left and \p Right are written alike: registers each made by
  /// one instruction of the same operation and declaration or index (a
  /// `ptradd` of the same constant offset, bOffsetKnown) of operands alike,
  /// down to the same places, each loaded with no write of it on a way from
  /// \p Left's load to \p Right's (\p Left comes first: the fresh key's).
  bool sameForm(const COperand &Left, const COperand &Right, unsigned Depth);
  /// (constants are values the
  /// rows compare.) The value of the integer constant \p Operand of the
  /// instruction at \p At is: a number with a constant (IR.Constants), or
  /// the address of a place whose one store reaching \p At stores one.
  std::optional<llvm::APSInt> constantAt(const COperand &Operand,
                                         std::pair<unsigned, unsigned> At);
  /// Whether \p A (at \p AtA) and \p B (at \p AtB) are calls of one
  /// function giving an entry of the listed collection their object
  /// designates (bGivesEntry), on objects written alike, every other operand
  /// an equal constant: the same element of it.
  bool sameEntryCall(const CInstruction &A, std::pair<unsigned, unsigned> AtA,
                     const CInstruction &B, std::pair<unsigned, unsigned> AtB,
                     unsigned Depth);
  /// Whether the root adds an entry by the key in the place \p Key (its
  /// local, as the call of FreshKeyFunctions \p Fresh made it: its operand
  /// \p Given is the collection, \p Of the one place of it where the replay
  /// met the call, else -1) to the same collection: a call whose list fact
  /// of its object has an insertion's key (CListFact::AddsKeyOperand) that
  /// is that local, of the same place or written alike (sameForm); in any
  /// order, as the definition reads ("and added the entry with").
  bool freshKeyAdded(unsigned Key, const CInstruction &Fresh,
                     const COperand &Given, int Of);
  /// Of each insertion by a key the replay met: the one place of the
  /// collection, -1 where it isn't one.
  llvm::DenseMap<const CInstruction *, int> AddedCollections;
  llvm::SmallVector<unsigned, 4> KeyChain;
  /// Whether the local \p Place, not EXACT, has its address used only as a
  /// store's value into an EXACT local whose loads are used only to load
  /// from, store into or dereference (a pointer to it, `auto **ppItems =
  /// &pItems; *ppItems = nullptr;`): every read and write of it is one the
  /// solver follows, so what is stored into it is followed too.
  bool entriesLocalFollowed(unsigned Place);
  /// Of the local \p Place (a variable, its whole object): the stores that
  /// capture it by reference into a closure that leaves, when every use of
  /// its address is one (each as a reaching index entry, in block and
  /// instruction order); empty when another use of its address exists
  /// (such a closure leaves with what the stores reaching the
  /// capture put into the local; a store a capture reaches is a hand-out
  /// where it is made).
  llvm::ArrayRef<CReachingStore> entriesCapturedBy(unsigned Place);
  llvm::DenseMap<unsigned, llvm::SmallVector<CReachingStore, 1>> CapturedBy;
  /// The collection operand of the removal freshKeyOrigin is asked for.
  const COperand *FreshRemovalOperand = nullptr;
  /// While generic code's judgement of a holder at a call runs
  /// (entriesViews): the generic function, which a hand-out at a `co_return`
  /// or a `co_yield` is given to (entriesHandOut).
  const FunctionDecl *GenericJudged = nullptr;
  /// While the operand of a `co_return` or a `co_yield` is judged as given
  /// to generic code, and the promise's value type is known to be a
  /// reference or a pointer to const (H4: a return through that type, R4
  /// isn't asked of a holder there).
  bool bConstPromiseValue = false;
  /// While the operand of a `co_return` or a `co_yield` is judged as given
  /// to generic code, and the promise keeps a value (its value type is no
  /// reference to non-const and no pointer): a hand-out found there is the
  /// generic code's (R4), not a return by reference (entriesHandOut).
  bool bValuePromise = false;
  /// The writes of each place for freshKeyOrigin, built once per root: what
  /// makes it (a call or a construction into it, a store), ends it, or may
  /// change it (the object of a function that isn't const, an argument for
  /// a changeable reference or pointer, one bound to an rvalue reference,
  /// replaced by a swap or an exchange).
  void freshKeyIndex();
  /// The writes of \p Place and of each place it is a part of (a write of
  /// the whole is one of the part), in block and instruction order, into
  /// \p Out; false where one of them is written where this index doesn't
  /// see it (its address kept, bound to a local reference; but the root's
  /// own object, whose writes are its non-const functions' calls, with
  /// \p bThisSeen).
  bool keyWrites(unsigned Place, llvm::SmallVectorImpl<CReachingStore> &Out,
                 bool bThisSeen);
  /// Of a pointer data member whose address the unit takes other than for a
  /// direct load or store (memberAddressTaken): the
  /// instructions of this root that may write it where no place names it, a
  /// write of it for the fresh-key credit's identity through it. A store of
  /// its type (or of what can't be told) into what no place of the IR's form
  /// is known to exclude it from (a dereference, an `Any`, an unknown
  /// destination); a call that can reach a stored address of it: a non-const
  /// member function called on an object that can hold one, an argument
  /// that can (mayHoldAddressOf), of any callee but a listed container's own
  /// function (the lists' trust); code the IR doesn't lower.
  const llvm::SmallVector<CReachingStore, 2> &aliasWrites(const FieldDecl *Field);
  llvm::DenseMap<const FieldDecl *, llvm::SmallVector<CReachingStore, 2>>
      AliasWritesOf;
  /// Of a pointer data member, whatever the unit does with its address
  ///: the instructions of this root
  /// that may write it through another way to its object (which may be the
  /// root's own: `this` kept in a member, a base class pointer): a store into
  /// it through a dereference or an `Any`, or of its type into what can't be
  /// told; a call whose body writes it (writesField); a call without a body
  /// here, or one that isn't known, given or called on what can reach an
  /// object of its class (mayHoldAddressOf); code the IR doesn't lower.
  const llvm::SmallVector<CReachingStore, 2> &objectWrites(const FieldDecl *Field);
  llvm::DenseMap<const FieldDecl *, llvm::SmallVector<CReachingStore, 2>>
      ObjectWritesOf;
  /// Whether the same writes of \p Place (keyWrites) reach \p First and
  /// \p Second: what is loaded from it at both is one value. With
  /// \p bAcrossSuspensions, the writes of what runs while the coroutine is
  /// suspended (CInstruction::bSuspending) aren't of them.
  bool sameWrites(unsigned Place, std::pair<unsigned, unsigned> First,
                  std::pair<unsigned, unsigned> Second,
                  bool bAcrossSuspensions = false);
  /// Whether one of \p Stores is on a way from \p First to \p Second (after
  /// the first, before the second).
  bool writtenBetween(llvm::ArrayRef<CReachingStore> Stores,
                      std::pair<unsigned, unsigned> First,
                      std::pair<unsigned, unsigned> Second);
  /// Whether every pointer \p Place is reached through (the place before
  /// each `Deref` step of its path) has the same writes reaching \p First and
  /// \p Second (sameWrites): the solver's name of what it points to is the
  /// same object at both.
  bool derefsUnchanged(unsigned Place, std::pair<unsigned, unsigned> First,
                       std::pair<unsigned, unsigned> Second);
  /// The block and index of \p Made in the IR.
  std::pair<unsigned, unsigned> positionOf(const CInstruction &Made) const;
  std::optional<bool> bFreshKeys;
  llvm::DenseMap<unsigned, llvm::SmallVector<CReachingStore, 2>> KeyWritesOf;
  llvm::DenseSet<unsigned> KeyEscapes;
  /// Where each place of KeyEscapes has its address used other than as a
  /// call's or construction's operand: the made-new owner proof looks only at
  /// the way from the owner's making to the use (ownerNewAtUse).
  llvm::DenseMap<unsigned, llvm::SmallVector<CReachingStore, 2>> KeyEscapeAt;
  /// Of each call of FreshKeyFunctions the replay met: the one place (of
  /// the solver's value in its state) of the collection it was given, -1
  /// where it isn't one.
  llvm::DenseMap<const CInstruction *, int> FreshCollections;
  /// A by-copy capture \p Made makes (a construction or a store into a
  /// closure's member): records what it is made with (FreshKeyOf).
  void freshKeyCapture(const CInstruction &Made, CState &S);
  /// Of freshKeyCapture in a closure's root: the member a by-copy capture of
  /// this closure that a key is copied from unchanged was made fresh for
  /// (FreshKeyOf of that capture), the same for every such capture; null
  /// when none was met. The key's value followed into a closure made in the
  /// closure the key was given to (R5.5: a lambda that it made, also a
  /// lambda made by that lambda).
  const FieldDecl *FreshEntryMember = nullptr;
  /// Whether freshKeyOrigin may take a capture's entry value without the
  /// collection (freshKeyCapture's question; FreshEntryMember).
  bool bFreshEntryWithoutCollection = false;
  /// Of the phase rows (D1a): a capture \p Made makes (a store into a
  /// closure's member, in the replay): what it is made with, in the closure's
  /// root's names, joined into the closure's seeds (CCaptureCredits::Seeds):
  /// of a by-copy pointer, its value; of a by-reference capture of a
  /// reference, what it designates; of a by-reference capture of a pointer,
  /// what the maker holds in it over the whole root (its OPEN contents: the
  /// closure may run later). A target the closure can't name is dropped.
  void captureSeed(const CInstruction &Made, CState &S);
  /// Of captureSeed, a pointer variable whose address \p Made binds into a
  /// closure's by-reference capture: whether what the closure reads through
  /// it is only what the maker initialized it with: one store into it, its
  /// initialization, and its address given only to closures' by-reference
  /// captures whose roots don't write it (captureBindingRead).
  bool holdsWhole(const CInstruction &Made);
  /// Of captureSeed: \p Of (a place of this maker) in the names of the root
  /// of \p Closure, or none: the maker's own object as the closure's `this`
  /// capture dereferenced, or MakerObject when it doesn't capture `this`; a
  /// variable it captures by reference as `Captured`; a global, a
  /// thread-local, a literal, a source as itself.
  std::optional<CPlace> inClosure(const CPlace &Of, const CXXRecordDecl *Closure);
  /// Whether the root makes a key fresh for \p Member and removes from it
  /// (the entries rule's question, removesFromMember, with the rows on).
  bool freshKeyRoot(const FieldDecl *Member);
  llvm::DenseMap<const FieldDecl *, bool> FreshKeyRoots;

  // `DMibReturnsPart` (CONTRACTS.md §2.9 (2), SOLVER.md §9e): what a `return`
  // gives, proven `partOf` the root the function declares, on value forms
  // alone, form by form as the old engine accepted them.
  /// The function whose returns are judged.
  const FunctionDecl *PartFunction = nullptr;
  /// What a `return` gives: the value a root slot parameter of the VALUE
  /// reading holds (partSlotValue), or a part (partProven), or of a class
  /// result by value a handle (partHandle).
  bool partReturned(const COperand &Operand);
  /// \p Operand designates, or points to, the root or a part of it by
  /// containment: null; a place rooted at a root reference parameter, `This`
  /// of the object form (the explicit object too) or `This.Member` of the
  /// member form, then members that aren't `mutable` or references, bases
  /// and array elements; of a register every definition: a load of a root
  /// pointer parameter never pointed elsewhere, of a local proven by all its
  /// stores, of a local reference's binding; a member step (of the member
  /// form, Member of exactly the object, partObject), a base, an element,
  /// `*`, `&`, a pointer stepped by a number that doesn't name a whole object
  /// (partWhole) and may not be null there (partNullStepped), a
  /// conditional's arms (not a lambda's result), a conversion to a base or
  /// adding const, a call that gives a part (partCall).
  bool partProven(const COperand &Operand, CProofs &Seen);
  bool partPlace(unsigned Place) const;
  bool partLoaded(const COperand &Designated, CProofs &Seen);
  /// The local \p Place is proven by all its stores, by partProven.
  bool partLocal(unsigned Place);
  std::optional<llvm::DenseSet<unsigned>> PartLocals;
  const llvm::DenseSet<unsigned> *AssumedPartLocals = nullptr;
  /// \p Operand may point to a whole object, not into an array (through
  /// every spelling the lowering normalizes): `this`, the address of a
  /// variable or of a member that isn't an array, `&*` of one, any arm of a
  /// conditional (a comma, a statement expression, a lambda called in place)
  /// that is one, a conversion to a base or adding const of one, a local or a
  /// temporary a reference extends holding one or whose values can't be told.
  bool partWhole(const COperand &Operand, llvm::DenseSet<unsigned> &Seen);
  /// \p Operand, a pointer a step by a number is applied to, may be null
  /// there: null; any arm of a conditional (a comma, a statement expression,
  /// a lambda called in place) that may be, of a GNU `?:` both; a pointer
  /// conversion of one; a step of zero of one; `&*` of one; a
  /// load of a local or of a temporary a reference extends, by the stores
  /// that reach the load (the reaching-stores pass; of a local it doesn't
  /// track, every store), one of which may be. A stepped null is neither
  /// null nor a part (CONTRACTS.md §2.9 (2)); a step of zero is no step.
  bool partNullStepped(const COperand &Operand, llvm::DenseSet<unsigned> &Seen);
  /// \p Operand designates exactly the object of the function (`This`, its
  /// bases, the explicit object, a local pointer or reference made only from
  /// those): what Member of the member form is named on.
  bool partObject(const COperand &Operand, llvm::DenseSet<unsigned> &Seen);
  /// The call or construction \p Made that defines \p Operand gives a part:
  /// a recognised move or forward of one; a `DMibReturnsPart` callee given
  /// parts (§2.9 (3): the PLACE class a part, the VALUE class the root's own
  /// handle, BOTH both); `*` or `->` of an iterator that is a handle
  /// (partHandle); a recognised accessor of a declared owner that is a part,
  /// given nothing that can give an element back.
  bool partCall(const CInstruction &Made, const COperand &Operand,
                CProofs &Seen);
  /// \p Operand is the root parameter itself, an iterator or a handle by
  /// value or by reference to const that the body neither changes nor gives
  /// where it can be (partUnchanged), a copy or move of one (of an iterator
  /// or a class that can refer, not an owner), a local copy of one, or a call
  /// that gives a part.
  bool partHandle(const COperand &Operand, CProofs &Seen,
                  const CInstruction *Via = nullptr);
  /// The value a root slot parameter of the VALUE reading holds, `return
  /// _Slot;`, `return *_Slot;`, `return *_pSlot;`: a reference or a pointer
  /// to a pointer to const, that the body doesn't change; only as the whole
  /// operand of the return.
  bool partSlotValue(const COperand &Operand);
  /// \p Declared is a parameter of the function declared `DMibReturnsPart`.
  bool partRootParameter(const Decl *Declared) const;
  /// \p Declared is the explicit object parameter of the function, by
  /// reference.
  bool partExplicitObject(const Decl *Declared) const;
  /// Nothing in the root changes the object \p Place (a by-value parameter or
  /// local, or what a parameter refers to): no store or construction into it
  /// or a part of it (but \p Initializer), no view of it given to what can
  /// change it (a parameter that isn't a reference or pointer to const, the
  /// object of a member function that isn't const), no const removed from
  /// it, no closure or unknown code given it.
  /// The root pointer parameter \p Place is never pointed elsewhere.
  bool partParameterKept(unsigned Place);
  bool partUnchanged(unsigned Place, const CInstruction *Initializer = nullptr,
                     const CInstruction *Via = nullptr);
  // `DMibNotGivenBack` (CONTRACTS.md §2.3 "Usability on real actors",
  // SOLVER.md §9g): what a `return` gives is derived from nothing in G(p),
  // the places rooted at what the parameter p refers to or points to and
  // every value loaded from them, transitively, on value forms alone.
  /// The parameter p whose G(p) is judged.
  const ParmVarDecl *NotGivenBackOf = nullptr;
  /// \p Operand's value is derived from nothing in G(p): null, a number, a
  /// function; the address of a place that isn't in G(p) (ownPlace); of an
  /// object by value, its contents (ownContent); of a register every
  /// definition: a load of what is own (ownLoaded), a member, base or element
  /// step, `*` or `&` of what is own, a pointer stepped by a number, a
  /// conditional's arms (a lambda called in place too), any pointer
  /// conversion and any computation of what is own (an integer round trip
  /// keeps what it is made from), a default argument, a call or
  /// construction whose result is own (ownCall).
  bool ownProven(const COperand &Operand, CProofs &Seen);
  /// The place \p Place isn't in G(p): not rooted at what p refers to, and
  /// not reached through a pointer whose value isn't own.
  bool ownPlace(unsigned Place, CProofs &Seen);
  /// What the place \p Place holds is own: it is own, isn't p's own object
  /// (a parameter by value holds the argument's value), and its object is
  /// proven by all its writes (ownObject: a local or temporary whose address
  /// is never taken, by its own; every other place, memory, by all the
  /// writes into memory).
  bool ownContent(unsigned Place, CProofs &Seen);
  /// What reading the place(s) \p Designated designates gives is own.
  bool ownLoaded(const COperand &Designated, CProofs &Seen);
  /// The result (or the object made) of the call or construction \p Made is
  /// own: a recognised move or forward of what is; a callee whose result
  /// can't refer (an ordering, a bool, a number); else every argument and
  /// the object own, or bound to a parameter of the callee declared
  /// `DMibNotGivenBack` (an indirect call: every argument own).
  bool ownCall(const CInstruction &Made, CProofs &Seen);
  /// Every argument of \p Made and its object own, or bound to a parameter
  /// of the callee declared `DMibNotGivenBack`.
  bool ownArguments(const CInstruction &Made, CProofs &Seen);
  /// The object whose root place is \p Root is proven own by all its
  /// writes: the greatest set of the root's tracked objects in which every
  /// write (a store's value, a call or construction made into it) is own,
  /// decided once per parameter. MEMORY (MemoryObject) is own: each write
  /// into it of what isn't own is reported where it is made (kept), so what
  /// is read from it gives nothing back without a report.
  bool ownObject(unsigned Root);
  static constexpr unsigned MemoryObject = ~0u - 1;
  /// The object \p Place's writes are counted for: its root place when that
  /// is a local or temporary whose address is never taken (EXACT), or the
  /// result's object (judged at each return); else memory.
  unsigned ownObjectOf(unsigned Place) const;
  /// The writes of the root into memory, where the caller can read what is
  /// written after the call (a store, what a call or construction makes
  /// there or can write through a view it is given, a thrown value, what
  /// unknown code is given), each judged own (the Kept row): reported at
  /// the write otherwise.
  void kept(const CInstruction &Instruction);
  /// Whether the write \p Write is own; of one that isn't, the operand
  /// reported (\p iOperand, ~0u: the instruction).
  struct COwnWrite;
  bool ownWrite(const COwnWrite &Write, unsigned &iOperand);
  /// The parameters of the root's function declared `DMibNotGivenBack`
  /// whose rows run: its own body, not a lambda's or a default's.
  llvm::SmallVector<const ParmVarDecl *, 1> notGivenBackParameters() const;
  /// Judges G(p) of \p Parameter from here on.
  void ownOf(const ParmVarDecl *Parameter);
  /// Each write of the root by the object it writes: the instruction, and of
  /// a store the value stored.
  struct COwnWrite {
    const CInstruction *Made = nullptr;
    const COperand *Value = nullptr;
    /// Through a view the call or construction Made is given.
    bool bThrough = false;
  };
  std::optional<llvm::DenseMap<unsigned, llvm::SmallVector<COwnWrite, 2>>>
      OwnWrites;
  /// The writes into memory, by the instruction that makes them.
  std::optional<
      llvm::DenseMap<const CInstruction *, llvm::SmallVector<COwnWrite, 1>>>
      KeptWrites;
  std::optional<llvm::DenseSet<unsigned>> OwnObjects;
  const llvm::DenseSet<unsigned> *AssumedOwn = nullptr;

  // `DMibKeepsGivenFunction` (CONTRACTS.md §2.6, SOLVER.md §9h): every use
  // of the kept parameter's value in the annotated function's own body,
  // followed on the IR's def-use alone: through a recognised move or forward, a copy or
  // move into a temporary of the full expression (a by-copy capture of a
  // lambda called in place), a derived-to-base step, an address formed for
  // a reference's binding, a load; consumed by a callee that vouches (C1, the
  // vouching resolver of §5.4) or by a call awaited in the same full
  // expression (C2); every other use let go.
  /// How a value that carries Kept(f) is held: the value itself (a loaded
  /// callable, a temporary object), the places of a glvalue, or an address
  /// (what a reference is bound to; given to anything but a reference, the
  /// address taken).
  enum class EKept : uint8_t { Value, Places, Address };
  /// What a use of Kept(f) is.
  enum class EKeptUse : uint8_t { Ignore, Gives, Consumed, LetGo };
  struct CKeptState {
    const ParmVarDecl *Parameter = nullptr;
    /// The rule: `DMibKeepsGivenFunction` or `DMibRunsGivenFunctionInPlace`
    /// (only the uses that consume it differ).
    EAnnotation Rule = EAnnotation::KeepsGivenFunction;
    /// Whether what starts from the parameter is a keeper (keeperOriginOf).
    bool bKeeper = false;
    /// The places that hold Kept(f): the parameter (its coroutine's copy in
    /// the frame), the temporaries a looked-through copy makes, the by-copy
    /// captures of it in closures called in place.
    llvm::SmallVector<unsigned, 4> Places;
    /// Of Places, those a looked-through copy constructs.
    llvm::DenseSet<unsigned> Copies;
    /// Every use is let go (a by-reference capture followed in the root of a
    /// closure that is a coroutine).
    bool bLetGo = false;
    llvm::DenseMap<unsigned, EKept> Registers;
  };
  /// Of each instruction, the operands at which Kept(f) of a parameter is
  /// let go (CalleeOperand: the callee; TargetOperand: the target).
  std::optional<llvm::DenseMap<
      std::pair<unsigned, unsigned>,
      llvm::SmallVector<std::tuple<unsigned, const ParmVarDecl *, EAnnotation>,
                        1>>>
      KeptLetGo;
  static constexpr unsigned CalleeOperand = ~2u;
  /// The closures called in place in the root, by their temporary.
  llvm::DenseSet<std::pair<const void *, unsigned>> KeptInPlace;
  /// The objects a default argument of a class type makes (a `default`'s
  /// target), given as an argument after what a copy copies.
  llvm::DenseSet<unsigned> KeptDefaultObjects;
  /// Decides KeptLetGo once per root (and reports what has no instruction:
  /// a coroutine taking the parameter by reference, at the parameter; a
  /// local reference bound to it, where it is bound).
  void keptUses();

  // The members that never change (CONTRACTS.md §2.1, §2.2, list A; SOLVER.md
  // §9j): a FOLLOWING of the views of each such member over the IR's def-use,
  // each use classified by the instruction it is an operand of.

  /// What a view of a member that never changes is: what designates the
  /// member or a part of it by containment (an object), points into it (a
  /// pointer), or is a handle into it (a class by value a non-const accessor
  /// with a const twin of a declared owner gives: A3, A5).
  enum class EFixedView : uint8_t { Object, Pointer, Handle };
  struct CFixedView {
    const FieldDecl *Member = nullptr;
    EFixedView Kind = EFixedView::Object;
    /// The object the member is of is `This` (past base steps only): a
    /// constructor or the destructor of its class acts on it.
    bool bThis = false;
    /// Const by C++'s types where it is formed (a const member, a part
    /// reached through one, a conversion to const): only a cast that takes
    /// the const away can change the member through it.
    bool bConst = false;
    /// Formed by a cast that takes const away.
    bool bCast = false;
    bool operator==(const CFixedView &Other) const {
      return Member == Other.Member && Kind == Other.Kind &&
             bThis == Other.bThis && bConst == Other.bConst &&
             bCast == Other.bCast;
    }
  };
  struct CFixedFinding {
    unsigned Position;
    const FieldDecl *Member;
    CRowFinding::EKind Kind;
    const Stmt *At;
    /// Of a default member initializer a constructor runs: its member (the
    /// finding is the initializer's, once, where it is written).
    const FieldDecl *Default = nullptr;
  };
  /// Of each instruction, what it changes (Changed, also a view that leaves)
  /// or which holder of a member it replaces (HolderChanged).
  std::optional<llvm::DenseMap<std::pair<unsigned, unsigned>,
                               llvm::SmallVector<CFixedFinding, 1>>>
      FixedFound;
  /// Decides FixedFound once per root.
  void fixedUses();
  /// Whether \p Operand designates, or points to, `This` itself (past base
  /// steps), also through the locals the lowering names (PeeledLocals).
  bool fixedThis(const COperand &Operand, llvm::DenseSet<unsigned> &Seen);
  /// Of a member \p Member a const-removing cast's operand \p Operand is
  /// traced to: whether every place naming it that the operand's expression
  /// is made from (its registers' operands, to any depth) is on `This`, and
  /// there is one.
  bool fixedTracedThis(const COperand &Operand, const FieldDecl *Member);
  /// What a use of a handle object (or of a value that designates it: its
  /// address, a reference to it, a base subobject of it) at \p Position of
  /// \p Made is, by the closed list of the handle's trusted operations
  /// (CONTRACTS.md §2.2 A5; fix list 16).
  enum class EHandleUse : uint8_t {
    /// On the list, and it gives nothing that designates the handle: its
    /// own `*`, `->`, `[]` (what they give is followed as a view of what the
    /// handle is into), a comparison, its making, its end.
    Trusted,
    /// On the list, and its result designates the handle too: its address,
    /// a dereference, a base subobject, a conditional of it, a conversion
    /// that keeps designating it, a recognised move, a step that gives a
    /// reference to it.
    Gives,
    /// On the list when the object it makes (the instruction's target) is
    /// itself a handle object used only by trusted operations: a copy or a
    /// move constructor, a step that gives a handle by value.
    Copies,
    /// Anything else: the handle is not followed.
    Untrusted,
  };
  EHandleUse handleUse(const CInstruction &Made, unsigned Position) const;
  /// What the result of a trusted operation of a handle (its `*`, `->`,
  /// `[]`, a step, a const member function or conversion without
  /// parameters) is, by its type (fix list 18; one case per class of type).
  enum class EHandleResult : uint8_t {
    /// A pointer or reference into what the handle designates (the element
    /// or a part of it): a view of it.
    View,
    /// A pointer or reference to the handle itself.
    Self,
    /// The handle's own class by value: a copy, followed under the same
    /// list.
    Copy,
    /// A scalar that isn't a pointer (a bool, a number, an enumerator).
    Read,
    /// Anything else: another class by value (a proxy, another handle
    /// class, a struct), a pointer to a pointer, a pointer or reference to
    /// what the handle is made of (a base of it, what it holds by value):
    /// the handle is not followed.
    Other,
  };
  EHandleResult handleResultOf(QualType Result, const CXXRecordDecl *Own,
                               const CInstruction &Made) const;
  /// The use a trusted operation that gives \p Result is (handleUse).
  static EHandleUse handleUseOf(EHandleResult Result);
  /// Of \p Candidates (temporaries, locals of a trusted handle type, hidden
  /// iterators: whole objects), those every use of which, and of every
  /// value that designates them, is on the closed list (handleUse): the
  /// handle objects the following may hold a handle in (fix list 16).
  llvm::DenseSet<unsigned>
  fixedHandles(const llvm::DenseSet<unsigned> &Candidates) const;
  /// The places followed as A5 says (design (b)): the locals the lowering
  /// names (PeeledLocals), the locals of a trusted handle type the cells
  /// pass leaves EXACT and every use of which is a trusted operation of the
  /// handle (fixedHandles), and the hidden iterators of a range-based `for`
  /// (A6: an iterator of the range, stepped by the language only).
  llvm::DenseSet<unsigned> FixedFollowed;
  /// The handle objects a handle may be followed in (fixedHandles).
  llvm::DenseSet<unsigned> FixedHandles;
  /// The initializing stores of the followed locals, by place.
  llvm::DenseMap<unsigned, llvm::SmallVector<const CInstruction *, 1>>
      FixedInitializers;
  /// Each finding once: the instruction, the operand, the kind, the member.
  llvm::DenseSet<std::tuple<unsigned, unsigned, unsigned, unsigned,
                            const FieldDecl *>>
      FixedDone;
  /// Where a finding of the rule is: the function, member or variable, and
  /// whether in a lambda in it (1) or in an initializer (2). The call
  /// operator of a generic lambda is a body named so, or with
  /// \p bGenericInEnclosing the function it is written in (the phase rule's
  /// name).
  void fixedWhere(const CInstruction &Made, const NamedDecl *&Where,
                  unsigned &WhereKind, bool bGenericInEnclosing = false) const;
  /// Whether \p Operand holds Kept(f) of \p State, and how; \p bPart: it
  /// names a part of such a place (a member, an element), a use let go.
  std::optional<EKept> keptOperand(const CKeptState &State,
                                   const COperand &Operand, bool &bPart) const;
  /// What the use of Kept(f) of \p State at \p Position of \p Made is;
  /// of one that gives it on, what it gives is added to \p State.
  EKeptUse keptUse(CKeptState &State, const CInstruction &Made,
                   unsigned Position, EKept How, bool bCoroutine);
  /// A copy of Kept(f) by \p Made (a looked-through construction, a store of
  /// a scalar): into a temporary of the full expression, or into the by-copy
  /// capture of the parameter itself of a closure called in place (judged by
  /// its uses in the closure's body), it holds Kept(f) in turn; into anything
  /// else it is let go there.
  EKeptUse keptCopy(CKeptState &State, const CInstruction &Made);
  /// C1: whether the callee of the call or construction \p Made vouches for
  /// Kept(f) given as its operand \p k.
  bool keptVouched(const CKeptState &State, const CInstruction &Made,
                   unsigned k, EKept How);
  /// Of `DMibRunsGivenFunctionInPlace`: whether the call or construction
  /// \p Made gives Kept(f), its operand \p k, to a parameter declared the same
  /// (a direct or virtual call, not an actor call).
  bool keptInPlaceGiven(const CInstruction &Made, unsigned k, EKept How) const;
  /// C2: whether \p Made, a call of Kept(f), is awaited in the same full
  /// expression in a coroutine, what is awaited of one of FutureTypes.
  bool keptAwaited(const CInstruction &Made, bool bCoroutine) const;
  void report(CRowFinding::EKind Kind, const CInstruction &Instruction,
              unsigned iOperand, const NamedDecl *Declared,
              std::optional<EAnnotation> Rule = std::nullopt);
  /// An object as the IR reaches it, for the rows of DMibActorEntryCleared: a
  /// static place's root, then its steps and the operations on registers
  /// that reach it from there (`field`, `base`, constant `elem`, `deref`,
  /// `load`, `addr`, and the pointer conversions that keep designating the
  /// object); two operands are the same object when their accesses are
  /// equal and no slot they load is written between them.
  struct CAccess {
    ERoot Root = ERoot::Local;
    const void *Anchor = nullptr;
    unsigned Context = 0;
    /// Kind (an EStep, or Load, Deref, Addr below), declaration, index.
    llvm::SmallVector<std::tuple<int, const Decl *, int>, 6> Steps;
    /// The static places loaded on the way (a slot written between two
    /// uses makes them different objects).
    llvm::SmallVector<unsigned, 2> Slots;
    static constexpr int Load = 100, Deref = 101, Addr = 102;
    bool operator==(const CAccess &Other) const {
      return Root == Other.Root && Anchor == Other.Anchor &&
             Context == Other.Context && Steps == Other.Steps;
    }
  };
  /// The access of \p Operand (none where it isn't one of the closed list).
  std::optional<CAccess> accessOf(const COperand &Operand, int Depth = 0) const;
  /// Whether every instruction that makes the value \p Value (through the
  /// conversions and steps that keep it, the conditional move's arms, and
  /// each store into a local it is loaded from) runs in the synchronous step
  /// of the instruction at \p iBlock, \p iIndex: no way from it to that
  /// instruction passes a suspension (without passing it again). Null and
  /// numbers are made by nothing; what can't be told isn't in the step.
  bool lookedUpInStep(const COperand &Value, unsigned iBlock, unsigned iIndex);
  /// The removal from \p Member at the instruction \p iIndex of block
  /// \p iBlock: each pointer declared DMibActorEntryCleared of it must be
  /// cleared in its synchronous step (removalCleared); reported otherwise.
  void verifyRemoval(unsigned iBlock, unsigned iIndex, const FieldDecl *Member,
                     bool bThroughMoves = false);
  /// THE CLEARED POINTERS: the phase rows' removals are the removal events
  /// the pointers declared DMibActorEntryCleared are verified against, before
  /// the phase filter (also where the phases allow it): a change of \p Member
  /// at \p Made (\p bOwn: on the own object; \p Whole: of a holder ended or
  /// replaced as a whole, which ends the pointers it holds with the entries),
  /// but in the constructor or destructor of its class on its own object.
  void entriesCleared(const CInstruction &Made, const FieldDecl *Member,
                      bool bOwn, QualType Whole, bool bLocal = false);
  llvm::DenseSet<std::pair<const CInstruction *, const FieldDecl *>>
      ClearedDone;
  /// THE PHASE FLAGS OF A HOLDER: the solver's place \p Place, which \p Made
  /// moves out
  /// (\p bMovedOut: bound to a parameter of rvalue-reference type), makes
  /// again where it is (a placement: the reserved placement `new`, the
  /// placement functions) or ends by `delete`, as an object of \p Of (the
  /// class the instruction takes it as; none: the place's own): when it
  /// holds a data member declared DMibActorPhaseFlag (phaseHeldFlags, the
  /// definition the phase flags' rule shares), the first of them is taken or
  /// overwritten there: reported once per flag at the instruction (a call
  /// given two holders, each), with the texts of that rule. What it is
  /// reached through is what the solver follows (an accessor's result, an
  /// alias, a pointer). A temporary whose lifetime a reference extends is a
  /// local. An end through a virtual destructor ends the whole object: of a
  /// base, the derived object the place is of, and of a place whose own class
  /// holds no flag, a class of the unit that derives from it and holds one
  /// (CFlagSinkRecord::HolderBases). \p Place ~0u: what can't be told, of
  /// an instruction that takes it as \p Of (designatedHolder).
  void entriesFlag(const CInstruction &Made, unsigned Place,
                   const CXXRecordDecl *Of, bool bMovedOut);
  /// Of genericRoot, in a closure's root: whether what \p Changed is rooted
  /// at entered the closure with a declared type written with a template's
  /// parameter (a capture of a variable so declared, a parameter): only that
  /// is generic in a closure written in a template's instantiation.
  bool closureEntryDependent(const CPlace &Changed) const;
  /// Whether \p Place is the own object's, in a listed collection's or an
  /// owner's own code (CFunctionIR::bListedOwnCode): anything but what enters
  /// it as an argument (a parameter's referent or pointee, also captured by a
  /// closure written there) (ESilent::ListedOwnObject).
  bool listedOwnObject(unsigned Place) const;
  /// Of entriesOwnRoot: actorPartParameter of each parameter asked, once.
  mutable llvm::DenseMap<const ParmVarDecl *, bool> ActorParts;
  /// Of entriesFlag: the holder of \p Type's class (as the instruction acts
  /// on it) judged: its first flag reported, once per instruction and flag.
  void entriesFlagOf(const CInstruction &Made, QualType Type,
                     bool bVirtualEnd, bool bMovedOut);
  /// The instructions entriesFlag reported at.
  llvm::DenseSet<std::pair<const CInstruction *, const FieldDecl *>>
      FlagsReported;
  /// The phase rows (EntriesLost): the removals \p Made makes, judged in
  /// \p S, the state before it.
  void entriesLost(const CInstruction &Made, CState &S);
  /// Of the solver's place \p Place: the member declared DMibActorEntries it
  /// is (its last such member, followed only by base, element or `Any`
  /// steps), whether it is on the root's own object (rooted at `This` of a
  /// member function, at a closure's `this` capture, at an explicit object
  /// parameter) and whether only through what it holds by value (no
  /// dereference, no step through what an owner owns).
  const FieldDecl *entriesPlace(unsigned Place, bool &bOwn,
                                bool &bByValue) const;
  /// Whether the phase rows run: a row of EntriesLost (asked once), and
  /// their hand-outs: a row of EntriesHandedOut.
  std::optional<bool> bEntriesRows;
  std::optional<bool> bEntriesHandOuts;
  /// What an operand is to a collection declared DMibActorEntries at an
  /// instruction of the phase rows: a removal (sinks 1 to 3, 8), a
  /// changeable view given to a parameter (a change where given), kept where
  /// it isn't followed (stored, returned, converted to an integer or to other
  /// bytes: a change where formed; given away in a constructor or
  /// destructor), a view or an iterator of it stored into memory (kept as
  /// Kept is, reported as given away: every view is followed or given away
  /// where it is formed), or given away (to what no list follows; in any
  /// function).
  enum class EEntriesHow { Removed, Given, Kept, KeptView, Away };
  /// The finding of \p How at \p Made on the solver's place \p Place, if it
  /// is a member declared DMibActorEntries (entriesPlace) of a class that is
  /// \p Of or derives from it (none: any), and the root may not do that to
  /// it there; reported at \p At (none: the instruction's source).
  /// (\p Key, \p S: of a removal by a key, its operand and the state, for
  /// the fresh-key credit.)
  void entriesFinding(const CInstruction &Made, EEntriesHow How,
                      unsigned Place, const CXXRecordDecl *Of,
                      const Stmt *At = nullptr, const COperand *Key = nullptr,
                      CState *S = nullptr);
  /// The finding of \p How at \p Made of \p Member, on the own object (\p
  /// bOwn) and by value (\p bByValue) as its place \p Place (-1: none
  /// known) tells; the rest as entriesFinding.
  void entriesJudge(const CInstruction &Made, EEntriesHow How,
                    const FieldDecl *Member, bool bOwn, bool bByValue,
                    int Place, const CXXRecordDecl *Of, const Stmt *At,
                    const COperand *Key, CState *S);
  /// A place somewhere in a whole object (a trailing `Any`: an offset into
  /// what a pointer points to; what a cast that takes const away gives of an
  /// object of another class, the solver's `Any` of an unconst view: a
  /// getter's result the solver can't summarize, `{This, unknown}`) that the
  /// instruction takes as a collection's class \p Of it isn't: each member
  /// of that class it holds by value (or through an owner) that the rows
  /// follow, not by value.
  void entriesInside(const CInstruction &Made, EEntriesHow How,
                     unsigned Place, const CXXRecordDecl *Of, const Stmt *At,
                     const COperand *Key, CState *S);
  /// A data member of a collection the rows follow, written at \p Place
  /// (a place of its representation: the member, then a field of its class
  /// or a base's) from outside that class: a removal of the member.
  void entriesRepresentation(const CInstruction &Made, unsigned Place,
                             const Stmt *At);
  /// Of the solver's place \p Place: the member the rows follow whose
  /// representation it is a part of (a data member of the member's class or
  /// of a base of it, then any step but an entry's: a member, a base, an
  /// element, an `Any`, a dereference of its own pointers), with
  /// its own object and by-value path as entriesPlace has them; none from the
  /// code of that class (its own) or of the root's own local by value.
  const FieldDecl *entriesStorage(unsigned Place, bool &bOwn,
                                  bool &bByValue) const;
  /// THE VIEW RELATION OF THE PHASE ROWS (SOLVER.md §9l):
  /// what a sink that takes \p Value through the type \p Through (a
  /// parameter's, a destination's, a result's; null: what can't be told, any
  /// type at any depth) is to a collection the rows follow. The value is a
  /// VIEW of a member M when M's storage (M itself, a base or an element of
  /// an array of it, something inside it, a part of its representation:
  /// entriesPlace, entriesInside, entriesStorage) is one of its places (depth
  /// 0) or is reached from them by loads (depth d: what the places of depth
  /// d - 1 hold), at any pointer or reference depth \p Through has, never
  /// past an entry (an element, its key or value: EntryIndex). Changeable by
  /// the constness along \p Through: at depth d, what its d-th pointee is.
  /// Each changeable view is judged as \p How (from depth \p From: a binding
  /// to an rvalue reference judges depth 0 as a move); a representation's
  /// part as its member, of any class.
  /// Of \p Generic (a callee genericCallee is asked of): the holders, not
  /// the members: each changeable place of an object that holds members the
  /// rows follow, for which \p Generic is generic code, is judged as a holder
  /// (entriesHolder); every place is loaded (a holder's address is judged
  /// nowhere it is stored), an object of a cell kind by its cells, and an
  /// entry of a container of holders is a holder.
  /// (\p GenericIndex: the parameter of \p Generic it is given by, ~0u its
  /// object.) With \p bHolders (a hand-out to code that isn't known, a
  /// keeping or a return): also each changeable place of
  /// an object that holds members the rows follow, not an actor, as a holder.
  void entriesViews(const CInstruction &Made, CState &S, const CValue &Value,
                    QualType Through, EEntriesHow How, const Stmt *At,
                    unsigned From = 0, const FunctionDecl *Generic = nullptr,
                    unsigned GenericIndex = ~0u, bool bHolders = false);
  /// Whether what is stored into \p Place is followed, not kept there: a
  /// local, an element of a local array or a closure's capture the solver
  /// keeps exact, or a local entriesLocalFollowed follows (what is stored
  /// anywhere else is judged at its store).
  bool entriesStoreFollowed(unsigned Place);
  /// Whether \p Place is a by-copy capture member of the root's own closure
  /// object whose makers followed what they stored into it into this body
  /// (CClosureSeeds::ByCopy, FollowsUnnamed): what it holds was judged at no
  /// store, it is judged here where it leaves again.
  bool seededCapture(unsigned Place) const;
  /// Of a store: the member it stores into, when it names its referent
  /// (entriesReferring).
  const FieldDecl *KeptInto = nullptr;
  /// Of the place being judged at a keeping into a closure's capture that
  /// the closure's root follows (closureFollows): the closure's class, which
  /// entriesReport gives its findings (ESilent::FollowedIntoClosure).
  const CXXRecordDecl *DeferredTo = nullptr;
  /// Of DeferredTo: the closure is called where it is made (its body lowered
  /// in this root, which judges what it does: nothing is deferred).
  bool bDeferredInPlace = false;
  /// Of the change being reported: what else its text says
  /// (EChangeDetail; entriesJudge, entriesHolder); of a handle kept where it
  /// isn't followed, the member it is kept in (addHandle); whether a fresh
  /// key's call was met whose entry was never added (entriesFreshKey).
  EChangeDetail ReportDetail = EChangeDetail::None;
  const NamedDecl *ReportHolder = nullptr;
  bool bReportHolderOwner = false;
  const FieldDecl *KeptHandleMember = nullptr;
  bool bFreshNotAdded = false;
  /// Of the views judged at a capture by reference of a local (what the
  /// stores reaching the capture put into the local): their depth d is the
  /// depth d + 1 of what the capture binds (the local's address), as
  /// closureFollows counts it.
  unsigned CaptureContentShift = 0;
  /// Of DeferredTo: only when the closure doesn't leave either
  /// (CRowFinding::bFollowedIfStays).
  bool bDeferredIfStays = false;
  /// Of a store into a pointer
  /// local after the one closure that captures it by reference (a closure
  /// that leaves) captured it: the closure's class and the local; what is
  /// stored is followed into the closure's body (closureFollows).
  const CXXRecordDecl *StoreCapturedInto = nullptr;
  const VarDecl *StoreCapturedLocal = nullptr;
  /// (The eighth review's F2) Of a capture of an object of class type
  /// \p Made makes (a by-reference binding, a by-copy construction): the
  /// handles the object is, seeded for the closure's root in its names
  /// (CClosureSeeds::Handles).
  void captureHandleSeed(const CInstruction &Made);
  /// Of a closure's root: makes the handles its makers seeded its captured
  /// objects with (CClosureSeeds::Handles) handles here; whether any.
  bool seedCapturedHandles(const CInstruction &Made);
  /// Of a use \p Made of the handle \p Handle through \p Place: the closure
  /// whose root its findings are followed into, a capture seeded with it
  /// (by reference: bound into it, \p bIfStays; by copy: the closure object
  /// that holds the copy used); null of any other use.
  const CXXRecordDecl *capturedHandleClosure(const CInstruction &Made,
                                             unsigned Place, int Handle,
                                             bool &bIfStays);
  /// Of the store being judged, when it stores into a local of the maker the
  /// root's closure captures by reference (closureOutParameter): the
  /// closure's class and the local, which entriesReport gives its findings
  /// (ESilent::ClosureOutParameter).
  const CXXRecordDecl *OutParameterOf = nullptr;
  const VarDecl *OutParameter = nullptr;
  /// Of \p Made, a store: the closure's class when the root is a closure's
  /// call operator and \p Made stores into the variable itself of a local
  /// of its maker (not a reference) it captures by reference; \p Variable
  /// the local.
  const CXXRecordDecl *closureOutParameter(const CInstruction &Made,
                                           const VarDecl *&Variable);
  /// Whether the closure objects' uses of this root were recorded
  /// (closureUses).
  bool bClosureUsesScanned = false;
  /// Records, once per root, how the root uses closure objects
  /// (CCaptureCredits::ClosureUses).
  void closureUses();
  /// Of a keeping \p Made (a store) of \p Place at depth \p Depth of what it
  /// stores: the closure's class when \p Made stores into a capture member
  /// of a lambda and the closure's root names \p Place: the `this` capture
  /// (the object itself), a by-copy pointer capture or a by-reference
  /// capture of a reference (depth 0), a by-reference capture of a pointer
  /// (depth 1: what it points to), each as captureSeed seeds the closure
  /// with it (inClosure gives its name there); else null.
  const CXXRecordDecl *closureFollows(const CInstruction &Made, unsigned Place,
                                      unsigned Depth, bool &bInPlace);
  /// Whether \p Made binds the address \p Operand of a variable into a
  /// closure's by-reference capture of it whose roots don't write it (D1b,
  /// CDefaultSolutions::closureWrites): a read of the variable.
  bool captureBindingRead(const CInstruction &Made, const COperand &Operand);
  /// Whether \p Place is a member that, read on the own object itself, is
  /// the own actor (ownActorDeclaration Member or NamedMember): the same
  /// object whenever it is read.
  bool ownActorMemberRead(unsigned Place) const;
  /// Whether \p Place is the own object's unique owner (OwnerTypes, of the
  /// unique kind: its pimpl's `mp_pInternal`) read on the own object itself:
  /// the same object across suspensions as ownActorMemberRead's (R5 (6)).
  bool ownUniqueOwnerRead(unsigned Place) const;
  /// Of a closure's root: whether the pointer \p Variable it captures by
  /// reference holds only the own object: its seed is everything it can
  /// hold (CClosureSeeds::holdsReplaces) and each of its places is the own
  /// object itself, or what a member that is the own actor read on it
  /// points to (ownActorMemberRead).
  bool heldOwnObject(const VarDecl *Variable) const;
  /// Whether \p Place is the root's own local or temporary by value (made and
  /// ended in it: its members are its own).
  bool entriesOwnLocal(unsigned Place);
  /// Of an owner \p Owner: whether it owns its own at the instruction being
  /// judged (Solver.ownerOwnsOwn: made from a new object), checked AT THE
  /// USE for a frame owner: no write of it reaches the instruction but its
  /// making from a new object (an assignment, a call given it by a changeable
  /// reference or pointer, the freshKeyIndex's writes; its address kept where
  /// that index doesn't see it: not proven).
  bool ownerNewAtUse(unsigned Owner);
  /// A judgement of the phase rows at \p Made that ends without a report,
  /// for \p Reason (the closed list ESilent, each with its proof
  /// obligation): recorded where the check asks (CCaptureCredits::Silences).
  /// Every exit of the judging functions passes one, reports, or hands the
  /// judgement on (silent-exit-lint.py).
  void silent(ESilent Reason, const CInstruction &Made);
  /// The collection \p Place is an entry of (the one its last entry step is
  /// of), or \p Place itself.
  unsigned entryCollectionOf(unsigned Place) const {
    for (int Up = static_cast<int>(Place); Up >= 0;
         Up = Solver.parentOf(static_cast<unsigned>(Up)))
      if (const CPlace &Each = Solver.place(static_cast<unsigned>(Up));
          !Each.Path.empty() && Each.Path.back().Kind == EStep::Element &&
          Each.Path.back().Index == EntryIndex &&
          Solver.parentOf(static_cast<unsigned>(Up)) >= 0)
        return static_cast<unsigned>(Solver.parentOf(static_cast<unsigned>(Up)));
    return Place;
  }
  /// entriesHolder of \p Place with only the held members \p Classes
  /// declare (HolderClassesOnly).
  /// A place whose type can't be told judged at \p Made: in a followed
  /// collection's storage (entriesStorage) that collection's judgement,
  /// else silent (TypelessPlace).
  void entriesTypeless(const CInstruction &Made, EEntriesHow How,
                       unsigned Place, const Stmt *At);
  void entriesHolderOf(llvm::ArrayRef<const CXXRecordDecl *> Classes,
                       const CInstruction &Made, EEntriesHow How,
                       unsigned Place, const Stmt *At);
  /// Whether \p Place is reached through a pointer loaded from memory (not a
  /// pointer parameter's, an owner's, or the own object's): a holder there
  /// was judged where its address was kept (entriesViews).
  bool loadedHolder(unsigned Place) const;
  /// The object whose \p Member is the innermost step naming it on \p
  /// Place's path (-1: none, or the member is a root's).
  int memberObjectOf(unsigned Place, const FieldDecl *Member) const {
    for (int Up = static_cast<int>(Place); Up >= 0;
         Up = Solver.parentOf(static_cast<unsigned>(Up)))
      if (const CPlace &Each = Solver.place(static_cast<unsigned>(Up));
          !Each.Path.empty() && Each.Path.back().Kind == EStep::Field &&
          Each.Path.back().Declaration == Member)
        return Solver.parentOf(static_cast<unsigned>(Up));
    return -1;
  }
  /// The function \p Made, a call, calls (entriesLost's resolution).
  const FunctionDecl *calledFunction(const CInstruction &Made, CState &S,
                                     const FunctionDecl *Declared,
                                     bool &bUnknown);
  /// An exit of a judging function after its judgement was handed on to
  /// the functions it called (which report or pass their own reason): the
  /// lint's mark of such an exit; it does nothing.
  static void handedOn() {}
  /// The finding \p Kind at \p Made of \p Member, at \p At (none: the
  /// instruction's source).
  void entriesReport(const CInstruction &Made, CRowFinding::EKind Kind,
                     const FieldDecl *Member, const Stmt *At = nullptr,
                     EEntriesHow How = EEntriesHow::Removed);
  /// What the report's text of a change at \p Made, judged as \p How, says
  /// happened (EHandOut: how the view leaves, by the instruction that makes
  /// the hand-out), and what a removal is reached through (one defect, one
  /// report), into \p Finding.
  void entriesHandOut(const CInstruction &Made, EEntriesHow How,
                      CRowFinding &Finding) const;
  /// The local variable whose pointer \p Operand is loaded from and
  /// dereferenced (`p->f_Clear()`: `p`), or null.
  const VarDecl *throughLocal(COperand Operand) const;
  /// The local a conversion's value is stored into,
  /// whose address isn't used and whose value only conversions back read;
  /// else null.
  const VarDecl *convertedInto(const CInstruction &Converted) const;
  /// The uses of \p Local's address: captured by
  /// reference by a closure that leaves, or leaving otherwise (given to a
  /// call, the function \p Via; kept, converted).
  void localAddressUses(const VarDecl *Local, bool &bCaptured, bool &bEscapes,
                        const NamedDecl *&Via) const;
  /// THE HOLDERS OF THE PHASE ROWS (sinks 3 to 6): the
  /// finding of \p How at \p Made on the solver's place \p Place, an object
  /// that holds members declared DMibActorEntries (phaseHeldEntries: a holder
  /// by value or through an owning pointer, or a container of holders by its
  /// elements), of the class \p Of (or one related to it, or an owner of
  /// one; none: any), of each member it holds. Not the root's own local or
  /// temporary (made and ended in it), nor in code instantiated with the
  /// holder's type (generic code: its caller's use of the holder is judged),
  /// but the own object of an actor's member function. The own object and
  /// by value are told of the holder's whole place.
  void entriesHolder(const CInstruction &Made, EEntriesHow How,
                     unsigned Place, const CXXRecordDecl *Of, const Stmt *At,
                     bool bElementsOnly, bool bEnds, bool bHeldOnly = false);
  /// Whether the place path \p Path (from its first step \p First, to
  /// before \p End) of the root's own object starting at a class
  /// \p Class (\p bThisItself: `this` itself) stays on the own object, and
  /// whether by value (entriesPlace's walk of the steps).
  /// Whether the root of \p Made is the root's own object (a function's or a
  /// default initializer's `this`, a closure's `this` capture or a capture
  /// the maker proves it, the explicit object, a parameter the shared
  /// predicate's declaration part accepts), with the step its path to the
  /// object's members starts at, whether it is `this` itself and its class.
  /// The class whose object the root makes or ends on `This`: of a
  /// constructor or the destructor, its class; of a default member
  /// initializer's root, the member's (it runs in a constructor). Null
  /// otherwise.
  const CXXRecordDecl *madeClass() const;
  bool entriesOwnRoot(const CPlace &Made, size_t &First, bool &bThisItself,
                      const CXXRecordDecl *&Class) const;
  /// Whether \p Made is the object the root's member function was called on
  /// itself (`this`, a closure's `this` capture of it), or a base of it.
  bool ownObjectItself(const CPlace &Made) const {
    size_t First = 0;
    bool bThisItself = false;
    const CXXRecordDecl *Class = nullptr;
    return entriesOwnRoot(Made, First, bThisItself, Class) && bThisItself &&
           llvm::all_of(llvm::ArrayRef<CStep>(Made.Path).drop_front(First),
                        [](const CStep &Step) {
                          return Step.Kind == EStep::Base;
                        });
  }
  void entriesOwnPath(const CPlace &Made, size_t First, size_t End,
                      bool bThisItself, const CXXRecordDecl *Class,
                      bool &bOwn, bool &bByValue) const;
  /// Whether a change of the object at \p Place, of type \p Type, is generic
  /// code's change of what it was given: the place is
  /// rooted at a parameter (what it refers to, what it points to as the
  /// function starts, a closure's by-reference capture of one) or the object,
  /// for which genericParameter holds of a holder class of \p Type
  /// (holderClasses), reached along that type's own structure (every pointer
  /// it is reached through stored in a member a template declares with a
  /// dependent type, dependentMember): judged at the callers instead.
  bool genericRoot(unsigned Place, QualType Type) const;
  /// The type of the object at \p Place as a holder: of an entry of a
  /// container (an entry step), the container's element (elementTypesOf),
  /// so that an element of a container of holders is a holder wherever
  /// holders are judged; else
  /// the place's own.
  QualType holderTypeOf(unsigned Place) const;
  /// Of a call of \p Callee given an object of \p Type by its parameter
  /// \p Index (~0u: its object): the holder classes of the object, not an
  /// actor's, for which genericParameter holds (the other side of
  /// genericRoot), into \p Classes; whether there is one.
  bool genericCallee(const FunctionDecl *Callee, unsigned Index, QualType Type,
                     llvm::SmallVectorImpl<const CXXRecordDecl *> &Classes) const;
  /// The holder classes of an object of \p Type that generic code given it
  /// is generic in (genericRoot and genericCallee, the one set): the classes
  /// holderClasses gives, and of a listed container or an owner of OwnerTypes
  /// the classes of its elements that hold members the rows follow.
  void genericHolders(QualType Type,
                      llvm::SmallVectorImpl<const CXXRecordDecl *> &Held,
                      bool bReferent = true) const;
  /// Of entriesHolder: when set, only the held members these classes declare
  /// (the classes a generic callee is generic for at a call, C1).
  /// Of entriesHolder's object that an owner refers to (its OwnerRefers
  /// place, which may have no type): the type the owner owns.
  QualType HolderReferredType;
  /// Of entriesHolder: the owners' places whose referents are being judged,
  /// the outermost first (the recursion through what owners
  /// refer to is bounded by construction): a referent that is one of them,
  /// or comes back to one past the path limit's `Any`, is judged there.
  llvm::SmallVector<unsigned, 4> HolderReferring;
  const llvm::SmallVectorImpl<const CXXRecordDecl *> *HolderClassesOnly =
      nullptr;
  /// Where a finding of operand \p Position of \p Made is reported: of a
  /// default member initializer (one a constructor runs, or its own root),
  /// at the operand's expression in it, where it is written, once for every
  /// constructor that runs it; else at the instruction's source.
  const Stmt *entriesAt(const CInstruction &Made, unsigned Position) const;
  /// Sink 7: \p Entry, an entry \p Made (a call on another list) unlinks
  /// from the list that holds it (CListFact UnlinksEntry): a removal from a
  /// member declared DMibActorEntries whose entry it is by the solver's
  /// places, but a move within the receiving list itself; of a list that
  /// can't be told, by type (every such member of the receiving list's
  /// class, on the own object).
  void entriesUnlinked(const CInstruction &Made, CState &S,
                       const COperand &Entry);
  /// THE HANDLES OF THE PHASE ROWS (sink 8): the
  /// objects that are a view or an iterator of a member declared
  /// DMibActorEntries, by provenance: the result object of a call whose
  /// list fact on the collection is MakesView / MakesIterator (with the
  /// solver's places of the collection operand), of a call on a handle
  /// whose fact as its receiver kind is one of those, a copy or move of a
  /// handle made into an object; each is the place of the object made
  /// (CInstruction::Target), the solver's identity of the object, which
  /// every use of it designates (through references, pointers, moves the
  /// solver follows). Order free: a use the replay visits before the
  /// handle's making is kept and judged when the making is visited.
  struct CHandleOf {
    /// The solver's place of the collection (a member's place).
    unsigned Place;
    EListReceiver Kind;
    bool operator==(const CHandleOf &Other) const {
      return Place == Other.Place && Kind == Other.Kind;
    }
  };
  llvm::DenseMap<unsigned, llvm::SmallVector<CHandleOf, 1>> HandleSources;
  /// Of each handle place: the instructions that made it a handle.
  llvm::DenseMap<unsigned, llvm::SmallVector<const CInstruction *, 1>>
      HandleMakings;
  /// Whether a making of the handle local \p Place (HandleMakings) reaches
  /// \p User (its writes, freshKeyIndex's, reaching it): a local assigned
  /// another object on every way since is no longer that handle there.
  bool entriesHandleReaches(const CInstruction &User, unsigned Place);
  llvm::DenseMap<const CInstruction *, std::pair<unsigned, unsigned>>
      InstructionAt;
  /// The uses of the objects of class type the operands of the visited
  /// instructions designated (instruction, operand position), by place.
  llvm::DenseMap<unsigned, llvm::SmallVector<std::pair<const CInstruction *,
                                                       unsigned>, 2>>
      HandleUses;
  /// The objects of class type a copy or move assignment assigns from, with
  /// the object assigned and the assignment.
  llvm::DenseMap<unsigned, llvm::SmallVector<std::pair<unsigned,
                                                       const CInstruction *>,
                                             1>>
      HandleAssigned;
  /// The uses of a part of an object, by the object.
  llvm::DenseMap<unsigned, llvm::SmallVector<std::pair<const CInstruction *,
                                                       unsigned>, 2>>
      HandlePartUses;
  /// Of each object that holds a handle object (a struct, a wrapper, a
  /// closure: its parents), the handles it holds.
  llvm::DenseMap<unsigned, llvm::SmallVector<unsigned, 1>> HandleHolders;
  /// Whether the root makes a view or an iterator of a listed container at
  /// all (any list fact MakesView / MakesIterator), asked once.
  std::optional<bool> bHandleRoot;
  /// Whether the seeded handles of a closure's root were made
  /// (seedCapturedHandles).
  bool bHandlesSeeded = false;
  /// While seedCapturedHandles makes them: the captured object is followed
  /// (the closure's own capture, its maker's object or its copy).
  bool bSeedingHandles = false;
  /// The handle uses of \p Made (visited with \p S).
  void entriesHandles(const CInstruction &Made, CState &S);
  /// \p Source of the handle object \p Place, made or copied at \p Made.
  void addHandle(unsigned Place, CHandleOf Source, const CInstruction &Made);
  /// The use at \p Position of \p Made of a handle of \p Source.
  /// (\p Handle: the handle the use is of, \p Place itself, what holds it,
  /// or one of its parts.)
  void entriesHandleUse(const CInstruction &Made, unsigned Position,
                        CHandleOf Source, unsigned Place, int Handle = -1);
  /// Whether \p Pointer of the object \p Object whose \p Member the removal
  /// at \p iBlock, \p iIndex removes from is cleared in the removal's
  /// synchronous step, by the closed list (CONTRACTS.md §2.3 "D").
  /// \p Binds: of a removal through a recognised move (the move's call at
  /// \p iBlock, \p iIndex), the instruction that binds what the move gives,
  /// the removal itself: its exceptional way didn't remove either.
  bool removalCleared(unsigned iBlock, unsigned iIndex, const CAccess &Object,
                      const FieldDecl *Member, const FieldDecl *Pointer,
                      const CInstruction *Binds = nullptr);
  /// The declaration a place of the solver names (declarationNamed).
  const Decl *declarationOf(unsigned Place) const {
    return declarationNamed(Solver.place(Place));
  }
  /// The declarations an operand names by its last step (the solver's
  /// namedDeclarations): what every row is keyed by.
  llvm::SmallVector<const Decl *, 2> named(const COperand &Operand) const {
    llvm::SmallVector<const Decl *, 2> Out;
    Solver.namedDeclarations(Operand, Out);
    llvm::erase(Out, nullptr);
    return Out;
  }
  /// As named, with what names nothing kept (null): what a load is given.
  llvm::SmallVector<const Decl *, 2> namedAll(const COperand &Operand) const {
    llvm::SmallVector<const Decl *, 2> Out;
    Solver.namedDeclarations(Operand, Out);
    return Out;
  }
  void store(const CInstruction &Instruction, CState &S);
  /// THE record of the "has its value" questions the rule asks in this root
  /// (CONTRACTS.md §2.5.0, after the seventh audit), written where the proof
  /// consults `hasItsValue`: the annotated declaration a load reads; of a
  /// call of a function annotated on its result, the class of its object
  /// and of each object a parameter refers or points to, and what each
  /// argument names. The hand-out of a closure reads it (askedOf).
  void asked(const Decl *Declared) {
    if (Credits && Credits->Asked && Declared)
      Credits->Asked->insert(Declared);
  }
  void askedOfCall(const CInstruction &Made);
  /// Whether \p Asked (a closure's record) asks of \p Member: it, or an
  /// object of a class \p Member is an annotated member of.
  bool askedOf(const llvm::DenseSet<const Decl *> *Asked,
               const Decl *Member) const;
  /// A copy of a whole object from \p Source (operand \p iOperand): each
  /// annotated member of the object (by-value members and bases included)
  /// is given the same member's value, proven by construction only when the
  /// object read has its value (hasItsValue: CONTRACTS.md §2.5.0, U3).
  void copied(const CInstruction &Instruction, CState &S, unsigned iOperand);
  void annotatedMembers(QualType Type,
                        llvm::SmallVectorImpl<const FieldDecl *> &Out,
                        llvm::DenseSet<const Decl *> &Seen) const;
  /// THE read of an object handed out (CONTRACTS.md §2.5.0, after the fifth
  /// audit): a reference or pointer to an object, or `this`, captured by a
  /// closure that isn't spliced (operand \p iOperand), \p Given its value. Of
  /// each object it designates, the object itself if it is annotated, and
  /// each annotated member of it (by-value members and bases included) that
  /// doesn't have its value (hasItsValue) and that \p Read says the
  /// closure's own root loads, is reported read before it has its value. An
  /// argument, `this` given to a callee and the object of a member call are
  /// not hand-outs (the source rows' "under initialization" judges a call's
  /// result instead).
  void handedOut(const CInstruction &Instruction, CState &S, unsigned iOperand,
                 const CValue &Given,
                 llvm::function_ref<bool(const Decl *)> Read);
  void partsWithoutValue(QualType Type, unsigned Object,
                         llvm::SmallVectorImpl<CStep> &Path,
                         const CInstruction &Instruction, CState &S,
                         unsigned iOperand,
                         llvm::function_ref<bool(const Decl *)> Read);
  /// The closures that leave (not spliced): their places, which their
  /// captures are stored into.
  llvm::DenseSet<unsigned> LeavingClosures;
  void call(const CInstruction &Instruction, CState &S);
  void ret(const CInstruction &Instruction, CState &S);
  /// THE value a `co_return` gives the coroutine's future: operand 1 of its
  /// promise call, which `return_value(T &&)` takes by reference. Of a future
  /// of a reference, the reference (what the operand designates); of an
  /// object of a class that `return_value`'s body converts (it isn't read),
  /// what can't be told (\p bConverted); otherwise what the operand
  /// designates, loaded. Seen as the future's value: a pointer or reference
  /// to const is a const view.
  CValue coreturned(const CInstruction &Instruction, CState &S,
                    bool &bConverted);
  /// The same value, proven (proven, loadProven).
  bool coreturnedProven(const CInstruction &Instruction, CState &S);
  /// Whether the root is a coroutine whose future gives a reference.
  bool coreturnsReference() const;

  llvm::ArrayRef<CRow> Rows;
  CFlowSolver &Solver;
  const CFunctionIR &IR;
  ASTContext &Context;
  CTypeSummary *Types;
  std::function<void(const CRowFinding &)> Report;
  CCaptureCredits *Credits;
  /// Whether an object of \p Holder holds or can refer to one of \p Held.
  bool holds(QualType Holder, QualType Held) const {
    // A future holds what the call gives, never the call.
    return !Holder.isNull() && !Held.isNull() && Types &&
           !isMalterlibFutureType(Holder) && Types->canHold(Holder, Held);
  }
  /// Whether the result object of the root was made by a call of a function
  /// annotated alike on its result (a future returned from one, r336).
  bool bReturnSlotFromSource = false;
  /// Each finding once: the instruction's site, the operand, the
  /// declaration.
  llvm::DenseSet<std::tuple<unsigned, unsigned, unsigned, const void *>> Done;
  unsigned CurrentBlock = 0;
  unsigned CurrentIndex = 0;
  /// The registers a `default` defines, and the addresses taken of them.
  llvm::DenseSet<unsigned> Defaults;
  /// The value each temporary was initialized with, where it is made: what
  /// a prvalue given to the binder is (it is judged as an argument of a
  /// direct call of the target, §2.0.4).
  llvm::DenseMap<unsigned, COperand> TemporaryInit;
  /// The store each temporary's initial value is given by.
  llvm::DenseMap<unsigned, const CInstruction *> TemporaryInitBy;
  /// Of each place, how often the IR writes it; the places whose address
  /// goes elsewhere than to a call. A temporary is judged by the value it was
  /// made with only when it is written once and its address goes only to
  /// calls (made for the call; one lifetime-extended and changed through a
  /// reference isn't).
  llvm::DenseMap<unsigned, unsigned> TemporaryWrites;
  llvm::DenseSet<unsigned> TemporaryAddressKept;
  /// Of each place an operand names, where: block, instruction, operand.
  struct CUse {
    unsigned Block, Index, Operand;
  };
  llvm::DenseMap<unsigned, llvm::SmallVector<CUse, 2>> Uses;
  /// Whether the bound call whose result object is \p Object is kept beyond
  /// its full expression (CONTRACTS.md §2.0.4), by the uses of a temporary
  /// in the IR: the object of a call of its own class (followed into what
  /// that gives), the operand of a `co_await` (`await_transform`, `operator
  /// co_await`), an argument of a free function and an end keep nothing;
  /// anything else (a copy into another object, an argument of a member
  /// function of another object or of a constructor) keeps it.
  bool kept(const COperand &Object, llvm::DenseSet<unsigned> &Seen) const;
  void bound(const CInstruction &Instruction, const CBoundCall &Bound,
             CState &S);

  /// The declarations whose NON-CONST view \p Operand's form shows: what a
  /// place, an address formed in its expression, a step, a conditional or a
  /// conversion (not through an integer) names, where the lowering didn't put
  /// the old engine's const bit on the formation (CInstruction::ConstViews:
  /// \p User's bit \p Slot for \p Operand itself; CONTRACTS.md §2.5.0,
  /// 2026-12-03: nothing else makes a view const); a loaded or computed value
  /// shows none.
  /// With \p bWithoutConst (an operand bound to what may take the const away,
  /// CInstruction::CastsAwayOperands), no formation's bit makes a view const.
  void formViews(const COperand &Operand, const CInstruction *User,
                 unsigned Slot, llvm::SmallVectorImpl<const Decl *> &Out,
                 llvm::DenseSet<unsigned> &Seen,
                 bool bWithoutConst = false) const;
  /// A non-const view the instruction consumes on the spot (CONTRACTS.md
  /// §2.5.0, 2026-12-03: loaded through, tested, discarded, a store's
  /// destination), listed in the debug mode.
  void consumed(const CInstruction &Instruction, const COperand &Operand,
                unsigned Slot, const char *How, const Stmt *At);


  // `DMibActorEntriesOf` (CONTRACTS.md §2.3, §2.0.1): the proof of
  // `entryOf(path, Member)` on value forms, the collections' sinks.

  /// An object path (CONTRACTS.md §2.0.1 objectPath), by the form of an
  /// operand: `This` then member, base and dereference steps, each
  /// creditable; a member is named by its declaration, and of the base steps
  /// before it only those that tell which subobject it is in (one occurring
  /// several times). Not valid where the form names none (a parameter's
  /// referent, a local object, an element, a call's result, a conditional of
  /// objects).
  struct CPath {
    bool bValid = false;
    llvm::SmallVector<CStep, 4> Steps;
    /// The class of the object it designates; of the whole object the base
    /// steps it ends in are taken of.
    const CXXRecordDecl *Class = nullptr;
    const CXXRecordDecl *Whole = nullptr;
    /// The same object: the same steps, past the base steps either ends in.
    bool operator==(const CPath &Other) const {
      if (!bValid || !Other.bValid)
        return false;
      auto Stripped = [](const CPath &Path) {
        size_t Size = Path.Steps.size();
        while (Size && Path.Steps[Size - 1].Kind == EStep::Base)
          --Size;
        return llvm::ArrayRef<CStep>(Path.Steps).take_front(Size);
      };
      return Stripped(*this) == Stripped(Other);
    }
  };
  /// The path `This` is (of the class the root is a member function of, or
  /// whose member a default member initializer initializes), or that of an
  /// object of \p Class.
  CPath thisPath() const;
  static CPath thisPathOf(const CXXRecordDecl *Class) {
    CPath Path;
    Path.bValid = true;
    Path.Class = Path.Whole = Class;
    return Path;
  }
  /// \p Path stepped to the member \p Member, when that step is creditable
  /// (\p bCredit: not a reference; a `mutable` one and a member of a union
  /// are); to the base \p Base; through a pointer or owner member
  /// to an object of \p Pointee.
  static CPath member(CPath Path, const Decl *Member, bool bCredit = true);
  static CPath base(CPath Path, const Decl *Base);
  static CPath dereferenced(CPath Path, QualType Pointee);
  /// The object path a place of the solver is.
  CPath placePath(unsigned Place) const;
  /// The object path the glvalue \p Operand designates by its form.
  CPath objectPath(const COperand &Operand);
  /// The object path what the pointer value \p Value points to is, by its
  /// form: `this`, the address of a path, a pointer or declared-owner member
  /// of a path loaded or dereferenced by its `operator->` / `operator*`, a
  /// local pointer made once from a path and never assigned or taken.
  CPath pointerPath(const COperand &Value);
  /// Whether \p Holder and \p Expected are the same object as the holder of
  /// \p Of: compared with the member stepped to, so that the base steps that
  /// tell which subobject Of is in count, and no others.
  static bool samePath(const CPath &Holder, const CPath &Expected,
                       const FieldDecl *Of) {
    return member(Holder, Of, false) == member(Expected, Of, false);
  }
  /// The object path of the object the member \p Operand names is a member
  /// of (the annotated declaration itself may be `mutable` or a reference).
  CPath holderPath(const COperand &Operand);
  /// The single instruction defining a register, or null.
  const CInstruction *definition(const COperand &Operand) const;
  /// Of a register every definition of which is a conditional move (a
  /// conditional's arms, each its own `move`), the arms.
  bool moveArms(const COperand &Operand,
                llvm::SmallVectorImpl<COperand> &Arms) const;
  /// Whether \p Path, the object of a source, begins with a member of a base
  /// of the class a constructor or a default member initializer makes, while
  /// that object isn't made (`This` doesn't have its value): the old
  /// engine's "has its value" of the entries sources there (REDESIGN-STATE.md
  /// Disagreement 6).
  bool fromBaseUnmade(const CPath &Path, CState &S);

  /// What a sink of the rows asks: an entry of Of on Path.
  struct CEntryOf {
    const FieldDecl *Of = nullptr;
    CPath Path;
  };
  /// Of a parameter annotated so of the root's own member function, the path
  /// of the object it is called on: `This`; not valid otherwise.
  CPath parameterPath(const Decl *Parameter) const;
  /// THE proof of the entries rows: whether the pointer value \p Operand is
  /// null or `entryOf(Expected)` by the closed list (CONTRACTS.md §2.3 list
  /// B, entries), on value forms: null; what a declaration annotated with
  /// the same member on that path gives, loaded after it has its value; the
  /// result of a member function annotated alike called on that path; what
  /// Member on that path gives as one of its elements (an accessor's pointer
  /// or reference, its iterator dereferenced, the loop variable of a
  /// range-for over it bound to an element); what a collection on that path
  /// annotated alike gives (a stored `T *`, a slot loaded at once, of the
  /// intrusive form a pointer or reference to T); a conditional or comma of
  /// such; a conversion that keeps the address and adds no non-const; a
  /// recognised move or forward; a local whose address is never taken and
  /// every store of which is proven (§2.5.0). Nothing else.
  bool entryProven(const COperand &Operand, CState &S, const CEntryOf &Expected,
                   CProofs &Seen);
  bool entryProven(const COperand &Operand, CState &S,
                   const CEntryOf &Expected) {
    CProofs Seen;
    return entryProven(Operand, S, Expected, Seen);
  }
  /// The entry the value \p Operand would be by its source form alone: an
  /// annotated declaration loaded (its member on its holder's path, or a
  /// parameter's on `This`), a call of a member function annotated on its
  /// result (on its object's path); none otherwise.
  std::optional<CEntryOf> entryOrigin(const COperand &Operand);
  /// The locals entryOrigin is following the one store of.
  llvm::DenseSet<unsigned> OriginLocals;
  /// The locals pointerPath, partHandle and slotPointer are following the
  /// one store or maker of: a local made from itself (`T *p = p;`, which
  /// clang accepts with a warning) is followed no further.
  llvm::DenseSet<unsigned> PathLocals, HandleLocals, SlotLocals;
  /// Whether the pointer \p Pointer is the address of a slot of a collection
  /// annotated alike on the path, which a call of it gives by reference: so
  /// bound, also through a local reference bound once.
  bool slotPointer(const COperand &Pointer, const CEntryOf &Expected);
  /// A by-copy capture of the closure whose call operator this root is,
  /// made (in the roots solved before) only with values proven to be
  /// `entryOf(Expected)`, of a lambda that can't change it.
  bool captureEntry(unsigned Place, const CEntryOf &Expected) const;
  /// Whether the maker recorded the capture \p Place as \p Expected.
  bool inPlaceEntryOf(unsigned Place, const CEntryOf &Expected) const;
  /// Whether the whole definition this root is written in (the function,
  /// every closure written in it) gives a non-const view of the object it
  /// acts on, of a holder of \p Expected's Member on its path or of the
  /// Member to foreign code (foreignViews): what can remove from the Member
  /// where no check sees it (CONTRACTS.md §2.3, the narrow condition).
  bool givenToForeignCode(const CEntryOf &Expected) const;
  /// Whether the glvalue \p Operand designates `entryOf(Expected)`: what a
  /// proven pointer points to, a reference an entry source gives.
  bool entryDesignated(const COperand &Operand, CState &S,
                       const CEntryOf &Expected, CProofs &Seen);
  /// Whether what is loaded from \p Designated is proven.
  bool entryLoaded(const COperand &Designated, CState &S,
                   const CEntryOf &Expected, CProofs &Seen);
  /// A value given to a reference (\p bReference: what it designates; an
  /// address given is unwrapped) or a pointer, proven.
  bool entryGiven(const COperand &Operand, bool bReference, CState &S,
                  const CEntryOf &Expected);
  /// What a call gives of Member or of a collection annotated alike on the
  /// path (§3.6).
  enum class EGives : uint8_t { None, Entry, Slot, OwnerSlot, Iterator };
  EGives memberGives(const CInstruction &Call, const CEntryOf &Expected);
  /// memberGives by the declarations alone: of a call of \p Method on
  /// Member whose operands'
  /// own types are \p OwnTypes (operand 0 the object, \p NumOperands of them).
  EGives memberGivesBy(const CXXMethodDecl *Method,
                       llvm::ArrayRef<llvm::SmallVector<QualType, 1>> OwnTypes,
                       unsigned NumOperands, const CEntryOf &Expected);
  EGives collectionGives(const CInstruction &Call, const CEntryOf &Expected);
  struct CCollection;
  /// What a call on \p Collection gives, by its declaration and arguments.
  EGives givesOf(const CInstruction &Call, const CCollection &Collection,
                 const CEntryOf &Expected);
  bool slotShape(const CInstruction &Call, const CCollection &Collection,
                 const CEntryOf &Expected);
  /// Whether the iterator object \p Object is one of Member (\p bMember) or of
  /// a collection annotated alike on the path, made by such a call (or a
  /// copy of one) and used only by its own member functions.
  bool iteratorOf(const COperand &Object, const CEntryOf &Expected,
                  bool bMember, llvm::DenseSet<unsigned> &Seen);
  /// Whether Member is a declared owner (§3.3): it owns its elements, so one
  /// leaves it only by a member function of it (CONTRACTS.md §2.3
  /// "Usability on real actors", P2 and P4a), and the root may not remove
  /// from it (removesFromMember).
  bool ownedMember(const CEntryOf &Expected) const;
  /// Whether the root may remove from Member where nothing reports it: by the
  /// phase rule's own test (CCaptureCredits::RemovesFrom: a function of
  /// Member's removal phases, the constructor or destructor of its class, a
  /// function that removes from it by its own fresh key), or where a view of
  /// it is given to a declaration that doesn't keep its annotation
  /// (givenToForeignCode). There the entry credits credit none
  /// (CONTRACTS.md §2.3).
  bool removesFromMember(const CEntryOf &Expected) const;
  /// Whether \p Method, a member function of an iterator or handle of Member
  /// (a declared owner), gives what it is at: a conversion function to a
  /// pointer or reference to an element (P2: the real TCMap's iterator has
  /// no `operator *`, its insert-or-find handle converts to the element).
  bool memberDereference(const CXXMethodDecl *Method,
                         const CEntryOf &Expected) const;
  /// Whether \p Method, a member function of an iterator of Member (a
  /// declared owner), only steps it or removes the element it is at (P4a).
  bool memberIteratorStep(const CXXMethodDecl *Method,
                          const CEntryOf &Expected) const;
  /// Whether \p Method, a member function of \p Class (an iterator or
  /// handle of Member) given it as operand \p iOperand, is on the closed
  /// list of its uses (P4a; CONTRACTS.md §2.3 "After the audit of the
  /// refinements"): a test, a step, `*`, `->`, `f_GetCurrent`, a conversion
  /// to the element, `f_Next`, `f_Prev`, `f_Remove`, `f_GetIterator() const`,
  /// the real framework's observers by name; not any const member function
  /// (a `mutable` member can re-point it).
  bool memberIteratorUse(const CXXMethodDecl *Method, unsigned iOperand,
                         const CXXRecordDecl *Class,
                         const CEntryOf &Expected) const;
  /// Whether \p Call gives what an iterator or handle of Member (a declared
  /// owner) is at: memberDereference on an object iteratorOf takes for one.
  bool memberIteratorGives(const CInstruction &Call, const CEntryOf &Expected);
  /// Whether an argument of type \p Parameter, whose own types are \p Own,
  /// can give back an element \p Referent (CONTRACTS.md §3.4 canGiveBack).
  bool canGiveBack(QualType Parameter, llvm::ArrayRef<QualType> Own,
                   QualType Referent);
  /// The argument test of a lookup (memberGives, givesOf): whether the
  /// argument bound to the parameter \p iParameter of \p Method, whose own
  /// types are \p Own, can give back an element \p Referent; never one bound
  /// to a parameter declared DMibNotGivenBack (the callee's verified word:
  /// the result is never that argument nor what is reached through it, and
  /// it isn't kept: CONTRACTS.md §2.3 "Usability on real actors", SOLVER.md
  /// §9g).
  bool lookupArgumentGivesBack(const CXXMethodDecl *Method,
                               unsigned iParameter,
                               llvm::ArrayRef<QualType> Own,
                               QualType Referent);
  /// A local all of whose stores are proven entries (localProven's rule, for
  /// the entries proof), decided once per root and expectation.
  bool localEntryProven(unsigned Place, CState &S, const CEntryOf &Expected);
  std::map<std::pair<const void *, std::vector<std::pair<int, const void *>>>,
           llvm::DenseSet<unsigned>>
      ProvenEntryLocals;
  const llvm::DenseSet<unsigned> *AssumedEntryLocals = nullptr;
  /// The annotated collection \p Operand designates by its form (the place
  /// naming it, a member step, a base of it, a recognised move, what a fluent
  /// member function of it gives back), and the path of its holder.
  struct CCollection {
    const Decl *Declared = nullptr;
    CPath Holder;
    explicit operator bool() const { return Declared; }
  };
  CCollection collectionOf(const COperand &Operand);
  /// Whether \p Operand is a whole collection of \p Expected: one on the same
  /// path annotated with the same member, or one made empty or from proven
  /// entries (a temporary).
  bool collectionProven(const COperand &Operand, CState &S,
                        const CEntryOf &Expected, QualType Own);
  /// A construction of a collection of type \p Own: nothing written and no
  /// defaulted argument, a copy or move of one proven, or arguments that are
  /// each a proven entry.
  bool constructProven(const CInstruction &Construct, CState &S,
                       const CEntryOf &Expected, QualType Own);
  /// How an argument of a call on, or a construction of, a collection is
  /// judged (CONTRACTS.md §2.3 (2), the one routine).
  struct CArgument {
    bool bByValue = false;
    bool bAsked = false;
    bool bInserts = false;
    bool bProven = true;
  };
  CArgument argumentOf(QualType Parameter, const COperand &Operand,
                       llvm::ArrayRef<QualType> Own, QualType Collection,
                       CState &S, const CEntryOf &Expected);
  /// The collection sinks of a call or a construction (CollectionConstruct,
  /// CollectionAssign, CollectionCall, SlotResult).
  void collectionCall(const CInstruction &Instruction, CState &S);
  /// The loop variable of the range-for whose hidden `begin` or `end`
  /// iterator \p Call makes (a member function or a free one), or null.
  const VarDecl *rangeForCall(const CInstruction &Call);
  /// Whether \p Annotation has a row of \p Site.
  bool hasSite(EAnnotation Annotation, ECell Cell, ESite Site) const {
    return hasRow(Rows, Annotation, Cell, Site);
  }
  /// Of a register a call of a collection's member function defines that
  /// gives a reference to one of its slots: the collection and what is asked
  /// of what is stored there.
  bool slotOfCall(const COperand &Operand, CCollection &Collection,
                  CEntryOf &Expected);
  /// Reports at the instruction itself (where the old engine reports a call).
  void reportAtInstruction(
      CRowFinding::EKind Kind, const CInstruction &Instruction,
      const NamedDecl *Declared,
      EAnnotation Annotation = EAnnotation::ActorEntriesOf);
  /// Of a cast that removes const from what names no declaration (a `ptr
  /// unconst`): of each rule, a declaration carrying its annotation that is
  /// a slot or a collection of the type the cast's result points or refers
  /// to, or one of whose slots is, if the translation unit has one.
  const NamedDecl *slotOfType(EAnnotation Annotation, QualType Pointee);
  /// Whether every use of \p Instruction's result is one \p Allowed takes
  /// (through conditionals, its address and its dereference again).
  bool usedOnlyAs(const CInstruction &Instruction,
                  llvm::function_ref<bool(const CInstruction &User,
                                          unsigned iOperand)>
                      Allowed);
  /// Of a default argument given to a call (the register a `default`
  /// defines, or its address), whether its root returns null; and the
  /// report of one that may not, where it is written.
  bool defaultArgumentNull(const COperand &Given);
  void reportDefault(const COperand &Given, const NamedDecl *Declared);
  const CInstruction *defaultOf(const COperand &Given) const;
  /// Whether the default \p Default applies gives nothing an entry can be
  /// or come from (its root stores only null or numbers).
  bool defaultNull(const CInstruction &Default) const;
  /// Whether every operand of the source call \p Made has its value (a
  /// temporary made for it, which the language makes before the call, aside:
  /// the state where it is asked may be after a conditional that made it on
  /// one way only).
  bool operandsMade(const CInstruction &Made, CState &S) {
    return llvm::all_of(Made.Operands, [&](const COperand &Each) {
      if ((Each.Kind == EOperand::Address || Each.Kind == EOperand::Place ||
           Each.Kind == EOperand::Object) &&
          Solver.place(Each.Id).Root == ERoot::Temporary)
        return true;
      return givenValue(Each, S);
    });
  }
  /// Whether every load the object path \p Operand is formed through (a
  /// pointer or owner member of an object) reads what has its value.
  bool pathMade(const COperand &Operand, CState &S);
  /// Of a place that is a part of an annotated collection named directly (a
  /// data member of it, not through its member functions): the collection,
  /// and the member of it the part is.
  struct CPart {
    CCollection Collection;
    const FieldDecl *Field = nullptr;
  };
  std::optional<CPart> partOf(unsigned Place);
  /// The parts of annotated collections an instruction names: a store into
  /// one that initializes it (an aggregate's braces) judged by the field's
  /// declared type, anything else reported (CONTRACTS.md §2.3 (2): only its
  /// own member functions may change it).
  void collectionParts(const CInstruction &Instruction, CState &S);
  /// Whether the local \p Place is the loop variable of a range-for over
  /// Member or a collection annotated alike on the path, bound to an element
  /// (\p bLoaded: of a collection of pointers, the stored pointer by value).
  bool rangeElement(unsigned Place, const CEntryOf &Expected, bool bLoaded,
                    CState &S);
  /// The uses of each register: (block, instruction, operand; TargetOperand
  /// of a target).
  llvm::DenseMap<unsigned, llvm::SmallVector<CUse, 2>> RegisterUses;
  /// The instructions writing each place as a whole (a call's or a
  /// construction's result object, a store).
  llvm::DenseMap<unsigned, llvm::SmallVector<const CInstruction *, 1>> Writes;

public:
  /// The views formed outside the instructions: the folded bindings of
  /// local references (a leaving unless const) and the discards (listed).
  void outside();
  /// The solved roots of the defaults the root applies.
  CDefaultSolutions *Solutions = nullptr;
  /// THE leaving row: the solver's event of an operand its table says
  /// LEAVES (setLeaveVisitor) with what the operand carries; with \p
  /// bFollowed, of a value followed into a cell, which keeps only the slots
  /// it shows as places.
  void leavesAt(unsigned Block, unsigned Index, unsigned iOperand, CState &S,
                const CValue &Own, const CValue &Carried, bool bFollowed);
  /// Of the rows of FunctionLeaves: a pointer to a function annotated on
  /// what it gives, \p Own carrying it, leaving the function at operand
  /// \p iOperand of \p Instruction (a lost annotation, Assignment 91 item
  /// 2): reported there. A store into a local is followed, a call through it
  /// is its use, a recognised move gives it back.
  void functionLeaves(const CInstruction &Instruction, unsigned iOperand,
                      CState &S, const CValue &Own);
  /// Of the row ConstParameterKept: what a parameter the axiom is checked on
  /// designates, \p Own carrying it, kept at operand \p iOperand of \p
  /// Instruction (stored anywhere but a local, a capture of a closure that
  /// leaves, returned by reference or pointer, given to a parameter declared
  /// DMibKeepsArgument): reported there, in the callee.
  void constParameterKept(const CInstruction &Instruction, unsigned iOperand,
                          CState &S, const CValue &Own);
  /// Whether every declaration the place operand \p Operand names carries
  /// \p Annotation (a slot a reference to an annotated slot may be bound to).
  bool slotsCarry(const COperand &Operand, EAnnotation Annotation) const;
  /// Whether operand \p iOperand of \p Instruction is bound to a reference
  /// to a slot carrying \p Annotation (a parameter, or the declaration a
  /// binding store names): the view isn't lost there.
  bool boundToSlotReference(const CInstruction &Instruction, unsigned iOperand,
                            EAnnotation Annotation) const;
};

} // namespace

/// Whether \p Root is a function the entries rows don't verify, as the old
/// engine doesn't: a copy or move constructor or assignment with no body of
/// its own (implicit or defaulted: the class rule reports it, CONTRACTS.md
/// §2.3 (4)).
static bool entriesExcluded(const Decl *Root) {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Root);
  if (!Method)
    return false;
  const auto *Constructor = dyn_cast<CXXConstructorDecl>(Method);
  return (Method->isDefaulted() || Method->isImplicit()) &&
         ((Constructor && Constructor->isCopyOrMoveConstructor()) ||
          Method->isCopyAssignmentOperator() ||
          Method->isMoveAssignmentOperator());
}

/// Of a member function called on an object (an implicit object, or an
/// explicit one taken by reference), how many operands come before its first
/// parameter of its own: the implicit object's one; of an explicit object
/// none (it is parameter 0).
static bool onObject(const CXXMethodDecl *Method) {
  return Method && !Method->isStatic() &&
         (Method->isImplicitObjectMemberFunction() ||
          (Method->getNumParams() &&
           Method->getParamDecl(0)->getType()->isReferenceType()));
}
/// Whether \p Method has a const twin: of an implicit object the vocabulary's
/// test; of an explicit one, a member function of the same name whose
/// object is a reference to const and whose other parameters are the same.
static bool constTwin(const CXXMethodDecl *Method, const ASTContext &Context) {
  if (Method->isImplicitObjectMemberFunction())
    return hasConstTwin(Method, Context);
  for (const NamedDecl *Found :
       snapshotOf(Method->getParent()->lookup(Method->getDeclName()))) {
    const auto *Twin = dyn_cast<CXXMethodDecl>(Found->getUnderlyingDecl());
    if (!Twin || Twin == Method || Twin->isImplicitObjectMemberFunction() ||
        Twin->getNumParams() != Method->getNumParams() ||
        !Twin->getNumParams() ||
        !Twin->getParamDecl(0)->getType()->isReferenceType() ||
        !Twin->getParamDecl(0)->getType().getNonReferenceType().isConstQualified() ||
        Twin->isDeleted())
      continue;
    bool bSame = true;
    for (unsigned i = 1; i < Twin->getNumParams(); ++i)
      bSame = bSame && Context.hasSameType(Twin->getParamDecl(i)->getType(),
                                           Method->getParamDecl(i)->getType());
    if (bSame)
      return true;
  }
  return false;
}
static unsigned objectShift(const CXXMethodDecl *Method) {
  return Method && Method->isImplicitObjectMemberFunction() ? 1 : 0;
}
/// Whether parameter \p iParameter of \p Method, a reference to non-const
/// (`T &`), has a const twin: a member function of the same name found by
/// member lookup, not deleted, with the same object (constness and
/// reference qualifier) and the same parameter types but that one, which is
/// `T const &` (CONTRACTS.md §2.3 "Usability on real actors", P6: the real
/// TCVector's `f_Insert(t_CData &)` beside `f_Insert(t_CData const &)`).
static bool parameterConstTwin(const CXXMethodDecl *Method,
                               unsigned iParameter,
                               const ASTContext &Context) {
  if (!Method || iParameter >= Method->getNumParams())
    return false;
  const QualType Parameter = Method->getParamDecl(iParameter)->getType();
  if (!Parameter->isLValueReferenceType() ||
      Parameter.getNonReferenceType().isConstQualified())
    return false;
  llvm::SmallVector<const NamedDecl *, 4> Found;
  if (!lookupMember(Method->getParent(), Method->getDeclName(),
                    !Method->isStatic(), Found))
    return false;
  for (const NamedDecl *Each : Found) {
    // Otherwise identical: also the result type, and neither a template
    // (CONTRACTS.md §2.3 "After the audit of the refinements"; a member
    // template is found as one, never as a twin).
    const auto *Twin = dyn_cast<CXXMethodDecl>(Each->getUnderlyingDecl());
    if (!Twin || Twin == Method || Twin->isDeleted() ||
        Method->getPrimaryTemplate() ||
        !Context.hasSameType(Twin->getReturnType(), Method->getReturnType()) ||
        Twin->getNumParams() != Method->getNumParams() ||
        Twin->isStatic() != Method->isStatic() ||
        Twin->isConst() != Method->isConst() ||
        Twin->getRefQualifier() != Method->getRefQualifier() ||
        Twin->isExplicitObjectMemberFunction() !=
            Method->isExplicitObjectMemberFunction())
      continue;
    bool bSame = true;
    for (unsigned i = 0; i < Twin->getNumParams() && bSame; ++i) {
      const QualType Mine = Twin->getParamDecl(i)->getType();
      if (i != iParameter) {
        bSame = Context.hasSameType(Mine, Method->getParamDecl(i)->getType());
        continue;
      }
      bSame = Mine->isLValueReferenceType() &&
              Mine.getNonReferenceType().isConstQualified() &&
              Context.hasSameType(
                  Mine.getNonReferenceType().getUnqualifiedType(),
                  Parameter.getNonReferenceType().getUnqualifiedType());
    }
    if (bSame)
      return true;
  }
  return false;
}
/// Whether \p Method is called on its object as const.
/// Whether \p Instruction calls a const member function declared
/// DMibCastsAwayConst on its implicit object (CastsAwayOperands' bit 0).
static bool castsAwayObjectCall(const CInstruction &Instruction) {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Instruction.Declaration);
  return Instruction.Op == EOp::Call && Method &&
         Method->isImplicitObjectMemberFunction() &&
         (Instruction.CastsAwayOperands & 1);
}

static bool constObject(const CXXMethodDecl *Method) {
  if (Method->isImplicitObjectMemberFunction())
    return Method->isConst();
  return Method->getNumParams() && Method->getParamDecl(0)
                                       ->getType()
                                       .getNonReferenceType()
                                       .isConstQualified();
}

bool CVerification::sinkOf(const Decl *Declared, ESite Site,
                           EAnnotation &Annotation) const {
  // The constructor `using Base::Base` makes gives the base's constructor
  // what it is given: the base's, judged at its calls.
  const auto *Inheriting = dyn_cast_or_null<CXXConstructorDecl>(IR.Owner);
  for (const CRow &Row : Rows)
    if (Row.Cell == ECell::Sink && Row.Site == Site && Declared &&
        carries(Declared, Row.Annotation) &&
        !(Row.Annotation == EAnnotation::ActorEntriesOf &&
          (entriesExcluded(IR.Owner) ||
           (Site == ESite::Argument && Inheriting &&
            Inheriting->isInheritingConstructor())))) {
      Annotation = Row.Annotation;
      return true;
    }
  return false;
}

void CVerification::report(CRowFinding::EKind Kind,
                           const CInstruction &Instruction, unsigned iOperand,
                           const NamedDecl *Declared,
                           std::optional<EAnnotation> Rule) {
  // Of a coroutine's copy of a parameter, the parameter.
  Declared = dyn_cast_or_null<NamedDecl>(declaredAs(Declared));
  if (!Done.insert({CurrentBlock, CurrentIndex, iOperand, Declared}).second)
    return;
  CRowFinding Finding;
  Finding.Kind = Kind;
  Finding.Annotation =
      Rule ? *Rule
      : carries(Declared, EAnnotation::ActorEntriesOf)
          ? EAnnotation::ActorEntriesOf
      : carries(Declared, EAnnotation::ReturnsThreadLocal)
          ? EAnnotation::ReturnsThreadLocal
      : carries(Declared, EAnnotation::ReturnsGivenThreadLocal)
          ? EAnnotation::ReturnsGivenThreadLocal
          : EAnnotation::StaticStorage;
  Finding.At = iOperand < Instruction.OperandSources.size()
                   ? Instruction.OperandSources[iOperand]
                   : nullptr;
  Finding.Anchor = Instruction.Anchor;
  Finding.Declared = Declared;
  Report(Finding);
}

void CVerification::prove(EAnnotation Annotation, bool bProven,
                          const CInstruction &Instruction, unsigned iOperand,
                          const NamedDecl *Declared) {
  // A declaration may carry another rule's annotation too: the finding is
  // of the row that asks.
  if (!bProven)
    report(CRowFinding::EKind::Unproven, Instruction, iOperand, Declared,
           Annotation);
}

bool CVerification::proven(const COperand &Operand, CState &S,
                           CProofs &Seen) {
  switch (Operand.Kind) {
  case EOperand::Null:
    return true;
  case EOperand::Place:
  case EOperand::Address:
  case EOperand::Object:
    return isStaticPlace(Solver, Operand.Id);
  case EOperand::None:
  case EOperand::Function:
  case EOperand::Number:
  case EOperand::Unknown:
    return false;
  case EOperand::Register:
    break;
  }
  if (const auto Asked = Seen.find(Operand.Id); Asked != Seen.end())
    return Asked->second;
  Seen[Operand.Id] = false;
  const auto It = Definitions.find(Operand.Id);
  if (It == Definitions.end())
    return false;
  // Every definition (every arm of a conditional, reached or not).
  for (const auto &[Block, Index] : It->second) {
    const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
    bool bProven = false;
    switch (Made.Op) {
    case EOp::Load:
      bProven = loadProven(Made.Target, S, Seen);
      break;
    case EOp::Field:
      // Containment: a member that isn't a reference (of a member pointer,
      // some member of the object).
      bProven = !(isa_and_nonnull<FieldDecl>(Made.Declaration) &&
                  cast<FieldDecl>(Made.Declaration)
                      ->getType()
                      ->isReferenceType()) &&
                proven(Made.Target, S, Seen);
      break;
    case EOp::Base:
    case EOp::Element:
    case EOp::Deref:
    case EOp::Addr:
      bProven = proven(Made.Target, S, Seen);
      break;
    case EOp::Move:
      // Every arm, reached or not; an arm the lowering emitted nothing for
      // (the CFG drops the arm of a condition clang evaluates as a constant)
      // gives no value.
      bProven = !Made.Operands.empty() &&
                llvm::all_of(Made.Operands, [&](const COperand &Arm) {
                  return (Arm.Kind == EOperand::Register &&
                          !Definitions.contains(Arm.Id)) ||
                         proven(Arm, S, Seen);
                });
      break;
    case EOp::Pointer:
      // A cast that keeps the value (the address it designates): to a base or
      // a derived class, to other bytes of the same address, adding or
      // removing const, a dynamic cast (or null); a null-checked allocation
      // is the allocation or null. Not through an integer.
      switch (static_cast<EPointer>(Made.Kind)) {
      case EPointer::Base:
      case EPointer::Derived:
      case EPointer::Bits:
      case EPointer::Const:
      case EPointer::Unconst:
      case EPointer::Dynamic:
      case EPointer::OrNull:
        bProven = proven(Made.Operands.empty() ? Made.Target : Made.Operands[0],
                         S, Seen);
        break;
      case EPointer::FromInt:
      case EPointer::ToInt:
        break;
      }
      break;
    case EOp::PtrAdd:
      bProven = !Made.Operands.empty() && proven(Made.Operands[0], S, Seen);
      break;
    case EOp::Call:
    case EOp::Construct: {
      // A call of a function annotated on its result, or an awaited call of
      // a coroutine annotated so, made with nothing under initialization.
      const auto *Callee = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
      const bool bSource =
          (Made.Op == EOp::Construct ||
           !callNotNamed(static_cast<ECall>(Made.Kind))) &&
          ((Made.Awaited && sourceOf(Made.Awaited, ESite::AwaitResult)) ||
           (Callee && sourceOf(Callee, ESite::CallResult)));
      if (bSource)
        askedOfCall(Made);
      bProven = bSource && llvm::all_of(Made.Operands, [&](const COperand &Op) {
                  return givenValue(Op, S);
                });
      // A recognised move or forward gives its argument (a spelling, list
      // B): the same targets.
      if (!bSource)
        if (const COperand *Moved = movedArgument(Operand))
          bProven = proven(*Moved, S, Seen);
      break;
    }
    case EOp::Store:
    case EOp::Compute:
    case EOp::MkClosure:
    case EOp::Suspend:
    case EOp::Ret:
    case EOp::Coret:
    case EOp::RampRet:
    case EOp::Throw:
    case EOp::InitDone:
    case EOp::Decl:
    case EOp::Ends:
    case EOp::Unwound:
    case EOp::EndLife:
    case EOp::Param:
    case EOp::CatchParam:
    case EOp::Default:
    case EOp::FormFn:
    case EOp::Point:
    case EOp::Unknown:
      break;
    }
    if (!bProven)
      return false;
  }
  Seen[Operand.Id] = true;
  return true;
}

const COperand *CVerification::movedArgument(const COperand &Operand) const {
  if (Operand.Kind != EOperand::Register)
    return nullptr;
  const auto It = Definitions.find(Operand.Id);
  if (It == Definitions.end() || It->second.size() != 1)
    return nullptr;
  const CInstruction &Made =
      IR.Blocks[It->second[0].first].Instructions[It->second[0].second];
  const auto *Callee = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
  if (Made.Op != EOp::Call || !Callee ||
      callNotNamed(static_cast<ECall>(Made.Kind)))
    return nullptr;
  const CCallContract Contract = CDefaultContracts(Types).contractOf(
      Callee, Made.Operands.size(), ECallForm::Call);
  if (!Contract.bResolved || Contract.Result != EResult::Argument ||
      Contract.ResultArgument >= Made.Operands.size())
    return nullptr;
  return &Made.Operands[Contract.ResultArgument];
}

bool CVerification::loadProven(const COperand &Designated, CState &S,
                               CProofs &Seen) {
  storesByPlace();
  // A recognised move or forward designates what its argument designates.
  if (const COperand *Moved = movedArgument(Designated))
    return loadProven(*Moved, S, Seen);
  const llvm::SmallVector<const Decl *, 2> Named = namedAll(Designated);
  if (!Named.empty() && llvm::all_of(Named, [&](const Decl *Declared) {
        return Declared && !isa<FunctionDecl>(Declared) &&
               sourceOf(Declared, ESite::Load);
      })) {
    for (const Decl *Declared : Named)
      asked(Declared);
    return givenValue(Designated, S);
  }
  // A reference variable is what it is bound to (it is bound once and can't
  // be re-bound: a spelling, as the lowering's fold of a local reference,
  // §1.C.4, where it doesn't fold one).
  if (Designated.Kind == EOperand::Place &&
      Solver.place(Designated.Id).Root == ERoot::Local &&
      Solver.place(Designated.Id).Path.empty() && Named.size() == 1)
    if (const auto *Variable = dyn_cast_or_null<VarDecl>(Named.front());
        Variable && Variable->getType()->isReferenceType() &&
        !isa<ParmVarDecl>(Variable))
      if (const auto It = StoresInto.find(Designated.Id);
          It != StoresInto.end() && It->second.size() == 1)
        return proven(It->second.front(), S, Seen);
  // A local, a lifetime-extended temporary, a by-copy field of a lambda
  // called in place: every store into it proven.
  {
    llvm::SmallVector<unsigned, 2> Places;
    llvm::DenseSet<unsigned> FormSeen;
    formPlaces(Designated, Places, FormSeen);
    // Per place: an annotated declaration's (it has its value), or a local
    // proven by its stores.
    auto PlaceProven = [&](unsigned Place) {
      if (const Decl *Declared = declarationOf(Place);
          Declared && !isa<FunctionDecl>(Declared) &&
          sourceOf(Declared, ESite::Load)) {
        asked(Declared);
        return itsValue(S, Place);
      }
      if (captureCandidate(Place))
        return captureProven(Place, S, Seen);
      return localCandidate(Place) && localProven(Place, S);
    };
    if (!Places.empty() && llvm::any_of(Places, [&](unsigned Place) {
          return localCandidate(Place) || captureCandidate(Place);
        }))
      return llvm::all_of(Places, PlaceProven);
  }
  // A temporary of the same full expression: what it was made with.
  if ((Designated.Kind == EOperand::Place ||
       Designated.Kind == EOperand::Address ||
       Designated.Kind == EOperand::Object) &&
      Solver.place(Designated.Id).Root == ERoot::Temporary &&
      Solver.place(Designated.Id).Path.empty() &&
      TemporaryWrites.lookup(Designated.Id) == 1 &&
      !TemporaryAddressKept.contains(Designated.Id) &&
      !TemporaryLoaded.contains(Designated.Id))
    if (const auto It = TemporaryInit.find(Designated.Id);
        It != TemporaryInit.end())
      return proven(It->second, S, Seen);
  return false;
}

void CVerification::store(const CInstruction &Instruction, CState &S) {
  if (Instruction.Operands.empty())
    return;
  // A copy of a whole object gives each annotated member the value of the
  // same member, annotated alike.
  if (Instruction.Operands[0].Kind == EOperand::Object) {
    copied(Instruction, S, 0);
    return;
  }
  // A temporary made: what it is made with.
  if (Instruction.Target.Kind == EOperand::Place &&
      static_cast<EStore>(Instruction.Kind) == EStore::Init &&
      Solver.place(Instruction.Target.Id).Root == ERoot::Temporary &&
      Solver.place(Instruction.Target.Id).Path.empty()) {
    TemporaryInit[Instruction.Target.Id] = Instruction.Operands[0];
    TemporaryInitBy[Instruction.Target.Id] = &Instruction;
  }
  const CValue Destination = Solver.valueOf(S, Instruction.Target);
  // The sinks: the declarations the destination operand names, whatever
  // the object is (CONTRACTS.md §2.5.0); no view is followed through a cell
  // to a sink.
  llvm::SmallVector<const Decl *, 2> Sinks = named(Instruction.Target);
  for (const CTarget Target : Destination.Targets) {
    if (Target.kind() != ETarget::Place)
      continue;
    // A capture by a closure that leaves, made while what it captures is
    // under initialization: a read of each annotated member without its
    // value that the closure's own root, or a root of a closure made in it,
    // loads (CONTRACTS.md §2.5.0, after the sixth audit), wherever the
    // closure goes (given to a call, wrapped, kept).
    if (const int Closure = Solver.parentOf(Target.id());
        Closure >= 0 && LeavingClosures.contains(Closure) && Credits &&
        Credits->RootAsks)
      if (const QualType Type = Solver.placeType(Closure); !Type.isNull())
        if (const CXXRecordDecl *Class = Type->getAsCXXRecordDecl();
            Class && Class->isLambda())
          // Of a closure that leaves, a boundary (Assignment 91 item 4): what
          // its body reads isn't looked at, every annotated member without
          // its value is handed out; of one called in place, what its roots
          // ask.
          handedOut(Instruction, S, 0,
                    Solver.valueOf(S, Instruction.Operands[0]),
                    [&](const Decl *Member) {
                      return !closureInPlace(Class, Context) ||
                             askedOf(Credits->RootAsks(Class), Member);
                    });
    // An init capture of a closure that leaves, declared by the annotated
    // declaration its initializer loads (Assignment 91 item 4): judged where
    // the closure is made, as a store into that declaration (what it is
    // made with may not have its value yet).
    if (const int Closure = Solver.parentOf(Target.id());
        Closure >= 0 && LeavingClosures.contains(Closure) &&
        hasRow(Rows, EAnnotation::StaticStorage, ECell::Sink, ESite::Store))
      if (const QualType Type = Solver.placeType(Closure); !Type.isNull())
        if (const CXXRecordDecl *Class = Type->getAsCXXRecordDecl();
            Class && Class->isLambda() && !closureInPlace(Class, Context))
          if (const VarDecl *Captured = capturedVariable(
                  dyn_cast_or_null<FieldDecl>(declarationOf(Target.id())));
              Captured && Captured->isInitCapture())
            if (const ValueDecl *Source = captureDeclaration(Captured);
                Source && carries(Source, EAnnotation::StaticStorage))
              prove(EAnnotation::StaticStorage,
                    proven(Instruction.Operands[0], S), Instruction, 0,
                    dyn_cast<NamedDecl>(Source));
    const Decl *Declared = declarationOf(Target.id());
    // A capture: a member of a closure (a lambda's field; a block's member,
    // named by the variable it copies).
    const CPlace &Stored = Solver.place(Target.id());
    const bool bCapture = isCaptureMember(Stored);
    if (Credits && bCapture) {
      // (Of the rules judged without the lists: recorded by the solves
      // without them, which are those rules' (CFlowEngine::rulesOf).)
      if (!IR.bListFacts) {
        const bool bStatic =
            isStaticOrNull(Solver, Solver.valueOf(S, Instruction.Operands[0]));
        const auto [It, bNew] = Credits->Static.try_emplace(Declared, bStatic);
        if (!bNew)
          It->second = It->second && bStatic;
        // The rule's own proof of what the capture is made with (a by-copy
        // capture of a closure that is its own root is proven by it).
        const bool bProven = proven(Instruction.Operands[0], S);
        const auto [Was, bFirst] =
            Credits->Proven.try_emplace(Declared, bProven);
        if (!bFirst)
          Was->second = Was->second && bProven;
      }
      // Of the entries rows: the entry it is made with, by the source form
      // of the value (an annotated declaration loaded, an annotated call),
      // when proven so (localEntryProven's rule, entryProven).
      if (hasRow(Rows, EAnnotation::ActorEntriesOf, ECell::Source,
                 ESite::Load)) {
        CCaptureCredits::CEntryCapture Made;
        if (const std::optional<CEntryOf> Origin =
                entryOrigin(Instruction.Operands[0]);
            Origin && entryProven(Instruction.Operands[0], S, *Origin)) {
          Made.Of = Origin->Of;
          for (const CStep &Step : Origin->Path.Steps)
            Made.Steps.push_back(
                {static_cast<int>(Step.Kind), Step.Declaration});
        }
        const auto [Into, bNewEntry] =
            Credits->EntryOf.try_emplace(Declared, Made);
        if (!bNewEntry && (Into->second.Of != Made.Of ||
                           Into->second.Steps != Made.Steps))
          Into->second.Of = nullptr;
        // A by-reference capture (the credit of
        // DMibRunsGivenFunctionInPlace).
        if (const auto *Field = dyn_cast_or_null<FieldDecl>(Declared);
            Field && Field->getType()->isReferenceType() &&
            Solver.parentOf(Target.id()) >= 0)
          inPlaceCapture(Instruction, Field,
                         static_cast<unsigned>(Solver.parentOf(Target.id())),
                         S);
      }
    }
  }
  for (const Decl *Declared : Sinks) {
    EAnnotation Annotation;
    if (!sinkOf(Declared, ESite::Store, Annotation))
      continue;
    if (Annotation == EAnnotation::ActorEntriesOf) {
      // A pointer or reference D (form c): an entry of Member on the path
      // of the object it is a member of; a parameter on `This` of the
      // member function. A collection is replaced whole only by its own
      // operations (collectionCall), or here as a field made by a store.
      const auto *Value = dyn_cast<ValueDecl>(declaredAs(Declared));
      const FieldDecl *Of = verifiedEntriesOf(declaredAs(Declared));
      if (!Value || !Of)
        continue;
      const CEntryOf Expected{Of, isa<ParmVarDecl>(declaredAs(Declared))
                                      ? parameterPath(Declared)
                                      : holderPath(Instruction.Target)};
      if (entriesOfShape(Value->getType(), Of, Context) !=
          EEntriesOfShape::Points) {
        if (Instruction.Operands[0].Kind != EOperand::Null)
          prove(Annotation, false, Instruction, 0,
                dyn_cast<NamedDecl>(Declared));
        continue;
      }
      // A pointer cleared with its entry (DMibActorEntryCleared): its Member
      // can lose entries whenever the actor runs other code, so only what
      // was looked up in the store's synchronous step (lookedUpInStep).
      prove(Annotation,
            entryGiven(Instruction.Operands[0],
                       static_cast<EStore>(Instruction.Kind) == EStore::Bind,
                       S, Expected) &&
                (!creditedEntryCleared(declaredAs(Declared)) ||
                 lookedUpInStep(Instruction.Operands[0], CurrentBlock,
                                CurrentIndex)),
            Instruction, 0, dyn_cast<NamedDecl>(Declared));
      continue;
    }
    // A reference to an annotated slot, bound: only to such a slot.
    if (Annotation == EAnnotation::StaticStorage &&
        static_cast<EStore>(Instruction.Kind) == EStore::Bind &&
        staticStorageSlotReference(declaredAs(Declared))) {
      prove(Annotation, slotsCarry(Instruction.Operands[0], Annotation),
            Instruction, 0, dyn_cast<NamedDecl>(Declared));
      continue;
    }
    prove(Annotation, proven(Instruction.Operands[0], S), Instruction, 0,
          dyn_cast<NamedDecl>(Declared));
  }
  // The slot of an annotated collection a call gives, assigned (SlotResult):
  // what is put in it must be an entry, as into an annotated pointer named
  // directly.
  CCollection Collection;
  CEntryOf Expected;
  if (Sinks.empty() &&
      hasRow(Rows, EAnnotation::ActorEntriesOf, ECell::Sink,
             ESite::SlotResult) &&
      slotOfCall(Instruction.Target, Collection, Expected) &&
      !entryProven(Instruction.Operands[0], S, Expected))
    report(CRowFinding::EKind::Unproven, Instruction, 0,
           dyn_cast<NamedDecl>(Collection.Declared));
}

void CVerification::askedOfCall(const CInstruction &Made) {
  if (!Credits || !Credits->Asked)
    return;
  auto ClassOf = [&](QualType Type) {
    if (Type.isNull())
      return;
    if (Type->isReferenceType() || Type->isPointerType())
      Type = Type->getPointeeType();
    if (const auto *Class = Type->getAsCXXRecordDecl())
      asked(Class->getCanonicalDecl());
  };
  const auto *Callee = dyn_cast_or_null<FunctionDecl>(
      Made.Awaited ? Made.Awaited : Made.Declaration);
  if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
      Method && Method->isImplicitObjectMemberFunction())
    asked(Method->getParent()->getCanonicalDecl());
  if (Callee)
    for (const ParmVarDecl *Parameter : Callee->parameters())
      ClassOf(Parameter->getType());
  for (const COperand &Operand : Made.Operands)
    for (const Decl *Declared : named(Operand))
      asked(Declared);
}

bool CVerification::askedOf(const llvm::DenseSet<const Decl *> *Asked,
                            const Decl *Member) const {
  if (!Asked || !Member)
    return false;
  // A closure root that isn't analysed asks everything (FlowEngine).
  if (Asked->contains(Member) || Asked->contains(nullptr))
    return true;
  for (const Decl *Each : *Asked)
    if (const auto *Class = dyn_cast<CXXRecordDecl>(Each)) {
      llvm::SmallVector<const FieldDecl *, 4> Members;
      llvm::DenseSet<const Decl *> Seen;
      annotatedMembers(Context.getCanonicalTagType(Class), Members, Seen);
      if (llvm::is_contained(Members, Member))
        return true;
    }
  return false;
}

void CVerification::annotatedMembers(
    QualType Type, llvm::SmallVectorImpl<const FieldDecl *> &Out,
    llvm::DenseSet<const Decl *> &Seen) const {
  if (Type.isNull())
    return;
  const auto *Class = Type.getNonReferenceType()
                          ->getBaseElementTypeUnsafe()
                          ->getAsCXXRecordDecl();
  if (!Class || !Class->hasDefinition() || !Seen.insert(Class).second)
    return;
  Class = Class->getDefinition();
  for (const CXXBaseSpecifier &Base : Class->bases())
    annotatedMembers(Base.getType(), Out, Seen);
  for (const FieldDecl *Field : Class->fields()) {
    EAnnotation Annotation;
    if (sinkOf(Field, ESite::Store, Annotation))
      Out.push_back(Field);
    else if (!Field->getType()->isReferenceType())
      annotatedMembers(Field->getType(), Out, Seen);
  }
}

void CVerification::handedOut(const CInstruction &Instruction, CState &S,
                              unsigned iOperand, const CValue &Given,
                              llvm::function_ref<bool(const Decl *)> Read) {
  for (const CTarget Target : Given.Targets) {
    if (Target.kind() != ETarget::Place || Solver.hasItsValue(S, Target.id()))
      continue;
    EAnnotation Annotation;
    if (const Decl *Own = declarationOf(Target.id());
        Own && sinkOf(Own, ESite::Store, Annotation) && Read(Own))
      report(CRowFinding::EKind::NoValue, Instruction, iOperand,
             dyn_cast<NamedDecl>(Own));
    llvm::SmallVector<CStep, 4> Path;
    partsWithoutValue(Solver.placeType(Target.id()), Target.id(), Path,
                      Instruction, S, iOperand, Read);
  }
}

void CVerification::partsWithoutValue(QualType Type, unsigned Object,
                                      llvm::SmallVectorImpl<CStep> &Path,
                                      const CInstruction &Instruction,
                                      CState &S, unsigned iOperand,
                                      llvm::function_ref<bool(const Decl *)> Read) {
  if (Type.isNull())
    return;
  const auto *Class = Type.getNonReferenceType()->getAsCXXRecordDecl();
  if (!Class || !Class->hasDefinition())
    return;
  Class = Class->getDefinition();
  // A member of a base is named on the object (LOWERING.md §1, N6).
  for (const CXXBaseSpecifier &Base : Class->bases())
    partsWithoutValue(Base.getType(), Object, Path, Instruction, S, iOperand,
                      Read);
  for (const FieldDecl *Field : Class->fields()) {
    if (Field->getType()->isReferenceType())
      continue;
    Path.push_back({EStep::Field, Field, -1});
    const unsigned Member = Solver.stepped(Object, Path);
    if (!Solver.hasItsValue(S, Member)) {
      EAnnotation Annotation;
      if (sinkOf(Field, ESite::Store, Annotation)) {
        if (Read(Field))
          report(CRowFinding::EKind::NoValue, Instruction, iOperand, Field);
      }
      else if (Field->getType()->isArrayType()) {
        // An array not made yet: every annotated member of its elements.
        llvm::SmallVector<const FieldDecl *, 4> Members;
        llvm::DenseSet<const Decl *> Seen;
        annotatedMembers(Field->getType(), Members, Seen);
        for (const FieldDecl *Each : Members)
          if (Read(Each))
            report(CRowFinding::EKind::NoValue, Instruction, iOperand, Each);
      } else
        partsWithoutValue(Field->getType(), Object, Path, Instruction, S,
                          iOperand, Read);
    }
    Path.pop_back();
  }
}

void CVerification::copied(const CInstruction &Instruction, CState &S,
                           unsigned iOperand) {
  if (iOperand >= Instruction.Operands.size())
    return;
  const CValue Source = Solver.valueOf(S, Instruction.Operands[iOperand]);
  QualType Type;
  bool bWithout = false;
  for (const CTarget Target : Source.Targets)
    if (Target.kind() == ETarget::Place) {
      if (Type.isNull())
        Type = Solver.placeType(Target.id());
      bWithout |= !Solver.hasItsValue(S, Target.id());
    }
  if (!bWithout)
    return;
  llvm::SmallVector<const FieldDecl *, 4> Members;
  llvm::DenseSet<const Decl *> Seen;
  annotatedMembers(Type, Members, Seen);
  for (const FieldDecl *Member : Members)
    report(CRowFinding::EKind::NoValue, Instruction, iOperand, Member);
}

bool CVerification::kept(const COperand &Object,
                         llvm::DenseSet<unsigned> &Seen) const {
  if (Object.Kind != EOperand::Place)
    return Object.Kind != EOperand::None;
  const CPlace &Made = Solver.place(Object.Id);
  if (Made.Root != ERoot::Temporary || !Made.Path.empty())
    return true;
  // A temporary a local reference is bound to (the reference folded by the
  // lowering, IR.Bindings) lives as long as that reference, beyond its full
  // expression: kept, as by a local.
  if (llvm::any_of(IR.Bindings, [&](const CDiscard &Binding) {
        return Binding.Value.Kind == EOperand::Address &&
               Binding.Value.Id == Object.Id;
      }))
    return true;
  if (!Seen.insert(Object.Id).second)
    return false;
  const auto It = Uses.find(Object.Id);
  if (It == Uses.end())
    return false;
  const auto *Class = Made.Type.isNull()
                          ? nullptr
                          : Made.Type->getAsCXXRecordDecl();
  for (const CUse &Use : It->second) {
    const CInstruction &User = IR.Blocks[Use.Block].Instructions[Use.Index];
    switch (User.Op) {
    case EOp::Call: {
      const auto *Callee = dyn_cast_or_null<FunctionDecl>(User.Declaration);
      const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
      // A call of its own: what it gives is judged in turn when it holds
      // or can refer to the bound call; a future or anything else runs or
      // takes it.
      if (Use.Operand == 0 && Method && !Method->isStatic() && Class &&
          (Method->getParent()->getCanonicalDecl() ==
               Class->getCanonicalDecl() ||
           Class->isDerivedFrom(Method->getParent()))) {
        if (holds(Method->getReturnType(), Made.Type) &&
            kept(User.Target, Seen))
          return true;
        continue;
      }
      // The operand of a `co_await`.
      if (Callee && (Callee->getOverloadedOperator() == OO_Coawait ||
                     (Callee->getIdentifier() &&
                      Callee->getName() == "await_transform")))
        continue;
      // An argument of a free or static function (or an explicit object):
      // by the parameter's declaration (Assignment 91). A recognised move or
      // forward gives it back; a reference or pointer to const keeps nothing
      // unless declared `DMibKeepsArgument` (the axiom); a parameter declared
      // `DMibRunsGivenFunctionInPlace` runs it during the call; anything else
      // (by value, an rvalue or forwarding reference, a non-const view, a
      // C-variadic argument) can keep it. What the call gives is followed as
      // the object's own call is.
      if (!Method || !Method->isImplicitObjectMemberFunction()) {
        if (!Callee)
          return true;
        if (Use.Operand == 0 && givesItsArgumentBack(Callee)) {
          if (kept(User.Target, Seen))
            return true;
          continue;
        }
        if (Use.Operand >= Callee->getNumParams())
          return true;
        const ParmVarDecl *Parameter = Callee->getParamDecl(Use.Operand);
        const QualType Type = Parameter->getType();
        const bool bConstView =
            (Type->isReferenceType() || Type->isPointerType()) &&
            Type->getPointeeType().isConstQualified();
        if (bConstView ? keepsArgument(Callee, Use.Operand)
                       : !hasAnnotation(Parameter,
                                        AnnotationRunsGivenFunctionInPlace))
          return true;
        if (holds(Callee->getReturnType(), Made.Type) &&
            kept(User.Target, Seen))
          return true;
        continue;
      }
      // Of a member function, what keeps it is what holds it after the call:
      // the object, when its type holds or can refer to it and the object is
      // kept itself (a temporary of the same full expression isn't), and
      // what the call gives, followed as the object's own call is (`+` of
      // two bound calls gives a pack holding both).
      if (Method->isStatic())
        continue;
      if (holds(Context.getCanonicalTagType(Method->getParent()), Made.Type) &&
          (User.Operands.empty() ||
           kept(User.Operands[0].Kind == EOperand::Address ||
                        User.Operands[0].Kind == EOperand::Object
                    ? COperand{EOperand::Place, User.Operands[0].Id}
                    : User.Operands[0],
                Seen)))
        return true;
      if (holds(Method->getReturnType(), Made.Type) && kept(User.Target, Seen))
        return true;
      continue;
    }
    case EOp::Construct:
    case EOp::Store: {
      if (User.Target.Kind == EOperand::Place &&
          User.Target.Id == Object.Id)
        continue;
      // An object under construction that holds or can refer to it.
      const auto *Constructor =
          dyn_cast_or_null<CXXConstructorDecl>(User.Declaration);
      if (User.Op == EOp::Construct &&
          (!Constructor ||
           holds(Context.getCanonicalTagType(Constructor->getParent()),
                 Made.Type)) &&
          kept(User.Target, Seen))
        return true;
      if (User.Op == EOp::Store)
        return true;
      continue;
    }
    default:
      continue;
    }
  }
  return false;
}

void CVerification::bound(const CInstruction &Instruction,
                          const CBoundCall &Bound, CState &S) {
  llvm::DenseSet<unsigned> Seen;
  const bool bKept = !Bound.bCopies && kept(Instruction.Target, Seen);
  const auto *Method = dyn_cast<CXXMethodDecl>(Bound.Target);
  const unsigned Skip =
      Method && Method->isExplicitObjectMemberFunction() ? 1 : 0;
  for (unsigned iParameter = Skip; iParameter < Bound.Target->getNumParams();
       ++iParameter) {
    const unsigned iOperand = Bound.FirstOperand + iParameter - Skip;
    if (iOperand >= Instruction.Operands.size())
      break;
    const ParmVarDecl *Parameter = Bound.Target->getParamDecl(iParameter);
    EAnnotation Annotation;
    if (!sinkOf(Parameter, ESite::BoundArgument, Annotation))
      continue;
    // The binder takes each argument by reference: the operand is what the
    // argument designates.
    const CValue Given = Solver.valueOf(S, Instruction.Operands[iOperand]);
    if (bKept) {
      // Kept by reference: only an lvalue naming a declaration annotated
      // alike (its value can't change before the call runs).
      // (Of the entries rows nothing: an actor's member function runs on no
      // object path the argument can be an entry on, as the old engine has
      // it.)
      const bool bNamed =
          Annotation != EAnnotation::ActorEntriesOf &&
          Given.Targets.size() == 1 &&
          Given.Targets[0].kind() == ETarget::Place &&
          declarationOf(Given.Targets[0].id()) &&
          carries(declarationOf(Given.Targets[0].id()), Annotation);
      if (!bNamed)
        report(CRowFinding::EKind::Unproven, Instruction, iOperand, Parameter);
      continue;
    }
    // A prvalue: the value its temporary was made with; an array: what it
    // decays to at the member function's parameter.
    const bool bArray =
        Given.Targets.size() == 1 &&
        Given.Targets[0].kind() == ETarget::Place &&
        !Solver.placeType(Given.Targets[0].id()).isNull() &&
        Solver.placeType(Given.Targets[0].id())
            ->getUnqualifiedDesugaredType()
            ->isArrayType();
    CProofs Seen;
    if (Annotation == EAnnotation::ActorEntriesOf) {
      // An actor's member function runs on no object path here: only null
      // (what the argument designates, the value its temporary was made
      // with).
      const CEntryOf Expected{verifiedEntriesOf(declaredAs(Parameter)), {}};
      prove(Annotation,
            !Parameter->getType()->isReferenceType() &&
                entryLoaded(Instruction.Operands[iOperand], S, Expected, Seen),
            Instruction, iOperand, Parameter);
      continue;
    }
    const bool bProven =
        Parameter->getType()->isReferenceType() || bArray
            ? proven(Instruction.Operands[iOperand], S)
            : loadProven(Instruction.Operands[iOperand], S, Seen);
    prove(Annotation, bProven, Instruction, iOperand, Parameter);
  }
}

void CVerification::call(const CInstruction &Instruction, CState &S) {
  const auto *Callee = dyn_cast_or_null<FunctionDecl>(Instruction.Declaration);
  if (!Callee)
    return;
  // The root's result object made by a call of a function annotated alike,
  // of a rule whose annotated call is a SOURCE (its result is proven by the
  // annotation); a nested call of a rule without one (`DMibReturnsPart`, whose
  // result is a part only of what the callee is given) is judged at the
  // return like any other.
  if (Instruction.Target.Kind == EOperand::Place &&
      Solver.place(Instruction.Target.Id).Root == ERoot::ReturnSlot &&
      Solver.place(Instruction.Target.Id).Path.empty())
    if (const auto *Function = dyn_cast_or_null<FunctionDecl>(IR.Owner)) {
      EAnnotation Annotation;
      bReturnSlotFromSource =
          bReturnSlotFromSource ||
          (sinkOf(Function, ESite::Return, Annotation) &&
           hasRow(Rows, Annotation, ECell::Source, ESite::CallResult) &&
           carries(Callee, Annotation));
    }
  // A copy or move of a whole object (a constructor or an assignment of its
  // class): its source is read.
  if (const auto *Method = dyn_cast<CXXMethodDecl>(Callee))
    if (const auto *Constructor = dyn_cast<CXXConstructorDecl>(Method);
        (Constructor && Constructor->isCopyOrMoveConstructor() &&
         Instruction.Op == EOp::Construct) ||
        ((Method->isCopyAssignmentOperator() ||
          Method->isMoveAssignmentOperator()) &&
         Instruction.Op == EOp::Call))
      copied(Instruction, S, Instruction.Op == EOp::Construct ? 0 : 1);
  // An actor call the binder models: its arguments are the member
  // function's.
  if (const std::optional<CBoundCall> Bound = boundCallOf(Instruction)) {
    bound(Instruction, *Bound, S);
    return;
  }
  // The operands are the arguments in parameter order, the object first of
  // a member function with an implicit object (LOWERING.md §3).
  const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
  const unsigned Offset =
      Instruction.Op == EOp::Call && Method &&
              Method->isImplicitObjectMemberFunction() &&
              !isa<CXXConstructorDecl>(Method)
          ? 1
          : 0;
  // A `co_return`'s promise call: its argument is the coroutine's result.
  if (Instruction.bCoreturn) {
    const auto *Coroutine = dyn_cast_or_null<FunctionDecl>(IR.Owner);
    EAnnotation Annotation;
    if (!Coroutine || Instruction.Operands.size() < 2 ||
        !sinkOf(Coroutine, ESite::Coreturn, Annotation))
      return;
    prove(Annotation, coreturnedProven(Instruction, S), Instruction, 1,
          Coroutine);
    return;
  }
  for (unsigned iOperand = Offset; iOperand < Instruction.Operands.size();
       ++iOperand) {
    const unsigned iParameter = iOperand - Offset;
    if (iParameter >= Callee->getNumParams())
      break;
    const ParmVarDecl *Parameter = Callee->getParamDecl(iParameter);
    const COperand &Operand = Instruction.Operands[iOperand];
    // A default argument is judged where it is written (its own root).
    if (Operand.Kind == EOperand::Register && Defaults.contains(Operand.Id))
      continue;
    EAnnotation Annotation;
    if (!sinkOf(Parameter, ESite::Argument, Annotation))
      continue;
    if (Annotation == EAnnotation::ActorEntriesOf) {
      // An entry on the path of the object the member function is called on
      // (not a constructor's: the old engine asks no path there).
      CEntryOf Expected{verifiedEntriesOf(declaredAs(Parameter)), {}};
      if (Offset == 1 && !Instruction.Operands.empty())
        Expected.Path = objectPath(Instruction.Operands[0]);
      prove(Annotation,
            entryGiven(Operand, Parameter->getType()->isReferenceType(), S,
                       Expected),
            Instruction, iOperand, Parameter);
      continue;
    }
    // A reference to an annotated slot: bound only to a slot carrying the
    // annotation.
    if (Annotation == EAnnotation::StaticStorage &&
        staticStorageSlotReference(Parameter)) {
      prove(Annotation, slotsCarry(Operand, Annotation), Instruction, iOperand,
            Parameter);
      continue;
    }
    prove(Annotation, proven(Operand, S), Instruction, iOperand,
          Parameter);
  }
}

bool CVerification::slotsCarry(const COperand &Operand,
                               EAnnotation Annotation) const {
  llvm::SmallVector<const Decl *, 2> Named;
  Solver.namedDeclarations(Operand, Named);
  return !Named.empty() && llvm::all_of(Named, [&](const Decl *Declared) {
    return Declared && carries(Declared, Annotation);
  });
}

void CVerification::formViews(const COperand &Operand,
                              const CInstruction *User, unsigned Slot,
                              llvm::SmallVectorImpl<const Decl *> &Out,
                              llvm::DenseSet<unsigned> &Seen,
                              bool bWithoutConst) const {
  auto Add = [&](const Decl *Declared) {
    if (Declared && !llvm::is_contained(Out, Declared))
      Out.push_back(Declared);
  };
  switch (Operand.Kind) {
  case EOperand::Place:
  case EOperand::Address:
  case EOperand::Object:
    if (!(User && Slot < 32 && Slot != ConstResultBit &&
          Slot != DiscardedResultBit &&
          ((User->ConstViews >> Slot) & 1) && !bWithoutConst))
      Add(declarationOf(Operand.Id));
    return;
  case EOperand::Register:
    break;
  case EOperand::None:
  case EOperand::Null:
  case EOperand::Function:
  case EOperand::Number:
  case EOperand::Unknown:
    return;
  }
  if (!Seen.insert(Operand.Id).second)
    return;
  const auto It = Definitions.find(Operand.Id);
  if (It == Definitions.end())
    return;
  for (const auto &[Block, Index] : It->second) {
    const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
    switch (Made.Op) {
    case EOp::Field:
      if (!((Made.ConstViews >> ConstSelfBit) & 1) || bWithoutConst)
        Add(Made.Declaration);
      break;
    case EOp::Move:
      for (unsigned k = 0; k < Made.Operands.size(); ++k)
        formViews(Made.Operands[k], &Made, k, Out, Seen, bWithoutConst);
      break;
    case EOp::Addr:
    case EOp::Deref:
      formViews(Made.Target, &Made, ConstTargetBit, Out, Seen,
                bWithoutConst);
      break;
    case EOp::Pointer:
      // A conversion keeps the view, to const or from it as well: its
      // constness is the formation's (CONTRACTS.md §2.5.0, 2026-12-03); from
      // or to an integer it is no view.
      switch (static_cast<EPointer>(Made.Kind)) {
      case EPointer::Unconst: {
        // A cast that removes const FORMS a non-const view, where it is
        // written (CONTRACTS.md §2.5.0, "A cast that removes const forms a
        // view"), whatever the operand's own formation was: of the
        // declarations malterlib-cast-away-const's peeling traces its operand
        // back to, which the lowering put on it (§2.12 phase 2), and of those
        // the IR names it by (a reference the peeling doesn't follow into a
        // closure, which the IR folds to its place).
        for (const ValueDecl *Declared : Made.Traced)
          Add(Declared);
        llvm::SmallVector<const Decl *, 2> Named;
        Solver.namedDeclarations(Made.Operands.empty() ? Made.Target
                                                       : Made.Operands[0],
                                 Named);
        for (const Decl *Declared : Named)
          if (Declared)
            Add(Declared);
        break;
      }
      case EPointer::Const:
      case EPointer::Base:
      case EPointer::Derived:
      case EPointer::Bits:
      case EPointer::Dynamic:
      case EPointer::OrNull:
        if (Made.Operands.empty())
          formViews(Made.Target, &Made, ConstTargetBit, Out, Seen,
                bWithoutConst);
        else
          formViews(Made.Operands[0], &Made, 0, Out, Seen, bWithoutConst);
        break;
      case EPointer::FromInt:
      case EPointer::ToInt:
        break;
      }
      break;
    default:
      // A loaded or computed value: no view formed here.
      break;
    }
  }
}

bool CVerification::ownerConstTwinArgument(const CInstruction &Instruction,
                                          unsigned iOperand) const {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Instruction.Declaration);
  if (Instruction.Op != EOp::Call || !onObject(Method) || !Types ||
      iOperand >= Instruction.Operands.size() || iOperand < 1 ||
      callNotNamed(static_cast<ECall>(Instruction.Kind)))
    return false;
  const QualType Object =
      !Instruction.OperandOwnTypes.empty() &&
              !Instruction.OperandOwnTypes[0].empty()
          ? Instruction.OperandOwnTypes[0].front()
          : Context.getCanonicalTagType(Method->getParent());
  return !Object.isNull() &&
         Types->is(Object->isPointerType() ? Object->getPointeeType()
                                           : Object.getNonReferenceType(),
                   KindOwner) &&
         parameterConstTwin(Method, iOperand - objectShift(Method), Context);
}

bool CVerification::boundToSlotReference(const CInstruction &Instruction,
                                         unsigned iOperand,
                                         EAnnotation Annotation) const {
  if (Annotation != EAnnotation::StaticStorage)
    return false;
  if (Instruction.Op == EOp::Store) {
    if (iOperand != 0 ||
        static_cast<EStore>(Instruction.Kind) != EStore::Bind)
      return false;
    const llvm::SmallVector<const Decl *, 2> Sinks = named(Instruction.Target);
    return !Sinks.empty() && llvm::all_of(Sinks, [](const Decl *Declared) {
      return staticStorageSlotReference(declaredAs(Declared));
    });
  }
  if (Instruction.Op != EOp::Call && Instruction.Op != EOp::Construct)
    return false;
  const auto *Callee = dyn_cast_or_null<FunctionDecl>(Instruction.Declaration);
  if (!Callee || iOperand >= Instruction.Operands.size() ||
      boundCallOf(Instruction))
    return false;
  const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
  const unsigned Offset =
      Instruction.Op == EOp::Call && Method &&
              Method->isImplicitObjectMemberFunction() &&
              !isa<CXXConstructorDecl>(Method)
          ? 1
          : 0;
  if (iOperand < Offset || iOperand - Offset >= Callee->getNumParams())
    return false;
  return staticStorageSlotReference(
      Callee->getParamDecl(iOperand - Offset));
}

void CVerification::constParameterKept(const CInstruction &Instruction,
                                       unsigned iOperand, CState &S,
                                       const CValue &Own) {
  if (!hasRow(Rows, EAnnotation::KeepsArgument, ECell::Leaving,
              ESite::ConstParameterKept))
    return;
  switch (Instruction.Op) {
  // Stored into a local of the function: still the call's; into anything
  // else (a member, a global, what a pointer designates, a capture of a
  // closure that leaves), kept.
  case EOp::Store: {
    if (iOperand != 0)
      return;
    const CValue Destination = Solver.valueOf(S, Instruction.Target);
    if (!Destination.Targets.empty() &&
        llvm::all_of(Destination.Targets, [&](const CTarget Target) {
          if (Target.kind() != ETarget::Place)
            return false;
          const ERoot Root = Solver.place(Target.id()).Root;
          if (Root != ERoot::Local && Root != ERoot::Temporary)
            return false;
          const int Closure = Solver.parentOf(Target.id());
          return Closure < 0 || !LeavingClosures.contains(Closure);
        }))
      return;
    break;
  }
  // Returned by reference or pointer: the caller can keep it.
  case EOp::Ret: {
    const auto *Function = dyn_cast_or_null<FunctionDecl>(IR.Owner);
    if (!Function || (!Function->getReturnType()->isReferenceType() &&
                      !Function->getReturnType()->isPointerType()))
      return;
    break;
  }
  // Given to a parameter declared to keep it.
  case EOp::Call:
  case EOp::Construct: {
    const auto *Callee =
        dyn_cast_or_null<FunctionDecl>(Instruction.Declaration);
    if (!Callee || iOperand >= Instruction.Operands.size() ||
        boundCallOf(Instruction))
      return;
    const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
    const unsigned Offset =
        Instruction.Op == EOp::Call && Method &&
                Method->isImplicitObjectMemberFunction() &&
                !isa<CXXConstructorDecl>(Method)
            ? 1
            : 0;
    if (iOperand < Offset || iOperand - Offset >= Callee->getNumParams() ||
        !keepsArgument(Callee, iOperand - Offset))
      return;
    break;
  }
  case EOp::RampRet:
  case EOp::Unknown:
    break;
  default:
    return;
  }
  // A pointer parameter's value, loaded from its own (unchanged) slot,
  // through conversions that keep it.
  if (iOperand < Instruction.Operands.size()) {
    COperand Given = Instruction.Operands[iOperand];
    for (int Depth = 0; Depth < 8; ++Depth) {
      const CInstruction *Made = definition(Given);
      if (!Made)
        break;
      if (Made->Op == EOp::Pointer && !Made->Operands.empty() &&
          (static_cast<EPointer>(Made->Kind) == EPointer::Base ||
           static_cast<EPointer>(Made->Kind) == EPointer::Derived ||
           static_cast<EPointer>(Made->Kind) == EPointer::Const)) {
        Given = Made->Operands[0];
        continue;
      }
      if (Made->Op != EOp::Load || Made->Target.Kind != EOperand::Place)
        break;
      const CPlace &Slot = Solver.place(Made->Target.Id);
      const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(
          declaredAs(Slot.anchorDecl()));
      if (Slot.Root == ERoot::Local && Slot.Path.empty() && Parameter &&
          Parameter->getType()->isPointerType() &&
          dyn_cast<Decl>(Parameter->getDeclContext()) == IR.Owner &&
          carries(Parameter, EAnnotation::KeepsArgument) &&
          llvm::none_of(Stores, [&](const CInstruction *Store) {
            return Store->Target.Kind == EOperand::Place &&
                   Store->Target.Id == Made->Target.Id;
          }))
        report(CRowFinding::EKind::Unfollowed, Instruction, iOperand,
               Parameter, EAnnotation::KeepsArgument);
      break;
    }
  }
  for (const CTarget Target : Own.Targets) {
    if (Target.kind() != ETarget::Place)
      continue;
    const CPlace &Kept = Solver.place(Target.id());
    if (Kept.Root != ERoot::ParamReferent)
      continue;
    const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(Kept.anchorDecl());
    if (Parameter &&
        dyn_cast<Decl>(Parameter->getDeclContext()) == IR.Owner &&
        carries(Parameter, EAnnotation::KeepsArgument))
      report(CRowFinding::EKind::Unfollowed, Instruction,
             iOperand < Instruction.Operands.size() ? iOperand : ~0u,
             Parameter, EAnnotation::KeepsArgument);
  }
}

void CVerification::functionLeaves(const CInstruction &Instruction,
                                   unsigned iOperand, CState &S,
                                   const CValue &Own) {
  if (llvm::none_of(Rows, [](const CRow &Row) {
        return Row.Cell == ECell::Leaving && Row.Site == ESite::FunctionLeaves;
      }))
    return;
  if (Instruction.Op == EOp::Call) {
    // The call through it: its use.
    if (iOperand == ~0u)
      return;
    if (iOperand < Instruction.Operands.size() &&
        givesItsArgumentBack(
            dyn_cast_or_null<FunctionDecl>(Instruction.Declaration)))
      return;
  }
  // Stored into a local of the function: followed (a call through the local
  // is the function's); into a capture of a closure that leaves, or
  // anything else, it leaves.
  if (Instruction.Op == EOp::Store) {
    const CValue Destination = Solver.valueOf(S, Instruction.Target);
    const bool bLocal =
        !Destination.Targets.empty() &&
        llvm::all_of(Destination.Targets, [&](const CTarget Target) {
          if (Target.kind() != ETarget::Place)
            return false;
          const ERoot Root = Solver.place(Target.id()).Root;
          if (Root != ERoot::Local && Root != ERoot::Temporary)
            return false;
          const int Closure = Solver.parentOf(Target.id());
          return Closure < 0 || !LeavingClosures.contains(Closure);
        });
    if (bLocal)
      return;
  }
  // What a call of a function declared DMibDropsAnnotation gives
  // (`fg_Unannotated`), through conversions: the user's explicit word.
  if (iOperand < Instruction.Operands.size()) {
    COperand Given = Instruction.Operands[iOperand];
    for (int Depth = 0; Depth < 8; ++Depth) {
      const CInstruction *Made = definition(Given);
      if (!Made)
        break;
      if (Made->Op == EOp::Call) {
        if (dropsAnnotation(dyn_cast_or_null<FunctionDecl>(Made->Declaration)))
          return;
        break;
      }
      // (A place step's operand is its Target: LOWERING.md §3.)
      if (Made->Op == EOp::Addr || Made->Op == EOp::Deref)
        Given = Made->Target;
      else if (Made->Op == EOp::Pointer && !Made->Operands.empty())
        Given = Made->Operands[0];
      else
        break;
    }
  }
  for (const CTarget Target : Own.Targets) {
    if (Target.kind() != ETarget::Function)
      continue;
    const FunctionDecl *Function = Solver.functionOf(Target);
    if (!Function)
      continue;
    for (const CRow &Row : Rows)
      if (Row.Cell == ECell::Leaving && Row.Site == ESite::FunctionLeaves &&
          carries(Function, Row.Annotation))
        report(CRowFinding::EKind::PointerToFunction, Instruction,
               iOperand < Instruction.Operands.size() ? iOperand : ~0u,
               Function, Row.Annotation);
  }
}

void CVerification::leavesAt(unsigned Block, unsigned Index,
                            unsigned iOperand, CState &S, const CValue &Own,
                            const CValue &, bool) {
  CurrentBlock = Block;
  CurrentIndex = Index;
  const CInstruction &Instruction = IR.Blocks[Block].Instructions[Index];
  const bool bOperand =
      iOperand < Instruction.Operands.size() || iOperand == TargetOperand;
  if (!bOperand && iOperand != ~0u)
    return;
  const COperand Operand = iOperand == TargetOperand ? Instruction.Target
                           : iOperand == ~0u
                               ? (Instruction.Op == EOp::Call
                                      ? Instruction.Callee
                                      : Instruction.Target)
                               : Instruction.Operands[iOperand];
  // A default argument is judged where it is written.
  if (Operand.Kind == EOperand::Register && Defaults.contains(Operand.Id))
    return;
  // Given to a function declared DMibDropsAnnotation (`fg_Unannotated`): the
  // user's explicit word that what it names loses its annotation there
  // (Assignment 91 item 2).
  if (Instruction.Op == EOp::Call && iOperand < Instruction.Operands.size() &&
      dropsAnnotation(dyn_cast_or_null<FunctionDecl>(Instruction.Declaration)))
    return;
  functionLeaves(Instruction, iOperand, S, Own);
  constParameterKept(Instruction, iOperand, S, Own);
  // A cast that removes const FORMS a non-const view where it is written
  // (CONTRACTS.md §2.5.0, "A cast that removes const forms a view"): of the
  // declarations malterlib-cast-away-const's peeling traces its operand back
  // to (the lowering's Traced), judged where the view is used, as any view
  // formed (formViews names them through the conversion to const). Of what
  // traces to no declaration (a call's result, a struct member's value, a
  // capture), malterlib-cast-away-const reports the cast at the site when
  // it runs; when it doesn't, Unfollowed here, for each rule with a slot or
  // collection of the type the result points or refers to (CONTRACTS.md
  // §2.12 phase 2). `this` names the object the member function is called
  // on, and the function's own parameter (its value, or what a reference
  // parameter refers to) names that parameter: what a function does to what
  // it is given is judged where it is called; an annotated parameter is the
  // rule's.
  if (Instruction.Op == EOp::Pointer &&
      static_cast<EPointer>(Instruction.Kind) == EPointer::Unconst) {
    auto OwnObject = [&](const COperand &Given) {
      unsigned Place = ~0u;
      if (Given.Kind == EOperand::Address || Given.Kind == EOperand::Place)
        Place = Given.Id;
      else if (const CInstruction *Made = definition(Given);
               Made && Made->Op == EOp::Load &&
               Made->Target.Kind == EOperand::Place &&
               Solver.place(Made->Target.Id).Root == ERoot::Local)
        Place = Made->Target.Id;
      if (Place == ~0u || !Solver.place(Place).Path.empty())
        return false;
      const CPlace &Root = Solver.place(Place);
      if (Root.Root == ERoot::This)
        return Given.Kind != EOperand::Register;
      if (Root.Root != ERoot::ParamReferent && Root.Root != ERoot::Local)
        return false;
      const auto *Parameter =
          dyn_cast_or_null<ParmVarDecl>(Root.anchorDecl());
      if (!Parameter)
        return false;
      for (const CRow &Row : Rows)
        if (carries(Parameter, Row.Annotation))
          return false;
      return true;
    };
    if (OwnObject(Operand))
      return;
    // A traced declaration the operand doesn't name in the IR (the peeling
    // went through a pointer local written only by its initializer, a
    // reference local): a store through the cast's result names no
    // declaration and is no sink, so the view isn't consumed by it: a
    // leaving here. Every other use is judged where the view goes
    // (formViews names it).
    llvm::SmallVector<const Decl *, 2> Named;
    Solver.namedDeclarations(Operand, Named);
    bool bStored = false;
    for (const ValueDecl *Traced : Instruction.Traced) {
      if (llvm::is_contained(Named, Traced))
        continue;
      if (!bStored)
        bStored = !usedOnlyAs(Instruction, [](const CInstruction &User,
                                              unsigned iOperand) {
          return !(User.Op == EOp::Store && iOperand == TargetOperand);
        });
      if (!bStored)
        break;
      for (const CRow &Row : Rows)
        if (Row.Cell == ECell::Leaving &&
            Row.Site == ESite::MutableViewEscapes &&
            carries(Traced, Row.Annotation) &&
            !(Row.Annotation == EAnnotation::ActorEntriesOf &&
              entriesExcluded(IR.Owner)))
          reportAtInstruction(CRowFinding::EKind::Unfollowed, Instruction,
                              Traced, Row.Annotation);
    }
    // What traces to no declaration: the IR may still name it (a folded
    // local reference: a store through the cast's result is then a sink by
    // that declaration); otherwise malterlib-cast-away-const's report when it
    // runs and reports the cast, the type-keyed Unfollowed here when it
    // doesn't run or justifies the cast as a place it can't name.
    if ((!Instruction.bUntraced && !Instruction.bUntracedPlace) ||
        (!Named.empty() && !llvm::is_contained(Named, nullptr)) ||
        (!Instruction.bUntracedPlace && Credits &&
         Credits->bConstCheckEnabled))
      return;
    for (const CRow &Row : Rows)
      if (Row.Cell == ECell::Leaving &&
          Row.Site == ESite::MutableViewEscapes &&
          !(Row.Annotation == EAnnotation::ActorEntriesOf &&
            entriesExcluded(IR.Owner)))
        if (const NamedDecl *Slot =
                slotOfType(Row.Annotation, Instruction.Type))
          reportAtInstruction(CRowFinding::EKind::Unfollowed, Instruction,
                              Slot, Row.Annotation);
    return;
  }
  // The object of a member function of an annotated collection called on it
  // is judged by the collection's sinks (collectionCall), not as a view,
  // where the old engine's condition reaches the call: its form shows no view
  // formed without it (a place named through a comma, a cast or its address
  // is a view formed there: ConstViews; so is a member named so on an object
  // reached through a pointer, as in a closure). So is the collection given
  // first to the free `begin` / `end` of a range-for over it (rangeForCall).
  // An operand bound to a parameter declared DMibCastsAwayConst, or the
  // object of a const member function declared so: a formation without the
  // const bit (CONTRACTS.md §2.12 phase 2).
  // Of a const member function declared so called on an annotated
  // collection, the object is the collection's: the call is judged by the
  // collection's sinks as its non-const signature would be (collectionCall),
  // not as a view given away (fix list 5, FP-1).
  const bool bWithoutConst =
      iOperand < 32 && ((Instruction.CastsAwayOperands >> iOperand) & 1);
  auto NoView = [&] {
    llvm::SmallVector<const Decl *, 2> Shown;
    llvm::DenseSet<unsigned> Seen;
    formViews(Operand, &Instruction, 0, Shown, Seen,
              bWithoutConst && !castsAwayObjectCall(Instruction));
    return Shown.empty();
  };
  if (Instruction.Op == EOp::Call && iOperand == 0)
    if (const auto *Method =
            dyn_cast_or_null<CXXMethodDecl>(Instruction.Declaration);
        (rangeForCall(Instruction) || (onObject(Method) && NoView())) &&
        collectionOf(Operand))
      return;
  // THE leaving row (CONTRACTS.md §2.5.0, after the fifth audit; constness
  // as decided 2026-12-03): the slots annotated so whose view the operand's
  // FORM shows (formed in its expression: an address, a place, its steps, a
  // conditional, a conversion), where the lowering didn't find the old
  // engine's const condition at the formation. Nothing else makes a view
  // const: not the declaration of the object a path starts at, not a later
  // conversion, not the parameter it is given to. A value read from anywhere
  // shows none: no view is followed through a cell.
  COperand Form = Operand;
  const CInstruction *User = &Instruction;
  // The lowering's bit of operand k only below DiscardedResultBit: an operand
  // past it has none (not the target's or the object's bit).
  unsigned Slot = iOperand < Instruction.Operands.size()
                      ? (iOperand < DiscardedResultBit ? iOperand : 32)
                  : iOperand == TargetOperand ||
                          (iOperand == ~0u && Instruction.Op != EOp::Call)
                      ? ConstTargetBit
                      : 32;
  // A prvalue given through a temporary (an actor call's argument, a
  // `co_return`'s): what the temporary was made with, where it was made.
  auto Made = [&](const COperand &Given) -> COperand {
    if ((Given.Kind == EOperand::Place || Given.Kind == EOperand::Address ||
         Given.Kind == EOperand::Object) &&
        Solver.place(Given.Id).Root == ERoot::Temporary &&
        Solver.place(Given.Id).Path.empty())
      if (const auto It = TemporaryInit.find(Given.Id);
          It != TemporaryInit.end()) {
        User = TemporaryInitBy.lookup(Given.Id);
        Slot = 0;
        return It->second;
      }
    return {};
  };
  // An argument of an actor call leaves as one of a direct call of the
  // member function: to a parameter by value, what it designates.
  if (const std::optional<CBoundCall> Bound = boundCallOf(Instruction);
      Bound && iOperand < Instruction.Operands.size() &&
      iOperand >= Bound->FirstOperand) {
    const auto *Method = dyn_cast<CXXMethodDecl>(Bound->Target);
    const unsigned Skip =
        Method && Method->isExplicitObjectMemberFunction() ? 1 : 0;
    const unsigned iParameter = iOperand - Bound->FirstOperand + Skip;
    if (iParameter < Bound->Target->getNumParams() &&
        !Bound->Target->getParamDecl(iParameter)->getType()->isReferenceType())
      Form = Made(Operand);
  }
  // A `co_return`'s promise call: what leaves is the value the future gets;
  // an object `return_value` converts leaves itself.
  if (Instruction.bCoreturn && iOperand == 1) {
    bool bConverted = false;
    coreturned(Instruction, S, bConverted);
    if (!bConverted) {
      if (const COperand Initial = Made(Operand))
        Form = Initial;
      // Of a future that gives a value, what it gets is loaded from what the
      // operand designates: a loaded value shows no view.
      else if (!coreturnsReference())
        Form = {};
    }
  }
  llvm::SmallVector<const Decl *, 2> Slots;
  llvm::DenseSet<unsigned> Seen;
  formViews(Form, User, Slot, Slots, Seen, bWithoutConst);
  // Bound to what may take the const away: also of the declarations
  // malterlib-cast-away-const's peeling traces the operand back to (a pointer
  // local written only by its initializer, `std::as_const`), as at a cast
  // (CONTRACTS.md §2.12, after the audit of phase 2).
  if (bWithoutConst)
    for (const auto &[Traced, Declared] : Instruction.OperandTraced)
      if (Traced == iOperand && !llvm::is_contained(Slots, Declared))
        Slots.push_back(Declared);
  // Of the entries rule, an argument bound to a reference to non-const of a
  // member function of a declared owner (the object's own type) that has a
  // const twin for it is judged as given to that twin: made const, not a
  // view leaving (CONTRACTS.md §2.3 "Usability on real actors", P6; the
  // trust of A3 / A4).
  const bool bOwnerConstTwin = ownerConstTwinArgument(Instruction, iOperand);
  for (const Decl *Declared : Slots)
    for (const CRow &Row : Rows)
      if (Row.Cell == ECell::Leaving && Row.Site == ESite::MutableViewEscapes &&
          carries(Declared, Row.Annotation) &&
          !boundToSlotReference(Instruction, iOperand, Row.Annotation) &&
          !(Row.Annotation == EAnnotation::ActorEntriesOf &&
            (entriesExcluded(IR.Owner) || bOwnerConstTwin)))
        report(CRowFinding::EKind::Unfollowed, Instruction,
               iOperand < Instruction.Operands.size() ? iOperand : 0,
               dyn_cast<NamedDecl>(Declared));
}

void CVerification::consumed(const CInstruction &Instruction,
                             const COperand &Operand, unsigned Slot,
                             const char *How, const Stmt *At) {
  if (!Credits || !Credits->bListViews)
    return;
  llvm::SmallVector<const Decl *, 2> Slots;
  llvm::DenseSet<unsigned> Seen;
  formViews(Operand, &Instruction, Slot, Slots, Seen);
  // A store consumes the view only of a declaration it names, of which it is
  // then the sink (a view a const-removing cast forms of a declaration the IR
  // doesn't name is a leaving at the cast when it is stored through).
  llvm::SmallVector<const Decl *, 2> Named;
  if (Instruction.Op == EOp::Store)
    Solver.namedDeclarations(Operand, Named);
  for (const Decl *Declared : Slots)
    for (const CRow &Row : Rows)
      if (Row.Cell == ECell::Leaving && Row.Site == ESite::MutableViewEscapes &&
          carries(Declared, Row.Annotation) &&
          (Instruction.Op != EOp::Store ||
           llvm::is_contained(Named, Declared))) {
        CRowFinding Finding;
        Finding.Kind = CRowFinding::EKind::Consumed;
        Finding.Annotation = Row.Annotation;
        Finding.At = At;
        Finding.Anchor = Instruction.Anchor;
        Finding.Declared = dyn_cast<NamedDecl>(Declared);
        Finding.Consumption = How;
        Report(Finding);
      }
}

const NamedDecl *CVerification::slotOfType(EAnnotation Annotation,
                                           QualType Pointee) {
  if (!Credits || !Credits->EachAnnotated || Pointee.isNull())
    return nullptr;
  const QualType Wanted = Pointee.getCanonicalType().getUnqualifiedType();
  if (!Wanted->isPointerType() && !Wanted->isRecordType())
    return nullptr;
  // (Built once per rule asked, of that rule's annotation alone: the same
  // whichever verification asks first.)
  if (!Credits->Slots)
    Credits->Slots.emplace();
  if (Credits->SlotsOf.insert(static_cast<unsigned>(Annotation)).second) {
    auto Add = [&](unsigned Rule, QualType Type, const NamedDecl *Declared) {
      if (!Type.isNull() && !Type->isDependentType())
        Credits->Slots->try_emplace(
            {Rule, Type.getCanonicalType().getUnqualifiedType().getTypePtr()},
            Declared);
    };
    // A declaration that is itself of the type is named before a collection
    // one of whose slots is.
    llvm::SmallVector<std::tuple<unsigned, QualType, const NamedDecl *>, 4>
        CollectionSlots;
    Credits->EachAnnotated([&](const Decl *Declared) {
      const auto *Value = dyn_cast<ValueDecl>(Declared);
      if (!Value || isa<FunctionDecl>(Value))
        return;
      const QualType Type = Value->getType();
      if (!carries(Declared, Annotation))
        return;
      const unsigned Rule = static_cast<unsigned>(Annotation);
      // A slot (a pointer) or a collection by value; a reference is no
      // slot of its own.
      if (!Type->isReferenceType())
        Add(Rule, Type, Value);
      // The slots of a collection of entries: pointers to Member's
      // elements (a stored pointer, an intrusive link).
      if (Annotation == EAnnotation::ActorEntriesOf &&
          Type.getNonReferenceType()->isRecordType())
        if (const FieldDecl *Member = verifiedEntriesOf(Declared)) {
          llvm::SmallVector<QualType, 2> Elements;
          elementTypesOf(Member->getType(), Context, Elements);
          for (const QualType Element : Elements)
            CollectionSlots.push_back(
                {Rule, Context.getPointerType(Element), Value});
        }
    });
    for (const auto &[Rule, Type, Declared] : CollectionSlots)
      Add(Rule, Type, Declared);
  }
  return Credits->Slots->lookup(
      {static_cast<unsigned>(Annotation), Wanted.getTypePtr()});
}

CValue CVerification::coreturned(const CInstruction &Instruction, CState &S,
                                 bool &bConverted) {
  bConverted = false;
  const COperand &Operand = Instruction.Operands[1];
  CValue Value = Solver.valueOf(S, Operand);
  const auto *Callee = dyn_cast_or_null<FunctionDecl>(Instruction.Declaration);
  if (!Callee || Callee->getNumParams() != 1 ||
      !Callee->getParamDecl(0)->getType()->isReferenceType())
    return Value;
  QualType Future;
  if (const auto *Coroutine = dyn_cast_or_null<FunctionDecl>(IR.Owner))
    if (const auto *Made = dyn_cast_or_null<ClassTemplateSpecializationDecl>(
            Coroutine->getReturnType()->getAsCXXRecordDecl());
        Made && isMalterlibFutureType(Coroutine->getReturnType()) &&
        Made->getTemplateArgs().size() >= 1 &&
        Made->getTemplateArgs()[0].getKind() == TemplateArgument::Type)
      Future = Made->getTemplateArgs()[0].getAsType();
  if (Future.isNull() || !Future->isReferenceType()) {
    if (Callee->getParamDecl(0)
            ->getType()
            .getNonReferenceType()
            ->isRecordType()) {
      bConverted = true;
      Value = CValue();
      Value.add(CTarget::make(ETarget::Unknown, 0, true));
      return Value;
    }
    Value = Solver.load(S, Value, namedAll(Operand));
  }
  if (!Future.isNull() &&
      (Future->isPointerType() || Future->isReferenceType()) &&
      Future->getPointeeType().isConstQualified())
    for (CTarget &Target : Value.Targets)
      Target = Target.withMut(false);
  return Value;
}

bool CVerification::localCandidate(unsigned Place) const {
  const CPlace &Made = Solver.place(Place);
  if (Made.Root != ERoot::Local && Made.Root != ERoot::Temporary)
    return false;
  // The object itself, or a by-copy capture of a closure (a lambda's field).
  for (const CStep &Step : Made.Path) {
    const auto *Field = dyn_cast_or_null<FieldDecl>(Step.Declaration);
    if (Step.Kind != EStep::Field || !Field ||
        !Field->getParent()->isLambda() || Field->getType()->isReferenceType())
      return false;
  }
  // Given its value by a store where it is made, or a variable declared
  // without an initializer (CONTRACTS.md §2.5.0, after the sixth audit); not
  // a parameter or a catch parameter, which the caller or the exception
  // gives its value. A read before any store (the solver's states: a load
  // that may find no value) is no proof.
  const auto *Variable = Made.Path.empty()
                             ? dyn_cast_or_null<VarDecl>(declarationOf(Place))
                             : nullptr;
  const bool bDeclaredEmpty = Variable && !isa<ParmVarDecl>(Variable) &&
                              !Variable->isExceptionVariable() &&
                              !Variable->hasInit();
  return Solver.isExact(Place) &&
         (Initialized.contains(Place) || bDeclaredEmpty) &&
         !Solver.readWithoutValue(Place);
}

bool CVerification::entryCandidate(unsigned Place) const {
  if (localCandidate(Place))
    return true;
  // The credit of DMibRunsGivenFunctionInPlace: the local inPlaceCapture
  // decides on (taken only by that capture), and in the closure's own root
  // the capture.
  if (Place == InPlaceTaken)
    return givenValueWhereMade(Place);
  if (inPlaceCaptured(Place))
    return true;
  // (CONTRACTS.md §2.3 "Usability on real actors", P6, design (b).) A local
  // the cells pass takes only where it binds it to a declared owner's `T &`
  // parameter with a const twin, judged as that twin, which can't change
  // it: the all-stores rule holds as for one not taken. Of the object
  // itself (no steps), taken by that one instruction alone.
  const CPlace &Made = Solver.place(Place);
  const CCellObject *Object = Solver.cellObject(Place);
  if (Made.Root != ERoot::Local || !Made.Path.empty() || !Object ||
      Object->Place != Place || !Object->bTaken || !Object->bAtInstruction ||
      Object->bAlsoByInstruction || Object->bParameter ||
      Object->Block >= IR.Blocks.size() ||
      Object->Index >= IR.Blocks[Object->Block].Instructions.size())
    return false;
  const CInstruction &Taking =
      IR.Blocks[Object->Block].Instructions[Object->Index];
  // Every operand of the taking call that names the local (its address, or
  // a register made as its address) is such an argument; the object of the
  // call isn't one.
  bool bBound = false;
  for (unsigned iOperand = 0; iOperand < Taking.Operands.size(); ++iOperand) {
    const COperand &Given = Taking.Operands[iOperand];
    const CInstruction *Addr = definition(Given);
    const bool bNames =
        ((Given.Kind == EOperand::Address || Given.Kind == EOperand::Place ||
          Given.Kind == EOperand::Object) &&
         Given.Id == Place) ||
        (Addr && Addr->Op == EOp::Addr && Addr->Target.Kind == EOperand::Place &&
         Addr->Target.Id == Place);
    if (!bNames)
      continue;
    if (!ownerConstTwinArgument(Taking, iOperand))
      return false;
    bBound = true;
  }
  if (!bBound)
    return false;
  return givenValueWhereMade(Place);
}

bool CVerification::givenValueWhereMade(unsigned Place) const {
  const auto *Variable = dyn_cast_or_null<VarDecl>(declarationOf(Place));
  const bool bDeclaredEmpty = Variable && !isa<ParmVarDecl>(Variable) &&
                              !Variable->isExceptionVariable() &&
                              !Variable->hasInit();
  return Variable && !isa<ParmVarDecl>(Variable) &&
         (Initialized.contains(Place) || bDeclaredEmpty) &&
         !Solver.readWithoutValue(Place);
}

bool CVerification::inPlaceClosure(unsigned Closure) const {
  const CPlace &Made = Solver.place(Closure);
  if (Made.Root != ERoot::Temporary || !Made.Path.empty())
    return false;
  // A place in the closure: the closure itself, or one of its members.
  auto In = [&](const COperand &Operand) {
    if (Operand.Kind != EOperand::Place && Operand.Kind != EOperand::Address &&
        Operand.Kind != EOperand::Object)
      return false;
    for (int At = static_cast<int>(Operand.Id); At >= 0;
         At = Solver.parentOf(static_cast<unsigned>(At)))
      if (static_cast<unsigned>(At) == Closure)
        return true;
    return false;
  };
  unsigned nGiven = 0;
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Each : Block.Instructions) {
      switch (Each.Op) {
      case EOp::Decl:
      case EOp::Ends:
      case EOp::Unwound:
      case EOp::EndLife:
        // Its lifetime.
        continue;
      case EOp::MkClosure:
        if (In(Each.Target) && Each.Target.Id != Closure)
          return false;
        break;
      case EOp::Store:
        // A capture stored into one of its members.
        if (In(Each.Target) && Each.Target.Id == Closure)
          return false;
        break;
      case EOp::Call:
      case EOp::Construct:
        if (In(Each.Target) || In(Each.Callee))
          return false;
        for (unsigned k = 0; k < Each.Operands.size(); ++k) {
          if (!In(Each.Operands[k]))
            continue;
          if (Each.Operands[k].Id != Closure ||
              !keptInPlaceGiven(Each, k,
                                Each.Operands[k].Kind == EOperand::Address
                                    ? EKept::Address
                                    : EKept::Places))
            return false;
          ++nGiven;
        }
        continue;
      default:
        if (In(Each.Target))
          return false;
        break;
      }
      for (const COperand &Operand : Each.Operands)
        if (In(Operand))
          return false;
      if (In(Each.Callee))
        return false;
    }
  return nGiven == 1;
}

static const CXXRecordDecl *classOf(QualType Type);

void CVerification::inPlaceCapture(const CInstruction &Instruction,
                                   const FieldDecl *Field, unsigned Closure,
                                   CState &S) {
  // The captured local, by its address.
  const COperand &Given = Instruction.Operands[0];
  unsigned Local = ~0u;
  if (Given.Kind == EOperand::Address)
    Local = Given.Id;
  else if (const CInstruction *Addr = definition(Given);
           Addr && Addr->Op == EOp::Addr &&
           Addr->Target.Kind == EOperand::Place)
    Local = Addr->Target.Id;
  if (Local == ~0u)
    return;
  const CPlace &Made = Solver.place(Local);
  const auto *Variable = dyn_cast_or_null<VarDecl>(declarationOf(Local));
  if (Made.Root != ERoot::Local || !Made.Path.empty() || !Variable)
    return;
  CCaptureCredits::CInPlaceCapture Recorded;
  // Taken by this store alone (the cells pass's record), or not taken at all
  // (EXACT: declared const, or bound only into closures that read it:
  // nothing else changes it), of a closure given only to a
  // parameter declared so.
  const CCellObject *Object = Solver.cellObject(Local);
  if (Object && Object->Place == Local && !Object->bParameter &&
      (!Object->bTaken ||
       (Object->bTaken && Object->bAtInstruction &&
        !Object->bAlsoByInstruction && Object->Block < IR.Blocks.size() &&
        Object->Index < IR.Blocks[Object->Block].Instructions.size() &&
        &IR.Blocks[Object->Block].Instructions[Object->Index] ==
            &Instruction)) &&
      inPlaceClosure(Closure)) {
    storesByPlace();
    const llvm::SmallVector<COperand, 1> Stores = StoresInto.lookup(Local);
    if (!Stores.empty() && llvm::all_of(Stores, [](const COperand &Stored) {
          return Stored.Kind == EOperand::Null;
        }))
      Recorded.bAny = true;
    else {
      // The entries tried, each recorded when every store is proven that
      // entry: each Member of the translation unit on the object this root
      // is of (its `this`, or what a lambda's `this` capture points to), and
      // each entry a value form of this root names (entryOrigin of every
      // register).
      llvm::SmallVector<CEntryOf, 4> Candidates;
      CPath Object;
      if (IR.Kind == ERootKind::Function)
        Object = thisPath();
      else if (const auto *Operator = dyn_cast_or_null<CXXMethodDecl>(IR.Owner);
               Operator && IR.Kind == ERootKind::Lambda &&
               Operator->getParent()->isLambda()) {
        llvm::DenseMap<const ValueDecl *, FieldDecl *> Captures;
        FieldDecl *ThisCapture = nullptr;
        Operator->getParent()->getCaptureFields(Captures, ThisCapture);
        if (ThisCapture)
          Object =
              thisPathOf(classOf(ThisCapture->getType()->getPointeeType()));
      }
      if (Object.bValid && Object.Class && Credits->EachAnnotated) {
        llvm::SmallPtrSet<const FieldDecl *, 4> Members;
        Credits->EachAnnotated([&](const Decl *Declared) {
          if (const FieldDecl *Of = verifiedEntriesOf(declaredAs(Declared)))
            Members.insert(Of);
        });
        for (const FieldDecl *Of : Members)
          Candidates.push_back(CEntryOf{Of, Object});
      }
      for (const CBlock &Block : IR.Blocks)
        for (const CInstruction &Each : Block.Instructions)
          if (Each.Result)
            if (const std::optional<CEntryOf> Origin =
                    entryOrigin({EOperand::Register, Each.Result}))
              Candidates.push_back(*Origin);
      InPlaceTaken = Local;
      for (const CEntryOf &Origin : Candidates) {
        if (!Origin.Of || !Origin.Path.bValid)
          continue;
        // Nothing here may remove from the Member unseen: not a function the
        // phase rule lets remove from it, nor one giving it to foreign code.
        if (removesFromMember(Origin))
          continue;
        CCaptureCredits::CEntryCapture Candidate;
        Candidate.Of = Origin.Of;
        for (const CStep &Step : Origin.Path.Steps)
          Candidate.Steps.push_back(
              {static_cast<int>(Step.Kind), Step.Declaration});
        if (!llvm::is_contained(Recorded.Entries, Candidate) &&
            localEntryProven(Local, S, Origin))
          Recorded.Entries.push_back(std::move(Candidate));
      }
      InPlaceTaken = ~0u;
    }
  }
  // At every making: what each proves.
  const auto [Into, bNew] = Credits->InPlaceEntryOf.try_emplace(
      {Field->getParent(), Variable}, Recorded);
  if (!bNew) {
    CCaptureCredits::CInPlaceCapture &Was = Into->second;
    if (!Recorded.bAny) {
      if (Was.bAny)
        Was.Entries = Recorded.Entries;
      else
        llvm::erase_if(Was.Entries, [&](const auto &Entry) {
          return !llvm::is_contained(Recorded.Entries, Entry);
        });
      Was.bAny = false;
    }
  }
}

bool CVerification::givenToForeignCode(const CEntryOf &Expected) const {
  if (!Expected.Of || !IR.Owner)
    return false;
  const Decl *Within = outermostDefinition(IR.Owner);
  std::vector<CForeignView> Local;
  const std::vector<CForeignView> *Views = nullptr;
  if (Credits) {
    auto [It, bNew] = Credits->ForeignViews.try_emplace(Within);
    if (bNew)
      It->second = foreignViews(Within, Context);
    Views = &It->second;
  } else {
    Local = foreignViews(Within, Context);
    Views = &Local;
  }
  // The data members from the object to the Member on its path.
  llvm::SmallVector<const Decl *, 4> Path;
  for (const CStep &Step : Expected.Path.Steps)
    if (Step.Kind == EStep::Field)
      Path.push_back(Step.Declaration);
  Path.push_back(Expected.Of);
  // The object itself, a holder of the Member on its path, the Member, or a
  // part of it: one sequence of members starts the other. By the receiving
  // declaration: the object or a holder keeps the annotation in its type,
  // unless the code it is given to is code no check verifies; the Member or
  // a part of it keeps it only as the object of its own class's function (the
  // lists decide those where they are called) or in a parameter declared
  // `DMibActorEntries`.
  return llvm::any_of(*Views, [&](const CForeignView &View) {
    const size_t Common = std::min(View.Fields.size(), Path.size());
    for (size_t i = 0; i < Common; ++i)
      if (View.Fields[i] != Path[i])
        return false;
    if (View.bUnverifiedCode)
      return true;
    if (View.Fields.size() < Path.size())
      return false;
    return !View.bOwnFunction && !View.bAnnotatedParameter;
  });
}

bool CVerification::inPlaceEntryOf(unsigned Place,
                                   const CEntryOf &Expected) const {
  if (Credits->bInPlaceAssumed)
    return true;
  const auto *Operator = cast<CXXMethodDecl>(IR.Owner);
  const auto It = Credits->InPlaceEntryOf.find(
      {Operator->getParent(),
       Solver.place(Place).anchorDecl()});
  if (It == Credits->InPlaceEntryOf.end())
    return false;
  if (It->second.bAny)
    return true;
  if (!Expected.Path.bValid)
    return false;
  CCaptureCredits::CEntryCapture Asked;
  Asked.Of = Expected.Of;
  for (const CStep &Step : Expected.Path.Steps)
    Asked.Steps.push_back({static_cast<int>(Step.Kind), Step.Declaration});
  return llvm::is_contained(It->second.Entries, Asked);
}

bool CVerification::inPlaceCaptured(unsigned Place) const {
  if (!Credits || IR.Kind != ERootKind::Lambda)
    return false;
  const CPlace &Made = Solver.place(Place);
  const auto *Operator = dyn_cast_or_null<CXXMethodDecl>(IR.Owner);
  if (Made.Root != ERoot::Captured || !Made.Path.empty() || !Operator)
    return false;
  const auto It = Credits->InPlaceEntryOf.find(
      {Operator->getParent(), Made.anchorDecl()});
  if (!Credits->bInPlaceAssumed &&
      (It == Credits->InPlaceEntryOf.end() ||
       (!It->second.bAny && It->second.Entries.empty())))
    return false;
  // Nothing here takes it: no instruction names it but as a load's or a
  // store's place, and no part of it is named at all.
  if (NamedOtherwise.contains(Place))
    return false;
  for (const CPlace &Each : IR.Places)
    if (Each.Root == ERoot::Captured && Each.anchorKey() == Made.anchorKey() &&
        !Each.Path.empty())
      return false;
  // Nor another specialization of a generic closure's call operator: they
  // share the capture (a store there is one into what this root reads).
  const auto *Variable =
      dyn_cast_or_null<VarDecl>(Made.anchorDecl());
  const auto [Changed, bNew] =
      Credits->ChangedElsewhere.try_emplace({Operator, Variable}, true);
  if (bNew)
    Changed->second =
        changedByOtherSpecialization(Operator, Variable, Context);
  return !Changed->second;
}

bool CVerification::captureCandidate(unsigned Place) const {
  const CPlace &Made = Solver.place(Place);
  if (IR.Kind != ERootKind::Lambda || Made.Root != ERoot::This ||
      Made.Path.size() != 1 || Made.Path[0].Kind != EStep::Field)
    return false;
  const auto *Field = dyn_cast_or_null<FieldDecl>(Made.Path[0].Declaration);
  const auto *Operator = dyn_cast_or_null<CXXMethodDecl>(IR.Owner);
  return Field && Operator && Field->getParent()->isLambda() &&
         Field->getParent() == Operator->getParent() &&
         !Field->getType()->isReferenceType();
}

bool CVerification::captureProven(unsigned Place, CState &S, CProofs &Seen) {
  if (!Credits)
    return false;
  const auto *Field = cast<FieldDecl>(Solver.place(Place).Path[0].Declaration);
  const auto *Closure = dyn_cast<CXXRecordDecl>(Field->getParent());
  // Of a closure called in place, what the maker's solve proved of what it
  // was made with; of one that leaves (a boundary, Assignment 91 item 4),
  // what it copies is DECLARED (the captured variable, or the declaration
  // an init capture's initializer loads), and of a `mutable` one, its own
  // variable, also every store into it in this body (below).
  if (closureInPlace(Closure, Context)) {
    const auto It = Credits->Proven.find(Field);
    if (It == Credits->Proven.end() || !It->second)
      return false;
  } else {
    const ValueDecl *Source = captureDeclaration(capturedVariable(Field));
    if (!Source || llvm::none_of(Rows, [&](const CRow &Row) {
          return Row.Cell == ECell::Source && Row.Site == ESite::Load &&
                 Row.Proof == EProof::StaticOrNull &&
                 carries(Source, Row.Annotation);
        }))
      return false;
  }
  // Its stores here, and nothing else naming the member. A const call
  // operator stores into it only through a cast that removes const, from
  // its address: there only a naming that lets the address leave the root
  // takes it, and nothing takes a member that is itself const (the copy of
  // a const local), which no defined write changes.
  const auto *Operator = cast<CXXMethodDecl>(IR.Owner);
  storesByPlace();
  if (Operator->isConst()
          ? AddressLeaves.contains(Place) &&
                !Field->getType().isConstQualified()
          : NamedOtherwise.contains(Place))
    return false;
  // Of a `mutable` lambda, nor another specialization of a generic
  // closure's call operator (a closure written in it included), whatever
  // the order its roots are verified in: they share the capture.
  llvm::DenseMap<const ValueDecl *, FieldDecl *> Captures;
  FieldDecl *ThisCapture = nullptr;
  Operator->getParent()->getCaptureFields(Captures, ThisCapture);
  for (const auto &[Captured, Member] : Captures) {
    if (Member != Field || Operator->isConst())
      continue;
    const auto *Variable = dyn_cast<VarDecl>(Captured);
    const auto [Changed, bNew] =
        Credits->ChangedElsewhere.try_emplace({Operator, Variable}, true);
    if (bNew)
      Changed->second =
          changedByOtherSpecialization(Operator, Variable, Context);
    if (Changed->second)
      return false;
  }
  for (const COperand &Stored : StoresInto.lookup(Place))
    if (!proven(Stored, S, Seen))
      return false;
  return true;
}

bool CVerification::localProven(unsigned Place, CState &S) {
  if (AssumedLocals)
    return Place != InitializedNow && AssumedLocals->contains(Place);
  // Decided once per what the proofs read of the state: a set decided
  // under another asker's state (in a constructor before a member has its
  // value, before a declared local's declaration) isn't this one's.
  for (const CProvenLocals &Each : ProvenLocals) {
    bool bSame = true;
    for (size_t i = 0; bSame && i < Each.Asked.size(); ++i)
      bSame = Solver.hasItsValue(S, Each.Asked[i]) == Each.Answers[i];
    if (bSame)
      return Each.Proven.contains(Place);
  }
  CProvenLocals Decided;
  llvm::SmallVector<unsigned, 4> *const OuterAsked = ItsValueAsked;
  ItsValueAsked = &Decided.Asked;
  {
    // The greatest set: every candidate assumed, those with a store not
    // proven under the assumption dropped, until nothing changes.
    llvm::DenseSet<unsigned> Assumed;
    for (const auto &[Each, Stored] : StoresInto)
      if (localCandidate(Each))
        Assumed.insert(Each);
    for (bool bChanged = true; bChanged;) {
      bChanged = false;
      AssumedLocals = &Assumed;
      llvm::SmallVector<unsigned, 4> Dropped;
      for (const unsigned Each : Assumed) {
        bool bProven = true;
        for (const COperand &Stored : StoresInto.lookup(Each)) {
          CProofs Seen;
          bProven = bProven && proven(Stored, S, Seen);
        }
        // Its initializer, read while the object has no value yet.
        InitializedNow = Each;
        for (const COperand &Stored : Initializers.lookup(Each)) {
          CProofs Seen;
          bProven = bProven && proven(Stored, S, Seen);
        }
        InitializedNow = ~0u;
        if (!bProven)
          Dropped.push_back(Each);
      }
      AssumedLocals = nullptr;
      for (const unsigned Each : Dropped)
        bChanged |= Assumed.erase(Each);
    }
    Decided.Proven = std::move(Assumed);
  }
  ItsValueAsked = OuterAsked;
  if (OuterAsked)
    for (const unsigned Each : Decided.Asked)
      if (!llvm::is_contained(*OuterAsked, Each))
        OuterAsked->push_back(Each);
  for (const unsigned Each : Decided.Asked)
    Decided.Answers.push_back(Solver.hasItsValue(S, Each));
  const bool bProven = Decided.Proven.contains(Place);
  ProvenLocals.push_back(std::move(Decided));
  return bProven;
}

bool CVerification::coreturnsReference() const {
  if (const auto *Coroutine = dyn_cast_or_null<FunctionDecl>(IR.Owner))
    if (const auto *Made = dyn_cast_or_null<ClassTemplateSpecializationDecl>(
            Coroutine->getReturnType()->getAsCXXRecordDecl());
        Made && isMalterlibFutureType(Coroutine->getReturnType()) &&
        Made->getTemplateArgs().size() >= 1 &&
        Made->getTemplateArgs()[0].getKind() == TemplateArgument::Type)
      return Made->getTemplateArgs()[0].getAsType()->isReferenceType();
  return false;
}

bool CVerification::coreturnedProven(const CInstruction &Instruction,
                                     CState &S) {
  const COperand &Operand = Instruction.Operands[1];
  const auto *Callee = dyn_cast_or_null<FunctionDecl>(Instruction.Declaration);
  if (!Callee || Callee->getNumParams() != 1 ||
      !Callee->getParamDecl(0)->getType()->isReferenceType())
    return proven(Operand, S);
  QualType Future;
  if (const auto *Coroutine = dyn_cast_or_null<FunctionDecl>(IR.Owner))
    if (const auto *Made = dyn_cast_or_null<ClassTemplateSpecializationDecl>(
            Coroutine->getReturnType()->getAsCXXRecordDecl());
        Made && isMalterlibFutureType(Coroutine->getReturnType()) &&
        Made->getTemplateArgs().size() >= 1 &&
        Made->getTemplateArgs()[0].getKind() == TemplateArgument::Type)
      Future = Made->getTemplateArgs()[0].getAsType();
  if (!Future.isNull() && Future->isReferenceType())
    return proven(Operand, S);
  if (Callee->getParamDecl(0)->getType().getNonReferenceType()->isRecordType())
    return false;
  CProofs Seen;
  return loadProven(Operand, S, Seen);
}

void CVerification::ret(const CInstruction &Instruction, CState &S) {
  if (Instruction.Operands.empty() || Instruction.Context != 0)
    return;
  const auto *Owner = dyn_cast_or_null<NamedDecl>(IR.Owner);
  EAnnotation Annotation;
  // A default argument's root returns the argument its parameter is given:
  // judged where it is written, also as a view of a slot that leaves into a
  // parameter that can change it.
  if (IR.Kind == ERootKind::DefaultArgument) {
    if (sinkOf(Owner, ESite::Argument, Annotation))
      prove(Annotation,
            Annotation == EAnnotation::ActorEntriesOf
                // No object is known where a default is written: null.
                ? entryGiven(Instruction.Operands[0],
                             cast<ValueDecl>(Owner)->getType()->isReferenceType(),
                             S, {verifiedEntriesOf(declaredAs(Owner)), {}})
                : proven(Instruction.Operands[0], S),
            Instruction, 0, Owner);
    return;
  }
  // A future returned that a call of a function annotated alike made.
  if (Instruction.Operands[0].Kind == EOperand::Object &&
      Solver.place(Instruction.Operands[0].Id).Root == ERoot::ReturnSlot &&
      bReturnSlotFromSource)
    return;
  const auto *Function = dyn_cast_or_null<FunctionDecl>(IR.Owner);
  // `DMibReturnsPart` (§2.9 (2)) beside whatever the result is annotated
  // with: the function's own body, each return.
  if (Function && IR.Kind == ERootKind::Function &&
      hasRow(Rows, EAnnotation::ReturnsPart, ECell::Sink, ESite::Return) &&
      carries(Function, EAnnotation::ReturnsPart)) {
    PartFunction = Function;
    prove(EAnnotation::ReturnsPart, partReturned(Instruction.Operands[0]),
          Instruction, 0, Function);
  }
  // `DMibNotGivenBack` (CONTRACTS.md §2.3 "Usability on real actors",
  // SOLVER.md §9g) beside whatever else: the function's own body, each
  // return, for each parameter declared so; of a result that can't refer
  // (an ordering, a bool, a number) nothing.
  if (Function &&
      hasRow(Rows, EAnnotation::NotGivenBack, ECell::Sink, ESite::Return) &&
      (refersUntyped(Function->getReturnType(), Context, Types) ||
       (Types && Types->canRefer(Function->getReturnType()))))
    for (const ParmVarDecl *Parameter : notGivenBackParameters()) {
      ownOf(Parameter);
      CProofs Seen;
      prove(EAnnotation::NotGivenBack,
            ownProven(Instruction.Operands[0], Seen), Instruction, 0,
            Parameter);
    }
  if (!Function || !sinkOf(Function, ESite::Return, Annotation) ||
      Annotation == EAnnotation::ReturnsPart ||
      Annotation == EAnnotation::NotGivenBack)
    return;
  if (Annotation == EAnnotation::ActorEntriesOf) {
    // An entry of Member on `This` of the member function (form d).
    const auto *Method = dyn_cast<CXXMethodDecl>(Function);
    const CEntryOf Expected{
        verifiedEntriesOf(Function),
        IR.Kind == ERootKind::Function && Method &&
                Method->isImplicitObjectMemberFunction()
            ? thisPath()
            : CPath()};
    prove(Annotation,
          entryGiven(Instruction.Operands[0],
                     Function->getReturnType()->isReferenceType(), S,
                     Expected),
          Instruction, 0, Function);
    return;
  }
  if (Annotation == EAnnotation::ReturnsThreadLocal ||
      Annotation == EAnnotation::ReturnsGivenThreadLocal) {
    // Data of the calling thread, or of the thread the arguments name
    // (§2.8 (2)); of a reference, what it designates (given as its address).
    bGivenThread = Annotation == EAnnotation::ReturnsGivenThreadLocal;
    CProofs Seen;
    prove(Annotation, threadLocalProven(Instruction.Operands[0], S, Seen),
          Instruction, 0, Function);
    return;
  }
  prove(Annotation, proven(Instruction.Operands[0], S), Instruction,
        0, Function);
}

// `DMibReturnsThreadLocal`, `DMibReturnsGivenThreadLocal` (CONTRACTS.md §2.8,
// SOLVER.md §9d).

/// Whether \p Place is data of the calling thread by containment: rooted at
/// a `thread_local` variable that isn't a reference, then members that
/// aren't references, bases and array elements; never through a pointer,
/// stepped by a number, or somewhere the path limit made unknown.
static bool isThreadLocalPlace(const CFlowSolver &Solver, unsigned Place) {
  unsigned At = Place;
  for (int Parent = Solver.parentOf(At); Parent >= 0;
       At = static_cast<unsigned>(Parent), Parent = Solver.parentOf(At)) {
    const CStep &Step = Solver.place(At).Path.back();
    switch (Step.Kind) {
    case EStep::Field:
      if (const auto *Field = dyn_cast_or_null<FieldDecl>(Step.Declaration);
          !Field || Field->getType()->isReferenceType())
        return false;
      break;
    case EStep::Base:
    case EStep::Element:
      break;
    case EStep::Any:
    case EStep::Deref:
      return false;
    }
  }
  const CPlace &Root = Solver.place(At);
  if (Root.Root != ERoot::ThreadLocal)
    return false;
  const auto *Variable = dyn_cast_or_null<VarDecl>(declarationNamed(Root));
  return Variable && !Variable->getType()->isReferenceType();
}

bool CVerification::threadLocalProven(const COperand &Operand, CState &S,
                                      CProofs &Seen) {
  switch (Operand.Kind) {
  case EOperand::Null:
    return true;
  case EOperand::Place:
  case EOperand::Address:
  case EOperand::Object:
    // The calling thread's: never what the given-thread form returns.
    return !bGivenThread && isThreadLocalPlace(Solver, Operand.Id);
  case EOperand::None:
  case EOperand::Function:
  case EOperand::Number:
  case EOperand::Unknown:
    return false;
  case EOperand::Register:
    break;
  }
  if (const auto Asked = Seen.find(Operand.Id); Asked != Seen.end())
    return Asked->second;
  Seen[Operand.Id] = false;
  const auto It = Definitions.find(Operand.Id);
  if (It == Definitions.end())
    return false;
  // A register's proof asks the proofs of what it is made from, and of a
  // local the stores that reach its read: as deep as a chain of locals is
  // long, so each register's on a stack with room for it (withStack).
  return withStack([&] { return threadLocalDefined(Operand, It->second, S, Seen); });
}

bool CVerification::threadLocalDefined(
    const COperand &Operand,
    llvm::ArrayRef<std::pair<unsigned, unsigned>> Defined, CState &S,
    CProofs &Seen) {
  // Every definition (every arm of a conditional, reached or not).
  for (const auto &[Block, Index] : Defined) {
    const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
    bool bProven = false;
    switch (Made.Op) {
    case EOp::Load:
      bProven = threadLocalLoaded(Made.Target, S, Seen, {Block, Index});
      break;
    case EOp::Field:
      bProven = isa_and_nonnull<FieldDecl>(Made.Declaration) &&
                !cast<FieldDecl>(Made.Declaration)
                     ->getType()
                     ->isReferenceType() &&
                threadLocalProven(Made.Target, S, Seen);
      break;
    case EOp::Base:
    case EOp::Element:
    case EOp::Deref:
    case EOp::Addr:
      bProven = threadLocalProven(Made.Target, S, Seen);
      break;
    case EOp::Move:
      // A lambda called in place returns no declared result: what its body
      // gives proves nothing (the old engine's: a call of no function
      // declared so). Otherwise every arm, reached or not; an arm the
      // lowering emitted nothing for gives no value.
      if (Made.Context < IR.Contexts.size() &&
          IR.Contexts[Made.Context].Kind == EContext::InlinedLambda)
        break;
      bProven = !Made.Operands.empty() &&
                llvm::all_of(Made.Operands, [&](const COperand &Arm) {
                  return (Arm.Kind == EOperand::Register &&
                          !Definitions.contains(Arm.Id)) ||
                         threadLocalProven(Arm, S, Seen);
                });
      break;
    case EOp::Pointer:
      // The same storage: to a base, a derived class, other bytes, adding
      // const. Not a cast that removes const, a dynamic cast, through an
      // integer (the old engine's: an explicit cast is followed only when it
      // adds const or keeps the type, a pointer to another pointer type).
      switch (static_cast<EPointer>(Made.Kind)) {
      case EPointer::Base:
      case EPointer::Derived:
      case EPointer::Bits:
      case EPointer::Const:
        bProven = threadLocalProven(
            Made.Operands.empty() ? Made.Target : Made.Operands[0], S, Seen);
        break;
      case EPointer::Unconst:
      case EPointer::Dynamic:
      case EPointer::OrNull:
      case EPointer::FromInt:
      case EPointer::ToInt:
        break;
      }
      break;
    case EOp::Call:
    case EOp::Construct:
      bProven = threadLocalCall(Made, Operand, S, Seen);
      break;
    // Stepped by a number: what it points to isn't a part by containment
    // (the old engine's).
    case EOp::PtrAdd:
    case EOp::Store:
    case EOp::Compute:
    case EOp::MkClosure:
    case EOp::Suspend:
    case EOp::Ret:
    case EOp::Coret:
    case EOp::RampRet:
    case EOp::Throw:
    case EOp::InitDone:
    case EOp::Decl:
    case EOp::Ends:
    case EOp::Unwound:
    case EOp::EndLife:
    case EOp::Param:
    case EOp::CatchParam:
    case EOp::Default:
    case EOp::FormFn:
    case EOp::Point:
    case EOp::Unknown:
      break;
    }
    if (!bProven)
      return false;
  }
  Seen[Operand.Id] = true;
  return true;
}

bool CVerification::threadLocalLoaded(const COperand &Designated, CState &S,
                                      CProofs &Seen,
                                      std::pair<unsigned, unsigned> At) {
  storesByPlace();
  // A recognised move or forward designates what its argument designates.
  if (const COperand *Moved = movedArgument(Designated))
    return threadLocalLoaded(*Moved, S, Seen, At);
  const llvm::SmallVector<const Decl *, 2> Named = namedAll(Designated);
  // A reference variable is what it is bound to.
  if (Designated.Kind == EOperand::Place &&
      Solver.place(Designated.Id).Root == ERoot::Local &&
      Solver.place(Designated.Id).Path.empty() && Named.size() == 1)
    if (const auto *Variable = dyn_cast_or_null<VarDecl>(Named.front());
        Variable && Variable->getType()->isReferenceType() &&
        !isa<ParmVarDecl>(Variable))
      if (const auto It = StoresInto.find(Designated.Id);
          It != StoresInto.end() && It->second.size() == 1)
        return threadLocalProven(It->second.front(), S, Seen);
  // A local proven by the stores that reach the read.
  {
    llvm::SmallVector<unsigned, 2> Places;
    llvm::DenseSet<unsigned> FormSeen;
    formPlaces(Designated, Places, FormSeen);
    if (!Places.empty() && llvm::all_of(Places, [&](unsigned Place) {
          return localCandidate(Place);
        }))
      return llvm::all_of(Places, [&](unsigned Place) {
        return threadLocalReaching(Place, At, S, Seen);
      });
  }
  // A temporary of the same full expression: what it was made with.
  if ((Designated.Kind == EOperand::Place ||
       Designated.Kind == EOperand::Address ||
       Designated.Kind == EOperand::Object) &&
      Solver.place(Designated.Id).Root == ERoot::Temporary &&
      Solver.place(Designated.Id).Path.empty() &&
      TemporaryWrites.lookup(Designated.Id) == 1 &&
      !TemporaryAddressKept.contains(Designated.Id) &&
      !TemporaryLoaded.contains(Designated.Id))
    if (const COperand *Initializer = temporaryInitializer(Designated.Id))
      return threadLocalProven(*Initializer, S, Seen);
  return false;
}

const COperand *CVerification::temporaryInitializer(unsigned Place) const {
  // The one store that makes it, from the IR (not from the order in which
  // the replay visits the stores).
  const COperand *Found = nullptr;
  for (const CInstruction *Each : Stores)
    if (Each->Target.Kind == EOperand::Place && Each->Target.Id == Place &&
        static_cast<EStore>(Each->Kind) == EStore::Init) {
      if (Found)
        return nullptr;
      Found = &Each->Operands[0];
    }
  return Found;
}

bool CVerification::threadLocalCall(const CInstruction &Made,
                                    const COperand &Operand, CState &S,
                                    CProofs &Seen) {
  // A recognised move or forward gives its argument.
  if (const COperand *Moved = movedArgument(Operand))
    return threadLocalProven(*Moved, S, Seen);
  // A call through a pointer: the one function every store into the local
  // it is loaded from names (the old engine's `provenCallTarget`: one
  // function, never several); else nothing is proven.
  const bool bIndirect =
      Made.Op == EOp::Call && callNotNamed(static_cast<ECall>(Made.Kind));
  const FunctionDecl *Callee =
      bIndirect ? calledFunction(Made.Callee)
                : dyn_cast_or_null<FunctionDecl>(Made.Declaration);
  if (!Callee)
    return false;
  // One made on, or given, what is still being initialized proves nothing
  // (a temporary its own full expression makes for it has its value: it is
  // asked where the return is, which a temporary of a branch or a loop
  // doesn't reach).
  askedOfCall(Made);
  if (!llvm::all_of(Made.Operands, [&](const COperand &Op) {
        return ((Op.Kind == EOperand::Place || Op.Kind == EOperand::Address ||
                 Op.Kind == EOperand::Object) &&
                Solver.place(Op.Id).Root == ERoot::Temporary) ||
               givenValue(Op, S);
      }))
    return false;
  // The operands are the arguments in parameter order, the object first of
  // a member function with an implicit object (LOWERING.md §3); an explicit
  // object is its first parameter.
  const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
  const bool bCall = Made.Op == EOp::Call && Method &&
                     !isa<CXXConstructorDecl>(Method);
  const unsigned Offset =
      bCall && Method->isImplicitObjectMemberFunction() ? 1 : 0;
  const unsigned nObject =
      bCall && (Method->isImplicitObjectMemberFunction() ||
                Method->isExplicitObjectMemberFunction())
          ? 1
          : 0;
  // One still on ThreadLocalFunctions, by the list alone: of the calling
  // thread given nothing but its object, of the thread named given more.
  // The given form, stricter than the old engine (CONTRACTS.md §2.8, after
  // its first audit): a call of the thread named proves it only when at least
  // one of its arguments is one of the function's own parameters passed on.
  auto PassesOwnParameter = [&] {
    for (unsigned i = nObject; i < Made.Operands.size(); ++i) {
      llvm::DenseMap<unsigned, bool> ParameterSeen;
      if (threadParameterPassed(Made.Operands[i], ParameterSeen))
        return true;
    }
    return false;
  };
  if (listedThreadLocalFunction(Callee)) {
    const bool bGivenArguments = Made.Operands.size() > nObject;
    return bGivenThread == bGivenArguments &&
           (!bGivenThread || PassesOwnParameter());
  }
  // Declared the same way; the other thread's never.
  if (carries(Callee, bGivenThread ? EAnnotation::ReturnsGivenThreadLocal
                                   : EAnnotation::ReturnsThreadLocal))
    return !bGivenThread || PassesOwnParameter();
  if (carries(Callee, bGivenThread ? EAnnotation::ReturnsThreadLocal
                                   : EAnnotation::ReturnsGivenThreadLocal))
    return false;
  // A part of what it is given (§2.9 (3)), each part named: of the PLACE
  // class the part itself, of the VALUE class what the slot given holds (a
  // value given, or a temporary made for the call; a local or any other
  // place given by reference is not), of both readings both.
  if (Made.Op != EOp::Call || bIndirect || !returnsPart(Callee))
    return false;
  auto Part = [&](const COperand &Given, EPartResult Kind, bool bSlotByValue,
                  bool bNamesMember) {
    if (Kind != EPartResult::Value && !threadLocalProven(Given, S, Seen))
      return false;
    if (Kind == EPartResult::Place)
      return true;
    if (bNamesMember)
      return false;
    if (bSlotByValue)
      return threadLocalProven(Given, S, Seen);
    if (Given.Kind != EOperand::Place && Given.Kind != EOperand::Address &&
        Given.Kind != EOperand::Object)
      return false;
    const CPlace &Slot = Solver.place(Given.Id);
    if (Slot.Root != ERoot::Temporary || !Slot.Path.empty() ||
        TemporaryWrites.lookup(Given.Id) != 1)
      return false;
    const COperand *Initializer = temporaryInitializer(Given.Id);
    return Initializer && threadLocalProven(*Initializer, S, Seen);
  };
  bool bAny = false;
  if (returnsPartOfObject(Callee)) {
    if (nObject == 0 || Made.Operands.empty())
      return false;
    const std::optional<StringRef> Name = returnsPartName(Callee);
    bAny = true;
    if (!Part(Made.Operands[0], partResultKind(Callee, std::nullopt), false,
              Name && !Name->empty()))
      return false;
  }
  for (unsigned iParameter = 0; iParameter < Callee->getNumParams();
       ++iParameter) {
    if (!returnsPartOfParameter(Callee, iParameter))
      continue;
    if (iParameter + Offset >= Made.Operands.size())
      return false;
    const QualType Type = Callee->getParamDecl(iParameter)->getType();
    bAny = true;
    if (!Part(Made.Operands[iParameter + Offset],
              partResultKind(Callee, iParameter),
              !Type->isReferenceType() && !Type->isPointerType(), false))
      return false;
  }
  return bAny;
}

const FunctionDecl *CVerification::calledFunction(const COperand &Callee) {
  storesByPlace();
  const FunctionDecl *Found = nullptr;
  bool bOne = true;
  llvm::DenseSet<unsigned> Seen;
  // Each value the callee can be: a function named; of a register, each
  // definition: a load of locals proven by all their stores, a conditional's
  // arms.
  std::function<void(const COperand &)> Each = [&](const COperand &Value) {
    if (!bOne)
      return;
    if (Value.Kind == EOperand::Function && Value.Function) {
      if (Found && Found->getCanonicalDecl() !=
                       Value.Function->getCanonicalDecl())
        bOne = false;
      Found = Value.Function;
      return;
    }
    if (Value.Kind != EOperand::Register || !Seen.insert(Value.Id).second) {
      bOne = Value.Kind == EOperand::Register && bOne;
      return;
    }
    const auto It = Definitions.find(Value.Id);
    if (It == Definitions.end()) {
      bOne = false;
      return;
    }
    for (const auto &[Block, Index] : It->second) {
      const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
      if (Made.Op == EOp::Move) {
        for (const COperand &Arm : Made.Operands)
          Each(Arm);
        continue;
      }
      if (Made.Op != EOp::Load) {
        bOne = false;
        return;
      }
      llvm::SmallVector<unsigned, 2> Places;
      llvm::DenseSet<unsigned> FormSeen;
      formPlaces(Made.Target, Places, FormSeen);
      if (Places.empty()) {
        bOne = false;
        return;
      }
      for (const unsigned Place : Places) {
        if (!localCandidate(Place)) {
          bOne = false;
          return;
        }
        for (const COperand &Stored : StoresInto.lookup(Place))
          Each(Stored);
        for (const COperand &Stored : Initializers.lookup(Place))
          Each(Stored);
      }
    }
  };
  Each(Callee);
  return bOne ? Found : nullptr;
}

bool CVerification::threadParameterPassed(const COperand &Operand,
                                          llvm::DenseMap<unsigned, bool> &Seen) {
  storesByPlace();
  const auto *Function = dyn_cast_or_null<FunctionDecl>(IR.Owner);
  // A place that is the parameter (of a reference parameter what it refers
  // to), never stored into; a local every store of which is one passed on.
  auto Place = [&](unsigned Id) {
    const CPlace &Made = Solver.place(Id);
    if (!Made.Path.empty())
      return false;
    const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(
        declaredAs(Made.Root == ERoot::ParamReferent
                       ? Made.anchorDecl()
                       : declarationNamed(Made)));
    // The function's own parameter, by value: never stored into, nor
    // untracked anywhere in the body (the test of a local: its address taken
    // or a non-const reference bound, by the cells pass; a closure, a lambda
    // called in place or a local reference naming it).
    if (Parameter && Function &&
        Parameter->getDeclContext() == Function &&
        (Made.Root == ERoot::ParamReferent || Made.Root == ERoot::Local))
      return Made.Root == ERoot::Local && !StoresInto.contains(Id) &&
             threadLocalTracked(Id, true);
    if (Made.Root != ERoot::Local || !localCandidate(Id))
      return false;
    // Asked before: on the way being followed (a cycle) or decided.
    if (const auto It = Seen.find(Id); It != Seen.end())
      return It->second;
    Seen[Id] = false;
    bool bAny = false;
    for (const COperand &Stored : StoresInto.lookup(Id)) {
      bAny = true;
      if (!threadParameterPassed(Stored, Seen))
        return false;
    }
    for (const COperand &Stored : Initializers.lookup(Id)) {
      bAny = true;
      if (!threadParameterPassed(Stored, Seen))
        return false;
    }
    Seen[Id] = bAny;
    return bAny;
  };
  switch (Operand.Kind) {
  case EOperand::Place:
  case EOperand::Address:
  case EOperand::Object:
    return Place(Operand.Id);
  case EOperand::Register:
    break;
  case EOperand::None:
  case EOperand::Null:
  case EOperand::Function:
  case EOperand::Number:
  case EOperand::Unknown:
    return false;
  }
  if (const COperand *Moved = movedArgument(Operand))
    return threadParameterPassed(*Moved, Seen);
  const auto It = Definitions.find(Operand.Id);
  if (It == Definitions.end())
    return false;
  for (const auto &[Block, Index] : It->second) {
    const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
    bool bPassed = false;
    switch (Made.Op) {
    case EOp::Load: {
      llvm::SmallVector<unsigned, 2> Places;
      llvm::DenseSet<unsigned> FormSeen;
      formPlaces(Made.Target, Places, FormSeen);
      bPassed = !Places.empty() && llvm::all_of(Places, Place);
      break;
    }
    case EOp::Move:
      bPassed = !Made.Operands.empty() &&
                llvm::all_of(Made.Operands, [&](const COperand &Arm) {
                  return threadParameterPassed(Arm, Seen);
                });
      break;
    case EOp::Pointer:
      bPassed = threadParameterPassed(
          Made.Operands.empty() ? Made.Target : Made.Operands[0], Seen);
      break;
    case EOp::Compute:
      // An integral conversion between integer types (not to `bool`), as the
      // lowering marks it; no operator.
      bPassed = Made.bIntegerConversion && Made.Operands.size() == 1 &&
                threadParameterPassed(Made.Operands[0], Seen);
      break;
    default:
      break;
    }
    if (!bPassed)
      return false;
  }
  return true;
}

bool CVerification::threadLocalTracked(unsigned Place, bool bParameter) {
  // A parameter is given its value by the caller: only its address never
  // taken (EXACT) is asked of it.
  if (bParameter ? !Solver.isExact(Place) : !localCandidate(Place))
    return false;
  reachingIndex();
  // A closure made with it, a lambda called in place that uses it; a local
  // reference bound to a local (UntrackedPlaces, BoundPlaces).
  if (UntrackedPlaces.contains(Place))
    return false;
  return Solver.place(Place).Root != ERoot::Local || !BoundPlaces.contains(Place);
}

void CVerification::reachingIndex() {
  if (bReachingIndex)
    return;
  bReachingIndex = true;
  // What an operand names: the places its form designates, and of a copy of
  // it (a register a `load` defines) the places the load reads.
  auto Names = [&](const COperand &Operand, llvm::DenseSet<unsigned> &Into) {
    llvm::SmallVector<unsigned, 2> Places;
    llvm::DenseSet<unsigned> FormSeen;
    formPlaces(Operand, Places, FormSeen);
    Into.insert(Places.begin(), Places.end());
    if (Operand.Kind != EOperand::Register)
      return;
    const auto It = Definitions.find(Operand.Id);
    if (It == Definitions.end())
      return;
    for (const auto &[Block, Index] : It->second) {
      const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
      if (Made.Op != EOp::Load)
        continue;
      llvm::SmallVector<unsigned, 2> Loaded;
      llvm::DenseSet<unsigned> LoadSeen;
      formPlaces(Made.Target, Loaded, LoadSeen);
      Into.insert(Loaded.begin(), Loaded.end());
    }
  };
  const unsigned Count = IR.Blocks.size();
  ReachingPredecessors.assign(Count, {});
  ReachingReached.assign(Count, false);
  for (unsigned Block = 0; Block < Count; ++Block) {
    const CBlock &Made = IR.Blocks[Block];
    for (const CEdge &Edge : Made.Successors)
      if (Edge.Block < Count)
        ReachingPredecessors[Edge.Block].push_back(
            {Block, Edge.Kind == EEdge::Exception});
    for (unsigned Index = 0; Index < Made.Instructions.size(); ++Index) {
      const CInstruction &Each = Made.Instructions[Index];
      // A closure made with it, by copy or by reference, a capture alone; a
      // lambda called in place that uses it (its body is spliced here, its
      // by-reference captures the local's own place).
      if (Each.Op == EOp::MkClosure)
        for (const COperand &Operand : Each.Operands)
          Names(Operand, UntrackedPlaces);
      if (Each.Context < IR.Contexts.size() &&
          IR.Contexts[Each.Context].Kind == EContext::InlinedLambda) {
        Names(Each.Target, UntrackedPlaces);
        for (const COperand &Operand : Each.Operands)
          Names(Operand, UntrackedPlaces);
      }
      if (Each.Op != EOp::Store || Each.Operands.empty())
        continue;
      // Into one place: it replaces what was there; into one of several, it
      // is added.
      llvm::SmallVector<unsigned, 2> Places;
      llvm::DenseSet<unsigned> FormSeen;
      formPlaces(Each.Target, Places, FormSeen);
      for (const unsigned Place : Places) {
        auto &Stores = ReachingStoresOf[Place];
        if (Stores.empty() || Stores.back().Made != &Each)
          Stores.push_back({Block, Index, &Each, Places.size() == 1});
      }
    }
  }
  // A local reference bound to a local, written through or not (a reference
  // that extends a temporary's lifetime is that temporary: the local).
  for (const CDiscard &Binding : IR.Bindings)
    Names(Binding.Value, BoundPlaces);
  // The blocks reachable from the entry (no store reaches any other).
  if (Count == 0)
    return;
  llvm::SmallVector<unsigned, 16> Work{0};
  ReachingReached[0] = true;
  while (!Work.empty()) {
    const unsigned Block = Work.pop_back_val();
    for (const CEdge &Edge : IR.Blocks[Block].Successors)
      if (Edge.Block < Count && !ReachingReached[Edge.Block]) {
        ReachingReached[Edge.Block] = true;
        Work.push_back(Edge.Block);
      }
  }
}

void CVerification::reachingStores(
    unsigned Place, std::pair<unsigned, unsigned> At,
    llvm::SmallVectorImpl<const CInstruction *> &Out) {
  reachingIndex();
  llvm::ArrayRef<CReachingStore> Stores;
  if (const auto It = ReachingStoresOf.find(Place); It != ReachingStoresOf.end())
    Stores = It->second;
  reachingIn(Stores, At, Out);
}

void CVerification::reachingIn(llvm::ArrayRef<CReachingStore> Stores,
                               std::pair<unsigned, unsigned> At,
                               llvm::SmallVectorImpl<const CInstruction *> &Out) {
  reachingIndex();
  if (At.first >= IR.Blocks.size() || !ReachingReached[At.first])
    return;
  auto Add = [&](const CInstruction *Each) {
    if (!llvm::is_contained(Out, Each))
      Out.push_back(Each);
  };
  // The stores of the block before the instruction \p Limit, last first,
  // down to one that replaces the local: true when one does (the way ends).
  auto Within = [&](unsigned Block, unsigned Limit) {
    const auto *End = llvm::partition_point(Stores, [&](const CReachingStore &Each) {
      return Each.Block < Block || (Each.Block == Block && Each.Index < Limit);
    });
    for (const auto *It = End; It != Stores.begin();) {
      --It;
      if (It->Block != Block)
        break;
      Add(It->Made);
      if (It->bReplaces)
        return true;
    }
    return false;
  };
  // The ways go on before the block's first instruction: the entry, the
  // predecessors reachable from it (an exceptional edge adds ReachingAll).
  llvm::SmallVector<unsigned, 16> Work;
  llvm::DenseSet<unsigned> Searched;
  auto Before = [&](unsigned Block) {
    if (Block == 0)
      Add(ReachingEntry);
    for (const auto &[Predecessor, bExceptional] : ReachingPredecessors[Block]) {
      if (!ReachingReached[Predecessor])
        continue;
      if (bExceptional)
        Add(ReachingAll);
      if (Searched.insert(Predecessor).second)
        Work.push_back(Predecessor);
    }
  };
  if (!Within(At.first, At.second))
    Before(At.first);
  while (!Work.empty()) {
    const unsigned Block = Work.pop_back_val();
    if (!Within(Block, IR.Blocks[Block].Instructions.size()))
      Before(Block);
  }
}

bool CVerification::threadLocalReaching(unsigned Place,
                                        std::pair<unsigned, unsigned> At,
                                        CState &S, CProofs &Seen) {
  storesByPlace();
  if (!threadLocalTracked(Place) ||
      (!StoresInto.contains(Place) && !Initializers.contains(Place)))
    return false;
  llvm::SmallVector<const CInstruction *, 4> Stores;
  reachingStores(Place, At, Stores);
  if (Stores.empty() || llvm::is_contained(Stores, ReachingEntry))
    return false;
  // An exceptional way: every store of it.
  if (llvm::is_contained(Stores, ReachingAll)) {
    for (const COperand &Stored : StoresInto.lookup(Place))
      if (!threadLocalProven(Stored, S, Seen))
        return false;
    for (const COperand &Stored : Initializers.lookup(Place))
      if (!threadLocalProven(Stored, S, Seen))
        return false;
  }
  for (const CInstruction *Each : Stores)
    if (Each != ReachingAll && !threadLocalProven(Each->Operands[0], S, Seen))
      return false;
  return true;
}

// `DMibReturnsPart` (CONTRACTS.md §2.9 (2), SOLVER.md §9e).

/// The declaration a place's root is of: a variable, or the parameter of a
/// ParamReferent (whose referent isn't the parameter's own storage, so
/// declarationNamed names none).
static const Decl *rootDeclaration(const CPlace &Place) {
  if (Place.Root == ERoot::ParamReferent)
    return Place.anchorDecl();
  return Place.Path.empty() ? declarationNamed(Place) : nullptr;
}

bool CVerification::partRootParameter(const Decl *Declared) const {
  const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(Declared);
  return Parameter && PartFunction &&
         Parameter->getDeclContext() == PartFunction &&
         returnsPartOfParameter(PartFunction,
                                Parameter->getFunctionScopeIndex());
}

bool CVerification::partExplicitObject(const Decl *Declared) const {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(PartFunction);
  return Method && Method->isExplicitObjectMemberFunction() &&
         Method->getNumParams() >= 1 && Method->getParamDecl(0) == Declared &&
         Method->getParamDecl(0)->getType()->isReferenceType();
}

bool CVerification::partPlace(unsigned Place) const {
  // The path from the root, then the root.
  llvm::SmallVector<CStep, 4> Steps;
  unsigned At = Place;
  for (int Parent = Solver.parentOf(At); Parent >= 0;
       At = static_cast<unsigned>(Parent), Parent = Solver.parentOf(At))
    Steps.push_back(Solver.place(At).Path.back());
  std::reverse(Steps.begin(), Steps.end());
  const CPlace &Root = Solver.place(At);
  const FieldDecl *Member = returnsPartMember(PartFunction);
  const std::optional<StringRef> Name = returnsPartName(PartFunction);
  const bool bObject = returnsPartOfObject(PartFunction);
  size_t i = 0;
  const Decl *Declared = rootDeclaration(Root);
  // An explicit object declared so itself is the parameter form (the IR
  // names it `This`).
  const auto *Method = dyn_cast<CXXMethodDecl>(PartFunction);
  if (Root.Root == ERoot::This && Method &&
      Method->isExplicitObjectMemberFunction() &&
      partRootParameter(Method->getParamDecl(0))) {
    if (!Method->getParamDecl(0)->getType()->isReferenceType())
      return false;
  } else if (Root.Root == ERoot::This ||
      (Root.Root == ERoot::ParamReferent && partExplicitObject(Declared) &&
       !partRootParameter(Declared))) {
    if (!bObject)
      return false;
    if (Name && !Name->empty()) {
      // The member form: `This` (through its bases) stepped to Member.
      if (!Member)
        return false;
      while (i < Steps.size() && Steps[i].Kind == EStep::Base)
        ++i;
      if (i == Steps.size() || Steps[i].Kind != EStep::Field ||
          !Steps[i].Declaration ||
          Steps[i].Declaration->getCanonicalDecl() != Member->getCanonicalDecl())
        return false;
      ++i;
    }
  } else if (Root.Root == ERoot::ParamReferent) {
    // A reference parameter declared so; what a pointer parameter points to
    // is a load of it (partLoaded).
    const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(Declared);
    if (!partRootParameter(Parameter) ||
        !Parameter->getType()->isReferenceType())
      return false;
  } else
    return false;
  // Containment: a member that isn't `mutable` or a reference, a base, an
  // element; never through a pointer or somewhere the path limit made
  // unknown.
  for (; i < Steps.size(); ++i)
    switch (Steps[i].Kind) {
    case EStep::Field:
      if (const auto *Field = dyn_cast_or_null<FieldDecl>(Steps[i].Declaration);
          !Field || Field->isMutable() || Field->getType()->isReferenceType())
        return false;
      break;
    case EStep::Base:
    case EStep::Element:
      break;
    case EStep::Deref:
    case EStep::Any:
      return false;
    }
  return true;
}

bool CVerification::partReturned(const COperand &Operand) {
  if (partSlotValue(Operand))
    return true;
  CProofs Seen;
  if (Operand.Kind == EOperand::Object)
    return partHandle(Operand, Seen);
  // A result by value that isn't a pointer: the root parameter itself, as a
  // handle is (the old engine's: what isn't a glvalue or a pointer is judged
  // as a handle).
  const QualType Result = PartFunction->getReturnType();
  if (!Result->isPointerType() && !Result->isReferenceType() &&
      !Result->isNullPtrType() && Operand.Kind == EOperand::Register)
    if (const auto It = Definitions.find(Operand.Id);
        It != Definitions.end() && It->second.size() == 1) {
      const CInstruction &Load =
          IR.Blocks[It->second[0].first].Instructions[It->second[0].second];
      if (Load.Op == EOp::Load && partHandle(Load.Target, Seen))
        return true;
    }
  return partProven(Operand, Seen);
}

bool CVerification::partSlotValue(const COperand &Operand) {
  // The load of the slot: of a reference parameter what it refers to, of a
  // pointer parameter what it points to (`*_pSlot`); `*` of the value
  // returned by reference folds to the value itself.
  if (Operand.Kind != EOperand::Register)
    return false;
  // Of what it points to returned by reference, `&*` of the load.
  auto OneDefinition = [&](const COperand &Of) -> const CInstruction * {
    const auto Found = Definitions.find(Of.Id);
    if (Of.Kind != EOperand::Register || Found == Definitions.end() ||
        Found->second.size() != 1)
      return nullptr;
    return &IR.Blocks[Found->second[0].first]
                .Instructions[Found->second[0].second];
  };
  if (const CInstruction *Address = OneDefinition(Operand);
      Address && Address->Op == EOp::Addr)
    if (const CInstruction *Star = OneDefinition(Address->Target);
        Star && Star->Op == EOp::Deref && Star->Target.Kind == EOperand::Register)
      return partSlotValue(Star->Target);
  const auto It = Definitions.find(Operand.Id);
  if (It == Definitions.end() || It->second.size() != 1)
    return false;
  const CInstruction &Load =
      IR.Blocks[It->second[0].first].Instructions[It->second[0].second];
  if (Load.Op != EOp::Load)
    return false;
  const ParmVarDecl *Parameter = nullptr;
  if (Load.Target.Kind == EOperand::Place &&
      Solver.place(Load.Target.Id).Root == ERoot::ParamReferent &&
      Solver.place(Load.Target.Id).Path.empty()) {
    Parameter = dyn_cast_or_null<ParmVarDecl>(
        rootDeclaration(Solver.place(Load.Target.Id)));
    if (!Parameter || !Parameter->getType()->isReferenceType())
      return false;
  } else if (Load.Target.Kind == EOperand::Register) {
    const auto Deref = Definitions.find(Load.Target.Id);
    if (Deref == Definitions.end() || Deref->second.size() != 1)
      return false;
    const CInstruction &Star =
        IR.Blocks[Deref->second[0].first].Instructions[Deref->second[0].second];
    if (Star.Op != EOp::Deref || Star.Target.Kind != EOperand::Register)
      return false;
    const auto Pointer = Definitions.find(Star.Target.Id);
    if (Pointer == Definitions.end() || Pointer->second.size() != 1)
      return false;
    const CInstruction &Loaded =
        IR.Blocks[Pointer->second[0].first]
            .Instructions[Pointer->second[0].second];
    if (Loaded.Op != EOp::Load || Loaded.Target.Kind != EOperand::Place ||
        Solver.place(Loaded.Target.Id).Root != ERoot::Local ||
        !Solver.place(Loaded.Target.Id).Path.empty())
      return false;
    Parameter = dyn_cast_or_null<ParmVarDecl>(
        declarationNamed(Solver.place(Loaded.Target.Id)));
    // A pointer parameter never pointed elsewhere.
    if (!Parameter || !Parameter->getType()->isPointerType() ||
        !partParameterKept(Loaded.Target.Id))
      return false;
  } else
    return false;
  // Of the VALUE reading, a slot that is a pointer to const.
  if (!partRootParameter(Parameter) ||
      !returnsLoadedPart(PartFunction, Parameter->getFunctionScopeIndex()))
    return false;
  const QualType Held = Parameter->getType()->getPointeeType();
  return Held->isPointerType() && Held.isConstQualified();
}

bool CVerification::partProven(const COperand &Operand, CProofs &Seen) {
  switch (Operand.Kind) {
  case EOperand::Null:
    return true;
  case EOperand::Place:
  case EOperand::Address:
  case EOperand::Object:
    return partPlace(Operand.Id);
  case EOperand::None:
  case EOperand::Function:
  case EOperand::Number:
  case EOperand::Unknown:
    return false;
  case EOperand::Register:
    break;
  }
  if (const auto Asked = Seen.find(Operand.Id); Asked != Seen.end())
    return Asked->second;
  Seen[Operand.Id] = false;
  const auto It = Definitions.find(Operand.Id);
  if (It == Definitions.end())
    return false;
  const FieldDecl *Member = returnsPartMember(PartFunction);
  // Every definition (every arm of a conditional, reached or not).
  for (const auto &[Block, Index] : It->second) {
    const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
    bool bProven = false;
    switch (Made.Op) {
    case EOp::Load:
      bProven = partLoaded(Made.Target, Seen);
      break;
    case EOp::Field: {
      const auto *Field = dyn_cast_or_null<FieldDecl>(Made.Declaration);
      llvm::DenseSet<unsigned> ObjectSeen;
      // Member of the member form, on exactly the object.
      if (Member && Field &&
          Field->getCanonicalDecl() == Member->getCanonicalDecl())
        bProven = partObject(Made.Target, ObjectSeen);
      else
        bProven = Field && !Field->isMutable() &&
                  !Field->getType()->isReferenceType() &&
                  partProven(Made.Target, Seen);
      break;
    }
    case EOp::Base:
    case EOp::Element:
    case EOp::Deref:
    case EOp::Addr:
      bProven = partProven(Made.Target, Seen);
      break;
    case EOp::PtrAdd: {
      // A pointer stepped by a number stays in its array; one to a whole
      // object names nothing (r353, r356), nor does a null one.
      llvm::DenseSet<unsigned> WholeSeen, NullSeen;
      bProven =
          !Made.Operands.empty() && !partWhole(Made.Operands[0], WholeSeen) &&
          (Made.bZeroStep || !partNullStepped(Made.Operands[0], NullSeen)) &&
          partProven(Made.Operands[0], Seen);
      break;
    }
    case EOp::Move:
      // A lambda called in place returns no declared result (the old
      // engine's: a call of no function declared so).
      if (Made.Context < IR.Contexts.size() &&
          IR.Contexts[Made.Context].Kind == EContext::InlinedLambda)
        break;
      bProven = !Made.Operands.empty() &&
                llvm::all_of(Made.Operands, [&](const COperand &Arm) {
                  return (Arm.Kind == EOperand::Register &&
                          !Definitions.contains(Arm.Id)) ||
                         partProven(Arm, Seen);
                });
      break;
    case EOp::Pointer:
      // The same object: to a base or adding const (the old engine's: an
      // implicit no-op or derived-to-base conversion, an explicit cast that
      // keeps or adds const). Not to a derived class, other bytes, `void *`,
      // through an integer, dynamic, or removing const (disagreement E-D1).
      switch (static_cast<EPointer>(Made.Kind)) {
      case EPointer::Base:
      case EPointer::Const:
        bProven = partProven(
            Made.Operands.empty() ? Made.Target : Made.Operands[0], Seen);
        break;
      case EPointer::Derived:
      case EPointer::Bits:
      case EPointer::Unconst:
      case EPointer::Dynamic:
      case EPointer::OrNull:
      case EPointer::FromInt:
      case EPointer::ToInt:
        break;
      }
      break;
    case EOp::Call:
    case EOp::Construct:
      bProven = partCall(Made, Operand, Seen);
      break;
    case EOp::Store:
    case EOp::Compute:
    case EOp::MkClosure:
    case EOp::Suspend:
    case EOp::Ret:
    case EOp::Coret:
    case EOp::RampRet:
    case EOp::Throw:
    case EOp::InitDone:
    case EOp::Decl:
    case EOp::Ends:
    case EOp::Unwound:
    case EOp::EndLife:
    case EOp::Param:
    case EOp::CatchParam:
    case EOp::Default:
    case EOp::FormFn:
    case EOp::Point:
    case EOp::Unknown:
      break;
    }
    if (!bProven)
      return false;
  }
  Seen[Operand.Id] = true;
  return true;
}

bool CVerification::partLoaded(const COperand &Designated, CProofs &Seen) {
  storesByPlace();
  // A recognised move or forward designates what its argument designates.
  if (const COperand *Moved = movedArgument(Designated))
    return partLoaded(*Moved, Seen);
  if ((Designated.Kind == EOperand::Place ||
       Designated.Kind == EOperand::Address) &&
      Solver.place(Designated.Id).Path.empty()) {
    const CPlace &Place = Solver.place(Designated.Id);
    const auto *Variable = dyn_cast_or_null<VarDecl>(declarationNamed(Place));
    // The pointer parameter declared so, never pointed elsewhere.
    if (Place.Root == ERoot::Local && partRootParameter(Variable))
      return Variable->getType()->isPointerType() &&
             partParameterKept(Designated.Id);
    // A reference variable is what it is bound to.
    if (Place.Root == ERoot::Local && Variable &&
        Variable->getType()->isReferenceType() && !isa<ParmVarDecl>(Variable))
      if (const auto It = StoresInto.find(Designated.Id);
          It != StoresInto.end() && It->second.size() == 1)
        return partProven(It->second.front(), Seen);
  }
  // A local proven by all its stores.
  llvm::SmallVector<unsigned, 2> Places;
  llvm::DenseSet<unsigned> FormSeen;
  formPlaces(Designated, Places, FormSeen);
  if (!Places.empty() && llvm::all_of(Places, [&](unsigned Place) {
        return localCandidate(Place);
      }))
    return llvm::all_of(Places, [&](unsigned Place) { return partLocal(Place); });
  return false;
}

bool CVerification::partLocal(unsigned Place) {
  if (AssumedPartLocals)
    return Place != InitializedNow && AssumedPartLocals->contains(Place);
  if (!PartLocals) {
    // The greatest set: every candidate assumed, those with a store not
    // proven under the assumption dropped, until nothing changes.
    llvm::DenseSet<unsigned> Assumed;
    for (const auto &[Each, Stored] : StoresInto)
      if (localCandidate(Each))
        Assumed.insert(Each);
    for (bool bChanged = true; bChanged;) {
      bChanged = false;
      AssumedPartLocals = &Assumed;
      llvm::SmallVector<unsigned, 4> Dropped;
      for (const unsigned Each : Assumed) {
        bool bProven = true;
        for (const COperand &Stored : StoresInto.lookup(Each)) {
          CProofs Seen;
          bProven = bProven && partProven(Stored, Seen);
        }
        InitializedNow = Each;
        for (const COperand &Stored : Initializers.lookup(Each)) {
          CProofs Seen;
          bProven = bProven && partProven(Stored, Seen);
        }
        InitializedNow = ~0u;
        if (!bProven)
          Dropped.push_back(Each);
      }
      AssumedPartLocals = nullptr;
      for (const unsigned Each : Dropped)
        bChanged |= Assumed.erase(Each);
    }
    PartLocals = std::move(Assumed);
  }
  return PartLocals->contains(Place);
}

bool CVerification::partWhole(const COperand &Operand,
                              llvm::DenseSet<unsigned> &Seen) {
  // Of a place: the whole of a variable, a parameter's referent or `this`, or
  // a member that isn't an array; not an element.
  auto WholePlace = [&](unsigned Place) {
    const CPlace &Made = Solver.place(Place);
    if (Made.Path.empty())
      return true;
    const CStep &Last = Made.Path.back();
    if (Last.Kind == EStep::Field)
      if (const auto *Field = dyn_cast_or_null<FieldDecl>(Last.Declaration))
        return !Field->getType()->isArrayType();
    return Last.Kind == EStep::Base;
  };
  switch (Operand.Kind) {
  case EOperand::Place:
  case EOperand::Address:
  case EOperand::Object:
    return WholePlace(Operand.Id);
  case EOperand::Register:
    break;
  case EOperand::None:
  case EOperand::Null:
  case EOperand::Function:
  case EOperand::Number:
  case EOperand::Unknown:
    return false;
  }
  if (!Seen.insert(Operand.Id).second)
    return false;
  const auto It = Definitions.find(Operand.Id);
  if (It == Definitions.end())
    return false;
  storesByPlace();
  for (const auto &[Block, Index] : It->second) {
    const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
    switch (Made.Op) {
    case EOp::Addr:
      // `&x.m` of a member that isn't an array; `&*p` is `p` (folded).
      if (Made.Target.Kind != EOperand::Register) {
        if (WholePlace(Made.Target.Id))
          return true;
        break;
      }
      if (const auto Step = Definitions.find(Made.Target.Id);
          Step != Definitions.end())
        for (const auto &[StepBlock, StepIndex] : Step->second) {
          const CInstruction &Stepped =
              IR.Blocks[StepBlock].Instructions[StepIndex];
          if (Stepped.Op == EOp::Field)
            if (const auto *Field =
                    dyn_cast_or_null<FieldDecl>(Stepped.Declaration);
                Field && !Field->getType()->isArrayType())
              return true;
          // `&*p` (spelled so, `__builtin_addressof(*p)`, through a reference
          // bound to `*p` or cast to one): what `p` points to.
          if (Stepped.Op == EOp::Deref && partWhole(Stepped.Target, Seen))
            return true;
        }
      break;
    case EOp::Move:
      // A conditional, a comma, a statement expression, a lambda called in
      // place: any arm that is one (an arm that gives no value, a throw,
      // isn't).
      for (const COperand &Arm : Made.Operands)
        if (partWhole(Arm, Seen))
          return true;
      break;
    case EOp::Pointer:
      // Past a conversion to a base or adding const.
      if ((static_cast<EPointer>(Made.Kind) == EPointer::Base ||
           static_cast<EPointer>(Made.Kind) == EPointer::Const) &&
          partWhole(Made.Operands.empty() ? Made.Target : Made.Operands[0],
                    Seen))
        return true;
      break;
    case EOp::Load: {
      // A local, or a temporary a reference extends: any value stored into
      // it that is one, or values that can't be told (its address taken); a
      // parameter isn't.
      llvm::SmallVector<unsigned, 2> Places;
      llvm::DenseSet<unsigned> FormSeen;
      formPlaces(Made.Target, Places, FormSeen);
      for (const unsigned Place : Places) {
        const CPlace &Loaded = Solver.place(Place);
        const auto *Variable =
            dyn_cast_or_null<VarDecl>(declarationNamed(Loaded));
        if (!Loaded.Path.empty() ||
            (Loaded.Root != ERoot::Temporary &&
             (Loaded.Root != ERoot::Local || !Variable ||
              isa<ParmVarDecl>(Variable))))
          continue;
        if (!localCandidate(Place))
          return true;
        for (const COperand &Stored : StoresInto.lookup(Place))
          if (partWhole(Stored, Seen))
            return true;
        for (const COperand &Stored : Initializers.lookup(Place))
          if (partWhole(Stored, Seen))
            return true;
      }
      break;
    }
    default:
      break;
    }
  }
  return false;
}

bool CVerification::partNullStepped(const COperand &Operand,
                                    llvm::DenseSet<unsigned> &Seen) {
  if (Operand.Kind == EOperand::Null)
    return true;
  if (Operand.Kind != EOperand::Register || !Seen.insert(Operand.Id).second)
    return false;
  const auto It = Definitions.find(Operand.Id);
  if (It == Definitions.end())
    return false;
  storesByPlace();
  // A GNU `?:` gives its second arm only when the first is null: null when
  // each arm's move may be.
  if (llvm::any_of(It->second, [&](const auto &Defined) {
        return IR.Blocks[Defined.first]
            .Instructions[Defined.second]
            .bBinaryConditionalArm;
      }))
    return llvm::all_of(It->second, [&](const auto &Defined) {
      const CInstruction &Made =
          IR.Blocks[Defined.first].Instructions[Defined.second];
      return Made.Op == EOp::Move && !Made.Operands.empty() &&
             llvm::all_of(Made.Operands, [&](const COperand &Arm) {
               return partNullStepped(Arm, Seen);
             });
    });
  for (const auto &[Block, Index] : It->second) {
    const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
    switch (Made.Op) {
    case EOp::Move:
      for (const COperand &Arm : Made.Operands)
        if (partNullStepped(Arm, Seen))
          return true;
      break;
    case EOp::Pointer:
      if (partNullStepped(
              Made.Operands.empty() ? Made.Target : Made.Operands[0], Seen))
        return true;
      break;
    case EOp::PtrAdd:
      if (!Made.Operands.empty() && Made.bZeroStep &&
          partNullStepped(Made.Operands[0], Seen))
        return true;
      break;
    case EOp::Addr:
      // `&*p` (spelled so, `__builtin_addressof(*p)`, through a reference
      // bound to `*p` or cast to one) is `p`.
      if (Made.Target.Kind == EOperand::Register)
        if (const auto Step = Definitions.find(Made.Target.Id);
            Step != Definitions.end())
          for (const auto &[StepBlock, StepIndex] : Step->second) {
            const CInstruction &Stepped =
                IR.Blocks[StepBlock].Instructions[StepIndex];
            if (Stepped.Op == EOp::Deref &&
                partNullStepped(Stepped.Target, Seen))
              return true;
          }
      break;
    case EOp::Load: {
      llvm::SmallVector<unsigned, 2> Places;
      llvm::DenseSet<unsigned> FormSeen;
      formPlaces(Made.Target, Places, FormSeen);
      for (const unsigned Place : Places) {
        const CPlace &Loaded = Solver.place(Place);
        const auto *Variable =
            dyn_cast_or_null<VarDecl>(declarationNamed(Loaded));
        if (!Loaded.Path.empty() ||
            (Loaded.Root != ERoot::Temporary &&
             (Loaded.Root != ERoot::Local || !Variable ||
              isa<ParmVarDecl>(Variable))) ||
            !localCandidate(Place))
          continue;
        auto Stored = [&](const COperand &Value) {
          return partNullStepped(Value, Seen);
        };
        if (!threadLocalTracked(Place)) {
          if (llvm::any_of(StoresInto.lookup(Place), Stored) ||
              llvm::any_of(Initializers.lookup(Place), Stored))
            return true;
          continue;
        }
        llvm::SmallVector<const CInstruction *, 4> Reaching;
        reachingStores(Place, {Block, Index}, Reaching);
        for (const CInstruction *Each : Reaching) {
          if (Each == ReachingEntry)
            continue;
          if (Each == ReachingAll) {
            if (llvm::any_of(StoresInto.lookup(Place), Stored) ||
                llvm::any_of(Initializers.lookup(Place), Stored))
              return true;
            continue;
          }
          if (!Each->Operands.empty() && Stored(Each->Operands[0]))
            return true;
        }
      }
      break;
    }
    default:
      break;
    }
  }
  return false;
}

bool CVerification::partObject(const COperand &Operand,
                               llvm::DenseSet<unsigned> &Seen) {
  switch (Operand.Kind) {
  case EOperand::Place:
  case EOperand::Address:
  case EOperand::Object: {
    const CPlace &Made = Solver.place(Operand.Id);
    if (!(Made.Root == ERoot::This ||
          (Made.Root == ERoot::ParamReferent &&
           partExplicitObject(rootDeclaration(Made)))))
      return false;
    return llvm::all_of(Made.Path, [](const CStep &Step) {
      return Step.Kind == EStep::Base;
    });
  }
  case EOperand::Register:
    break;
  case EOperand::None:
  case EOperand::Null:
  case EOperand::Function:
  case EOperand::Number:
  case EOperand::Unknown:
    return false;
  }
  if (!Seen.insert(Operand.Id).second)
    return false;
  const auto It = Definitions.find(Operand.Id);
  if (It == Definitions.end())
    return false;
  storesByPlace();
  for (const auto &[Block, Index] : It->second) {
    const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
    bool bObject = false;
    switch (Made.Op) {
    case EOp::Deref:
    case EOp::Addr:
    case EOp::Base:
      bObject = partObject(Made.Target, Seen);
      break;
    case EOp::Pointer:
      bObject = (static_cast<EPointer>(Made.Kind) == EPointer::Base ||
                 static_cast<EPointer>(Made.Kind) == EPointer::Const) &&
                partObject(Made.Operands.empty() ? Made.Target
                                                 : Made.Operands[0],
                           Seen);
      break;
    case EOp::Load: {
      // A local pointer, or a local reference, made only from the object:
      // every store into it, never stepped.
      llvm::SmallVector<unsigned, 2> Places;
      llvm::DenseSet<unsigned> FormSeen;
      formPlaces(Made.Target, Places, FormSeen);
      bObject = !Places.empty();
      for (const unsigned Place : Places) {
        const CPlace &Loaded = Solver.place(Place);
        const auto *Variable =
            dyn_cast_or_null<VarDecl>(declarationNamed(Loaded));
        const bool bReference =
            Variable && Variable->getType()->isReferenceType();
        if (Loaded.Root != ERoot::Local || !Loaded.Path.empty() || !Variable ||
            isa<ParmVarDecl>(Variable) ||
            (!bReference && !localCandidate(Place)) ||
            (bReference && StoresInto.lookup(Place).size() != 1)) {
          bObject = false;
          break;
        }
        for (const COperand &Stored : StoresInto.lookup(Place))
          bObject = bObject && partObject(Stored, Seen);
        for (const COperand &Stored : Initializers.lookup(Place))
          bObject = bObject && partObject(Stored, Seen);
      }
      break;
    }
    default:
      break;
    }
    if (!bObject)
      return false;
  }
  return true;
}

bool CVerification::partCall(const CInstruction &Made, const COperand &Operand,
                             CProofs &Seen) {
  // A recognised move or forward gives its argument.
  if (const COperand *Moved = movedArgument(Operand))
    return partProven(*Moved, Seen);
  const auto *Callee = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
  if (Made.Op != EOp::Call || !Callee ||
      callNotNamed(static_cast<ECall>(Made.Kind)))
    return false;
  const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
  const unsigned Offset =
      Method && Method->isImplicitObjectMemberFunction() ? 1 : 0;
  // A callee declared so given parts (§2.9 (3), the one classification): of
  // the PLACE class the part itself, of the VALUE class the root's own
  // handle (never a part of what holds the slot), of both readings both.
  if (returnsPart(Callee)) {
    auto Part = [&](const COperand &Given, EPartResult Kind, bool bNamesMember,
                    bool bThroughPointer) {
      if (Kind != EPartResult::Value && !partProven(Given, Seen))
        return false;
      if (Kind == EPartResult::Place)
        return true;
      if (bNamesMember)
        return false;
      // The slot: the argument, or what its address given to a pointer
      // parameter names.
      if (bThroughPointer && Given.Kind != EOperand::Address)
        return false;
      return partHandle(Given, Seen);
    };
    bool bAny = false;
    if (returnsPartOfObject(Callee)) {
      if (!Method || Made.Operands.empty())
        return false;
      const std::optional<StringRef> Name = returnsPartName(Callee);
      bAny = true;
      if (!Part(Made.Operands[0], partResultKind(Callee, std::nullopt),
                Name && !Name->empty(),
                Method->isExplicitObjectMemberFunction() &&
                    Method->getParamDecl(0)->getType()->isPointerType()))
        return false;
    }
    for (unsigned iParameter = 0; iParameter < Callee->getNumParams();
         ++iParameter) {
      if (!returnsPartOfParameter(Callee, iParameter))
        continue;
      if (iParameter + Offset >= Made.Operands.size())
        return false;
      bAny = true;
      if (!Part(Made.Operands[iParameter + Offset],
                partResultKind(Callee, iParameter), false,
                Callee->getParamDecl(iParameter)->getType()->isPointerType()))
        return false;
    }
    return bAny;
  }
  if (!Method || Method->isStatic() || Made.Operands.empty())
    return false;
  // The object's own type, before a conversion to a base (§3.2).
  QualType Owner = Made.OperandOwnTypes.empty() ||
                           Made.OperandOwnTypes[0].empty()
                       ? QualType()
                       : Made.OperandOwnTypes[0].front();
  if (Owner.isNull())
    Owner = Method->getThisType()->getPointeeType();
  Owner = Owner.getNonReferenceType();
  const bool bPointerObject = Owner->isPointerType();
  if (bPointerObject)
    Owner = Owner->getPointeeType();
  // `*` or `->` of an iterator: what it is into, of an iterator that is a
  // handle.
  if ((Method->getOverloadedOperator() == OO_Star ||
       Method->getOverloadedOperator() == OO_Arrow) &&
      Method->getNumParams() == 0 && !bPointerObject && isIteratorType(Owner))
    return partHandle(Made.Operands[0], Seen);
  // A recognised accessor of a declared owner that is a part (the old
  // engine's ownerAccessorGivesElement): by its declared result, not C
  // variadic, not virtual unless final, given nothing that can give an
  // element back.
  const ASTContext &Context = Callee->getASTContext();
  if (!isDeclaredOwnerType(Owner, Context) || Method->isVariadic() ||
      (Method->isVirtual() && !Method->hasAttr<FinalAttr>() &&
       !Method->getParent()->hasAttr<FinalAttr>()))
    return false;
  const QualType Result = Method->getReturnType();
  if (!isEntryOfOwnerType(Result, Owner, Context))
    return false;
  const QualType Referent = Result->isPointerType()
                                ? Result->getPointeeType()
                                : Result.getNonReferenceType();
  // Operand k is parameter k - Offset: of an explicit object, the object is
  // parameter 0 too (objectShift).
  const unsigned Shift = Offset;
  for (unsigned iOperand = 1; iOperand < Made.Operands.size(); ++iOperand) {
    if (iOperand - Shift >= Method->getNumParams())
      return false;
    const QualType Parameter = Method->getParamDecl(iOperand - Shift)->getType();
    const llvm::ArrayRef<QualType> Own =
        iOperand < Made.OperandOwnTypes.size()
            ? llvm::ArrayRef<QualType>(Made.OperandOwnTypes[iOperand])
            : llvm::ArrayRef<QualType>();
    // A parameter by value gives back nothing of plain data, of a type
    // related to the element too (the old engine's argumentCanGiveBack: an
    // index); by reference or pointer, the shared test.
    if (!Parameter->isReferenceType() && !Parameter->isPointerType()) {
      if (malterlib::canGiveBack(Parameter, Referent, Context) ||
          (Referent->isPointerType() &&
           malterlib::canGiveBack(Parameter, Referent->getPointeeType(),
                                  Context)) ||
          llvm::any_of(Own, [&](QualType Type) {
            return Type->isRecordType() && canGiveBack(Type, {}, Referent);
          }))
        return false;
      continue;
    }
    if (canGiveBack(Parameter, Own, Referent))
      return false;
  }
  return partProven(Made.Operands[0], Seen);
}

bool CVerification::partHandle(const COperand &Operand, CProofs &Seen,
                               const CInstruction *Via) {
  storesByPlace();
  if (Operand.Kind == EOperand::Register) {
    // A call that gives a part; a recognised move of a handle is it.
    if (const COperand *Moved = movedArgument(Operand))
      return partHandle(*Moved, Seen, Via);
    const auto It = Definitions.find(Operand.Id);
    if (It == Definitions.end() || It->second.size() != 1)
      return false;
    const CInstruction &Made =
        IR.Blocks[It->second[0].first].Instructions[It->second[0].second];
    if (Made.Op == EOp::Addr || Made.Op == EOp::Deref)
      return partHandle(Made.Target, Seen, Via);
    return Made.Op == EOp::Call && partCall(Made, Operand, Seen);
  }
  // What reads it to make what is judged (a copy or a move of it) doesn't
  // change it for this.
  if (Operand.Kind != EOperand::Place && Operand.Kind != EOperand::Address &&
      Operand.Kind != EOperand::Object)
    return false;
  const CPlace &Made = Solver.place(Operand.Id);
  if (!Made.Path.empty())
    return false;
  const auto *Variable = dyn_cast_or_null<VarDecl>(rootDeclaration(Made));
  // The root parameter itself: by value, or by reference to const.
  if (partRootParameter(Variable)) {
    if (Made.Root == ERoot::ParamReferent)
      return Variable->getType()->isReferenceType() &&
             Variable->getType().getNonReferenceType().isConstQualified() &&
             partUnchanged(Operand.Id, nullptr, Via);
    return Made.Root == ERoot::Local &&
           !Variable->getType()->isReferenceType() &&
           partUnchanged(Operand.Id, nullptr, Via);
  }
  // A temporary, the result slot or a local: what makes it, a copy or move
  // (of an iterator or a class that can refer, not an owner) of a handle, or
  // a call that gives a part; of a local, never changed after.
  if (Made.Root != ERoot::Temporary && Made.Root != ERoot::ReturnSlot &&
      !(Made.Root == ERoot::Local && Variable && !isa<ParmVarDecl>(Variable) &&
        !Variable->getType()->isReferenceType()))
    return false;
  const CInstruction *Maker = nullptr;
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Each : Block.Instructions)
      if ((Each.Op == EOp::Construct || Each.Op == EOp::Call ||
           Each.Op == EOp::Store) &&
          (Each.Target.Kind == EOperand::Place ||
           Each.Target.Kind == EOperand::Address ||
           Each.Target.Kind == EOperand::Object) &&
          Each.Target.Id == Operand.Id) {
        if (Maker)
          return false;
        Maker = &Each;
      }
  if (!Maker || Maker->Op == EOp::Store)
    return false;
  // The hidden iterator of a range-based `for` is stepped and read only by
  // the language (the old engine's loop variable of a range over a part).
  if (Made.Root == ERoot::Local && !IR.RangeLoopVariables.count(Variable) &&
      !partUnchanged(Operand.Id, Maker, Via))
    return false;
  if (Maker->Op == EOp::Call)
    return partCall(*Maker, Operand, Seen);
  const auto *Constructor =
      dyn_cast_or_null<CXXConstructorDecl>(Maker->Declaration);
  if (!Constructor || Maker->Operands.size() != 1 ||
      !Constructor->isCopyOrMoveConstructor())
    return false;
  const QualType Type =
      Constructor->getASTContext().getCanonicalTagType(Constructor->getParent());
  if (!isIteratorType(Type) &&
      (isDeclaredOwnerType(Type, Constructor->getASTContext()) ||
       !canReferBack(Type, Constructor->getASTContext())))
    return false;
  if (!HandleLocals.insert(Operand.Id).second)
    return false;
  const bool bHandle = partHandle(Maker->Operands[0], Seen, Maker);
  HandleLocals.erase(Operand.Id);
  return bHandle;
}

bool CVerification::partParameterKept(unsigned Place) {
  // Nothing stored into it (also through a recognised move's result), and
  // it is named only to be loaded or given to a recognised move or forward
  // (the old engine's: not assigned, nothing untracks it).
  storesByPlace();
  if (StoresInto.contains(Place))
    return false;
  if (Solver.isExact(Place))
    return true;
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Each : Block.Instructions) {
      if (Each.Op == EOp::Load || Each.Op == EOp::Decl ||
          Each.Op == EOp::Ends || Each.Op == EOp::Unwound ||
          Each.Op == EOp::Param)
        continue;
      if (Each.Op == EOp::Call && Each.Result &&
          movedArgument({EOperand::Register, Each.Result}))
        continue;
      for (const COperand &Operand : Each.Operands)
        if ((Operand.Kind == EOperand::Place ||
             Operand.Kind == EOperand::Address) &&
            Operand.Id == Place)
          return false;
      if ((Each.Target.Kind == EOperand::Place ||
           Each.Target.Kind == EOperand::Address) &&
          Each.Target.Id == Place)
        return false;
    }
  return true;
}

bool CVerification::partUnchanged(unsigned Place,
                                  const CInstruction *Initializer,
                                  const CInstruction *Via) {
  // Whether \p Of is the object or a part of it.
  auto Within = [&](unsigned Of) {
    for (int At = static_cast<int>(Of); At >= 0; At = Solver.parentOf(At))
      if (static_cast<unsigned>(At) == Place)
        return true;
    return false;
  };
  auto Names = [&](const COperand &Operand) {
    llvm::SmallVector<unsigned, 2> Places;
    llvm::DenseSet<unsigned> FormSeen;
    formPlaces(Operand, Places, FormSeen);
    return llvm::any_of(Places, Within);
  };
  // A parameter that can't change what it is given: a reference or pointer
  // to const.
  auto Reads = [](QualType Type) {
    return (Type->isReferenceType() || Type->isPointerType()) &&
           Type->getPointeeType().isConstQualified();
  };
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Each : Block.Instructions) {
      if (&Each == Initializer || &Each == Via)
        continue;
      switch (Each.Op) {
      case EOp::Load:
      case EOp::Ret:
      case EOp::Decl:
      case EOp::Ends:
      case EOp::Unwound:
      case EOp::Param:
      case EOp::Point:
      case EOp::Field:
      case EOp::Base:
      case EOp::Element:
      case EOp::Deref:
      case EOp::Addr:
      case EOp::Compute:
      case EOp::Move:
        break;
      case EOp::Store:
        // Into it, or its address kept anywhere.
        if (Names(Each.Target) ||
            llvm::any_of(Each.Operands, [&](const COperand &Operand) {
              return Operand.Kind == EOperand::Address && Names(Operand);
            }))
          return false;
        break;
      case EOp::Construct:
        if (Names(Each.Target))
          return false;
        break;
      case EOp::Call: {
        if (movedArgument({EOperand::Register, Each.Result}) && Each.Result)
          break;
        const auto *Callee = dyn_cast_or_null<FunctionDecl>(Each.Declaration);
        const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
        const unsigned Offset =
            Method && Method->isImplicitObjectMemberFunction() ? 1 : 0;
        for (unsigned i = 0; i < Each.Operands.size(); ++i) {
          if (!Names(Each.Operands[i]))
            continue;
          if (!Callee || callNotNamed(static_cast<ECall>(Each.Kind)))
            return false;
          if (Offset && i == 0) {
            if (!Method->isConst())
              return false;
            continue;
          }
          if (i - Offset >= Callee->getNumParams() ||
              !Reads(Callee->getParamDecl(i - Offset)->getType()))
            return false;
        }
        if (Names(Each.Target))
          return false;
        break;
      }
      case EOp::Pointer:
        if (static_cast<EPointer>(Each.Kind) == EPointer::Unconst &&
            Names(Each.Operands.empty() ? Each.Target : Each.Operands[0]))
          return false;
        break;
      default:
        // A closure, unknown code, a suspension, anything else given it.
        if (Names(Each.Target) ||
            llvm::any_of(Each.Operands,
                         [&](const COperand &Operand) { return Names(Operand); }))
          return false;
        break;
      }
    }
  // A construction given it (a copy's source) reads it through a reference
  // to const; one by non-const reference (a move) changes it.
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Each : Block.Instructions) {
      if (Each.Op != EOp::Construct || &Each == Initializer || &Each == Via)
        continue;
      const auto *Constructor =
          dyn_cast_or_null<CXXConstructorDecl>(Each.Declaration);
      for (unsigned i = 0; i < Each.Operands.size(); ++i)
        if (Names(Each.Operands[i]) &&
            (!Constructor || i >= Constructor->getNumParams() ||
             !Reads(Constructor->getParamDecl(i)->getType())))
          return false;
    }
  return true;
}

// `DMibNotGivenBack` (CONTRACTS.md §2.3 "Usability on real actors", SOLVER.md
// §9g).

/// Whether a value of \p Type can carry what designates an object: a pointer,
/// a reference, a handle, an integer of pointer width (refersUntyped), or a
/// class that can refer (§3.4).
static bool ownMayCarry(QualType Type, ASTContext &Context,
                        CTypeSummary *Types) {
  if (Type.isNull())
    return true;
  return refersUntyped(Type, Context, Types) ||
         (Types && Type.getCanonicalType()->isRecordType() &&
          Types->canRefer(Type));
}

/// The root place of \p Place.
static unsigned rootPlaceOf(const CFlowSolver &Solver, unsigned Place) {
  for (int Parent = Solver.parentOf(Place); Parent >= 0;
       Parent = Solver.parentOf(Place))
    Place = static_cast<unsigned>(Parent);
  return Place;
}

bool CVerification::ownPlace(unsigned Place, CProofs &Seen) {
  const int Parent = Solver.parentOf(Place);
  if (Parent < 0) {
    // What p refers to, or p's own object when it is by value (the copy the
    // caller made of the argument is the argument here).
    const CPlace &Root = Solver.place(Place);
    return !((Root.Root == ERoot::ParamReferent ||
              Root.Root == ERoot::Local) &&
             rootDeclaration(Root) == NotGivenBackOf);
  }
  // Through a pointer (or somewhere the path limit made unknown): what the
  // place holds must be own too.
  const CStep &Last = Solver.place(Place).Path.back();
  if (Last.Kind == EStep::Deref || Last.Kind == EStep::Any)
    return ownPlace(static_cast<unsigned>(Parent), Seen) &&
           ownContent(static_cast<unsigned>(Parent), Seen);
  return ownPlace(static_cast<unsigned>(Parent), Seen);
}

unsigned CVerification::ownObjectOf(unsigned Place) const {
  const unsigned Root = rootPlaceOf(Solver, Place);
  const CPlace &Made = Solver.place(Root);
  // A frame object whose address is never taken (the pass's EXACT: no value
  // designates it, CONTRACTS.md §1.C.2) is written only by name.
  if ((Made.Root == ERoot::Local || Made.Root == ERoot::Temporary) &&
      Solver.isExact(Root))
    return Root;
  // The result's object is what each return gives: judged there.
  if (Made.Root == ERoot::ReturnSlot)
    return Root;
  return MemoryObject;
}

bool CVerification::ownContent(unsigned Place, CProofs &Seen) {
  // What can't designate anything (a number that isn't of pointer width, a
  // truth value, a class that can't refer) gives nothing back.
  if (!ownMayCarry(Solver.placeType(Place), Context, Types))
    return true;
  return ownPlace(Place, Seen) && ownObject(ownObjectOf(Place));
}

bool CVerification::ownLoaded(const COperand &Designated, CProofs &Seen) {
  // A recognised move or forward designates what its argument designates.
  if (const COperand *Moved = movedArgument(Designated))
    return ownLoaded(*Moved, Seen);
  switch (Designated.Kind) {
  case EOperand::Place:
  case EOperand::Address:
  case EOperand::Object:
    return ownContent(Designated.Id, Seen);
  case EOperand::Register:
    break;
  case EOperand::None:
  case EOperand::Null:
  case EOperand::Function:
  case EOperand::Number:
  case EOperand::Unknown:
    return false;
  }
  // What can't designate anything gives nothing back: of a member, by its
  // declared type (of anything else the type isn't told here).
  if (const auto It = Definitions.find(Designated.Id);
      It != Definitions.end() && It->second.size() == 1) {
    const CInstruction &Made =
        IR.Blocks[It->second[0].first].Instructions[It->second[0].second];
    if (const auto *Field = dyn_cast_or_null<FieldDecl>(Made.Declaration);
        Made.Op == EOp::Field && Field &&
        !ownMayCarry(Field->getType(), Context, Types))
      return true;
  }
  // Through an address that is own: the places its form names, and memory
  // (what a loaded pointer designates is memory: no value designates an
  // EXACT cell).
  if (!ownProven(Designated, Seen))
    return false;
  llvm::SmallVector<unsigned, 2> Places;
  llvm::DenseSet<unsigned> FormSeen;
  formPlaces(Designated, Places, FormSeen);
  for (const unsigned Place : Places)
    if (!ownContent(Place, Seen))
      return false;
  return ownObject(MemoryObject);
}

bool CVerification::ownProven(const COperand &Operand, CProofs &Seen) {
  switch (Operand.Kind) {
  case EOperand::Null:
  case EOperand::Number:
  case EOperand::Function:
    return true;
  case EOperand::Place:
  case EOperand::Address:
    return ownPlace(Operand.Id, Seen);
  // An object by value: what it holds.
  case EOperand::Object:
    return ownContent(Operand.Id, Seen);
  case EOperand::None:
  case EOperand::Unknown:
    return false;
  case EOperand::Register:
    break;
  }
  if (const auto Asked = Seen.find(Operand.Id); Asked != Seen.end())
    return Asked->second;
  Seen[Operand.Id] = false;
  const auto It = Definitions.find(Operand.Id);
  if (It == Definitions.end())
    return false;
  // Every definition (every arm of a conditional, reached or not).
  for (const auto &[Block, Index] : It->second) {
    const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
    bool bOwn = false;
    switch (Made.Op) {
    case EOp::Load:
      bOwn = ownLoaded(Made.Target, Seen);
      break;
    case EOp::Field:
    case EOp::Base:
    case EOp::Element:
    case EOp::Deref:
    case EOp::Addr:
      bOwn = ownProven(Made.Target, Seen);
      break;
    // A pointer stepped by a number: what it points into.
    case EOp::PtrAdd:
      bOwn = !Made.Operands.empty() && ownProven(Made.Operands[0], Seen);
      break;
    // A conditional's arms, a lambda's result where it is called in place.
    case EOp::Move:
      bOwn = llvm::all_of(Made.Operands, [&](const COperand &Arm) {
        return (Arm.Kind == EOperand::Register &&
                !Definitions.contains(Arm.Id)) ||
               ownProven(Arm, Seen);
      });
      break;
    // Every conversion keeps what it is made from: other bytes, an integer
    // and back.
    case EOp::Pointer:
      bOwn = ownProven(Made.Operands.empty() ? Made.Target : Made.Operands[0],
                       Seen);
      break;
    case EOp::Compute:
      bOwn = llvm::all_of(Made.Operands, [&](const COperand &Each) {
        return ownProven(Each, Seen);
      });
      break;
    case EOp::Call:
    case EOp::Construct:
      bOwn = ownCall(Made, Seen);
      break;
    // A default argument is written where its parameter is, with no
    // parameter of the function in it.
    case EOp::Default:
      bOwn = true;
      break;
    case EOp::Store:
    case EOp::MkClosure:
    case EOp::Suspend:
    case EOp::Ret:
    case EOp::Coret:
    case EOp::RampRet:
    case EOp::Throw:
    case EOp::InitDone:
    case EOp::Decl:
    case EOp::Ends:
    case EOp::Unwound:
    case EOp::EndLife:
    case EOp::Param:
    case EOp::CatchParam:
    case EOp::FormFn:
    case EOp::Point:
    case EOp::Unknown:
      break;
    }
    if (!bOwn)
      return false;
  }
  Seen[Operand.Id] = true;
  return true;
}

/// Of the call or construction \p Made, the parameter operand \p iOperand is
/// bound to (null: none, the object, an indirect call's).
static const ParmVarDecl *ownParameterOf(const CInstruction &Made,
                                         unsigned iOperand) {
  const auto *Callee = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
  if (!Callee ||
      (Made.Op == EOp::Call && callNotNamed(static_cast<ECall>(Made.Kind))))
    return nullptr;
  const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
  const unsigned Offset = Made.Op == EOp::Call && Method &&
                                  Method->isImplicitObjectMemberFunction()
                              ? 1
                              : 0;
  if (iOperand < Offset || iOperand - Offset >= Callee->getNumParams())
    return nullptr;
  return Callee->getParamDecl(iOperand - Offset);
}

bool CVerification::ownCall(const CInstruction &Made, CProofs &Seen) {
  // A recognised move or forward gives its argument.
  if (Made.Op == EOp::Call && Made.Result)
    if (const COperand *Moved = movedArgument({EOperand::Register, Made.Result}))
      return ownProven(*Moved, Seen);
  // A result that can't designate anything gives nothing back.
  const auto *Callee = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
  QualType Result;
  if (const auto *Constructor = dyn_cast_or_null<CXXConstructorDecl>(Callee))
    Result = Context.getCanonicalTagType(Constructor->getParent());
  else if (Callee && !(Made.Op == EOp::Call &&
                       callNotNamed(static_cast<ECall>(Made.Kind))))
    Result = Callee->getReturnType();
  if (!Result.isNull() && !ownMayCarry(Result, Context, Types))
    return true;
  // What the callee reads where it isn't given it (a global, the object's
  // memory) is memory too.
  return ownArguments(Made, Seen) && ownObject(MemoryObject);
}

bool CVerification::ownArguments(const CInstruction &Made, CProofs &Seen) {
  // Each argument and the object own, or bound to a parameter declared
  // DMibNotGivenBack (the callee's word, verified in its own body). Of
  // what isn't a constant, what the callee can read through it too: the
  // places its form names, and memory (a view of what a pointer points to,
  // of an object that holds one).
  auto Own = [&](const COperand &Given) {
    switch (Given.Kind) {
    case EOperand::Null:
    case EOperand::Number:
    case EOperand::Function:
      return true;
    case EOperand::Place:
    case EOperand::Address:
    case EOperand::Object:
    case EOperand::Register:
      break;
    case EOperand::None:
    case EOperand::Unknown:
      return false;
    }
    if (!ownProven(Given, Seen))
      return false;
    llvm::SmallVector<unsigned, 2> Places;
    llvm::DenseSet<unsigned> FormSeen;
    formPlaces(Given, Places, FormSeen);
    for (const unsigned Place : Places)
      if (!ownContent(Place, Seen))
        return false;
    return ownObject(MemoryObject);
  };
  for (unsigned i = 0; i < Made.Operands.size(); ++i) {
    if (Own(Made.Operands[i]))
      continue;
    const ParmVarDecl *Parameter = ownParameterOf(Made, i);
    if (Parameter &&
        notGivenBackParameter(cast<FunctionDecl>(Parameter->getDeclContext()),
                              Parameter->getFunctionScopeIndex()))
      continue;
    return false;
  }
  return true;
}

/// Whether the call or construction \p Made is given a view through which
/// it can write what can designate something: the object of a member
/// function that isn't const, a pointer or reference to non-const (a
/// forwarding reference bound to an lvalue included), a parameter declared
/// `DMibKeepsArgument` (the contract's escape), C variadic arguments,
/// or any argument of an indirect call or of a callee unknown; never a
/// builtin that gives its argument back (builtinGivesItsArgument).
static bool ownWritable(const CInstruction &Made, ASTContext &Context,
                        CTypeSummary *Types) {
  const auto *Callee = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
  if (!Callee ||
      (Made.Op == EOp::Call && callNotNamed(static_cast<ECall>(Made.Kind))))
    return !Made.Operands.empty();
  // A builtin that gives its argument back writes nothing, as a recognised
  // move or forward doesn't.
  if (builtinGivesItsArgument(Callee))
    return false;
  const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
  const bool bObject = Made.Op == EOp::Call && Method &&
                       Method->isImplicitObjectMemberFunction();
  if (bObject && !Method->isConst() && !Made.Operands.empty())
    return true;
  for (unsigned i = bObject ? 1 : 0; i < Made.Operands.size(); ++i) {
    const ParmVarDecl *Parameter = ownParameterOf(Made, i);
    if (!Parameter)
      return true;
    // Declared to keep it (DMibKeepsArgument): stored where it can be read
    // after the call, through a view to const too.
    if (keepsArgument(cast<FunctionDecl>(Parameter->getDeclContext()),
                      Parameter->getFunctionScopeIndex()))
      return true;
    // Raw bytes (`void`, a character type, `std::byte`) hold any
    // representation.
    const QualType Type = Parameter->getType();
    const QualType Pointee = Type->getPointeeType();
    if ((Type->isPointerType() || Type->isReferenceType()) &&
        !Pointee.isConstQualified() &&
        (Pointee->isVoidType() || Pointee->isAnyCharacterType() ||
         Pointee->isStdByteType() || ownMayCarry(Pointee, Context, Types)))
      return true;
  }
  return false;
}

bool CVerification::ownObject(unsigned Root) {
  if (!OwnWrites) {
    // Each write of the root, by the object it writes (the same for every
    // parameter).
    OwnWrites.emplace();
    auto Into = [&](const COperand &Target, COwnWrite Write) {
      llvm::SmallVector<unsigned, 2> Places;
      llvm::DenseSet<unsigned> FormSeen;
      formPlaces(Target, Places, FormSeen);
      llvm::SmallVector<unsigned, 2> Objects;
      for (const unsigned Place : Places)
        Objects.push_back(ownObjectOf(Place));
      // Through a register: memory too (a loaded pointer's form names no
      // place).
      if (Target.Kind == EOperand::Register || Places.empty())
        Objects.push_back(MemoryObject);
      llvm::sort(Objects);
      Objects.erase(std::unique(Objects.begin(), Objects.end()), Objects.end());
      for (const unsigned Object : Objects)
        (*OwnWrites)[Object].push_back(Write);
    };
    for (const CBlock &Block : IR.Blocks)
      for (const CInstruction &Each : Block.Instructions)
        switch (Each.Op) {
        case EOp::Store:
          if (!Each.Operands.empty())
            Into(Each.Target, {&Each, &Each.Operands[0]});
          break;
        case EOp::Construct:
        case EOp::Call:
          // What it makes; what it may write through a view it is given (an
          // out parameter, the object): memory.
          if (Each.Target.Kind != EOperand::None)
            Into(Each.Target, {&Each, nullptr});
          // A recognised move or forward gives its argument and writes
          // nothing.
          if (ownWritable(Each, Context, Types) &&
              !(Each.Op == EOp::Call && Each.Result &&
                movedArgument({EOperand::Register, Each.Result})))
            (*OwnWrites)[MemoryObject].push_back({&Each, nullptr, true});
          break;
        case EOp::CatchParam:
          Into(Each.Target, {&Each, nullptr});
          break;
        // The exception object, and what unknown code is given: memory.
        case EOp::Throw:
        case EOp::Unknown:
          for (const COperand &Operand : Each.Operands)
            (*OwnWrites)[MemoryObject].push_back({&Each, &Operand});
          break;
        default:
          break;
        }
  }
  // Memory: each write into it of what isn't own is reported where it is
  // made (kept).
  if (Root == MemoryObject)
    return true;
  auto Holds = [&](const llvm::DenseSet<unsigned> &Set) {
    return !OwnWrites->count(Root) || Set.contains(Root);
  };
  if (AssumedOwn)
    return Holds(*AssumedOwn);
  if (!OwnObjects) {
    // The greatest set: every object written assumed own, those with a write
    // not own under the assumption dropped, until nothing changes.
    llvm::DenseSet<unsigned> Assumed;
    for (const auto &[Object, Writes] : *OwnWrites)
      if (Object != MemoryObject)
        Assumed.insert(Object);
    for (bool bChanged = true; bChanged;) {
      bChanged = false;
      AssumedOwn = &Assumed;
      llvm::SmallVector<unsigned, 4> Dropped;
      for (const unsigned Object : Assumed)
        for (const COwnWrite &Write : OwnWrites->lookup(Object)) {
          unsigned iOperand;
          if (!ownWrite(Write, iOperand)) {
            Dropped.push_back(Object);
            break;
          }
        }
      AssumedOwn = nullptr;
      for (const unsigned Each : Dropped)
        bChanged |= Assumed.erase(Each);
    }
    OwnObjects = std::move(Assumed);
  }
  return Holds(*OwnObjects);
}

bool CVerification::ownWrite(const COwnWrite &Write, unsigned &iOperand) {
  const CInstruction &Made = *Write.Made;
  iOperand = ~0u;
  CProofs Seen;
  // A catch parameter: the exception, memory.
  if (Made.Op == EOp::CatchParam)
    return true;
  if (Write.Value) {
    iOperand = static_cast<unsigned>(Write.Value - Made.Operands.data());
    // A value of a type that can't carry a designation (a number not of
    // pointer width, a truth value, a class that can't refer) gives nothing
    // back.
    if (Made.Op == EOp::Store) {
      QualType Stored = Made.Type;
      if (Stored.isNull() && (Made.Target.Kind == EOperand::Place ||
                              Made.Target.Kind == EOperand::Address))
        Stored = Solver.placeType(Made.Target.Id);
      if (!Stored.isNull() && !ownMayCarry(Stored, Context, Types))
        return true;
    }
    return ownProven(*Write.Value, Seen);
  }
  // A view written by a call: every argument own or declared so, whatever
  // the result is; what a call or construction makes: its result.
  if (Write.bThrough ? ownArguments(Made, Seen) : ownCall(Made, Seen))
    return true;
  // Where reported: the first argument that is neither.
  for (unsigned i = 0; i < Made.Operands.size(); ++i) {
    CProofs Each;
    const ParmVarDecl *Parameter = ownParameterOf(Made, i);
    if (!ownProven(Made.Operands[i], Each) &&
        !(Parameter &&
          notGivenBackParameter(
              cast<FunctionDecl>(Parameter->getDeclContext()),
              Parameter->getFunctionScopeIndex()))) {
      iOperand = i;
      break;
    }
  }
  return false;
}

llvm::SmallVector<const ParmVarDecl *, 1>
CVerification::notGivenBackParameters() const {
  llvm::SmallVector<const ParmVarDecl *, 1> Out;
  const auto *Function = dyn_cast_or_null<FunctionDecl>(IR.Owner);
  if (!Function || IR.Kind != ERootKind::Function)
    return Out;
  for (const ParmVarDecl *Parameter : Function->parameters())
    if (notGivenBackParameter(Function, Parameter->getFunctionScopeIndex()))
      Out.push_back(Parameter);
  return Out;
}

void CVerification::ownOf(const ParmVarDecl *Parameter) {
  if (NotGivenBackOf != Parameter) {
    NotGivenBackOf = Parameter;
    OwnObjects.reset();
  }
}

void CVerification::kept(const CInstruction &Instruction) {
  if (!hasRow(Rows, EAnnotation::NotGivenBack, ECell::Sink, ESite::Kept))
    return;
  for (const ParmVarDecl *Parameter : notGivenBackParameters()) {
    ownOf(Parameter);
    ownObject(MemoryObject);
    if (!KeptWrites) {
      KeptWrites.emplace();
      for (const COwnWrite &Write : OwnWrites->lookup(MemoryObject))
        (*KeptWrites)[Write.Made].push_back(Write);
    }
    // Each write into memory of what isn't own, where it is made.
    for (const COwnWrite &Write : KeptWrites->lookup(&Instruction)) {
      unsigned iOperand;
      if (!ownWrite(Write, iOperand))
        report(CRowFinding::EKind::Unfollowed, Instruction, iOperand,
               Parameter, EAnnotation::NotGivenBack);
    }
  }
}

// `DMibKeepsGivenFunction` (CONTRACTS.md §2.6, SOLVER.md §9h).

std::optional<CVerification::EKept>
CVerification::keptOperand(const CKeptState &State, const COperand &Operand,
                           bool &bPart) const {
  bPart = false;
  switch (Operand.Kind) {
  case EOperand::Register:
    if (const auto It = State.Registers.find(Operand.Id);
        It != State.Registers.end())
      return It->second;
    return std::nullopt;
  case EOperand::Place:
  case EOperand::Address:
  case EOperand::Object: {
    if (Operand.Id >= IR.Places.size())
      return std::nullopt;
    const CPlace &Named = IR.Places[Operand.Id];
    for (const unsigned Kept : State.Places) {
      const CPlace &Holder = IR.Places[Kept];
      if (Holder.Root != Named.Root || Holder.anchorKey() != Named.anchorKey() ||
          Holder.Context != Named.Context ||
          Named.Path.size() < Holder.Path.size() ||
          !std::equal(Holder.Path.begin(), Holder.Path.end(),
                      Named.Path.begin()))
        continue;
      // Past the holder only bases (a derived-to-base conversion) keep the
      // whole callable; any other step names a part of it.
      for (size_t i = Holder.Path.size(); i < Named.Path.size(); ++i)
        bPart = bPart || Named.Path[i].Kind != EStep::Base;
      return Operand.Kind == EOperand::Address  ? EKept::Address
             : Operand.Kind == EOperand::Object ? EKept::Value
                                                : EKept::Places;
    }
    return std::nullopt;
  }
  case EOperand::None:
  case EOperand::Null:
  case EOperand::Function:
  case EOperand::Number:
  case EOperand::Unknown:
    return std::nullopt;
  }
  return std::nullopt;
}

/// Whether \p Op names a place without using its value: what makes, ends or
/// marks it.
static bool keptIgnored(EOp Op) {
  switch (Op) {
  case EOp::Param:
  case EOp::Decl:
  case EOp::Ends:
  case EOp::Unwound:
  case EOp::EndLife:
  case EOp::Point:
  case EOp::InitDone:
  case EOp::Default:
  case EOp::CatchParam:
  case EOp::FormFn:
  // A closure's captures are its constructions and bindings, judged each.
  case EOp::MkClosure:
    return true;
  case EOp::Field:
  case EOp::Base:
  case EOp::Element:
  case EOp::Deref:
  case EOp::Addr:
  case EOp::Load:
  case EOp::Store:
  case EOp::Call:
  case EOp::Construct:
  case EOp::Pointer:
  case EOp::PtrAdd:
  case EOp::Compute:
  case EOp::Move:
  case EOp::Suspend:
  case EOp::Ret:
  case EOp::Coret:
  case EOp::RampRet:
  case EOp::Throw:
  case EOp::Unknown:
    return false;
  }
  return false;
}

bool CVerification::keptAwaited(const CInstruction &Made,
                                bool bCoroutine) const {
  return bCoroutine && !Made.AwaitedOperandType.isNull() && Credits &&
         Credits->Keeps &&
         matchesTypeName(Made.AwaitedOperandType, Credits->Keeps->FutureTypes,
                         Context);
}

bool CVerification::keptVouched(const CKeptState &State,
                                const CInstruction &Made, unsigned k,
                                EKept How) {
  const llvm::ArrayRef<llvm::StringRef> Safe =
      Credits && Credits->Keeps ? Credits->Keeps->SafeCallees
                                : llvm::ArrayRef<llvm::StringRef>();
  const llvm::ArrayRef<llvm::StringRef> Shared =
      Credits && Credits->Keeps ? Credits->Keeps->SharedSafeCallees
                                : llvm::ArrayRef<llvm::StringRef>();
  const auto *Callee = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
  // Given to a function declared DMibDropsAnnotation (`fg_Unannotated`): the
  // user's explicit word (Assignment 91 item 2).
  if (Made.Op == EOp::Call && dropsAnnotation(Callee))
    return true;
  // An address given where no reference is bound: the address taken, never
  // the callable given on.
  auto AddressTaken = [&](const ParmVarDecl *Parameter) {
    return How == EKept::Address && !Parameter->getType()->isReferenceType();
  };
  // C1 (b), (c): a constructor, by its class's name, else by its declaration.
  if (Made.Op == EOp::Construct) {
    const auto *Constructor = dyn_cast_or_null<CXXConstructorDecl>(Callee);
    if (!Constructor || k >= Constructor->getNumParams() ||
        AddressTaken(Constructor->getParamDecl(k)))
      return false;
    const llvm::StringRef Name = Constructor->getParent()->getIdentifier()
                                     ? Constructor->getParent()->getName()
                                     : llvm::StringRef();
    if (judgedByName(Name, Shared))
      return llvm::is_contained(Safe, Name);
    return keeperVouches(Constructor, k, State.bKeeper, /*ClassForm=*/true);
  }
  // C1 (e): an actor call the binder models, by its target's own declaration
  // only, when the bound call isn't kept by reference beyond its full
  // expression (or copies its arguments); the listed f_DispatchWithReturn
  // for the function it runs.
  if (const std::optional<CBoundCall> Bound = boundCallOf(Made)) {
    if (k < Bound->FirstOperand)
      return false;
    llvm::DenseSet<unsigned> Seen;
    if (!Bound->bCopies && kept(Made.Target, Seen))
      return false;
    const auto *Method = dyn_cast<CXXMethodDecl>(Bound->Target);
    if (Method && Method->getIdentifier() &&
        Method->getName() == "f_DispatchWithReturn" &&
        Method->getParent()->getIdentifier() &&
        Method->getParent()->getName() == "CActor")
      return llvm::is_contained(Safe, "f_DispatchWithReturn") &&
             k == Bound->FirstOperand;
    const unsigned Skip =
        Method && Method->isExplicitObjectMemberFunction() ? 1 : 0;
    return keeperVouches(Bound->Target, k - Bound->FirstOperand + Skip,
                         State.bKeeper, /*ClassForm=*/false);
  }
  // An actor call the binder can't bind vouches for nothing (round 358).
  const llvm::StringRef Name = Made.JudgedName;
  const llvm::StringRef Called = Callee && Callee->getIdentifier()
                                     ? Callee->getName()
                                     : llvm::StringRef();
  if ((Name == "TCActor" || Name == "TCWeakActor" ||
       Name == "TCDistributedActor") &&
      (!Callee || Callee->getOverloadedOperator() == OO_Call ||
       Called == "f_Bind" || Called == "f_BindByValue" || Called == "f_Call"))
    return false;
  if (!Callee || callNotNamed(static_cast<ECall>(Made.Kind)))
    return false;
  const ParmVarDecl *Parameter = ownParameterOf(Made, k);
  if (!Parameter || AddressTaken(Parameter))
    return false;
  const unsigned Index = Parameter->getFunctionScopeIndex();
  // C1 (b): an assignment only by its declaration or its class's.
  if (Callee->getOverloadedOperator() == OO_Equal)
    return keeperVouches(Callee, Index, State.bKeeper, /*ClassForm=*/true);
  // Never the object operand (round 340).
  if (keeperObjectOperand(Callee, Parameter))
    return false;
  // C1 (c), (d): a name judged by its name, listed and in the position the
  // name rule credits; C1 (a), (b), (d) else by the declaration.
  if (judgedByName(Name, Shared))
    return llvm::is_contained(Safe, Name) && k < 32 &&
           ((Made.NameCredits >> k) & 1);
  return keeperVouches(Callee, Index, State.bKeeper, /*ClassForm=*/true);
}

CVerification::EKeptUse CVerification::keptUse(CKeptState &State,
                                                const CInstruction &Made,
                                                unsigned Position, EKept How,
                                                bool bCoroutine) {
  if (keptIgnored(Made.Op))
    return EKeptUse::Ignore;
  if (State.bLetGo)
    return EKeptUse::LetGo;
  auto Gives = [&](unsigned Register, EKept As) {
    State.Registers.try_emplace(Register, As);
    return EKeptUse::Gives;
  };
  // The coroutine's copy of the parameter into its frame (a construction or,
  // of a scalar, a store) is the language's.
  if (Position == TargetOperand &&
      (Made.Op == EOp::Construct || Made.Op == EOp::Store) &&
      Made.Context < IR.Contexts.size() &&
      IR.Contexts[Made.Context].Kind == EContext::CoroutinePart)
    return EKeptUse::Ignore;
  switch (Made.Op) {
  // Its value (a callable held by value: a pointer), an address bound to a
  // reference, a derived-to-base step.
  case EOp::Load:
    return Position == TargetOperand && Made.Result
               ? Gives(Made.Result, EKept::Value)
               : EKeptUse::LetGo;
  case EOp::Addr:
    return Position == TargetOperand && Made.Result
               ? Gives(Made.Result, EKept::Address)
               : EKeptUse::LetGo;
  case EOp::Base:
    return Position == TargetOperand && Made.Result ? Gives(Made.Result, How)
                                                    : EKeptUse::LetGo;
  // Of DMibRunsGivenFunctionInPlace, what the address a reference init
  // capture holds designates (`[&r = _f] { r(1); }()`): the callable.
  case EOp::Deref:
    return Position == TargetOperand && Made.Result && How == EKept::Address &&
                   State.Rule == EAnnotation::RunsGivenFunctionInPlace
               ? Gives(Made.Result, EKept::Places)
               : EKeptUse::LetGo;
  case EOp::Construct: {
    // A looked-through copy makes what it constructs; any other
    // construction into it changes it.
    if (Position == TargetOperand)
      return Made.Target.Kind == EOperand::Place &&
                     State.Copies.contains(Made.Target.Id)
                 ? EKeptUse::Ignore
                 : EKeptUse::LetGo;
    if (Position >= Made.Operands.size())
      return EKeptUse::LetGo;
    // A copy or move looked through (copies of keepers): given nothing
    // beyond it but default arguments, into a temporary of the full
    // expression, or into the by-copy capture of the parameter itself of a
    // closure called in place (judged by its uses in the closure's body);
    // into anything else, let go there.
    const auto *Constructor =
        dyn_cast_or_null<CXXConstructorDecl>(Made.Declaration);
    if (Position == 0 && Constructor &&
        llvm::all_of(llvm::drop_begin(Made.Operands),
                     [&](const COperand &Other) {
                       return (Other.Kind == EOperand::Register &&
                               Defaults.contains(Other.Id)) ||
                              ((Other.Kind == EOperand::Object ||
                                Other.Kind == EOperand::Place) &&
                               KeptDefaultObjects.contains(Other.Id));
                     }) &&
        keeperCopyLookedThrough(Constructor, Made.Operands.size(),
                                State.bKeeper)) {
      return keptCopy(State, Made);
    }
    if (State.Rule == EAnnotation::RunsGivenFunctionInPlace)
      return keptInPlaceGiven(Made, Position, How) ? EKeptUse::Consumed
                                                   : EKeptUse::LetGo;
    return keptVouched(State, Made, Position, How) ? EKeptUse::Consumed
                                                    : EKeptUse::LetGo;
  }
  // A callable held by value as a scalar (a pointer to a function) is copied
  // by a store, looked through as a construction is; a store of it anywhere
  // else, or into it, lets it go.
  case EOp::Store:
    if (Position == 0 && How == EKept::Value &&
        static_cast<EStore>(Made.Kind) == EStore::Init)
      return keptCopy(State, Made);
    // Of DMibRunsGivenFunctionInPlace, a by-reference capture (of any
    // variable: the parameter, a parameter of a lambda called in place bound
    // to it, a copy of it) of a closure written at an argument bound to a
    // parameter declared so (inPlaceClosure): consumed here, recorded for the
    // closure's own root, which follows the capture as the parameter
    // (CCaptureCredits::InPlaceCallableOf, keptUses); a reference init capture
    // of a closure called in place (`[&r = _f]`): what each load of that
    // member gives is its address (the member can't be re-bound).
    if (Position == 0 && How == EKept::Address &&
        State.Rule == EAnnotation::RunsGivenFunctionInPlace &&
        static_cast<EStore>(Made.Kind) == EStore::Bind &&
        Made.Target.Kind == EOperand::Place &&
        Made.Target.Id < IR.Places.size()) {
      const CPlace &Into = IR.Places[Made.Target.Id];
      const auto *Field =
          Into.Path.size() == 1 && Into.Path[0].Kind == EStep::Field
              ? dyn_cast_or_null<FieldDecl>(Into.Path[0].Declaration)
              : nullptr;
      const auto *Closure =
          Field ? dyn_cast<CXXRecordDecl>(Field->getParent()) : nullptr;
      bool bByReference = false;
      if (Closure && Closure->isLambda()) {
        llvm::DenseMap<const ValueDecl *, FieldDecl *> Captures;
        FieldDecl *ThisCapture = nullptr;
        Closure->getCaptureFields(Captures, ThisCapture);
        for (const LambdaCapture &Capture : Closure->captures())
          bByReference = bByReference ||
                         (Capture.capturesVariable() &&
                          Capture.getCaptureKind() == LCK_ByRef &&
                          Captures.lookup(Capture.getCapturedVar()) == Field);
      }
      if (Into.Root == ERoot::Temporary && Field && bByReference && Credits &&
          !Credits->InPlaceClosuresFollowed.contains(Closure) &&
          Solver.parentOf(Made.Target.Id) >= 0 &&
          inPlaceClosure(
              static_cast<unsigned>(Solver.parentOf(Made.Target.Id)))) {
        llvm::SmallVector<const Decl *, 1> &Recorded =
            Credits->InPlaceCallableOf[Field];
        if (!llvm::is_contained(Recorded, State.Parameter))
          Recorded.push_back(State.Parameter);
        return EKeptUse::Consumed;
      }
      if (Into.Root == ERoot::Temporary && Field &&
          Field->getType()->isReferenceType() && Closure &&
          Closure->isLambda() &&
          KeptInPlace.contains({Into.anchorKey(), Into.Context})) {
        for (const CBlock &Block : IR.Blocks)
          for (const CInstruction &Each : Block.Instructions)
            if (Each.Op == EOp::Load && Each.Result &&
                Each.Target.Kind == EOperand::Place &&
                Each.Target.Id == Made.Target.Id)
              Gives(Each.Result, EKept::Address);
        return EKeptUse::Gives;
      }
    }
    if (Position == TargetOperand && Made.Target.Kind == EOperand::Place &&
        State.Copies.contains(Made.Target.Id))
      return EKeptUse::Ignore;
    return EKeptUse::LetGo;
  case EOp::Call: {
    if (Position == TargetOperand)
      return EKeptUse::LetGo;
    // C2: called through a pointer or reference to a function.
    if (Position == CalleeOperand)
      return State.Rule == EAnnotation::RunsGivenFunctionInPlace ||
                     keptAwaited(Made, bCoroutine)
                 ? EKeptUse::Consumed
                 : EKeptUse::LetGo;
    if (Position >= Made.Operands.size())
      return EKeptUse::LetGo;
    // A recognised move or forward gives it.
    if (Made.Result)
      if (const COperand *Moved =
              movedArgument({EOperand::Register, Made.Result});
          Moved == &Made.Operands[Position])
        return Gives(Made.Result, Made.Result < IR.RegisterPlaces.size() &&
                                          IR.RegisterPlaces[Made.Result]
                                      ? EKept::Places
                                      : EKept::Value);
    // C2: the object of its call operator (implicit or explicit).
    if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Made.Declaration);
        Position == 0 && Method && !Method->isStatic() &&
        Method->getOverloadedOperator() == OO_Call &&
        !callNotNamed(static_cast<ECall>(Made.Kind)))
      return State.Rule == EAnnotation::RunsGivenFunctionInPlace ||
                     keptAwaited(Made, bCoroutine)
                 ? EKeptUse::Consumed
                 : EKeptUse::LetGo;
    if (State.Rule == EAnnotation::RunsGivenFunctionInPlace)
      return keptInPlaceGiven(Made, Position, How) ? EKeptUse::Consumed
                                                   : EKeptUse::LetGo;
    return keptVouched(State, Made, Position, How) ? EKeptUse::Consumed
                                                    : EKeptUse::LetGo;
  }
  default:
    return EKeptUse::LetGo;
  }
}

CVerification::EKeptUse CVerification::keptCopy(CKeptState &State,
                                                 const CInstruction &Made) {
  if (Made.Target.Kind != EOperand::Place || Made.Target.Id >= IR.Places.size())
    return EKeptUse::LetGo;
  const CPlace &Into = IR.Places[Made.Target.Id];
  bool bInto = Into.Root == ERoot::Temporary && Into.Path.empty();
  if (Into.Root == ERoot::Temporary && Into.Path.size() == 1 &&
      Into.Path[0].Kind == EStep::Field &&
      KeptInPlace.contains({Into.anchorKey(), Into.Context}))
    if (const auto *Field =
            dyn_cast_or_null<FieldDecl>(Into.Path[0].Declaration);
        Field && !Field->getType()->isReferenceType())
      if (const auto *Closure = dyn_cast<CXXRecordDecl>(Field->getParent());
          Closure && Closure->isLambda()) {
        llvm::DenseMap<const ValueDecl *, FieldDecl *> Captures;
        FieldDecl *ThisCapture = nullptr;
        Closure->getCaptureFields(Captures, ThisCapture);
        // Of DMibRunsGivenFunctionInPlace any capture by copy, an init
        // capture too: the copy lives only as long as the closure, which
        // doesn't outlive the body (CONTRACTS.md §2.3, the in-place
        // definition, B-3).
        for (const auto &[Variable, Captured] : Captures)
          bInto = bInto ||
                  (Captured == Field &&
                   (declaredAs(Variable) == State.Parameter ||
                    State.Rule == EAnnotation::RunsGivenFunctionInPlace));
      }
  if (!bInto)
    return EKeptUse::LetGo;
  if (!llvm::is_contained(State.Places, Made.Target.Id))
    State.Places.push_back(Made.Target.Id);
  State.Copies.insert(Made.Target.Id);
  return EKeptUse::Gives;
}

bool CVerification::keptInPlaceGiven(const CInstruction &Made, unsigned k,
                                     EKept How) const {
  const auto *Callee = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
  // Given to a function declared DMibDropsAnnotation (`fg_Unannotated`): the
  // user's explicit word (Assignment 91 item 2).
  if (Made.Op == EOp::Call && dropsAnnotation(Callee))
    return true;
  if (!Callee || boundCallOf(Made) ||
      (Made.Op == EOp::Call &&
       callNotNamed(static_cast<ECall>(Made.Kind))))
    return false;
  const ParmVarDecl *Parameter =
      Made.Op == EOp::Construct
          ? (k < Callee->getNumParams() ? Callee->getParamDecl(k) : nullptr)
          : ownParameterOf(Made, k);
  // An address given where no reference is bound: the address taken.
  return Parameter &&
         !(How == EKept::Address && !Parameter->getType()->isReferenceType()) &&
         runsInPlaceParameter(cast<FunctionDecl>(Parameter->getDeclContext()),
                              Parameter->getFunctionScopeIndex());
}

void CVerification::keptUses() {
  KeptLetGo.emplace();
  const auto *Function = dyn_cast_or_null<FunctionDecl>(IR.Owner);
  if (!Function ||
      (IR.Kind != ERootKind::Function && IR.Kind != ERootKind::Lambda))
    return;
  // The parameters each rule follows the value of: kept, or run in place.
  llvm::SmallVector<std::pair<const ParmVarDecl *, EAnnotation>, 2> Followed;
  // In the root of a closure (a lambda that leaves) made in a function with
  // a parameter declared DMibRunsGivenFunctionInPlace, a by-reference capture
  // of that parameter (`Captured`): the closure is judged as called in place
  // where its making gives the capture to a parameter declared so
  // (inPlaceClosure, at the making: keptUse), so its own uses are followed
  // here, by the same rule (CONTRACTS.md §2.3 "Usability on real actors",
  // P3).
  const bool bClosure = IR.Kind == ERootKind::Lambda;
  // Of a closure's root, its by-reference captures a making gave the callable
  // of a parameter declared so (CCaptureCredits::InPlaceCallableOf), by that
  // parameter: the `Captured` place of each (what it refers to, as the
  // lowering names it: referredByCapture), and each load of its member (a
  // reference member: an init capture by reference, a capture of an init
  // capture), which gives the address.
  llvm::SmallVector<std::pair<const Decl *, unsigned>, 2> RecordedPlaces;
  llvm::SmallVector<std::pair<const Decl *, unsigned>, 2> RecordedLoads;
  const auto *Lambda = bClosure && isa<CXXMethodDecl>(Function)
                           ? cast<CXXMethodDecl>(Function)->getParent()
                           : nullptr;
  if (bClosure && Credits && Lambda && Lambda->isLambda() &&
      hasRow(Rows, EAnnotation::RunsGivenFunctionInPlace, ECell::Source,
             ESite::KeptParameter)) {
    Credits->InPlaceClosuresFollowed.insert(Lambda);
    llvm::DenseMap<const ValueDecl *, FieldDecl *> Captures;
    FieldDecl *ThisCapture = nullptr;
    Lambda->getCaptureFields(Captures, ThisCapture);
    for (const LambdaCapture &Capture : Lambda->captures()) {
      if (!Capture.capturesVariable() || Capture.getCaptureKind() != LCK_ByRef)
        continue;
      const FieldDecl *Field = Captures.lookup(Capture.getCapturedVar());
      const auto Recorded = Credits->InPlaceCallableOf.find(Field);
      if (!Field || Recorded == Credits->InPlaceCallableOf.end())
        continue;
      const ValueDecl *Referred =
          referredByCapture(Lambda, Capture.getCapturedVar());
      for (const Decl *Parameter : Recorded->second) {
        for (unsigned Id = 0; Id < IR.Places.size(); ++Id) {
          const CPlace &Each = IR.Places[Id];
          if (Each.Root == ERoot::Captured && Each.Path.empty() &&
              Each.anchorKey() == Referred)
            RecordedPlaces.push_back({Parameter, Id});
          if (Each.Root == ERoot::This && Each.Path.size() == 1 &&
              Each.Path[0].Kind == EStep::Field &&
              Each.Path[0].Declaration == Field)
            for (const CBlock &Block : IR.Blocks)
              for (const CInstruction &Load : Block.Instructions)
                if (Load.Op == EOp::Load && Load.Result &&
                    Load.Target.Kind == EOperand::Place && Load.Target.Id == Id)
                  RecordedLoads.push_back({Parameter, Load.Result});
        }
        const auto *Of = dyn_cast<ParmVarDecl>(Parameter);
        if (Of && !llvm::is_contained(
                      Followed,
                      std::make_pair(Of, EAnnotation::RunsGivenFunctionInPlace)))
          Followed.push_back({Of, EAnnotation::RunsGivenFunctionInPlace});
      }
    }
  }
  if (bClosure) {
    if (hasRow(Rows, EAnnotation::RunsGivenFunctionInPlace, ECell::Source,
               ESite::KeptParameter))
      for (const CPlace &Each : IR.Places)
        if (Each.Root == ERoot::Captured && Each.Path.empty())
          if (const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(
                  Each.anchorDecl()))
            if (const auto *Of =
                    dyn_cast<FunctionDecl>(Parameter->getDeclContext());
                Of && runsInPlaceParameter(
                          Of, Parameter->getFunctionScopeIndex()) &&
                !llvm::is_contained(
                    Followed,
                    std::make_pair(Parameter,
                                   EAnnotation::RunsGivenFunctionInPlace)))
              Followed.push_back(
                  {Parameter, EAnnotation::RunsGivenFunctionInPlace});
  } else {
    if (hasRow(Rows, EAnnotation::KeepsGivenFunction, ECell::Source,
               ESite::KeptParameter) &&
        carries(Function, EAnnotation::KeepsGivenFunction))
      for (const ParmVarDecl *Parameter : keptFunctionParameters(Function))
        Followed.push_back({Parameter, EAnnotation::KeepsGivenFunction});
    if (hasRow(Rows, EAnnotation::RunsGivenFunctionInPlace, ECell::Source,
               ESite::KeptParameter))
      for (const ParmVarDecl *Parameter : Function->parameters())
        if (runsInPlaceParameter(Function, Parameter->getFunctionScopeIndex()))
          Followed.push_back(
              {Parameter, EAnnotation::RunsGivenFunctionInPlace});
  }
  if (Followed.empty())
    return;
  const bool bCoroutine =
      llvm::any_of(IR.Contexts, [](const CContextInfo &Each) {
        return Each.Kind == EContext::CoroutinePart;
      });
  for (const CBlock &Made : IR.Blocks)
    for (const CInstruction &Each : Made.Instructions)
      if (Each.Op == EOp::MkClosure &&
          static_cast<EClosure>(Each.Kind) == EClosure::InPlace &&
          Each.Target.Kind == EOperand::Place &&
          Each.Target.Id < IR.Places.size())
        KeptInPlace.insert({IR.Places[Each.Target.Id].anchorKey(),
                            IR.Places[Each.Target.Id].Context});
      else if (Each.Op == EOp::Default &&
               (Each.Target.Kind == EOperand::Place ||
                Each.Target.Kind == EOperand::Object))
        KeptDefaultObjects.insert(Each.Target.Id);
  // Each operand, the target and the callee of \p Each, with its position.
  auto EachPosition = [](const CInstruction &Each,
                         llvm::function_ref<void(const COperand &, unsigned)>
                             Visit) {
    for (unsigned k = 0; k < Each.Operands.size(); ++k)
      Visit(Each.Operands[k], k);
    if (Each.Target)
      Visit(Each.Target, TargetOperand);
    if (Each.Callee)
      Visit(Each.Callee, CalleeOperand);
  };
  for (const auto &[Parameter, Rule] : Followed) {
    // (1) Of a coroutine, held by value: a reference can be gone when it
    // resumes, reported at the parameter (round 329). (A coroutine declared
    // to run it in place is a misuse.)
    if (bCoroutine && !bClosure && Parameter->getType()->isReferenceType()) {
      CRowFinding Finding;
      Finding.Kind = CRowFinding::EKind::Unfollowed;
      Finding.Annotation = EAnnotation::KeepsGivenFunction;
      Finding.Anchor = Parameter->getLocation();
      Finding.Declared = Parameter;
      Report(Finding);
      continue;
    }
    CKeptState State;
    State.Parameter = Parameter;
    State.Rule = Rule;
    State.bKeeper = keeperOriginOf(Parameter);
    // A closure that is a coroutine returns at its first suspension: what it
    // does with the capture after one is after the callee returned.
    State.bLetGo = bClosure && bCoroutine;
    // The parameter's own place; of a coroutine its copy in the frame, which
    // the body names; in a closure's root its by-reference capture.
    for (unsigned Id = 0; Id < IR.Places.size(); ++Id) {
      const CPlace &Each = IR.Places[Id];
      if (bClosure) {
        if ((Each.Root == ERoot::Captured && Each.Path.empty() &&
             Each.anchorKey() == Parameter) ||
            (Rule == EAnnotation::RunsGivenFunctionInPlace &&
             llvm::is_contained(RecordedPlaces,
                                std::make_pair(static_cast<const Decl *>(
                                                   Parameter),
                                               Id))))
          State.Places.push_back(Id);
        continue;
      }
      if (!Each.Path.empty() ||
          (Each.Root != ERoot::Local && Each.Root != ERoot::ParamReferent))
        continue;
      const auto *Declared = Each.anchorDecl();
      if (bCoroutine ? Declared != Parameter && declaredAs(Declared) == Parameter
                     : Declared == Parameter)
        State.Places.push_back(Id);
    }
    if (Rule == EAnnotation::RunsGivenFunctionInPlace)
      for (const auto &[Recorded, Register] : RecordedLoads)
        if (Recorded == Parameter)
          State.Registers.try_emplace(Register, EKept::Address);
    if (State.Places.empty() && State.Registers.empty())
      continue;
    // What gives it on, to a fixpoint (block order isn't evaluation order).
    for (size_t Before = ~size_t(0);
         Before != State.Places.size() + State.Registers.size();) {
      Before = State.Places.size() + State.Registers.size();
      for (const CBlock &Made : IR.Blocks)
        for (const CInstruction &Each : Made.Instructions)
          EachPosition(Each, [&](const COperand &Operand, unsigned Position) {
            bool bPart = false;
            if (const std::optional<EKept> How =
                    keptOperand(State, Operand, bPart);
                How && !bPart)
              keptUse(State, Each, Position, *How, bCoroutine);
          });
    }
    // Then each use: let go where it is (a part of it named: let go). A
    // copy into a temporary that nothing uses is let go where it is made (the
    // old engine's walk ends there): of each, where it is made and whether it
    // is used.
    llvm::DenseMap<unsigned, std::pair<std::pair<unsigned, unsigned>, bool>>
        CopyUsed;
    for (unsigned Block = 0; Block < IR.Blocks.size(); ++Block)
      for (unsigned Index = 0; Index < IR.Blocks[Block].Instructions.size();
           ++Index) {
        const CInstruction &Each = IR.Blocks[Block].Instructions[Index];
        EachPosition(Each, [&](const COperand &Operand, unsigned Position) {
          bool bPart = false;
          const std::optional<EKept> How = keptOperand(State, Operand, bPart);
          if (!How || keptIgnored(Each.Op))
            return;
          const EKeptUse Use =
              bPart ? EKeptUse::LetGo
                    : keptUse(State, Each, Position, *How, bCoroutine);
          if (Use == EKeptUse::LetGo)
            (*KeptLetGo)[{Block, Index}].push_back({Position, Parameter, Rule});
          if (Operand.Kind == EOperand::Place ||
              Operand.Kind == EOperand::Address ||
              Operand.Kind == EOperand::Object) {
            if (Position == TargetOperand &&
                (Each.Op == EOp::Construct || Each.Op == EOp::Store) &&
                State.Copies.contains(Operand.Id))
              CopyUsed.try_emplace(Operand.Id,
                                   std::make_pair(std::make_pair(Block, Index),
                                                  false));
            else if (Use != EKeptUse::Ignore)
              CopyUsed[Operand.Id].second = true;
          }
        });
      }
    for (const auto &[Copy, Made] : CopyUsed)
      if (!Made.second && IR.Places[Copy].Path.empty())
        (*KeptLetGo)[Made.first].push_back({0u, Parameter, Rule});
    // A local reference bound to it, folded into what it is bound to: let go
    // where it is bound, as the old engine has it.
    for (const CDiscard &Binding : IR.Bindings) {
      bool bPart = false;
      if (!keptOperand(State, Binding.Value, bPart))
        continue;
      CRowFinding Finding;
      Finding.Kind = CRowFinding::EKind::Unproven;
      Finding.Annotation = Rule;
      Finding.At = Binding.Source;
      Finding.Declared = Parameter;
      Report(Finding);
    }
  }
}

// `DMibActorEntriesOf` (CONTRACTS.md §2.3, §2.0.1).

/// The canonical form of a member step's declaration.
static const Decl *canonicalOf(const Decl *Declared) {
  return Declared ? Declared->getCanonicalDecl() : nullptr;
}

/// The class of an object of \p Type, null of anything else.
static const CXXRecordDecl *classOf(QualType Type) {
  return Type.isNull() ? nullptr
                       : Type.getNonReferenceType()->getAsCXXRecordDecl();
}

/// Whether \p Member is a member of \p Class or of a base of it: a member
/// stepped on an object of another class is not that object's (the review's
/// B6, entriesOwnPath; D2 §2.6, entriesOwnLocal).
static bool memberOfClass(const CXXRecordDecl *Class, const FieldDecl *Member) {
  const auto *Declaring =
      Member ? dyn_cast<CXXRecordDecl>(Member->getParent()) : nullptr;
  return Class && Declaring &&
         (Class->getCanonicalDecl() == Declaring->getCanonicalDecl() ||
          (Class->hasDefinition() && Class->isDerivedFrom(Declaring)));
}

CVerification::CPath CVerification::thisPath() const {
  if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(IR.Owner))
    return thisPathOf(Method->getParent());
  if (const auto *Field = dyn_cast_or_null<FieldDecl>(IR.Owner))
    return thisPathOf(dyn_cast<CXXRecordDecl>(Field->getParent()));
  return thisPathOf(nullptr);
}

CVerification::CPath CVerification::member(CPath Path, const Decl *Member,
                                           bool bCredit) {
  const auto *Field = dyn_cast_or_null<FieldDecl>(Member);
  if (!Path.bValid || !Field)
    return {};
  // (A member of a union is, as the old engine has it: REDESIGN-STATE.md
  // Disagreement 8.)
  if (bCredit && Field->getType()->isReferenceType())
    return {};
  // Of the base steps before it, only those that tell the subobject: none
  // when the class declaring it occurs once in the whole object; else up to
  // the first base it occurs once in (whatever other base steps the form
  // spelt).
  const auto *Declaring = dyn_cast<CXXRecordDecl>(Field->getParent());
  size_t First = Path.Steps.size();
  while (First && Path.Steps[First - 1].Kind == EStep::Base)
    --First;
  size_t Keep = First;
  if (Declaring && First < Path.Steps.size() &&
      !(Path.Whole && uniqueBase(Path.Whole, Declaring))) {
    Keep = Path.Steps.size();
    for (size_t iStep = First; iStep < Path.Steps.size(); ++iStep)
      if (const auto *Base =
              dyn_cast_or_null<CXXRecordDecl>(Path.Steps[iStep].Declaration);
          Base && uniqueBase(Base, Declaring)) {
        Keep = iStep + 1;
        break;
      }
  }
  Path.Steps.resize(Keep);
  Path.Steps.push_back({EStep::Field, canonicalOf(Field), -1});
  Path.Class = Path.Whole = classOf(Field->getType());
  return Path;
}

CVerification::CPath CVerification::base(CPath Path, const Decl *Base) {
  const auto *Class = dyn_cast_or_null<CXXRecordDecl>(Base);
  if (!Path.bValid || !Class)
    return {};
  Path.Steps.push_back({EStep::Base, Class->getCanonicalDecl(), -1});
  Path.Class = Class;
  return Path;
}

CVerification::CPath CVerification::dereferenced(CPath Path,
                                                 QualType Pointee) {
  // Only through a pointer or owner member of a path: what a member that
  // passes the creditable test points to or owns.
  if (!Path.bValid || Path.Steps.empty() ||
      Path.Steps.back().Kind != EStep::Field)
    return {};
  Path.Steps.push_back({EStep::Deref, nullptr, -1});
  Path.Class = Path.Whole = classOf(Pointee);
  return Path;
}

CVerification::CPath CVerification::placePath(unsigned Place) const {
  const CPlace &Made = Solver.place(Place);
  // `This` of a member function, or of a default member initializer's root
  // (the object made); a closure's own object is no path.
  if (Made.Root != ERoot::This ||
      (IR.Kind != ERootKind::Function &&
       IR.Kind != ERootKind::DefaultInitializer))
    return {};
  // An explicit object parameter is no path, as the old engine has it.
  if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(IR.Owner);
      Method && Method->isExplicitObjectMemberFunction())
    return {};
  CPath Path = thisPath();
  QualType Last;
  for (const CStep &Step : Made.Path)
    switch (Step.Kind) {
    case EStep::Field:
      Path = member(Path, Step.Declaration);
      if (const auto *Field = dyn_cast_or_null<FieldDecl>(Step.Declaration))
        Last = Field->getType();
      break;
    case EStep::Base:
      Path = base(Path, Step.Declaration);
      break;
    case EStep::Deref:
      Path = dereferenced(Path, Last.isNull() || !Last->isPointerType()
                                    ? QualType()
                                    : Last->getPointeeType());
      break;
    case EStep::Element:
    case EStep::Any:
      return {};
    }
  return Path;
}

bool CVerification::fromBaseUnmade(const CPath &Path, CState &S) {
  const auto First = llvm::find_if(Path.Steps, [](const CStep &Step) {
    return Step.Kind != EStep::Base;
  });
  if (!Path.bValid || First == Path.Steps.end() ||
      First->Kind != EStep::Field)
    return false;
  const CXXRecordDecl *Made = nullptr;
  if (const auto *Constructor = dyn_cast_or_null<CXXConstructorDecl>(IR.Owner))
    Made = Constructor->getParent();
  else if (const auto *Field = dyn_cast_or_null<FieldDecl>(IR.Owner);
           Field && IR.Kind == ERootKind::DefaultInitializer)
    Made = dyn_cast<CXXRecordDecl>(Field->getParent());
  const auto *Member = dyn_cast_or_null<FieldDecl>(First->Declaration);
  if (!Made || !Member ||
      Member->getParent()->getCanonicalDecl() == Made->getCanonicalDecl())
    return false;
  for (unsigned Place = 0; Place < IR.Places.size(); ++Place)
    if (IR.Places[Place].Root == ERoot::This && IR.Places[Place].Path.empty())
      return !Solver.hasItsValue(S, Place);
  return true;
}

bool CVerification::moveArms(const COperand &Operand,
                             llvm::SmallVectorImpl<COperand> &Arms) const {
  if (Operand.Kind != EOperand::Register)
    return false;
  const auto It = Definitions.find(Operand.Id);
  if (It == Definitions.end() || It->second.empty())
    return false;
  for (const auto &[Block, Index] : It->second) {
    const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
    if (Made.Op != EOp::Move || Made.Operands.empty())
      return false;
    Arms.append(Made.Operands.begin(), Made.Operands.end());
  }
  return true;
}

/// The operand a step or a conversion is of (`field`, `addr`, `deref`, `load`,
/// `ptr`: their Target when they have one, else their first operand).
static COperand stepBase(const CInstruction &Made) {
  return Made.Target ? Made.Target
                     : (Made.Operands.empty() ? COperand() : Made.Operands[0]);
}

const CInstruction *CVerification::definition(const COperand &Operand) const {
  if (Operand.Kind != EOperand::Register)
    return nullptr;
  const auto It = Definitions.find(Operand.Id);
  if (It == Definitions.end() || It->second.size() != 1)
    return nullptr;
  return &IR.Blocks[It->second[0].first].Instructions[It->second[0].second];
}

/// Whether \p Method, called on an object, gives the object a declared owner
/// of type \p Owner holds: its `operator->` or `operator*`.
static bool ownerDereference(const CXXMethodDecl *Method, QualType Owner,
                             CTypeSummary *Types) {
  return Method && !Method->isStatic() && Types && !Owner.isNull() &&
         (Method->getOverloadedOperator() == OO_Arrow ||
          (Method->getOverloadedOperator() == OO_Star &&
           Method->getNumParams() == 0)) &&
         Types->is(Owner.getNonReferenceType(), KindOwner);
}

CVerification::CPath CVerification::objectPath(const COperand &Operand) {
  switch (Operand.Kind) {
  case EOperand::Place:
  case EOperand::Object:
    return placePath(Operand.Id);
  case EOperand::Register:
    break;
  case EOperand::None:
  case EOperand::Address:
  case EOperand::Null:
  case EOperand::Function:
  case EOperand::Number:
  case EOperand::Unknown:
    return {};
  }
  // One definition: a conditional of objects names no path (the old engine
  // has it so).
  const CInstruction *Made = definition(Operand);
  if (!Made)
    return {};
  switch (Made->Op) {
  case EOp::Field:
    return member(objectPath(Made->Target), Made->Declaration);
  case EOp::Base:
    return base(objectPath(Made->Target), Made->Declaration);
  case EOp::Deref:
    return pointerPath(Made->Target);
  case EOp::Call: {
    if (const COperand *Moved = movedArgument(Operand))
      return objectPath(*Moved);
    // `*p` of a declared owner member: what it owns.
    const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Made->Declaration);
    if (!Made->Operands.empty() &&
        ownerDereference(Method, Method ? Context.getCanonicalTagType(
                                              Method->getParent())
                                        : QualType(),
                         Types))
      return dereferenced(objectPath(Made->Operands[0]),
                          Method->getReturnType().getNonReferenceType());
    return {};
  }
  default:
    return {};
  }
}

CVerification::CPath CVerification::pointerPath(const COperand &Value) {
  if (Value.Kind == EOperand::Address)
    return placePath(Value.Id);
  const CInstruction *Made = definition(Value);
  if (!Made)
    return {};
  switch (Made->Op) {
  case EOp::Addr:
    return objectPath(Made->Target);
  case EOp::Load: {
    // A closure's copy of `this`: the object its root's lambda was made in
    // (a lambda that leaves runs on the same object).
    if (Made->Target.Kind == EOperand::Place && IR.Kind == ERootKind::Lambda) {
      const CPlace &Loaded = Solver.place(Made->Target.Id);
      const auto *Operator = dyn_cast_or_null<CXXMethodDecl>(IR.Owner);
      if (Loaded.Root == ERoot::This && Loaded.Path.size() == 1 && Operator &&
          Operator->getParent()->isLambda()) {
        llvm::DenseMap<const ValueDecl *, FieldDecl *> Captures;
        FieldDecl *ThisCapture = nullptr;
        Operator->getParent()->getCaptureFields(Captures, ThisCapture);
        if (ThisCapture && Loaded.Path[0].Declaration == ThisCapture)
          return thisPathOf(classOf(ThisCapture->getType()->getPointeeType()));
      }
    }
    // A pointer member of a path.
    const CPath Slot = objectPath(Made->Target);
    if (Slot.bValid && !Slot.Steps.empty() &&
        Slot.Steps.back().Kind == EStep::Field)
      if (const auto *Field =
              dyn_cast<FieldDecl>(Slot.Steps.back().Declaration);
          Field && Field->getType()->isPointerType())
        return dereferenced(Slot, Field->getType()->getPointeeType());
    // A local pointer made once from a path and never assigned (its address
    // never taken, so no other store can re-point it).
    if (Made->Target.Kind == EOperand::Place) {
      const CPlace &Local = Solver.place(Made->Target.Id);
      const auto *Variable =
          dyn_cast_or_null<VarDecl>(declarationOf(Made->Target.Id));
      storesByPlace();
      const bool bConstTemporary =
          Local.Root == ERoot::Temporary && Local.Path.empty() &&
          Solver.placeType(Made->Target.Id).isConstQualified();
      if ((bConstTemporary ||
           (Local.Root == ERoot::Local && Local.Path.empty() && Variable &&
            !isa<ParmVarDecl>(Variable) && Solver.isExact(Made->Target.Id))))
        if (const auto It = StoresInto.find(Made->Target.Id);
            It != StoresInto.end() && It->second.size() == 1 &&
            Initialized.contains(Made->Target.Id) &&
            PathLocals.insert(Made->Target.Id).second) {
          const CPath Path = pointerPath(It->second.front());
          PathLocals.erase(Made->Target.Id);
          return Path;
        }
    }
    return {};
  }
  case EOp::Pointer:
    // A conversion to a base, adding const: the same object.
    switch (static_cast<EPointer>(Made->Kind)) {
    case EPointer::Base:
    case EPointer::Const:
      // To a base (the class it is converted to isn't told here: the member
      // named through it decides, by its declaring class).
      return pointerPath(Made->Operands.empty() ? Made->Target
                                                : Made->Operands[0]);
    default:
      return {};
    }
  case EOp::Call: {
    if (const COperand *Moved = movedArgument(Value))
      return pointerPath(*Moved);
    const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Made->Declaration);
    if (!Made->Operands.empty() &&
        ownerDereference(Method, Method ? Context.getCanonicalTagType(
                                              Method->getParent())
                                        : QualType(),
                         Types))
      return dereferenced(objectPath(Made->Operands[0]),
                          Method->getReturnType()->isPointerType()
                              ? Method->getReturnType()->getPointeeType()
                              : Method->getReturnType().getNonReferenceType());
    return {};
  }
  default:
    return {};
  }
}

/// Whether storing \p Stored writes bytes of \p Pointer: \p Stored is a
/// member of a union that holds the pointer (directly, or in an anonymous
/// struct or union member of it, at any depth) other than the member the
/// pointer is in (R6.1: the same union is overlapping storage).
static bool overlapsInUnion(const FieldDecl *Stored, const FieldDecl *Pointer) {
  const RecordDecl *Union = Stored->getParent();
  if (!Union->isUnion())
    return false;
  // The member the pointer is in, up the anonymous members holding it.
  const FieldDecl *In = Pointer;
  for (unsigned n = 0; In && n < 16; ++n) {
    const RecordDecl *Parent = In->getParent();
    if (Parent->getCanonicalDecl() == Union->getCanonicalDecl())
      return In->getCanonicalDecl() != Stored->getCanonicalDecl();
    const auto *Outer = Parent->isAnonymousStructOrUnion()
                            ? dyn_cast<RecordDecl>(Parent->getParent())
                            : nullptr;
    const FieldDecl *Next = nullptr;
    if (Outer)
      for (const FieldDecl *Each : Outer->fields())
        if (const RecordDecl *Of = Each->isAnonymousStructOrUnion()
                                       ? Each->getType()->getAsRecordDecl()
                                       : nullptr;
            Of && Of->getCanonicalDecl() == Parent->getCanonicalDecl())
          Next = Each;
    In = Next;
  }
  return false;
}

/// Whether \p Declared is an anonymous struct or union member: a member of
/// its own named by none, whose members are the class's around it.
static bool anonymousMember(const Decl *Declared) {
  const auto *Field = dyn_cast_or_null<FieldDecl>(Declared);
  return Field && Field->isAnonymousStructOrUnion();
}

CVerification::CPath CVerification::holderPath(const COperand &Operand) {
  if (Operand.Kind == EOperand::Place || Operand.Kind == EOperand::Object) {
    int Parent = Solver.parentOf(Operand.Id);
    // (Past an anonymous struct or union member: the object of the class
    // around it, whose member the stored one is (NY9).)
    while (Parent >= 0 &&
           !Solver.place(static_cast<unsigned>(Parent)).Path.empty() &&
           Solver.place(static_cast<unsigned>(Parent)).Path.back().Kind ==
               EStep::Field &&
           anonymousMember(
               Solver.place(static_cast<unsigned>(Parent)).Path.back()
                   .Declaration))
      Parent = Solver.parentOf(static_cast<unsigned>(Parent));
    if (Parent < 0)
      return {};
    // With the base steps the member is named through (samePath keeps those
    // that tell the subobject).
    return placePath(static_cast<unsigned>(Parent));
  }
  llvm::SmallVector<COperand, 2> Arms;
  if (moveArms(Operand, Arms)) {
    CPath Path = holderPath(Arms.front());
    for (const COperand &Arm : Arms)
      if (!(holderPath(Arm) == Path))
        return {};
    return Path;
  }
  const CInstruction *Made = definition(Operand);
  if (!Made || Made->Op != EOp::Field)
    return {};
  // (Past an anonymous struct or union member, as above.)
  COperand Object = Made->Target;
  for (unsigned n = 0; n < 8; ++n) {
    const CInstruction *Outer =
        Object.Kind == EOperand::Register ? definition(Object) : nullptr;
    if (!Outer || Outer->Op != EOp::Field ||
        !anonymousMember(Outer->Declaration))
      break;
    Object = Outer->Target;
  }
  return objectPath(Object);
}

CVerification::CPath
CVerification::parameterPath(const Decl *Parameter) const {
  const auto *Given = dyn_cast_or_null<ParmVarDecl>(declaredAs(Parameter));
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(IR.Owner);
  // A constructor's parameter too; what a
  // constructor is given is judged at the call against null alone.
  // In a lambda that leaves, a parameter of the member function it was made
  // in, captured by reference: on the object its `this` capture points to.
  if (Given && Method && IR.Kind == ERootKind::Lambda &&
      Method->getParent()->isLambda())
    if (const auto *Enclosing = dyn_cast<CXXMethodDecl>(
            Method->getParent()->getDeclContext());
        Enclosing && Enclosing->isImplicitObjectMemberFunction() &&
        Given->getDeclContext() == static_cast<const DeclContext *>(Enclosing)) {
      llvm::DenseMap<const ValueDecl *, FieldDecl *> Captures;
      FieldDecl *ThisCapture = nullptr;
      Method->getParent()->getCaptureFields(Captures, ThisCapture);
      return ThisCapture ? thisPathOf(classOf(
                               ThisCapture->getType()->getPointeeType()))
                         : CPath();
    }
  if (!Given || !Method || IR.Kind != ERootKind::Function ||
      !Method->isImplicitObjectMemberFunction() ||
      Given->getDeclContext() != static_cast<const DeclContext *>(Method))
    return {};
  return thisPath();
}

bool CVerification::canGiveBack(QualType Parameter, llvm::ArrayRef<QualType> Own,
                                QualType Referent) {
  if (!Types || Parameter.isNull() || Referent.isNull())
    return true;
  auto Gives = [&](QualType Type) {
    return Types->canGiveBack(Type.getNonReferenceType(), Referent) ||
           (Referent->isPointerType() &&
            Types->canGiveBack(Type.getNonReferenceType(),
                               Referent->getPointeeType()));
  };
  if (Gives(Parameter))
    return true;
  // The argument's own type, before a conversion to a base (§3.2).
  return llvm::any_of(Own, [&](QualType Type) {
    return Type->isRecordType() && Gives(Type);
  });
}

bool CVerification::lookupArgumentGivesBack(const CXXMethodDecl *Method,
                                            unsigned iParameter,
                                            llvm::ArrayRef<QualType> Own,
                                            QualType Referent) {
  if (notGivenBackParameter(Method, iParameter))
    return false;
  // Of a listed container whose element is its key (a set: the lists'
  // trust), a key given is compared with its entries, not given back:
  // `m_Set.f_FindEqual(Key)` gives the set's own entry equal to `Key`, also
  // by a forwarding reference. Its key: a type alias of KeyTypeAliases, or a
  // template argument whose parameter is named as a key (as elementTypesOf
  // tells keys).
  const CXXRecordDecl *Class = Method->getParent();
  auto IsKey = [&](QualType Type) {
    for (StringRef Alias : vocabulary().KeyTypeAliases.names()) {
      llvm::SmallVector<const NamedDecl *, 2> Found;
      if (lookupMember(Class,
                       DeclarationName(
                           &const_cast<ASTContext &>(Context).Idents.get(Alias)),
                       /*NonStatic=*/false, Found) &&
          Found.size() == 1)
        if (const auto *Named = dyn_cast<TypedefNameDecl>(Found.front());
            Named &&
            Context.hasSameUnqualifiedType(Named->getUnderlyingType(), Type))
          return true;
    }
    const auto *Specialization = dyn_cast<ClassTemplateSpecializationDecl>(Class);
    if (!Specialization)
      return false;
    const TemplateParameterList *Parameters =
        Specialization->getSpecializedTemplate()->getTemplateParameters();
    const llvm::ArrayRef<TemplateArgument> Arguments =
        Specialization->getTemplateArgs().asArray();
    for (unsigned iArgument = 0;
         iArgument < Arguments.size() && iArgument < Parameters->size();
         ++iArgument)
      if (Arguments[iArgument].getKind() == TemplateArgument::Type &&
          Parameters->getParam(iArgument)->getIdentifier() &&
          StringRef(Parameters->getParam(iArgument)->getName().lower())
              .contains("key") &&
          Context.hasSameUnqualifiedType(Arguments[iArgument].getAsType(),
                                         Type))
        return true;
    return false;
  };
  if (isListedContainer(Context.getCanonicalTagType(Class), Context) &&
      Context.hasSameUnqualifiedType(
          Method->getParamDecl(iParameter)->getType().getNonReferenceType(),
          Referent) &&
      IsKey(Referent))
    return false;
  return canGiveBack(Method->getParamDecl(iParameter)->getType(), Own,
                     Referent);
}

CVerification::EGives CVerification::memberGives(const CInstruction &Call,
                                                 const CEntryOf &Expected) {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Call.Declaration);
  if (Call.Op != EOp::Call || !onObject(Method) || Call.Operands.empty() ||
      callNotNamed(static_cast<ECall>(Call.Kind)) || !Expected.Of)
    return EGives::None;
  if (!(objectPath(Call.Operands[0]) == member(Expected.Path, Expected.Of)))
    return EGives::None;
  return memberGivesBy(Method, Call.OperandOwnTypes, Call.Operands.size(),
                       Expected);
}

CVerification::EGives CVerification::memberGivesBy(
    const CXXMethodDecl *Method,
    llvm::ArrayRef<llvm::SmallVector<QualType, 1>> OwnTypes,
    unsigned NumOperands, const CEntryOf &Expected) {
  if (!onObject(Method) || !Expected.Of)
    return EGives::None;
  const unsigned Shift = objectShift(Method);
  // A C-variadic one gives nothing, nor a virtual one that isn't final.
  if (Method->isVariadic() ||
      (Method->isVirtual() && !Method->hasAttr<FinalAttr>() &&
       !Method->getParent()->hasAttr<FinalAttr>()))
    return EGives::None;
  const QualType Result = Method->getReturnType();
  const QualType Referent = Result->isPointerType()
                                ? Result->getPointeeType()
                                : Result.getNonReferenceType();
  for (unsigned iOperand = 1; iOperand < NumOperands; ++iOperand) {
    if (iOperand - Shift >= Method->getNumParams())
      return EGives::None;
    if (lookupArgumentGivesBack(
            Method, iOperand - Shift,
            iOperand < OwnTypes.size()
                ? llvm::ArrayRef<QualType>(OwnTypes[iOperand])
                : llvm::ArrayRef<QualType>(),
            Referent))
      return EGives::None;
  }
  const QualType Of = Expected.Of->getType();
  if ((Result->isPointerType() || Result->isReferenceType()) &&
      isElementTypeOf(Referent, Of, Context))
    return EGives::Entry;
  // A reference to a pointer to an element: a slot Member keeps, whose load
  // isn't an entry.
  if (Result->isReferenceType() && Referent->isPointerType() &&
      isElementTypeOf(Referent->getPointeeType(), Of, Context))
    return EGives::OwnerSlot;
  // An iterator or handle of Member (CONTRACTS.md §2.3 "After the audit of
  // the refinements"): never what a REMOVAL gives (RemovingMethods: what it
  // returns has left Member), and only of Member reached without a pointer
  // or owner member on the path (one re-pointed while the iterator lives
  // would leave it walking another object's Member).
  if (Result->isRecordType() &&
      isEntryOfOwnerType(Result, Of.getNonReferenceType(), Context))
    return Method->getIdentifier() &&
                   matchesNamePattern(identifierTextOf(Method),
                                      vocabulary().RemovingMethods.names())
               ? EGives::None
           : llvm::any_of(Expected.Path.Steps,
                          [](const CStep &Step) {
                            return Step.Kind == EStep::Deref;
                          })
               ? EGives::None
               : EGives::Iterator;
  return EGives::None;
}

bool CVerification::slotShape(const CInstruction &Call,
                              const CCollection &Collection,
                              const CEntryOf &Expected) {
  return givesOf(Call, Collection, Expected) == EGives::Slot;
}

CVerification::EGives
CVerification::collectionGives(const CInstruction &Call,
                               const CEntryOf &Expected) {
  if (Call.Op != EOp::Call || Call.Operands.empty() || !Expected.Of)
    return EGives::None;
  const CCollection Collection = collectionOf(Call.Operands[0]);
  if (!Collection || verifiedEntriesOf(Collection.Declared) != Expected.Of ||
      !samePath(Collection.Holder, Expected.Path, Expected.Of))
    return EGives::None;
  return givesOf(Call, Collection, Expected);
}

CVerification::EGives CVerification::givesOf(const CInstruction &Call,
                                             const CCollection &Collection,
                                             const CEntryOf &Expected) {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Call.Declaration);
  if (Call.Op != EOp::Call || !onObject(Method) || Call.Operands.empty() ||
      callNotNamed(static_cast<ECall>(Call.Kind)) || !Expected.Of)
    return EGives::None;
  const unsigned Shift = objectShift(Method);
  const QualType Type =
      cast<ValueDecl>(Collection.Declared)->getType().getNonReferenceType();
  const QualType Result = Method->getReturnType();
  // An iterator of it (begin, end and their forms give nothing else).
  if (Result->isRecordType())
    return isEntryOfOwnerType(Result, Type, Context) ? EGives::Iterator
                                                     : EGives::None;
  if (!Result->isPointerType() && !Result->isReferenceType())
    return EGives::None;
  const QualType Element = Result->isPointerType()
                               ? Result->getPointeeType()
                               : Result.getNonReferenceType();
  if (Method->getIdentifier() &&
      llvm::is_contained({StringRef("begin"), StringRef("cbegin"),
                          StringRef("rbegin"), StringRef("crbegin"),
                          StringRef("end"), StringRef("cend"),
                          StringRef("rend"), StringRef("crend")},
                         Method->getName()))
    return EGives::None;
  if (isIteratorType(Element) || Method->isVariadic())
    return EGives::None;
  for (unsigned iOperand = 1; iOperand < Call.Operands.size(); ++iOperand) {
    if (iOperand - Shift >= Method->getNumParams())
      return EGives::None;
    if (lookupArgumentGivesBack(
            Method, iOperand - Shift,
            iOperand < Call.OperandOwnTypes.size()
                ? llvm::ArrayRef<QualType>(Call.OperandOwnTypes[iOperand])
                : llvm::ArrayRef<QualType>(),
            Element))
      return EGives::None;
  }
  const QualType Of = Expected.Of->getType();
  auto IsElement = [&](QualType Each) {
    return isElementTypeOf(Each, Of, Context);
  };
  switch (entriesOfShape(Type, Expected.Of, Context)) {
  case EEntriesOfShape::Intrusive:
    if (IsElement(Element))
      return EGives::Entry;
    // A reference to a slot it holds a pointer to an element in (`T *&`):
    // judged as the pointer form's slot (CONTRACTS.md §2.3 after the first
    // audit of this rule).
    if (Result->isReferenceType() && Element->isPointerType() &&
        IsElement(Element->getPointeeType()))
      return EGives::Slot;
    return EGives::None;
  case EEntriesOfShape::Pointers:
    // A stored pointer by value; the reference to its slot, an entry where it
    // is loaded at once.
    if (Result->isPointerType() && IsElement(Element))
      return EGives::Entry;
    if (Result->isReferenceType() && Element->isPointerType() &&
        IsElement(Element->getPointeeType()))
      return EGives::Slot;
    // A pointer to a slot it can't change through (`T *const *`), loaded at
    // once through `*` (r348).
    if (Result->isPointerType() && Element->isPointerType() &&
        Element.isConstQualified() && IsElement(Element->getPointeeType()))
      return EGives::Slot;
    return EGives::None;
  case EEntriesOfShape::Points:
  case EEntriesOfShape::Invalid:
    return EGives::None;
  }
  return EGives::None;
}

bool CVerification::iteratorOf(const COperand &Object, const CEntryOf &Expected,
                               bool bMember, llvm::DenseSet<unsigned> &Seen) {
  if (Object.Kind != EOperand::Place && Object.Kind != EOperand::Object &&
      Object.Kind != EOperand::Address)
    return false;
  const CPlace &Made = Solver.place(Object.Id);
  if ((Made.Root != ERoot::Local && Made.Root != ERoot::Temporary) ||
      !Made.Path.empty() || isa_and_nonnull<ParmVarDecl>(
                                declarationOf(Object.Id)))
    return false;
  if (!Seen.insert(Object.Id).second)
    return true;
  const QualType Type = Solver.placeType(Object.Id);
  const CXXRecordDecl *Class =
      Type.isNull() ? nullptr : Type->getAsCXXRecordDecl();
  if (!Class)
    return false;
  // Made by an iterator-giving call of what is asked, or as a copy of such.
  const auto It = Writes.find(Object.Id);
  if (It == Writes.end() || It->second.empty())
    return false;
  for (const CInstruction *Write : It->second) {
    if (Write->Op == EOp::Call) {
      // Another iterator at the same place, from one of Member's own (a
      // declared owner: `f_GetIterator() const`, P4a).
      if (const auto *Copy = dyn_cast_or_null<CXXMethodDecl>(Write->Declaration);
          bMember && ownedMember(Expected) && Copy && Copy->isConst() &&
          !Copy->isStatic() && Copy->getNumParams() == 0 &&
          Copy->getIdentifier() && Copy->getName() == "f_GetIterator" &&
          Write->Operands.size() == 1 &&
          !callNotNamed(static_cast<ECall>(Write->Kind)) &&
          Copy->getReturnType()->getAsCXXRecordDecl() &&
          Copy->getReturnType()->getAsCXXRecordDecl()->getCanonicalDecl() ==
              Class->getCanonicalDecl() &&
          iteratorOf(Write->Operands[0], Expected, bMember, Seen))
        continue;
      if ((bMember ? memberGives(*Write, Expected)
                   : collectionGives(*Write, Expected)) != EGives::Iterator)
        return false;
      continue;
    }
    if (Write->Op == EOp::Construct) {
      const auto *Constructor =
          dyn_cast_or_null<CXXConstructorDecl>(Write->Declaration);
      if (!Constructor || !Constructor->isCopyOrMoveConstructor() ||
          Write->Operands.size() != 1 ||
          !iteratorOf(Write->Operands[0], Expected, bMember, Seen))
        return false;
      continue;
    }
    return false;
  }
  // Used only by its own member functions (`*`, `++`, a comparison) and
  // copied, which keep its position in what made it; no member of it named.
  for (unsigned Place = 0; Place < IR.Places.size(); ++Place)
    if (IR.Places[Place].Root == Made.Root &&
        IR.Places[Place].anchorKey() == Made.anchorKey() &&
        IR.Places[Place].Context == Made.Context &&
        !IR.Places[Place].Path.empty())
      return false;
  for (const CUse &Use : Uses.lookup(Object.Id)) {
    const CInstruction &User = IR.Blocks[Use.Block].Instructions[Use.Index];
    if (User.Op == EOp::Ends || User.Op == EOp::Unwound ||
        User.Op == EOp::EndLife || User.Op == EOp::Decl)
      continue;
    if (const auto *Constructor =
            dyn_cast_or_null<CXXConstructorDecl>(User.Declaration);
        User.Op == EOp::Construct && Constructor &&
        Constructor->isCopyConstructor())
      continue;
    const auto *Method = dyn_cast_or_null<CXXMethodDecl>(User.Declaration);
    if (User.Op != EOp::Call || !Method || Method->isStatic())
      return false;
    const CXXRecordDecl *Of = Method->getParent();
    if (Of->getCanonicalDecl() != Class->getCanonicalDecl() &&
        !Class->isDerivedFrom(Of))
      return false;
    // Of it as the object: a const member function, a dereference, a step;
    // nothing that can move it elsewhere (an assignment, a member function
    // that repoints it). Of Member's own (a declared owner), also what gives
    // the element it is at (P2).
    // Of Member's own, only the closed list (P4a).
    const OverloadedOperatorKind Operator = Method->getOverloadedOperator();
    if (bMember ? !memberIteratorUse(Method, Use.Operand, Class, Expected)
                : Use.Operand == 0 && !Method->isConst() &&
                      Operator != OO_Star && Operator != OO_Arrow &&
                      Operator != OO_PlusPlus && Operator != OO_MinusMinus)
      return false;
    if (Use.Operand != 0) {
      const unsigned iParameter = Use.Operand - 1;
      if (iParameter >= Method->getNumParams() ||
          !Method->getParamDecl(iParameter)->getType()->isReferenceType() ||
          !Method->getParamDecl(iParameter)
               ->getType()
               .getNonReferenceType()
               .isConstQualified())
        return false;
    }
  }
  return true;
}

bool CVerification::ownedMember(const CEntryOf &Expected) const {
  return Types && Expected.Of &&
         Types->is(Expected.Of->getType().getNonReferenceType(), KindOwner) &&
         !removesFromMember(Expected);
}

bool CVerification::removesFromMember(const CEntryOf &Expected) const {
  // (With the phase rows, a removal by the root's own fresh key is their
  // credit per removal, not the phase rule's test: the root removes from it
  // when it makes a key fresh for it and removes from it by a key.)
  return Expected.Of &&
         ((Credits && Credits->RemovesFrom && IR.Owner &&
           Credits->RemovesFrom(IR.Owner, Expected.Of)) ||
          givenToForeignCode(Expected) ||
          (hasRow(Rows, EAnnotation::ActorEntries, ECell::Sink,
                  ESite::EntriesLost) &&
           // (A memo of the root: the question is the same whenever asked.)
           const_cast<CVerification *>(this)->freshKeyRoot(Expected.Of)));
}

bool CVerification::memberDereference(const CXXMethodDecl *Method,
                                      const CEntryOf &Expected) const {
  if (!Method || Method->isStatic() || !ownedMember(Expected))
    return false;
  // A conversion function (P2); `->`, `f_GetCurrent` and `f_GetResult` (the
  // real TCMapResult's, which gives what `*` gives) with no argument (P4a's
  // closed list).
  const auto *Conversion = dyn_cast<CXXConversionDecl>(Method);
  if (!Conversion && !(Method->getNumParams() == 0 &&
                       (Method->getOverloadedOperator() == OO_Arrow ||
                        (Method->getIdentifier() &&
                         (Method->getName() == "f_GetCurrent" ||
                          Method->getName() == "f_GetResult")))))
    return false;
  const QualType To = Conversion ? Conversion->getConversionType()
                                 : Method->getReturnType();
  return (To->isPointerType() || To->isReferenceType()) &&
         isElementTypeOf(To->isPointerType() ? To->getPointeeType()
                                             : To.getNonReferenceType(),
                         Expected.Of->getType(), Context);
}

bool CVerification::memberIteratorStep(const CXXMethodDecl *Method,
                                       const CEntryOf &Expected) const {
  // P4a's closed list of what an iterator of Member (a declared owner) may
  // be used by besides its const member functions, a dereference and `++`
  // / `--`: `f_Next`, `f_Prev` (a step) and `f_Remove` (a removal from
  // Member, judged by the phase rule), each with no argument.
  return Method && !Method->isStatic() && Method->getNumParams() == 0 &&
         Method->getIdentifier() &&
         llvm::is_contained({StringRef("f_Next"), StringRef("f_Prev"),
                             StringRef("f_Remove")},
                            Method->getName()) &&
         ownedMember(Expected);
}

bool CVerification::memberIteratorUse(const CXXMethodDecl *Method,
                                      unsigned iOperand,
                                      const CXXRecordDecl *Class,
                                      const CEntryOf &Expected) const {
  const OverloadedOperatorKind Operator = Method->getOverloadedOperator();
  // A test: a comparison (either operand), `!`, the conversion to `bool`.
  if (Operator == OO_EqualEqual || Operator == OO_ExclaimEqual)
    return true;
  if (iOperand != 0)
    return false;
  if (const auto *Conversion = dyn_cast<CXXConversionDecl>(Method);
      Conversion && Conversion->getConversionType()->isBooleanType())
    return true;
  // A step, `*`, `->`.
  if (Operator == OO_Exclaim || Operator == OO_PlusPlus ||
      Operator == OO_MinusMinus || Operator == OO_Arrow ||
      (Operator == OO_Star && Method->getNumParams() == 0))
    return true;
  // `f_GetIterator() const`, another such iterator.
  if (const CXXRecordDecl *Result = Method->getReturnType()->getAsCXXRecordDecl();
      Method->isConst() && Method->getNumParams() == 0 &&
      Method->getIdentifier() && Method->getName() == "f_GetIterator" &&
      Result && Class &&
      Result->getCanonicalDecl() == Class->getCanonicalDecl())
    return true;
  // What only observes the real framework's iterators and handles (const,
  // no argument; read in their declarations: TCMapResult's `f_WasCreated`,
  // TCMapIterator's `f_GetKey`, the map, list and vector iterators'
  // `f_GetLen`, the node handles' `f_IsEmpty`), of a declared owner's: the
  // trust is on the framework's types.
  if (Method->isConst() && Method->getNumParams() == 0 &&
      Method->getIdentifier() &&
      llvm::is_contained({StringRef("f_WasCreated"), StringRef("f_GetKey"),
                          StringRef("f_GetLen"), StringRef("f_IsEmpty")},
                         Method->getName()) &&
      ownedMember(Expected))
    return true;
  // A conversion to the element, `f_GetCurrent`, `f_Next`, `f_Prev`,
  // `f_Remove` (of a declared owner's).
  return memberDereference(Method, Expected) ||
         memberIteratorStep(Method, Expected);
}

bool CVerification::memberIteratorGives(const CInstruction &Call,
                                        const CEntryOf &Expected) {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Call.Declaration);
  if (Call.Op != EOp::Call || Call.Operands.size() != 1 || !Method ||
      Method->isStatic() || callNotNamed(static_cast<ECall>(Call.Kind)) ||
      !memberDereference(Method, Expected))
    return false;
  llvm::DenseSet<unsigned> Iterators;
  return iteratorOf(Call.Operands[0], Expected, true, Iterators);
}

std::optional<CVerification::CEntryOf>
CVerification::entryOrigin(const COperand &Operand) {
  const CInstruction *Made = definition(Operand);
  if (!Made)
    return std::nullopt;
  // An annotated declaration loaded (a local without the annotation is
  // asked below, by the value it was given).
  if (Made->Op == EOp::Load) {
    const llvm::SmallVector<const Decl *, 2> Named = namedAll(Made->Target);
    if (Named.size() != 1 || !Named.front())
      return std::nullopt;
    const Decl *Declared = declaredAs(Named.front());
    if (const FieldDecl *Of = verifiedEntriesOf(Declared))
      return CEntryOf{Of, isa<ParmVarDecl>(Declared)
                              ? parameterPath(Declared)
                              : holderPath(Made->Target)};
  }
  if (Made->Op == EOp::Call && !Made->Operands.empty()) {
    if (const auto *Method =
            dyn_cast_or_null<CXXMethodDecl>(Made->Declaration);
        Method && Method->isImplicitObjectMemberFunction() &&
        verifiedEntriesOf(Method))
      return CEntryOf{verifiedEntriesOf(Method),
                      objectPath(Made->Operands[0])};
    // A call on a member (an accessor of it) or on a collection annotated
    // with one: an entry of that member, on its holder's path.
    if (const CCollection Collection = collectionOf(Made->Operands[0]))
      return CEntryOf{verifiedEntriesOf(Collection.Declared),
                      Collection.Holder};
    const CPath Object = objectPath(Made->Operands[0]);
    if (Object.bValid && !Object.Steps.empty() &&
        Object.Steps.back().Kind == EStep::Field) {
      CPath Holder = Object;
      Holder.Steps.pop_back();
      return CEntryOf{dyn_cast<FieldDecl>(Object.Steps.back().Declaration),
                      Holder};
    }
  }
  // A local given its value once (by a value not loaded from itself:
  // `p = p;` gives it no origin).
  if (Made->Op == EOp::Load && Made->Target.Kind == EOperand::Place &&
      Solver.place(Made->Target.Id).Root == ERoot::Local &&
      Solver.place(Made->Target.Id).Path.empty() &&
      OriginLocals.insert(Made->Target.Id).second) {
    storesByPlace();
    std::optional<CEntryOf> Origin;
    if (const auto It = StoresInto.find(Made->Target.Id);
        It != StoresInto.end() && It->second.size() == 1)
      Origin = entryOrigin(It->second.front());
    OriginLocals.erase(Made->Target.Id);
    return Origin;
  }
  return std::nullopt;
}

bool CVerification::slotPointer(const COperand &Pointer,
                                const CEntryOf &Expected) {
  const CInstruction *Made = definition(Pointer);
  if (!Made)
    return false;
  // A pointer to a slot a call gives.
  if (Made->Op == EOp::Call &&
      isa_and_nonnull<FunctionDecl>(Made->Declaration) &&
      cast<FunctionDecl>(Made->Declaration)->getReturnType()->isPointerType())
    return collectionGives(*Made, Expected) == EGives::Slot;
  if (Made->Op == EOp::Addr)
    if (const CInstruction *Call = definition(Made->Target);
        Call && Call->Op == EOp::Call)
      return collectionGives(*Call, Expected) == EGives::Slot;
  // A local reference bound once.
  if (Made->Op == EOp::Load && Made->Target.Kind == EOperand::Place &&
      Solver.place(Made->Target.Id).Root == ERoot::Local &&
      Solver.place(Made->Target.Id).Path.empty()) {
    storesByPlace();
    const auto *Variable =
        dyn_cast_or_null<VarDecl>(declarationOf(Made->Target.Id));
    if (Variable && Variable->getType()->isReferenceType() &&
        !isa<ParmVarDecl>(Variable))
      if (const auto It = StoresInto.find(Made->Target.Id);
          It != StoresInto.end() && It->second.size() == 1 &&
          SlotLocals.insert(Made->Target.Id).second) {
        const bool bSlot = slotPointer(It->second.front(), Expected);
        SlotLocals.erase(Made->Target.Id);
        return bSlot;
      }
  }
  return false;
}

bool CVerification::captureEntry(unsigned Place,
                                 const CEntryOf &Expected) const {
  if (!Credits || !captureCandidate(Place) || !Expected.Path.bValid)
    return false;
  const auto *Field = cast<FieldDecl>(Solver.place(Place).Path[0].Declaration);
  const auto *Operator = dyn_cast_or_null<CXXMethodDecl>(IR.Owner);
  // A `mutable` lambda can change its copy.
  if (!Operator || !Operator->isConst())
    return false;
  // Of a closure that leaves, a boundary (Assignment 91 item 4): what it
  // copies DECLARED to point to an entry of the same Member (the captured
  // variable, or the declaration an init capture's initializer loads).
  if (!closureInPlace(Operator->getParent(), Context)) {
    const ValueDecl *Source = captureDeclaration(capturedVariable(Field));
    return Source && verifiedEntriesOf(Source) == Expected.Of;
  }
  const auto It = Credits->EntryOf.find(Field);
  if (It == Credits->EntryOf.end() || It->second.Of != Expected.Of ||
      It->second.Steps.size() != Expected.Path.Steps.size())
    return false;
  for (unsigned iStep = 0; iStep < Expected.Path.Steps.size(); ++iStep)
    if (It->second.Steps[iStep] !=
        std::pair<int, const Decl *>(
            static_cast<int>(Expected.Path.Steps[iStep].Kind),
            Expected.Path.Steps[iStep].Declaration))
      return false;
  return true;
}

bool CVerification::entryLoaded(const COperand &Designated, CState &S,
                                const CEntryOf &Expected, CProofs &Seen) {
  storesByPlace();
  // A conditional of places: each arm loaded.
  if (llvm::SmallVector<COperand, 2> Arms;
      moveArms(Designated, Arms) &&
      !llvm::all_of(namedAll(Designated),
                    [](const Decl *Declared) { return Declared; }))
    return llvm::all_of(Arms, [&](const COperand &Arm) {
      return entryLoaded(Arm, S, Expected, Seen);
    });
  // What a reference to a slot of a collection annotated alike holds, loaded
  // through it (the reference is reported where it is bound: SlotResult).
  if (const CInstruction *Made = definition(Designated);
      Made && Made->Op == EOp::Deref && slotPointer(Made->Target, Expected))
    return true;
  // A by-copy capture, made with an entry of what is asked: the path is
  // the same object's when the closure captured `this` where it was made
  // (pointerPath).
  if (Designated.Kind == EOperand::Place &&
      captureEntry(Designated.Id, Expected))
    return true;
  // The loop variable of a range-for over Member, or over a collection
  // annotated alike, bound to an element (a reference's slot holds its
  // address). By value it is an ordinary local (CONTRACTS.md §2.3 after the
  // first audit of this rule): credited only while its address is never
  // taken and nothing but the loop's own initialization stores into it;
  // otherwise it is what the rules below say of a local.
  if (Designated.Kind == EOperand::Place &&
      Solver.place(Designated.Id).Root == ERoot::Local &&
      Solver.place(Designated.Id).Path.empty())
    if (const auto *Loop =
            dyn_cast_or_null<VarDecl>(declarationOf(Designated.Id));
        Loop && llvm::is_contained(llvm::make_second_range(
                                       IR.RangeLoopVariables),
                                   Loop)) {
      const bool bByValue = !Loop->getType()->isReferenceType();
      storesByPlace();
      const auto Stores = StoresInto.find(Designated.Id);
      if (!bByValue ||
          (entryCandidate(Designated.Id) && Stores != StoresInto.end() &&
           Stores->second.size() == 1))
        return rangeElement(Designated.Id, Expected, bByValue, S);
    }
  if (const COperand *Moved = movedArgument(Designated))
    return entryLoaded(*Moved, S, Expected, Seen);
  // A declaration annotated with the same member on the path (a member on
  // it; a parameter of the member function whose `This` it is).
  const llvm::SmallVector<const Decl *, 2> Named = namedAll(Designated);
  if (!Named.empty() && llvm::all_of(Named, [&](const Decl *Declared) {
        return Declared && !isa<FunctionDecl>(Declared) &&
               verifiedEntriesOf(declaredAs(Declared)) == Expected.Of;
      })) {
    const bool bOnPath = llvm::all_of(Named, [&](const Decl *Declared) {
      return isa<ParmVarDecl>(declaredAs(Declared))
                 ? samePath(parameterPath(Declared), Expected.Path,
                            Expected.Of)
                 : samePath(holderPath(Designated), Expected.Path,
                            Expected.Of);
    });
    if (bOnPath &&
        !llvm::any_of(Named, [&](const Decl *Declared) {
          return !isa<ParmVarDecl>(declaredAs(Declared)) &&
                 fromBaseUnmade(member(holderPath(Designated), Declared,
                                       false),
                                S);
        })) {
      for (const Decl *Declared : Named)
        asked(Declared);
      return givenValue(Designated, S);
    }
  }
  // A slot of a collection annotated alike on the path, loaded at once (the
  // reference to it a call gives, or `*` of its iterator).
  if (const CInstruction *Made = definition(Designated);
      Made && Made->Op == EOp::Call) {
    if (collectionGives(*Made, Expected) == EGives::Slot)
      return !Made->Operands.empty() && givenValue(Made->Operands[0], S) &&
             pathMade(Made->Operands[0], S);
    const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Made->Declaration);
    llvm::DenseSet<unsigned> Iterators;
    if (Method && Method->getOverloadedOperator() == OO_Star &&
        !Made->Operands.empty() && Method->getReturnType()->isReferenceType() &&
        Method->getReturnType().getNonReferenceType()->isPointerType() &&
        isElementTypeOf(
            Method->getReturnType().getNonReferenceType()->getPointeeType(),
            Expected.Of->getType(), Context) &&
        iteratorOf(Made->Operands[0], Expected, false, Iterators))
      return true;
  }
  // A reference variable is what it is bound to.
  if (Designated.Kind == EOperand::Place &&
      Solver.place(Designated.Id).Root == ERoot::Local &&
      Solver.place(Designated.Id).Path.empty() && Named.size() == 1)
    if (const auto *Variable = dyn_cast_or_null<VarDecl>(Named.front());
        Variable && Variable->getType()->isReferenceType() &&
        !isa<ParmVarDecl>(Variable))
      if (const auto It = StoresInto.find(Designated.Id);
          It != StoresInto.end() && It->second.size() == 1)
        return entryProven(It->second.front(), S, Expected, Seen);
  // A local whose every store is proven.
  {
    llvm::SmallVector<unsigned, 2> Places;
    llvm::DenseSet<unsigned> FormSeen;
    formPlaces(Designated, Places, FormSeen);
    if (!Places.empty() && llvm::all_of(Places, [&](unsigned Place) {
          return entryCandidate(Place);
        }))
      return llvm::all_of(Places, [&](unsigned Place) {
        return localEntryProven(Place, S, Expected);
      });
  }
  // A temporary of the same full expression: what it was made with.
  if ((Designated.Kind == EOperand::Place ||
       Designated.Kind == EOperand::Address ||
       Designated.Kind == EOperand::Object) &&
      Solver.place(Designated.Id).Root == ERoot::Temporary &&
      Solver.place(Designated.Id).Path.empty() &&
      TemporaryWrites.lookup(Designated.Id) == 1 &&
      !TemporaryAddressKept.contains(Designated.Id) &&
      !TemporaryLoaded.contains(Designated.Id))
    if (const auto It = TemporaryInit.find(Designated.Id);
        It != TemporaryInit.end())
      return entryProven(It->second, S, Expected, Seen);
  return false;
}

bool CVerification::localEntryProven(unsigned Place, CState &S,
                                     const CEntryOf &Expected) {
  if (AssumedEntryLocals)
    return Place != InitializedNow && AssumedEntryLocals->contains(Place);
  std::vector<std::pair<int, const void *>> Key;
  for (const CStep &Step : Expected.Path.Steps)
    Key.push_back({static_cast<int>(Step.Kind), Step.Declaration});
  Key.push_back({Expected.Path.bValid ? 1 : 0, nullptr});
  // The local inPlaceCapture decides on is a candidate only then.
  if (InPlaceTaken != ~0u)
    Key.push_back({2, reinterpret_cast<const void *>(
                          static_cast<uintptr_t>(InPlaceTaken) + 1)});
  const auto Found = ProvenEntryLocals.find({Expected.Of, Key});
  if (Found != ProvenEntryLocals.end())
    return Found->second.contains(Place);
  // The greatest set: every candidate assumed, those with a store not proven
  // under the assumption dropped, until nothing changes. A by-reference
  // capture of a closure written at a parameter declared
  // DMibRunsGivenFunctionInPlace is a candidate stored into here or not; it
  // is proven when the root that made the closure proved the local the same
  // entry (inPlaceCaptured).
  llvm::DenseSet<unsigned> Assumed;
  for (const auto &[Each, Stored] : StoresInto)
    if (entryCandidate(Each))
      Assumed.insert(Each);
  if (InPlaceTaken != ~0u)
    Assumed.insert(InPlaceTaken);
  for (unsigned Each = 0; Each < IR.Places.size(); ++Each)
    if (IR.Places[Each].Root == ERoot::Captured && inPlaceCaptured(Each))
      Assumed.insert(Each);
  for (bool bChanged = true; bChanged;) {
    bChanged = false;
    AssumedEntryLocals = &Assumed;
    llvm::SmallVector<unsigned, 4> Dropped;
    for (const unsigned Each : Assumed) {
      // (Nothing in the closure may remove from the Member either.)
      bool bProven = !inPlaceCaptured(Each) ||
                     (inPlaceEntryOf(Each, Expected) &&
                      !removesFromMember(Expected));
      for (const COperand &Stored : StoresInto.lookup(Each)) {
        CProofs Seen;
        bProven = bProven && entryProven(Stored, S, Expected, Seen);
      }
      InitializedNow = Each;
      for (const COperand &Stored : Initializers.lookup(Each)) {
        CProofs Seen;
        bProven = bProven && entryProven(Stored, S, Expected, Seen);
      }
      InitializedNow = ~0u;
      if (!bProven)
        Dropped.push_back(Each);
    }
    AssumedEntryLocals = nullptr;
    for (const unsigned Each : Dropped)
      bChanged |= Assumed.erase(Each);
  }
  const bool bProven = Assumed.contains(Place);
  ProvenEntryLocals[{Expected.Of, Key}] = std::move(Assumed);
  return bProven;
}

bool CVerification::entryProven(const COperand &Operand, CState &S,
                                const CEntryOf &Expected, CProofs &Seen) {
  switch (Operand.Kind) {
  case EOperand::Null:
    return true;
  case EOperand::Register:
    break;
  case EOperand::Address: {
    // The address of what an annotated reference parameter refers to.
    CProofs Inner;
    return Expected.Of && entryDesignated(Operand, S, Expected, Inner);
  }
  case EOperand::Place:
  case EOperand::Object:
  case EOperand::None:
  case EOperand::Function:
  case EOperand::Number:
  case EOperand::Unknown:
    return false;
  }
  if (!Expected.Of)
    return false;
  if (const auto Asked = Seen.find(Operand.Id); Asked != Seen.end())
    return Asked->second;
  Seen[Operand.Id] = false;
  const auto It = Definitions.find(Operand.Id);
  if (It == Definitions.end())
    return false;
  for (const auto &[Block, Index] : It->second) {
    const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
    bool bProven = false;
    switch (Made.Op) {
    case EOp::Load:
      bProven = entryLoaded(Made.Target, S, Expected, Seen);
      break;
    case EOp::Addr:
      bProven = entryDesignated(Made.Target, S, Expected, Seen);
      break;
    case EOp::Move:
      bProven = !Made.Operands.empty() &&
                llvm::all_of(Made.Operands, [&](const COperand &Arm) {
                  return (Arm.Kind == EOperand::Register &&
                          !Definitions.contains(Arm.Id)) ||
                         entryProven(Arm, S, Expected, Seen);
                });
      break;
    case EOp::Pointer:
      // A cast that keeps the address and adds no non-const (the old
      // engine's: no const removed, not through an integer).
      switch (static_cast<EPointer>(Made.Kind)) {
      case EPointer::Base:
      case EPointer::Derived:
      case EPointer::Bits:
      case EPointer::Const:
      case EPointer::Dynamic:
      case EPointer::OrNull:
        bProven = entryProven(Made.Operands.empty() ? Made.Target
                                                    : Made.Operands[0],
                              S, Expected, Seen);
        break;
      case EPointer::Unconst:
      case EPointer::FromInt:
      case EPointer::ToInt:
        break;
      }
      break;
    case EOp::Call: {
      const auto *Callee = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
      const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
      if (!Callee || callNotNamed(static_cast<ECall>(Made.Kind)))
        break;
      if (const COperand *Moved = movedArgument(Operand)) {
        bProven = entryProven(*Moved, S, Expected, Seen);
        break;
      }
      // What an iterator of Member (a declared owner) converts to (P2).
      if (Callee->getReturnType()->isPointerType() &&
          hasSite(EAnnotation::ActorEntriesOf, ECell::Source,
                  ESite::MemberElement) &&
          memberIteratorGives(Made, Expected)) {
        bProven = true;
        break;
      }
      // A member function annotated alike on its result, called on the
      // path, nothing under initialization (form d).
      if (!Made.Operands.empty() &&
          (fromBaseUnmade(objectPath(Made.Operands[0]), S) ||
           !pathMade(Made.Operands[0], S)))
        break;
      if (Method && Method->isImplicitObjectMemberFunction() &&
          !Made.Operands.empty() && hasSite(EAnnotation::ActorEntriesOf,
                                            ECell::Source, ESite::CallResult) &&
          verifiedEntriesOf(Method) == Expected.Of &&
          Callee->getReturnType()->isPointerType() &&
          samePath(objectPath(Made.Operands[0]), Expected.Path,
                   Expected.Of)) {
        askedOfCall(Made);
        bProven = operandsMade(Made, S);
        break;
      }
      if (Callee->getReturnType()->isPointerType() &&
          ((hasSite(EAnnotation::ActorEntriesOf, ECell::Source,
                    ESite::MemberElement) &&
            memberGives(Made, Expected) == EGives::Entry) ||
           (hasSite(EAnnotation::ActorEntriesOf, ECell::Source,
                    ESite::CollectionElement) &&
            collectionGives(Made, Expected) == EGives::Entry)))
        bProven = operandsMade(Made, S);
      break;
    }
    default:
      break;
    }
    if (!bProven)
      return false;
  }
  Seen[Operand.Id] = true;
  return true;
}

bool CVerification::entryDesignated(const COperand &Operand, CState &S,
                                    const CEntryOf &Expected, CProofs &Seen) {
  // What a reference parameter annotated alike refers to (of the root's
  // member function: on `This`).
  if (Operand.Kind == EOperand::Place || Operand.Kind == EOperand::Address) {
    const CPlace &Made = Solver.place(Operand.Id);
    const Decl *Referred = Made.anchorDecl();
    return Made.Root == ERoot::ParamReferent && Made.Path.empty() &&
           verifiedEntriesOf(declaredAs(Referred)) == Expected.Of &&
           samePath(parameterPath(Referred), Expected.Path, Expected.Of);
  }
  // A conditional of glvalues: each arm.
  if (llvm::SmallVector<COperand, 2> Arms; moveArms(Operand, Arms))
    return llvm::all_of(Arms, [&](const COperand &Arm) {
      return entryDesignated(Arm, S, Expected, Seen);
    });
  const CInstruction *Made = definition(Operand);
  if (!Made || !Expected.Of)
    return false;
  switch (Made->Op) {
  case EOp::Deref:
    return entryProven(Made->Target, S, Expected, Seen);
  case EOp::Base:
    // A base of an entry is that entry seen as its base.
    return entryDesignated(Made->Target, S, Expected, Seen);
  case EOp::Addr:
    // An address given where a reference is (a recognised move's argument).
    return entryDesignated(Made->Target, S, Expected, Seen);
  case EOp::Call: {
    const auto *Callee = dyn_cast_or_null<FunctionDecl>(Made->Declaration);
    const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
    if (!Callee || callNotNamed(static_cast<ECall>(Made->Kind)) ||
        !Callee->getReturnType()->isReferenceType())
      return false;
    if (const COperand *Moved = movedArgument(Operand))
      return entryDesignated(*Moved, S, Expected, Seen);
    // What an iterator or handle of Member (a declared owner) converts to
    // (P2: the insert-or-find handle the map declares as its own type).
    if (hasSite(EAnnotation::ActorEntriesOf, ECell::Source,
                ESite::MemberElement) &&
        memberIteratorGives(*Made, Expected))
      return true;
    if (!Made->Operands.empty() &&
        (fromBaseUnmade(objectPath(Made->Operands[0]), S) ||
         !pathMade(Made->Operands[0], S)))
      return false;
    if (Method && Method->isImplicitObjectMemberFunction() &&
        !Made->Operands.empty() && verifiedEntriesOf(Method) == Expected.Of &&
        samePath(objectPath(Made->Operands[0]), Expected.Path,
                 Expected.Of)) {
      askedOfCall(*Made);
      return operandsMade(*Made, S);
    }
    if (memberGives(*Made, Expected) == EGives::Entry ||
        collectionGives(*Made, Expected) == EGives::Entry)
      return operandsMade(*Made, S);
    // `*It` of an iterator of Member, or of a collection of the intrusive
    // form, at an element.
    if (Method && Method->getOverloadedOperator() == OO_Star &&
        !Made->Operands.empty() &&
        isElementTypeOf(Callee->getReturnType().getNonReferenceType(),
                        Expected.Of->getType(), Context)) {
      llvm::DenseSet<unsigned> Iterators;
      if (iteratorOf(Made->Operands[0], Expected, true, Iterators))
        return true;
      Iterators.clear();
      return iteratorOf(Made->Operands[0], Expected, false, Iterators);
    }
    return false;
  }
  default:
    return false;
  }
}

bool CVerification::entryGiven(const COperand &Operand, bool bReference,
                               CState &S, const CEntryOf &Expected) {
  CProofs Seen;
  if (!bReference)
    return entryProven(Operand, S, Expected, Seen);
  // A reference is given as the address of what it designates.
  if (const CInstruction *Made = definition(Operand);
      Made && Made->Op == EOp::Addr)
    return entryDesignated(Made->Target, S, Expected, Seen);
  return entryProven(Operand, S, Expected, Seen) ||
         entryDesignated(Operand, S, Expected, Seen);
}

CVerification::CCollection
CVerification::collectionOf(const COperand &Operand) {
  auto Shaped = [&](const Decl *Declared) {
    const FieldDecl *Of = verifiedEntriesOf(declaredAs(Declared));
    const auto *Value = dyn_cast_or_null<ValueDecl>(declaredAs(Declared));
    if (!Of || !Value)
      return false;
    const EEntriesOfShape Shape =
        entriesOfShape(Value->getType(), Of, Context);
    return Shape == EEntriesOfShape::Pointers ||
           Shape == EEntriesOfShape::Intrusive;
  };
  if (Operand.Kind == EOperand::Place || Operand.Kind == EOperand::Object ||
      Operand.Kind == EOperand::Address) {
    // A base of it (a member function of a base called on it) is it.
    unsigned Place = Operand.Id;
    while (!Solver.place(Place).Path.empty() &&
           Solver.place(Place).Path.back().Kind == EStep::Base &&
           Solver.parentOf(Place) >= 0)
      Place = static_cast<unsigned>(Solver.parentOf(Place));
    const Decl *Declared = declarationOf(Place);
    if (!Shaped(Declared))
      return {};
    return {declaredAs(Declared),
            holderPath({EOperand::Place, Place, nullptr})};
  }
  // A conditional of collections annotated with the same member: one, on no
  // path (the old engine's).
  // (Every arm annotated alike, or not annotated: the call on it is a call
  // on the annotated ones, as the old engine judges each arm.)
  if (llvm::SmallVector<COperand, 2> Arms; moveArms(Operand, Arms)) {
    CCollection First;
    for (const COperand &Arm : Arms) {
      // (Of collections of other members too: on no path, nothing proves
      // what is put in it but null, and what it gives is an entry of none.)
      if (const CCollection Each = collectionOf(Arm); !First)
        First = Each;
    }
    if (!First)
      return {};
    return {First.Declared, CPath()};
  }
  const CInstruction *Made = definition(Operand);
  if (!Made)
    return {};
  switch (Made->Op) {
  case EOp::Field:
    if (!Shaped(Made->Declaration))
      return {};
    return {Made->Declaration, objectPath(Made->Target)};
  case EOp::Addr:
  case EOp::Deref:
    // Its address; what a fluent member function's pointer to it points to.
    return collectionOf(Made->Target);
  case EOp::Base:
    return collectionOf(Made->Target);
  case EOp::Call: {
    if (const COperand *Moved = movedArgument(Operand))
      return collectionOf(*Moved);
    // What a member function of it gives back as itself (`operator=`, a
    // fluent member function).
    const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Made->Declaration);
    if (!Method || Method->isStatic() || Made->Operands.empty() ||
        !(Method->getReturnType()->isReferenceType() ||
          Method->getReturnType()->isPointerType()) ||
        Method->getReturnType()->getPointeeType().isConstQualified())
      return {};
    const CCollection Of = collectionOf(Made->Operands[0]);
    const CXXRecordDecl *Given =
        Method->getReturnType()->getPointeeType()->getAsCXXRecordDecl();
    const CXXRecordDecl *Own =
        Of ? cast<ValueDecl>(Of.Declared)
                 ->getType()
                 .getNonReferenceType()
                 ->getAsCXXRecordDecl()
           : nullptr;
    if (!Own || !Given ||
        Own->getCanonicalDecl() != Given->getCanonicalDecl())
      return {};
    return Of;
  }
  default:
    return {};
  }
}

bool CVerification::collectionProven(const COperand &Operand, CState &S,
                                     const CEntryOf &Expected, QualType Own) {
  // One on the same path annotated with the same member.
  if (const CCollection Collection = collectionOf(Operand))
    return verifiedEntriesOf(Collection.Declared) == Expected.Of &&
           samePath(Collection.Holder, Expected.Path, Expected.Of) &&
           givenValue(Operand, S);
  if (const COperand *Moved = movedArgument(Operand))
    return collectionProven(*Moved, S, Expected, Own);
  // A temporary of the collection's own type, by how it was made.
  COperand Object = Operand;
  if (const CInstruction *Made = definition(Operand);
      Made && Made->Op == EOp::Addr)
    Object = Made->Target;
  if ((Object.Kind != EOperand::Place && Object.Kind != EOperand::Object &&
       Object.Kind != EOperand::Address) ||
      Solver.place(Object.Id).Root != ERoot::Temporary ||
      !Solver.place(Object.Id).Path.empty())
    return false;
  const QualType Type = Solver.placeType(Object.Id);
  if (Type.isNull() || Own.isNull() ||
      Type.getCanonicalType().getUnqualifiedType() !=
          Own.getCanonicalType().getUnqualifiedType())
    return false;
  for (const CInstruction *Write : Writes.lookup(Object.Id)) {
    // The zero-initialization before a value-initializing constructor.
    if (Write->Op == EOp::Store && !Write->Operands.empty() &&
        Write->Operands[0].Kind == EOperand::Null)
      continue;
    // A default member initializer of a field of it, applied in braces.
    if (Write->Op == EOp::Default) {
      if (!defaultNull(*Write))
        return false;
      continue;
    }
    if (Write->Op != EOp::Construct ||
        !constructProven(*Write, S, Expected, Own))
      return false;
  }
  // Made by braces (an aggregate): each field written judged by its declared
  // type by the one routine (null of a pointer, a proven entry, a key); a
  // field made by a constructor only when it is given nothing and can't
  // give an element back. Nothing written is empty.
  const CPlace &Temporary = Solver.place(Object.Id);
  for (unsigned Place = 0; Place < IR.Places.size(); ++Place) {
    const CPlace &Part = IR.Places[Place];
    if (Part.Root != ERoot::Temporary || Part.anchorKey() != Temporary.anchorKey() ||
        Part.Context != Temporary.Context || Part.Path.empty())
      continue;
    const auto *Field = Part.Path.back().Kind == EStep::Field
                            ? dyn_cast_or_null<FieldDecl>(
                                  Part.Path.back().Declaration)
                            : nullptr;
    for (const CInstruction *Write : Writes.lookup(Place)) {
      if (!Field)
        return false;
      // Null of any pointer type; anything else made of a callable is a
      // callable written (the collection would run it).
      if (Write->Op == EOp::Store && !Write->Operands.empty() &&
          Write->Operands[0].Kind == EOperand::Null)
        continue;
      if (Types && Types->holdsCallable(Field->getType().getNonReferenceType()))
        return false;
      if (Write->Op == EOp::Default) {
        if (!defaultNull(*Write))
          return false;
        continue;
      }
      if (Write->Op == EOp::Store && !Write->Operands.empty()) {
        if (Write->Operands[0].Kind == EOperand::Null)
          continue;
        if (!argumentOf(Field->getType(), Write->Operands[0], {}, Own, S,
                        Expected)
                 .bProven)
          return false;
        continue;
      }
      llvm::SmallVector<QualType, 4> Elements;
      elementTypesOf(Expected.Of->getType(), Context, Elements);
      if (Write->Op != EOp::Construct || !Write->Operands.empty() ||
          llvm::any_of(Elements, [&](QualType Element) {
            return canGiveBack(Field->getType(), {}, Element);
          }))
        return false;
    }
  }
  return true;
}

bool CVerification::constructProven(const CInstruction &Construct, CState &S,
                                    const CEntryOf &Expected, QualType Own) {
  const auto *Constructor =
      dyn_cast_or_null<CXXConstructorDecl>(Construct.Declaration);
  // Through `using Base::Base`, the base's constructor.
  if (Constructor && Constructor->isInheritingConstructor())
    Constructor = Constructor->getInheritedConstructor().getConstructor();
  if (!Constructor || Construct.Operands.size() > Constructor->getNumParams())
    return false;
  if (Construct.Operands.empty())
    return true;
  // A defaulted argument used isn't nothing written.
  if (llvm::any_of(Construct.Operands, [&](const COperand &Each) {
        return Each.Kind == EOperand::Register && Defaults.contains(Each.Id);
      }))
    return false;
  if (Constructor->isCopyOrMoveConstructor() && Construct.Operands.size() == 1)
    return collectionProven(Construct.Operands[0], S, Expected, Own);
  for (unsigned iOperand = 0; iOperand < Construct.Operands.size();
       ++iOperand) {
    const CArgument Judged = argumentOf(
        Constructor->getParamDecl(iOperand)->getType(),
        Construct.Operands[iOperand],
        iOperand < Construct.OperandOwnTypes.size()
            ? llvm::ArrayRef<QualType>(Construct.OperandOwnTypes[iOperand])
            : llvm::ArrayRef<QualType>(),
        Own, S, Expected);
    if (!Judged.bProven || !Judged.bAsked)
      return false;
  }
  return true;
}

CVerification::CArgument
CVerification::argumentOf(QualType Parameter, const COperand &Operand,
                          llvm::ArrayRef<QualType> Own, QualType Collection,
                          CState &S, const CEntryOf &Expected) {
  CArgument Judged;
  if (Parameter.isNull() || !Types) {
    Judged.bProven = false;
    return Judged;
  }
  const QualType Of = Expected.Of->getType();
  const QualType Referent = Parameter.getNonReferenceType();
  auto ElementOf = [&](QualType Type) {
    return isElementTypeOf(Type, Of, Context);
  };
  // Can it give back an element of Member (§3.4, the parameter's type and the
  // argument's own types)? A Member whose elements can't be told: yes.
  auto GivesBack = [&](QualType Given,
                               llvm::ArrayRef<QualType> GivenOwn) {
    llvm::SmallVector<QualType, 4> Elements;
    elementTypesOf(Of, Context, Elements);
    return Elements.empty() || llvm::any_of(Elements, [&](QualType Element) {
             return canGiveBack(Given, GivenOwn, Element);
           });
  };
  // A callable (of the parameter, or the argument's own type): the
  // collection would run it on its slots; null of one too, as the old engine
  // has it. An
  // element given to a pointer or reference to the element type is judged as
  // an element, whatever its class holds (an entry holding an actor handle,
  // whose class has a call operator), as the old engine has it.
  const bool bElementParameter =
      (Parameter->isPointerType() && ElementOf(Parameter->getPointeeType())) ||
      (Parameter->isReferenceType() && ElementOf(Referent));
  if (!bElementParameter &&
      (Types->holdsCallable(Parameter.getNonReferenceType()) ||
       llvm::any_of(Own, [&](QualType Type) {
         return Types->holdsCallable(Type);
       }))) {
    Judged.bProven = false;
    return Judged;
  }
  if (!Parameter->isReferenceType() && !Parameter->isPointerType() &&
      (isElementTypeOf(Parameter, Collection, Context) ||
       ElementOf(Parameter))) {
    Judged.bByValue = true;
    Judged.bProven = false;
    return Judged;
  }
  auto ElementOrRelated = [&](QualType Type) {
    if (Type.isNull())
      return false;
    if (ElementOf(Type))
      return true;
    llvm::SmallVector<QualType, 4> Elements;
    elementTypesOf(Of, Context, Elements);
    return llvm::any_of(Elements, [&](QualType Element) {
      return Types->relatedTo(Type, Element);
    });
  };
  Judged.bInserts =
      (Parameter->isPointerType() && ElementOf(Parameter->getPointeeType())) ||
      (Parameter->isReferenceType() && ElementOf(Referent)) ||
      (Parameter->isReferenceType() && Referent->isPointerType() &&
       ElementOf(Referent->getPointeeType()));
  // What a pointer or reference argument designates, past the address the
  // IR gives a reference as (made by an instruction, or the address of a
  // static place).
  COperand Designated = Operand;
  if (Parameter->isReferenceType()) {
    if (const CInstruction *Made = definition(Operand);
        Made && Made->Op == EOp::Addr)
      Designated = Made->Target;
    else if (Operand.Kind == EOperand::Address)
      Designated = {EOperand::Place, Operand.Id, nullptr};
  }
  CProofs Seen;
  if ((Parameter->isPointerType() || Parameter->isReferenceType()) &&
      !Judged.bInserts) {
    if (llvm::any_of(Own, [&](QualType Type) {
          return ElementOrRelated(Type->isPointerType()
                                      ? Type->getPointeeType()
                                      : Type.getNonReferenceType());
        })) {
      Judged.bAsked = true;
      const bool bPointer = !Own.empty() && Own.front()->isPointerType();
      Judged.bProven =
          bPointer ? (Parameter->isReferenceType()
                          ? entryLoaded(Designated, S, Expected, Seen)
                          : entryProven(Operand, S, Expected, Seen))
                   : entryDesignated(Designated, S, Expected, Seen);
      return Judged;
    }
  }
  if (Parameter->isPointerType() && ElementOf(Parameter->getPointeeType())) {
    Judged.bAsked = true;
    Judged.bProven = entryProven(Operand, S, Expected, Seen);
  } else if (Parameter->isReferenceType() && Referent->isPointerType() &&
             ElementOf(Referent->getPointeeType())) {
    Judged.bAsked = true;
    Judged.bProven = entryLoaded(Designated, S, Expected, Seen);
  } else if (Parameter->isReferenceType() && ElementOf(Referent)) {
    Judged.bAsked = true;
    Judged.bProven = entryDesignated(Designated, S, Expected, Seen);
  } else if (Referent->isPointerType() ||
             ((Referent->isRecordType() || Referent->isArrayType()) &&
              (isIteratorType(Referent) ||
               GivesBack(Parameter, Own) ||
               Referent.getCanonicalType().getUnqualifiedType() ==
                   Collection.getCanonicalType().getUnqualifiedType()))) {
    // Anything else that can carry entries (that can give an element back,
    // §3.4 canGiveBack: a string holds characters only, CONTRACTS.md §2.3
    // "Usability on real actors", P1a): only a collection on the same path
    // annotated with the same member, or one made empty.
    // (Null too.)
    Judged.bProven = Operand.Kind != EOperand::Null &&
                     collectionProven(Designated, S, Expected, Collection);
  } else {
    // A key: what can't give back an element of Member; given by value or by
    // reference, to const or not (`K &&` of a forwarding reference too):
    // plain data unrelated to the element can't carry one whatever the
    // callee writes into it (CONTRACTS.md §2.3 "Usability on real actors",
    // P1b, settling disagreement 9 as the text has it; a reference to a
    // pointer to the element is judged above, as an element).
    Judged.bProven = !GivesBack(Parameter, Own);
  }
  return Judged;
}

void CVerification::reportAtInstruction(CRowFinding::EKind Kind,
                                        const CInstruction &Instruction,
                                        const NamedDecl *Declared,
                                        EAnnotation Annotation) {
  Declared = dyn_cast_or_null<NamedDecl>(declaredAs(Declared));
  if (!Done.insert({CurrentBlock, CurrentIndex, ~2u, Declared}).second)
    return;
  CRowFinding Finding;
  Finding.Kind = Kind;
  Finding.Annotation = Annotation;
  Finding.At = Instruction.Source;
  Finding.Anchor = Instruction.Anchor;
  Finding.Declared = Declared;
  Report(Finding);
}

const VarDecl *CVerification::rangeForCall(const CInstruction &Call) {
  // The hidden iterator of a range-for is the call's result object, or a
  // pointer result is stored into it.
  auto HiddenOf = [&](const COperand &Into) -> const VarDecl * {
    if (Into.Kind != EOperand::Place ||
        Solver.place(Into.Id).Root != ERoot::Local ||
        !Solver.place(Into.Id).Path.empty())
      return nullptr;
    return IR.RangeLoopVariables.lookup(
        Solver.place(Into.Id).anchorDecl());
  };
  if (Call.Op != EOp::Call)
    return nullptr;
  if (const VarDecl *Loop = HiddenOf(Call.Target))
    return Loop;
  if (Call.Result)
    for (const CUse &Use : RegisterUses.lookup(Call.Result))
      if (const CInstruction &User =
              IR.Blocks[Use.Block].Instructions[Use.Index];
          User.Op == EOp::Store && Use.Operand == 0)
        if (const VarDecl *Loop = HiddenOf(User.Target))
          return Loop;
  return nullptr;
}

bool CVerification::slotOfCall(const COperand &Operand, CCollection &Collection,
                               CEntryOf &Expected) {
  const CInstruction *Made = definition(Operand);
  // Through `*&` of it, the same slot.
  while (Made && Made->Op == EOp::Deref)
    if (const CInstruction *Address = definition(Made->Target);
        Address && Address->Op == EOp::Addr)
      Made = definition(Address->Target);
    else
      break;
  if (!Made || Made->Op != EOp::Call || Made->Operands.empty())
    return false;
  Collection = collectionOf(Made->Operands[0]);
  if (!Collection)
    return false;
  Expected = {verifiedEntriesOf(Collection.Declared), Collection.Holder};
  // A slot by what the call gives, on any object: what is put in it is
  // asked to be an entry on the path the collection is on (none: only null).
  CEntryOf Shape = Expected;
  Shape.Path = thisPath();
  CCollection Anywhere = Collection;
  Anywhere.Holder = Shape.Path;
  return slotShape(*Made, Anywhere, Shape);
}

bool CVerification::defaultNull(const CInstruction &Default) const {
  const CFlowSolver *Solved =
      Solutions && Default.Key ? Solutions->solutionOf(Default.Key) : nullptr;
  if (!Solved && Solutions && Default.Key)
    Solved = Solutions->solutionOfDefault(Default.Declaration, Default.Key);
  if (!Solved)
    return false;
  // Stores of null or a number only: no entry and nothing that can give one
  // (what can't be an entry, as the argument routine's keys).
  for (const CBlock &Block : Solved->ir().Blocks)
    for (const CInstruction &Each : Block.Instructions)
      if (Each.Op == EOp::Store || Each.Op == EOp::Ret) {
        if (Each.Operands.empty() ||
            (Each.Operands[0].Kind != EOperand::Null &&
             Each.Operands[0].Kind != EOperand::Number))
          return false;
      } else if (Each.Op == EOp::Call || Each.Op == EOp::Construct ||
                 Each.Op == EOp::Default || Each.Op == EOp::Unknown ||
                 Each.Op == EOp::MkClosure)
        return false;
  return true;
}

const CInstruction *CVerification::defaultOf(const COperand &Given) const {
  const CInstruction *Made = definition(Given);
  if (Made && Made->Op == EOp::Addr)
    Made = definition(Made->Target);
  return Made && Made->Op == EOp::Default ? Made : nullptr;
}

bool CVerification::defaultArgumentNull(const COperand &Given) {
  const CInstruction *Default = defaultOf(Given);
  const CFlowSolver *Solved = Default && Solutions && Default->Key
                                  ? Solutions->solutionOf(Default->Key)
                                  : nullptr;
  if (!Solved)
    return false;
  bool bReturned = false;
  for (const CBlock &Block : Solved->ir().Blocks)
    for (const CInstruction &Each : Block.Instructions)
      if (Each.Op == EOp::Ret) {
        // Null, or a number (a key; no default can be an entry).
        if (Each.Operands.empty() ||
            (Each.Operands[0].Kind != EOperand::Null &&
             Each.Operands[0].Kind != EOperand::Number))
          return false;
        bReturned = true;
      }
  return bReturned;
}

void CVerification::reportDefault(const COperand &Given,
                                  const NamedDecl *Declared) {
  const CInstruction *Default = defaultOf(Given);
  const CFlowSolver *Solved = Default && Solutions && Default->Key
                                  ? Solutions->solutionOf(Default->Key)
                                  : nullptr;
  CRowFinding Finding;
  Finding.Kind = CRowFinding::EKind::Unproven;
  Finding.Annotation = EAnnotation::ActorEntriesOf;
  Finding.Declared = dyn_cast_or_null<NamedDecl>(declaredAs(Declared));
  // Where it is written (CONTRACTS.md §2.0.2): at its parameter.
  Finding.Anchor = Default && Default->Declaration
                       ? Default->Declaration->getLocation()
                   : Default ? Default->Anchor
                             : SourceLocation();
  (void)Solved;
  if (!Done.insert({CurrentBlock, CurrentIndex, ~3u, Finding.Declared}).second)
    return;
  Report(Finding);
}

bool CVerification::pathMade(const COperand &Operand, CState &S) {
  if (Operand.Kind == EOperand::Place || Operand.Kind == EOperand::Object ||
      Operand.Kind == EOperand::Address)
    return Solver.hasItsValue(S, Operand.Id);
  const CInstruction *Made = definition(Operand);
  if (!Made)
    return true;
  switch (Made->Op) {
  case EOp::Field:
  case EOp::Base:
    return pathMade(Made->Target, S);
  case EOp::Deref:
  case EOp::Pointer:
    return pathMade(Made->Op == EOp::Pointer && !Made->Operands.empty()
                        ? Made->Operands[0]
                        : Made->Target,
                    S);
  case EOp::Load:
    return givenValue(Made->Target, S) && pathMade(Made->Target, S);
  case EOp::Call:
    return Made->Operands.empty() ||
           (givenValue(Made->Operands[0], S) &&
            pathMade(Made->Operands[0], S));
  default:
    return true;
  }
}

std::optional<CVerification::CPart> CVerification::partOf(unsigned Place) {
  const CPlace &Made = Solver.place(Place);
  // The innermost annotated collection on the path with a member step after
  // it (a base of it is it).
  for (size_t iStep = Made.Path.size(); iStep-- > 1;) {
    const CStep &Step = Made.Path[iStep - 1];
    if (Step.Kind != EStep::Field ||
        llvm::none_of(llvm::ArrayRef<CStep>(Made.Path).drop_front(iStep),
                      [](const CStep &After) {
                        return After.Kind != EStep::Base;
                      }))
      continue;
    unsigned Prefix = Place;
    for (size_t Up = Made.Path.size(); Up > iStep; --Up)
      Prefix = static_cast<unsigned>(Solver.parentOf(Prefix));
    const CCollection Collection =
        collectionOf({EOperand::Place, Prefix, nullptr});
    if (!Collection)
      continue;
    const auto *Field =
        Made.Path.back().Kind == EStep::Field
            ? dyn_cast_or_null<FieldDecl>(Made.Path.back().Declaration)
            : nullptr;
    return CPart{Collection, Field};
  }
  return std::nullopt;
}

void CVerification::collectionParts(const CInstruction &Instruction,
                                    CState &S) {
  if (entriesExcluded(IR.Owner) ||
      !hasRow(Rows, EAnnotation::ActorEntriesOf, ECell::Sink,
              ESite::CollectionConstruct))
    return;
  // A data member of it named by a step.
  if (Instruction.Op == EOp::Field)
    if (const CCollection Collection = collectionOf(Instruction.Target)) {
      reportAtInstruction(CRowFinding::EKind::Unfollowed, Instruction,
                          dyn_cast<NamedDecl>(Collection.Declared));
      return;
    }
  auto Places = [&](const COperand &Operand) {
    return Operand.Kind == EOperand::Place ||
           Operand.Kind == EOperand::Address ||
           Operand.Kind == EOperand::Object;
  };
  // Its initialization by braces: each part made judged by its declared type.
  if (Places(Instruction.Target))
    if (const std::optional<CPart> Part = partOf(Instruction.Target.Id)) {
      const auto *Declared = dyn_cast<NamedDecl>(Part->Collection.Declared);
      const CEntryOf Expected{verifiedEntriesOf(Part->Collection.Declared),
                              Part->Collection.Holder};
      const QualType Own = cast<ValueDecl>(Part->Collection.Declared)
                               ->getType()
                               .getNonReferenceType();
      const bool bInit =
          (Instruction.Op == EOp::Store &&
           static_cast<EStore>(Instruction.Kind) != EStore::Assign) ||
          Instruction.Op == EOp::Construct || Instruction.Op == EOp::Default;
      if (!bInit || !Part->Field) {
        reportAtInstruction(CRowFinding::EKind::Unfollowed, Instruction,
                            Declared);
        return;
      }
      bool bProven = true;
      if (!(Instruction.Op == EOp::Store && !Instruction.Operands.empty() &&
            Instruction.Operands[0].Kind == EOperand::Null) &&
          Types &&
          Types->holdsCallable(Part->Field->getType().getNonReferenceType()))
        bProven = false;
      else if (Instruction.Op == EOp::Store && !Instruction.Operands.empty())
        bProven = Instruction.Operands[0].Kind == EOperand::Null ||
                  argumentOf(Part->Field->getType(), Instruction.Operands[0],
                             {}, Own, S, Expected)
                      .bProven;
      else if (Instruction.Op == EOp::Default)
        bProven = defaultNull(Instruction);
      else if (Instruction.Op == EOp::Construct) {
        llvm::SmallVector<QualType, 4> Elements;
        elementTypesOf(Expected.Of->getType(), Context, Elements);
        bProven = Instruction.Operands.empty() &&
                  llvm::none_of(Elements, [&](QualType Element) {
                    return canGiveBack(Part->Field->getType(), {}, Element);
                  });
      }
      if (!bProven)
        report(CRowFinding::EKind::Unproven, Instruction, 0, Declared);
      return;
    }
  // A default member initializer of a member of it, applied to it in braces.
  if (Instruction.Op == EOp::Default && !Instruction.Operands.empty() &&
      Places(Instruction.Operands[0]))
    if (const CCollection Whole = collectionOf(
            {EOperand::Place, Instruction.Operands[0].Id, nullptr})) {
      if (!defaultNull(Instruction))
        report(CRowFinding::EKind::Unproven, Instruction, 0,
               dyn_cast<NamedDecl>(Whole.Declared));
      return;
    }
  // A default member initializer applied to a part: what it gives.
  if (Instruction.Op == EOp::Default && !Instruction.Operands.empty() &&
      Places(Instruction.Operands[0]))
    if (const std::optional<CPart> Part = partOf(Instruction.Operands[0].Id)) {
      if (!defaultNull(Instruction))
        report(CRowFinding::EKind::Unproven, Instruction, 0,
               dyn_cast<NamedDecl>(Part->Collection.Declared));
      return;
    }
  // Read or given: a part named anywhere else.
  for (const COperand &Operand : Instruction.Operands)
    if (Places(Operand))
      if (const std::optional<CPart> Part = partOf(Operand.Id)) {
        reportAtInstruction(CRowFinding::EKind::Unfollowed, Instruction,
                            dyn_cast<NamedDecl>(Part->Collection.Declared));
        return;
      }
}

bool CVerification::rangeElement(unsigned Place, const CEntryOf &Expected,
                                 bool bLoaded, CState &S) {
  const auto *Loop = dyn_cast_or_null<VarDecl>(declarationOf(Place));
  if (!Loop || !Expected.Of)
    return false;
  // Its hidden iterators, each made by a call on what is asked.
  bool bMember = true, bCollection = true, bAny = false, bIteratorForm = false;
  QualType CollectionType;
  for (const auto &[Hidden, Variable] : IR.RangeLoopVariables) {
    if (Variable != Loop)
      continue;
    std::optional<unsigned> HiddenPlace;
    for (unsigned Each = 0; Each < IR.Places.size(); ++Each)
      if (IR.Places[Each].Root == ERoot::Local &&
          IR.Places[Each].anchorKey() == Hidden && IR.Places[Each].Path.empty())
        HiddenPlace = Each;
    if (!HiddenPlace)
      return false;
    for (const CInstruction *Write : Writes.lookup(*HiddenPlace)) {
      // Its steps (`++__begin`, the language's: nothing else can name it).
      if (Write->Op == EOp::Store &&
          static_cast<EStore>(Write->Kind) == EStore::Assign)
        continue;
      const CInstruction *Call = Write;
      if (Write->Op == EOp::Store && !Write->Operands.empty())
        Call = definition(Write->Operands[0]);
      // What it ranges over has its value.
      if (!Call || Call->Op != EOp::Call || Call->Operands.empty() ||
          !givenValue(Call->Operands[0], S) || !pathMade(Call->Operands[0], S))
        return false;
      // Of a free `begin` / `end`, a pointer into what it ranges over (the
      // real TCVector's), or what it ranges over's own iterator form (the
      // real TCMap's `f_GetIterator()`, through `begin(&&)`, an end sentinel
      // of its own): of Member a declared owner (P4a) by reference, of a
      // collection annotated alike of the pointer form by value (P4b),
      // below; anything else (the old engine's rule) nothing.
      if (const auto *Free = dyn_cast_or_null<FunctionDecl>(Call->Declaration);
          Free && !onObject(dyn_cast<CXXMethodDecl>(Free)) &&
          !Free->getReturnType()->isPointerType()) {
        // (The `end` is only compared with the `begin`: never dereferenced.)
        const QualType Ranged =
            Free->getNumParams() ? Free->getParamDecl(0)->getType()
                                 : QualType();
        const bool bEnd = Free->getIdentifier() && Free->getName() == "end";
        if (Ranged.isNull() || !Free->getReturnType()->isRecordType() ||
            (!bEnd && !isEntryOfOwnerType(Free->getReturnType(),
                                          Ranged.getNonReferenceType(),
                                          Context)))
          return false;
        bIteratorForm = true;
      }
      // (Given by reference to a free `begin(&&)` that gives its own
      // iterator form: the place it names. A free `begin` that gives a
      // pointer is no range over Member, as before: nothing says the pointer
      // is into it, round322-verify:144.)
      const COperand Ranged = bIteratorForm &&
                                      Call->Operands[0].Kind ==
                                          EOperand::Address
                                  ? COperand{EOperand::Place,
                                             Call->Operands[0].Id, nullptr}
                                  : Call->Operands[0];
      bMember = bMember &&
                objectPath(Ranged) == member(Expected.Path, Expected.Of);
      const CCollection Collection = collectionOf(Call->Operands[0]);
      bCollection = bCollection && Collection &&
                    verifiedEntriesOf(Collection.Declared) == Expected.Of &&
                    samePath(Collection.Holder, Expected.Path, Expected.Of);
      if (Collection)
        CollectionType = cast<ValueDecl>(Collection.Declared)
                             ->getType()
                             .getNonReferenceType();
      bAny = true;
    }
  }
  const QualType Type = Loop->getType();
  const QualType Of = Expected.Of->getType();
  if (bIteratorForm) {
    bMember = bMember && ownedMember(Expected);
    bCollection = bCollection && bLoaded && !CollectionType.isNull() &&
                  entriesOfShape(CollectionType, Expected.Of, Context) ==
                      EEntriesOfShape::Pointers &&
                  !removesFromMember(Expected);
  }
  if (!bAny || (!bMember && !bCollection))
    return false;
  // By reference, an element of Member or of a collection of the intrusive
  // form; by value, of a collection of pointers, the stored pointer.
  if (!bLoaded)
    return Type->isReferenceType() &&
           isElementTypeOf(Type.getNonReferenceType(), Of, Context);
  return bCollection && !Type->isReferenceType() && Type->isPointerType() &&
         isElementTypeOf(Type->getPointeeType(), Of, Context);
}

/// Whether every use of \p Instruction's result, through a conditional, its
/// address and its dereference again, is one \p Allowed takes (a written
/// conditional's result as a store's destination, and anything but a load or
/// a store through `*&`, never).
bool CVerification::usedOnlyAs(
    const CInstruction &Instruction,
    llvm::function_ref<bool(const CInstruction &User, unsigned iOperand)>
        Allowed) {
  struct CWork {
    unsigned Register;
    bool bConditional;
    bool bAddress;
    bool bDereferencedAgain;
  };
  llvm::SmallVector<CWork, 2> Work;
  if (Instruction.Result)
    Work.push_back({Instruction.Result, false, false, false});
  llvm::DenseSet<unsigned> Seen;
  while (!Work.empty()) {
    const CWork Each = Work.pop_back_val();
    if (!Seen.insert(Each.Register).second)
      continue;
    for (const CUse &Use : RegisterUses.lookup(Each.Register)) {
      const CInstruction &User = IR.Blocks[Use.Block].Instructions[Use.Index];
      if (((User.Op == EOp::Addr || User.Op == EOp::Deref) &&
               Use.Operand == TargetOperand ||
           User.Op == EOp::Move) &&
          User.Result) {
        Work.push_back({User.Result,
                        Each.bConditional || User.Op == EOp::Move,
                        User.Op == EOp::Addr,
                        Each.bDereferencedAgain ||
                            (Each.bAddress && User.Op == EOp::Deref)});
        continue;
      }
      if (Each.bConditional && User.Op == EOp::Store &&
          Use.Operand == TargetOperand)
        return false;
      if (Each.bDereferencedAgain &&
          !((User.Op == EOp::Load || User.Op == EOp::Store) &&
            Use.Operand == TargetOperand))
        return false;
      if (!Allowed(User, Use.Operand))
        return false;
    }
  }
  return true;
}

void CVerification::collectionCall(const CInstruction &Instruction,
                                   CState &S) {
  const auto *Callee = dyn_cast_or_null<FunctionDecl>(Instruction.Declaration);
  if (entriesExcluded(IR.Owner))
    return;
  // A construction of an annotated collection, or a call that makes one (a
  // result object, whatever the callee): made empty, a copy or move of one
  // proven, or from proven entries.
  if (const CCollection Made = collectionOf(Instruction.Target);
      Made && (Instruction.Op == EOp::Construct ||
               Instruction.Target.Kind == EOperand::Place ||
               Instruction.Target.Kind == EOperand::Object)) {
    if (!hasRow(Rows, EAnnotation::ActorEntriesOf, ECell::Sink,
                ESite::CollectionConstruct))
      return;
    const CEntryOf Expected{verifiedEntriesOf(Made.Declared), Made.Holder};
    const QualType Own =
        cast<ValueDecl>(Made.Declared)->getType().getNonReferenceType();
    if (Instruction.Op != EOp::Construct ||
        !constructProven(Instruction, S, Expected, Own))
      reportAtInstruction(CRowFinding::EKind::Unproven, Instruction,
                          dyn_cast<NamedDecl>(Made.Declared));
    return;
  }
  if (!Callee)
    return;
  const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
  // On it: a member function, or the free `begin` / `end` of a range-for
  // given it first (the real containers' `begin(tf_CContainer &&)`).
  if (Instruction.Op != EOp::Call || Instruction.Operands.empty() ||
      (!onObject(Method) && !rangeForCall(Instruction)))
    return;
  const unsigned Shift = onObject(Method) ? objectShift(Method) : 0;
  const CCollection Collection = collectionOf(Instruction.Operands[0]);
  // (A const member function declared DMibCastsAwayConst: as its non-const
  // signature would be, its own const form its twin: fix list 5, FP-1.)
  const bool bCastsAway = castsAwayObjectCall(Instruction);
  if (!Collection || (onObject(Method) && constObject(Method) && !bCastsAway) ||
      !hasRow(Rows, EAnnotation::ActorEntriesOf, ECell::Sink,
              ESite::CollectionCall))
    return;
  const auto *Declared = dyn_cast<NamedDecl>(Collection.Declared);
  const CEntryOf Expected{verifiedEntriesOf(Collection.Declared),
                          Collection.Holder};
  const QualType Type =
      cast<ValueDecl>(Collection.Declared)->getType().getNonReferenceType();
  const QualType Of = Expected.Of->getType();
  auto ElementOf = [&](QualType Each) {
    return isElementTypeOf(Each, Of, Context);
  };
  // The `begin` and `end` of a range-for over it: only with the loop
  // variable holding by value what it stores.
  if (const VarDecl *RangeLoop = rangeForCall(Instruction)) {
    const QualType Held = RangeLoop->getType().getCanonicalType();
    if (RangeLoop->getType()->isReferenceType() ||
        !(ElementOf(Held) ||
          (Held->isPointerType() && ElementOf(Held->getPointeeType()))))
      report(CRowFinding::EKind::Unfollowed, Instruction, 0, Declared);
    return;
  }
  // Replaced whole: from one on the same path annotated alike, or one made
  // empty.
  if (Method->getOverloadedOperator() == OO_Equal ||
      Method->isCopyAssignmentOperator() || Method->isMoveAssignmentOperator()) {
    if (Instruction.Operands.size() >= 2 &&
        hasRow(Rows, EAnnotation::ActorEntriesOf, ECell::Sink,
               ESite::CollectionAssign) &&
        !collectionProven(Instruction.Operands.back(), S, Expected, Type))
      report(CRowFinding::EKind::Unproven, Instruction,
             Instruction.Operands.size() - 1, Declared);
  } else {
    // Every argument by the one routine; only an insert given entries, a
    // removal or an accessor with a const twin.
    bool bInserts = false;
    for (unsigned iOperand = 1; iOperand < Instruction.Operands.size();
         ++iOperand) {
      const llvm::ArrayRef<QualType> Own =
          iOperand < Instruction.OperandOwnTypes.size()
              ? llvm::ArrayRef<QualType>(Instruction.OperandOwnTypes[iOperand])
              : llvm::ArrayRef<QualType>();
      // Past the parameters of a C-variadic one, by its own type.
      const QualType Parameter =
          iOperand - Shift < Method->getNumParams()
              ? Method->getParamDecl(iOperand - Shift)->getType()
          : Own.empty() ? QualType()
                        : Own.front();
      // A default argument: what its root gives (written where it is
      // declared, judged here as the argument of a call on the collection).
      if (const COperand &Given = Instruction.Operands[iOperand];
          Given.Kind == EOperand::Register && Defaults.contains(Given.Id)) {
        // (Of a parameter that can't carry an entry, a key, nothing.)
        llvm::SmallVector<QualType, 4> Elements;
        elementTypesOf(Of, Context, Elements);
        const bool bKey =
            !Parameter.isNull() &&
            !Parameter.getNonReferenceType()->isPointerType() &&
            !Elements.empty() && llvm::none_of(Elements, [&](QualType Element) {
              return canGiveBack(Parameter, {}, Element);
            });
        if (!bKey && !defaultArgumentNull(Given))
          reportDefault(Given, Declared);
        // Of a parameter declared a pointer or reference to the element (or
        // a reference to such a pointer), still an insert.
        const QualType Referent = Parameter.isNull()
                                      ? QualType()
                                      : Parameter.getNonReferenceType();
        bInserts =
            bInserts ||
            (!Parameter.isNull() &&
             ((Parameter->isPointerType() &&
               ElementOf(Parameter->getPointeeType())) ||
              (Parameter->isReferenceType() && ElementOf(Referent)) ||
              (Parameter->isReferenceType() && Referent->isPointerType() &&
               ElementOf(Referent->getPointeeType()))));
        continue;
      }
      const CArgument Judged = argumentOf(
          Parameter, Instruction.Operands[iOperand], Own, Type, S, Expected);
      if (Judged.bByValue)
        report(CRowFinding::EKind::Unfollowed, Instruction, iOperand,
               Declared);
      else if (!Judged.bProven)
        report(CRowFinding::EKind::Unproven, Instruction, iOperand, Declared);
      bInserts = bInserts || Judged.bByValue ||
                 (Judged.bAsked && Judged.bInserts);
    }
    if (!bInserts &&
        !(Method->getIdentifier() &&
          matchesNamePattern(identifierTextOf(Method),
                             vocabulary().RemovingMethods.names())) &&
        !constTwin(Method, Context) && !bCastsAway) {
      reportAtInstruction(CRowFinding::EKind::Unfollowed, Instruction,
                          Declared);
      return;
    }
  }
  // What it gives back: nothing, a number, a stored pointer or a reference
  // to an element; a reference to a slot used at once; itself, used as a
  // collection; anything else is a view of it.
  const QualType Result = Method->getReturnType();
  const QualType Referent = Result.getNonReferenceType();
  if (Result->isVoidType() || Result->isArithmeticType() ||
      Result->isEnumeralType())
    return;
  if ((Result->isPointerType() && ElementOf(Result->getPointeeType())) ||
      (Result->isReferenceType() && ElementOf(Referent)))
    return;
  // The register a reference or pointer result is given in, and its uses.
  // (Through its address: a reference bound to it is given its address.
  // Through a conditional it is only read: written through one, what is put
  // in it can't be told.)
  // (Its address made const at once is const; through its address taken and
  // dereferenced again, `*&`, it is only loaded or assigned: made const
  // there, a `const_cast` of what was made const could change it, and the
  // old engine reports the address. A reference bound to it is given its
  // address, not dereferenced again.)
  auto UsedOnlyAs = [&](llvm::function_ref<bool(const CInstruction &User,
                                                unsigned iOperand)>
                            Allowed) { return usedOnlyAs(Instruction, Allowed); };
  // A reference to a slot: a view of it formed where the call is, const only
  // by the old engine's condition there (ConstResultBit, CONTRACTS.md §2.5.0,
  // 2026-12-03); else consumed on the spot (loaded, tested, discarded, a
  // store's destination) or reported at the call.
  if (Result->isReferenceType() && Referent->isPointerType() &&
      ElementOf(Referent->getPointeeType())) {
    if ((Instruction.ConstViews >> ConstResultBit) & 1)
      return;
    llvm::SmallVector<std::pair<const char *, const Stmt *>, 2> Consumed;
    if (!UsedOnlyAs([&](const CInstruction &User, unsigned iOperand) {
          const char *How = nullptr;
          if (User.Op == EOp::Load && iOperand == TargetOperand)
            How = "loaded";
          else if (User.Op == EOp::Store && iOperand == TargetOperand)
            How = "a store's destination";
          else if (User.Op == EOp::Compute &&
                   static_cast<ECompute>(User.Kind) != ECompute::Other)
            How = "tested";
          if (How)
            Consumed.push_back({How, User.Source});
          return How != nullptr;
        })) {
      reportAtInstruction(CRowFinding::EKind::Unfollowed, Instruction,
                          Declared);
      return;
    }
    if (Credits && Credits->bListViews) {
      // No use: listed only where that view itself is what a cast to `void`
      // discards (else it is judged where it goes, as a static's initializer).
      if (Consumed.empty() &&
          ((Instruction.ConstViews >> DiscardedResultBit) & 1))
        Consumed.push_back({"discarded", Instruction.Source});
      for (const auto &[How, At] : Consumed) {
        CRowFinding Finding;
        Finding.Kind = CRowFinding::EKind::Consumed;
        Finding.Annotation = EAnnotation::ActorEntriesOf;
        Finding.At = At ? At : Instruction.Source;
        Finding.Anchor = Instruction.Anchor;
        Finding.Declared = Declared;
        Finding.Consumption = How;
        Report(Finding);
      }
    }
    return;
  }
  if (Result->isPointerType() && Result->getPointeeType()->isPointerType() &&
      Result->getPointeeType().isConstQualified() &&
      ElementOf(Result->getPointeeType()->getPointeeType())) {
    // Loaded at once, or assigned (judged at the store: SlotResult); or made
    // const: bound to a reference to const, given to a parameter that is
    // one.
    auto ConstReference = [](QualType Type) {
      return !Type.isNull() && Type->isReferenceType() &&
             Type.getNonReferenceType().isConstQualified();
    };
    if (!UsedOnlyAs([&](const CInstruction &User, unsigned iOperand) {
          if ((User.Op == EOp::Load || User.Op == EOp::Store) &&
              iOperand == TargetOperand)
            return true;
          // Its address made a pointer to const.
          if (User.Op == EOp::Pointer &&
              static_cast<EPointer>(User.Kind) == EPointer::Const)
            return true;
          if (User.Op == EOp::Store && iOperand == 0 &&
              static_cast<EStore>(User.Kind) == EStore::Bind &&
              User.Target.Kind == EOperand::Place)
            return ConstReference(Solver.placeType(User.Target.Id));
          const auto *Callee =
              dyn_cast_or_null<FunctionDecl>(User.Declaration);
          const auto *Called = dyn_cast_or_null<CXXMethodDecl>(Callee);
          const unsigned Shift =
              User.Op == EOp::Call && Called &&
                      Called->isImplicitObjectMemberFunction() &&
                      !isa<CXXConstructorDecl>(Called)
                  ? 1
                  : 0;
          return (User.Op == EOp::Call || User.Op == EOp::Construct) &&
                 Callee && iOperand != TargetOperand && iOperand >= Shift &&
                 iOperand - Shift < Callee->getNumParams() &&
                 ConstReference(
                     Callee->getParamDecl(iOperand - Shift)->getType());
        }))
      reportAtInstruction(CRowFinding::EKind::Unfollowed, Instruction,
                          Declared);
    return;
  }
  // Itself (`operator=`, a fluent member function): a use of it, judged as
  // one where it is called on again.
  if ((Result->isReferenceType() || Result->isPointerType()) &&
      !Result->getPointeeType().isConstQualified() &&
      Result->getPointeeType()->getAsCXXRecordDecl() &&
      Type->getAsCXXRecordDecl() &&
      Result->getPointeeType()->getAsCXXRecordDecl()->getCanonicalDecl() ==
          Type->getAsCXXRecordDecl()->getCanonicalDecl()) {
    if (!UsedOnlyAs([&](const CInstruction &User, unsigned iOperand) {
          // Called on again: the object of a member function of it; or made
          // const, given to a parameter that is a reference to const.
          const auto *Called =
              dyn_cast_or_null<CXXMethodDecl>(User.Declaration);
          const bool bObject = Called &&
                               Called->isImplicitObjectMemberFunction() &&
                               !isa<CXXConstructorDecl>(Called);
          if (User.Op == EOp::Call && iOperand == 0 && bObject)
            return true;
          const auto *Callee =
              dyn_cast_or_null<FunctionDecl>(User.Declaration);
          const unsigned Shift = User.Op == EOp::Call && bObject ? 1 : 0;
          return (User.Op == EOp::Call || User.Op == EOp::Construct) &&
                 Callee && iOperand != TargetOperand && iOperand >= Shift &&
                 iOperand - Shift < Callee->getNumParams() &&
                 Callee->getParamDecl(iOperand - Shift)
                     ->getType()
                     ->isReferenceType() &&
                 Callee->getParamDecl(iOperand - Shift)
                     ->getType()
                     .getNonReferenceType()
                     .isConstQualified();
        }))
      reportAtInstruction(CRowFinding::EKind::Unfollowed, Instruction,
                          Declared);
    return;
  }
  reportAtInstruction(CRowFinding::EKind::Unfollowed, Instruction, Declared);
}

void CVerification::outside() {
  // The bindings of folded local references: a view formed where each is
  // written, a leaving unless the old engine's condition makes it const
  // (CONTRACTS.md §2.5.0, 2026-12-03); the discards, consumed on the spot.
  {
    for (unsigned i = 0; i < IR.Bindings.size(); ++i) {
      const CDiscard &Binding = IR.Bindings[i];
      if (Binding.bConst)
        continue;
      CInstruction Pseudo;
      Pseudo.Op = EOp::Store;
      Pseudo.Source = Binding.Source;
      Pseudo.OperandSources.push_back(Binding.Source);
      Pseudo.Operands.push_back(Binding.Value);
      // A folded reference is bound to the address of a place (before the
      // solver has its places: the IR's).
      llvm::SmallVector<const Decl *, 1> Slots;
      if (Binding.Value.Kind == EOperand::Address &&
          Binding.Value.Id < IR.Places.size())
        if (const Decl *Declared = declarationNamed(IR.Places[Binding.Value.Id]))
          Slots.push_back(Declared);
      CurrentBlock = ~0u;
      CurrentIndex = i;
      for (const Decl *Declared : Slots)
        for (const CRow &Row : Rows)
          if (Row.Cell == ECell::Leaving &&
              Row.Site == ESite::MutableViewEscapes &&
              carries(Declared, Row.Annotation) &&
              !(Row.Annotation == EAnnotation::ActorEntriesOf &&
                entriesExcluded(IR.Owner)))
            report(CRowFinding::EKind::Unfollowed, Pseudo, 0,
                   dyn_cast<NamedDecl>(Declared));
    }
    if (Credits && Credits->bListViews)
      for (const CDiscard &Discard : IR.Discards)
        for (const CRow &Row : Rows)
          if (Row.Cell == ECell::Leaving &&
              Row.Site == ESite::MutableViewEscapes &&
              carries(Discard.Declared, Row.Annotation)) {
            CRowFinding Finding;
            Finding.Kind = CRowFinding::EKind::Consumed;
            Finding.Annotation = Row.Annotation;
            Finding.At = Discard.Source;
            Finding.Declared = Discard.Declared;
            Finding.Consumption = "discarded";
            Report(Finding);
          }
  }
}

std::optional<CVerification::CAccess>
CVerification::accessOf(const COperand &Operand, int Depth) const {
  if (Depth > 32)
    return std::nullopt;
  auto FromPlace = [&](unsigned Id, bool bAddress) -> std::optional<CAccess> {
    if (Id >= IR.Places.size())
      return std::nullopt;
    const CPlace &Named = IR.Places[Id];
    CAccess Made;
    Made.Root = Named.Root;
    Made.Anchor = Named.anchorKey();
    Made.Context = Named.Context;
    for (const CStep &Step : Named.Path) {
      if (Step.Kind == EStep::Any ||
          (Step.Kind == EStep::Element && Step.Index < 0))
        return std::nullopt;
      Made.Steps.push_back(
          {static_cast<int>(Step.Kind), Step.Declaration, Step.Index});
    }
    if (bAddress)
      Made.Steps.push_back({CAccess::Addr, nullptr, 0});
    return Made;
  };
  switch (Operand.Kind) {
  case EOperand::Place:
  case EOperand::Object:
    return FromPlace(Operand.Id, false);
  case EOperand::Address:
    return FromPlace(Operand.Id, true);
  case EOperand::Register:
    break;
  case EOperand::None:
  case EOperand::Null:
  case EOperand::Function:
  case EOperand::Number:
  case EOperand::Unknown:
    return std::nullopt;
  }
  const CInstruction *Made = definition(Operand);
  if (!Made)
    return std::nullopt;
  const COperand Base = stepBase(*Made);
  std::optional<CAccess> Of;
  switch (Made->Op) {
  case EOp::Field:
  case EOp::Base:
  case EOp::Element:
    // A constant index only.
    if (!Made->Operands.empty() ||
        (Made->Op == EOp::Element && Made->Index < 0))
      return std::nullopt;
    if ((Of = accessOf(Base, Depth + 1)))
      Of->Steps.push_back({static_cast<int>(Made->Op == EOp::Field  ? EStep::Field
                                           : Made->Op == EOp::Base ? EStep::Base
                                                                   : EStep::Element),
                           Made->Declaration, Made->Index});
    return Of;
  case EOp::Deref:
  case EOp::Load:
  case EOp::Addr:
    if (!(Of = accessOf(Base, Depth + 1)))
      return std::nullopt;
    // `addr` of a `deref` is the pointer it dereferences.
    if (Made->Op == EOp::Addr && !Of->Steps.empty() &&
        std::get<0>(Of->Steps.back()) == CAccess::Deref) {
      Of->Steps.pop_back();
      return Of;
    }
    if (Made->Op == EOp::Load && Base.Kind == EOperand::Place)
      Of->Slots.push_back(Base.Id);
    Of->Steps.push_back({Made->Op == EOp::Load    ? CAccess::Load
                         : Made->Op == EOp::Deref ? CAccess::Deref
                                                  : CAccess::Addr,
                         nullptr, 0});
    return Of;
  // A conversion that keeps designating the same object.
  case EOp::Pointer:
    switch (static_cast<EPointer>(Made->Kind)) {
    case EPointer::Base:
    case EPointer::Derived:
    case EPointer::Const:
      return accessOf(Base, Depth + 1);
    case EPointer::Bits:
    case EPointer::Unconst:
    case EPointer::FromInt:
    case EPointer::ToInt:
    case EPointer::Dynamic:
    case EPointer::OrNull:
      return std::nullopt;
    }
    return std::nullopt;
  case EOp::Store:
  case EOp::Call:
  case EOp::Construct:
  case EOp::PtrAdd:
  case EOp::Compute:
  case EOp::Move:
  case EOp::MkClosure:
  case EOp::Suspend:
  case EOp::Ret:
  case EOp::Coret:
  case EOp::RampRet:
  case EOp::Throw:
  case EOp::InitDone:
  case EOp::Decl:
  case EOp::Ends:
  case EOp::Unwound:
  case EOp::EndLife:
  case EOp::Param:
  case EOp::CatchParam:
  case EOp::FormFn:
  case EOp::Default:
  case EOp::Point:
  case EOp::Unknown:
    return std::nullopt;
  }
  return std::nullopt;
}

bool CVerification::lookedUpInStep(const COperand &Value, unsigned iBlock,
                                   unsigned iIndex) {
  // Where each instruction is.
  llvm::DenseMap<const CInstruction *, std::pair<unsigned, unsigned>> At;
  for (unsigned b = 0; b < IR.Blocks.size(); ++b)
    for (unsigned i = 0; i < IR.Blocks[b].Instructions.size(); ++i)
      At[&IR.Blocks[b].Instructions[i]] = {b, i};
  // The instructions that make the value.
  llvm::SmallVector<const CInstruction *, 4> Makers;
  llvm::DenseSet<unsigned> SeenRegisters, SeenLocals;
  llvm::SmallVector<COperand, 4> Work{Value};
  while (!Work.empty()) {
    const COperand Each = Work.pop_back_val();
    switch (Each.Kind) {
    case EOperand::Null:
    case EOperand::Number:
    case EOperand::None:
      continue;
    case EOperand::Place:
    case EOperand::Address:
    case EOperand::Object:
    case EOperand::Function:
    case EOperand::Unknown:
      return false;
    case EOperand::Register:
      break;
    }
    if (!SeenRegisters.insert(Each.Id).second)
      continue;
    const CInstruction *Made = definition(Each);
    if (!Made)
      return false;
    switch (Made->Op) {
    // Of a local whose address is never taken, every store into it.
    case EOp::Load:
      if (Made->Target.Kind == EOperand::Place &&
          Made->Target.Id < IR.Places.size() &&
          IR.Places[Made->Target.Id].Root == ERoot::Local &&
          IR.Places[Made->Target.Id].Path.empty() &&
          Solver.isExact(Made->Target.Id)) {
        if (!SeenLocals.insert(Made->Target.Id).second)
          continue;
        for (const CBlock &Block : IR.Blocks)
          for (const CInstruction &Store : Block.Instructions)
            if (Store.Op == EOp::Store && Store.Target == Made->Target &&
                Store.Operands.size() == 1)
              Work.push_back(Store.Operands[0]);
        continue;
      }
      // A load of memory: made where it is loaded.
      Makers.push_back(Made);
      continue;
    case EOp::Call:
    case EOp::Construct:
      Makers.push_back(Made);
      continue;
    case EOp::Pointer:
    case EOp::Addr:
    case EOp::Deref:
    case EOp::Field:
    case EOp::Base:
    case EOp::Element:
      if (Made->Target)
        Work.push_back(Made->Target);
      else if (!Made->Operands.empty())
        Work.push_back(Made->Operands[0]);
      continue;
    case EOp::Move:
      for (const COperand &Arm : Made->Operands)
        Work.push_back(Arm);
      continue;
    case EOp::Store:
    case EOp::PtrAdd:
    case EOp::Compute:
    case EOp::MkClosure:
    case EOp::Suspend:
    case EOp::Ret:
    case EOp::Coret:
    case EOp::RampRet:
    case EOp::Throw:
    case EOp::InitDone:
    case EOp::Decl:
    case EOp::Ends:
    case EOp::Unwound:
    case EOp::EndLife:
    case EOp::Param:
    case EOp::CatchParam:
    case EOp::FormFn:
    case EOp::Default:
    case EOp::Point:
    case EOp::Unknown:
      return false;
    }
  }
  // From each maker to the instruction: no way that suspends before it.
  for (const CInstruction *Maker : Makers) {
    const auto Where = At.find(Maker);
    if (Where == At.end())
      return false;
    const auto [mBlock, mIndex] = Where->second;
    // (block, index, suspended)
    llvm::DenseSet<std::tuple<unsigned, unsigned, unsigned>> Seen;
    llvm::SmallVector<std::tuple<unsigned, unsigned, unsigned>, 16> Walk;
    auto Push = [&](unsigned b, unsigned i, unsigned bSuspended) {
      const CBlock &Block = IR.Blocks[b];
      if (i < Block.Instructions.size()) {
        Walk.push_back({b, i, bSuspended});
        return;
      }
      for (const CEdge &Edge : Block.Successors)
        Walk.push_back({Edge.Block, 0, bSuspended});
    };
    Push(mBlock, mIndex + 1, 0u);
    while (!Walk.empty()) {
      const auto [b, i, bSuspended] = Walk.pop_back_val();
      if (!Seen.insert({b, i, bSuspended}).second)
        continue;
      const CBlock &Block = IR.Blocks[b];
      if (i >= Block.Instructions.size()) {
        Push(b, i, bSuspended);
        continue;
      }
      if (b == iBlock && i == iIndex) {
        if (bSuspended)
          return false;
        continue;
      }
      // Made again: a later value.
      if (b == mBlock && i == mIndex)
        continue;
      Push(b, i + 1,
           bSuspended || Block.Instructions[i].Op == EOp::Suspend ? 1u : 0u);
    }
  }
  return true;
}

/// The class of what a pointer or reference declared \p Declared refers to.
static const CXXRecordDecl *referredClass(const ValueDecl *Declared) {
  const QualType Type = Declared->getType();
  return classOf(Type->isPointerType() ? Type->getPointeeType()
                                       : Type.getNonReferenceType());
}

const CXXRecordDecl *CVerification::madeClass() const {
  if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(IR.Owner);
      Method && isa<CXXConstructorDecl, CXXDestructorDecl>(Method))
    return Method->getParent()->getCanonicalDecl();
  if (const auto *Field = dyn_cast_or_null<FieldDecl>(IR.Owner);
      Field && IR.Kind == ERootKind::DefaultInitializer)
    return madeClassOf(Field);
  // A closure a constructor or destructor runs before it ends.
  if (IR.Kind == ERootKind::Lambda && IR.MadeIn)
    return IR.MadeIn->getCanonicalDecl();
  return nullptr;
}

/// Whether \p Parameter, of a static phase function of an actor class
/// (DMibActorPhase on its first declaration), refers or points to an object
/// of a class that actor class holds by value (a member, at any depth, also
/// of a base): a part of the own object, which the calls are verified to give
/// (T9, ESilent::InItsPhaseOnParameter).
static bool actorPartParameter(const ParmVarDecl *Parameter) {
  const auto *Method =
      Parameter ? dyn_cast<CXXMethodDecl>(Parameter->getDeclContext()) : nullptr;
  if (!Method || Method->isImplicitObjectMemberFunction() ||
      !annotatedPhases(Method->getFirstDecl(), AnnotationActorPhase) ||
      !derivesFromActorClass(Method->getParent()))
    return false;
  QualType Type = Parameter->getType();
  if (Type->isReferenceType())
    Type = Type.getNonReferenceType();
  else if (Type->isPointerType())
    Type = Type->getPointeeType();
  else
    return false;
  const CXXRecordDecl *Part = Type->getAsCXXRecordDecl();
  if (!Part)
    return false;
  llvm::SmallVector<const CXXRecordDecl *, 8> Work{Method->getParent()};
  llvm::SmallPtrSet<const CXXRecordDecl *, 16> Visited;
  while (!Work.empty()) {
    const CXXRecordDecl *Each = Work.pop_back_val();
    if (!Each || !Each->hasDefinition() ||
        !Visited.insert(Each->getCanonicalDecl()).second)
      continue;
    Each = Each->getDefinition();
    for (const FieldDecl *Field : Each->fields())
      if (const CXXRecordDecl *Held =
              Field->getType()->getBaseElementTypeUnsafe()->getAsCXXRecordDecl()) {
        if (Held->getCanonicalDecl() == Part->getCanonicalDecl())
          return true;
        Work.push_back(Held);
      }
    for (const CXXBaseSpecifier &Base : Each->bases())
      Work.push_back(Base.getType()->getAsCXXRecordDecl());
  }
  return false;
}

bool CVerification::entriesOwnRoot(const CPlace &Made, size_t &First,
                                   bool &bThisItself,
                                   const CXXRecordDecl *&Class) const {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(IR.Owner);
  // A parameter that is the own object while it isn't given another value
  // (the shared predicate's declaration part, ownActorDeclaration): what it
  // was given is its referent as the root starts.
  auto OwnParameter = [this](const Decl *Declared) {
    const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(declaredAs(Declared));
    // (A part of the actor given to a static phase function: its own.)
    if (Parameter) {
      const auto [It, bNew] = ActorParts.try_emplace(Parameter, false);
      if (bNew)
        It->second = actorPartParameter(Parameter);
      if (It->second)
        return Parameter;
    }
    switch (ownActorDeclaration(Parameter)) {
    case EOwnActorDeclaration::DeclaredParameter:
    case EOwnActorDeclaration::NamedParameter:
    case EOwnActorDeclaration::ActorParameter:
      return Parameter;
    case EOwnActorDeclaration::None:
    case EOwnActorDeclaration::Member:
    case EOwnActorDeclaration::NamedMember:
      return static_cast<const ParmVarDecl *>(nullptr);
    }
    return static_cast<const ParmVarDecl *>(nullptr);
  };
  // The object is `this` itself (or the explicit object), where a
  // hand-written `m_pThis` names the own actor (NamedMember); else the actor
  // a member or a parameter holds.
  switch (Made.Root) {
  case ERoot::This:
    if (IR.Kind == ERootKind::Lambda) {
      // A closure's own object: what its `this` capture points to, or a
      // capture the maker proves the own object (OwnObjectCaptures).
      if (!Method || !Method->getParent()->isLambda() ||
          Made.Path.size() < 2 || Made.Path[0].Kind != EStep::Field ||
          Made.Path[1].Kind != EStep::Deref)
        return false;
      llvm::DenseMap<const ValueDecl *, FieldDecl *> Captures;
      FieldDecl *ThisCapture = nullptr;
      Method->getParent()->getCaptureFields(Captures, ThisCapture);
      const auto *Captured =
          dyn_cast_or_null<FieldDecl>(Made.Path[0].Declaration);
      if (!Captured || (Captured != ThisCapture &&
                        !IR.OwnObjectCaptures.contains(Captured)))
        return false;
      bThisItself = Captured == ThisCapture;
      Class = referredClass(Captured);
      First = 2;
    } else if (IR.Kind == ERootKind::Block) {
      // An Objective-C block's `this` is the object of the
      // member function it is written in (its captured `this`; its captured
      // variables are its fields of their declarations, not members): the
      // own object, its body verified as part of that function's. Inside a
      // lambda, not told here.
      if (Made.Path.empty() || Made.Path[0].Kind != EStep::Field ||
          !isa_and_nonnull<FieldDecl>(Made.Path[0].Declaration))
        return false;
      const DeclContext *In = isa_and_nonnull<DeclContext>(IR.Owner)
                                  ? cast<DeclContext>(IR.Owner)
                                  : nullptr;
      while (In && isa<BlockDecl>(In))
        In = In->getParent();
      const auto *Written = dyn_cast_or_null<CXXMethodDecl>(In);
      if (!Written || Written->getParent()->isLambda() ||
          !Written->isImplicitObjectMemberFunction())
        return false;
      bThisItself = true;
      Class = Written->getParent();
    } else if (IR.Kind != ERootKind::Function &&
               IR.Kind != ERootKind::DefaultInitializer)
      return false;
    else {
      bThisItself = true;
      // (Of a default member initializer's root, the member's class.)
      Class = Method ? Method->getParent() : madeClass();
    }
    break;
  case ERoot::ParamReferent:
    // The explicit object of its body, or a reference parameter that is the
    // own object.
    if (Method && Method->isExplicitObjectMemberFunction() &&
        Made.anchorKey() == Method->getParamDecl(0)) {
      bThisItself = true;
      Class = classOf(Method->getParamDecl(0)->getType());
    } else if (const ParmVarDecl *Parameter =
                   OwnParameter(Made.anchorDecl())) {
      // (Of a reference to a pointer, `CState *const &_pThis`: what the
      // pointer points to.)
      const QualType Referred = Parameter->getType().getNonReferenceType();
      if (Referred->isPointerType()) {
        if (Made.Path.empty() || Made.Path[0].Kind != EStep::Deref)
          return false;
        Class = classOf(Referred->getPointeeType());
        First = 1;
      } else
        Class = referredClass(Parameter);
    } else
      return false;
    break;
  case ERoot::Local:
    // What a pointer parameter that is the own object points to as the root
    // starts, `_pApp->`.
    if (const ParmVarDecl *Parameter =
            OwnParameter(Made.anchorDecl());
        Parameter && !Made.Path.empty() &&
        Made.Path[0].Kind == EStep::Deref &&
        Parameter->getType()->isPointerType()) {
      Class = referredClass(Parameter);
      First = 1;
      break;
    }
    return false;
  case ERoot::Captured: {
    // What a closure's capture by reference of a reference the maker proves
    // the own object refers to, `[&App]` of `auto &App = *m_pThis`.
    const auto *Variable =
        dyn_cast_or_null<VarDecl>(Made.anchorDecl());
    if (IR.Kind != ERootKind::Lambda || !Method ||
        !Method->getParent()->isLambda() || !Variable)
      return false;
    // (By writes: what a pointer captured by reference
    // points to, when the maker initialized it once with the own object
    // and nothing writes it after (CClosureSeeds::holdsReplaces): the own
    // object, as its seed says.)
    if (Variable->getType()->isPointerType()) {
      if (Made.Path.empty() || Made.Path[0].Kind != EStep::Deref ||
          !heldOwnObject(Variable))
        return false;
      bThisItself = true;
      Class = classOf(Variable->getType()->getPointeeType());
      First = 1;
      break;
    }
    if (!Variable->getType()->isReferenceType())
      return false;
    llvm::DenseMap<const ValueDecl *, FieldDecl *> Captures;
    FieldDecl *ThisCapture = nullptr;
    Method->getParent()->getCaptureFields(Captures, ThisCapture);
    if (!IR.OwnObjectCaptures.contains(Captures.lookup(Variable)))
      return false;
    Class = referredClass(Variable);
    break;
  }
  // (D1a) In a closure's root, the object of the function that made it, named
  // so only by what the maker recorded at the captures: the own object, as
  // the `this` capture's.
  case ERoot::MakerObject:
    if (IR.Kind != ERootKind::Lambda || !Method ||
        !Method->getParent()->isLambda() ||
        Made.anchorDecl() != Method->getParent())
      return false;
    bThisItself = true;
    Class = classOf(Made.Type);
    First = 0;
    break;
  case ERoot::Global:
  case ERoot::ThreadLocal:
  case ERoot::StaticLiteral:
  case ERoot::Temporary:
  case ERoot::Heap:
  case ERoot::ReturnSlot:
  case ERoot::Exception:
  case ERoot::Synthetic:
    return false;
  }
  return true;
}

const FieldDecl *CVerification::entriesPlace(unsigned Place, bool &bOwn,
                                             bool &bByValue) const {
  const CPlace &Made = Solver.place(Place);
  // The member: the last step naming one, past what doesn't leave it.
  int iMember = -1;
  for (int i = static_cast<int>(Made.Path.size()) - 1; i >= 0; --i) {
    const CStep &Step = Made.Path[i];
    bool bInside = false;
    switch (Step.Kind) {
    case EStep::Base:
    case EStep::Any:
      bInside = true;
      break;
    // (An entry of a collection, what its list call gives, is not the
    // collection: SOLVER.md §9l.)
    case EStep::Element:
      bInside = Step.Index != EntryIndex;
      break;
    case EStep::Field:
      if (entriesFollowed(Step.Declaration))
        iMember = i;
      break;
    // A reference or pointer member itself declared DMibActorEntries names
    // its referent: what is done through it is done to the collection (the
    // coordinator's decision 2).
    case EStep::Deref:
      if (i > 0 && Made.Path[i - 1].Kind == EStep::Field)
        if (const auto *Field =
                dyn_cast_or_null<FieldDecl>(Made.Path[i - 1].Declaration);
            Field && entriesReferring(Field)) {
          iMember = i - 1;
          break;
        }
      break;
    }
    if (iMember >= 0 || !bInside)
      break;
  }
  // Somewhere in an object (a trailing `Any`: an offset into what a pointer
  // points to) that holds one member the rows follow by value: that member,
  // not by value.
  // (Only past a dereference: `&mp_State + 0` is the holder; nor in code
  // instantiated with the object's type, judged at its caller.)
  if (iMember < 0 && Made.Path.size() >= 2 &&
      Made.Path.back().Kind == EStep::Any &&
      Made.Path[Made.Path.size() - 2].Kind == EStep::Deref &&
      Solver.parentOf(Place) >= 0) {
    unsigned Whole = Place;
    while (!Solver.place(Whole).Path.empty() &&
           Solver.place(Whole).Path.back().Kind == EStep::Any &&
           Solver.parentOf(Whole) >= 0)
      Whole = static_cast<unsigned>(Solver.parentOf(Whole));
    const QualType Type = Solver.placeType(Whole);
    // (A memo of the root: the same whenever asked.)
    if (!Type.isNull() && genericRoot(Whole, Type))
      return nullptr;
    llvm::SmallVector<const FieldDecl *, 2> Members;
    if (!Type.isNull())
      heldFields(
          Type.getNonReferenceType(),
          [](const FieldDecl *Field) { return entriesFollowed(Field); },
          Members);
    if (Members.size() != 1 ||
        Solver.placeType(Whole).getNonReferenceType()->isRecordType() == false)
      return nullptr;
    const CPlace &Object = Solver.place(Whole);
    bOwn = false;
    bByValue = false;
    size_t First = 0;
    bool bThisItself = false;
    const CXXRecordDecl *Class = nullptr;
    if (entriesOwnRoot(Object, First, bThisItself, Class))
      entriesOwnPath(Object, First, Object.Path.size(), bThisItself, Class,
                     bOwn, bByValue);
    bByValue = false;
    return Members.front();
  }
  if (iMember < 0)
    return nullptr;
  const auto *Member = cast<FieldDecl>(Made.Path[iMember].Declaration);
  // The own object, and where its path to the member starts.
  bOwn = false;
  bByValue = false;
  size_t First = 0;
  bool bThisItself = false;
  const CXXRecordDecl *Class = nullptr;
  if (!entriesOwnRoot(Made, First, bThisItself, Class))
    return Member;
  entriesOwnPath(Made, First, static_cast<size_t>(iMember) + 1, bThisItself,
                 Class, bOwn, bByValue);
  return Member;
}

void CVerification::entriesOwnPath(const CPlace &Made, size_t First,
                                   size_t End, bool bThisItself,
                                   const CXXRecordDecl *Class, bool &bOwn,
                                   bool &bByValue) const {
  bOwn = true;
  bByValue = true;
  // Each step to the member: by value while each member named is one of the
  // class reached (or of a base of it); a member of another class is what
  // an owner reached owns (the solver steps through an owner to what it
  // owns without a dereference). A member that is the own actor, read on the
  // own object (ownActorDeclaration: the delegated `m_pThis`, `DMibOwnActor`;
  // a hand-written `m_pThis` only on `this` itself), points to the own object
  // again, not by value.
  // A parameter or a capture that is the own object holds it, not by value.
  if (!bThisItself)
    bByValue = false;
  bool bAfterEntry = false;
  for (size_t i = First; i < End; ++i) {
    const CStep &Step = Made.Path[i];
    // What an owner of OwnerTypes reached owns (its own representation's
    // pointer, `mp_pState.mp_Data.m_pPointTo`, dereferenced: the place a
    // body gives of `->`, `*`, `f_Get()`): owned, not by value, as the
    // solver's step through an owner without a dereference is.
    if (Class && Class->hasDefinition() && Step.Kind == EStep::Field)
      if (const QualType Owned = ownedType(Class); !Owned.isNull()) {
        // (Its representation: each member one of the class reached.)
        size_t Next = i;
        for (const CXXRecordDecl *In = Class; Next < End; ++Next) {
          const CStep &Each = Made.Path[Next];
          const auto *Member = dyn_cast_or_null<FieldDecl>(Each.Declaration);
          const auto *Declaring =
              Member ? dyn_cast<CXXRecordDecl>(Member->getParent()) : nullptr;
          if (Each.Kind == EStep::Base)
            In = dyn_cast_or_null<CXXRecordDecl>(Each.Declaration);
          else if (Each.Kind == EStep::Field && In && Declaring &&
                   In->hasDefinition() &&
                   (In->getCanonicalDecl() == Declaring->getCanonicalDecl() ||
                    In->isDerivedFrom(Declaring)))
            In = classOf(Member->getType());
          else
            break;
        }
        if (Next < End && Made.Path[Next].Kind == EStep::Deref) {
          bByValue = false;
          Class = classOf(Owned);
          i = Next;
          continue;
        }
      }
    switch (Step.Kind) {
    case EStep::Field: {
      const auto *Field = dyn_cast_or_null<FieldDecl>(Step.Declaration);
      if (Field && i + 1 < End && Made.Path[i + 1].Kind == EStep::Deref) {
        bool bHolds = false;
        switch (ownActorDeclaration(Field)) {
        case EOwnActorDeclaration::Member:
          bHolds = true;
          break;
        case EOwnActorDeclaration::NamedMember:
          bHolds = bThisItself && i == First;
          break;
        case EOwnActorDeclaration::None:
        case EOwnActorDeclaration::DeclaredParameter:
        case EOwnActorDeclaration::NamedParameter:
        case EOwnActorDeclaration::ActorParameter:
          break;
        }
        if (bHolds) {
          bThisItself = false;
          bByValue = false;
          Class = referredClass(Field);
          ++i;
          break;
        }
      }
      const auto *Declaring =
          Field ? dyn_cast<CXXRecordDecl>(Field->getParent()) : nullptr;
      const bool bOfClass = memberOfClass(Class, Field);
      if (!Field || Field->getType()->isReferenceType() || !bOfClass)
        bByValue = false;
      // A member of another class than the one reached: of what an owner of
      // OwnerTypes reached owns (the solver's step through an owner without a
      // dereference) or of an entry of a collection (an element it owns), the
      // own object's, not by value; of anything else (what a call's result
      // joined into the object designates: anything reachable from it, also
      // through a pointer to another object) not the own object (the
      // review's B6).
      if (Field && Declaring && Class && !bOfClass && !bAfterEntry) {
        const QualType Owned =
            Class->hasDefinition() ? ownedType(Class) : QualType();
        const CXXRecordDecl *OwnedClass = classOf(Owned);
        if (!OwnedClass || !OwnedClass->hasDefinition() ||
            !(OwnedClass->getCanonicalDecl() ==
                  Declaring->getCanonicalDecl() ||
              OwnedClass->isDerivedFrom(Declaring))) {
          bOwn = false;
          bByValue = false;
          return;
        }
      }
      bAfterEntry = false;
      Class = Field ? classOf(Field->getType()) : nullptr;
      break;
    }
    case EStep::Base:
      Class = dyn_cast_or_null<CXXRecordDecl>(Step.Declaration);
      break;
    case EStep::Element:
      // (An entry of a collection: what it owns, of the class its element
      // is; not by value.)
      if (Step.Index == EntryIndex) {
        bAfterEntry = true;
        bByValue = false;
        // (Of the class its element is: the entry's type.)
        if (Class && Class->hasDefinition())
          if (const CXXRecordDecl *Element = classOf(entryTypeOf(
                  Context.getCanonicalTagType(Class), Context)))
            Class = Element;
        break;
      }
      if (i > 0 && Made.Path[i - 1].Kind == EStep::Field)
        if (const auto *Field =
                dyn_cast_or_null<FieldDecl>(Made.Path[i - 1].Declaration))
          if (const ArrayType *Array =
                  Context.getAsArrayType(Field->getType()))
            Class = classOf(Array->getElementType());
      break;
    // What an owner of OwnerTypes reached owns, by its access whose body
    // isn't here (CInstruction::bOwnerAccess: the owner's place
    // dereferenced): owned, not by value.
    case EStep::Deref:
      if (Class && Class->hasDefinition())
        if (const QualType Owned = ownedType(Class); !Owned.isNull()) {
          bByValue = false;
          Class = classOf(Owned);
          break;
        }
      [[fallthrough]];
    // What a pointer points to: another object, which may be any.
    case EStep::Any:
      bOwn = false;
      bByValue = false;
      return;
    }
  }
}

/// Whether \p Method is the call operator of a type-erased callable: a member
/// of a class template's specialization, not a template of its own, with no
/// body in the unit (nor its pattern), whose parameters are the class
/// template's own parameter pack (`TCErased<R (P...)>::operator()(P...)`):
/// its signature is the template's argument, so what it calls is set at run
/// time (actor-phase.rst T13).
static bool typeErasedCallOperator(const CXXMethodDecl *Method) {
  if (!Method || Method->getOverloadedOperator() != OO_Call ||
      Method->isDefined() || Method->getPrimaryTemplate())
    return false;
  const FunctionDecl *Pattern = Method->getTemplateInstantiationPattern();
  return Pattern && !Pattern->isDefined() && Pattern->getNumParams() > 0 &&
         llvm::all_of(Pattern->parameters(), [](const ParmVarDecl *Parameter) {
           return Parameter->isParameterPack();
         });
}

/// The function \p Made, a call, calls (\p Declared, its declaration):
/// of a call through a pointer, the one function the solver resolves it to;
/// \p bUnknown when the code it calls isn't known (a virtual call that isn't
/// final, a pointer the solver doesn't resolve to one function, the call
/// operator of a type-erased callable).
const FunctionDecl *CVerification::calledFunction(const CInstruction &Made,
                                                  CState &S,
                                                  const FunctionDecl *Declared,
                                                  bool &bUnknown) {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Declared);
  switch (static_cast<ECall>(Made.Kind)) {
  case ECall::Direct:
    bUnknown = typeErasedCallOperator(Method);
    return Declared;
  case ECall::Virtual:
    bUnknown = !(Method && (Method->hasAttr<FinalAttr>() ||
                            Method->getParent()->hasAttr<FinalAttr>()));
    return Declared;
  // An Objective-C message send: code that isn't known (T13).
  case ECall::Message:
    bUnknown = true;
    return Declared;
  case ECall::Indirect: {
    const FunctionDecl *One = nullptr;
    bool bOther = false;
    for (const CTarget &Target : Solver.valueOf(S, Made.Callee).Targets)
      if (Target.kind() == ETarget::Function) {
        const FunctionDecl *Each = Solver.functionOf(Target);
        bOther |= !Each || (One && One != Each);
        One = Each;
      } else if (Target.kind() != ETarget::Null)
        bOther = true;
    if (One && !bOther)
      return One;
    bUnknown = true;
    return Declared;
  }
  }
  return Declared;
}

/// Whether \p Inside is in \p Member's representation, the `Any` 3 right
/// after it (of a member that names its referent, past the dereference
/// naming it, representationOf).
static bool inRepresentation(const CPlace &Inside, const FieldDecl *Member) {
  for (size_t i = 0; i + 1 < Inside.Path.size(); ++i)
    if (Inside.Path[i].Kind == EStep::Field &&
        Inside.Path[i].Declaration == Member) {
      size_t Next = i + 1;
      if (entriesReferring(Member) && Inside.Path[Next].Kind == EStep::Deref)
        ++Next;
      if (Next < Inside.Path.size() && Inside.Path[Next].Kind == EStep::Any &&
          Inside.Path[Next].Index == 3)
        return true;
    }
  return false;
}

/// Whether a call could select \p Sibling, a function of one parameter, for
/// an operand of \p Operand's type: the parameter takes that type itself
/// (through a reference or a copy, a base of its class, a pointer to it or
/// its base, a number or an enumeration for a number or an enumeration).
static bool takesOperandType(const CXXMethodDecl *Sibling, QualType Operand) {
  if (Operand.isNull())
    return false;
  const QualType Parameter = Sibling->getParamDecl(0)
                                 ->getType()
                                 .getNonReferenceType()
                                 .getCanonicalType()
                                 .getUnqualifiedType();
  const QualType Given =
      Operand.getNonReferenceType().getCanonicalType().getUnqualifiedType();
  if (Parameter == Given)
    return true;
  auto ClassOrBase = [](QualType Of, QualType Base) {
    const auto *OfClass = Of->getAsCXXRecordDecl();
    const auto *BaseClass = Base->getAsCXXRecordDecl();
    return OfClass && BaseClass && OfClass->hasDefinition() &&
           BaseClass->hasDefinition() &&
           (OfClass->getCanonicalDecl() == BaseClass->getCanonicalDecl() ||
            OfClass->isDerivedFrom(BaseClass));
  };
  if (ClassOrBase(Given, Parameter))
    return true;
  if (Parameter->isPointerType() && Given->isPointerType())
    return Parameter->getPointeeType().getUnqualifiedType() ==
               Given->getPointeeType().getUnqualifiedType() ||
           ClassOrBase(Given->getPointeeType(), Parameter->getPointeeType());
  return (Parameter->isArithmeticType() || Parameter->isEnumeralType()) &&
         (Given->isArithmeticType() || Given->isEnumeralType());
}

/// The type a coroutine's promise keeps the value of a `co_return` /
/// `co_yield` as (H4), from the promise call's callee \p Called by its
/// declarations alone: the callee's parameter; of a callee that is a function
/// template's specialization (its parameter deduced from the operand: how the
/// operand is given, not what the promise keeps), the parameter of the
/// promise class's own functions of that name that aren't templates, take
/// one parameter and could be selected for an operand of \p Operand's type
/// (takesOperandType), when they agree on what they keep (a reference to
/// non-const, a pointer to non-const, neither). Null: what the promise keeps
/// can't be told (a promise with only generic ones, or ones that disagree).
static QualType promiseValueType(const FunctionDecl *Called,
                                 QualType Operand) {
  if (!Called || Called->getNumParams() < 1)
    return QualType();
  if (!Called->getPrimaryTemplate())
    return Called->getParamDecl(0)->getType();
  const auto *Method = dyn_cast<CXXMethodDecl>(Called);
  if (!Method)
    return QualType();
  // 0: neither; 1: a reference to non-const; 2: a pointer to non-const.
  auto Kind = [](QualType Type) {
    if (Type->isLValueReferenceType() &&
        !Type->getPointeeType().isConstQualified())
      return 1;
    const QualType Value = Type.getNonReferenceType();
    if (Value->isPointerType() && !Value->getPointeeType().isConstQualified())
      return 2;
    return 0;
  };
  QualType Found;
  for (const NamedDecl *Each :
       snapshotOf(Method->getParent()->lookup(Called->getDeclName()))) {
    const auto *Sibling = dyn_cast<CXXMethodDecl>(Each);
    if (!Sibling || Sibling->getPrimaryTemplate() ||
        Sibling->getNumParams() != 1 || !takesOperandType(Sibling, Operand))
      continue;
    const QualType Type = Sibling->getParamDecl(0)->getType();
    if (Found.isNull())
      Found = Type;
    else if (Kind(Found) != Kind(Type))
      return QualType();
  }
  return Found;
}

/// The position of \p Operand among \p Made's operands (~0u: none, the
/// target).
static unsigned operandPosition(const CInstruction &Made,
                                const COperand &Operand) {
  for (unsigned k = 0; k < Made.Operands.size(); ++k)
    if (Made.Operands[k] == Operand)
      return k;
  return ~0u;
}

void CVerification::entriesLost(const CInstruction &Made, CState &S) {
  if (!bEntriesRows) {
    bEntriesRows = hasRow(Rows, EAnnotation::ActorEntries, ECell::Sink,
                          ESite::EntriesLost);
    bEntriesHandOuts = hasRow(Rows, EAnnotation::ActorEntries, ECell::Leaving,
                              ESite::EntriesHandedOut);
  }
  if (!*bEntriesRows)
    return silent(ESilent::NoPhaseRows, Made);
  closureUses();
  // (A closure made where code can't run never runs.)
  if (IR.bNeverMade)
    return silent(ESilent::ClosureNeverMade, Made);
  // A defaulted or implicit copy or move constructor or assignment has no
  // body of its own: what it does is the operation that calls it, judged
  // there (as the members that never change have it, fixedUses).
  if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(IR.Owner);
      Method && !Method->getParent()->isLambda() &&
      (Method->isDefaulted() || Method->isImplicit()) &&
      (Method->isCopyAssignmentOperator() || Method->isMoveAssignmentOperator() ||
       (isa<CXXConstructorDecl>(Method) &&
        cast<CXXConstructorDecl>(Method)->isCopyOrMoveConstructor())))
    return silent(ESilent::ImplicitCopyRoot, Made);
  // What an operand that may designate the collection is to it here
  // (EEntriesHow).
  using EHow = EEntriesHow;
  // Each with the class the instruction takes it as (the object's class as
  // written, what its parameter refers or points to): a place of the
  // solver's value is the member only when the member's class is that class
  // or derives from it (none: any; the solver joins a visible callee's
  // arguments into its result, `mp_Vec[0]` is also `mp_Vec`).
  // What of the operand's places is judged: a member declared
  // DMibActorEntries (or a part of one), a holder of such members (by value,
  // through an owning pointer, a container of holders by its elements), or
  // only the elements of a container of holders.
  // (JudgeEnds: an end of the holder's lifetime, which ends the pointers it
  // holds with the entries: the cleared pointers' Whole. JudgeReferent: what
  // the operand's places hold, a pointer given by a reference to it.
  // JudgeChangeable: only the places it designates changeably, a pointer's
  // and not an integer's made from one.)
  enum : unsigned {
    JudgeMember = 1,
    JudgeHolder = 2,
    JudgeElements = 4,
    JudgeEnds = 8,
    JudgeReferent = 16,
    JudgeChangeable = 32,
    JudgeRepresentation = 64,
    JudgeMovedFrom = 128,
    JudgeByValue = 256,
    // By THE VIEW RELATION (entriesViews) through the type Through, from the
    // depth From.
    JudgeView = 512,
    // A holder by the view relation given to generic code (entriesViews of
    // the holders, genericCallee).
    JudgeGeneric = 1024,
    // With JudgeView: holders too (entriesViews' bHolders).
    JudgeHolders = 2048,
    // With JudgeView: what a local captured by reference holds, judged at
    // the capture (CaptureContentShift).
    JudgeCaptureContent = 4096,
    // A holder of a phase flag moved out, or made again or
    // ended (entriesFlag).
    JudgeFlagMoved = 8192,
    JudgeFlagOverwritten = 16384
  };
  struct CJudged {
    COperand Operand;
    EHow How;
    const CXXRecordDecl *Of;
    /// The operand's position (~0u: the target).
    unsigned Position;
    unsigned Applies;
    /// Of a removal by a key (a Removes fact with its key): the key's
    /// operand (the fresh-key credit, entriesFreshKey).
    COperand Key;
    /// Of JudgeView: the type the sink takes it through, and the first depth.
    QualType Through;
    unsigned From;
  };
  llvm::SmallVector<CJudged, 4> Judged;
  // Of a store into a pointer local reached by the
  // captures of one closure: the closure and the local (closureFollows).
  const CXXRecordDecl *CapturedInto = nullptr;
  const VarDecl *CapturedLocal = nullptr;
  auto Judge = [&](const COperand &Operand, EHow How,
                   const CXXRecordDecl *Of = nullptr,
                   unsigned Applies = JudgeMember, COperand Key = {},
                   QualType Through = QualType(), unsigned From = 0) {
    // (No operand: nothing designated.)
    if (!Operand)
      return silent(ESilent::NotAPlace, Made);
    // (Each judgement once.)
    if (llvm::any_of(Judged, [&](const CJudged &Each) {
          return Each.Operand == Operand && Each.How == How &&
                 Each.Applies == Applies && Each.Through == Through &&
                 Each.From == From;
        }))
      return handedOn();
    Judged.push_back({Operand, How, Of, operandPosition(Made, Operand),
                      Applies, Key, Through, From});
  };
  // A view given, kept or returned through \p Through (THE VIEW RELATION).
  auto View = [&](const COperand &Operand, EHow How, QualType Through,
                  unsigned From = 0, bool bHolders = false,
                  bool bCaptureContent = false) {
    Judge(Operand, How, nullptr,
          JudgeView | (bHolders ? JudgeHolders : 0) |
              (bCaptureContent ? JudgeCaptureContent : 0),
          {}, Through, From);
  };
  // Of a call: the function its generic operands are judged for, and the
  // operand its parameters start at (its object first).
  const FunctionDecl *GenericTarget = nullptr;
  unsigned GenericShift = 0;
  // The operand of a `co_return` or a `co_yield` whose promise keeps it as a
  // reference or a pointer to const (bConstPromiseValue), or as a value
  // (bValuePromise).
  std::optional<COperand> ConstPromiseOperand, ValuePromiseOperand;
  // A by-copy capture made: what it is made with, for the fresh-key credit
  // of the closure's root.
  if ((Made.Op == EOp::Construct || Made.Op == EOp::Store) &&
      Made.Target.Kind == EOperand::Place &&
      isCaptureMember(Solver.place(Made.Target.Id))) {
    freshKeyCapture(Made, S);
    // (D1a) And what the closure's root is seeded with.
    captureSeed(Made, S);
    captureHandleSeed(Made);
  }
  const auto *Called = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
  const auto *CalledMethod = dyn_cast_or_null<CXXMethodDecl>(Called);
  const unsigned CalledShift = Made.Op == EOp::Call && CalledMethod &&
                                       CalledMethod->isImplicitObjectMemberFunction()
                                   ? 1
                                   : 0;
  // The class operand k is taken as.
  auto ClassOf = [&](unsigned k) -> const CXXRecordDecl * {
    if (k < CalledShift)
      return classOf(Made.ObjectType);
    if (!Called || k - CalledShift >= Called->getNumParams())
      return nullptr;
    QualType Type = Called->getParamDecl(k - CalledShift)->getType();
    if (Type->isPointerType())
      Type = Type->getPointeeType();
    return classOf(Type);
  };
  const bool bHandOuts = bEntriesHandOuts && *bEntriesHandOuts;
  // A changeable reference or pointer type (a view of what it refers to).
  auto Changeable = [](QualType Type) {
    if (Type.isNull())
      return true;
    if (Type->isReferenceType() || Type->isPointerType())
      return !Type->getPointeeType().isConstQualified();
    return false;
  };
  switch (Made.Op) {
  case EOp::Call:
  case EOp::Construct: {
    // (1) what the lists say removes, moves its elements or consumes; what
    // they say isn't followed is given away.
    llvm::SmallVector<unsigned, 4> Listed;
    for (const CInstruction::CListFact &Fact : Made.ListEffects) {
      // (Of a view or an iterator: by its provenance, entriesHandles.)
      if (Fact.Operand >= Made.Operands.size() ||
          Fact.Receiver != EListReceiver::Collection) {
        silent(ESilent::HandleFact, Made);
        continue;
      }
      // (A call written on a class no list names, `rBase.f_Clear()`: a
      // listed collection's row only where the object is one derived from
      // it; the rest of the call is judged as any other's, its generic
      // callee's too.)
      if (!Fact.bWrittenUnlisted)
        Listed.push_back(Fact.Operand);
      const COperand &Operand = Made.Operands[Fact.Operand];
      // An entry added by a key: to which collection, in this state (the
      // fresh-key credit, freshKeyAdded).
      if (Fact.AddsKeyOperand >= 0) {
        // (A null pointer to it has no entries to add to, as of a fresh
        // key's collection.)
        int Into = -1;
        for (const CTarget &Target : Solver.valueOf(S, Operand).Targets)
          if (Target.kind() == ETarget::Place)
            Into = Into == -1 ? static_cast<int>(Target.id()) : -2;
          else if (Target.kind() != ETarget::Null)
            Into = -2;
        AddedCollections[&Made] = Into < 0 ? -1 : Into;
      }
      switch (Fact.Effect) {
      // Of a container of holders, a removal of its elements, whose members
      // end with them; moving its elements relocates the holders, whose
      // members keep their entries (node-stable: they survive the holder's
      // move; a buffer moves with its holder).
      case EListEffect::Consumes:
      case EListEffect::Removes: {
        // (By a key: its operand, the lowering's KeyOperand.)
        COperand Key;
        if (Fact.KeyOperand >= 0 &&
            static_cast<unsigned>(Fact.KeyOperand) < Made.Operands.size())
          Key = Made.Operands[static_cast<unsigned>(Fact.KeyOperand)];
        Judge(Operand, EHow::Removed, ClassOf(Fact.Operand),
              Fact.bWrittenUnlisted ? JudgeMember : JudgeMember | JudgeHolder,
              Key);
        break;
      }
      case EListEffect::MovesElements:
        Judge(Operand, EHow::Removed, ClassOf(Fact.Operand),
              Fact.bWrittenUnlisted ? JudgeMember
              : Fact.bRemovesElements ? JudgeMember | JudgeHolder
                                    : JudgeMember);
        break;
      case EListEffect::GivesUnfollowed:
      case EListEffect::Virtual:
      case EListEffect::GivenCallable:
        if (!bHandOuts) {
          silent(ESilent::NoPhaseRows, Made);
          break;
        }
        Judge(Operand, EHow::Away, ClassOf(Fact.Operand));
        break;
      // Of an argument: decided by its parameter (below).
      case EListEffect::NotListed:
        Listed.pop_back();
        break;
      // An entry it unlinks from the list that holds it (sink 7).
      case EListEffect::UnlinksEntry:
        entriesUnlinked(Made, S, Operand);
        break;
      // A key made fresh for the collection: which one, in this state.
      case EListEffect::Lookup:
        if (Fact.bFreshKey) {
          // (A null pointer to it has no entries to remove.)
          int Of = -1;
          for (const CTarget &Target : Solver.valueOf(S, Operand).Targets)
            if (Target.kind() == ETarget::Place)
              Of = Of == -1 ? static_cast<int>(Target.id()) : -2;
            else if (Target.kind() != ETarget::Null)
              Of = -2;
          FreshCollections[&Made] = Of < 0 ? -1 : Of;
        }
        silent(ESilent::ListsHarmless, Made);
        break;
      case EListEffect::ConstObject:
      case EListEffect::Adds:
      case EListEffect::MakesValue:
      case EListEffect::MakesIterator:
      case EListEffect::IsCollection:
      case EListEffect::MakesView:
      case EListEffect::ElementAccess:
      case EListEffect::Harmless:
      case EListEffect::Copies:
        silent(ESilent::ListsHarmless, Made);
        break;
      }
    }
    // (2) bound to an rvalue reference, or consumed, by the declaration: what
    // it designates moved from; what that holds, a view given (of a
    // `co_return` or a `co_yield`, returned).
    for (unsigned k = 0; k < Made.Operands.size() && k < 32; ++k)
      if ((Made.RvalueBound >> k) & 1) {
        Judge(Made.Operands[k], EHow::Removed, ClassOf(k),
              JudgeMember | JudgeHolder | JudgeMovedFrom | JudgeFlagMoved);
        if (bEntriesHandOuts && *bEntriesHandOuts && Called &&
            k >= CalledShift && k - CalledShift < Called->getNumParams())
          View(Made.Operands[k],
               Made.bCoreturn || Made.bYield ? EHow::Kept : EHow::Given,
               Called->getParamDecl(k - CalledShift)->getType(), 1);
      }
    // (2b) A `co_return` or a `co_yield` of a value is a return (H4). When
    // the promise's value type (promiseValueType) is a reference to non-const
    // (a future or generator of a reference), the promise keeps a reference
    // to what the operand designates: returned by non-const reference, as by
    // a `return` from a function with that result type, from depth 0, its
    // holders too. Otherwise the value is the promise's copy,
    // whatever its `return_value` / `yield_value` takes it as (a reference to
    // const, a generic parameter): what the value refers or points to, from
    // depth 1, is returned (a by-copy
    // capture `co_return`ed by a coroutine lambda). When what the promise
    // keeps can't be told: its call's parameter as instantiated (a reference
    // to non-const: a reference kept).
    if ((Made.bCoreturn || Made.bYield) && bEntriesHandOuts &&
        *bEntriesHandOuts && Called && Made.Operands.size() > CalledShift &&
        Called->getNumParams() > 0) {
      const QualType Parameter = Called->getParamDecl(0)->getType();
      const auto *Given =
          CalledShift < Made.OperandSources.size()
              ? dyn_cast_or_null<Expr>(Made.OperandSources[CalledShift])
              : nullptr;
      QualType Kept = promiseValueType(Called, Given ? Given->getType()
                                                     : QualType());
      const bool bKnown = !Kept.isNull();
      if (!bKnown)
        Kept = Parameter;
      if (const QualType Value = Kept.getNonReferenceType();
          bKnown && ((Kept->isReferenceType() && Value.isConstQualified()) ||
                     (Value->isPointerType() &&
                      Value->getPointeeType().isConstQualified())))
        ConstPromiseOperand = Made.Operands[CalledShift];
      else if (const QualType Value = Kept.getNonReferenceType();
               bKnown && !Kept->isLValueReferenceType() &&
               !Value->isPointerType())
        ValuePromiseOperand = Made.Operands[CalledShift];
      // (A reference kept, or a pointer the promise takes by value: returned
      // as by a `return` of it from a function of that result type.)
      if ((Kept->isLValueReferenceType() &&
           (!Kept->getPointeeType().isConstQualified() || bKnown)) ||
          (!Kept->isReferenceType() && Kept->isPointerType()))
        View(Made.Operands[CalledShift], EHow::Kept, Kept, 0, true);
      else if (!Parameter->isReferenceType() && Parameter->isPointerType())
        View(Made.Operands[CalledShift], EHow::Kept, Parameter, 0, true);
      else
        View(Made.Operands[CalledShift], EHow::Kept,
             Context.getLValueReferenceType(
                 Parameter.getNonReferenceType().getUnqualifiedType()),
             1);
    }
    // (3) an object made where a pointer points (placement).
    if (Made.Op == EOp::Construct && Made.Target.Kind == EOperand::Register)
      Judge(Made.Target, EHow::Removed,
            CalledMethod ? CalledMethod->getParent() : nullptr,
            JudgeMember | JudgeHolder | JudgeEnds);
    // (4) a holder replaced as a whole: assigned (an assignment operator by
    // its declaration; a member's own assignment is its list fact), swapped
    // or exchanged (the recognised helpers, Replaced), or of an owner of
    // OwnerTypes (a shared or unique owning pointer) a function that isn't
    // const (ends, releases or replaces it: `f_Clear`, `= nullptr`,
    // `f_Detach`; its accesses, `f_Get`, `->`, `*`, are const).
    for (unsigned k = 0; k < Made.Operands.size() && k < 32; ++k)
      if ((Made.Replaced >> k) & 1)
        Judge(Made.Operands[k], EHow::Removed, ClassOf(k), JudgeHolder);
    // What writes the bytes of what its first argument designates, ends it or
    // makes it again (placementOfCallee: `memset`, `std::destroy_at`,
    // `std::construct_at`, ...).
    if (const EPlacement Placement = placementOfCallee(Called);
        Placement != EPlacement::None && CalledShift < Made.Operands.size())
      Judge(Made.Operands[CalledShift], EHow::Removed, nullptr,
            JudgeHolder | JudgeFlagOverwritten |
                (Placement == EPlacement::Ends ? JudgeEnds : 0u));
    // The reserved placement allocation function of a `new`
    // with a placement (`operator new(std::size_t, void *)`, by its
    // declaration): what its pointer designates is made again there; of the
    // phase flags it holds (the object made, of a class with a constructor or
    // not, is judged as a member or holder by its construction or stores).
    if (Made.Op == EOp::Call && Called && !CalledShift &&
        Called->isReservedGlobalPlacementOperator() &&
        Made.Operands.size() == 2)
      Judge(Made.Operands[1], EHow::Removed, nullptr, JudgeFlagOverwritten);
    // What the callee's body converts to an integer or other bytes (or makes
    // a pointer from) of what it is given (its conversion summary,
    // CFlowSolver::calleeConversions; `std::bit_cast<T>(&mp_M)`, a helper
    // hashing an address): the conversion row's judgement (EOp::Pointer
    // below) at the call, of the argument it is given by. Of an address a
    // temporary holds, `std::bit_cast<T>(&mp_M)`, the store into the
    // temporary gave it already (a change where given), but where that is
    // allowed on the own object, in a constructor or destructor, the view it
    // keeps is given away. (Not of a placement function, which the row
    // above judges: its body's conversion is how it makes or writes the
    // object.)
    // (A function of an intrusive collection's own class, or of a base of
    // it, called on such a collection (every place its object can be is in
    // an object of a class declared DMibIntrusiveCollection, past the base
    // steps the call takes it through): what it converts is the links of the
    // objects it is given, which it only links (ESilent::IntrusiveLinks).
    // Asked only of a callee that converts what it is given.)
    std::optional<bool> IntrusiveLinks;
    auto LinksOnly = [&]() -> bool {
      if (IntrusiveLinks)
        return *IntrusiveLinks;
      IntrusiveLinks = false;
      if (Made.Op != EOp::Call || !CalledMethod || CalledShift != 1 ||
          Made.Operands.empty())
        return false;
      const CXXRecordDecl *Declaring = CalledMethod->getParent();
      const COperand &Object = Made.Operands[0];
      llvm::SmallVector<int, 2> Places;
      if (Object.Kind == EOperand::Place || Object.Kind == EOperand::Object ||
          Object.Kind == EOperand::Address)
        Places.push_back(static_cast<int>(Object.Id));
      else
        for (const CTarget &Target : Solver.valueOf(S, Object).Targets)
          Places.push_back(Target.kind() == ETarget::Place
                               ? static_cast<int>(Target.id())
                               : -1);
      if (Places.empty())
        return false;
      for (int Up : Places) {
        bool bCollection = false;
        while (Up >= 0 && !bCollection) {
          const QualType Type = Solver.placeType(static_cast<unsigned>(Up));
          const CXXRecordDecl *Class =
              Type.isNull() ? nullptr
                            : Type.getNonReferenceType()->getAsCXXRecordDecl();
          bCollection = Class && Class->hasDefinition() &&
                        intrusiveCollection(Class) &&
                        (Class->getCanonicalDecl() ==
                             Declaring->getCanonicalDecl() ||
                         Class->isDerivedFrom(Declaring));
          const CPlace &Place = Solver.place(static_cast<unsigned>(Up));
          Up = !Place.Path.empty() && Place.Path.back().Kind == EStep::Base
                   ? Solver.parentOf(static_cast<unsigned>(Up))
                   : -1;
        }
        if (!bCollection)
          return false;
      }
      IntrusiveLinks = true;
      return true;
    };
    for (const bool bChangeable : {false, true}) {
      llvm::SmallVector<std::pair<unsigned, CValue>, 2> Converts;
      if (placementOfCallee(Called) != EPlacement::None) {
        silent(ESilent::JudgedAbove, Made);
        continue;
      }
      if (!Solver.calleeConversions(S, Made, bChangeable, Converts)) {
        silent(ESilent::CalleeConvertsNothing, Made);
        continue;
      }
      if (LinksOnly()) {
        silent(ESilent::IntrusiveLinks, Made);
        continue;
      }
      for (const auto &[Position, Value] : Converts) {
        const Stmt *const ConvertedAt = entriesAt(Made, Position);
        const COperand &Given = Made.Operands[Position];
        const bool bTemporary =
            Given.Kind == EOperand::Address &&
            Solver.place(Given.Id).Root == ERoot::Temporary &&
            Solver.place(Given.Id).Path.empty();
        for (const CTarget &Target : Value.Targets) {
          if (Target.kind() != ETarget::Place) {
            silent(ESilent::NotAPlace, Made);
            continue;
          }
          if (bChangeable && !Target.mut()) {
            silent(ESilent::ConstView, Made);
            continue;
          }
          if (bHandOuts && (!bTemporary || madeClass()))
            entriesFinding(Made, EHow::Kept, Target.id(), nullptr, ConvertedAt);
          entriesHolder(Made, EHow::Removed, Target.id(), nullptr, ConvertedAt,
                        false, false, false);
        }
        if (bHandOuts && !bChangeable)
          entriesViews(Made, S, Value, QualType(), EHow::Kept, ConvertedAt, 1,
                       nullptr);
      }
    }
    // A data member of a collection (its representation) written from
    // outside its class: the object of a function that isn't const, an
    // argument for a changeable reference or pointer (the coordinator's
    // decision 3).
    for (unsigned k = 0; k < Made.Operands.size(); ++k) {
      bool bChanges = false;
      if (k < CalledShift)
        bChanges = !hasConstObject(CalledMethod);
      else if (!Called || k - CalledShift >= Called->getNumParams())
        bChanges = Made.Op == EOp::Call;
      else
        bChanges = Changeable(Called->getParamDecl(k - CalledShift)->getType()) &&
                   !Called->getParamDecl(k - CalledShift)
                        ->getType()
                        ->isRecordType();
      if (bChanges)
        Judge(Made.Operands[k], EHow::Removed, nullptr, JudgeRepresentation);
    }
    // A member function of a holder that replaces or ends what it holds
    // (replacesHeld: by name, of an owner of OwnerTypes or a bodiless one
    // that isn't const).
    // (Of a record that isn't an owner: what it holds by value, not the
    // elements a container's template arguments give.)
    if (Made.Op == EOp::Call && CalledShift && !Made.Operands.empty() &&
        replacesHeld(CalledMethod, classOf(Made.ObjectType),
                     IR.bAnyBodilessHolder))
      Judge(Made.Operands[0], EHow::Removed, classOf(Made.ObjectType),
            JudgeHolder | JudgeByValue);
    // (An explicit destructor's call ends it.)
    if (Made.Op == EOp::Call && CalledShift && !Made.Operands.empty() &&
        isa<CXXDestructorDecl>(CalledMethod))
      Judge(Made.Operands[0], EHow::Removed, ClassOf(0),
            JudgeHolder | JudgeEnds);
    if (Made.Op == EOp::Call && CalledShift && !Made.Operands.empty() &&
        !isa<CXXDestructorDecl>(CalledMethod)) {
      const CXXRecordDecl *Object = classOf(Made.ObjectType);
      const QualType Owned =
          Object && Object->hasDefinition() ? ownedType(Object) : QualType();
      const QualType Result = CalledMethod->getReturnType();
      const QualType Given = Result->isPointerType() || Result->isReferenceType()
                                 ? Result->getPointeeType()
                                 : QualType();
      // (A listed container's compound assignment is what its list says:
      // `+=` adds, moves its elements.)
      if (CalledMethod->getOverloadedOperator() == OO_Equal ||
          (CXXOperatorCallExpr::isAssignmentOp(
               CalledMethod->getOverloadedOperator()) &&
           !isListedContainer(Made.ObjectType.getNonReferenceType(),
                              Context)))
        Judge(Made.Operands[0], EHow::Removed, ClassOf(0), JudgeHolder);
      // (Not an access that gives a reference or pointer, a non-const
      // `operator->`: the solver follows what it gives.)
      else if (!Owned.isNull() && !CalledMethod->isConst() && Given.isNull())
        Judge(Made.Operands[0], EHow::Removed, Object, JudgeHolder);
      // Of a container of holders no list names (its class isn't a listed
      // container nor an owner of OwnerTypes), a function that isn't const
      // and gives no reference or pointer (an access the solver follows):
      // what it does to the holders is unknown, they are given away.
      // (Not an owner that refers to an object: its own functions replace or
      // end it, which holds nothing of the weak and `pointer` kinds.)
      else if (bHandOuts && Object && !CalledMethod->isConst() &&
               Given.isNull() && !isa<CXXConstructorDecl>(CalledMethod) &&
               !isListedContainer(Made.ObjectType.getNonReferenceType(),
                                  Context) &&
               ownerKindOf(Made.ObjectType.getNonReferenceType(), Context) ==
                   EOwnerKind::None &&
               !referringOwner(Object))
        Judge(Made.Operands[0], EHow::Away, Object, JudgeElements);
    }
    if (!bHandOuts) {
      silent(ESilent::NoPhaseRows, Made);
      break;
    }
    // Given to a parameter by a changeable reference or pointer (of a
    // callee with or without a body: its body sees a parameter, not the
    // member), or to what has no declaration; not the object of a member
    // function (its body is the root that judges its object), not what the
    // lists decide, not a function that gives back what it is given (a move
    // or a forward, `std::launder`: givesBackGiven; its result is followed).
    const auto *Callee = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
    if (givesBackGiven(Callee)) {
      silent(ESilent::GivesBack, Made);
      break;
    }
    // A call of code that isn't known: through a pointer
    // to a function or a member function, unless the solver resolves it to
    // exactly one function (then a call of that function), or a virtual
    // call that isn't final: what it is given is handed out, the holders
    // too.
    bool bUnknownCallee = false;
    if (Made.Op == EOp::Call)
      Callee = calledFunction(Made, S, Callee, bUnknownCallee);
    const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
    const unsigned Shift = Made.Op == EOp::Call && Method &&
                                   Method->isImplicitObjectMemberFunction()
                               ? 1
                               : 0;
    // (Of a call through a pointer resolved to one member function, its
    // object too: the lists' facts are only of direct calls.)
    const bool bResolved =
        Made.Op == EOp::Call &&
        callNotNamed(static_cast<ECall>(Made.Kind)) && !bUnknownCallee;
    for (unsigned k = bResolved ? 0 : Shift; k < Made.Operands.size(); ++k) {
      // (Of a `co_return` or `co_yield`, the value given to the promise:
      // judged as a return by (2b) above, from depth 1; the value itself is
      // the promise's copy.)
      if (llvm::is_contained(Listed, k) ||
          (k < 32 && ((Made.RvalueBound >> k) & 1)) ||
          ((Made.bCoreturn || Made.bYield) && k == CalledShift)) {
        silent(ESilent::JudgedAbove, Made);
        continue;
      }
      // By THE VIEW RELATION through the parameter's type (none: past the
      // parameters, or no declaration): an object made from it may keep it,
      // kept (in a constructor or destructor given away); of a `co_return` or
      // a `co_yield`, returned.
      const QualType Parameter =
          Callee && k >= Shift && k - Shift < Callee->getNumParams()
              ? Callee->getParamDecl(k - Shift)->getType()
              : QualType();
      // (the coordinator's decisions on the definition audit:
      // code that isn't known keeps what it is given: given away (X3, O4); a
      // pointer given by a reference to it, which the callee can keep or
      // re-point, is kept (O2: given away in a constructor).)
      const bool bPointerByReference =
          !Parameter.isNull() && Parameter->isReferenceType() &&
          Parameter.getNonReferenceType()->isPointerType();
      View(Made.Operands[k],
           bUnknownCallee ? EHow::Away
           : Made.Op == EOp::Construct || Made.bCoreturn || Made.bYield ||
                   bPointerByReference
               ? EHow::Kept
               : EHow::Given,
           Parameter, 0, bUnknownCallee);
    }
    // (The object of a call that isn't known: handed out too, through the
    // type the call takes it as: a virtual call's, its class's pointer.)
    if (bUnknownCallee)
      for (unsigned k = 0; k < Shift && k < Made.Operands.size(); ++k)
        View(Made.Operands[k], EHow::Given, Method->getThisType(), 0, true);
    // A holder given to generic code by a parameter generic in it
    // (genericParameter, the one predicate with genericRoot: such code's own
    // holder operations aren't judged there), as its object or an argument,
    // a changeable view of it at any depth (THE VIEW RELATION, of the
    // holder): a hand-out here, at the user's call. (Not what the lists
    // decide, a listed container's own operand; nor what is moved from,
    // swapped, exchanged or written whole, judged above; not a listed
    // container's own function, whose lists decide.)
    // (Also of a generic callee without a body here:
    // its body, wherever it is, is exempt by the same predicate, so its call
    // is the one place the holder's change can be judged. A callee that isn't
    // generic in the holder is judged nothing here: its body, in the unit
    // that defines it, judges its own uses of what it is given.)
    // (Nor a member function of a listed container or of an owner of
    // OwnerTypes, by the class it is a member of: what the lists and the
    // owner rows say of it, `operator->` of an owner made with the holder's
    // class.)
    const auto *OfMethod = dyn_cast_or_null<CXXMethodDecl>(Callee);
    const QualType MethodClass =
        OfMethod ? Context.getCanonicalTagType(OfMethod->getParent())
                 : QualType();
    // (And an access of an owner of the `pointer` kind: the rows' fact of
    // what it refers to, referredAccessOf; its other functions, a keeping
    // `operator=` given an address, are generic code as any template's.)
    const bool bContainerDecides =
        !MethodClass.isNull() && isListedContainer(MethodClass, Context) &&
        ownerKindOf(MethodClass, Context) == EOwnerKind::None;
    const bool bListsDecide =
        !MethodClass.isNull() &&
        (isListedContainer(MethodClass, Context) ||
         ownerKindOf(MethodClass, Context) != EOwnerKind::None ||
         !referredAccessOf(Callee).isNull());
    // A function of ConstructionFunctions constructs its class with the
    // arguments past its skip: judged as that construction, a call of the
    // class's constructor (generic in the holder only if one of its
    // constructors is: a constructor that isn't is judged in its body where
    // it is defined), the arguments before the skip as its own.
    std::optional<CConstruction> Construction;
    if (const auto *Written = dyn_cast_or_null<CallExpr>(
            static_cast<const Stmt *>(Made.Source)))
      Construction = constructionOf(Written, Context);
    // (A placement function that makes an object where its first argument
    // points, `std::construct_at(p, Args...)`: its other arguments are that
    // construction's, of the class it points to.)
    if (!Construction && Callee && !bUnknownCallee &&
        placementOfCallee(Callee) == EPlacement::Ends &&
        Callee->getNumParams() > 1 &&
        Callee->getParamDecl(0)->getType()->isPointerType())
      if (const CXXRecordDecl *Object =
              classOf(Callee->getParamDecl(0)->getType()->getPointeeType()))
        Construction = CConstruction{Object, 1};
    if (Construction && Construction->Class &&
        Construction->Class->hasDefinition() && Callee && !bUnknownCallee &&
        !bListsDecide) {
      const CXXRecordDecl *Class = Construction->Class->getDefinition();
      const unsigned First = Shift + Construction->Offset;
      const unsigned Count =
          Made.Operands.size() > First ? Made.Operands.size() - First : 0;
      // (The constructor it can call with that many arguments that is code
      // instantiated from a template, its own or its class's: generic code
      // where it is generic in the holder (genericParameter, judged per
      // holder); none, no generic one: judged in its body.)
      const CXXConstructorDecl *Target = nullptr;
      auto Consider = [&](const CXXConstructorDecl *Constructor) {
        if (!Target && Constructor && Constructor->isUserProvided() &&
            Constructor->getTemplateInstantiationPattern() &&
            Constructor->getNumParams() >= Count &&
            Constructor->getMinRequiredArguments() <= Count)
          Target = Constructor;
      };
      for (const CXXConstructorDecl *Constructor : Class->ctors())
        Consider(Constructor);
      for (const Decl *Each : Class->decls())
        if (const auto *Template = dyn_cast<FunctionTemplateDecl>(Each))
          for (const FunctionDecl *Specialization :
               snapshotOf(Template->specializations()))
            Consider(dyn_cast<CXXConstructorDecl>(Specialization));
      // (A constructor template of it that no specialization here made, the
      // construction made by a callee without a body here: generic code
      // whose instantiation can't be told; its arguments are given to the
      // callee's own parameters, generic code as any template's.)
      // (Each position that every such template takes by a pointer or a
      // reference to const is only read: bConst.)
      bool bUnmadeTemplate = false;
      llvm::SmallVector<bool, 4> bConst(Count, true);
      if (!Target)
        for (const Decl *Each : Class->decls())
          if (const auto *Template = dyn_cast<FunctionTemplateDecl>(Each);
              Template &&
              isa<CXXConstructorDecl>(Template->getTemplatedDecl()) &&
              Template->getTemplatedDecl()->getMinRequiredArguments() <=
                  Count &&
              (Template->getTemplatedDecl()->isVariadic() ||
               llvm::any_of(Template->getTemplatedDecl()->parameters(),
                            [](const ParmVarDecl *Parameter) {
                              return Parameter->isParameterPack();
                            }) ||
               Template->getTemplatedDecl()->getNumParams() >= Count)) {
            bUnmadeTemplate = true;
            const FunctionDecl *Pattern = Template->getTemplatedDecl();
            for (unsigned i = 0; i < Count; ++i) {
              const QualType Type =
                  i < Pattern->getNumParams()
                      ? Pattern->getParamDecl(i)->getType()
                      : QualType();
              if (Type.isNull() || Pattern->getParamDecl(i)->isParameterPack() ||
                  !(Type->isPointerType() || Type->isReferenceType()) ||
                  !Type->getPointeeType().isConstQualified())
                bConst[i] = false;
            }
          }
      if (!Target && bUnmadeTemplate) {
        GenericTarget = Callee;
        GenericShift = Shift;
        for (unsigned k = First; k < Made.Operands.size(); ++k)
          if (bConst[k - First])
            silent(ESilent::ConstView, Made);
          else
            Judge(Made.Operands[k], EHow::Given, nullptr, JudgeGeneric, {},
                  k - Shift < Callee->getNumParams()
                      ? Callee->getParamDecl(k - Shift)->getType()
                      : QualType(),
                  k < 32 && ((Made.RvalueBound >> k) & 1) ? 1u : 0u);
      } else if (!Target)
        silent(ESilent::NotGenericCallee, Made);
      else {
        GenericTarget = Target;
        GenericShift = First;
        for (unsigned k = First; k < Made.Operands.size(); ++k)
          Judge(Made.Operands[k], EHow::Given, nullptr, JudgeGeneric, {},
                Target->getParamDecl(k - First)->getType(),
                k < 32 && ((Made.RvalueBound >> k) & 1) ? 1u : 0u);
      }
    } else if (Callee && !bUnknownCallee &&
               (!bListsDecide || bContainerDecides) &&
               placementOfCallee(Callee) == EPlacement::None &&
               !(Shift && llvm::is_contained(Listed, 0u) &&
                 !bContainerDecides)) {
      GenericTarget = Callee;
      GenericShift = Shift;
      for (unsigned k = 0; k < Made.Operands.size(); ++k) {
        // (Of a listed container's function, the lists decide what it does
        // to the container, its object (and a listed container given):
        // every other operand is given to code like any other.)
        if (llvm::is_contained(Listed, k) ||
            (k < 32 && ((Made.Replaced >> k) & 1)) ||
            (bContainerDecides && k < Shift)) {
          silent(ESilent::JudgedAbove, Made);
          continue;
        }
        QualType Through;
        if (k < Shift)
          Through = Method->getThisType();
        else if (k - Shift < Callee->getNumParams())
          Through = Callee->getParamDecl(k - Shift)->getType();
        // (Bound to an rvalue reference: the object itself is what is moved
        // from, judged above; what it refers or points to, from depth 1, is
        // given to the generic code as any operand's: `fg_Keep(&mp_State)`
        // of a forwarding `T &&`.)
        Judge(Made.Operands[k], EHow::Given, nullptr, JudgeGeneric, {},
              Through,
              k < 32 && ((Made.RvalueBound >> k) & 1) ? 1u : 0u);
      }
    }
    break;
  }
  // (3) an end of its lifetime.
  case EOp::EndLife:
    Judge(Made.Target, EHow::Removed, nullptr,
          JudgeMember | JudgeHolder | JudgeEnds |
              (Made.bDeleted ? JudgeFlagOverwritten : 0u));
    break;
  case EOp::Ends:
    for (const CEnd &End : Made.Ends)
      Judge(End.Object, EHow::Removed, nullptr,
            JudgeMember | JudgeHolder | JudgeEnds);
    break;
  // Kept where the solver doesn't follow it: stored into memory (anything
  // but a local the solver keeps exact: a variable, an element of a local
  // array, a closure's capture), a changeable view.
  case EOp::Store: {
    Judge(Made.Target, EHow::Removed, nullptr, JudgeRepresentation);
    if (!bHandOuts) {
      silent(ESilent::NoPhaseRows, Made);
      break;
    }
    // (A store of nothing: the lowering's store of an object's whole
    // initialization, whose parts are their own stores.)
    if (Made.Operands.empty()) {
      silent(ESilent::NoOperandUse, Made);
      break;
    }
    // By the destination's type (of a place, its own; else as written).
    const QualType Into = Made.Target.Kind == EOperand::Place
                              ? Solver.placeType(Made.Target.Id)
                              : Made.Type;
    bool bFollowed = Made.Target.Kind == EOperand::Place &&
                     entriesStoreFollowed(Made.Target.Id);
    // A temporary the solver doesn't keep exact (its address given to a
    // call, a reference parameter bound to it) lives for the full
    // expression: what it holds is given to what the call does with it.
    const bool bArgument =
        Made.Target.Kind == EOperand::Place &&
        Solver.place(Made.Target.Id).Root == ERoot::Temporary &&
        Solver.place(Made.Target.Id).Path.empty();
    // (Captured by reference into closures that leave, every use of its
    // address such a capture (entriesCapturedBy): a store into the local is
    // judged where it is made only when a capture reaches it (the closure
    // may live and see it); a store before every capture is judged at each
    // capture it reaches, as what the closure leaves with (below).)
    bool bBeforeCaptures = false;
    // (Into the local or a part of it, an element of a local array.)
    // (Not a member of a local struct: a store there is a change where it
    // is made, by the definition.)
    int Whole = Made.Target.Kind == EOperand::Place
                    ? static_cast<int>(Made.Target.Id)
                    : -1;
    while (Whole >= 0 && !Solver.place(static_cast<unsigned>(Whole)).Path.empty())
      Whole = Solver.place(static_cast<unsigned>(Whole)).Path.back().Kind ==
                      EStep::Element
                  ? Solver.parentOf(static_cast<unsigned>(Whole))
                  : -1;
    // (An element of a local array that a closure that leaves captures by
    // reference: the closure may see it, so the store isn't followed here;
    // H3: a change where it is stored once a capture reaches it.)
    if (bFollowed && Whole >= 0 &&
        static_cast<unsigned>(Whole) != Made.Target.Id &&
        !entriesCapturedBy(static_cast<unsigned>(Whole)).empty())
      bFollowed = false;
    if (!bFollowed && Whole >= 0)
      if (const auto Captures = entriesCapturedBy(static_cast<unsigned>(Whole));
          !Captures.empty()) {
        llvm::SmallVector<const CInstruction *, 2> Reaching;
        reachingIn(Captures, {CurrentBlock, CurrentIndex}, Reaching);
        bBeforeCaptures = llvm::none_of(Reaching, [&](const CInstruction *Each) {
          return Each != ReachingEntry && Each != ReachingAll;
        });
        // (The local itself, a pointer, every capture of it by one closure
        // class.)
        const auto *Local = dyn_cast_or_null<VarDecl>(
            Solver.place(static_cast<unsigned>(Whole)).anchorDecl());
        if (!bBeforeCaptures && static_cast<unsigned>(Whole) == Made.Target.Id &&
            Local && Local->getType()->isPointerType()) {
          bool bOne = true;
          for (const CReachingStore &Each : Captures) {
            const int Closure = Solver.parentOf(Each.Made->Target.Id);
            const CXXRecordDecl *Class =
                Closure >= 0
                    ? classOf(Solver.placeType(static_cast<unsigned>(Closure)))
                    : nullptr;
            if (!Class || (CapturedInto && CapturedInto != Class))
              bOne = false;
            else
              CapturedInto = Class;
          }
          if (!bOne)
            CapturedInto = nullptr;
          if (CapturedInto)
            CapturedLocal = Local;
        }
      }
    // (The capture itself: what the stores reaching it put into the local,
    // by THE VIEW RELATION through the local's type, kept where the closure
    // is made.)
    if (Made.Operands[0].Kind == EOperand::Address &&
        llvm::any_of(entriesCapturedBy(Made.Operands[0].Id),
                     [&](const CReachingStore &Each) {
                       return Each.Made == &Made;
                     })) {
      const unsigned Local = Made.Operands[0].Id;
      // (An object: itself, a holder, an owner by what it refers to.)
      if (const QualType Object = Solver.placeType(Local);
          !Object.isNull() && Object->isRecordType())
        View(Made.Operands[0], EHow::Kept,
             Context.getLValueReferenceType(Object), 0, true);
      // (Of the local and of each part of it stored into.)
      reachingIndex();
      llvm::SmallVector<unsigned, 4> Parts;
      for (const auto &[Part, Each] : ReachingStoresOf) {
        int Up = static_cast<int>(Part);
        while (Up >= 0 && Up != static_cast<int>(Local))
          Up = !Solver.place(static_cast<unsigned>(Up)).Path.empty() &&
                       Solver.place(static_cast<unsigned>(Up))
                               .Path.back()
                               .Kind == EStep::Element
                   ? Solver.parentOf(static_cast<unsigned>(Up))
                   : -1;
        if (Up >= 0)
          Parts.push_back(Part);
      }
      llvm::sort(Parts);
      for (const unsigned Part : Parts) {
        llvm::SmallVector<const CInstruction *, 4> Stores;
        reachingStores(Part, {CurrentBlock, CurrentIndex}, Stores);
        // (An exceptional way: every store of it.)
        if (llvm::is_contained(Stores, ReachingAll)) {
          Stores.clear();
          for (const CReachingStore &Each : ReachingStoresOf.lookup(Part))
            Stores.push_back(Each.Made);
        }
        for (const CInstruction *Each : Stores)
          if (Each != ReachingEntry && Each != ReachingAll &&
              Each->Target.Kind == EOperand::Place &&
              Each->Target.Id == Part && !Each->Operands.empty())
            View(Each->Operands[0], EHow::Kept, Solver.placeType(Part), 0,
                 true, true);
      }
    }
    if (bFollowed) {
      silent(ESilent::StoreFollowed, Made);
      break;
    }
    if (bBeforeCaptures) {
      silent(ESilent::BeforeCaptures, Made);
      break;
    }
    // By THE VIEW RELATION through the destination's type; a whole object of
    // class type stored, as itself.
    // (A pointer in such a temporary, bound to a reference to a pointer,
    // `T *&&`, `T *const &`, a forwarding `T &&`: the callee is given the
    // pointer's slot, from which it can keep the pointer: a keeping, given
    // away in a constructor (NY3, the coordinator's decision);
    // a holder's address there as before.)
    if (!Into.isNull() && Into->isRecordType())
      Judge(Made.Operands[0], bArgument ? EHow::Given : EHow::Kept,
            classOf(Into));
    else
      View(Made.Operands[0],
           bArgument && (Into.isNull() || !Into->isPointerType())
               ? EHow::Given
               : EHow::Kept,
           Into, 0, !bArgument);
    break;
  }
  // Returned by a changeable reference or pointer.
  case EOp::Ret: {
    const auto *Function = dyn_cast_or_null<FunctionDecl>(IR.Owner);
    if (!bHandOuts) {
      silent(ESilent::NoPhaseRows, Made);
      break;
    }
    // (A return of nothing, or of a root that isn't a function: a default
    // member initializer's value is its member's initialization, a store.)
    if (!Function || Made.Operands.empty()) {
      silent(ESilent::NoOperandUse, Made);
      break;
    }
    // By THE VIEW RELATION through the result's type.
    View(Made.Operands[0], EHow::Kept, Function->getReturnType(), 0, true);
    break;
  }
  // Its address as an integer, or as other bytes (a view of its
  // representation): to an integer; to a pointer of another type that isn't
  // to const (`ptr bits`, Type: what it points to; a pointer to const only
  // reads the bytes, `memcpy`'s source); `dynamic_cast` to `void *` (a
  // `ptr dynamic` to a class designates the object, followed); a pointer made
  // from a pointer's bits, `__builtin_bit_cast(T *, p)` (`ptr fromint` of
  // what designates changeably, not of an integer made from one).
  case EOp::Pointer: {
    const EConversion Conversion = conversionOf(Made);
    if (Conversion == EConversion::None) {
      silent(ESilent::ConstConversion, Made);
      break;
    }
    const unsigned Of =
        JudgeMember |
        (Conversion == EConversion::Changeable ? JudgeChangeable : 0u);
    if (Made.Operands.empty()) {
      silent(ESilent::NoOperandUse, Made);
      break;
    }
    // (A pointer's bits made a pointer to the class of the object it points
    // to again, `static_cast<CMap *>(pRaw)`, designate that object: no
    // conversion of its address (one to `void *` was judged where formed; one
    // to `const void *` only reads), the solver follows it.)
    if (static_cast<EPointer>(Made.Kind) == EPointer::Bits &&
        !Made.Type.isNull())
      if (const CXXRecordDecl *To = classOf(Made.Type);
          To && To->hasDefinition()) {
        // (Every PLACE the bytes carry: what isn't a place, `unknown`, null,
        // designates no collection, "unknown is not M"; in a closure's root a
        // call on its `this` capture gives the capture's open contents too.)
        const CValue Bytes = Solver.valueOf(S, Made.Operands[0]);
        const bool bAll =
            llvm::any_of(Bytes.Targets,
                         [](const CTarget &Target) {
                           return Target.kind() == ETarget::Place;
                         }) &&
            llvm::all_of(Bytes.Targets, [&](const CTarget &Target) {
              if (Target.kind() != ETarget::Place)
                return Target.kind() != ETarget::Function;
              const CXXRecordDecl *Each =
                  classOf(Solver.placeType(Target.id()));
              return Each && Each->hasDefinition() &&
                     (Each->getCanonicalDecl() == To->getCanonicalDecl() ||
                      Each->isDerivedFrom(To) || To->isDerivedFrom(Each));
            });
        if (bAll) {
          silent(ESilent::CastBack, Made);
          break;
        }
      }
    const unsigned Changeable = Of & JudgeChangeable;
    if (bHandOuts)
      Judge(Made.Operands[0], EHow::Kept, nullptr, JudgeMember | Changeable);
    // (What the converted address reaches by loads: views, THE VIEW
    // RELATION; not of the cast back, followed no further.)
    if (bHandOuts && !Changeable)
      View(Made.Operands[0], EHow::Kept, QualType(), 1);
    // Of a holder, a view of its representation, which can write it whole.
    Judge(Made.Operands[0], EHow::Removed, nullptr, JudgeHolder | Changeable);
    break;
  }
  // What the lowering can't tell.
  case EOp::Unknown:
    if (!bHandOuts) {
      silent(ESilent::NoPhaseRows, Made);
      break;
    }
    for (const COperand &Operand : Made.Operands) {
      Judge(Operand, EHow::Away);
      View(Operand, EHow::Away, QualType(), 1);
    }
    break;
  case EOp::Field:
  case EOp::Base:
  case EOp::Element:
  case EOp::Deref:
  case EOp::Addr:
  case EOp::Load:
  case EOp::PtrAdd:
  case EOp::Compute:
  case EOp::Move:
    silent(ESilent::FollowedValue, Made);
    break;
  case EOp::MkClosure:
  case EOp::Suspend:
  case EOp::Coret:
  case EOp::RampRet:
  case EOp::Throw:
  case EOp::InitDone:
  case EOp::Decl:
  case EOp::Unwound:
  case EOp::Param:
  case EOp::CatchParam:
  case EOp::Default:
  case EOp::Point:
    silent(ESilent::NoOperandUse, Made);
    break;
  // A pointer to a member the rows follow formed: what is done through it
  // isn't followed, so a removal through it can't be verified against the
  // pointers declared DMibActorEntryCleared of it.
  case EOp::FormFn: {
    const auto *Field = dyn_cast_or_null<FieldDecl>(Made.Declaration);
    // (A pointer to a function formed: its calls are calls, of the function
    // the solver resolves it to, or of code that isn't known: given away.)
    if (!Field) {
      silent(ESilent::FollowedValue, Made);
      break;
    }
    // A pointer to a member that holds such members formed: what is done
    // through it isn't followed, a change of each where formed.
    if (!entriesFollowed(Field)) {
      llvm::SmallVector<const FieldDecl *, 4> Held, Elements;
      phaseHeldEntries(Field->getType(), Held, Elements, Context);
      bool bReported = false;
      for (const FieldDecl *Member : Held)
        if (carries(Member, EAnnotation::ActorEntries)) {
          entriesReport(Made, CRowFinding::EKind::Changed, Member);
          bReported = true;
        }
      if (!bReported)
        silent(ESilent::HoldsNoFollowed, Made);
      break;
    }
    // (A pointer to the member itself: reported where it is formed, the
    // check's own rule.)
    silent(ESilent::MemberPointerReported, Made);
    if (hasRow(Rows, EAnnotation::ActorEntryCleared, ECell::Sink,
               ESite::Removal))
      for (const FieldDecl *Pointer : entryClearedPointers(Field)) {
        if (!ClearedDone.insert({&Made, Pointer}).second) {
          silent(ESilent::ClearedNotARemoval, Made);
          continue;
        }
        CRowFinding Finding;
        Finding.Kind = CRowFinding::EKind::Unproven;
        Finding.Annotation = EAnnotation::ActorEntryCleared;
        Finding.At = Made.Source;
        Finding.Anchor = Made.Anchor;
        Finding.Declared = Pointer;
        Finding.Parameter = Field;
        Report(Finding);
      }
    break;
  }
  }
  entriesHandles(Made, S);
  // (Kept into a member that names its referent, entriesReferring.)
  KeptInto = nullptr;
  if (Made.Op == EOp::Store && Made.Target.Kind == EOperand::Place)
    if (const CPlace &Into = Solver.place(Made.Target.Id);
        !Into.Path.empty() && Into.Path.back().Kind == EStep::Field)
      if (const auto *Field =
              dyn_cast_or_null<FieldDecl>(Into.Path.back().Declaration);
          Field && entriesReferring(Field)) {
        // (A member of the own object: the decision C1, it may keep only a
        // collection of its own object.)
        bool bOwn = false, bByValue = false, bThisItself = false;
        size_t First = 0;
        const CXXRecordDecl *Start = nullptr;
        if (entriesOwnRoot(Into, First, bThisItself, Start))
          entriesOwnPath(Into, First, Into.Path.size() - 1, bThisItself, Start,
                         bOwn, bByValue);
        if (bOwn)
          KeptInto = Field;
      }
  auto Reset = llvm::make_scope_exit([&] { FreshRemovalOperand = nullptr; });
  // (Of a closure's store into a local of its maker it captures by
  // reference: its out-parameter, ESilent::ClosureOutParameter.)
  const VarDecl *OutVariable = nullptr;
  const llvm::SaveAndRestore<const CXXRecordDecl *> OutOf(
      OutParameterOf, closureOutParameter(Made, OutVariable));
  const llvm::SaveAndRestore<const VarDecl *> OutLocal(OutParameter,
                                                       OutVariable);
  const llvm::SaveAndRestore<const CXXRecordDecl *> CapturedClosure(
      StoreCapturedInto, CapturedInto);
  const llvm::SaveAndRestore<const VarDecl *> CapturedVariable(
      StoreCapturedLocal, CapturedLocal);
  for (const auto &[Operand, How, Of, Position, Applies, Key, Through, From] :
       Judged) {
    FreshRemovalOperand = &Operand;
    const llvm::SaveAndRestore<bool> ConstPromise(
        bConstPromiseValue, (Applies & JudgeGeneric) && ConstPromiseOperand &&
                                Operand == *ConstPromiseOperand);
    const llvm::SaveAndRestore<bool> ValuePromise(
        bValuePromise, (Applies & JudgeGeneric) && ValuePromiseOperand &&
                           Operand == *ValuePromiseOperand);
    CValue Value = Solver.valueOf(S, Operand);
    if (Applies & (JudgeView | JudgeGeneric)) {
      const llvm::SaveAndRestore<unsigned> Shift(
          CaptureContentShift, Applies & JudgeCaptureContent ? 1u : 0u);
      entriesViews(Made, S, Value, Through, How, entriesAt(Made, Position),
                   From, Applies & JudgeGeneric ? GenericTarget : nullptr,
                   Applies & JudgeGeneric && Position >= GenericShift
                       ? Position - GenericShift
                       : ~0u,
                   Applies & JudgeHolders);
      continue;
    }
    if (Applies & JudgeReferent)
      Value = Solver.load(S, Value);
    for (const CTarget &Target : Value.Targets) {
      if (Solver.overBudget())
        return silent(ESilent::OverBudget, Made);
      if (Target.kind() != ETarget::Place) {
        // (What can't be told that the instruction takes as a holder of a
        // phase flag, a bodiless accessor's result: the holder it may be,
        // designatedHolder; not where a place of the value is one of that
        // class, which the contract's unknown stands beside.)
        if ((Applies & (JudgeFlagMoved | JudgeFlagOverwritten)) &&
            Target.kind() == ETarget::Unknown && Of &&
            llvm::none_of(Value.Targets, [&](const CTarget &Each) {
              return Each.kind() == ETarget::Place &&
                     !designatedHolder(Solver.placeType(Each.id()), Of,
                                       holdsPhaseFlag)
                          .isNull();
            })) {
          entriesFlag(Made, ~0u, Of, Applies & JudgeFlagMoved);
          continue;
        }
        silent(ESilent::NotAPlace, Made);
        continue;
      }
      if ((Applies & JudgeChangeable) && !Target.mut()) {
        silent(ESilent::ConstView, Made);
        continue;
      }
      // (What the path limit cut, judged here: the root is refused.)
      if (Solver.phaseCutPlace(Target.id()))
        Solver.noteCutJudged();
      // What an rvalue-reference parameter refers to, moved from in the
      // callee: its caller gave it to be moved from (judged at the caller's
      // binding), the move is the callee's right.
      if (Applies & JudgeMovedFrom)
        if (const CPlace &Moved = Solver.place(Target.id());
            Moved.Root == ERoot::ParamReferent)
          if (const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(
                  Moved.anchorDecl());
              Parameter && Parameter->getType()->isRValueReferenceType()) {
            silent(ESilent::MovedFromParameter, Made);
            continue;
          }
      if (Applies & JudgeRepresentation)
        entriesRepresentation(Made, Target.id(), entriesAt(Made, Position));
      if (Applies & JudgeMember)
        entriesFinding(Made, How, Target.id(), Of, entriesAt(Made, Position),
                       Key ? &Key : nullptr, &S);
      if (Applies & (JudgeHolder | JudgeElements))
        entriesHolder(Made, How, Target.id(), Of, entriesAt(Made, Position),
                      !(Applies & JudgeHolder), Applies & JudgeEnds,
                      Applies & JudgeByValue);
      if (Applies & (JudgeFlagMoved | JudgeFlagOverwritten))
        entriesFlag(Made, Target.id(), Of, Applies & JudgeFlagMoved);
    }
  }
}

void CVerification::entriesFlag(const CInstruction &Made, unsigned Place,
                                const CXXRecordDecl *Of, bool bMovedOut) {
  // (What can't be told: the holder the instruction takes it as.)
  if (Place == ~0u) {
    const QualType Type = designatedHolder(QualType(), Of, holdsPhaseFlag);
    if (Type.isNull())
      return silent(ESilent::NotAPlace, Made);
    return entriesFlagOf(Made, Type, false, bMovedOut);
  }
  // (Somewhere in an object, `&mp_State + 0`: that object.)
  while (!Solver.place(Place).Path.empty() &&
         Solver.place(Place).Path.back().Kind == EStep::Any &&
         Solver.parentOf(Place) >= 0)
    Place = static_cast<unsigned>(Solver.parentOf(Place));
  // (A listed collection's or an owner's own code, on its own object: the
  // lists and the owner facts decide at the user's call.)
  if (listedOwnObject(Place))
    return silent(ESilent::ListedOwnObject, Made);
  // (A temporary of the full expression; one whose lifetime a reference
  // extends lives as a local does.)
  if (const CPlace &Object = Solver.place(Place);
      Object.Root == ERoot::Temporary) {
    const auto *Materialized =
        dyn_cast_or_null<MaterializeTemporaryExpr>(Object.anchorStmt());
    if (!Materialized || !Materialized->getExtendingDecl())
      return silent(ESilent::FlagOfTemporary, Made);
  }
  // (Ended through a virtual destructor: the most derived object the place
  // names.)
  const auto *Deleted = Made.bDeleted ? dyn_cast_or_null<CXXDeleteExpr>(
                                            Made.Source)
                                      : nullptr;
  const CXXRecordDecl *DeletedClass =
      Deleted ? Deleted->getDestroyedType()->getAsCXXRecordDecl() : nullptr;
  const bool bVirtualEnd = DeletedClass && DeletedClass->hasDefinition() &&
                           DeletedClass->getDestructor() &&
                           DeletedClass->getDestructor()->isVirtual();
  if (bVirtualEnd)
    while (!Solver.place(Place).Path.empty() &&
           Solver.place(Place).Path.back().Kind == EStep::Base &&
           Solver.parentOf(Place) >= 0)
      Place = static_cast<unsigned>(Solver.parentOf(Place));
  QualType Type = Solver.placeType(Place);
  const CXXRecordDecl *Class =
      Type.isNull() ? nullptr
                    : Type.getNonReferenceType()
                          ->getBaseElementTypeUnsafe()
                          ->getAsCXXRecordDecl();
  if (Of) {
    // (Of the class the instruction takes it as: a place of a class neither
    // it, derived from it nor a base of it, nor holding one by its layout
    // (designatedHolder), is what the solver joins into the operand's value,
    // not what it acts on.)
    if (designatedHolder(Type, Of, holdsPhaseFlag).isNull())
      return silent(ESilent::NotOfTheClass, Made);
    // (What the instruction acts on: an object of that class, as written.)
    Type = Context.getCanonicalTagType(Of);
  } else if (Type.isNull())
    return silent(ESilent::TypelessPlace, Made);
  return entriesFlagOf(Made, Type, bVirtualEnd, bMovedOut);
}

void CVerification::entriesFlagOf(const CInstruction &Made, QualType Type,
                                  bool bVirtualEnd, bool bMovedOut) {
  // (The one answer per class first: the flag itself only of a holder.)
  llvm::SmallVector<const FieldDecl *, 1> Flags;
  if (holdsPhaseFlag(Type.getNonReferenceType()))
    phaseHeldFlags(Type.getNonReferenceType(), Flags, /*bFirst=*/true);
  // (Of a class that holds none, ended through a virtual destructor: a class
  // of the unit derived from it that holds one may be what ends.)
  if (Flags.empty() && bVirtualEnd && Credits && Credits->FlagRecord)
    if (const CXXRecordDecl *Class =
            Type.getNonReferenceType()->getAsCXXRecordDecl())
      if (const auto It =
              Credits->FlagRecord->HolderBases.find(Class->getCanonicalDecl());
          It != Credits->FlagRecord->HolderBases.end())
        Flags.push_back(It->second);
  if (Flags.empty())
    return silent(ESilent::HoldsNoFlag, Made);
  if (!FlagsReported.insert({&Made, Flags.front()}).second)
    return silent(ESilent::FlagReported, Made);
  CRowFinding Finding;
  Finding.Kind = CRowFinding::EKind::PhaseFlag;
  Finding.Annotation = EAnnotation::ActorEntries;
  Finding.At = Made.Source;
  Finding.Anchor = Made.Anchor;
  Finding.Declared = Flags.front();
  Finding.bFlagMovedOut = bMovedOut;
  Report(Finding);
}

bool entriesReferring(const FieldDecl *Field) {
  if (!Field || !carries(Field, EAnnotation::ActorEntries))
    return false;
  const QualType Type = Field->getType();
  return (Type->isReferenceType() || Type->isPointerType()) &&
         isListedContainer(Type->getPointeeType(),
                           Field->getASTContext());
}

bool entriesFollowed(const Decl *Declared) {
  const auto *Field = dyn_cast_or_null<FieldDecl>(Declared);
  return Field && (carries(Field, EAnnotation::ActorEntries) ||
                   !entryClearedPointers(Field).empty());
}

bool phaseFlagMember(const Decl *Declared) {
  return isa_and_nonnull<FieldDecl>(Declared) &&
         annotatedPhases(Declared, AnnotationActorPhaseFlag).has_value();
}

void phaseHeldFlags(QualType Type,
                    llvm::SmallVectorImpl<const FieldDecl *> &Flags,
                    bool bFirst) {
  // Each class once, also of a deep hierarchy, or one that holds itself
  // through an owning pointer, also the elements of an array that is
  // replaced as a whole, `fg_Swap(mp_States, Empty)`.
  if (Type.isNull())
    return;
  llvm::SmallVector<QualType, 8> Work{
      QualType(Type->getBaseElementTypeUnsafe(), 0)};
  llvm::SmallPtrSet<const CXXRecordDecl *, 16> Visited;
  while (!Work.empty()) {
    const auto *Record = Work.pop_back_val()->getAsCXXRecordDecl();
    if (!Record || !Record->hasDefinition() ||
        !Visited.insert(Record->getDefinition()).second)
      continue;
    Record = Record->getDefinition();
    // Also through an owning pointer, `TCSharedPointer<CState>`, whose
    // replacement replaces the flag, but not a handle to an actor.
    if (const QualType Owned = ownedType(Record); !Owned.isNull()) {
      const CXXRecordDecl *OwnedRecord = Owned->getAsCXXRecordDecl();
      if (OwnedRecord && !isActorClass(OwnedRecord))
        Work.push_back(Owned);
      continue;
    }
    for (const FieldDecl *Field : Record->fields()) {
      if (phaseFlagMember(Field)) {
        Flags.push_back(Field);
        if (bFirst)
          return;
        continue;
      }
      // Also in the elements of an array.
      const QualType Held =
          QualType(Field->getType()->getBaseElementTypeUnsafe(), 0);
      if (!Held->isReferenceType() && !Held->isPointerType())
        Work.push_back(Held);
    }
    // Also one it inherits.
    for (const CXXBaseSpecifier &Base : Record->bases())
      Work.push_back(Base.getType());
  }
}

namespace {
/// Of each class (its definition), whether an object of it holds a phase
/// flag (holdsPhaseFlag), by the lists it was answered with (each check's
/// vocabulary: OwnerTypes), which the checks run in turn with: 1, holds one;
/// 0, holds none; -1, being answered (a class that holds itself through an
/// owning pointer).
struct CFlagHolders {
  llvm::DenseMap<const CVocabulary *,
                 llvm::DenseMap<const CXXRecordDecl *, int8_t>>
      ByVocabulary;
};
using CFlagHolds = llvm::DenseMap<const CXXRecordDecl *, int8_t>;
} // namespace

/// holdsPhaseFlag of \p Record's objects, phaseHeldFlags' closure answered
/// per class: \p bCycle is set when the answer (false) depended on a class
/// still being answered, which is then not remembered (its answer may still
/// be true by that class).
static bool recordHoldsPhaseFlag(const CXXRecordDecl *Record,
                                 CFlagHolds &Memo, bool &bCycle) {
  if (!Record || !Record->hasDefinition())
    return false;
  Record = Record->getDefinition();
  if (const auto It = Memo.find(Record); It != Memo.end()) {
    if (It->second < 0)
      bCycle = true;
    return It->second > 0;
  }
  Memo[Record] = -1;
  bool bMine = false;
  auto Of = [&](QualType Type) {
    return recordHoldsPhaseFlag(
        Type.isNull() ? nullptr
                      : Type->getBaseElementTypeUnsafe()->getAsCXXRecordDecl(),
        Memo, bMine);
  };
  bool bHolds = false;
  // (As phaseHeldFlags: through an owning pointer, what it owns if that isn't
  // an actor, and nothing of its own members.)
  if (const QualType Owned = ownedType(Record); !Owned.isNull()) {
    const CXXRecordDecl *OwnedRecord = Owned->getAsCXXRecordDecl();
    bHolds = OwnedRecord && !isActorClass(OwnedRecord) && Of(Owned);
  } else {
    for (const FieldDecl *Field : Record->fields()) {
      if (phaseFlagMember(Field)) {
        bHolds = true;
        break;
      }
      const QualType Held =
          QualType(Field->getType()->getBaseElementTypeUnsafe(), 0);
      if (!Held->isReferenceType() && !Held->isPointerType() && Of(Held)) {
        bHolds = true;
        break;
      }
    }
    if (!bHolds)
      for (const CXXBaseSpecifier &Base : Record->bases())
        if (Of(Base.getType())) {
          bHolds = true;
          break;
        }
  }
  if (bHolds || !bMine)
    Memo[Record] = bHolds ? 1 : 0;
  else {
    Memo.erase(Record);
    bCycle = true;
  }
  return bHolds;
}

bool holdsPhaseFlag(QualType Type) {
  if (Type.isNull())
    return false;
  const CXXRecordDecl *Record =
      Type->getBaseElementTypeUnsafe()->getAsCXXRecordDecl();
  if (!Record || !Record->hasDefinition())
    return false;
  CFlagHolds &Memo = astCache<CFlagHolders>(Record->getASTContext())
                         .ByVocabulary[&vocabulary()];
  bool bCycle = false;
  const bool bHolds = recordHoldsPhaseFlag(Record, Memo, bCycle);
  // (The class asked: a false answer is its own, whatever it went through.)
  if (!bHolds)
    Memo[Record->getDefinition()] = 0;
  return bHolds;
}

/// Whether a pointer to \p Pointee can point to any object: `void`, a
/// character or a byte type.
static bool erasedPointee(QualType Pointee) {
  Pointee = Pointee.getCanonicalType().getUnqualifiedType();
  return Pointee->isVoidType() || Pointee->isAnyCharacterType() ||
         Pointee->isStdByteType();
}

void flagSinkOperands(const Expr *E,
                      llvm::SmallVectorImpl<CFlagSinkOperand> &Out) {
  // The object an operand gives: its own (\p bPointer false) or what it
  // points to, as the type the operand is written with (past parentheses
  // and the implicit conversions to the sink's parameter; an array: its
  // elements). A pointer to what is no class, `int *` as well as `void *`
  // and bytes, and a pointer made from an integer, can point to anything:
  // erased.
  auto Add = [&](EFlagSink Kind, const Expr *Operand, bool bPointer) {
    if (!Operand)
      return;
    CFlagSinkOperand Each;
    Each.Kind = Kind;
    Each.Operand = Operand->IgnoreParenCasts();
    QualType Type = bPointer ? Operand->IgnoreParenImpCasts()->getType()
                             : Each.Operand->getType();
    Type = Type.getNonReferenceType();
    if (Type.isNull() || Type->isDependentType())
      return;
    if (bPointer) {
      if (const ArrayType *Array = Type->getAsArrayTypeUnsafe())
        Type = Array->getElementType();
      else if (Type->isPointerType())
        Type = Type->getPointeeType();
      else if (Type->isIntegralOrEnumerationType())
        Type = QualType();
      else
        return;
      if (Type.isNull() || erasedPointee(Type) ||
          !Type->getBaseElementTypeUnsafe()->isRecordType()) {
        Each.bErased = true;
        Out.push_back(Each);
        return;
      }
    }
    Each.Object = Type;
    Out.push_back(Each);
  };
  if (const auto *Delete = dyn_cast<CXXDeleteExpr>(E)) {
    Add(EFlagSink::Delete, Delete->getArgument(), true);
    return;
  }
  if (const auto *New = dyn_cast<CXXNewExpr>(E)) {
    if (New->getNumPlacementArgs() < 1)
      return;
    const size_t First = Out.size();
    Add(EFlagSink::Placement, New->getPlacementArg(0), true);
    // (Over what can be any object, an object of a class made there: the
    // object it makes again is of that class.)
    if (Out.size() > First && Out.back().bErased &&
        New->getAllocatedType()->getAsCXXRecordDecl()) {
      Out.back().bErased = false;
      Out.back().Object = New->getAllocatedType();
    }
    return;
  }
  const FunctionDecl *Callee = nullptr;
  llvm::ArrayRef<const Expr *> Arguments;
  unsigned Shift = 0;
  if (const auto *Construct = dyn_cast<CXXConstructExpr>(E)) {
    Callee = Construct->getConstructor();
    Arguments = llvm::ArrayRef<const Expr *>(Construct->getArgs(),
                                             Construct->getNumArgs());
  } else if (const auto *Call = dyn_cast<CallExpr>(E)) {
    Callee = Call->getDirectCallee();
    if (!Callee)
      return;
    Arguments =
        llvm::ArrayRef<const Expr *>(Call->getArgs(), Call->getNumArgs());
    const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
    // (A member operator's first argument is its object.)
    if (isa<CXXOperatorCallExpr>(Call) && Method &&
        Method->isImplicitObjectMemberFunction())
      Shift = 1;
    // The object of a member function qualified `&&` that isn't const.
    if (Method && Method->isImplicitObjectMemberFunction() &&
        Method->getRefQualifier() == RQ_RValue && !Method->isConst()) {
      if (const auto *Member = dyn_cast<CXXMemberCallExpr>(Call))
        Add(EFlagSink::RvalueBound, Member->getImplicitObjectArgument(),
            false);
      else if (Shift && !Arguments.empty())
        Add(EFlagSink::RvalueBound, Arguments[0], false);
    }
    // A function of placementOfCallee given the object, by reference or by
    // a pointer.
    if (!Arguments.empty() && placementOfCallee(Callee) != EPlacement::None)
      Add(EFlagSink::Placement, Arguments[0],
          !(Callee->getNumParams() > 0 &&
            Callee->getParamDecl(0)->getType()->isReferenceType()));
  }
  if (!Callee)
    return;
  for (unsigned k = Shift; k < Arguments.size(); ++k)
    if (k - Shift < Callee->getNumParams())
      if (const QualType Type = Callee->getParamDecl(k - Shift)->getType();
          Type->isRValueReferenceType() &&
          !Type.getNonReferenceType().isConstQualified())
        Add(EFlagSink::RvalueBound, Arguments[k], false);
}

void phaseHeldEntries(QualType Type,
                      llvm::SmallVectorImpl<const FieldDecl *> &Held,
                      llvm::SmallVectorImpl<const FieldDecl *> &Elements,
                      const ASTContext &Context,
                      llvm::DenseSet<const CXXRecordDecl *> *Empty) {
  auto Carries = [](const FieldDecl *Field) { return entriesFollowed(Field); };
  Type = Type.getNonReferenceType();
  heldFields(Type, Carries, Held, Empty);
  const auto *Class = dyn_cast_or_null<ClassTemplateSpecializationDecl>(
      Type->getBaseElementTypeUnsafe()->getAsCXXRecordDecl());
  // (A weak pointer owns nothing; a shared or unique one's owned type is
  // what it holds, above.)
  if (!Class ||
      ownerKindOf(Context.getCanonicalTagType(Class), Context) ==
          EOwnerKind::Weak)
    return;
  // (Of a class no list names, only what its layout can hold: a class made
  // with the holder's class that holds none, `TCTaker<CState>` with a virtual
  // `f_Take(t_CType &)`, holds no element; a listed container or an owner of
  // OwnerTypes holds them by the lists.)
  // (Asked only of an argument that holds such members: the lists and the
  // layout once each, at most.)
  std::optional<bool> bByLists;
  llvm::SmallVector<TemplateArgument, 4> Work(Class->getTemplateArgs().asArray());
  while (!Work.empty()) {
    const TemplateArgument Argument = Work.pop_back_val();
    if (Argument.getKind() == TemplateArgument::Pack) {
      Work.append(Argument.pack_begin(), Argument.pack_end());
      continue;
    }
    if (Argument.getKind() != TemplateArgument::Type)
      continue;
    const QualType Element = Argument.getAsType();
    if (const CXXRecordDecl *Record = Element->getAsCXXRecordDecl();
        Record && derivesFromActorClass(Record))
      continue;
    llvm::SmallVector<const FieldDecl *, 4> Of;
    heldFields(Element, Carries, Of, Empty);
    if (Of.empty())
      continue;
    if (!bByLists) {
      const QualType Whole = Context.getCanonicalTagType(Class);
      // (Nor does a pointer of the `pointer` kind of OwnerTypes, which
      // refers to one object it doesn't own, `TCAutoClearPtr<T>`: it holds
      // its by-value members only, above.)
      if (matchesTypeName(Whole, vocabulary().PointerOwnerTypes.names(),
                          Context))
        return;
      bByLists = isListedContainer(Whole, Context) ||
                 ownerKindOf(Whole, Context) != EOwnerKind::None;
    }
    if (!*bByLists && !layoutHolds(Class, Element))
      continue;
    for (const FieldDecl *Field : Of)
      if (!llvm::is_contained(Elements, Field))
        Elements.push_back(Field);
  }
}

QualType designatedHolder(QualType Place, const CXXRecordDecl *Of,
                          llvm::function_ref<bool(QualType)> Holds) {
  if (!Of || !Of->hasDefinition())
    return QualType();
  ASTContext &Context = Of->getASTContext();
  const QualType Taken = Context.getCanonicalTagType(Of->getDefinition());
  // (What can't be told: what the instruction takes it as.)
  if (Place.isNull())
    return Holds(Taken) ? Taken : QualType();
  const CXXRecordDecl *Class =
      Place.getNonReferenceType()->getBaseElementTypeUnsafe()
          ->getAsCXXRecordDecl();
  if (!Class || !Class->hasDefinition())
    return Taken;
  Class = Class->getDefinition();
  // (That class, a class derived from it or a base of it.)
  if (Class->getCanonicalDecl() == Of->getCanonicalDecl() ||
      Class->isDerivedFrom(Of) || Of->isDerivedFrom(Class))
    return Taken;
  // (A class made with it whose layout can hold one, T8: what an accessor of
  // it gives may be one it holds.)
  if (const auto *Made = dyn_cast<ClassTemplateSpecializationDecl>(Class);
      Made && Holds(Taken) && layoutHolds(Class, Taken)) {
    llvm::SmallVector<TemplateArgument, 4> Work(
        Made->getTemplateArgs().asArray());
    while (!Work.empty()) {
      const TemplateArgument Argument = Work.pop_back_val();
      if (Argument.getKind() == TemplateArgument::Pack) {
        Work.append(Argument.pack_begin(), Argument.pack_end());
        continue;
      }
      if (Argument.getKind() == TemplateArgument::Type &&
          Context.hasSameUnqualifiedType(Argument.getAsType(), Taken))
        return Taken;
    }
  }
  return QualType();
}

bool layoutHolds(const CXXRecordDecl *Class, QualType Element) {
  if (!Class || Element.isNull())
    return false;
  const clang::Type *Target =
      Element.getCanonicalType().getUnqualifiedType().getTypePtr();
  llvm::SmallVector<QualType, 8> Work;
  llvm::SmallPtrSet<const clang::Type *, 16> Visited;
  // (A class whose layout can't be told, declared only: what it holds can't
  // be told either.)
  bool bUntold = false;
  auto Record = [&](const CXXRecordDecl *Each) {
    if (!Each)
      return;
    if (!Each->hasDefinition()) {
      bUntold = true;
      return;
    }
    Each = Each->getDefinition();
    for (const FieldDecl *Field : Each->fields())
      Work.push_back(Field->getType());
    for (const CXXBaseSpecifier &Base : Each->bases())
      Work.push_back(Base.getType());
  };
  Record(Class);
  for (int Budget = 512; !Work.empty() && Budget > 0 && !bUntold; --Budget) {
    const QualType Each = Work.pop_back_val().getCanonicalType();
    const clang::Type *Plain = Each.getUnqualifiedType().getTypePtr();
    if (Plain == Target)
      return true;
    if (!Visited.insert(Plain).second)
      continue;
    // (Storage that can hold anything: what a pointer to `void` points to,
    // an array of bytes.)
    if (Each->isVoidType())
      return true;
    if (Each->isReferenceType() || Each->isAnyPointerType()) {
      Work.push_back(Each->getPointeeType());
      continue;
    }
    if (const auto *Array = dyn_cast<ArrayType>(Plain)) {
      const QualType Of = Array->getElementType();
      if (Of->isCharType() || Of->isStdByteType())
        return true;
      Work.push_back(Of);
      continue;
    }
    Record(Each->getAsCXXRecordDecl());
  }
  // (Past the budget: what can't be told, held.)
  return bUntold || !Work.empty();
}

void CVerification::genericHolders(
    QualType Type, llvm::SmallVectorImpl<const CXXRecordDecl *> &Held,
    bool bReferent) const {
  holderClasses(
      Type, [](const FieldDecl *Field) { return entriesFollowed(Field); },
      Held);
  // (And the classes of a container's elements that hold such members, the
  // holders it holds: given to generic code with it, `fg_ResetVector(
  // mp_Holders)` of a `TCVector<CState>`; of a listed
  // container or an owner of OwnerTypes, whose elements the lists say. Its
  // own member functions are generic in them too: their bodies are exempt,
  // the lists decide at the user's call. A class no list
  // names holding a pointer to a holder points to one judged where its
  // address was kept.)
  llvm::SmallVector<const FieldDecl *, 4> HeldFields, ElementFields;
  if (const QualType Whole = Type.getNonReferenceType();
      isListedContainer(Whole, Context) ||
      ownerKindOf(Whole, Context) != EOwnerKind::None)
    phaseHeldEntries(Type, HeldFields, ElementFields, Context);
  for (const FieldDecl *Field : ElementFields)
    if (const auto *Declaring = dyn_cast<CXXRecordDecl>(Field->getParent());
        Declaring && !llvm::is_contained(Held, Declaring->getCanonicalDecl()))
      Held.push_back(Declaring->getCanonicalDecl());
  // (And of an owner that refers to an object, of any kind (shared, weak,
  // `pointer`): the holder classes of what it refers to, which generic code
  // given the owner reaches through it; "holds nothing" is of ending or
  // replacing the owner itself.)
  QualType Referred;
  if (bReferent &&
      referringOwner(classOf(Type.getNonReferenceType()), &Referred) &&
      !Referred.isNull()) {
    llvm::SmallVector<const CXXRecordDecl *, 4> Of;
    holderClasses(
        Referred, [](const FieldDecl *Field) { return entriesFollowed(Field); },
        Of);
    for (const CXXRecordDecl *Class : Of)
      if (!llvm::is_contained(Held, Class))
        Held.push_back(Class);
  }
}

bool CVerification::genericCallee(
    const FunctionDecl *Callee, unsigned Index, QualType Type,
    llvm::SmallVectorImpl<const CXXRecordDecl *> &Classes) const {
  if (!Callee || Type.isNull())
    return false;
  llvm::SmallVector<const CXXRecordDecl *, 4> Held;
  // (Of an owner given as the object of its own class's function, its
  // replacing or ending, whatever it refers to: "holds nothing" of the weak
  // and `pointer` kinds, and the owner rows of the others.)
  const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
  const CXXRecordDecl *Given = classOf(Type.getNonReferenceType());
  genericHolders(Type, Held,
                 !(Index == ~0u && Method && Given &&
                   Method->getParent()->getCanonicalDecl() ==
                       Given->getCanonicalDecl()));
  // (Not an actor given to it: what such code does to the whole actor is
  // the framework's lifetime of it, `fg_DeleteObject`, and its uses of the
  // actor's members are judged in it; a stated limit. Of an actor holding a
  // holder, the holder's class: C1.)
  for (const CXXRecordDecl *Class : Held)
    if (!derivesFromActorClass(Class) &&
        genericParameter(Callee, Index, Class, Context))
      Classes.push_back(Class);
  return !Classes.empty();
}

/// Whether \p Place is reached from the member \p Member the phase rows
/// follow through a dereference of a pointer of its own (its implementation
/// behind its own pointer member, `mp_Pool.mp_pImpl->m_Count`): what is done
/// there can't be followed and is given away, in any function
/// (actor-phase.rst: "to anything else ... a change through it ... is
/// reported as given away").
static bool pastOwnPointer(const CPlace &Place, const FieldDecl *Member) {
  for (size_t i = 0; i < Place.Path.size(); ++i)
    if (Place.Path[i].Kind == EStep::Field &&
        Place.Path[i].Declaration == Member) {
      // (Of a member that names its referent, the dereference naming it is
      // the collection itself.)
      size_t Start = i + 1;
      if (entriesReferring(Member) && Start < Place.Path.size() &&
          Place.Path[Start].Kind == EStep::Deref)
        ++Start;
      // (The path limit's `Any` (index 1) under it: with the lists a step by
      // value into what the rows follow, M's storage included, is never cut,
      // so what the limit took there is a dereference: past it, as one.)
      return llvm::any_of(llvm::ArrayRef<CStep>(Place.Path).drop_front(Start),
                          [](const CStep &Step) {
                            return Step.Kind == EStep::Deref ||
                                   (Step.Kind == EStep::Any && Step.Index == 1);
                          });
    }
  return false;
}

/// The collection the member the rows follow at step \p i of \p Path is (of a
/// member that names its referent, entriesReferring, what it names: its
/// dereference is that collection) and the step
/// past it and its base steps where its representation would start (\p Next).
static const CXXRecordDecl *representationOf(llvm::ArrayRef<CStep> Path,
                                             size_t i, const FieldDecl *Member,
                                             size_t &Next) {
  QualType Type = Member->getType().getNonReferenceType();
  Next = i + 1;
  if (entriesReferring(Member) && Next < Path.size() &&
      Path[Next].Kind == EStep::Deref) {
    if (Type->isPointerType())
      Type = Type->getPointeeType();
    ++Next;
  }
  while (Next < Path.size() && Path[Next].Kind == EStep::Base)
    ++Next;
  return classOf(Type);
}

/// Whether \p Place is in an entry of a member the phase rows follow (an
/// entry step after it): what a function of the collection gives of an entry
/// is no view of it.
static bool entryOfFollowed(const CPlace &Place) {
  for (size_t i = 1; i < Place.Path.size(); ++i)
    if (Place.Path[i].Kind == EStep::Element &&
        Place.Path[i].Index == EntryIndex &&
        Place.Path[i - 1].Kind == EStep::Field &&
        entriesFollowed(Place.Path[i - 1].Declaration))
      return true;
  return false;
}

QualType CVerification::holderTypeOf(unsigned Place) const {
  // (The one accessor: an entry's type is its element's, the solver's
  // stepType.)
  return Solver.placeType(Place);
}

bool listedArgumentType(QualType Type, const ASTContext &Context) {
  while (!Type.isNull() && (Type->isReferenceType() || Type->isPointerType()))
    Type = Type->getPointeeType();
  if (Type.isNull())
    return false;
  const CXXRecordDecl *Class = Type->getAsCXXRecordDecl();
  return Class && Class->hasDefinition() &&
         (isListedContainer(Context.getCanonicalTagType(Class->getDefinition()),
                            Context) ||
          relatedContainerKnown(Class, Context));
}

bool writtenWithTemplateParameter(QualType Type) {
  llvm::SmallVector<QualType, 8> Work{Type};
  for (int Budget = 64; !Work.empty() && Budget > 0; --Budget) {
    QualType Each = Work.pop_back_val();
    while (!Each.isNull()) {
      const clang::Type *Written = Each.getTypePtr();
      if (isa<SubstTemplateTypeParmType, SubstTemplateTypeParmPackType>(
              Written))
        return true;
      if (const auto *Specialization =
              dyn_cast<TemplateSpecializationType>(Written))
        for (const TemplateArgument &Argument :
             Specialization->template_arguments())
          if (Argument.getKind() == TemplateArgument::Type)
            Work.push_back(Argument.getAsType());
      if (const auto *Pointer = dyn_cast<PointerType>(Written)) {
        Each = Pointer->getPointeeType();
        continue;
      }
      if (const auto *Reference = dyn_cast<ReferenceType>(Written)) {
        Each = Reference->getPointeeTypeAsWritten();
        continue;
      }
      if (const auto *Array = dyn_cast<ArrayType>(Written)) {
        Each = Array->getElementType();
        continue;
      }
      const QualType Next = Written->getLocallyUnqualifiedSingleStepDesugaredType();
      if (Next.getTypePtr() == Written)
        break;
      Each = Next;
    }
  }
  return false;
}

/// Whether \p Closure is written in the framework's promise machinery (the
/// closed list: the namespace NMib::NConcurrency::NPrivate and the class
/// templates TCFuture, TCUnsafeFuture, TCFutureWithFlags and TCPromise of
/// NMib::NConcurrency): its closures are generic code of the holder they were
/// instantiated for, whatever they capture (T14).
static bool promiseMachinery(const DeclContext *Code) {
  for (const DeclContext *In = Code; In; In = In->getParent()) {
    if (const auto *Namespace = dyn_cast<NamespaceDecl>(In))
      if (Namespace->getQualifiedNameAsString() ==
          "NMib::NConcurrency::NPrivate")
        return true;
    if (const auto *Specialization =
            dyn_cast<ClassTemplateSpecializationDecl>(In))
      if (const std::string Name = Specialization->getSpecializedTemplate()
                                       ->getQualifiedNameAsString();
          Name == "NMib::NConcurrency::TCFuture" ||
          Name == "NMib::NConcurrency::TCUnsafeFuture" ||
          Name == "NMib::NConcurrency::TCFutureWithFlags" ||
          Name == "NMib::NConcurrency::TCPromise")
        return true;
  }
  return false;
}

bool CVerification::closureEntryDependent(const CPlace &Changed) const {
  const auto *Operator = dyn_cast_or_null<CXXMethodDecl>(IR.Owner);
  if (IR.Kind != ERootKind::Lambda || !Operator ||
      !Operator->getParent()->isLambda())
    return false;
  if (promiseMachinery(Operator->getParent()->getDeclContext()))
    return true;
  const ValueDecl *Entered = nullptr;
  switch (Changed.Root) {
  case ERoot::This: {
    // (A capture: the variable it captures; the `this` capture: the object of
    // the member function the closure is written in, of a type that depends
    // on the template's parameters when that is a class template's member.)
    const auto *Field =
        !Changed.Path.empty() && Changed.Path[0].Kind == EStep::Field
            ? dyn_cast_or_null<FieldDecl>(Changed.Path[0].Declaration)
            : nullptr;
    if (!Field)
      return false;
    llvm::DenseMap<const ValueDecl *, FieldDecl *> Captures;
    FieldDecl *ThisCapture = nullptr;
    Operator->getParent()->getCaptureFields(Captures, ThisCapture);
    if (Field == ThisCapture) {
      for (const DeclContext *In = Operator->getParent()->getDeclContext(); In;
           In = In->getParent())
        if (const auto *Class = dyn_cast<CXXRecordDecl>(In);
            Class && !Class->isLambda())
          return Class->getTemplateInstantiationPattern() != nullptr;
      return false;
    }
    for (const auto &[Captured, Member] : Captures)
      if (Member == Field)
        Entered = Captured;
    break;
  }
  case ERoot::ParamReferent:
  case ERoot::Captured:
  case ERoot::Local:
    Entered = dyn_cast_or_null<ValueDecl>(Changed.anchorDecl());
    break;
  default:
    return false;
  }
  return Entered && writtenWithTemplateParameter(Entered->getType());
}

bool CVerification::genericRoot(unsigned Place, QualType Type) const {
  if (Type.isNull())
    return false;
  const CPlace &Changed = Solver.place(Place);
  // The parameter (or the object) the place is rooted at, and where the
  // steps past it start.
  const FunctionDecl *Function = nullptr;
  unsigned Index = ~0u;
  size_t Start = 0;
  const auto *Parameter =
      dyn_cast_or_null<ParmVarDecl>(Changed.anchorDecl());
  switch (Changed.Root) {
  case ERoot::ParamReferent:
  case ERoot::Captured:
    break;
  case ERoot::Local:
    if (Changed.Path.empty() || Changed.Path.front().Kind != EStep::Deref)
      return false;
    Start = 1;
    break;
  case ERoot::This:
    Function = dyn_cast_or_null<FunctionDecl>(IR.Owner);
    Parameter = nullptr;
    break;
  case ERoot::Global:
  case ERoot::ThreadLocal:
  case ERoot::StaticLiteral:
  case ERoot::Temporary:
  case ERoot::Heap:
  case ERoot::ReturnSlot:
  case ERoot::Exception:
  case ERoot::Synthetic:
  case ERoot::MakerObject:
    return false;
  }
  // (The holder classes of genericCallee, the other side: the one
  // predicate.)
  llvm::SmallVector<const CXXRecordDecl *, 4> Classes;
  genericHolders(Type, Classes);

  // (and the holders the place's type is made of by its
  // template arguments, at any depth (`TCAggregate<TCSharedPointer<CH>>`, the
  // storage of a future's result): the type depends on the template's
  // parameters along the object's own structure, so what the template does
  // to it is generic code given those holders, judged at the user's call.)
  llvm::SmallVector<QualType, 8> Work{Type};
  llvm::SmallPtrSet<const clang::Type *, 8> Seen;
  for (int Budget = 64; !Work.empty() && Budget > 0; --Budget) {
    const QualType Each =
        Work.pop_back_val().getCanonicalType().getUnqualifiedType();
    if (Each->isPointerType() || Each->isReferenceType()) {
      Work.push_back(Each->getPointeeType());
      continue;
    }
    if (!Seen.insert(Each.getTypePtr()).second)
      continue;
    const auto *Specialization = dyn_cast_or_null<ClassTemplateSpecializationDecl>(
        Each->getAsCXXRecordDecl());
    if (!Specialization)
      continue;
    llvm::SmallVector<TemplateArgument, 4> Arguments(
        Specialization->getTemplateArgs().asArray());
    while (!Arguments.empty()) {
      const TemplateArgument Argument = Arguments.pop_back_val();
      if (Argument.getKind() == TemplateArgument::Pack)
        Arguments.append(Argument.pack_begin(), Argument.pack_end());
      else if (Argument.getKind() == TemplateArgument::Type) {
        genericHolders(Argument.getAsType(), Classes);
        Work.push_back(Argument.getAsType());
      }
    }
  }
  // (a closure written in a
  // template's instantiation is generic code of what that instantiation is
  // made of, at any depth (T14), as well as of its own captures: the future
  // and promise templates' internal closures are generic code of the holder
  // they were instantiated for, whatever the closure captures; the user's
  // call of the template is judged.)
  // Only of what enters the closure with a declared type that depends on
  // the template's parameters: a capture of a variable so declared, a
  // parameter; a capture of any other type (`CApp *`), and the closure's
  // `this`, are judged in its body in every instantiation.
  const bool bClosure =
      closureEntryDependent(Changed) &&
      llvm::any_of(Classes, [&](const CXXRecordDecl *Class) {
        return closureInGenericInstantiation(
            dyn_cast_or_null<FunctionDecl>(IR.Owner), Class, Context);
      });
  if (Changed.Root != ERoot::This && !bClosure) {
    if (!Parameter)
      return false;
    Function = dyn_cast<FunctionDecl>(Parameter->getDeclContext());
    Index = Parameter->getFunctionScopeIndex();
  }
  if (!Function && !bClosure)
    return false;
  // Along the type's own structure: no pointer loaded from a member of a
  // type that isn't the template's (`_Registry.m_pApp->mp_State` of a
  // `CRegistry &`).
  // (A dereference right after the parameter's or another dereference is
  // the declared type's own, `T **`.)
  // (Of such a closure, its captures are the instantiation's too: a pointer
  // it captured is of the structure it was made with.)
  auto Structural = [&](const FieldDecl *Field) {
    return dependentMember(Field) ||
           (bClosure && Field && Field->getParent()->isLambda());
  };
  for (size_t j = Start; j < Changed.Path.size(); ++j)
    if (Changed.Path[j].Kind == EStep::Deref &&
        !(j == Start || Changed.Path[j - 1].Kind == EStep::Deref ||
          (Changed.Path[j - 1].Kind == EStep::Field &&
           Structural(dyn_cast_or_null<FieldDecl>(
               Changed.Path[j - 1].Declaration)))))
      return false;
  if (bClosure)
    return true;
  return llvm::any_of(Classes, [&](const CXXRecordDecl *Class) {
    return genericParameter(Function, Index, Class, Context);
  });
}

void CVerification::entriesHolder(const CInstruction &Made, EEntriesHow How,
                                  unsigned Place, const CXXRecordDecl *Of,
                                  const Stmt *At, bool bElementsOnly,
                                  bool bEnds, bool bHeldOnly) {
  using EHow = EEntriesHow;
  const QualType Referred = HolderReferredType;
  HolderReferredType = QualType();
  // (A listed collection's or an owner's own code, on its own object and
  // what that holds or owns: the lists and the owner facts decide at the
  // user's call.)
  if (listedOwnObject(Place))
    return silent(ESilent::ListedOwnObject, Made);
  // A member itself, or a part of one: its own rows.
  bool bMemberOwn = false, bMemberByValue = false;
  if (entriesPlace(Place, bMemberOwn, bMemberByValue))
    return silent(ESilent::MemberOwnRows, Made);
  // (Somewhere in an object, `&mp_State + 0`: that object.)
  while (!Solver.place(Place).Path.empty() &&
         Solver.place(Place).Path.back().Kind == EStep::Any &&
         Solver.parentOf(Place) >= 0)
    Place = static_cast<unsigned>(Solver.parentOf(Place));
  // (An owner's referent that is an owner being judged: judged there.)
  if (llvm::is_contained(HolderReferring, Place))
    return silent(ESilent::HolderJudgedAbove, Made);
  const CPlace &Object = Solver.place(Place);
  QualType Type = Solver.placeType(Place);
  // (What an owner of OwnerTypes refers to, a place that may have no type:
  // what the owner owns.)
  if (Type.isNull())
    Type = Referred;
  // (A place whose type can't be told in a followed collection's storage:
  // that collection's, judged as it.)
  if (Type.isNull())
    return entriesTypeless(Made, How, Place, At);
  Type = Type.getNonReferenceType();
  const CXXRecordDecl *Class =
      Type->getBaseElementTypeUnsafe()->getAsCXXRecordDecl();
  if (!Class)
    return silent(ESilent::NotAClass, Made);
  // The root's own local or temporary, by value: made and ended in it; but
  // what an owner of it refers to is that owner's value (the solver's
  // OwnerRefers: a copy, an assignment or a share of another owner gives
  // what that one refers to): only its own place's `Deref` is its own; any
  // other object it refers to is judged as that object.
  if (entriesOwnLocal(Place)) {
    // (Handed out: given, kept, given away. Not its own end nor its
    // replacing: what it referred to before an assignment isn't what the
    // solver's OwnerRefers joins over the whole root, so a removal through
    // it stays the own local's.)
    // (Of any owner that refers to an object, the weak and `pointer` kinds
    // too: what it refers to is handed out with it.)
    QualType Owned =
        Class->hasDefinition() ? ownedType(Class) : QualType();
    if (QualType Referred; Owned.isNull() && Class->hasDefinition() &&
                           referringOwner(Class, &Referred))
      Owned = Referred;
    if (Owned.isNull())
      return silent(ESilent::OwnLocalCopy, Made);
    if (How == EHow::Removed)
      return silent(ESilent::OwnLocalEnd, Made);
    HolderReferring.push_back(Place);
    for (const CTarget &Target : Solver.ownerReferent(Place).Targets) {
      if (Target.kind() != ETarget::Place) {
        silent(ESilent::NotAPlace, Made);
        continue;
      }
      // (Its own place's `Deref`, of an owner that owns its own.)
      if (Solver.parentOf(Target.id()) == static_cast<int>(Place) &&
          Solver.place(Target.id()).Path.back().Kind == EStep::Deref &&
          ownerNewAtUse(Place)) {
        silent(ESilent::OwnLocalCopy, Made);
        continue;
      }
      HolderReferredType = Owned;
      entriesHolder(Made, How, Target.id(), nullptr, At, bElementsOnly, bEnds,
                    bHeldOnly);
    }
    HolderReferring.pop_back();
    return handedOn();
  }
  // Of the class the instruction takes it as (or one related to it), or
  // what an owner of one owns or a container of one holds (an element),
  // through which the solver steps without a dereference: not by value.
  bool bInside = false;
  if (Of) {
    auto Related = [&](const CXXRecordDecl *Each) {
      return Each && Each->hasDefinition() &&
             (Each->getCanonicalDecl() == Of->getCanonicalDecl() ||
              Each->isDerivedFrom(Of) ||
              (Of->hasDefinition() && Of->isDerivedFrom(Each)));
    };
    if (!Related(Class)) {
      const QualType Owned =
          Class->hasDefinition() ? ownedType(Class) : QualType();
      // (Or an object of that class it holds by value, which the solver joins
      // into what a visible function gives of it: `fp_State() = {}` of an
      // accessor whose result is `{This, unknown}`.)
      llvm::SmallVector<const FieldDecl *, 1> Contained;
      if (!Owned.isNull() && Related(classOf(Owned)))
        Type = Owned;
      else if (heldFields(
                   Type,
                   [&](const FieldDecl *Field) {
                     return Related(classOf(Field->getType()));
                   },
                   Contained),
               !Contained.empty())
        Type = Contained.front()->getType();
      else if (const auto *Container =
                   dyn_cast<ClassTemplateSpecializationDecl>(Class)) {
        QualType Element;
        llvm::SmallVector<TemplateArgument, 4> Arguments(
            Container->getTemplateArgs().asArray());
        while (!Arguments.empty() && Element.isNull()) {
          const TemplateArgument Argument = Arguments.pop_back_val();
          if (Argument.getKind() == TemplateArgument::Pack)
            Arguments.append(Argument.pack_begin(), Argument.pack_end());
          else if (Argument.getKind() == TemplateArgument::Type &&
                   Related(classOf(Argument.getAsType())))
            Element = Argument.getAsType();
        }
        if (Element.isNull())
          return silent(ESilent::NotOfTheClass, Made);
        Type = Element;
      } else
        return silent(ESilent::NotOfTheClass, Made);
      bInside = true;
    }
  }
  llvm::SmallVector<const FieldDecl *, 4> Held, Elements;
  phaseHeldEntries(Type, Held, Elements, Context);
  // (Handed out, an owner that refers to an object of the weak or `pointer`
  // kind, which holds nothing: what it refers to is handed out with it, as
  // another object's (not the own object's, not by value). Its end or replacing
  // ends nothing.)
  llvm::SmallVector<const FieldDecl *, 4> ReferredHeld;
  if (QualType Of; How != EHow::Removed && !bInside &&
                   referringOwner(Class, &Of) && !Of.isNull() &&
                   ownedType(Class).isNull()) {
    llvm::SmallVector<const FieldDecl *, 4> ReferredElements;
    phaseHeldEntries(Of, ReferredHeld, ReferredElements, Context);
    for (const FieldDecl *Each : ReferredElements)
      if (!llvm::is_contained(ReferredHeld, Each))
        ReferredHeld.push_back(Each);
    for (const FieldDecl *Each : ReferredHeld)
      if (!llvm::is_contained(Held, Each) && !llvm::is_contained(Elements, Each))
        Elements.push_back(Each);
  }
  // (Its elements only: not what it holds by value, a holder's own members,
  // `TCOptional<CState>`'s: judged by the holder's rows.)
  if (bElementsOnly) {
    llvm::erase_if(Elements, [&](const FieldDecl *Each) {
      return llvm::is_contained(Held, Each);
    });
    Held.clear();
  }
  if (bHeldOnly)
    Elements.clear();
  const llvm::SmallVector<const FieldDecl *, 4> HeldOwn = Held;
  for (const FieldDecl *Each : Elements)
    if (!llvm::is_contained(Held, Each))
      Held.push_back(Each);
  if (Held.empty())
    return silent(ESilent::HoldsNoFollowed, Made);
  // Generic code instantiated with the holder's class (a container's or a
  // helper's template, a generic lambda, a function object), entered only by
  // calls: its caller's call is judged (genericRoot, genericCallee: the one
  // predicate); never the actor's or the holder's own class's code.
  if (genericRoot(Place, Type))
    return silent(ESilent::GenericBody, Made);
  if (HolderClassesOnly)
    llvm::erase_if(Held, [&](const FieldDecl *Field) {
      const auto *Declaring = dyn_cast<CXXRecordDecl>(Field->getParent());
      return !Declaring ||
             !llvm::is_contained(*HolderClassesOnly,
                                 Declaring->getCanonicalDecl());
    });
  if (Held.empty())
    return silent(ESilent::NotGenericCallee, Made);
  bool bOwn = false, bByValue = false;
  size_t First = 0;
  bool bThisItself = false;
  const CXXRecordDecl *Start = nullptr;
  if (entriesOwnRoot(Object, First, bThisItself, Start))
    entriesOwnPath(Object, First, Object.Path.size(), bThisItself, Start, bOwn,
                   bByValue);
  if (bInside)
    bByValue = false;
  // The member that holds it, named in the text: the
  // last member of its path (past a dereference: an owner's, what it owns).
  const FieldDecl *HolderMember = nullptr;
  bool bHolderThroughOwner = false;
  std::tie(HolderMember, bHolderThroughOwner) =
      [&]() -> std::pair<const FieldDecl *, bool> {
    bool bDeref = false;
    for (size_t i = Object.Path.size(); i-- > 0;) {
      const CStep &Step = Object.Path[i];
      if (Step.Kind == EStep::Field)
        return {dyn_cast_or_null<FieldDecl>(Step.Declaration), bDeref};
      if (Step.Kind == EStep::Deref)
        bDeref = true;
      else if (Step.Kind != EStep::Base)
        return {nullptr, false};
    }
    return {nullptr, false};
  }();
  // (An owner of OwnerTypes itself: what it owns, it may hold the last
  // reference to.)
  if (HolderMember && Class->hasDefinition() && !ownedType(Class).isNull())
    bHolderThroughOwner = true;
  // What ends with it as a whole, the pointers it holds too: the holder
  // ended, or an owner of OwnerTypes, whatever is
  // done with it.
  const QualType Whole =
      bEnds || (!bInside && Class->hasDefinition() &&
                !ownedType(Class).isNull())
          ? Type
          : QualType();
  // Of a constructor or the destructor, or a default member initializer's
  // root (not a closure, which may run later): its object and what it holds
  // by value.
  const bool bMakes = madeClass() != nullptr;
  for (const FieldDecl *Member : Held) {
    // (What a weak or `pointer` owner refers to: another object's.)
    const bool bOfReferred = llvm::is_contained(ReferredHeld, Member) &&
                             !llvm::is_contained(HeldOwn, Member);
    const bool bMemberOwn = bOwn && !bOfReferred;
    // What else the text says: the holder replaced or ended (T6: only of a
    // removal; a holder given, kept or given away is no replacement), or a
    // function of the member's phases on another object (T5).
    const llvm::SaveAndRestore<EChangeDetail> Detail(
        ReportDetail,
        !bMemberOwn && !bMakes && Credits && Credits->RemovesFrom &&
                Credits->RemovesFrom(IR.Owner, Member)
            ? EChangeDetail::OtherObject
        : HolderMember && How == EHow::Removed ? EChangeDetail::Holder
                                               : EChangeDetail::None);
    const llvm::SaveAndRestore<const NamedDecl *> NamedHolder(ReportHolder,
                                                              HolderMember);
    const llvm::SaveAndRestore<bool> NamedOwner(bReportHolderOwner,
                                                bHolderThroughOwner);
    // (An element of a container of holders ends or moves whole, with the
    // pointers its class holds.)
    if (How != EHow::Away)
      entriesCleared(Made, Member, bMemberOwn,
                     llvm::is_contained(Elements, Member) &&
                             !llvm::is_contained(HeldOwn, Member)
                         ? Context.getCanonicalTagType(
                               cast<CXXRecordDecl>(Member->getParent()))
                         : Whole);
    if (How != EHow::Away && !carries(Member, EAnnotation::ActorEntries)) {
      silent(ESilent::ClearedOnly, Made);
      continue;
    }
    CRowFinding::EKind Kind = CRowFinding::EKind::Changed;
    // (Of a hand-out of the holders, given to generic code or handed out
    // with it: an element of a container it holds is reached through the
    // container, not by value; the container's own operations on it, a
    // clear or an assignment, are its own object's.)
    const bool bMemberByValue =
        bByValue && !bOfReferred &&
        !(HolderClassesOnly && llvm::is_contained(Elements, Member) &&
          !llvm::is_contained(HeldOwn, Member));
    // (A function of its phases on its own object; a constructor or the
    // destructor on its own object by value.)
    auto InItsPhase = [&] {
      return bMemberOwn && !bMakes && Credits && Credits->RemovesFrom &&
             Credits->RemovesFrom(IR.Owner, Member);
    };
    switch (How) {
    case EHow::Removed:
    case EHow::Given:
      if (bMemberOwn && bMakes && bMemberByValue) {
        silent(ESilent::MadeHere, Made);
        continue;
      }
      if (InItsPhase()) {
        silent(ESilent::InItsPhase, Made);
        continue;
      }
      break;
    // Kept as the collection is (entriesJudge): a function of its phases may
    // keep it; a constructor or destructor gives it away (what keeps it can
    // use it after they end).
    case EHow::Kept:
      if (bMemberOwn && bMakes && bMemberByValue)
        Kind = CRowFinding::EKind::Unfollowed;
      else if (InItsPhase()) {
        silent(ESilent::InItsPhase, Made);
        continue;
      }
      break;
    case EHow::KeptView:
    case EHow::Away:
      Kind = CRowFinding::EKind::Unfollowed;
      break;
    }
    entriesReport(Made, Kind, Member, At, How);
  }
}

const Stmt *CVerification::entriesAt(const CInstruction &Made,
                                     unsigned Position) const {
  bool bDefault = Made.DefaultMember != nullptr;
  for (unsigned C = Made.Context; !bDefault && C < IR.Contexts.size() && C;
       C = IR.Contexts[C].Parent)
    bDefault = IR.Contexts[C].Kind == EContext::DefaultInitializer;
  if (!bDefault)
    return Made.Source;
  if (Position < Made.OperandSources.size() && Made.OperandSources[Position])
    return Made.OperandSources[Position];
  if (Position < Made.Operands.size() &&
      Made.Operands[Position].Kind == EOperand::Register &&
      Made.Operands[Position].Id < IR.RegisterSources.size() &&
      IR.RegisterSources[Made.Operands[Position].Id])
    return IR.RegisterSources[Made.Operands[Position].Id];
  return Made.Source;
}

void CVerification::entriesFinding(const CInstruction &Made, EEntriesHow How,
                                   unsigned Place, const CXXRecordDecl *Of,
                                   const Stmt *At, const COperand *Key,
                                   CState *S) {
  // Of a constructor or the destructor, or a default member initializer's
  // root (not a closure, which may run later): its object and what it holds
  // by value.
  bool bOwn = false, bByValue = false;
  const FieldDecl *Member = entriesPlace(Place, bOwn, bByValue);
  if (!Member)
    return entriesInside(Made, How, Place, Of, At, Key, S);
  // The member of a holder generic code was given (genericRoot: by a
  // parameter generic in the holder's class): judged at the callers
  //. Not a member of an actor: generic code given
  // the whole actor is exempt only for what it does to the whole object (its
  // ending, entriesHolder); a use of one of its annotated members is judged in
  // the body like in any function.
  if (const int Object = memberObjectOf(Place, Member); Object >= 0) {
    const QualType ObjectType = Solver.placeType(static_cast<unsigned>(Object));
    const CXXRecordDecl *ObjectClass =
        ObjectType.isNull()
            ? nullptr
            : ObjectType.getNonReferenceType()->getAsCXXRecordDecl();
    if (!(ObjectClass && derivesFromActorClass(ObjectClass)) &&
        genericRoot(static_cast<unsigned>(Object), ObjectType))
      return silent(ESilent::GenericBody, Made);
  }
  return entriesJudge(Made, How, Member, bOwn, bByValue, Place, Of, At, Key,
                      S);
}

void CVerification::entriesInside(const CInstruction &Made, EEntriesHow How,
                                  unsigned Place, const CXXRecordDecl *Of,
                                  const Stmt *At, const COperand *Key,
                                  CState *S) {
  if (!Of)
    return silent(ESilent::InsideNoClass, Made);
  const unsigned Inside = Place;
  // The whole object (past a trailing `Any`).
  bool bAny = false;
  while (!Solver.place(Place).Path.empty() &&
         Solver.place(Place).Path.back().Kind == EStep::Any &&
         Solver.parentOf(Place) >= 0) {
    Place = static_cast<unsigned>(Solver.parentOf(Place));
    bAny = true;
  }
  if (!bAny)
    return silent(ESilent::NotTheCollection, Made);
  QualType Type = Solver.placeType(Place);
  if (Type.isNull())
    return entriesTypeless(Made, How, Place, At);
  Type = Type.getNonReferenceType();
  const CXXRecordDecl *Class =
      Type->getBaseElementTypeUnsafe()->getAsCXXRecordDecl();
  auto Related = [&](const CXXRecordDecl *Each) {
    return Each && Each->hasDefinition() && Of->hasDefinition() &&
           (Each->getCanonicalDecl() == Of->getCanonicalDecl() ||
            Each->isDerivedFrom(Of) || Of->isDerivedFrom(Each));
  };
  if (!Class)
    return silent(ESilent::NotAClass, Made);
  // (The object is of the instruction's class: it is what the instruction
  // acts on, as a holder (entriesHolder), not a member's part.)
  if (Related(Class))
    return silent(ESilent::NotTheCollection, Made);
  llvm::SmallVector<const FieldDecl *, 2> Members;
  heldFields(
      Type,
      [&](const FieldDecl *Field) {
        return entriesFollowed(Field) && Related(classOf(Field->getType()));
      },
      Members);
  if (Members.empty())
    return silent(ESilent::HoldsNoFollowed, Made);
  const CPlace &Object = Solver.place(Place);
  bool bOwn = false, bByValue = false;
  size_t First = 0;
  bool bThisItself = false;
  const CXXRecordDecl *Start = nullptr;
  if (entriesOwnRoot(Object, First, bThisItself, Start))
    entriesOwnPath(Object, First, Object.Path.size(), bThisItself, Start, bOwn,
                   bByValue);
  // (The place somewhere in the object, for the fresh-key credit; somewhere
  // in it, not by value.)
  for (const FieldDecl *Member : Members)
    entriesJudge(Made, How, Member, bOwn, false, static_cast<int>(Inside), Of,
                 At, Key, S);
}

bool CVerification::listedOwnObject(unsigned Place) const {
  if (!IR.bListedOwnCode)
    return false;
  // (What enters it as an argument, a parameter's referent or what a
  // pointer parameter points to, also captured by a closure written there:
  // judged as in any code. Everything else it reaches, its object, its
  // representation and the nodes it keeps, is its own.)
  // (A parameter of a listed container or a related class: what the call
  // does to it the lists decide at the user's call, as to its object.)
  const CPlace &Object = Solver.place(Place);
  const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(Object.anchorDecl());
  if (Parameter && listedArgumentType(Parameter->getType(), Context))
    return true;
  switch (Object.Root) {
  case ERoot::ParamReferent:
  case ERoot::Captured:
    return !Parameter;
  case ERoot::Local:
    return !(Parameter && !Object.Path.empty() &&
             Object.Path.front().Kind == EStep::Deref);
  // (A variable of static or thread storage: no object of its own.)
  case ERoot::Global:
  case ERoot::ThreadLocal:
    return false;
  default:
    return true;
  }
}

void CVerification::entriesJudge(const CInstruction &Made, EEntriesHow How,
                                 const FieldDecl *Member, bool bOwn,
                                 bool bByValue, int Place,
                                 const CXXRecordDecl *Of, const Stmt *At,
                                 const COperand *Key, CState *S) {
  using EHow = EEntriesHow;
  // (A listed collection's or an owner's own code, on its own object: the
  // lists decide at the user's call.)
  if (Place >= 0 ? listedOwnObject(static_cast<unsigned>(Place))
                 : IR.bListedOwnCode && bOwn)
    return silent(ESilent::ListedOwnObject, Made);
  const bool bMakes = madeClass() != nullptr;
  // (Somewhere in the member's representation, the `Any` 3 right after it:
  // what a function of it on neither entry list gives,
  // of any class.)
  const bool bRepresentation =
      Place >= 0 &&
      inRepresentation(Solver.place(static_cast<unsigned>(Place)), Member);
  // (Of the class the instruction takes it as, a base of it or one derived
  // from it: a cast to a derived class, `static_cast<CMapDerived &>(
  // mp_Items)`, is the same object.
  // Of an unrelated class it is what the solver joins into an operand's
  // value: the collection taken as an unrelated class needs a conversion of
  // its address, judged where it is formed.)
  if (Of && !bRepresentation) {
    QualType Type = Member->getType().getNonReferenceType();
    // (Of a pointer member that names its referent: what it points to.)
    if (entriesReferring(Member) && Type->isPointerType())
      Type = Type->getPointeeType();
    if (const ArrayType *Array = Context.getAsArrayType(Type))
      Type = Context.getBaseElementType(Array);
    // (Related either way, a base or a derived class, as the cast back's
    // row has it.)
    const CXXRecordDecl *Class = classOf(Type);
    if (!Class || !(Class->getCanonicalDecl() == Of->getCanonicalDecl() ||
                    Class->isDerivedFrom(Of) ||
                    (Of->hasDefinition() && Of->isDerivedFrom(Class))))
      return silent(ESilent::NotOfTheClass, Made);
  }
  // A change is a removal event of the pointers declared
  // DMibActorEntryCleared of it; of a member only they declare, nothing but
  // its being given away is reported.
  // (Of the root's own local by value, `Copy.m_Items` of `auto Copy =
  // mp_State;`: the copy's own collection, nothing of the member's.)
  const bool bLocal =
      Place >= 0 && entriesOwnLocal(static_cast<unsigned>(Place));
  if (How != EHow::Away)
    entriesCleared(Made, Member, bOwn, QualType(), bLocal);
  if (bLocal)
    return silent(ESilent::OwnLocalCopy, Made);
  if (How != EHow::Away && !carries(Member, EAnnotation::ActorEntries))
    return silent(ESilent::ClearedOnly, Made);
  CRowFinding Finding;
  Finding.Kind = CRowFinding::EKind::Changed;
  auto InItsPhase = [&] {
    return bOwn && !bMakes && Credits && Credits->RemovesFrom &&
           Credits->RemovesFrom(IR.Owner, Member);
  };
  // (Of which own object: an actor parameter of a static or free function
  // of the phases, the own object by the calls verified to give it (T9).)
  auto OnParameter = [&] {
    const auto *Function = dyn_cast_or_null<FunctionDecl>(IR.Owner);
    const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Function);
    return Function && !(Method && Method->isImplicitObjectMemberFunction()) &&
           Place >= 0 &&
           isa_and_nonnull<ParmVarDecl>(
               Solver.place(static_cast<unsigned>(Place)).anchorDecl());
  };
  // What else the text says: a function of the member's
  // phases on another object (T5); a removal by a key made fresh here for the
  // collection with which no entry was added (T4).
  const llvm::SaveAndRestore<EChangeDetail> Detail(
      ReportDetail,
      !bOwn && !bMakes && Credits && Credits->RemovesFrom &&
              Credits->RemovesFrom(IR.Owner, Member)
          ? EChangeDetail::OtherObject
          : EChangeDetail::None);
  const llvm::SaveAndRestore<const NamedDecl *> NoHolder(ReportHolder,
                                                          nullptr);
  switch (How) {
  case EHow::Removed:
  case EHow::Given:
    if (bOwn && bMakes && bByValue)
      return silent(ESilent::MadeHere, Made);
    if (InItsPhase() && OnParameter())
      return silent(ESilent::InItsPhaseOnParameter, Made);
    if (InItsPhase())
      return silent(ESilent::InItsPhase, Made);
    // Of a member declared to lose entries by the calls that added them
    // (Owner): a removal by the key the root made fresh for that collection
    // of that object, unchanged since (per removal).
    if (How == EHow::Removed && Key && S)
      if (const std::optional<unsigned> Phases =
              annotatedPhases(Member, AnnotationActorEntries);
          Phases && (*Phases & ActorPhase_Owner) && Place >= 0) {
        bFreshNotAdded = false;
        if (entriesFreshKey(*Key, static_cast<unsigned>(Place), *S))
          return silent(ESilent::FreshKeyRemoval, Made);
        if (bFreshNotAdded && ReportDetail == EChangeDetail::None)
          ReportDetail = EChangeDetail::FreshNotAdded;
      }
    break;
  // A function of its phases may keep one (they only begin); a
  // constructor or destructor gives it away. A view kept is given away.
  case EHow::Kept:
  case EHow::KeptView:
    // Kept in a member declared DMibActorEntries with the same phases that
    // names its referent, both of the own object: its own uses are checked as
    // the collection's (another object's collection kept there is a
    // hand-out: the decision C1).
    if (KeptInto && bOwn &&
        annotatedPhases(KeptInto, AnnotationActorEntries) ==
            annotatedPhases(Member, AnnotationActorEntries))
      return silent(ESilent::KeptIntoOwn, Made);
    if ((bOwn && bMakes && bByValue) || How == EHow::KeptView)
      Finding.Kind = CRowFinding::EKind::Unfollowed;
    if (InItsPhase() && OnParameter())
      return silent(ESilent::InItsPhaseOnParameter, Made);
    if (InItsPhase())
      return silent(ESilent::InItsPhase, Made);
    break;
  case EHow::Away:
    Finding.Kind = CRowFinding::EKind::Unfollowed;
    break;
  }
  return entriesReport(Made, Finding.Kind, Member, At, How);
}

void CVerification::entriesRepresentation(const CInstruction &Made,
                                          unsigned Place, const Stmt *At) {
  const CPlace &Written = Solver.place(Place);
  // The last member the rows follow with a field of its own class (or a
  // base's) right after it, past base steps.
  int i = static_cast<int>(Written.Path.size()) - 2;
  while (i >= 0 && !(Written.Path[i].Kind == EStep::Field &&
                     entriesFollowed(Written.Path[i].Declaration)))
    --i;
  if (i < 0)
    return silent(ESilent::NotRepresentation, Made);
  const auto *Member = cast<FieldDecl>(Written.Path[i].Declaration);
  size_t Next = 0;
  const CXXRecordDecl *Collection =
      representationOf(Written.Path, static_cast<size_t>(i), Member, Next);
  if (!Collection || Next >= Written.Path.size())
    return silent(ESilent::NotRepresentation, Made);
  // (Somewhere in its representation, what a function of it on neither
  // entry list gives, `*mp_Map.f_Unlisted() = 0`: `Any` 3; else a data
  // member of its class.)
  if (!(Written.Path[Next].Kind == EStep::Any &&
        Written.Path[Next].Index == 3)) {
    if (Written.Path[Next].Kind != EStep::Field)
      return silent(ESilent::NotRepresentation, Made);
    const auto *Data =
        dyn_cast_or_null<FieldDecl>(Written.Path[Next].Declaration);
    const auto *Declaring =
        Data ? dyn_cast<CXXRecordDecl>(Data->getParent()) : nullptr;
    if (!Declaring || !Collection->hasDefinition() ||
        !(Declaring->getCanonicalDecl() == Collection->getCanonicalDecl() ||
          Collection->isDerivedFrom(Declaring)))
      return silent(ESilent::NotRepresentation, Made);
  }
  // Of the root's own local by value: the copy's own collection.
  if ((Written.Root == ERoot::Local || Written.Root == ERoot::Temporary) &&
      std::none_of(Written.Path.begin(), Written.Path.begin() + i,
                   [](const CStep &Each) {
                     return Each.Kind == EStep::Deref ||
                            Each.Kind == EStep::Any;
                   }))
    return silent(ESilent::OwnLocalCopy, Made);
  // From inside its class (or one derived from it) it is its own code.
  if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(IR.Owner);
      Method && (Method->getParent()->getCanonicalDecl() ==
                     Collection->getCanonicalDecl() ||
                 Method->getParent()->isDerivedFrom(Collection)))
    return silent(ESilent::RepresentationOwnCode, Made);
  bool bOwn = false, bByValue = false;
  size_t First = 0;
  bool bThisItself = false;
  const CXXRecordDecl *Start = nullptr;
  if (entriesOwnRoot(Written, First, bThisItself, Start))
    entriesOwnPath(Written, First, static_cast<size_t>(i) + 1, bThisItself,
                   Start, bOwn, bByValue);
  return entriesJudge(Made,
                      pastOwnPointer(Written, Member) ? EEntriesHow::Away
                                                      : EEntriesHow::Removed,
                      Member, bOwn, bByValue, -1, nullptr, At, nullptr,
                      nullptr);
}

const FieldDecl *CVerification::entriesStorage(unsigned Place, bool &bOwn,
                                               bool &bByValue) const {
  const CPlace &Written = Solver.place(Place);
  // The last member the rows follow with a data member of its own class (or
  // a base's) after it, past base steps, and only by-value steps after that.
  for (int i = static_cast<int>(Written.Path.size()) - 2; i >= 0; --i) {
    const CStep &Step = Written.Path[i];
    const auto *Member = dyn_cast_or_null<FieldDecl>(Step.Declaration);
    if (Step.Kind != EStep::Field || !Member || !entriesFollowed(Member))
      continue;
    size_t Next = 0;
    const CXXRecordDecl *Collection = representationOf(
        Written.Path, static_cast<size_t>(i), Member, Next);
    if (!Collection || !Collection->hasDefinition() ||
        Next >= Written.Path.size() || Written.Path[Next].Kind != EStep::Field)
      return nullptr;
    const auto *Data =
        dyn_cast_or_null<FieldDecl>(Written.Path[Next].Declaration);
    const auto *Declaring =
        Data ? dyn_cast<CXXRecordDecl>(Data->getParent()) : nullptr;
    if (!Declaring ||
        !(Declaring->getCanonicalDecl() == Collection->getCanonicalDecl() ||
          Collection->isDerivedFrom(Declaring)))
      return nullptr;
    // (Everything reachable under it without an entry step is its
    // representation, through the dereferences of its own pointers too,
    // `&mp_Pool.mp_pImpl->m_Count`: what a function of
    // it gives of an entry is the entry step.)
    for (size_t j = Next + 1; j < Written.Path.size(); ++j)
      switch (Written.Path[j].Kind) {
      case EStep::Field:
      case EStep::Base:
      case EStep::Any:
      case EStep::Deref:
        break;
      case EStep::Element:
        if (Written.Path[j].Index == EntryIndex)
          return nullptr;
        break;
      }
    // Of the root's own local by value: the copy's own collection.
    if ((Written.Root == ERoot::Local || Written.Root == ERoot::Temporary) &&
        std::none_of(Written.Path.begin(), Written.Path.begin() + i,
                     [](const CStep &Each) {
                       return Each.Kind == EStep::Deref ||
                              Each.Kind == EStep::Any;
                     }))
      return nullptr;
    // From inside its class (or one derived from it) it is its own code.
    if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(IR.Owner);
        Method && (Method->getParent()->getCanonicalDecl() ==
                       Collection->getCanonicalDecl() ||
                   Method->getParent()->isDerivedFrom(Collection)))
      return nullptr;
    bOwn = false;
    bByValue = false;
    size_t First = 0;
    bool bThisItself = false;
    const CXXRecordDecl *Start = nullptr;
    if (entriesOwnRoot(Written, First, bThisItself, Start))
      entriesOwnPath(Written, First, static_cast<size_t>(i) + 1, bThisItself,
                     Start, bOwn, bByValue);
    return Member;
  }
  return nullptr;
}

void CVerification::entriesViews(const CInstruction &Made, CState &S,
                                 const CValue &Value, QualType Through,
                                 EEntriesHow How, const Stmt *At,
                                 unsigned From, const FunctionDecl *Generic,
                                 unsigned GenericIndex, bool bHolders) {
  // The places of each depth, each once, with whether the view of the depth
  // before can change it: the solver's Mut, the constness of the views it was
  // formed through (an integer or other bytes made from an address is never
  // a view; its conversion is judged).
  llvm::SmallVector<CTarget, 8> Places;
  llvm::DenseSet<unsigned> Seen;
  auto Add = [&](const CValue &Of) {
    for (const CTarget &Target : Of.Targets)
      if (Target.kind() == ETarget::Place && Seen.insert(Target.identity()).second)
        Places.push_back(Target);
  };
  Add(Value);
  // The type through which the places of this depth are taken: a reference
  // or pointer to them (null: what can't be told).
  QualType Type = Through;
  if (Places.empty())
    return silent(ESilent::NotAPlace, Made);
  for (unsigned Depth = 0; !Places.empty(); ++Depth) {
    // (Past the budget: the root is refused, nothing more is judged.)
    if (Solver.overBudget())
      return silent(ESilent::OverBudget, Made);
    QualType Pointee;
    if (!Type.isNull()) {
      if (!Type->isReferenceType() && !Type->isAnyPointerType() &&
          !Type->isBlockPointerType())
        return silent(ESilent::ByValueDepth, Made);
      Pointee = Type->getPointeeType();
    }
    // (What a pointer to `void` points to can be anything: as unknown.)
    const bool bAny = Pointee.isNull() || Pointee->isVoidType();
    if (Depth < From)
      silent(ESilent::JudgedAbove, Made);
    else if (!Pointee.isNull() && Pointee.isConstQualified())
      silent(ESilent::ConstView, Made);
    else {
      const CXXRecordDecl *Of = bAny ? nullptr : classOf(Pointee);
      for (const CTarget &Target : Places) {
        if (Solver.overBudget())
          return silent(ESilent::OverBudget, Made);
        if (!Target.mut()) {
          silent(ESilent::ConstView, Made);
          continue;
        }
        const unsigned Place = Target.id();
        // (F1b, the coordinator's decision: a view captured by a closure is
        // followed into the closure's body, never a hand-out by itself: the
        // findings of this place are the closure root's to settle; they are
        // made if it isn't analysed with the seed, CFlowEngine::run.)
        bool bInPlace = false;
        const llvm::SaveAndRestore<const CXXRecordDecl *> Deferred(
            DeferredTo,
            How == EEntriesHow::Kept || How == EEntriesHow::KeptView
                ? closureFollows(Made, Place, Depth + CaptureContentShift,
                                 bInPlace)
                : nullptr);
        const llvm::SaveAndRestore<bool> DeferredInPlace(bDeferredInPlace,
                                                         bInPlace);
        // (What the path limit cut, judged here: the root is refused.)
        if (Solver.phaseCutPlace(Place))
          Solver.noteCutJudged();
        if (Generic) {
          llvm::SmallVector<const CXXRecordDecl *, 4> Classes;
          if (entryOfFollowed(Solver.place(Place))) {
            silent(ESilent::EntryNotView, Made);
            continue;
          }
          // (A holder `co_return`ed or `co_yield`ed into a promise whose
          // value type is a reference or a pointer to const: returned
          // through that type, as a `return` from a function of that result
          // type, a read (H4); the collection itself stays judged as given
          // to the generic code.)
          bool bOwnPlace = false, bByValuePlace = false;
          if (bConstPromiseValue &&
              !entriesPlace(Place, bOwnPlace, bByValuePlace)) {
            silent(ESilent::ConstPromiseValue, Made);
            continue;
          }
          if (!genericCallee(Generic, GenericIndex, holderTypeOf(Place),
                             Classes)) {
            silent(ESilent::NotGenericCallee, Made);
            continue;
          }
          const llvm::SaveAndRestore<const FunctionDecl *> GivenTo(
              GenericJudged, Generic);
          entriesHolderOf(Classes, Made, How, Place, At);
          continue;
        }
        bool bOwn = false, bByValue = false;
        if (!entriesPlace(Place, bOwn, bByValue))
          if (const FieldDecl *Member = entriesStorage(Place, bOwn, bByValue)) {
            entriesJudge(Made,
                         pastOwnPointer(Solver.place(Place), Member)
                             ? EEntriesHow::Away
                             : How,
                         Member, bOwn, bByValue, -1, nullptr, At, nullptr,
                         nullptr);
            continue;
          }
        entriesFinding(Made, How, Place, Of, At);
        // (Of the view relation's holders only, bHolders.)
        if (!bHolders)
          continue;
        // (A holder, not an actor: every hand-out row applies to it as to
        // the collection; an actor's own members and holders are no view
        // the relation takes, as the collection in it isn't.)
        // (A holder the root names: not one reached through a pointer loaded
        // from memory, whose address was judged where it was kept (the store
        // row judges every store of a named holder's address), as a
        // collection there isn't M; what a pointer parameter points to is
        // named (its caller's call of a function that isn't generic judges
        // nothing), and so is what an owner of OwnerTypes owns (made by
        // `new`, its address kept by no judged store: the holder the owner
        // holds, as heldFields has it).)
        const CPlace &Named = Solver.place(Place);
        // (Not an entry of a collection the rows follow, which is no view of
        // it (the stated limits: a pointer to an entry is no view of the
        // collection; an inner collection of a nested annotated one); nor, of
        // a return, the object the function was called on: its caller's.)
        // (Not the dereference of what names the own object, a closure's
        // `this` capture: its own.)
        if (entryOfFollowed(Named)) {
          silent(ESilent::EntryNotView, Made);
          continue;
        }
        // (Only of a keeping or a return: a holder reached through a loaded
        // pointer given to code is judged at that call like a named one,
        // The coordinator's decision on LIM-1.)
        if ((How == EEntriesHow::Kept || How == EEntriesHow::KeptView) &&
            loadedHolder(Place)) {
          silent(ESilent::LoadedHolder, Made);
          continue;
        }
        if (Made.Op == EOp::Ret && Named.Root == ERoot::This &&
            llvm::all_of(Named.Path, [](const CStep &Step) {
              return Step.Kind == EStep::Base;
            })) {
          silent(ESilent::ReturnOwnObject, Made);
          continue;
        }
        // (Of a place whose type the solver doesn't know: the class the
        // instruction takes it as at this depth, NY19.)
        QualType Holder = holderTypeOf(Place);
        if (Holder.isNull() && !bAny && Pointee->isRecordType())
          Holder = Pointee;
        if (Holder.isNull()) {
          silent(ESilent::TypelessPlace, Made);
          continue;
        }
        if (classOf(Holder) && derivesFromActorClass(classOf(Holder))) {
          silent(ESilent::ActorNotHolder, Made);
          continue;
        }
        llvm::SmallVector<const CXXRecordDecl *, 4> Classes, Holders;
        holderClasses(
            Holder,
            [](const FieldDecl *Field) { return entriesFollowed(Field); },
            Classes);
        for (const CXXRecordDecl *Class : Classes)
          if (!derivesFromActorClass(Class))
            Holders.push_back(Class);
        if (Holders.empty()) {
          silent(ESilent::ActorNotHolder, Made);
          continue;
        }
        entriesHolderOf(Holders, Made, How, Place, At);
      }
    }
    // The next depth: what they hold, while what they are taken as is a
    // reference or pointer (or can't be told: then of the places that can
    // hold one, not an object of class type).
    // (Of the holders, an object of class type by its cells: what its members
    // hold, of any type.)
    if (!bAny && !Pointee->isReferenceType() && !Pointee->isAnyPointerType() &&
        !Pointee->isBlockPointerType()) {
      if (!Generic || !Pointee->isRecordType())
        return silent(ESilent::ByValueDepth, Made);
      Type = QualType();
    } else
      Type = bAny ? QualType() : Pointee;
    // (Of the places whose stores are followed: what is stored anywhere else
    // was judged where stored, entriesStoreFollowed.)
    CValue Held;
    for (const CTarget &Target : Places) {
      const QualType Own = Solver.placeType(Target.id());
      const bool bRecord =
          !Own.isNull() && Own.getNonReferenceType()->isRecordType();
      // (A capture its makers followed into this closure's body: what they
      // stored, judged where it leaves the body, seededCapture.)
      if (!(Generic ? bRecord && !Solver.cellObject(Target.id())
                    : (bAny && bRecord) ||
                          (!entriesStoreFollowed(Target.id()) &&
                           !seededCapture(Target.id()))))
        Held.add(Target.withMut(true));
    }
    Places.clear();
    if (Held.Targets.empty())
      return silent(ESilent::NoDeeperView, Made);
    Add(Solver.load(S, Held));
  }
  return silent(ESilent::NoDeeperView, Made);
}

void CVerification::entriesTypeless(const CInstruction &Made,
                                    EEntriesHow How, unsigned Place,
                                    const Stmt *At) {
  bool bOwn = false, bByValue = false;
  if (const FieldDecl *Member = entriesStorage(Place, bOwn, bByValue))
    return entriesJudge(Made,
                        pastOwnPointer(Solver.place(Place), Member)
                            ? EEntriesHow::Away
                            : How,
                        Member, bOwn, bByValue, -1, nullptr, At, nullptr,
                        nullptr);
  return silent(ESilent::TypelessPlace, Made);
}

void CVerification::entriesHolderOf(
    llvm::ArrayRef<const CXXRecordDecl *> Classes, const CInstruction &Made,
    EEntriesHow How, unsigned Place, const Stmt *At) {
  const llvm::SmallVector<const CXXRecordDecl *, 4> Only(Classes.begin(),
                                                         Classes.end());
  HolderClassesOnly = &Only;
  auto Reset = llvm::make_scope_exit([&] { HolderClassesOnly = nullptr; });
  return entriesHolder(Made, How, Place, nullptr, At, false, false, false);
}

bool CVerification::loadedHolder(unsigned Place) const {
  // (Not the dereference of what names the own object, a closure's `this`
  // capture: its own.)
  size_t OwnFirst = 0;
  bool bOwnThis = false;
  const CXXRecordDecl *OwnClass = nullptr;
  const bool bOwnRoot =
      entriesOwnRoot(Solver.place(Place), OwnFirst, bOwnThis, OwnClass);
  for (int At = static_cast<int>(Place); At >= 0;
       At = Solver.parentOf(static_cast<unsigned>(At))) {
    const CPlace &Each = Solver.place(static_cast<unsigned>(At));
    if (Each.Path.empty() || Each.Path.back().Kind != EStep::Deref ||
        (bOwnRoot && Each.Path.size() <= OwnFirst))
      continue;
    const int Pointer = Solver.parentOf(static_cast<unsigned>(At));
    const bool bParameter =
        Each.Path.size() == 1 && Each.Root == ERoot::Local &&
        isa_and_nonnull<ParmVarDecl>(Each.anchorDecl());
    const CXXRecordDecl *Owner =
        Pointer >= 0 ? classOf(Solver.placeType(static_cast<unsigned>(Pointer)))
                     : nullptr;
    if (!bParameter && !(Owner && !ownedType(Owner).isNull()))
      return true;
  }
  return false;
}

bool CVerification::seededCapture(unsigned Place) const {
  const CPlace &Into = Solver.place(Place);
  if (!Credits || Into.Root != ERoot::This || Into.Path.size() != 1 ||
      Into.Path[0].Kind != EStep::Field)
    return false;
  const auto *Field = dyn_cast_or_null<FieldDecl>(Into.Path[0].Declaration);
  const auto *Closure =
      Field ? dyn_cast<CXXRecordDecl>(Field->getParent()) : nullptr;
  if (!Closure || !Closure->isLambda())
    return false;
  const auto It = Credits->Seeds.find(Closure);
  return It != Credits->Seeds.end() &&
         (It->second.ByCopy.contains(Field) ||
          It->second.FollowsUnnamed.contains(Field));
}

bool CVerification::entriesStoreFollowed(unsigned Place) {
  // (A local whose address is kept only in another local that is only read,
  // written through or loaded from, `auto **ppItems = &pItems`, is followed:
  // entriesLocalFollowed.)
  if (!Solver.isExact(Place) && !entriesLocalFollowed(Place))
    return false;
  const CPlace &Into = Solver.place(Place);
  const bool bClosure =
      Into.Root == ERoot::Temporary && !Into.Path.empty() &&
      isa_and_nonnull<CXXRecordDecl>(
          classOf(Into.Type.isNull() ? QualType() : Into.Type)) &&
      classOf(Into.Type)->isLambda();
  return (Into.Root == ERoot::Local || Into.Root == ERoot::Temporary) &&
         (bClosure || llvm::all_of(Into.Path, [](const CStep &Step) {
            return Step.Kind == EStep::Element && Step.Index != EntryIndex;
          }));
}

bool CVerification::ownerNewAtUse(unsigned Owner) {
  if (!Solver.ownerOwnsOwn(Owner))
    return false;
  // (Only an owner that refers to an object needs the new-object proof: a
  // unique one owns its own, whatever made it.)
  const CPlace &Object = Solver.place(Owner);
  if ((Object.Root != ERoot::Local && Object.Root != ERoot::Temporary) ||
      !referringOwner(classOf(Solver.placeType(Owner))))
    return true;
  freshKeyIndex();
  const auto It = KeyWritesOf.find(Owner);
  // (Its address used where this index can't see what writes it (stored,
  // converted): only where such a use is on a way to this use, past no end
  // of the owner (the proof
  // looks at the way from the owner's making to the use; what the owner is
  // given to after the use doesn't matter. A use of the address before a
  // making on such a way stays: a making writes the same storage.)
  if (const auto Escapes = KeyEscapeAt.find(Owner);
      Escapes != KeyEscapeAt.end()) {
    llvm::SmallVector<CReachingStore, 8> Stores(Escapes->second.begin(),
                                                Escapes->second.end());
    if (It != KeyWritesOf.end())
      for (const CReachingStore &Each : It->second)
        if (Each.Made->Op == EOp::Ends || Each.Made->Op == EOp::EndLife)
          Stores.push_back({Each.Block, Each.Index, Each.Made, true});
    llvm::stable_sort(Stores, [](const CReachingStore &A,
                                 const CReachingStore &B) {
      return std::make_pair(A.Block, A.Index) < std::make_pair(B.Block, B.Index);
    });
    llvm::SmallVector<const CInstruction *, 4> Reaching;
    reachingIn(Stores, {CurrentBlock, CurrentIndex}, Reaching);
    if (llvm::any_of(Reaching, [&](const CInstruction *Each) {
          return Each == ReachingAll ||
                 llvm::any_of(Escapes->second,
                              [&](const CReachingStore &Escape) {
                                return Escape.Made == Each;
                              });
        }))
      return false;
  }
  if (It == KeyWritesOf.end())
    return true;
  llvm::SmallVector<const CInstruction *, 4> Writes;
  reachingIn(It->second, {CurrentBlock, CurrentIndex}, Writes);
  // (An exceptional way: every write of it.)
  if (llvm::is_contained(Writes, ReachingAll)) {
    Writes.clear();
    for (const CReachingStore &Each : It->second)
      Writes.push_back(Each.Made);
  }
  return llvm::all_of(Writes, [&](const CInstruction *Write) {
    return Write == ReachingEntry ||
           ((Write->Op == EOp::Construct || Write->Op == EOp::Call) &&
            Write->bOwnerNew && Write->Target.Kind == EOperand::Place &&
            Write->Target.Id == Owner) ||
           Write->Op == EOp::Ends || Write->Op == EOp::EndLife;
  });
}

bool CVerification::entriesOwnLocal(unsigned Place) {
  const CPlace &Object = Solver.place(Place);
  // (Of a closure, the maker's own local captured by reference: a variable
  // that is an object, not a reference; the same local.)
  const auto *CapturedLocal =
      Object.Root == ERoot::Captured
          ? dyn_cast_or_null<VarDecl>(Object.anchorDecl())
          : nullptr;
  if (Object.Root != ERoot::Local && Object.Root != ERoot::Temporary &&
      !(CapturedLocal && CapturedLocal->hasLocalStorage() &&
        !CapturedLocal->getType()->isReferenceType()))
    return false;
  // By value, but through what an owner of OwnerTypes it holds owns (the
  // owner's own pointer dereferenced, as a body of its `->` gives it: what
  // the solver's step through an owner without a dereference was).
  for (int At = static_cast<int>(Place); At >= 0; At = Solver.parentOf(At)) {
    const CPlace &Each = Solver.place(static_cast<unsigned>(At));
    if (Each.Path.empty())
      break;
    switch (Each.Path.back().Kind) {
    // (A member of the class of the place it is stepped on, or of a base of
    // it: one stepped on a place of another class (a slot reinterpreted as
    // another class, a closure's body taken as another root's) or of no type
    // is not the own local's, D2 §2.6.)
    case EStep::Field:
      if (!memberOfClass(
              classOf(Solver.placeType(
                  static_cast<unsigned>(Solver.parentOf(At)))),
              dyn_cast_or_null<FieldDecl>(Each.Path.back().Declaration)))
        return false;
      break;
    case EStep::Base:
    case EStep::Element:
      break;
    // (Somewhere in a listed collection's representation (`Any` 3, also
    // through its own pointers): the copy's own.)
    case EStep::Any:
      if (Each.Path.back().Index == 3)
        break;
      return false;
    case EStep::Deref: {
      bool bOwned = false;
      for (int Up = Solver.parentOf(At); Up >= 0 && !bOwned;
           Up = Solver.parentOf(Up)) {
        // (An owner of OwnerTypes that owns its own: the positive proof,
        // Solver.ownerOwnsOwn.)
        if (const CXXRecordDecl *Class = classOf(Solver.placeType(Up));
            Class && Class->hasDefinition() && !ownedType(Class).isNull() &&
            ownerNewAtUse(static_cast<unsigned>(Up)))
          bOwned = true;
        const CPlace &Below = Solver.place(static_cast<unsigned>(Up));
        if (Below.Path.empty() || (Below.Path.back().Kind != EStep::Field &&
                                   Below.Path.back().Kind != EStep::Base))
          break;
      }
      if (!bOwned)
        return false;
      break;
    }
    }
  }
  return true;
}

llvm::StringRef gateName(EGate Reason) {
  switch (Reason) {
#define G(Name)                                                                \
  case EGate::Name:                                                            \
    return #Name;
    G(UnitNotCompiled)
    G(RuleNotDeclared)
    G(FlagsOnlyNoSinkOwner)
    G(FlagsOnlyNoSink)
    G(ListedOwnCodeNoArgument)
    G(NoPhaseSink)
    G(FlagSinkNoClass)
    G(FlagSinkNoHolder)
#undef G
  }
  return "?";
}

llvm::StringRef silentName(ESilent Reason) {
  switch (Reason) {
#define D(Name)                                                                \
  case ESilent::Name:                                                          \
    return #Name;
    D(NoPhaseRows)
    D(OverBudget)
    D(ClosureNeverMade)
    D(ImplicitCopyRoot)
    D(FollowedValue)
    D(NoOperandUse)
    D(MemberPointerReported)
    D(ListsHarmless)
    D(HandleFact)
    D(JudgedAbove)
    D(GivesBack)
    D(CalleeConvertsNothing)
    D(IntrusiveLinks)
    D(ConstConversion)
    D(CastBack)
    D(StoreFollowed)
    D(BeforeCaptures)
    D(NotAPlace)
    D(ConstView)
    D(MovedFromParameter)
    D(NotTheCollection)
    D(NotAClass)
    D(TypelessPlace)
    D(MemberOwnRows)
    D(HoldsNoFollowed)
    D(NotOfTheClass)
    D(HoldsNoFlag)
    D(FlagReported)
    D(FlagOfTemporary)
    D(ConstPromiseValue)
    D(OwnLocalCopy)
    D(OwnLocalEnd)
    D(HolderJudgedAbove)
    D(GenericBody)
    D(NotGenericCallee)
    D(ClearedOnly)
    D(InItsPhase)
    D(InItsPhaseOnParameter)
    D(MadeHere)
    D(FreshKeyRemoval)
    D(KeptIntoOwn)
    D(InsideNoClass)
    D(ByValueDepth)
    D(NoDeeperView)
    D(LoadedHolder)
    D(EntryNotView)
    D(ListedOwnObject)
    D(ActorNotHolder)
    D(RelatedClassReads)
    D(ReturnOwnObject)
    D(FollowedIntoClosure)
    D(ClosureOutParameter)
    D(NoHandles)
    D(HandleReassigned)
    D(RangeLoop)
    D(NotTheHandle)
    D(HandleOwnCode)
    D(HandleCarried)
    D(StandardInert)
    D(HandleNotKept)
    D(ClearedNotARemoval)
    D(ClearedAtRemoval)
    D(UnlinkedWithin)
    D(RemovedFromReceiver)
    D(RepresentationOwnCode)
    D(NotRepresentation)
#undef D
  }
  return "";
}

void CVerification::silent(ESilent Reason, const CInstruction &Made) {
  if (!Credits || !Credits->Silences)
    return;
  // (Its position in the root's IR: the instruction's block and index.)
  if (InstructionAt.empty())
    for (unsigned Block = 0; Block < IR.Blocks.size(); ++Block)
      for (unsigned Index = 0; Index < IR.Blocks[Block].Instructions.size();
           ++Index)
        InstructionAt[&IR.Blocks[Block].Instructions[Index]] = {Block, Index};
  CSilence Silence;
  Silence.Root = IR.Owner;
  Silence.Reason = Reason;
  Silence.At = Made.Source;
  if (const auto At = InstructionAt.find(&Made); At != InstructionAt.end()) {
    Silence.Block = At->second.first;
    Silence.Index = At->second.second;
  }
  Credits->Silences(Silence);
}

void CVerification::entriesReport(const CInstruction &Made,
                                  CRowFinding::EKind Kind,
                                  const FieldDecl *Member, const Stmt *At,
                                  EEntriesHow How) {
  CRowFinding Finding;
  Finding.Kind = Kind;
  Finding.Annotation = EAnnotation::ActorEntries;
  Finding.At = At ? At : Made.Source;
  // (The ninth review's message 10: a view stored or converted is reported at
  // the value stored or converted, `&mp_Map` of `mp_pBody = &mp_Map`, not at
  // the start of the whole expression; a capture at the capture.)
  if (How != EEntriesHow::Removed && Finding.At == Made.Source &&
      Made.Op == EOp::Store && !Made.Operands.empty() &&
      !(Made.Target.Kind == EOperand::Place &&
        isCaptureMember(Solver.place(Made.Target.Id)))) {
    const Stmt *Value =
        !Made.OperandSources.empty() ? Made.OperandSources[0] : nullptr;
    if (!Value && Made.Operands[0].Kind == EOperand::Register &&
        Made.Operands[0].Id < IR.RegisterSources.size())
      Value = IR.RegisterSources[Made.Operands[0].Id];
    if (Value)
      Finding.At = Value;
  }
  // (Of a conversion: placed at what it converts, as written, FlowEntry.)
  Finding.bConversion = Made.Op == EOp::Pointer && Finding.At == Made.Source;
  Finding.Anchor = Made.Anchor;
  Finding.Declared = Member;
  fixedWhere(Made, Finding.Where, Finding.WhereKind,
             /*bGenericInEnclosing=*/true);
  if (Kind == CRowFinding::EKind::Changed)
    entriesHandOut(Made, How, Finding);
  // What else the change's text says; a handle kept in a
  // member: that member (H9 with H2, the tenth review's T2).
  if (Kind == CRowFinding::EKind::Changed && Finding.HandOut == EHandOut::None) {
    Finding.Detail = ReportDetail;
    Finding.Holder = ReportHolder;
    Finding.bHolderOwner = bReportHolderOwner;
  }
  if (How == EEntriesHow::KeptView && KeptHandleMember) {
    Finding.HandOut = EHandOut::KeptInMember;
    Finding.HandOutTo = KeptHandleMember;
  }
  // (Of a keeping the closure's body follows: the closure root's to settle,
  // CFlowEngine::run.)
  // (Of a closure called where it is made: its body is this root's, which
  // judges what it does.)
  if (DeferredTo && bDeferredInPlace)
    return silent(ESilent::FollowedIntoClosure, Made);
  if (DeferredTo) {
    silent(ESilent::FollowedIntoClosure, Made);
    Finding.FollowedInto = DeferredTo;
    Finding.bFollowedIfStays = bDeferredIfStays;
    Finding.bFollowedNotCoroutine =
        CaptureContentShift != 0 || StoreCapturedInto;
  }
  // (Of a closure's store into its maker's local captured by reference: the
  // engine's to settle by how the closures are used, CFlowEngine::run.)
  if (OutParameterOf) {
    silent(ESilent::ClosureOutParameter, Made);
    Finding.OutParameterOf = OutParameterOf;
    Finding.OutParameter = OutParameter;
  }
  Report(Finding);
}

void CVerification::entriesHandOut(const CInstruction &Made, EEntriesHow How,
                                   CRowFinding &Finding) const {
  // A removal (R1): what it is reached through, the operand judged.
  if (How == EEntriesHow::Removed && Made.Op != EOp::Pointer) {
    if (const COperand *Removed = FreshRemovalOperand) {
      // (The value it is reached through: past the steps that keep what a
      // pointer designates, a member, a base, a dereference.)
      COperand Through = *Removed;
      for (unsigned n = 0; n < 8; ++n) {
        const CInstruction *Defined = definition(Through);
        if (!Defined || !stepBase(*Defined) ||
            (Defined->Op != EOp::Field && Defined->Op != EOp::Base &&
             Defined->Op != EOp::Deref) ||
            stepBase(*Defined).Kind != EOperand::Register)
          break;
        Through = stepBase(*Defined);
      }
      if (Through.Kind == EOperand::Register &&
          Through.Id < IR.RegisterSources.size())
        Finding.ThroughValue = IR.RegisterSources[Through.Id];
      Finding.ThroughLocal = throughLocal(*Removed);
    }
    return;
  }
  // H4: returned; of a holder given to the generic `return_value` /
  // `yield_value` (R4), given to it.
  if ((Made.bCoreturn || Made.bYield) && GenericJudged && bValuePromise) {
    Finding.HandOut = EHandOut::Given;
    Finding.HandOutTo = GenericJudged;
    return;
  }
  if (Made.bCoreturn || Made.bYield || Made.Op == EOp::Ret) {
    Finding.HandOut = EHandOut::Returned;
    return;
  }
  switch (Made.Op) {
  // H5: its address converted (also a holder's, R3.1: a view of its
  // representation, judged as a removal of what it holds).
  case EOp::Pointer:
    // (To what: the type its expression has, FlowEntry.)
    Finding.HandOut = EHandOut::Converted;
    if (Made.Result && Made.Result < IR.RegisterSources.size())
      Finding.ThroughValue = IR.RegisterSources[Made.Result];
    // Stored into a local whose value only a cast back
    // reads: the removal through that cast is reached through the local.
    Finding.ThroughLocal = convertedInto(Made);
    return;
  case EOp::Store: {
    // H3: a closure's store into its maker's local captured by reference.
    if (OutParameter) {
      Finding.HandOut = EHandOut::PutInCaptured;
      Finding.HandOutTo = OutParameter;
      Finding.ThroughLocal = OutParameter;
      return;
    }
    if (Made.Target.Kind != EOperand::Place) {
      Finding.HandOut = EHandOut::Kept;
      return;
    }
    const CPlace &Into = Solver.place(Made.Target.Id);
    // H3: captured by a closure (its capture member).
    if (isCaptureMember(Into)) {
      Finding.HandOut = EHandOut::Captured;
      Finding.bHandOutBlock = isa_and_nonnull<VarDecl>(declarationNamed(Into));
      if (const int Closure = Solver.parentOf(Made.Target.Id); Closure >= 0)
        Finding.HandOutClosure =
            classOf(Solver.placeType(static_cast<unsigned>(Closure)));
      return;
    }
    // H3: a local that a closure captures by reference (a store into it is
    // judged where it is made only then). (chosen
    // by the local's own facts: a local, or a member of one, whose address
    // leaves otherwise, given to a function or kept, is put there, H8.)
    if (Into.Root == ERoot::Local &&
        llvm::all_of(Into.Path, [](const CStep &Step) {
          return Step.Kind == EStep::Field || Step.Kind == EStep::Element;
        }))
      if (const auto *Local = dyn_cast_or_null<VarDecl>(Into.anchorDecl())) {
        bool bCaptured = false, bEscapes = false;
        const NamedDecl *Via = nullptr;
        localAddressUses(Local, bCaptured, bEscapes, Via);
        if (bEscapes || !Into.Path.empty()) {
          Finding.HandOut = EHandOut::PutInEscaped;
          Finding.HandOutTo = Local;
          Finding.HandOutVia = Via;
          Finding.bLocalEscapes = bEscapes;
          Finding.ThroughLocal = Local;
          return;
        }
      }
    if ((Into.Root == ERoot::Local || Into.Root == ERoot::Captured) &&
        Into.Path.empty())
      if (const auto *Local = dyn_cast_or_null<VarDecl>(Into.anchorDecl())) {
        Finding.HandOut = EHandOut::PutInCaptured;
        Finding.HandOutTo = Local;
        Finding.ThroughLocal = Local;
        return;
      }
    // H2: kept in a member.
    if (!Into.Path.empty() && Into.Path.back().Kind == EStep::Field)
      if (const auto *Field =
              dyn_cast_or_null<FieldDecl>(Into.Path.back().Declaration)) {
        Finding.HandOut = EHandOut::KeptInMember;
        Finding.HandOutTo = Field;
        return;
      }
    // H8 elsewhere than in a constructor or destructor, as H1: a pointer
    // stored into the temporary a call's reference parameter is bound to
    // (`T *&&`, `T *const &`) is given to that call's function.
    if (Into.Root == ERoot::Temporary && Into.Path.empty() &&
        !isa_and_nonnull<CXXConstructorDecl, CXXDestructorDecl>(IR.Owner))
      if (const Stmt *Temporary = Into.anchorStmt()) {
        DynTypedNode Node = DynTypedNode::create(*Temporary);
        for (unsigned n = 0; n < 8; ++n) {
          const auto Parents = Context.getParents(Node);
          if (Parents.empty())
            break;
          Node = Parents[0];
          const FunctionDecl *Callee = nullptr;
          if (const auto *Call = Node.get<CallExpr>())
            Callee = Call->getDirectCallee();
          else if (const auto *Construct = Node.get<CXXConstructExpr>())
            Callee = Construct->getConstructor();
          else if (Node.get<Expr>())
            continue;
          // (Not of a promise's `return_value` / `yield_value`: a `co_return`
          // or a `co_yield` returns what it is given, H4.)
          if (Callee && !Made.bCoreturn && !Made.bYield &&
              !(Callee->getIdentifier() &&
                (Callee->getName() == "return_value" ||
                 Callee->getName() == "yield_value"))) {
            Finding.HandOut = EHandOut::Given;
            Finding.HandOutTo = Callee;
            return;
          }
          break;
        }
      }
    Finding.HandOut = EHandOut::Kept;
    return;
  }
  case EOp::Construct:
    // H2: kept by the object constructed from it.
    if (How != EEntriesHow::Given) {
      const auto *Constructor =
          dyn_cast_or_null<CXXConstructorDecl>(Made.Declaration);
      Finding.HandOut = EHandOut::KeptByObject;
      Finding.HandOutTo = Constructor ? Constructor->getParent() : nullptr;
      return;
    }
    [[fallthrough]];
  case EOp::Call:
    // H1, H8, H9: given to the function the call names.
    Finding.HandOut = EHandOut::Given;
    Finding.HandOutTo = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
    return;
  default:
    Finding.HandOut = EHandOut::Kept;
    return;
  }
}

const VarDecl *CVerification::throughLocal(COperand Operand) const {
  // (A pointer loaded from the variable and dereferenced, through the steps
  // that keep what it designates: a member, a base.)
  bool bDeref = false;
  for (unsigned n = 0; n < 8; ++n) {
    if (Operand.Kind == EOperand::Place || Operand.Kind == EOperand::Address) {
      const CPlace &Place = Solver.place(Operand.Id);
      if ((Place.Root != ERoot::Local && Place.Root != ERoot::Captured) ||
          Place.Path.empty() || Place.Path.front().Kind != EStep::Deref)
        return nullptr;
      return dyn_cast_or_null<VarDecl>(Place.anchorDecl());
    }
    const CInstruction *Defined = definition(Operand);
    if (!Defined || !stepBase(*Defined))
      return nullptr;
    switch (Defined->Op) {
    case EOp::Load: {
      const COperand From = stepBase(*Defined);
      if (!bDeref ||
          (From.Kind != EOperand::Place && From.Kind != EOperand::Address))
        return nullptr;
      const CPlace &Place = Solver.place(From.Id);
      if ((Place.Root != ERoot::Local && Place.Root != ERoot::Captured) ||
          !Place.Path.empty())
        return nullptr;
      return dyn_cast_or_null<VarDecl>(Place.anchorDecl());
    }
    case EOp::Deref:
      bDeref = true;
      [[fallthrough]];
    case EOp::Field:
    case EOp::Base:
      Operand = stepBase(*Defined);
      continue;
    // A cast back of what was loaded: the same object.
    case EOp::Pointer:
      if (Defined->Operands.empty())
        return nullptr;
      Operand = Defined->Operands[0];
      continue;
    default:
      return nullptr;
    }
  }
  return nullptr;
}

const VarDecl *CVerification::convertedInto(const CInstruction &Converted) const {
  if (!Converted.Result)
    return nullptr;
  // The one local the conversion is stored into (its whole, by value).
  const VarDecl *Local = nullptr;
  unsigned LocalPlace = 0;
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Each : Block.Instructions)
      for (const COperand &Operand : Each.Operands)
        if (Operand.Kind == EOperand::Register &&
            Operand.Id == Converted.Result) {
          if (Each.Op != EOp::Store || Each.Target.Kind != EOperand::Place ||
              Local)
            return nullptr;
          const CPlace &Into = Solver.place(Each.Target.Id);
          Local = Into.Root == ERoot::Local && Into.Path.empty()
                      ? dyn_cast_or_null<VarDecl>(Into.anchorDecl())
                      : nullptr;
          if (!Local)
            return nullptr;
          LocalPlace = Each.Target.Id;
        }
  if (!Local)
    return nullptr;
  // Whose address is never used, and whose every load only a conversion
  // back reads.
  llvm::DenseSet<unsigned> Loaded;
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Each : Block.Instructions) {
      for (const COperand &Operand : Each.Operands)
        if (Operand.Kind == EOperand::Address && Operand.Id == LocalPlace)
          return nullptr;
      if (Each.Op == EOp::Load && Each.Target.Kind == EOperand::Place &&
          Each.Target.Id == LocalPlace && Each.Result)
        Loaded.insert(Each.Result);
    }
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Each : Block.Instructions)
      for (const COperand &Operand : Each.Operands)
        if (Operand.Kind == EOperand::Register && Loaded.contains(Operand.Id) &&
            Each.Op != EOp::Pointer)
          return nullptr;
  return Local;
}

void CVerification::localAddressUses(const VarDecl *Local, bool &bCaptured,
                                     bool &bEscapes,
                                     const NamedDecl *&Via) const {
  // (The closures that leave, by their places.)
  llvm::DenseSet<unsigned> Leaving;
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Made : Block.Instructions)
      if (Made.Op == EOp::MkClosure &&
          static_cast<EClosure>(Made.Kind) == EClosure::Leaves &&
          Made.Target.Kind == EOperand::Place)
        Leaving.insert(Made.Target.Id);
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Made : Block.Instructions)
      for (unsigned k = 0; k < Made.Operands.size(); ++k) {
        const COperand &Operand = Made.Operands[k];
        if (Operand.Kind != EOperand::Address)
          continue;
        const CPlace &Of = Solver.place(Operand.Id);
        if (Of.Root != ERoot::Local || !Of.Path.empty() ||
            Of.anchorDecl() != Local)
          continue;
        // (A by-reference capture: bound into a member of a closure that
        // leaves.)
        if (Made.Op == EOp::Store && k == 0 &&
            static_cast<EStore>(Made.Kind) == EStore::Bind &&
            Made.Target.Kind == EOperand::Place &&
            isCaptureMember(Solver.place(Made.Target.Id)) &&
            Solver.parentOf(Made.Target.Id) >= 0 &&
            Leaving.contains(
                static_cast<unsigned>(Solver.parentOf(Made.Target.Id)))) {
          bCaptured = true;
          continue;
        }
        // (Loaded or stored whole: what the solver follows.)
        if ((Made.Op == EOp::Load || Made.Op == EOp::Store) &&
            Made.Target.Kind == EOperand::Place && Made.Target.Id == Operand.Id)
          continue;
        bEscapes = true;
        if (!Via && (Made.Op == EOp::Call || Made.Op == EOp::Construct))
          Via = dyn_cast_or_null<NamedDecl>(Made.Declaration);
        // (Its address converted, `fg_Bytes(&Local)` of a `void *`: the call
        // the conversion is given to.)
        if (!Via && Made.Op == EOp::Pointer && Made.Result)
          for (const CBlock &Each : IR.Blocks)
            for (const CInstruction &Use : Each.Instructions)
              if (!Via && (Use.Op == EOp::Call || Use.Op == EOp::Construct) &&
                  llvm::any_of(Use.Operands, [&](const COperand &Given) {
                    return Given.Kind == EOperand::Register &&
                           Given.Id == Made.Result;
                  }))
                Via = dyn_cast_or_null<NamedDecl>(Use.Declaration);
      }
}

const CXXRecordDecl *
CVerification::closureOutParameter(const CInstruction &Made,
                                   const VarDecl *&Variable) {
  Variable = nullptr;
  if (Made.Op != EOp::Store || Made.Target.Kind != EOperand::Place ||
      IR.Kind != ERootKind::Lambda)
    return nullptr;
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(IR.Owner);
  const CXXRecordDecl *Closure = Method ? Method->getParent() : nullptr;
  if (!Closure || !Closure->isLambda())
    return nullptr;
  // (The variable itself, Captured(v) with no step: a store into what a
  // pointer it holds points to is a store into that object.)
  const CPlace &Into = Solver.place(Made.Target.Id);
  if (Into.Root != ERoot::Captured || !Into.Path.empty())
    return nullptr;
  // (A variable of a function, by reference at every closure between: a
  // copy in an enclosing closure is named by its member, referredByCapture;
  // a reference designates another object.)
  const auto *Local = dyn_cast_or_null<VarDecl>(Into.anchorDecl());
  if (!Local || !Local->hasLocalStorage() || Local->isInitCapture() ||
      Local->getType()->isReferenceType())
    return nullptr;
  for (const LambdaCapture &Capture : Closure->captures())
    if (Capture.capturesVariable() && Capture.getCapturedVar() == Local &&
        Capture.getCaptureKind() == LCK_ByRef) {
      Variable = Local;
      return Closure;
    }
  return nullptr;
}

void CVerification::closureUses() {
  if (bClosureUsesScanned || !Credits)
    return;
  bClosureUsesScanned = true;
  // (The root's own body, of a closure.)
  if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(IR.Owner);
      IR.Kind == ERootKind::Lambda && Method && Method->getParent()->isLambda())
    Credits->ClosureUses[Method->getParent()].Scanned.insert(IR.Owner);
  auto ClosureOf = [&](unsigned Place) -> const CXXRecordDecl * {
    const CXXRecordDecl *Class = classOf(Solver.placeType(Place));
    return Class && Class->isLambda() ? Class : nullptr;
  };
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Made : Block.Instructions) {
      // (The object's own lifetime: no use of what it holds.)
      if (Made.Op == EOp::Decl || Made.Op == EOp::Ends ||
          Made.Op == EOp::Unwound || Made.Op == EOp::EndLife)
        continue;
      if (Made.Op == EOp::MkClosure && Made.Target.Kind == EOperand::Place &&
          Made.Target.Id < IR.Places.size())
        if (const CXXRecordDecl *Closure = ClosureOf(Made.Target.Id))
          Credits->ClosureUses[Closure].bMade = true;
      // (A capture of it into another closure: by reference or by copy, the
      // other closure's member.)
      const CXXRecordDecl *Into = nullptr;
      if ((Made.Op == EOp::Store || Made.Op == EOp::Construct) &&
          Made.Target.Kind == EOperand::Place &&
          Made.Target.Id < IR.Places.size()) {
        const CPlace &Target = Solver.place(Made.Target.Id);
        if (!Target.Path.empty() && Target.Path.back().Kind == EStep::Field)
          if (const auto *Field =
                  dyn_cast_or_null<FieldDecl>(Target.Path.back().Declaration))
            if (const auto *Parent = dyn_cast<CXXRecordDecl>(Field->getParent());
                Parent && Parent->isLambda())
              Into = Parent;
      }
      const auto *Callee = dyn_cast_or_null<CXXMethodDecl>(Made.Declaration);
      for (unsigned k = 0; k < Made.Operands.size(); ++k) {
        const COperand &Operand = Made.Operands[k];
        if ((Operand.Kind != EOperand::Place &&
             Operand.Kind != EOperand::Address &&
             Operand.Kind != EOperand::Object) ||
            Operand.Id >= IR.Places.size())
          continue;
        const CXXRecordDecl *Closure = ClosureOf(Operand.Id);
        if (!Closure)
          continue;
        // (The object of a direct call of its own call operator: the call
        // the solver translates by the closure's summary, D2.)
        if (k == 0 && Made.Op == EOp::Call && Callee &&
            Callee->getParent() == Closure && isLambdaCallOperator(Callee))
          continue;
        if (k == 0 && Into && Into != Closure) {
          Credits->ClosureUses[Closure].CapturedInto.push_back(Into);
          Credits->HoldClosures.insert(Into);
          continue;
        }
        Credits->ClosureUses[Closure].bLeaves = true;
      }
    }
}

bool CVerification::holdsWhole(const CInstruction &Made) {
  const CPlace &Bound = Solver.place(Made.Operands[0].Id);
  if (Bound.Root != ERoot::Local || !Bound.Path.empty())
    return false;
  auto Names = [&](const COperand &Operand) {
    if ((Operand.Kind != EOperand::Place && Operand.Kind != EOperand::Address &&
         Operand.Kind != EOperand::Object) ||
        Operand.Id >= IR.Places.size())
      return false;
    const CPlace &Each = Solver.place(Operand.Id);
    return Each.Root == ERoot::Local && Each.Path.empty() &&
           Each.anchorKey() == Bound.anchorKey() &&
           Each.Context == Bound.Context;
  };
  unsigned nStores = 0;
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Each : Block.Instructions) {
      if (Each.Op == EOp::Decl || Each.Op == EOp::Ends ||
          Each.Op == EOp::Unwound || Each.Op == EOp::EndLife)
        continue;
      if (Names(Each.Target)) {
        if (Each.Op == EOp::Load)
          ;
        else if (Each.Op == EOp::Store &&
                 static_cast<EStore>(Each.Kind) == EStore::Init)
          ++nStores;
        else
          return false;
      }
      for (const COperand &Operand : Each.Operands)
        if (Names(Operand) && (Operand.Kind != EOperand::Address ||
                               !captureBindingRead(Each, Operand)))
          return false;
    }
  return nStores == 1;
}

bool CVerification::captureBindingRead(const CInstruction &Made,
                                      const COperand &Operand) {
  if (!Solutions || Made.Op != EOp::Store ||
      static_cast<EStore>(Made.Kind) != EStore::Bind || Made.Operands.empty() ||
      &Made.Operands[0] != &Operand || Operand.Kind != EOperand::Address ||
      Made.Target.Kind != EOperand::Place)
    return false;
  const CPlace &Bound = Solver.place(Operand.Id);
  const auto *Variable = dyn_cast_or_null<VarDecl>(
      Bound.Root == ERoot::Local || Bound.Root == ERoot::Captured
          ? Bound.anchorDecl()
          : nullptr);
  const CPlace &Into = Solver.place(Made.Target.Id);
  const auto *Member =
      Bound.Path.empty() && !Into.Path.empty() &&
              Into.Path.back().Kind == EStep::Field
          ? dyn_cast_or_null<FieldDecl>(Into.Path.back().Declaration)
          : nullptr;
  const auto *Closure =
      Member ? dyn_cast<CXXRecordDecl>(Member->getParent()) : nullptr;
  if (!Variable || !Closure || !Closure->isLambda() ||
      !Member->getType()->isReferenceType())
    return false;
  llvm::DenseMap<const ValueDecl *, FieldDecl *> Fields;
  FieldDecl *ThisField = nullptr;
  Closure->getCaptureFields(Fields, ThisField);
  return Fields.lookup(Variable) == Member &&
         !Solutions->closureWrites(Closure, Variable);
}

const CXXRecordDecl *CVerification::closureFollows(const CInstruction &Made,
                                                   unsigned Place,
                                                   unsigned Depth,
                                                   bool &bInPlace) {
  bInPlace = false;
  if (Made.Op != EOp::Store || Made.Operands.empty() ||
      Made.Target.Kind != EOperand::Place)
    return nullptr;
  // A store into a pointer local after the closure that
  // captures it by reference captured it: what it points to (depth 0 of the
  // store) is what the local holds, seeded for the closure's root as what
  // the maker stores into it (CClosureSeeds::Holds) when the closure names
  // it; else judged here.
  if (StoreCapturedInto && StoreCapturedLocal) {
    if (Depth != 0 || !Credits)
      return nullptr;
    CClosureSeeds &Seeds = Credits->Seeds[StoreCapturedInto];
    std::optional<CPlace> In = inClosure(Solver.place(Place), StoreCapturedInto);
    if (!In) {
      Seeds.HoldsPartial.insert(StoreCapturedLocal);
      return nullptr;
    }
    Seeds.Makers.insert(IR.Owner);
    Seeds.HoldsPartial.insert(StoreCapturedLocal);
    CSeedTarget Seed;
    Seed.Kind = ETarget::Place;
    Seed.bMut = true;
    Seed.Place = std::move(*In);
    auto &Kept = Seeds.Holds[StoreCapturedLocal];
    if (llvm::none_of(Kept, [&](const CSeedTarget &Each) {
          return Each.Kind == Seed.Kind && Each.bMut == Seed.bMut &&
                 Each.Place.Root == Seed.Place.Root &&
                 Each.Place.anchorKey() == Seed.Place.anchorKey() &&
                 Each.Place.Context == Seed.Place.Context &&
                 Each.Place.Path == Seed.Place.Path &&
                 Each.Place.Type == Seed.Place.Type;
        }))
      Kept.push_back(std::move(Seed));
    return StoreCapturedInto;
  }
  const CPlace &Into = Solver.place(Made.Target.Id);
  const auto *Field =
      !Into.Path.empty() && Into.Path.back().Kind == EStep::Field
          ? dyn_cast_or_null<FieldDecl>(Into.Path.back().Declaration)
          : nullptr;
  const auto *Closure =
      Field ? dyn_cast<CXXRecordDecl>(Field->getParent()) : nullptr;
  if (!Closure || !Closure->isLambda())
    return nullptr;
  llvm::DenseMap<const ValueDecl *, FieldDecl *> Captures;
  FieldDecl *ThisCapture = nullptr;
  Closure->getCaptureFields(Captures, ThisCapture);
  // (The `this` capture: the object itself, the closure's own object by its
  // own name.)
  if (Field == ThisCapture) {
    if (Depth != 0 || !ownObjectItself(Solver.place(Place)))
      return nullptr;
  } else {
    const VarDecl *Variable = nullptr;
    for (const auto &[Captured, Member] : Captures)
      if (Member == Field)
        Variable = dyn_cast<VarDecl>(Captured);
    // (What captureSeed seeds: a by-copy pointer's value; of a by-reference
    // capture, of a reference what it designates, of a pointer what it
    // holds.)
    bool bByValue = false;
    if (!Field->getType()->isReferenceType() ||
        (Variable && Variable->isInitCapture())) {
      // (A by-copy pointer, or an init-capture by reference: what it is
      // bound to.)
      if ((!Field->getType()->isPointerType() &&
           !Field->getType()->isReferenceType()) ||
          Depth != 0)
        return nullptr;
      bByValue = true;
    } else if (!Variable ||
               static_cast<EStore>(Made.Kind) != EStore::Bind ||
               Depth != (Variable->getType()->isReferenceType() ? 0u
                         : Variable->getType()->isPointerType() ? 1u
                                                                : ~0u))
      return nullptr;
    // (Of a by-copy pointer (or what an init-capture by reference is bound
    // to) whose target the closure's root can't name (an enclosing
    // closure's capture, a parameter's pointee): the capture's own pointee
    // there, judged by its type in the body, at any closure depth (the
    // second audit's F1 variant); the root is verified with the phase rows
    // (CClosureSeeds::FollowsUnnamed).)
    // (Only of a holder: its members are named in the body by their own
    // steps; a collection, or a part of one, reached through a pointer the
    // root can't name is no member there, so it is judged here.)
    if (!inClosure(Solver.place(Place), Closure)) {
      bool bMemberOwn = false, bMemberByValue = false;
      if (!bByValue || !Credits ||
          entriesPlace(Place, bMemberOwn, bMemberByValue))
        return nullptr;
      Credits->Seeds[Closure].FollowsUnnamed.insert(Field);
    }
  }
  // (A closure called where it is made: its body is lowered in this root.)
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Each : Block.Instructions)
      if (Each.Op == EOp::MkClosure &&
          static_cast<EClosure>(Each.Kind) == EClosure::InPlace &&
          Each.Target.Kind == EOperand::Place) {
        const CPlace &Object = Solver.place(Each.Target.Id);
        if (Object.Root == Into.Root &&
            Object.anchorKey() == Into.anchorKey() &&
            Object.Context == Into.Context &&
            Object.Path.size() + 1 == Into.Path.size() &&
            std::equal(Object.Path.begin(), Object.Path.end(),
                       Into.Path.begin()))
          bInPlace = true;
      }
  return Closure;
}

/// Whether \p Op is a call or a construction (a removal's instruction).
static bool callOrConstruct(EOp Op) {
  switch (Op) {
  case EOp::Call:
  case EOp::Construct:
    return true;
  case EOp::EndLife:
  case EOp::Ends:
  case EOp::Field:
  case EOp::Base:
  case EOp::Element:
  case EOp::Deref:
  case EOp::Addr:
  case EOp::Load:
  case EOp::Store:
  case EOp::PtrAdd:
  case EOp::Compute:
  case EOp::Pointer:
  case EOp::Move:
  case EOp::MkClosure:
  case EOp::Ret:
  case EOp::Suspend:
  case EOp::Coret:
  case EOp::RampRet:
  case EOp::Throw:
  case EOp::InitDone:
  case EOp::Decl:
  case EOp::Unwound:
  case EOp::Param:
  case EOp::CatchParam:
  case EOp::FormFn:
  case EOp::Default:
  case EOp::Unknown:
  case EOp::Point:
    return false;
  }
  return false;
}

void CVerification::entriesCleared(const CInstruction &Made,
                                   const FieldDecl *Member, bool bOwn,
                                   QualType Whole, bool bLocal) {
  const llvm::ArrayRef<const FieldDecl *> Pointers =
      entryClearedPointers(Member);
  if (Pointers.empty())
    return silent(ESilent::ClearedNotARemoval, Made);
  // (Of the root's own local by value, `A.m_Items` of `CHolder A;`: its own
  // object.)
  if (bLocal)
    return silent(ESilent::OwnLocalCopy, Made);
  if (!hasRow(Rows, EAnnotation::ActorEntryCleared, ECell::Sink,
              ESite::Removal))
    return silent(ESilent::NoPhaseRows, Made);
  // In the constructor or destructor of its class (or one derived from it),
  // or a default member initializer's root, on its own object: none.
  if (const CXXRecordDecl *Makes = madeClass(); bOwn && Makes)
    if (const auto *Class = dyn_cast<CXXRecordDecl>(Member->getParent());
        Class && (Makes == Class->getCanonicalDecl() ||
                  (Makes->hasDefinition() &&
                   Makes->getDefinition()->isDerivedFrom(Class))))
      return silent(ESilent::MadeHere, Made);
  // An object ended or replaced as a whole that holds the pointers too.
  if (!Whole.isNull() && llvm::all_of(Pointers, [&](const FieldDecl *Pointer) {
        llvm::SmallVector<const FieldDecl *, 1> Held;
        heldFields(
            Whole, [&](const FieldDecl *Each) { return Each == Pointer; },
            Held);
        return !Held.empty();
      }))
    return silent(ESilent::ClearedNotARemoval, Made);
  // The removal is the call or construction (an argument's or a result's
  // instruction isn't, nor the end of a lifetime a destructor's call makes).
  if (!callOrConstruct(Made.Op))
    return silent(ESilent::ClearedNotARemoval, Made);
  if (!ClearedDone.insert({&Made, Member}).second)
    return silent(ESilent::ClearedNotARemoval, Made);
  const unsigned Block = CurrentBlock, Index = CurrentIndex;
  auto Restore = llvm::make_scope_exit([&] {
    CurrentBlock = Block;
    CurrentIndex = Index;
  });
  return verifyRemoval(Block, Index, Member, /*bThroughMoves=*/true);
}

/// Whether \p Place names one object: no step to any element or into an
/// unknown position (`Any`, an element of an index not known).
static bool freshKeyExact(const CPlace &Place) {
  return llvm::none_of(Place.Path, [](const CStep &Step) {
    return Step.Kind == EStep::Any ||
           (Step.Kind == EStep::Element && Step.Index < 0);
  });
}

bool CVerification::constantCapture(unsigned Place) {
  if (const auto It = ConstantCaptures.find(Place); It != ConstantCaptures.end())
    return It->second;
  bool &bConstant = ConstantCaptures[Place];
  const auto *Operator = dyn_cast_or_null<CXXMethodDecl>(IR.Owner);
  const CPlace &Captured = Solver.place(Place);
  if (IR.Kind != ERootKind::Lambda || !Operator ||
      !Operator->getParent()->isLambda() || Captured.Root != ERoot::This ||
      Captured.Path.size() != 1 || Captured.Path[0].Kind != EStep::Field)
    return bConstant = false;
  const auto *Field = dyn_cast_or_null<FieldDecl>(Captured.Path[0].Declaration);
  if (!Field || !Field->getType()->isPointerType() ||
      Field->getParent()->getCanonicalDecl() !=
          Operator->getParent()->getCanonicalDecl())
    return bConstant = false;
  llvm::DenseMap<const ValueDecl *, FieldDecl *> Captures;
  FieldDecl *ThisCapture = nullptr;
  Operator->getParent()->getCaptureFields(Captures, ThisCapture);
  // (The `this` capture can't be named: never written.)
  if (Field == ThisCapture)
    return bConstant = true;
  if (llvm::none_of(Captures, [&](const auto &Each) {
        return Each.second == Field;
      }))
    return bConstant = false;
  // (A by-copy capture, also of a call operator that is const: a non-const
  // closure object's member can be written through a cast. Every use of its
  // place a load of it, and no step to it made from a register.)
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Made : Block.Instructions) {
      if ((Made.Op == EOp::Field && Made.Declaration == Field) ||
          llvm::any_of(Made.Operands, [&](const COperand &Operand) {
            return (Operand.Kind == EOperand::Place ||
                    Operand.Kind == EOperand::Address ||
                    Operand.Kind == EOperand::Object) &&
                   Operand.Id == Place;
          }))
        return bConstant = false;
      if ((Made.Target.Kind == EOperand::Place ||
           Made.Target.Kind == EOperand::Address ||
           Made.Target.Kind == EOperand::Object) &&
          Made.Target.Id == Place &&
          !(Made.Op == EOp::Load && Made.Target.Kind == EOperand::Place))
        return bConstant = false;
      for (const CEnd &End : Made.Ends)
        if (End.Object.Id == Place && End.Object.Kind != EOperand::Register)
          return bConstant = false;
    }
  return bConstant = true;
}

void CVerification::freshKeyIndex() {
  if (bFreshKeys)
    return;
  bFreshKeys = false;
  // (D1c: through a constant capture's loads, as a member function's writes
  // of its own object are indexed.)
  const llvm::SaveAndRestore<bool> ThroughCaptures(bThroughConstantCaptures,
                                                   true);
  for (unsigned Block = 0; Block < IR.Blocks.size(); ++Block) {
    const CBlock &Each = IR.Blocks[Block];
    for (unsigned Index = 0; Index < Each.Instructions.size(); ++Index) {
      const CInstruction &Made = Each.Instructions[Index];
      auto Write = [&](const COperand &Operand, bool bReplaces) {
        llvm::SmallVector<unsigned, 2> Places;
        llvm::DenseSet<unsigned> Seen;
        formPlaces(Operand, Places, Seen);
        for (const unsigned Place : Places) {
          auto &Writes = KeyWritesOf[Place];
          if (Writes.empty() || Writes.back().Made != &Made)
            Writes.push_back(
                {Block, Index, &Made, bReplaces && Places.size() == 1});
        }
      };
      // An address used other than as a call's or a construction's operand
      // (stored, converted, returned, an arm of a conditional): its place
      // can be written where this index doesn't see it.
      // (Bound to a closure's capture by reference, the closure's root sees
      // its writes, the maker's don't: KeyCaptured.)
      const bool bCaptureBinding =
          Made.Op == EOp::Store && Made.Target.Kind == EOperand::Place &&
          isCaptureMember(Solver.place(Made.Target.Id));
      if (Made.Op != EOp::Call && Made.Op != EOp::Construct)
        for (const COperand &Operand : Made.Operands)
          if (Operand.Kind == EOperand::Address) {
            if (!bCaptureBinding) {
              KeyEscapes.insert(Operand.Id);
              if (auto &At = KeyEscapeAt[Operand.Id];
                  At.empty() || At.back().Made != &Made)
                At.push_back({Block, Index, &Made, false});
            }
            // (F5 (d), by writes: bound to a closure whose roots don't
            // write it (D1b, closureWrites): a read, as a call given it by
            // a reference to const is.)
            else if (captureBindingRead(Made, Operand))
              continue;
            // (Where the closure may change it from on: a write that
            // makes no fresh key.)
            else if (auto &Writes = KeyWritesOf[Operand.Id];
                     Writes.empty() || Writes.back().Made != &Made)
              Writes.push_back({Block, Index, &Made, false});
          }
      switch (Made.Op) {
      case EOp::Call:
      case EOp::Construct: {
        for (const CInstruction::CListFact &Fact : Made.ListEffects)
          if (Fact.bFreshKey)
            *bFreshKeys = true;
        Write(Made.Target, true);
        const auto *Called = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
        const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Called);
        const unsigned Shift = Made.Op == EOp::Call && Method &&
                                       Method->isImplicitObjectMemberFunction()
                                   ? 1
                                   : 0;
        // (A listed container's own function doesn't change a key it is
        // given, a forwarding reference included: the lists' trust.)
        const bool bListed = llvm::any_of(
            Made.ListEffects, [](const CInstruction::CListFact &Fact) {
              return Fact.Operand == 0 &&
                     Fact.Receiver == EListReceiver::Collection &&
                     !Fact.bWrittenUnlisted;
            });
        for (unsigned k = 0; k < Made.Operands.size(); ++k) {
          bool bChanges = false;
          if (bListed && k >= Shift)
            bChanges = false;
          else if (k < Shift)
            bChanges = !Method->isConst();
          else if (!Called || k - Shift >= Called->getNumParams())
            bChanges = true;
          else {
            const QualType Type = Called->getParamDecl(k - Shift)->getType();
            bChanges = (Type->isReferenceType() || Type->isPointerType()) &&
                       !Type->getPointeeType().isConstQualified();
          }
          if (k < 32 && (((Made.RvalueBound | Made.Replaced) >> k) & 1))
            bChanges = true;
          // (The object of a copy or move assignment is replaced.)
          if (bChanges)
            Write(Made.Operands[k],
                  k < Shift && (Method->isCopyAssignmentOperator() ||
                                Method->isMoveAssignmentOperator()));
        }
        break;
      }
      case EOp::Store:
      case EOp::EndLife:
        Write(Made.Target, true);
        break;
      case EOp::Ends:
        for (const CEnd &End : Made.Ends)
          Write(End.Object, true);
        break;
      // (No write of what they designate; an `unknown`'s operands are taken,
      // which no key's place the credit accepts is.)
      case EOp::Field:
      case EOp::Base:
      case EOp::Element:
      case EOp::Deref:
      case EOp::Addr:
      case EOp::Load:
      case EOp::Pointer:
      case EOp::PtrAdd:
      case EOp::Compute:
      case EOp::Move:
      case EOp::MkClosure:
      case EOp::Suspend:
      case EOp::Ret:
      case EOp::Coret:
      case EOp::RampRet:
      case EOp::Throw:
      case EOp::InitDone:
      case EOp::Decl:
      case EOp::Unwound:
      case EOp::Param:
      case EOp::CatchParam:
      case EOp::FormFn:
      case EOp::Default:
      case EOp::Point:
      case EOp::Unknown:
        break;
      }
    }
  }
}

bool CVerification::entriesFreshKey(const COperand &Key, unsigned Collection,
                                    CState &S) {
  freshKeyIndex();
  if (!*bFreshKeys && IR.Kind != ERootKind::Lambda)
    return false;
  llvm::SmallVector<unsigned, 2> Keys;
  // A key by value: the place it is loaded from.
  if (const CInstruction *Def = definition(Key);
      Def && Def->Op == EOp::Load && Def->Target.Kind == EOperand::Place)
    Keys.push_back(Def->Target.Id);
  else {
    const CValue Value = Solver.valueOf(S, Key);
    for (const CTarget &Target : Value.Targets) {
      if (Target.kind() != ETarget::Place)
        return false;
      Keys.push_back(Target.id());
    }
  }
  if (Keys.empty())
    return false;
  for (const unsigned Place : Keys) {
    int Of = static_cast<int>(Collection);
    if (!freshKeyOrigin(Place, {CurrentBlock, CurrentIndex}, Of, 0))
      return false;
  }
  return true;
}

bool CVerification::freshKeyOrigin(unsigned Place,
                                   std::pair<unsigned, unsigned> At,
                                   int &Collection, unsigned Depth) {
  if (Depth > 8)
    return false;
  // (The places of the key's copies down to this one: the entry is added
  // with any of them, freshKeyAdded.)
  KeyChain.push_back(Place);
  auto Pop = llvm::make_scope_exit([&] { KeyChain.pop_back(); });
  const CPlace &Key = Solver.place(Place);
  // A by-copy capture of the closure whose root this is, or the root's own
  // local or temporary.
  const FieldDecl *Capture = nullptr;
  if (IR.Kind == ERootKind::Lambda && Key.Root == ERoot::This &&
      Key.Path.size() == 1 && Key.Path[0].Kind == EStep::Field)
    if (const auto *Field = dyn_cast_or_null<FieldDecl>(Key.Path[0].Declaration);
        Field && Field->getParent()->isLambda() &&
        !Field->getType()->isReferenceType())
      Capture = Field;
  // (A capture by reference: what the maker's variable is.)
  if (const auto *Operator = dyn_cast_or_null<CXXMethodDecl>(IR.Owner);
      IR.Kind == ERootKind::Lambda && Key.Root == ERoot::Captured &&
      Key.Path.empty() && Operator && Operator->getParent()->isLambda()) {
    llvm::DenseMap<const ValueDecl *, FieldDecl *> Captures;
    FieldDecl *ThisCapture = nullptr;
    Operator->getParent()->getCaptureFields(Captures, ThisCapture);
    Capture = Captures.lookup(
        dyn_cast_or_null<ValueDecl>(Key.anchorDecl()));
    if (!Capture)
      return false;
  }
  // (Or a member of one, at any depth: `Box.m_Key` of a local struct; a
  // write of the struct is one of the member's.)
  if (!Capture &&
      !((Key.Root == ERoot::Local || Key.Root == ERoot::Temporary) &&
        llvm::all_of(Key.Path, [](const CStep &Step) {
          return Step.Kind == EStep::Field;
        })))
    return false;
  // Every write of it visible here: its address given only to calls and
  // constructions (a changeable position is a write), not kept, converted or
  // bound to a local reference, nor captured by reference.
  freshKeyIndex();
  reachingIndex();
  // (A closure's capture of it is a write of KeyWritesOf, a lambda's body
  // inlined here writes it here: not UntrackedPlaces.)
  llvm::SmallVector<CReachingStore, 4> All;
  if (!keyWrites(Place, All, false))
    return false;
  llvm::SmallVector<const CInstruction *, 4> Writes;
  reachingIn(All, At, Writes);
  if (Writes.empty())
    return false;
  for (const CInstruction *Write : Writes) {
    if (Write == ReachingAll)
      return false;
    if (Write == ReachingEntry) {
      // What the capture was made with, in the maker: a key fresh for a
      // member of the maker's own object, removed here from that member of
      // the object the closure's `this` capture points to.
      if (!Capture || !Credits)
        return false;
      const auto It = Credits->FreshKeyOf.find(Capture);
      if (It == Credits->FreshKeyOf.end() || !It->second)
        return false;
      // (Copied unchanged into a capture of a closure this one makes: fresh
      // for the same member, which the copy's capture records.)
      if (Collection < 0) {
        if (!bFreshEntryWithoutCollection ||
            (FreshEntryMember && FreshEntryMember != It->second))
          return false;
        FreshEntryMember = It->second;
        continue;
      }
      if (freshKeyOwnMember(static_cast<unsigned>(Collection)) != It->second)
        return false;
      continue;
    }
    const CReachingStore *Found = nullptr;
    for (const CReachingStore &Each : All)
      if (Each.Made == Write) {
        Found = &Each;
        break;
      }
    if (!Found || !freshKeyWrite(*Found, Place, Collection, Depth))
      return false;
  }
  return true;
}

bool CVerification::freshKeyWrite(const CReachingStore &Write, unsigned Place,
                                  int &Collection, unsigned Depth) {
  const CInstruction &Made = *Write.Made;
  auto Single = [&](const COperand &Operand) -> int {
    llvm::SmallVector<unsigned, 2> Places;
    llvm::DenseSet<unsigned> Seen;
    formPlaces(Operand, Places, Seen);
    return Places.size() == 1 ? static_cast<int>(Places.front()) : -1;
  };
  // A call of FreshKeyFunctions given the collection, whose result it is.
  auto FreshCall = [&](const CInstruction &Call) {
    for (const CInstruction::CListFact &Fact : Call.ListEffects) {
      if (!Fact.bFreshKey || Fact.Operand >= Call.Operands.size())
        continue;
      // (The solver's place where the replay met the call, else its form.)
      const auto Met = FreshCollections.find(&Call);
      const int Of = Met != FreshCollections.end()
                         ? Met->second
                         : Single(Call.Operands[Fact.Operand]);
      // The entry added with it, to the same collection (none: the text of
      // the removal says so).
      if (!freshKeyAdded(Place, Call, Call.Operands[Fact.Operand], Of)) {
        bFreshNotAdded = true;
        return false;
      }
      // (No one place: by the form alone, below.)
      if (Of < 0)
        return FreshRemovalOperand &&
               sameForm(Call.Operands[Fact.Operand], *FreshRemovalOperand, 0);
      // (A function of a base of the collection, `f_Remove` of a TCSet, is
      // called on its base: the same collection.)
      const bool bSamePlace =
          Collection < 0 || withoutBases(static_cast<unsigned>(Collection)) ==
                                withoutBases(static_cast<unsigned>(Of));
      if (Collection < 0)
        Collection = Of;
      // (One place by the solver's name of what a pointer points to: the same
      // object only when the pointer isn't written between the call and the
      // removal, derefsUnchanged.)
      if (bSamePlace && freshKeyExact(Solver.place(static_cast<unsigned>(Of))) &&
          derefsUnchanged(static_cast<unsigned>(Of), positionOf(Call),
                          {CurrentBlock, CurrentIndex}))
        return true;
      // Places written alike (sameForm: the same steps from the same places,
      // loaded unchanged), the solver's places aside; never what a call
      // gives or an offset into what a pointer points to (no one place).
      return FreshRemovalOperand &&
             sameForm(Call.Operands[Fact.Operand], *FreshRemovalOperand, 0);
    }
    return false;
  };
  switch (Made.Op) {
  case EOp::Call:
  case EOp::Construct: {
    // (Assigned one, `Box.m_Key = fg_RandomID(...)`: what the copy or
    // move assignment is given.)
    if (const auto *Assign = dyn_cast_or_null<CXXMethodDecl>(Made.Declaration);
        Made.Op == EOp::Call && Assign &&
        (Assign->isCopyAssignmentOperator() ||
         Assign->isMoveAssignmentOperator()) &&
        Made.Operands.size() == 2 && Single(Made.Operands[0]) ==
                                         static_cast<int>(Place)) {
      const int From = Single(Made.Operands[1]);
      return From >= 0 && freshKeyOrigin(static_cast<unsigned>(From),
                                         {Write.Block, Write.Index},
                                         Collection, Depth + 1);
    }
    if (Single(Made.Target) != static_cast<int>(Place))
      return false;
    if (FreshCall(Made))
      return true;
    // A copy or a move of such a key.
    const auto *Constructor =
        dyn_cast_or_null<CXXConstructorDecl>(Made.Declaration);
    if (Made.Op != EOp::Construct || !Constructor ||
        !Constructor->isCopyOrMoveConstructor() || Made.Operands.empty())
      return false;
    const int From = Single(Made.Operands[0]);
    return From >= 0 && freshKeyOrigin(static_cast<unsigned>(From),
                                       {Write.Block, Write.Index}, Collection,
                                       Depth + 1);
  }
  case EOp::Store: {
    if (Single(Made.Target) != static_cast<int>(Place) || Made.Operands.empty())
      return false;
    const CInstruction *Def = definition(Made.Operands[0]);
    if (!Def)
      return false;
    if (Def->Op == EOp::Call)
      return FreshCall(*Def);
    if (Def->Op == EOp::Load && Def->Target.Kind == EOperand::Place)
      return freshKeyOrigin(Def->Target.Id, {Write.Block, Write.Index},
                            Collection, Depth + 1);
    return false;
  }
  // The rest writes no key (freshKeyIndex's writes are calls, constructions
  // and stores).
  case EOp::Field:
  case EOp::Base:
  case EOp::Element:
  case EOp::Deref:
  case EOp::Addr:
  case EOp::Load:
  case EOp::Pointer:
  case EOp::PtrAdd:
  case EOp::Compute:
  case EOp::Move:
  case EOp::MkClosure:
  case EOp::Suspend:
  case EOp::Ret:
  case EOp::Coret:
  case EOp::RampRet:
  case EOp::Throw:
  case EOp::InitDone:
  case EOp::Decl:
  case EOp::Ends:
  case EOp::Unwound:
  case EOp::EndLife:
  case EOp::Param:
  case EOp::CatchParam:
  case EOp::FormFn:
  case EOp::Default:
  case EOp::Point:
  case EOp::Unknown:
    return false;
  }
  return false;
}

bool CVerification::keyWrites(unsigned Place,
                              llvm::SmallVectorImpl<CReachingStore> &Out,
                              bool bThisSeen) {
  freshKeyIndex();
  // (D1c: the writes by form through a constant capture's loads, as the
  // index has them.)
  const llvm::SaveAndRestore<bool> ThroughCaptures(bThroughConstantCaptures,
                                                   true);
  for (int At = static_cast<int>(Place); At >= 0; At = Solver.parentOf(At)) {
    const unsigned Each = static_cast<unsigned>(At);
    const bool bOwnObject = Solver.place(Each).Root == ERoot::This &&
                            Solver.place(Each).Path.empty();
    // (A pointer member whose address the unit takes: what may write it
    // through that address is modelled below, aliasWrites, also of an
    // address the root itself keeps, `mp_Helper{&mp_pCur}` in a
    // constructor.)
    const CPlace &Written = Solver.place(Each);
    const auto *Aliased =
        !Written.Path.empty() && Written.Path.back().Kind == EStep::Field
            ? dyn_cast_or_null<FieldDecl>(Written.Path.back().Declaration)
            : nullptr;
    // (Asked only where it decides: the unit's scan is costly.)
    if (!(bThisSeen && bOwnObject) &&
        (KeyEscapes.contains(Each) || BoundPlaces.contains(Each)) &&
        !(Aliased && Aliased->getType()->isPointerType() &&
          memberAddressTaken(Aliased)))
      return false;
    if (const auto It = KeyWritesOf.find(Each); It != KeyWritesOf.end())
      for (const CReachingStore &Write : It->second)
        if (llvm::none_of(Out, [&](const CReachingStore &Other) {
              return Other.Made == Write.Made;
            }))
          Out.push_back(Write);
    // (A pointer member whose address the unit keeps or gives: what may
    // write it through that address.)
    if (const CPlace &Named = Solver.place(Each);
        !Named.Path.empty() && Named.Path.back().Kind == EStep::Field)
      if (const auto *Field =
              dyn_cast_or_null<FieldDecl>(Named.Path.back().Declaration);
          Field && Field->getType()->isPointerType()) {
        // (The root's own writes first: the unit's scan only when there
        // are any.)
        if (const auto &Writes = aliasWrites(Field);
            !Writes.empty() && memberAddressTaken(Field))
          for (const CReachingStore &Write : Writes)
            if (llvm::none_of(Out, [&](const CReachingStore &Other) {
                  return Other.Made == Write.Made;
                }))
              Out.push_back(Write);
        for (const CReachingStore &Write : objectWrites(Field))
          if (llvm::none_of(Out, [&](const CReachingStore &Other) {
                return Other.Made == Write.Made;
              }))
            Out.push_back(Write);
      }
  }
  llvm::sort(Out, [](const CReachingStore &Left, const CReachingStore &Right) {
    return std::make_pair(Left.Block, Left.Index) <
           std::make_pair(Right.Block, Right.Index);
  });
  return true;
}

/// The type operand \p k of \p Made is given through: its object's pointer
/// (below \p Shift), its parameter's, or past the parameters (a C variadic
/// argument) the type it is given as.
static QualType operandThrough(const CInstruction &Made,
                               const FunctionDecl *Called, unsigned Shift,
                               unsigned k) {
  if (k < Shift)
    return cast<CXXMethodDecl>(Called)->getThisType();
  if (Called && k - Shift < Called->getNumParams())
    return Called->getParamDecl(k - Shift)->getType();
  if (const auto *Given = dyn_cast_or_null<Expr>(
          k < Made.OperandSources.size() ? Made.OperandSources[k] : nullptr))
    return Given->getType();
  return {};
}

const llvm::SmallVector<CVerification::CReachingStore, 2> &
CVerification::aliasWrites(const FieldDecl *Field) {
  if (const auto It = AliasWritesOf.find(Field); It != AliasWritesOf.end())
    return It->second;
  llvm::SmallVector<CReachingStore, 2> Writes;
  const QualType Slot = Field->getType().getCanonicalType().getUnqualifiedType();
  for (unsigned Block = 0; Block < IR.Blocks.size(); ++Block)
    for (unsigned Index = 0; Index < IR.Blocks[Block].Instructions.size();
         ++Index) {
      const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
      bool bMay = false;
      switch (Made.Op) {
      case EOp::Store: {
        // (Of its type, or of what can't be told.)
        if (!Made.Type.isNull() &&
            Made.Type.getCanonicalType().getUnqualifiedType() != Slot &&
            !Made.Type->isRecordType())
          break;
        llvm::SmallVector<unsigned, 2> Places;
        llvm::DenseSet<unsigned> Seen;
        formPlaces(Made.Target, Places, Seen);
        bMay = Places.empty() ||
               llvm::any_of(Places, [&](unsigned Place) {
                 return llvm::any_of(Solver.place(Place).Path,
                                     [](const CStep &Step) {
                                       return Step.Kind == EStep::Deref ||
                                              Step.Kind == EStep::Any;
                                     });
               });
        break;
      }
      case EOp::Call:
      case EOp::Construct: {
        if (llvm::any_of(Made.ListEffects,
                         [](const CInstruction::CListFact &Fact) {
                           return Fact.Operand == 0 &&
                                  Fact.Receiver == EListReceiver::Collection &&
                                  !Fact.bWrittenUnlisted;
                         }))
          break;
        const auto *Called = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
        const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Called);
        const unsigned Shift = Made.Op == EOp::Call && Method &&
                                       Method->isImplicitObjectMemberFunction()
                                   ? 1
                                   : 0;
        for (unsigned k = 0; k < Made.Operands.size() && !bMay; ++k) {
          if (k < Shift && Method->isConst())
            continue;
          bMay = mayHoldAddressOf(operandThrough(Made, Called, Shift, k), Slot);
        }
        break;
      }
      case EOp::Unknown:
        bMay = true;
        break;
      case EOp::Default:
      case EOp::EndLife:
      case EOp::Ends:
      case EOp::Field:
      case EOp::Base:
      case EOp::Element:
      case EOp::Deref:
      case EOp::Addr:
      case EOp::Load:
      case EOp::Pointer:
      case EOp::PtrAdd:
      case EOp::Compute:
      case EOp::Move:
      case EOp::MkClosure:
      case EOp::Suspend:
      case EOp::Ret:
      case EOp::Coret:
      case EOp::RampRet:
      case EOp::Throw:
      case EOp::InitDone:
      case EOp::Decl:
      case EOp::Unwound:
      case EOp::Param:
      case EOp::CatchParam:
      case EOp::FormFn:
      case EOp::Point:
        break;
      }
      if (bMay)
        Writes.push_back({Block, Index, &Made, false});
    }
  return AliasWritesOf[Field] = std::move(Writes);
}

const llvm::SmallVector<CVerification::CReachingStore, 2> &
CVerification::objectWrites(const FieldDecl *Field) {
  if (const auto It = ObjectWritesOf.find(Field); It != ObjectWritesOf.end())
    return It->second;
  llvm::SmallVector<CReachingStore, 2> Writes;
  const auto *Class = dyn_cast<CXXRecordDecl>(Field->getParent());
  const QualType Object =
      Class ? Context.getCanonicalTagType(Class) : QualType();
  // (The registers the IR steps to the member: `p->mp_pCur` of a `p` that
  // can't be told is a store into the member, by the IR's step.)
  llvm::DenseSet<unsigned> FieldRegisters;
  for (const CBlock &Each : IR.Blocks)
    for (const CInstruction &Made : Each.Instructions)
      if (Made.Op == EOp::Field && Made.Declaration == Field && Made.Result)
        FieldRegisters.insert(Made.Result);
  for (unsigned Block = 0; Block < IR.Blocks.size(); ++Block)
    for (unsigned Index = 0; Index < IR.Blocks[Block].Instructions.size();
         ++Index) {
      const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
      bool bMay = false;
      switch (Made.Op) {
      case EOp::Store: {
        if (Made.Target.Kind == EOperand::Register &&
            FieldRegisters.contains(Made.Target.Id)) {
          bMay = true;
          break;
        }
        llvm::SmallVector<unsigned, 2> Places;
        llvm::DenseSet<unsigned> Seen;
        formPlaces(Made.Target, Places, Seen);
        // (The member of an object reached through a pointer or somewhere:
        // it may be the root's own. The member of an object the IR names
        // exactly is its own place's write, KeyWritesOf.)
        bMay = llvm::any_of(Places, [&](unsigned Place) {
          const CPlace &Into = Solver.place(Place);
          return !Into.Path.empty() &&
                 Into.Path.back().Kind == EStep::Field &&
                 Into.Path.back().Declaration == Field &&
                 llvm::any_of(Into.Path, [](const CStep &Step) {
                   return Step.Kind == EStep::Deref || Step.Kind == EStep::Any;
                 });
        });
        break;
      }
      case EOp::Call:
      case EOp::Construct: {
        if (llvm::any_of(Made.ListEffects,
                         [](const CInstruction::CListFact &Fact) {
                           return Fact.Operand == 0 &&
                                  Fact.Receiver == EListReceiver::Collection &&
                                  !Fact.bWrittenUnlisted;
                         }))
          break;
        const auto *Called = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
        const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Called);
        const bool bKnown =
            Called && Called->isDefined() &&
            !(Method && Method->isVirtual() && !Method->hasAttr<FinalAttr>() &&
              !Method->getParent()->hasAttr<FinalAttr>());
        if (bKnown) {
          bMay = writesField(Called, Field);
          break;
        }
        const unsigned Shift = Made.Op == EOp::Call && Method &&
                                       Method->isImplicitObjectMemberFunction()
                                   ? 1
                                   : 0;
        for (unsigned k = 0; k < Made.Operands.size() && !bMay; ++k) {
          if (k < Shift && Method->isConst())
            continue;
          bMay = mayHoldAddressOf(operandThrough(Made, Called, Shift, k), Object);
        }
        break;
      }
      case EOp::Unknown:
        bMay = true;
        break;
      // (A destructor run at an object's end, a scope's end among them, whose
      // body is seen and writes the member: a call with a body; the ninth
      // review's D4.)
      case EOp::Ends:
        for (const CEnd &End : Made.Ends)
          if (const auto *Destructor =
                  dyn_cast_or_null<FunctionDecl>(End.Destructor);
              Destructor && Destructor->isDefined() &&
              writesField(Destructor, Field))
            bMay = true;
        break;
      case EOp::Default:
      case EOp::EndLife:
      case EOp::Field:
      case EOp::Base:
      case EOp::Element:
      case EOp::Deref:
      case EOp::Addr:
      case EOp::Load:
      case EOp::Pointer:
      case EOp::PtrAdd:
      case EOp::Compute:
      case EOp::Move:
      case EOp::MkClosure:
      case EOp::Suspend:
      case EOp::Ret:
      case EOp::Coret:
      case EOp::RampRet:
      case EOp::Throw:
      case EOp::InitDone:
      case EOp::Decl:
      case EOp::Unwound:
      case EOp::Param:
      case EOp::CatchParam:
      case EOp::FormFn:
      case EOp::Point:
        break;
      }
      if (bMay)
        Writes.push_back({Block, Index, &Made, false});
    }
  return ObjectWritesOf[Field] = std::move(Writes);
}

bool CVerification::sameWrites(unsigned Place,
                               std::pair<unsigned, unsigned> First,
                               std::pair<unsigned, unsigned> Second,
                               bool bAcrossSuspensions) {
  reachingIndex();
  llvm::SmallVector<CReachingStore, 4> All;
  if (!keyWrites(Place, All, true))
    return false;
  // (Of the own-actor member: only the writes the solver sees: a store, a
  // call whose body it sees writing the member (writesField), a closure run
  // whose body writes it; not what runs while the coroutine is suspended,
  // nor what a call of code whose body isn't seen is only assumed to write.)
  if (bAcrossSuspensions) {
    const CPlace &Named = Solver.place(Place);
    const auto *Field =
        !Named.Path.empty() && Named.Path.back().Kind == EStep::Field
            ? dyn_cast_or_null<FieldDecl>(Named.Path.back().Declaration)
            : nullptr;
    llvm::erase_if(All, [&](const CReachingStore &Each) {
      if (!Each.Made)
        return false;
      if (Each.Made->bSuspending)
        return true;
      switch (Each.Made->Op) {
      case EOp::Call:
      case EOp::Construct: {
        // (A function the lists say swaps or exchanges what it is given,
        // given the member: a replacement of it, a write whatever its body;
        // the ninth review's D5.)
        for (unsigned k = 0; k < Each.Made->Operands.size() && k < 32; ++k)
          if ((Each.Made->Replaced >> k) & 1) {
            llvm::SmallVector<unsigned, 2> Places;
            llvm::DenseSet<unsigned> Seen;
            formPlaces(Each.Made->Operands[k], Places, Seen);
            if (llvm::is_contained(Places, Place))
              return false;
          }
        const auto *Called =
            dyn_cast_or_null<FunctionDecl>(Each.Made->Declaration);
        const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Called);
        // (An owner's own function that isn't const, called on it (an
        // assignment, a reset): the owner facts say it replaces what it
        // owns, a write whatever its body, which the check never walks.)
        if (Method && Method->isImplicitObjectMemberFunction() &&
            !Method->isConst() && !Each.Made->Operands.empty() &&
            ownerKindOf(Context.getCanonicalTagType(Method->getParent()),
                        Context) != EOwnerKind::None) {
          llvm::SmallVector<unsigned, 2> Places;
          llvm::DenseSet<unsigned> Seen;
          formPlaces(Each.Made->Operands[0], Places, Seen);
          if (llvm::is_contained(Places, Place))
            return false;
        }
        const bool bSeen =
            Called && Called->isDefined() &&
            !(Method && Method->isVirtual() && !Method->hasAttr<FinalAttr>() &&
              !Method->getParent()->hasAttr<FinalAttr>());
        return !bSeen || !Field || !writesField(Called, Field);
      }
      case EOp::Unknown:
        return true;
      default:
        return false;
      }
    });
    // (A closure made here, its capture bound to the object or to a pointer
    // to it, is no write of the member itself: the closure reads the member
    // when it runs, any time from its making on, so it stands for the writes
    // of the member on a way from its making (the maker re-pointing it after
    // the removing closure was made), and is a write where its own body
    // writes the member (writesField of each call operator the unit has; one
    // not instantiated here can't be told: a write).
    // `[this, SubscriptionID]` of a pimpl's `g_ActorSubscription` cleanup,
    // which removes from what the unique owner owns, made last.)
    auto Binding = [&](const CReachingStore &Each) -> const CXXRecordDecl * {
      if (!Each.Made || Each.Made->Op != EOp::Store ||
          Each.Made->Target.Kind != EOperand::Place ||
          !isCaptureMember(Solver.place(Each.Made->Target.Id)))
        return nullptr;
      const CPlace &Into = Solver.place(Each.Made->Target.Id);
      const auto *Capture =
          !Into.Path.empty() && Into.Path.back().Kind == EStep::Field
              ? dyn_cast_or_null<FieldDecl>(Into.Path.back().Declaration)
              : nullptr;
      const auto *Closure =
          Capture ? dyn_cast<CXXRecordDecl>(Capture->getParent()) : nullptr;
      return Closure && Closure->isLambda() ? Closure : nullptr;
    };
    auto BodyWrites = [&](const CXXRecordDecl *Closure) {
      const CXXMethodDecl *Operator = Closure->getLambdaCallOperator();
      if (!Operator || !Field)
        return true;
      llvm::SmallVector<const FunctionDecl *, 2> Bodies;
      if (const FunctionTemplateDecl *Template =
              Operator->getDescribedFunctionTemplate())
        for (const FunctionDecl *Specialization :
             snapshotOf(Template->specializations()))
          Bodies.push_back(Specialization);
      else
        Bodies.push_back(Operator);
      return Bodies.empty() ||
             llvm::any_of(Bodies, [&](const FunctionDecl *Body) {
               return !Body->isDefined() || writesField(Body, Field);
             });
    };
    // (Whether \p Later is on a way from \p Made.)
    auto After = [&](const CReachingStore &Made, const CReachingStore &Later) {
      if (Later.Block == Made.Block && Later.Index > Made.Index)
        return true;
      llvm::BitVector Seen(IR.Blocks.size());
      llvm::SmallVector<unsigned, 16> Work;
      for (const CEdge &Edge : IR.Blocks[Made.Block].Successors)
        if (Edge.Block < IR.Blocks.size() && !Seen.test(Edge.Block)) {
          Seen.set(Edge.Block);
          Work.push_back(Edge.Block);
        }
      while (!Work.empty())
        for (const CEdge &Edge : IR.Blocks[Work.pop_back_val()].Successors)
          if (Edge.Block < IR.Blocks.size() && !Seen.test(Edge.Block)) {
            Seen.set(Edge.Block);
            Work.push_back(Edge.Block);
          }
      return Seen.test(Later.Block);
    };
    llvm::SmallVector<CReachingStore, 4> Kept;
    for (const CReachingStore &Each : All) {
      const CXXRecordDecl *Closure = Binding(Each);
      if (!Closure || BodyWrites(Closure) ||
          llvm::any_of(All, [&](const CReachingStore &Other) {
            return !Binding(Other) && After(Each, Other);
          }))
        Kept.push_back(Each);
    }
    All = std::move(Kept);
  }
  llvm::SmallVector<const CInstruction *, 4> AtFirst, AtSecond;
  reachingIn(All, First, AtFirst);
  reachingIn(All, Second, AtSecond);
  if (llvm::is_contained(AtFirst, ReachingAll) ||
      llvm::is_contained(AtSecond, ReachingAll) ||
      AtFirst.size() != AtSecond.size())
    return false;
  if (!llvm::all_of(AtSecond, [&](const CInstruction *Each) {
        return llvm::is_contained(AtFirst, Each);
      }))
    return false;
  // (Nor one on a way from the first to the second: in a loop the same
  // writes reach both when one between them reaches both around the back
  // edge.)
  return !writtenBetween(All, First, Second);
}

bool CVerification::writtenBetween(llvm::ArrayRef<CReachingStore> Stores,
                                   std::pair<unsigned, unsigned> First,
                                   std::pair<unsigned, unsigned> Second) {
  reachingIndex();
  const unsigned Count = IR.Blocks.size();
  if (Stores.empty() || First.first >= Count || Second.first >= Count)
    return false;
  // The ways from the first to the second that don't pass the first again
  // (which makes it anew: a key, the object a pointer is loaded as).
  // Entered: the blocks such a way enters by an edge (the first's own block
  // entered again runs only up to the first). Leads: the blocks whose end
  // leads to the second by such a way (the first's block: from its end only).
  llvm::BitVector Entered(Count), Leads(Count);
  llvm::SmallVector<unsigned, 16> Work;
  auto Push = [&](llvm::BitVector &Set, unsigned Block) {
    if (Block < Count && !Set.test(Block)) {
      Set.set(Block);
      if (Block != First.first)
        Work.push_back(Block);
    }
  };
  for (const CEdge &Edge : IR.Blocks[First.first].Successors)
    Push(Entered, Edge.Block);
  while (!Work.empty())
    for (const CEdge &Edge : IR.Blocks[Work.pop_back_val()].Successors)
      Push(Entered, Edge.Block);
  // (Entered from its top, the second's block runs the first before it when
  // both are in it, the first earlier.)
  if (!(Second.first == First.first && First.second < Second.second))
    for (const auto &[Predecessor, bExceptional] :
         ReachingPredecessors[Second.first])
      Push(Leads, Predecessor);
  while (!Work.empty())
    for (const auto &[Predecessor, bExceptional] :
         ReachingPredecessors[Work.pop_back_val()])
      Push(Leads, Predecessor);
  return llvm::any_of(Stores, [&](const CReachingStore &Each) {
    const unsigned Block = Each.Block, Index = Each.Index;
    if (Block == First.first) {
      // After the first in its block, on to the second (in the block, or
      // from its end); or in the block entered again, before the first and
      // before the second that comes earlier in it.
      if (Index > First.second)
        return (Block == Second.first && Second.second > First.second &&
                Index < Second.second) ||
               Leads.test(Block);
      return Entered.test(Block) && Block == Second.first &&
             Second.second < First.second && Index < Second.second;
    }
    return Entered.test(Block) &&
           ((Block == Second.first && Index < Second.second) ||
            Leads.test(Block));
  });
}

bool CVerification::derefsUnchanged(unsigned Place,
                                    std::pair<unsigned, unsigned> First,
                                    std::pair<unsigned, unsigned> Second) {
  for (int At = static_cast<int>(Place); At >= 0; At = Solver.parentOf(At)) {
    const CPlace &Each = Solver.place(static_cast<unsigned>(At));
    if (Each.Path.empty() || Each.Path.back().Kind != EStep::Deref)
      continue;
    const int Pointer = Solver.parentOf(static_cast<unsigned>(At));
    if (Pointer < 0)
      return false;
    // (A member that, read on the own object, is the own actor (`m_pThis`
    // of a delegated implementation, DMibOwnActor): the same object across
    // suspensions, whatever runs while the coroutine is suspended (other
    // code the solver can't see); every write the solver sees, in the
    // root, by a callee or by a closure it runs, ends it as of any pointer
    // member. The coordinator's decision B6 + C6, as made precise after the
    // eighth review's R1.)
    // (And the own object's unique owner of its pimpl, read on the own
    // object: the same object across suspensions alike, R5 (6) "design 1".)
    if (!sameWrites(static_cast<unsigned>(Pointer), First, Second,
                    ownActorMemberRead(static_cast<unsigned>(Pointer)) ||
                        ownUniqueOwnerRead(static_cast<unsigned>(Pointer))))
      return false;
  }
  return true;
}

bool CVerification::heldOwnObject(const VarDecl *Variable) const {
  const CClosureSeeds *Seeds = Solver.seeds();
  if (!Seeds || !Seeds->holdsReplaces(Variable))
    return false;
  const auto It = Seeds->Holds.find(Variable);
  if (It == Seeds->Holds.end() || It->second.empty())
    return false;
  bool bAny = false;
  for (const CSeedTarget &Target : It->second) {
    // (Null: no object; a function or what can't be told: not proven.)
    if (Target.Kind == ETarget::Null)
      continue;
    if (Target.Kind != ETarget::Place)
      return false;
    const CPlace &Place = Target.Place;
    size_t First = 0;
    bool bThisItself = false;
    const CXXRecordDecl *Class = nullptr;
    if (!entriesOwnRoot(Place, First, bThisItself, Class) || !bThisItself)
      return false;
    // The own object itself (past base steps), or the own actor a member
    // read on it points to.
    size_t i = First;
    while (i < Place.Path.size() && Place.Path[i].Kind == EStep::Base)
      ++i;
    if (i == Place.Path.size()) {
      bAny = true;
      continue;
    }
    const auto *Member = i + 2 == Place.Path.size() &&
                                 Place.Path[i].Kind == EStep::Field &&
                                 Place.Path[i + 1].Kind == EStep::Deref
                             ? dyn_cast_or_null<FieldDecl>(
                                   Place.Path[i].Declaration)
                             : nullptr;
    if (!Member)
      return false;
    switch (ownActorDeclaration(Member)) {
    case EOwnActorDeclaration::Member:
    case EOwnActorDeclaration::NamedMember:
      bAny = true;
      continue;
    case EOwnActorDeclaration::None:
    case EOwnActorDeclaration::DeclaredParameter:
    case EOwnActorDeclaration::NamedParameter:
    case EOwnActorDeclaration::ActorParameter:
      return false;
    }
    return false;
  }
  return bAny;
}

bool CVerification::ownUniqueOwnerRead(unsigned Place) const {
  const CPlace &Read = Solver.place(Place);
  if (Read.Path.empty() || Read.Path.back().Kind != EStep::Field)
    return false;
  const auto *Member =
      dyn_cast_or_null<FieldDecl>(Read.Path.back().Declaration);
  if (!Member ||
      ownerKindOf(Member->getType(), Context) != EOwnerKind::Unique)
    return false;
  // (Read on the own object itself: its object is what names it, past
  // base steps only.)
  size_t First = 0;
  bool bThisItself = false;
  const CXXRecordDecl *Class = nullptr;
  if (!entriesOwnRoot(Read, First, bThisItself, Class) || !bThisItself)
    return false;
  for (size_t i = First; i + 1 < Read.Path.size(); ++i)
    if (Read.Path[i].Kind != EStep::Base)
      return false;
  return true;
}

bool CVerification::ownActorMemberRead(unsigned Place) const {
  const CPlace &Read = Solver.place(Place);
  if (Read.Path.empty() || Read.Path.back().Kind != EStep::Field)
    return false;
  const auto *Member =
      dyn_cast_or_null<FieldDecl>(Read.Path.back().Declaration);
  if (!Member)
    return false;
  switch (ownActorDeclaration(Member)) {
  case EOwnActorDeclaration::Member:
  case EOwnActorDeclaration::NamedMember:
    break;
  case EOwnActorDeclaration::None:
  case EOwnActorDeclaration::DeclaredParameter:
  case EOwnActorDeclaration::NamedParameter:
  case EOwnActorDeclaration::ActorParameter:
    return false;
  }
  // (Read on the own object itself: its object is what names it, past
  // base steps only.)
  size_t First = 0;
  bool bThisItself = false;
  const CXXRecordDecl *Class = nullptr;
  if (!entriesOwnRoot(Read, First, bThisItself, Class) || !bThisItself)
    return false;
  for (size_t i = First; i + 1 < Read.Path.size(); ++i)
    if (Read.Path[i].Kind != EStep::Base)
      return false;
  return true;
}

std::pair<unsigned, unsigned>
CVerification::positionOf(const CInstruction &Made) const {
  for (unsigned Block = 0; Block < IR.Blocks.size(); ++Block)
    for (unsigned Index = 0; Index < IR.Blocks[Block].Instructions.size();
         ++Index)
      if (&IR.Blocks[Block].Instructions[Index] == &Made)
        return {Block, Index};
  return {CurrentBlock, CurrentIndex};
}

bool CVerification::freshKeyAdded(unsigned Key, const CInstruction &Fresh,
                                  const COperand &Given, int Of) {
  auto Single = [&](const COperand &Operand) -> int {
    llvm::SmallVector<unsigned, 2> Places;
    llvm::DenseSet<unsigned> Seen;
    formPlaces(Operand, Places, Seen);
    return Places.size() == 1 ? static_cast<int>(Places.front()) : -1;
  };
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Made : Block.Instructions) {
      if (Made.Op != EOp::Call && Made.Op != EOp::Construct)
        continue;
      for (const CInstruction::CListFact &Fact : Made.ListEffects) {
        if (Fact.Receiver != EListReceiver::Collection ||
            Fact.AddsKeyOperand < 0 ||
            static_cast<size_t>(Fact.AddsKeyOperand) >= Made.Operands.size() ||
            Fact.Operand >= Made.Operands.size())
          continue;
        // The key local itself (by reference or loaded by value).
        const COperand &Inserted = Made.Operands[Fact.AddsKeyOperand];
        const CInstruction *Def = definition(Inserted);
        const int By = Def && Def->Op == EOp::Load &&
                               Def->Target.Kind == EOperand::Place
                           ? static_cast<int>(Def->Target.Id)
                           : Single(Inserted);
        if (By != static_cast<int>(Key) &&
            !llvm::is_contained(KeyChain, static_cast<unsigned>(By)))
          continue;
        // The same collection: its one place (where the replay met it, else
        // its form's), else written alike.
        const auto Met = AddedCollections.find(&Made);
        const int Into = Met != AddedCollections.end()
                             ? Met->second
                             : Single(Made.Operands[Fact.Operand]);
        if ((Of >= 0 && Into >= 0 &&
             withoutBases(static_cast<unsigned>(Of)) ==
                 withoutBases(static_cast<unsigned>(Into))) ||
            sameForm(Given, Made.Operands[Fact.Operand], 0))
          return true;
      }
    }
  return false;
}

bool CVerification::sameForm(const COperand &Left, const COperand &Right,
                            unsigned Depth) {
  if (Depth > 16 || Left.Kind != Right.Kind)
    return false;
  switch (Left.Kind) {
  case EOperand::Place:
  case EOperand::Address:
  case EOperand::Object:
    return Left.Id == Right.Id;
  case EOperand::Register:
    break;
  case EOperand::None:
  case EOperand::Null:
  case EOperand::Function:
  case EOperand::Number:
  case EOperand::Unknown:
    return false;
  }
  const auto LeftDefinitions = Definitions.find(Left.Id);
  const auto RightDefinitions = Definitions.find(Right.Id);
  if (LeftDefinitions == Definitions.end() ||
      RightDefinitions == Definitions.end() ||
      LeftDefinitions->second.size() != 1 ||
      RightDefinitions->second.size() != 1)
    return false;
  const auto [LeftBlock, LeftIndex] = LeftDefinitions->second.front();
  const auto [RightBlock, RightIndex] = RightDefinitions->second.front();
  const CInstruction &A = IR.Blocks[LeftBlock].Instructions[LeftIndex];
  const CInstruction &B = IR.Blocks[RightBlock].Instructions[RightIndex];
  // (An object and its address designate one object: `fg_RandomID(p[1].m_M)`
  // gives the address, `p[1].m_M.f_Remove(K)` the object.)
  // (Nor a base of it: a function of a base of the collection, `operator[]`
  // of a TCMapWithPool, is called on its base, the same object.)
  if (A.Op != B.Op && (A.Op == EOp::Addr || A.Op == EOp::Base))
    return sameForm(A.Target, Right, Depth + 1);
  if (A.Op != B.Op && (B.Op == EOp::Addr || B.Op == EOp::Base))
    return sameForm(Left, B.Target, Depth + 1);
  if (A.Op != B.Op || A.Declaration != B.Declaration)
    return false;
  switch (A.Op) {
  case EOp::Field:
  case EOp::Base:
  case EOp::Element:
    return A.Index == B.Index && sameForm(A.Target, B.Target, Depth + 1);
  case EOp::Deref:
  case EOp::Addr:
    return sameForm(A.Target, B.Target, Depth + 1);
  // (Of a local, which may be given another value between, the same
  // identity: loaded from it with no write of it on a way between, a loop's
  // variable within one turn (the places tell other values
  // apart); a local reference is never bound again.)
  case EOp::Load:
    // (Loaded from the same place with the same writes reaching both: a
    // write of it or of what it is part of between them, or a call that may
    // write it, ends the identity.)
    if (A.Target.Kind == EOperand::Place && B.Target == A.Target &&
        !sameWrites(A.Target.Id, {LeftBlock, LeftIndex},
                    {RightBlock, RightIndex}))
      return false;
    // (So of a place a form designates, `this->mp_pCur` of a closure's
    // `this` capture: every place it designates, the same writes reaching
    // both loads; one it can't name, no credit.)
    if (A.Target.Kind == EOperand::Register) {
      llvm::SmallVector<unsigned, 2> Loaded;
      llvm::DenseSet<unsigned> Seen;
      formPlaces(A.Target, Loaded, Seen);
      if (Loaded.empty() ||
          llvm::any_of(Loaded, [&](unsigned Place) {
            return !sameWrites(Place, {LeftBlock, LeftIndex},
                               {RightBlock, RightIndex});
          }))
        return false;
    }
    return sameForm(A.Target, B.Target, Depth + 1);
  // Two calls giving the element of one constant key of a
  // listed collection (`mp_HM[1]` and `mp_HM[1]`): the same element while
  // the collection isn't changed between: the same writes of each place its
  // object designates reach both and none is on a way between, but such a
  // call giving that element again.
  case EOp::Call: {
    const std::pair<unsigned, unsigned> AtA{LeftBlock, LeftIndex},
        AtB{RightBlock, RightIndex};
    if (!sameEntryCall(A, AtA, B, AtB, Depth + 1))
      return false;
    llvm::SmallVector<unsigned, 2> Collections;
    llvm::DenseSet<unsigned> Seen;
    {
      // (D1c: a collection reached through a closure's constant capture,
      // `this->mp_HM[1]` in a lambda, designates its place as in a member
      // function.)
      const llvm::SaveAndRestore<bool> ThroughCaptures(
          bThroughConstantCaptures, true);
      formPlaces(A.Operands[0], Collections, Seen);
    }
    if (Collections.empty())
      return false;
    for (const unsigned Place : Collections) {
      llvm::SmallVector<CReachingStore, 4> All;
      if (!keyWrites(Place, All, true))
        return false;
      llvm::erase_if(All, [&](const CReachingStore &Each) {
        return Each.Made && Each.Made->Op == EOp::Call &&
               sameEntryCall(A, AtA, *Each.Made, {Each.Block, Each.Index},
                             Depth + 1);
      });
      llvm::SmallVector<const CInstruction *, 4> AtFirst, AtSecond;
      reachingIn(All, AtA, AtFirst);
      reachingIn(All, AtB, AtSecond);
      if (llvm::is_contained(AtFirst, ReachingAll) ||
          llvm::is_contained(AtSecond, ReachingAll) ||
          AtFirst.size() != AtSecond.size() ||
          !llvm::all_of(AtSecond,
                        [&](const CInstruction *Each) {
                          return llvm::is_contained(AtFirst, Each);
                        }) ||
          writtenBetween(All, AtA, AtB))
        return false;
    }
    return true;
  }
  // The rest makes no designation compared by its form: what any other call
  // gives (a const function, `f_Pick()`, may give another object each time:
  // an owner's access is its owned object by the solver's place,
  // CInstruction::bOwnerAccess), an offset into what a pointer points to (no
  // one place: `Any`), a conversion, a conditional or a computed value: no
  // credit, conservatively. (An owner's other const accessor too,
  // CInstruction::bOwnerOther: its result has no identity, whatever owner it
  // is called on.)
  case EOp::PtrAdd:
  case EOp::Store:
  case EOp::Construct:
  case EOp::Pointer:
  case EOp::Compute:
  case EOp::Move:
  case EOp::MkClosure:
  case EOp::Suspend:
  case EOp::Ret:
  case EOp::Coret:
  case EOp::RampRet:
  case EOp::Throw:
  case EOp::InitDone:
  case EOp::Decl:
  case EOp::Ends:
  case EOp::Unwound:
  case EOp::EndLife:
  case EOp::Param:
  case EOp::CatchParam:
  case EOp::FormFn:
  case EOp::Default:
  case EOp::Point:
  case EOp::Unknown:
    return false;
  }
  return false;
}

std::optional<llvm::APSInt>
CVerification::constantAt(const COperand &Operand,
                          std::pair<unsigned, unsigned> At) {
  if (Operand.Kind == EOperand::Number) {
    if (Operand.Id == 0 || Operand.Id > IR.Constants.size())
      return std::nullopt;
    return IR.Constants[Operand.Id - 1];
  }
  if (Operand.Kind != EOperand::Address && Operand.Kind != EOperand::Place)
    return std::nullopt;
  llvm::SmallVector<const CInstruction *, 2> Stores;
  reachingStores(Operand.Id, At, Stores);
  if (Stores.size() != 1 || Stores.front() == ReachingEntry ||
      Stores.front() == ReachingAll ||
      Stores.front()->Target.Kind != EOperand::Place ||
      Stores.front()->Target.Id != Operand.Id ||
      Stores.front()->Operands.empty() ||
      Stores.front()->Operands[0].Kind != EOperand::Number)
    return std::nullopt;
  return constantAt(Stores.front()->Operands[0], At);
}

bool CVerification::sameEntryCall(const CInstruction &A,
                                  std::pair<unsigned, unsigned> AtA,
                                  const CInstruction &B,
                                  std::pair<unsigned, unsigned> AtB,
                                  unsigned Depth) {
  if (Depth > 16 || A.Op != EOp::Call || B.Op != EOp::Call ||
      A.Declaration != B.Declaration || !A.Declaration ||
      A.Operands.empty() || A.Operands.size() != B.Operands.size())
    return false;
  auto GivesEntry = [](const CInstruction &Made) {
    return llvm::any_of(Made.ListEffects, [](const CInstruction::CListFact &Each) {
      return Each.Operand == 0 && Each.Receiver == EListReceiver::Collection &&
             Each.bGivesEntry;
    });
  };
  if (!GivesEntry(A) || !GivesEntry(B))
    return false;
  for (unsigned k = 1; k < A.Operands.size(); ++k) {
    const std::optional<llvm::APSInt> Left = constantAt(A.Operands[k], AtA);
    const std::optional<llvm::APSInt> Right = constantAt(B.Operands[k], AtB);
    if (!Left || !Right || !llvm::APSInt::isSameValue(*Left, *Right))
      return false;
  }
  return &A == &B || sameForm(A.Operands[0], B.Operands[0], Depth + 1);
}

llvm::ArrayRef<CVerification::CReachingStore>
CVerification::entriesCapturedBy(unsigned Place) {
  if (const auto It = CapturedBy.find(Place); It != CapturedBy.end())
    return It->second;
  auto &Captures = CapturedBy[Place];
  const CPlace &Local = Solver.place(Place);
  if (Local.Root != ERoot::Local || !Local.Path.empty())
    return Captures;
  // (The closures that leave, by their places.)
  llvm::DenseSet<unsigned> Leaving;
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Made : Block.Instructions)
      if (Made.Op == EOp::MkClosure &&
          static_cast<EClosure>(Made.Kind) == EClosure::Leaves &&
          Made.Target.Kind == EOperand::Place)
        Leaving.insert(Made.Target.Id);
  llvm::SmallVector<CReachingStore, 1> Found;
  for (unsigned Block = 0; Block < IR.Blocks.size(); ++Block)
    for (unsigned Index = 0; Index < IR.Blocks[Block].Instructions.size();
         ++Index) {
      const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
      for (unsigned k = 0; k < Made.Operands.size(); ++k) {
        if (Made.Operands[k].Kind != EOperand::Address ||
            Made.Operands[k].Id != Place)
          continue;
        // (A by-reference capture: the address bound into a member of a
        // closure that leaves.)
        const bool bCapture =
            Made.Op == EOp::Store && k == 0 &&
            static_cast<EStore>(Made.Kind) == EStore::Bind &&
            Made.Target.Kind == EOperand::Place &&
            isCaptureMember(Solver.place(Made.Target.Id)) &&
            Solver.parentOf(Made.Target.Id) >= 0 &&
            Leaving.contains(
                static_cast<unsigned>(Solver.parentOf(Made.Target.Id)));
        if (!bCapture)
          return Captures;
        Found.push_back({Block, Index, &Made, false});
      }
    }
  Captures = std::move(Found);
  return Captures;
}

bool CVerification::entriesLocalFollowed(unsigned Place) {
  const CPlace &Local = Solver.place(Place);
  if (Local.Root != ERoot::Local || !Local.Path.empty())
    return false;
  bool bUsed = false;
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Made : Block.Instructions)
      for (unsigned k = 0; k < Made.Operands.size(); ++k) {
        if (Made.Operands[k].Kind != EOperand::Address ||
            Made.Operands[k].Id != Place)
          continue;
        bUsed = true;
        if (Made.Op != EOp::Store || k != 0 ||
            Made.Target.Kind != EOperand::Place ||
            !Solver.isExact(Made.Target.Id) ||
            Solver.place(Made.Target.Id).Root != ERoot::Local ||
            !Solver.place(Made.Target.Id).Path.empty())
          return false;
        // Each load of that pointer local: only loaded from, stored into or
        // dereferenced (usedOnlyAs follows addresses and dereferences).
        const unsigned Pointer = Made.Target.Id;
        for (const CBlock &Each : IR.Blocks)
          for (const CInstruction &Load : Each.Instructions)
            if (Load.Op == EOp::Load && Load.Target.Kind == EOperand::Place &&
                Load.Target.Id == Pointer &&
                !usedOnlyAs(Load, [](const CInstruction &User,
                                     unsigned iOperand) {
                  return (User.Op == EOp::Load || User.Op == EOp::Store) &&
                         iOperand == TargetOperand;
                }))
              return false;
      }
  return bUsed;
}

unsigned CVerification::withoutBases(unsigned Place) const {
  while (!Solver.place(Place).Path.empty() &&
         Solver.place(Place).Path.back().Kind == EStep::Base &&
         Solver.parentOf(Place) >= 0)
    Place = static_cast<unsigned>(Solver.parentOf(Place));
  return Place;
}

const FieldDecl *CVerification::freshKeyOwnMember(unsigned Place) const {
  const CPlace &Of = Solver.place(Place);
  bool bOwn = false, bByValue = false;
  const FieldDecl *Member = entriesPlace(Place, bOwn, bByValue);
  if (!Member || !bOwn || Of.Path.empty() ||
      Of.Path.back().Kind != EStep::Field ||
      Of.Path.back().Declaration != Member)
    return nullptr;
  return Member;
}

std::optional<CPlace> CVerification::inClosure(const CPlace &Of,
                                               const CXXRecordDecl *Closure) {
  llvm::DenseMap<const ValueDecl *, FieldDecl *> Captures;
  FieldDecl *ThisCapture = nullptr;
  Closure->getCaptureFields(Captures, ThisCapture);
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(IR.Owner);
  CPlace In;
  // The maker's own object and the steps past it.
  size_t Rest = 0;
  QualType Object;
  bool bOwn = false;
  if (IR.Kind == ERootKind::Lambda && Method && Method->getParent()->isLambda()) {
    // (A lambda maker: what its own `this` capture points to, or its own
    // MakerObject.)
    llvm::DenseMap<const ValueDecl *, FieldDecl *> MakerCaptures;
    FieldDecl *MakerThis = nullptr;
    Method->getParent()->getCaptureFields(MakerCaptures, MakerThis);
    if (Of.Root == ERoot::This && MakerThis &&
        MakerThis->getType()->isPointerType() && Of.Path.size() >= 2 &&
        Of.Path[0].Kind == EStep::Field && Of.Path[0].Declaration == MakerThis &&
        Of.Path[1].Kind == EStep::Deref) {
      bOwn = true;
      Rest = 2;
      Object = MakerThis->getType()->getPointeeType();
    } else if (Of.Root == ERoot::MakerObject &&
               Of.anchorDecl() == Method->getParent()) {
      bOwn = true;
      Object = Of.Type;
    }
  } else if (Of.Root == ERoot::This && Method &&
             Method->isImplicitObjectMemberFunction() &&
             (IR.Kind == ERootKind::Function ||
              IR.Kind == ERootKind::DefaultInitializer)) {
    bOwn = true;
    Object = Context.getCanonicalTagType(Method->getParent());
  }
  if (bOwn) {
    if (ThisCapture && ThisCapture->getType()->isPointerType()) {
      In.Root = ERoot::This;
      In.Path.push_back({EStep::Field, ThisCapture, -1});
      In.Path.push_back({EStep::Deref, nullptr, -1});
    } else {
      In.Root = ERoot::MakerObject;
      In.setAnchor(Closure);
      In.Type = Object.isNull() ? QualType() : Object.getUnqualifiedType();
    }
    In.Path.append(Of.Path.begin() + Rest, Of.Path.end());
    return In;
  }
  // A variable the closure captures by reference (not an init capture: a
  // member of its own).
  auto ByReference = [&](const Decl *Declared) -> const VarDecl * {
    const auto *Variable = dyn_cast_or_null<VarDecl>(Declared);
    if (!Variable || Variable->isInitCapture())
      return nullptr;
    const FieldDecl *Member = Captures.lookup(Variable);
    if (!Member || !Member->getType()->isReferenceType())
      return nullptr;
    for (const LambdaCapture &Capture : Closure->captures())
      if (Capture.capturesVariable() && Capture.getCapturedVar() == Variable &&
          Capture.getCaptureKind() == LCK_ByRef)
        return Variable;
    return nullptr;
  };
  switch (Of.Root) {
  case ERoot::Local:
  case ERoot::ParamReferent:
  case ERoot::Captured:
    if (const VarDecl *Variable =
            ByReference(Of.anchorDecl())) {
      size_t From = 0;
      // (Of a reference variable's own slot only what it designates, its
      // `Deref`: the closure's `Captured` names the referent.)
      if (Of.Root == ERoot::Local && Variable->getType()->isReferenceType()) {
        if (Of.Path.empty() || Of.Path[0].Kind != EStep::Deref)
          return std::nullopt;
        From = 1;
      }
      In.Root = ERoot::Captured;
      In.setAnchor(referredByCapture(Closure, Variable));
      In.Path.append(Of.Path.begin() + From, Of.Path.end());
      return In;
    }
    return std::nullopt;
  case ERoot::Global:
  case ERoot::ThreadLocal:
  case ERoot::StaticLiteral:
  case ERoot::Synthetic:
    return Of;
  case ERoot::This:
  case ERoot::Temporary:
  case ERoot::Heap:
  case ERoot::ReturnSlot:
  case ERoot::Exception:
  case ERoot::MakerObject:
    return std::nullopt;
  }
  return std::nullopt;
}

void CVerification::captureSeed(const CInstruction &Made, CState &S) {
  if (!Credits || Made.Op != EOp::Store || Made.Operands.empty() ||
      Made.Target.Kind != EOperand::Place)
    return;
  const CPlace &Into = Solver.place(Made.Target.Id);
  const auto *Field =
      !Into.Path.empty() && Into.Path.back().Kind == EStep::Field
          ? dyn_cast_or_null<FieldDecl>(Into.Path.back().Declaration)
          : nullptr;
  const auto *Closure =
      Field ? dyn_cast<CXXRecordDecl>(Field->getParent()) : nullptr;
  if (!Closure || !Closure->isLambda())
    return;
  llvm::DenseMap<const ValueDecl *, FieldDecl *> Captures;
  FieldDecl *ThisCapture = nullptr;
  Closure->getCaptureFields(Captures, ThisCapture);
  // (The `this` capture: the closure's own object, by its own name.)
  if (Field == ThisCapture)
    return;
  const VarDecl *Variable = nullptr;
  for (const auto &[Captured, Member] : Captures)
    if (Member == Field)
      Variable = dyn_cast<VarDecl>(Captured);
  CValue Given = Solver.valueOf(S, Made.Operands[0]);
  llvm::SmallVector<CSeedTarget, 2> *Kept = nullptr;
  bool bHolds = false;
  if (!Field->getType()->isReferenceType()) {
    if (!Field->getType()->isPointerType())
      return;
    Kept = &Credits->Seeds[Closure].ByCopy[Field];
  } else if (const VarDecl *Local = initCapturedLocal(Variable)) {
    // (An init-capture by reference of a local named whole, `[&rp = p]`: a
    // by-reference capture of that local (H3), as the closure's root names
    // it.)
    if (!Local->getType()->isPointerType() ||
        static_cast<EStore>(Made.Kind) != EStore::Bind)
      return;
    Given = Solver.load(S, Given);
    Variable = Local;
    Kept = &Credits->Seeds[Closure].Holds[Variable];
    bHolds = true;
  } else if (Variable && Variable->isInitCapture()) {
    // (An init-capture by reference, `[&Items = mp_Items]`: a member of its
    // own that designates what it is bound to, the address it holds as a
    // by-copy pointer's; the coordinator's decision on captured classes.)
    Kept = &Credits->Seeds[Closure].ByCopy[Field];
  } else {
    if (!Variable || Variable->isInitCapture() ||
        static_cast<EStore>(Made.Kind) != EStore::Bind)
      return;
    if (Variable->getType()->isReferenceType())
      Kept = &Credits->Seeds[Closure].Designates[Variable];
    else {
      // (Of a pointer: what it points to, as a load of it in the closure
      // reads it; an object of another type isn't read as an address.)
      if (!Variable->getType()->isPointerType())
        return;
      Given = Solver.load(S, Given);
      Kept = &Credits->Seeds[Closure].Holds[Variable];
      bHolds = true;
    }
  }
  CClosureSeeds &Seeds = Credits->Seeds[Closure];
  Seeds.Makers.insert(IR.Owner);
  // (Of a pointer captured by reference: whether its seed is everything it
  // can hold, holdsReplaces.)
  if (bHolds) {
    if (holdsWhole(Made))
      Seeds.HoldsWhole.insert(Variable);
    else
      Seeds.HoldsPartial.insert(Variable);
  }
  // (Bounded: a seed of more targets than the solver keeps in a value is
  // what can't be told.)
  constexpr size_t Cap = 64;
  auto Same = [](const CSeedTarget &A, const CSeedTarget &B) {
    return A.Kind == B.Kind && A.bMut == B.bMut && A.Function == B.Function &&
           A.Place.Root == B.Place.Root && A.Place.anchorKey() == B.Place.anchorKey() &&
           A.Place.Context == B.Place.Context && A.Place.Path == B.Place.Path &&
           A.Place.Type == B.Place.Type;
  };
  for (const CTarget Target : Given.Targets) {
    CSeedTarget Seed;
    Seed.Kind = Target.kind();
    Seed.bMut = Target.mut();
    if (Target.kind() == ETarget::Place) {
      std::optional<CPlace> In = inClosure(Solver.place(Target.id()), Closure);
      if (!In) {
        if (bHolds)
          Seeds.HoldsPartial.insert(Variable);
        continue;
      }
      Seed.Place = std::move(*In);
    } else if (Target.kind() == ETarget::Function)
      Seed.Function = Solver.functionOf(Target);
    if (llvm::any_of(*Kept, [&](const CSeedTarget &Each) {
          return Same(Each, Seed);
        }))
      continue;
    if (Kept->size() >= Cap) {
      CSeedTarget Unknown;
      Unknown.bMut = true;
      if (llvm::none_of(*Kept, [&](const CSeedTarget &Each) {
            return Same(Each, Unknown);
          }))
        Kept->push_back(Unknown);
      break;
    }
    Kept->push_back(std::move(Seed));
  }
}

void CVerification::freshKeyCapture(const CInstruction &Made, CState &S) {
  (void)S;
  if (!Credits || Made.Target.Kind != EOperand::Place)
    return;
  const CPlace &Into = Solver.place(Made.Target.Id);
  if (Into.Path.empty() || Into.Path.back().Kind != EStep::Field)
    return;
  const auto *Field = dyn_cast_or_null<FieldDecl>(Into.Path.back().Declaration);
  if (!Field || !Field->getParent()->isLambda())
    return;
  freshKeyIndex();
  const FieldDecl *Member = nullptr;
  // (In a closure's root also without a call of FreshKeyFunctions: a key
  // copied from its own capture.)
  if (*bFreshKeys || IR.Kind == ERootKind::Lambda) {
    int Collection = -1;
    FreshEntryMember = nullptr;
    const llvm::SaveAndRestore<bool> EntryValue(bFreshEntryWithoutCollection,
                                                true);
    const CReachingStore Self{CurrentBlock, CurrentIndex, &Made, true};
    // Of a capture by reference, the variable it refers to: a key made
    // fresh by every write of it in the maker (whenever the closure runs).
    bool bFresh = false;
    if (Field->getType()->isReferenceType()) {
      if (Made.Op == EOp::Store && !Made.Operands.empty() &&
          Made.Operands[0].Kind == EOperand::Address) {
        const unsigned Variable = Made.Operands[0].Id;
        const auto It = KeyWritesOf.find(Variable);
        bFresh = It != KeyWritesOf.end() && !It->second.empty() &&
                 !KeyEscapes.contains(Variable) &&
                 llvm::all_of(It->second, [&](const CReachingStore &Write) {
                   // (Its end ends it, no other value; a capture's binding,
                   // this one or another's, gives it none.)
                   return Write.Made->Op == EOp::Ends ||
                          (Write.Made->Op == EOp::Store &&
                           Write.Made->Target.Kind == EOperand::Place &&
                           isCaptureMember(
                               Solver.place(Write.Made->Target.Id))) ||
                          Write.Made->Op == EOp::EndLife ||
                          freshKeyWrite(Write, Variable, Collection, 0);
                 });
      }
    } else
      bFresh = freshKeyWrite(Self, Made.Target.Id, Collection, 0);
    if (bFresh && Collection >= 0)
      Member = freshKeyOwnMember(static_cast<unsigned>(Collection));
    else if (bFresh)
      Member = FreshEntryMember;
    // (Made fresh both by a call here and in a maker: for one member only.)
    if (Member && FreshEntryMember && Member != FreshEntryMember)
      Member = nullptr;
  }
  const auto [It, bNew] = Credits->FreshKeyOf.try_emplace(Field, Member);
  if (!bNew && It->second != Member)
    It->second = nullptr;
}

bool CVerification::freshKeyRoot(const FieldDecl *Member) {
  if (const auto It = FreshKeyRoots.find(Member); It != FreshKeyRoots.end())
    return It->second;
  // The member a place names last (past base, element and `Any` steps).
  auto Names = [&](const COperand &Operand) {
    llvm::SmallVector<unsigned, 2> Places;
    llvm::DenseSet<unsigned> Seen;
    formPlaces(Operand, Places, Seen);
    return llvm::any_of(Places, [&](unsigned Place) {
      const CPlace &Made = Solver.place(Place);
      for (auto Step = Made.Path.rbegin(); Step != Made.Path.rend(); ++Step) {
        if (Step->Kind == EStep::Field)
          return Step->Declaration == Member;
        if (Step->Kind == EStep::Deref)
          return false;
      }
      return false;
    });
  };
  bool bFresh = false, bRemoved = false;
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Made : Block.Instructions)
      for (const CInstruction::CListFact &Fact : Made.ListEffects) {
        if (Fact.Operand >= Made.Operands.size() ||
            Fact.Receiver != EListReceiver::Collection)
          continue;
        if (Fact.bFreshKey && !bFresh)
          bFresh = Names(Made.Operands[Fact.Operand]);
        if (Fact.Effect == EListEffect::Removes && Fact.KeyOperand >= 0 &&
            !bRemoved)
          bRemoved = Names(Made.Operands[Fact.Operand]);
      }
  FreshKeyRoots[Member] = bFresh && bRemoved;
  return bFresh && bRemoved;
}

void CVerification::entriesUnlinked(const CInstruction &Made, CState &S,
                                    const COperand &Entry) {
  if (Made.Operands.empty())
    return silent(ESilent::NoOperandUse, Made);
  // The places of the receiving list (the object of the call).
  llvm::SmallVector<unsigned, 2> Receiving;
  if (Made.Operands[0].Kind == EOperand::Register) {
    for (const CTarget &Target : Solver.valueOf(S, Made.Operands[0]).Targets)
      if (Target.kind() == ETarget::Place)
        Receiving.push_back(Target.id());
  } else if (Made.Operands[0].Kind == EOperand::Place ||
             Made.Operands[0].Kind == EOperand::Address)
    Receiving.push_back(Made.Operands[0].Id);
  // Whether \p Place is in the object \p Of names (its root and a prefix of
  // its path).
  auto In = [&](unsigned Place, unsigned Of) {
    const CPlace &Entered = Solver.place(Place);
    const CPlace &List = Solver.place(Of);
    return Entered.Root == List.Root && Entered.anchorKey() == List.anchorKey() &&
           Entered.Context == List.Context &&
           List.Path.size() <= Entered.Path.size() &&
           std::equal(List.Path.begin(), List.Path.end(),
                      Entered.Path.begin(),
                      [](const CStep &A, const CStep &B) {
                        return A.Kind == B.Kind &&
                               A.Declaration == B.Declaration &&
                               A.Index == B.Index;
                      });
  };
  // The entry of a list the solver knows (a place in a member of a listed
  // container's type): of a member declared DMibActorEntries, a removal
  // from it unless the receiving list is that member itself (a move within
  // it); of another list, nothing.
  bool bKnown = false, bUnknownList = false;
  auto Removed = [&](unsigned Place) {
    if (llvm::any_of(Receiving, [&](unsigned List) { return In(Place, List); }))
      return silent(ESilent::UnlinkedWithin, Made);
    // (An entry unlinked from its collection: a removal from that collection,
    // the one its last entry step is of.)
    return entriesFinding(Made, EEntriesHow::Removed, entryCollectionOf(Place),
                          nullptr);
  };
  for (const CTarget &Target : Solver.valueOf(S, Entry).Targets) {
    if (Target.kind() != ETarget::Place) {
      silent(ESilent::NotAPlace, Made);
      continue;
    }
    // What an iterator or a view of a member gives (its handle's sources;
    // also the entry an access of the handle gives, D3).
    if (const auto Found = HandleSources.find(Target.id());
        Found != HandleSources.end() ||
        HandleSources.contains(entryCollectionOf(Target.id()))) {
      const auto &Sources = Found != HandleSources.end()
                                ? Found->second
                                : HandleSources.find(entryCollectionOf(
                                                     Target.id()))
                                      ->second;
      bKnown = true;
      for (const CHandleOf &Source : Sources)
        Removed(Source.Place);
      handedOn();
      continue;
    }
    const CPlace &Place = Solver.place(Target.id());
    // (The place or what it is part of is of a listed container's type: an
    // entry of one, whose own type is its element's.)
    bool bListType = false;
    for (int Up = static_cast<int>(Target.id()); Up >= 0 && !bListType;
         Up = Solver.parentOf(static_cast<unsigned>(Up))) {
      const QualType Type = Solver.placeType(static_cast<unsigned>(Up));
      bListType =
          !Type.isNull() &&
          isListedContainer(Type.getNonReferenceType().getUnqualifiedType(),
                            Context);
    }
    const bool bInList =
        bListType ||
        llvm::any_of(Place.Path, [&](const CStep &Step) {
      const auto *Field = dyn_cast_or_null<FieldDecl>(Step.Declaration);
      return Step.Kind == EStep::Field && Field &&
             isListedContainer(
                 QualType(Field->getType()
                              .getNonReferenceType()
                              ->getBaseElementTypeUnsafe(),
                          0),
                 Context);
    });
    // (Of no list the solver knows: judged by type below: a
    // target whose list can't be told is so whatever the others are.)
    if (!bInList) {
      bUnknownList = true;
      handedOn();
      continue;
    }
    bKnown = true;
    Removed(Target.id());
  }
  if (bKnown && !bUnknownList)
    return handedOn();
  if (!Credits || !Credits->EachAnnotated)
    return silent(ESilent::NoPhaseRows, Made);
  // (The receiving list's own removing function, its fact on the object a
  // removal (`f_Remove`, `f_Extract`): a removal from that list, judged by
  // that fact; the by-type rule below is of a function of another list that
  // unlinks the entry from whatever list holds it (`f_InsertAfter`), the
  // coordinator's decision on the second audit's F7.)
  if (llvm::any_of(Made.ListEffects, [](const CInstruction::CListFact &Fact) {
        return Fact.Operand == 0 && Fact.Receiver == EListReceiver::Collection &&
               (Fact.Effect == EListEffect::Removes ||
                Fact.Effect == EListEffect::Consumes);
      }))
    return silent(ESilent::RemovedFromReceiver, Made);
  // Of an entry whose list can't be told (a parameter, what a call gave): by
  // type, a removal from every member declared
  // DMibActorEntries of the receiving list's class, on the own object.
  const CXXRecordDecl *Class = classOf(Made.ObjectType);
  if (!Class)
    return silent(ESilent::NotAClass, Made);
  Credits->EachAnnotated([&](const Decl *Declared) {
    const auto *Field = dyn_cast<FieldDecl>(Declared);
    if (!Field || !entriesFollowed(Field))
      return silent(ESilent::NotTheCollection, Made);
    const CXXRecordDecl *Of = Field->getType()
                                  ->getBaseElementTypeUnsafe()
                                  ->getAsCXXRecordDecl();
    if (!Of || Of->getCanonicalDecl() != Class->getCanonicalDecl())
      return silent(ESilent::NotOfTheClass, Made);
    // (The receiving list itself, the member on the own object: an entry
    // that was in it is moved within it, which removes nothing; one of
    // another member of the class is that member's removal (an entry unlinked
    // into the same list is a move).)
    if (llvm::any_of(Receiving, [&](unsigned List) {
          const CPlace &Into = Solver.place(List);
          const int Up = Solver.parentOf(List);
          return !Into.Path.empty() && Into.Path.back().Kind == EStep::Field &&
                 Into.Path.back().Declaration == Field && Up >= 0 &&
                 ownObjectItself(Solver.place(static_cast<unsigned>(Up)));
        }))
      return silent(ESilent::UnlinkedWithin, Made);
    entriesCleared(Made, Field, true, QualType());
    if (!carries(Field, EAnnotation::ActorEntries))
      return silent(ESilent::ClearedOnly, Made);
    if (Credits->RemovesFrom && Credits->RemovesFrom(IR.Owner, Field))
      return silent(ESilent::InItsPhase, Made);
    return entriesReport(Made, CRowFinding::EKind::Changed, Field);
  });
  return handedOn();
}

/// The handle a call makes by \p Effect, of a collection or of a handle of
/// one: an iterator, a view, or none.
static std::optional<EListReceiver> handleMadeBy(EListEffect Effect) {
  switch (Effect) {
  case EListEffect::MakesIterator:
    return EListReceiver::Iterator;
  case EListEffect::MakesView:
    return EListReceiver::View;
  case EListEffect::Consumes:
  case EListEffect::ConstObject:
  case EListEffect::MovesElements:
  case EListEffect::Removes:
  case EListEffect::Lookup:
  case EListEffect::Adds:
  case EListEffect::MakesValue:
  case EListEffect::IsCollection:
  case EListEffect::GivesUnfollowed:
  case EListEffect::Virtual:
  case EListEffect::GivenCallable:
  case EListEffect::NotListed:
  case EListEffect::ElementAccess:
  case EListEffect::Harmless:
  case EListEffect::UnlinksEntry:
  case EListEffect::Copies:
    return std::nullopt;
  }
  return std::nullopt;
}

void CVerification::entriesHandles(const CInstruction &Made, CState &S) {
  if (!bHandleRoot) {
    bHandleRoot = false;
    for (const CBlock &Block : IR.Blocks)
      for (const CInstruction &Each : Block.Instructions)
        for (const CInstruction::CListFact &Fact : Each.ListEffects)
          if (Fact.Receiver == EListReceiver::Collection &&
              handleMadeBy(Fact.Effect))
            bHandleRoot = true;
  }
  // (Of a closure's root: the handles its captured objects are, its makers'
  // seed, the eighth review's F2.)
  if (!bHandlesSeeded) {
    bHandlesSeeded = true;
    if (seedCapturedHandles(Made))
      bHandleRoot = true;
  }
  if (!*bHandleRoot)
    return silent(ESilent::NoHandles, Made);
  // The places an operand designates: the place itself (a glvalue, its
  // address, a whole object copied), or the places of a register's value.
  auto PlacesOf = [&](const COperand &Operand,
                      llvm::SmallVectorImpl<unsigned> &Out) {
    switch (Operand.Kind) {
    case EOperand::Place:
    case EOperand::Address:
    case EOperand::Object:
      Out.push_back(Operand.Id);
      return;
    case EOperand::Register:
      for (const CTarget &Target : Solver.valueOf(S, Operand).Targets)
        if (Target.kind() == ETarget::Place)
          Out.push_back(Target.id());
      return;
    case EOperand::None:
    case EOperand::Null:
    case EOperand::Function:
    case EOperand::Number:
    case EOperand::Unknown:
      return;
    }
  };
  // A handle made of a collection declared DMibActorEntries: of the places
  // of the collection operand of a call whose list fact makes one.
  if (Made.Op == EOp::Call)
    for (const CInstruction::CListFact &Fact : Made.ListEffects) {
      const std::optional<EListReceiver> Kind = handleMadeBy(Fact.Effect);
      if (Fact.Receiver != EListReceiver::Collection || !Kind ||
          Fact.Operand >= Made.Operands.size())
        continue;
      llvm::SmallVector<unsigned, 2> Places;
      PlacesOf(Made.Operands[Fact.Operand], Places);
      for (const unsigned Place : Places) {
        bool bOwn = false, bByValue = false;
        if (entriesPlace(Place, bOwn, bByValue))
          addHandle(~0u, {Place, *Kind}, Made);
      }
    }
  // The uses of objects of class type, each judged now for the handles its
  // object is known to be, and later for those it becomes (addHandle).
  auto Use = [&](unsigned Position, const COperand &Operand) {
    llvm::SmallVector<unsigned, 2> Places;
    PlacesOf(Operand, Places);
    for (const unsigned Place : Places) {
      const QualType Type = Solver.placeType(Place);
      if (Type.isNull() || !Type->isRecordType())
        continue;
      HandleUses[Place].push_back({&Made, Position});
      // Of the handles it is or holds (a struct or a wrapper with one as a
      // member, which what a visible function gives of it may designate).
      llvm::SmallVector<unsigned, 2> Held{Place};
      if (const auto Found = HandleHolders.find(Place);
          Found != HandleHolders.end())
        Held.append(Found->second.begin(), Found->second.end());
      // Or a part of one: a member of a copy of what holds one. (Not past an
      // entry's step: an entry an access of the handle gave is no part of
      // it, D3.)
      for (int Up = Solver.parentOf(Place);
           Up >= 0 && !(Solver.place(Place).Path.size() >
                            Solver.place(static_cast<unsigned>(Up)).Path.size() &&
                        llvm::any_of(
                            llvm::ArrayRef<CStep>(Solver.place(Place).Path)
                                .drop_front(Solver.place(static_cast<unsigned>(
                                                             Up))
                                                .Path.size()),
                            [](const CStep &Step) {
                              return Step.Kind == EStep::Element &&
                                     Step.Index == EntryIndex;
                            }));
           Up = Solver.parentOf(static_cast<unsigned>(Up))) {
        HandlePartUses[static_cast<unsigned>(Up)].push_back({&Made, Position});
        Held.push_back(static_cast<unsigned>(Up));
      }
      for (const unsigned Handle : Held)
        if (const auto Found = HandleSources.find(Handle);
            Found != HandleSources.end()) {
          const llvm::SmallVector<CHandleOf, 1> Sources = Found->second;
          for (const CHandleOf &Source : Sources)
            entriesHandleUse(Made, Position, Source, Place,
                             static_cast<int>(Handle));
        }
    }
  };
  // A copy or move assignment of an object of class type: what it is
  // assigned from is a handle of what it becomes one of.
  if (const auto *Assigning = dyn_cast_or_null<CXXMethodDecl>(Made.Declaration);
      Made.Op == EOp::Call && Assigning && Made.Operands.size() == 2 &&
      Assigning->isImplicitObjectMemberFunction() &&
      (Assigning->isCopyAssignmentOperator() ||
       Assigning->isMoveAssignmentOperator())) {
    llvm::SmallVector<unsigned, 2> From, Into;
    PlacesOf(Made.Operands[1], From);
    PlacesOf(Made.Operands[0], Into);
    for (const unsigned Source : From)
      for (const unsigned Assigned : Into) {
        HandleAssigned[Source].push_back({Assigned, &Made});
        if (const auto Found = HandleSources.find(Source);
            Found != HandleSources.end()) {
          const llvm::SmallVector<CHandleOf, 1> Sources = Found->second;
          for (const CHandleOf &Each : Sources)
            addHandle(Assigned, Each, Made);
        }
      }
  }
  switch (Made.Op) {
  case EOp::Call:
  case EOp::Construct:
  case EOp::Ret:
  case EOp::Unknown:
    for (unsigned k = 0; k < Made.Operands.size(); ++k)
      Use(k, Made.Operands[k]);
    break;
  case EOp::Store:
    if (!Made.Operands.empty())
      Use(0, Made.Operands[0]);
    break;
  case EOp::Pointer:
    switch (static_cast<EPointer>(Made.Kind)) {
    case EPointer::Bits:
    case EPointer::ToInt:
      if (!Made.Operands.empty())
        Use(0, Made.Operands[0]);
      break;
    case EPointer::Base:
    case EPointer::Derived:
    case EPointer::Const:
    case EPointer::Unconst:
    case EPointer::FromInt:
    case EPointer::Dynamic:
    case EPointer::OrNull:
      break;
    }
    break;
  // The rest gives a value the solver follows (a part, a dereference, an
  // address, a load, a step) or acts on no handle.
  case EOp::Field:
  case EOp::Base:
  case EOp::Element:
  case EOp::Deref:
  case EOp::Addr:
  case EOp::Load:
  case EOp::PtrAdd:
  case EOp::Compute:
  case EOp::Move:
  case EOp::MkClosure:
  case EOp::Suspend:
  case EOp::Coret:
  case EOp::RampRet:
  case EOp::Throw:
  case EOp::InitDone:
  case EOp::Decl:
  case EOp::Ends:
  case EOp::EndLife:
  case EOp::Unwound:
  case EOp::Param:
  case EOp::CatchParam:
  case EOp::FormFn:
  case EOp::Default:
  case EOp::Point:
    break;
  }
}

void CVerification::captureHandleSeed(const CInstruction &Made) {
  if (!Credits || (Made.Op != EOp::Store && Made.Op != EOp::Construct) ||
      Made.Operands.empty() || Made.Target.Kind != EOperand::Place)
    return;
  const CPlace &Into = Solver.place(Made.Target.Id);
  const auto *Field =
      !Into.Path.empty() && Into.Path.back().Kind == EStep::Field
          ? dyn_cast_or_null<FieldDecl>(Into.Path.back().Declaration)
          : nullptr;
  const auto *Closure =
      Field ? dyn_cast<CXXRecordDecl>(Field->getParent()) : nullptr;
  if (!Closure || !Closure->isLambda() ||
      !Field->getType().getNonReferenceType()->isRecordType())
    return;
  // (By reference: the object's address bound; by copy: the copy made of
  // the object, its construction's first argument.)
  const COperand &Given = Made.Operands[0];
  if (Field->getType()->isReferenceType()
          ? Made.Op != EOp::Store ||
                static_cast<EStore>(Made.Kind) != EStore::Bind ||
                Given.Kind != EOperand::Address
          : Made.Op != EOp::Construct ||
                (Given.Kind != EOperand::Place &&
                 Given.Kind != EOperand::Object &&
                 Given.Kind != EOperand::Address))
    return;
  const auto Found = HandleSources.find(Given.Id);
  if (Found == HandleSources.end() || Found->second.empty())
    return;
  CClosureSeeds &Seeds = Credits->Seeds[Closure];
  Seeds.Makers.insert(IR.Owner);
  auto &Kept = Seeds.Handles[Field];
  for (const CHandleOf &Source : Found->second) {
    std::optional<CPlace> In = inClosure(Solver.place(Source.Place), Closure);
    if (!In) {
      Seeds.HandlesPartial.insert(Field);
      continue;
    }
    const unsigned Kind = static_cast<unsigned>(Source.Kind);
    if (llvm::none_of(Kept, [&](const std::pair<CPlace, unsigned> &Each) {
          return Each.second == Kind && Each.first.Root == In->Root &&
                 Each.first.anchorKey() == In->anchorKey() &&
                 Each.first.Context == In->Context &&
                 Each.first.Path == In->Path;
        }))
      Kept.push_back({std::move(*In), Kind});
  }
}

bool CVerification::seedCapturedHandles(const CInstruction &Made) {
  const CClosureSeeds *Seeds = Solver.seeds();
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(IR.Owner);
  if (!Seeds || Seeds->Handles.empty() || IR.Kind != ERootKind::Lambda ||
      !Method || !Method->getParent()->isLambda())
    return false;
  const CXXRecordDecl *Closure = Method->getParent();
  llvm::DenseMap<const ValueDecl *, FieldDecl *> Captures;
  FieldDecl *ThisCapture = nullptr;
  Closure->getCaptureFields(Captures, ThisCapture);
  bool bAny = false;
  for (const auto &[Field, Sources] : Seeds->Handles) {
    if (Seeds->HandlesPartial.contains(Field) || Field->getParent() != Closure)
      continue;
    const VarDecl *Variable = nullptr;
    for (const auto &[Captured, Member] : Captures)
      if (Member == Field)
        Variable = dyn_cast<VarDecl>(Captured);
    // (The captured object in the closure's names: of a capture by
    // reference, `Captured`; of a copy, its member.)
    CPlace Object;
    if (Field->getType()->isReferenceType()) {
      if (!Variable || Variable->isInitCapture())
        continue;
      Object.Root = ERoot::Captured;
      Object.setAnchor(referredByCapture(Closure, Variable));
    } else {
      Object.Root = ERoot::This;
      Object.Path.push_back({EStep::Field, Field, -1});
    }
    const unsigned Handle = Solver.interned(Object);
    const llvm::SaveAndRestore<bool> Seeding(bSeedingHandles, true);
    for (const auto &[Collection, Kind] : Sources) {
      addHandle(Handle,
                {Solver.interned(Collection), static_cast<EListReceiver>(Kind)},
                Made);
      bAny = true;
    }
  }
  return bAny;
}

const CXXRecordDecl *CVerification::capturedHandleClosure(
    const CInstruction &Made, unsigned Place, int Handle, bool &bIfStays) {
  bIfStays = false;
  const CClosureSeeds *Seeds = nullptr;
  auto Seeded = [&](const FieldDecl *Field) {
    const auto *Closure = dyn_cast<CXXRecordDecl>(Field->getParent());
    if (!Credits || !Closure || !Closure->isLambda())
      return false;
    const auto It = Credits->Seeds.find(Closure);
    if (It == Credits->Seeds.end())
      return false;
    Seeds = &It->second;
    return Seeds->Handles.contains(Field) &&
           !Seeds->HandlesPartial.contains(Field);
  };
  auto CaptureField = [&](unsigned Of) -> const FieldDecl * {
    const CPlace &Each = Solver.place(Of);
    const auto *Field =
        !Each.Path.empty() && Each.Path.back().Kind == EStep::Field
            ? dyn_cast_or_null<FieldDecl>(Each.Path.back().Declaration)
            : nullptr;
    const auto *Closure =
        Field ? dyn_cast<CXXRecordDecl>(Field->getParent()) : nullptr;
    return Closure && Closure->isLambda() ? Field : nullptr;
  };
  // (Bound by reference into a closure's capture.)
  if (Made.Op == EOp::Store && Made.Target.Kind == EOperand::Place &&
      !Made.Operands.empty() && Made.Operands[0].Kind == EOperand::Address &&
      Made.Operands[0].Id == Place &&
      static_cast<EStore>(Made.Kind) == EStore::Bind)
    if (const FieldDecl *Field = CaptureField(Made.Target.Id);
        Field && Field->getType()->isReferenceType() && Seeded(Field)) {
      bIfStays = true;
      return cast<CXXRecordDecl>(Field->getParent());
    }
  // (The closure object holding a copy of it used.)
  if (Handle >= 0 && static_cast<unsigned>(Handle) != Place &&
      Solver.parentOf(static_cast<unsigned>(Handle)) ==
          static_cast<int>(Place))
    if (const FieldDecl *Field = CaptureField(static_cast<unsigned>(Handle));
        Field && !Field->getType()->isReferenceType() && Seeded(Field))
      return cast<CXXRecordDecl>(Field->getParent());
  return nullptr;
}

void CVerification::addHandle(unsigned Place, CHandleOf Source,
                              const CInstruction &Made) {
  // The object made (~0u: \p Made's target): a handle followed where it is a
  // local's or a temporary's (not a closure's that leaves); made anywhere
  // else it is kept where it isn't followed (stored, returned).
  if (Place == ~0u) {
    if (Made.Target.Kind != EOperand::Place &&
        Made.Target.Kind != EOperand::Object &&
        Made.Target.Kind != EOperand::Address)
      return silent(ESilent::HandleNotKept, Made);
    Place = Made.Target.Id;
  }
  const CPlace &Object = Solver.place(Place);
  bool bFollowed = Object.Root == ERoot::Local ||
                   Object.Root == ERoot::Temporary || bSeedingHandles;
  if (bFollowed && Object.Root == ERoot::Temporary && !Object.Path.empty())
    if (const CXXRecordDecl *Closure =
            classOf(Object.Type.isNull() ? QualType() : Object.Type);
        Closure && Closure->isLambda())
      for (const LambdaExpr *Leaving : IR.Leaving)
        if (Leaving->getLambdaClass() &&
            Leaving->getLambdaClass()->getCanonicalDecl() ==
                Closure->getCanonicalDecl())
          bFollowed = false;
  // (Made where a function's result is: returned, Kept; anywhere else:
  // stored into memory, a view kept.)
  // (A copy into the capture of a closure that leaves, whose root is seeded
  // with it: followed into the closure's body, the general capture rule.)
  bool bIfStays = false;
  const CXXRecordDecl *Follows =
      bFollowed ? nullptr
                : capturedHandleClosure(Made, Solver.parentOf(Place) >= 0
                                                  ? static_cast<unsigned>(
                                                        Solver.parentOf(Place))
                                                  : Place,
                                        static_cast<int>(Place), bIfStays);
  const llvm::SaveAndRestore<const CXXRecordDecl *> FollowsInto(
      DeferredTo, Follows ? Follows : DeferredTo);
  const llvm::SaveAndRestore<bool> FollowsIfStays(
      bDeferredIfStays, Follows ? bIfStays : bDeferredIfStays);
  const llvm::SaveAndRestore<bool> FollowsInPlace(
      bDeferredInPlace, Follows ? false : bDeferredInPlace);
  if (!bFollowed) {
    // Kept in a member: that member (H9 with H2).
    const auto *Member =
        !Object.Path.empty() && Object.Path.back().Kind == EStep::Field
            ? dyn_cast_or_null<FieldDecl>(Object.Path.back().Declaration)
            : nullptr;
    const auto *Holder =
        Member ? dyn_cast<CXXRecordDecl>(Member->getParent()) : nullptr;
    const llvm::SaveAndRestore<const FieldDecl *> KeptIn(
        KeptHandleMember,
        Member && !(Holder && Holder->isLambda()) ? Member : nullptr);
    return entriesFinding(Made,
                          Object.Root == ERoot::ReturnSlot
                              ? EEntriesHow::Kept
                              : EEntriesHow::KeptView,
                          Source.Place, nullptr, entriesAt(Made, ~0u));
  }
  // (What made it a handle here: a use is of the handle only where one of
  // them reaches it, entriesHandleReaches.)
  if (auto &Makings = HandleMakings[Place]; !llvm::is_contained(Makings, &Made))
    Makings.push_back(&Made);
  auto &Sources = HandleSources[Place];
  // (Already a handle of that source: its uses were judged as one.)
  if (llvm::is_contained(Sources, Source))
    return handedOn();
  Sources.push_back(Source);
  // The objects that hold it (its parents): a use of one is a use of it.
  llvm::SmallVector<unsigned, 2> Holders;
  for (int Up = Solver.parentOf(Place); Up >= 0;
       Up = Solver.parentOf(static_cast<unsigned>(Up))) {
    auto &Held = HandleHolders[static_cast<unsigned>(Up)];
    if (!llvm::is_contained(Held, Place))
      Held.push_back(Place);
    Holders.push_back(static_cast<unsigned>(Up));
  }
  for (const unsigned Holder : Holders)
    if (const auto Found = HandleUses.find(Holder);
        Found != HandleUses.end()) {
      const auto Uses = Found->second;
      for (const auto &[User, Position] : Uses)
        entriesHandleUse(*User, Position, Source, Holder);
    }
  if (const auto Found = HandleAssigned.find(Place);
      Found != HandleAssigned.end()) {
    const auto Assigned = Found->second;
    for (const auto &[Into, Assigning] : Assigned)
      addHandle(Into, Source, *Assigning);
  }
  for (const auto *Map : {&HandleUses, &HandlePartUses})
    if (const auto Found = Map->find(Place); Found != Map->end()) {
      const auto Uses = Found->second;
      for (const auto &[User, Position] : Uses)
        entriesHandleUse(*User, Position, Source, Place);
    }
}

bool CVerification::entriesHandleReaches(const CInstruction &User,
                                         unsigned Place) {
  const CPlace &Handle = Solver.place(Place);
  if (Handle.Root != ERoot::Local || !Handle.Path.empty())
    return true;
  if (InstructionAt.empty())
    for (unsigned Block = 0; Block < IR.Blocks.size(); ++Block)
      for (unsigned Index = 0; Index < IR.Blocks[Block].Instructions.size();
           ++Index)
        InstructionAt[&IR.Blocks[Block].Instructions[Index]] = {Block, Index};
  const auto At = InstructionAt.find(&User);
  if (At == InstructionAt.end())
    return true;
  freshKeyIndex();
  llvm::ArrayRef<CReachingStore> All;
  if (const auto It = KeyWritesOf.find(Place); It != KeyWritesOf.end())
    All = It->second;
  llvm::SmallVector<const CInstruction *, 4> Writes;
  reachingIn(All, At->second, Writes);
  const auto &Makings = HandleMakings[Place];
  return Writes.empty() ||
         llvm::any_of(Writes, [&](const CInstruction *Write) {
           return Write == ReachingEntry || Write == ReachingAll ||
                  llvm::is_contained(Makings, Write);
         });
}

/// Whether an object of class \p Of is, or holds by value at some depth, an
/// object of \p Written's class, a base or a class derived from it: a handle
/// taken as \p Written (else what the solver joins a handle's place into).
static bool handleClassRelated(const CXXRecordDecl *Written,
                               const CXXRecordDecl *Of, int Depth) {
  if (!Of || !Of->hasDefinition() || Depth > 8)
    return true;
  Of = Of->getDefinition();
  if (Of->getCanonicalDecl() == Written->getCanonicalDecl() ||
      Of->isDerivedFrom(Written) || Written->isDerivedFrom(Of))
    return true;
  // (By value at any depth: its members, an anonymous union's included, and
  // its bases' members: an optional's storage.)
  for (const FieldDecl *Field : Of->fields())
    if (!Field->getType()->isReferenceType() &&
        !Field->getType()->isPointerType())
      if (const CXXRecordDecl *Held = classOf(Field->getType());
          Held && handleClassRelated(Written, Held, Depth + 1))
        return true;
  for (const CXXBaseSpecifier &Base : Of->bases())
    if (const CXXRecordDecl *Held = classOf(Base.getType());
        Held && handleClassRelated(Written, Held, Depth + 1))
      return true;
  return false;
}

void CVerification::entriesHandleUse(const CInstruction &Made,
                                     unsigned Position, CHandleOf Source,
                                     unsigned Place, int Handle) {
  // (A handle local assigned another object since every making that made
  // it one is no longer the handle there.)
  if (!entriesHandleReaches(Made, Place))
    return silent(ESilent::HandleReassigned, Made);
  // (Captured into a closure whose root is seeded with it: followed into the
  // closure's body, the general capture rule; by reference only when the
  // closure doesn't leave: the maker's object. The coordinator's decision on
  // captured classes, the eighth review's F2.)
  bool bIfStays = false;
  const CXXRecordDecl *Follows =
      capturedHandleClosure(Made, Place, Handle, bIfStays);
  const llvm::SaveAndRestore<const CXXRecordDecl *> FollowsInto(
      DeferredTo, Follows ? Follows : DeferredTo);
  const llvm::SaveAndRestore<bool> FollowsIfStays(
      bDeferredIfStays, Follows ? bIfStays : bDeferredIfStays);
  const llvm::SaveAndRestore<bool> FollowsInPlace(
      bDeferredInPlace, Follows ? false : bDeferredInPlace);
  const auto *Callee = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
  // The hidden `__begin` and `__end` of a range-based `for` (as the members
  // that never change take them, A6: stepped, compared and dereferenced by
  // the language only).
  auto RangeIterator = [&](const COperand &Operand) {
    if (Operand.Kind != EOperand::Place && Operand.Kind != EOperand::Object &&
        Operand.Kind != EOperand::Address)
      return false;
    const CPlace &Hidden = Solver.place(Operand.Id);
    return Hidden.Root == ERoot::Local && Hidden.Path.empty() &&
           IR.RangeLoopVariables.contains(
               Hidden.anchorDecl());
  };
  switch (Made.Op) {
  case EOp::Call:
  case EOp::Construct: {
    // What a range-based `for` makes its hidden iterators with, given the
    // range (a free or member `begin` or `end`): iterators of the same.
    if (RangeIterator(Made.Target))
      return addHandle(~0u, {Source.Place, EListReceiver::Iterator}, Made);
    // Given, as one of them, to what the language calls (a comparison); as
    // the object of a member function, judged by its fact (below): the loop
    // variable can be the iterator itself (an `operator*` giving it).
    if (RangeIterator({EOperand::Place, Place}) &&
        !(Made.Op == EOp::Call && Position == 0 && Method &&
          !isa<CXXConstructorDecl>(Method)))
      return silent(ESilent::RangeLoop, Made);
    // A copy or a move of it: another handle of the collection.
    if (Made.Op == EOp::Construct && Position == 0 &&
        isa_and_nonnull<CXXConstructorDecl>(Callee) &&
        cast<CXXConstructorDecl>(Callee)->isCopyOrMoveConstructor())
      return addHandle(~0u, Source, Made);
    // Assigned from by a copy or move assignment: the object assigned
    // becomes a handle (HandleAssigned, judged where it is), not a hand-out.
    if (Made.Op == EOp::Call && Position == 1 && Method &&
        Method->isImplicitObjectMemberFunction() &&
        (Method->isCopyAssignmentOperator() ||
         Method->isMoveAssignmentOperator()))
      return silent(ESilent::HandleCarried, Made);
    // Its object: what the call does as the handle it is (its fact as a
    // view or as an iterator).
    if (Made.Op == EOp::Call && Position == 0 && Method &&
        !isa<CXXConstructorDecl>(Method) &&
        (Method->isImplicitObjectMemberFunction() ||
         Method->isExplicitObjectMemberFunction())) {
      // Of an object of another class than the handle's own (neither it, a
      // base or a derived class, nor a class it holds by value, the handle a
      // wrapper holds): not the handle, but what the solver joins the
      // handle's place into, an object a function of the handle gave (a node
      // of an iterator's `operator CNode *`), judged where it was given.
      const CXXRecordDecl *Written = classOf(Made.ObjectType);
      const CXXRecordDecl *Own = classOf(Solver.placeType(Place));
      if (Written && Written->hasDefinition() && Own &&
          !handleClassRelated(Written, Own, 0))
        return silent(ESilent::NotTheHandle, Made);
      // A closure's call operator whose body is a root of its own (a lambda
      // not called in place, IR.Leaving): what its captures hold isn't
      // followed there, the handle is given to it (the review's B9:
      // `auto fRemove = [It] ...; fRemove();`).
      if (Method->getParent()->isLambda() &&
          Method->getOverloadedOperator() == OO_Call &&
          llvm::any_of(IR.Leaving, [&](const LambdaExpr *Leaving) {
            return Leaving->getLambdaClass() &&
                   Leaving->getLambdaClass()->getCanonicalDecl() ==
                       Method->getParent()->getCanonicalDecl();
          }))
        return entriesFinding(Made, EEntriesHow::Given, Source.Place, nullptr,
                              entriesAt(Made, Position));
      // (Its object's fact as the handle it is.)
      const auto *Fact = llvm::find_if(
          Made.ListEffects, [&](const CInstruction::CListFact &Each) {
            return Each.Operand == 0 && Each.Receiver == Source.Kind;
          });
      // A function of a class related to the handle's container (D3: nested
      // in it, its iterators, views, node class): its removing function is
      // the removal, what makes another iterator or view makes a handle,
      // everything else reads; an access gives the container's entry, no
      // view and no handle. By its fact as an iterator, then as the handle.
      if (const CXXRecordDecl *Container =
              relatedContainerKnown(Method->getParent(), Context);
          Container && classOf(Solver.placeType(Source.Place)) &&
          Container == classOf(Solver.placeType(Source.Place))
                           ->getCanonicalDecl()) {
        // (Its fact as the handle it is, else as an iterator.)
        const auto *AsIterator = llvm::find_if(
            Made.ListEffects, [&](const CInstruction::CListFact &Each) {
              return Each.Operand == 0 &&
                     Each.Receiver == EListReceiver::Iterator;
            });
        const EListEffect Effect = Fact != Made.ListEffects.end()
                                       ? Fact->Effect
                                   : AsIterator != Made.ListEffects.end()
                                       ? AsIterator->Effect
                                       : EListEffect::Harmless;
        switch (Effect) {
        case EListEffect::Consumes:
        case EListEffect::MovesElements:
        case EListEffect::Removes:
          return entriesFinding(Made, EEntriesHow::Removed, Source.Place,
                                nullptr, entriesAt(Made, Position));
        case EListEffect::MakesIterator:
          return addHandle(~0u, {Source.Place, EListReceiver::Iterator},
                           Made);
        case EListEffect::MakesView:
          return addHandle(~0u, {Source.Place, EListReceiver::View}, Made);
        // (What gives the collection itself, calls a callable it is given
        // or isn't seen (a virtual function): judged as of the handle, the
        // reporting side.)
        case EListEffect::IsCollection:
        case EListEffect::Virtual:
        case EListEffect::GivenCallable:
          return entriesFinding(Made, EEntriesHow::Away, Source.Place,
                                nullptr, entriesAt(Made, Position));
        // (An access to the entry, its key or its value: the entry.)
        case EListEffect::GivesUnfollowed:
        case EListEffect::ConstObject:
        case EListEffect::Lookup:
        case EListEffect::Adds:
        case EListEffect::MakesValue:
        case EListEffect::NotListed:
        case EListEffect::ElementAccess:
        case EListEffect::Harmless:
        case EListEffect::UnlinksEntry:
        case EListEffect::Copies:
          return silent(ESilent::RelatedClassReads, Made);
        }
        return silent(ESilent::RelatedClassReads, Made);
      }
      // (No fact: a call the lowering didn't classify, given away.)
      if (Fact == Made.ListEffects.end())
        return entriesFinding(Made, EEntriesHow::Away, Source.Place, nullptr,
                              entriesAt(Made, Position));
      switch (Fact->Effect) {
      case EListEffect::Consumes:
      case EListEffect::MovesElements:
      case EListEffect::Removes:
        return entriesFinding(Made, EEntriesHow::Removed, Source.Place,
                              nullptr, entriesAt(Made, Position));
      case EListEffect::MakesIterator:
        return addHandle(~0u, {Source.Place, EListReceiver::Iterator}, Made);
      case EListEffect::MakesView:
        return addHandle(~0u, {Source.Place, EListReceiver::View}, Made);
      // What gives the collection or what isn't followed: given away.
      case EListEffect::IsCollection:
      case EListEffect::GivesUnfollowed:
      case EListEffect::Virtual:
      case EListEffect::GivenCallable:
      case EListEffect::NotListed:
        return entriesFinding(Made, EEntriesHow::Away, Source.Place, nullptr,
                              entriesAt(Made, Position));
      case EListEffect::ConstObject:
      case EListEffect::Lookup:
      case EListEffect::Adds:
      case EListEffect::MakesValue:
      case EListEffect::ElementAccess:
      case EListEffect::Harmless:
      case EListEffect::UnlinksEntry:
      case EListEffect::Copies:
        return silent(ESilent::ListsHarmless, Made);
      }
      return silent(ESilent::ListsHarmless, Made);
    }
    // Given to a recognised move or forward: its result is the handle.
    if (listedMoveOrForward(Callee))
      return silent(ESilent::GivesBack, Made);
    // Swapped or exchanged by the recognised helpers (Replaced): of a swap,
    // the other object becomes the handle; of an exchange, what it returns.
    if (Made.Op == EOp::Call && Position < 32 &&
        ((Made.Replaced >> Position) & 1)) {
      if (Made.Target)
        addHandle(~0u, Source, Made);
      for (unsigned k = 0; k < Made.Operands.size() && k < 32; ++k)
        if (k != Position && ((Made.Replaced >> k) & 1)) {
          llvm::SmallVector<unsigned, 2> Places;
          llvm::DenseSet<unsigned> Seen;
          formPlaces(Made.Operands[k], Places, Seen);
          for (const unsigned Other : Places)
            addHandle(Other, Source, Made);
        }
      return silent(ESilent::HandleCarried, Made);
    }
    // Given to a function of the standard library that calls nothing it is
    // given (the lowering's fact: an algorithm like `std::distance` has no
    // collection to remove from): nothing, when what it returns can't refer
    // to it; else what it returns is the handle (`std::ref`, `std::tie`).
    if (Made.bStandardInert) {
      const QualType Result = Callee ? Callee->getReturnType() : QualType();
      if (!Result.isNull() &&
          (Result->isVoidType() || Result->isArithmeticType() ||
           Result->isEnumeralType() || Result->isNullPtrType()))
        return silent(ESilent::StandardInert, Made);
      if (Made.Target)
        addHandle(~0u, Source, Made);
      return silent(ESilent::HandleCarried, Made);
    }
    // A constructor of a local object given it: that object carries it (a
    // removal through it is judged where made).
    if (Made.Op == EOp::Construct && Made.Target.Kind == EOperand::Place) {
      const CPlace &Into = Solver.place(Made.Target.Id);
      if ((Into.Root == ERoot::Local || Into.Root == ERoot::Temporary) &&
          Into.Path.empty())
        return addHandle(Made.Target.Id, Source, Made);
    }
    // Given to any other function, by value or by reference, const or not,
    // with or without a body: a hand-out (a copy made of it there can remove
    // anywhere).
    // (What its parameter takes it as: a scalar, `Iter->f_Key()`, or an
    // object that neither is nor holds one of the handle's class, a part of
    // it the solver joins the handle's place into, `Address.m_URL` of `auto
    // &Address = ListenEntry.f_Key()`, is not the handle; a member function of
    // the handle's own class given it, `Copy == Listed`, is its own code, as
    // the lists say of a container's own functions given a key.)
    {
      const unsigned Shift = Made.Op == EOp::Call && Method &&
                                     Method->isImplicitObjectMemberFunction()
                                 ? 1
                                 : 0;
      const CXXRecordDecl *Own = classOf(Solver.placeType(
          Handle >= 0 ? static_cast<unsigned>(Handle) : Place));
      if (Own && Own->hasDefinition() && Method && !isa<CXXConstructorDecl>(Method) &&
          Method->getParent()->hasDefinition() &&
          handleClassRelated(Method->getParent(), Own, 0) &&
          handleClassRelated(Own, Method->getParent(), 0))
        return silent(ESilent::HandleOwnCode, Made);
      if (Callee && Own && Own->hasDefinition() && Position >= Shift &&
          Position - Shift < Callee->getNumParams()) {
        QualType Type = Callee->getParamDecl(Position - Shift)
                            ->getType()
                            .getNonReferenceType();
        if (Type->isPointerType())
          Type = Type->getPointeeType();
        if (!Type->isDependentType()) {
          const CXXRecordDecl *Taken = classOf(Type);
          if (!Taken || (Taken->hasDefinition() &&
                         !handleClassRelated(Own, Taken, 0)))
            return silent(ESilent::NotTheHandle, Made);
        }
      }
    }
    // (In a constructor or destructor a handle given by value, or to a
    // function whose body isn't seen, may be kept past it: given away.
    // One given by reference to a body
    // that is seen is used there, while the object is made.)
    bool bMayKeep = !Callee || !Callee->hasBody();
    if (!bMayKeep) {
      const unsigned Shift = Made.Op == EOp::Call && Method &&
                                     Method->isImplicitObjectMemberFunction()
                                 ? 1
                                 : 0;
      bMayKeep = Position < Shift || Position - Shift >= Callee->getNumParams() ||
                 !Callee->getParamDecl(Position - Shift)
                      ->getType()
                      ->isReferenceType();
    }
    return entriesFinding(Made,
                          madeClass() && bMayKeep ? EEntriesHow::Kept
                                                  : EEntriesHow::Given,
                          Source.Place, nullptr, entriesAt(Made, Position));
  }
  case EOp::Store: {
    // Copied whole into an object: another handle there.
    if (Made.Operands[0].Kind == EOperand::Object)
      return addHandle(~0u, Source, Made);
    // Its address kept in a local the solver keeps exact (a variable, a
    // local array's element): followed through it; anywhere else, kept.
    if (Made.Target.Kind == EOperand::Place &&
        Solver.isExact(Made.Target.Id)) {
      const CPlace &Into = Solver.place(Made.Target.Id);
      if ((Into.Root == ERoot::Local || Into.Root == ERoot::Temporary) &&
          llvm::all_of(Into.Path, [](const CStep &Step) {
            return Step.Kind == EStep::Element;
          }))
        return silent(ESilent::StoreFollowed, Made);
    }
    return entriesFinding(Made, EEntriesHow::KeptView, Source.Place, nullptr,
                          entriesAt(Made, Position));
  }
  // Returned, converted to an integer or other bytes: kept; what can't be
  // told: given away.
  case EOp::Ret:
    // (A number returned, what the solver joins a call's arguments into,
    // `std::distance(It, It)`'s, is no handle.)
    if (const auto *Function = dyn_cast_or_null<FunctionDecl>(IR.Owner);
        Function && Function->getReturnType()->isScalarType() &&
        !Function->getReturnType()->isPointerType())
      return silent(ESilent::HandleNotKept, Made);
    return entriesFinding(Made, EEntriesHow::Kept, Source.Place, nullptr,
                          entriesAt(Made, Position));
  case EOp::Pointer:
    return entriesFinding(Made, EEntriesHow::Kept, Source.Place, nullptr,
                          entriesAt(Made, Position));
  case EOp::Unknown:
    return entriesFinding(Made, EEntriesHow::Away, Source.Place, nullptr,
                          entriesAt(Made, Position));
  case EOp::Field:
  case EOp::Base:
  case EOp::Element:
  case EOp::Deref:
  case EOp::Addr:
  case EOp::Load:
  case EOp::PtrAdd:
  case EOp::Compute:
  case EOp::Move:
  case EOp::MkClosure:
  case EOp::Suspend:
  case EOp::Coret:
  case EOp::RampRet:
  case EOp::Throw:
  case EOp::InitDone:
  case EOp::Decl:
  case EOp::Ends:
  case EOp::EndLife:
  case EOp::Unwound:
  case EOp::Param:
  case EOp::CatchParam:
  case EOp::FormFn:
  case EOp::Default:
  case EOp::Point:
    return silent(ESilent::FollowedValue, Made);
  }
}

void CVerification::verifyRemoval(unsigned iBlock, unsigned iIndex,
                                  const FieldDecl *Member,
                                  bool bThroughMoves) {
  // The object whose member \p Operand names: an operand that is that
  // member (the object of a member function, what a function is given).
  auto ObjectOf = [&](const COperand &Operand) -> std::optional<CAccess> {
    std::optional<CAccess> Each = accessOf(Operand);
    if (!Each)
      return std::nullopt;
    if (!Each->Steps.empty() &&
        std::get<0>(Each->Steps.back()) == CAccess::Addr)
      Each->Steps.pop_back();
    // The member seen as a class it derives from, the object of a
    // removing function it inherits, `TCSet`'s `f_Remove` of `TCMap`.
    while (!Each->Steps.empty() &&
           std::get<0>(Each->Steps.back()) ==
               static_cast<int>(EStep::Base))
      Each->Steps.pop_back();
    if (Each->Steps.empty() ||
        std::get<0>(Each->Steps.back()) != static_cast<int>(EStep::Field) ||
        std::get<1>(Each->Steps.back()) != Member)
      return std::nullopt;
    Each->Steps.pop_back();
    return Each;
  };
  // (Of the phase rows' events, \p bThroughMoves: an operand a recognised
  // move or forward gave is what that call was given, `fg_Move(X.m_Set)`.)
  // The removal is then the move's call, where the member is given: what
  // runs between it and the instruction that binds what it gives is the
  // move's own. (Only a move of the member itself: an element moved into
  // an insertion, `X.m_Vector.f_Insert(fg_Move(Local))`, isn't.)
  const CInstruction *Binds = &IR.Blocks[iBlock].Instructions[iIndex];
  const CInstruction *Moved = nullptr;
  if (bThroughMoves) {
    const auto &Operands = IR.Blocks[iBlock].Instructions[iIndex].Operands;
    const auto *Through =
        llvm::find_if(Operands, [&](const COperand &Operand) {
          // (Past the address or the dereference of the call's result: what
          // they are of is their Target, as accessOf reads it.)
          const CInstruction *Value = definition(Operand);
          for (int Depth = 0;
               Value && Depth < 4 &&
               (Value->Op == EOp::Addr || Value->Op == EOp::Deref);
               ++Depth)
            Value = definition(stepBase(*Value));
          const auto *Callee =
              Value ? dyn_cast_or_null<FunctionDecl>(Value->Declaration)
                    : nullptr;
          if (Value && Value->Op == EOp::Call &&
              listedMoveOrForward(Callee) &&
              llvm::any_of(Value->Operands, [&](const COperand &Given) {
                return ObjectOf(Given).has_value();
              }))
            Moved = Value;
          return Moved != nullptr;
        });
    (void)Through;
  }
  if (Moved)
    for (unsigned b = 0; b < IR.Blocks.size(); ++b)
      if (!IR.Blocks[b].Instructions.empty() &&
          Moved >= &IR.Blocks[b].Instructions.front() &&
          Moved <= &IR.Blocks[b].Instructions.back()) {
        iBlock = b;
        iIndex =
            static_cast<unsigned>(Moved - &IR.Blocks[b].Instructions.front());
      }
  const CInstruction &Made = IR.Blocks[iBlock].Instructions[iIndex];
  // The object whose member it removes from (of the operands that name
  // that member; several different ones: not one).
  std::optional<CAccess> Object;
  bool bSeveral = false;
  for (const COperand &Operand : Made.Operands)
    if (std::optional<CAccess> Each = ObjectOf(Operand)) {
      if (Object && !(*Object == *Each))
        bSeveral = true;
      Object = std::move(*Each);
    }
  CurrentBlock = iBlock;
  CurrentIndex = iIndex;
  for (const FieldDecl *Pointer : entryClearedPointers(Member)) {
    if (Object && !bSeveral &&
        removalCleared(iBlock, iIndex, *Object, Member, Pointer,
                       Moved ? Binds : nullptr)) {
      silent(ESilent::ClearedAtRemoval, Made);
      continue;
    }
    // (Each finding once.)
    if (!Done.insert({iBlock, iIndex, ~3u, Pointer}).second) {
      handedOn();
      continue;
    }
    {
      const NamedDecl *Where = nullptr;
      unsigned WhereKind = 0;
      fixedWhere(Made, Where, WhereKind);
      CRowFinding Finding;
      Finding.Kind = CRowFinding::EKind::Unfollowed;
      Finding.Annotation = EAnnotation::ActorEntryCleared;
      Finding.At = Made.Source;
      Finding.Anchor = Made.Anchor;
      Finding.Declared = Pointer;
      Finding.Parameter = Member;
      Finding.Where = Where;
      Finding.WhereKind = WhereKind;
      Report(Finding);
    }
  }
}

bool CVerification::removalCleared(unsigned iBlock, unsigned iIndex,
                                   const CAccess &Object,
                                   const FieldDecl *Member,
                                   const FieldDecl *Pointer,
                                   const CInstruction *Binds) {
  const CInstruction &Removal = IR.Blocks[iBlock].Instructions[iIndex];
  // (A pointer's slot on the object: past the anonymous struct or union
  // members it is declared in, the same member, NY9.)
  auto SlotOf = [&](const FieldDecl *Each) {
    CAccess Named = Object;
    llvm::SmallVector<const FieldDecl *, 2> Anonymous;
    namedClassOf(Each, &Anonymous);
    for (const FieldDecl *Step : Anonymous)
      Named.Steps.push_back({static_cast<int>(EStep::Field), Step, -1});
    Named.Steps.push_back({static_cast<int>(EStep::Field), Each, -1});
    return Named;
  };
  const CAccess Slot = SlotOf(Pointer);
  auto IsSlot = [&](const COperand &Operand) {
    const std::optional<CAccess> Each = accessOf(Operand);
    return Each && *Each == Slot;
  };
  // The removed entry, for a removal of ONE entry: an argument given to a
  // parameter declared a pointer or a reference to Member's element type
  // that is (past the conversions that keep designating it, `&*`) a load of
  // a local, the entry's pointer or the reference bound to it.
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Removal.Declaration);
  std::optional<unsigned> Entry;
  auto LocalLoaded = [&](const COperand &Operand) -> std::optional<unsigned> {
    std::optional<CAccess> Each = accessOf(Operand);
    if (!Each)
      return std::nullopt;
    if (!Each->Steps.empty() &&
        std::get<0>(Each->Steps.back()) == CAccess::Addr) {
      Each->Steps.pop_back();
      if (Each->Steps.empty() ||
          std::get<0>(Each->Steps.back()) != CAccess::Deref)
        return std::nullopt;
      Each->Steps.pop_back();
    }
    if (Each->Root != ERoot::Local || Each->Steps.size() != 1 ||
        std::get<0>(Each->Steps.back()) != CAccess::Load ||
        Each->Slots.size() != 1)
      return std::nullopt;
    return Each->Slots.front();
  };
  if (Method && Removal.Op == EOp::Call && !Method->isStatic() &&
      Removal.Operands.size() == Method->getNumParams() + 1)
    for (unsigned i = 0; i < Method->getNumParams(); ++i) {
      const QualType Parameter = Method->getParamDecl(i)->getType();
      const QualType Referent =
          Parameter->isPointerType() ? Parameter->getPointeeType()
          : Parameter->isReferenceType() ? Parameter.getNonReferenceType()
                                         : QualType();
      if (Referent.isNull() ||
          !isElementTypeOf(Referent.getUnqualifiedType(), Member->getType(),
                           Context))
        continue;
      if (const std::optional<unsigned> Local =
              LocalLoaded(Removal.Operands[i + 1]))
        Entry = Local;
      break;
    }
  // What is disturbed between a clearing (or a test) and the removal, or
  // between the removal and a clearing after it: a suspension; any call,
  // construction or code the IR doesn't lower (it can run other code of the
  // actor, which can set the pointer or read it); a store into anything
  // but a local (it can be the pointer), unless into a member of a number or
  // enumeration type reached by its name (the definition's list; not one of
  // a union that holds the pointer, which writes the pointer's storage);
  // the end of an object whose destructor isn't trivial. A construction or the
  // end of an object of Member's own class (a value a removal assigns, `Member = {}`,
  // and its temporary's end) runs the collection's own code, trusted as its
  // accessors are. The clearing of another pointer declared so of Member on
  // the same object, `X.m_pSecond = nullptr`, is the same condition, of
  // that pointer.
  const CXXRecordDecl *MemberClass =
      Member->getType()->getAsCXXRecordDecl();
  // Of Member's class (or a class it derives from), or of its element type,
  // which the collection's own functions construct and end: an element given
  // to an insertion, `m_Items.f_Insert(CState{})`, and its temporary's end.
  auto OfMemberClass = [&](const CXXRecordDecl *Class) {
    if (!Class || !MemberClass)
      return false;
    Class = Class->getCanonicalDecl();
    if (Class == MemberClass->getCanonicalDecl() ||
        (MemberClass->hasDefinition() &&
         MemberClass->getDefinition()->isDerivedFrom(Class)))
      return true;
    return isElementTypeOf(Context.getCanonicalTagType(Class),
                           Member->getType(), Context);
  };
  // The element the removal (an insertion) is given in a temporary,
  // `f_Insert(CState{...})`: what is constructed or default-initialized in a
  // member of that temporary (a member of the element's class) is the
  // element's making, which the collection does as part of the insertion.
  llvm::SmallVector<CAccess, 2> GivenTemporaries;
  for (unsigned i = 1; i < Removal.Operands.size(); ++i)
    if (std::optional<CAccess> Each = accessOf(Removal.Operands[i]);
        Each && Each->Root == ERoot::Temporary)
      GivenTemporaries.push_back(std::move(*Each));
  auto MakesElement = [&](const CInstruction &Each) {
    const std::optional<CAccess> Into = accessOf(Each.Target);
    if (!Into || Into->Root != ERoot::Temporary || Into->Steps.empty() ||
        std::get<0>(Into->Steps.front()) != static_cast<int>(EStep::Field))
      return false;
    const auto *Field =
        dyn_cast_or_null<FieldDecl>(std::get<1>(Into->Steps.front()));
    return Field &&
           OfMemberClass(dyn_cast<CXXRecordDecl>(Field->getParent())) &&
           llvm::any_of(GivenTemporaries, [&](const CAccess &Given) {
             return Given.Anchor == Into->Anchor &&
                    Given.Context == Into->Context;
           });
  };
  // A call that runs no code of the actor's: a move or forward function, a
  // cast by its name; or a function of Member's own class called on X's
  // Member that no list names as removing (RemovingMethods), given no
  // callable: a lookup, `X.Member.f_FindEqual(Key)`, runs the collection's
  // own code, trusted as its accessors are (the lists' trust).
  auto RunsNoCode = [&](const CInstruction &Each) {
    const auto *Function = dyn_cast_or_null<FunctionDecl>(Each.Declaration);
    if (!Function)
      return false;
    if (Function->getIdentifier() &&
        isMoveOrForwardFunction(Function->getName()) &&
        Each.Operands.size() == 1)
      return true;
    // By name, what RemovingMethods doesn't name; of the operators, the
    // lookups and insertions `operator[]` and `operator()`, `X.Member[Key]`
    // (the list knowledge's own facts, ListEffects:
    // isRemovingName, isLookupOperator).
    const auto *Method = dyn_cast<CXXMethodDecl>(Function);
    if (!Method || Method->isStatic() || Each.Operands.empty() ||
        !OfMemberClass(Method->getParent()) ||
        (Method->getIdentifier()
             ? isRemovingName(Method, vocabulary().RemovingMethods.names())
             : !isLookupOperator(Method->getOverloadedOperator())))
      return false;
    for (const ParmVarDecl *Parameter : Method->parameters()) {
      const QualType Type = Parameter->getType().getNonReferenceType();
      const CXXRecordDecl *Record = Type->getAsCXXRecordDecl();
      if (Type->isFunctionPointerType() || Type->isTemplateTypeParmType() ||
          (Record && Record->hasDefinition() &&
           (Record->isLambda() ||
            llvm::any_of(Record->getDefinition()->methods(),
                         [](const CXXMethodDecl *Each) {
                           return Each->getOverloadedOperator() == OO_Call;
                         }))))
        return false;
    }
    std::optional<CAccess> On = accessOf(Each.Operands[0]);
    if (!On)
      return false;
    if (!On->Steps.empty() && std::get<0>(On->Steps.back()) == CAccess::Addr)
      On->Steps.pop_back();
    while (!On->Steps.empty() &&
           std::get<0>(On->Steps.back()) == static_cast<int>(EStep::Base))
      On->Steps.pop_back();
    CAccess Named = Object;
    Named.Steps.push_back({static_cast<int>(EStep::Field), Member, -1});
    return *On == Named;
  };
  auto ClearsAnother = [&](const CInstruction &Each) {
    if (Each.Op != EOp::Store || Each.Operands.size() != 1 ||
        Each.Operands[0].Kind != EOperand::Null)
      return false;
    const std::optional<CAccess> Into = accessOf(Each.Target);
    if (!Into)
      return false;
    return llvm::any_of(entryClearedPointers(Member),
                        [&](const FieldDecl *Other) {
                          return Other != Pointer && *Into == SlotOf(Other);
                        });
  };
  auto Disturbs = [&](const CInstruction &Each) {
    if ((Each.Op == EOp::Construct || Each.Op == EOp::Default) &&
        MakesElement(Each))
      return false;
    switch (Each.Op) {
    case EOp::Construct:
      if (const auto *Constructor =
              dyn_cast_or_null<CXXConstructorDecl>(Each.Declaration);
          Constructor && OfMemberClass(Constructor->getParent()))
        return false;
      return true;
    case EOp::Call:
      return !RunsNoCode(Each);
    // A default member initializer of such a class, or a default argument of
    // its function, is that class's own code.
    case EOp::Default:
      if (const auto *Field = dyn_cast_or_null<FieldDecl>(Each.Declaration);
          Field && OfMemberClass(dyn_cast<CXXRecordDecl>(Field->getParent())))
        return false;
      if (const auto *Parameter =
              dyn_cast_or_null<ParmVarDecl>(Each.Declaration))
        if (const auto *Method =
                dyn_cast<CXXMethodDecl>(Parameter->getDeclContext());
            Method && OfMemberClass(Method->getParent()))
          return false;
      return true;
    case EOp::Suspend:
    case EOp::Unknown:
    case EOp::Throw:
    case EOp::Ret:
    case EOp::Coret:
    case EOp::RampRet:
      return true;
    case EOp::Store: {
      if (ClearsAnother(Each))
        return false;
      const std::optional<CAccess> Into = accessOf(Each.Target);
      // The member stored into, also of an object reached through what the
      // access can't name, an element a lookup gives, `X.Member[Key].m_Value
      // = 1`.
      const FieldDecl *Stored = nullptr;
      if (Into && !Into->Steps.empty() &&
          std::get<0>(Into->Steps.back()) == static_cast<int>(EStep::Field))
        Stored = dyn_cast_or_null<FieldDecl>(std::get<1>(Into->Steps.back()));
      else if (const CInstruction *Made = !Into && Each.Target.Kind ==
                                                       EOperand::Register
                                              ? definition(Each.Target)
                                              : nullptr;
               Made && Made->Op == EOp::Field)
        Stored = dyn_cast_or_null<FieldDecl>(Made->Declaration);
      // (Not a member of a union whose storage the pointer overlaps: it
      // writes the pointer's storage.)
      if (Stored &&
          (Stored->getType()->isArithmeticType() ||
           Stored->getType()->isEnumeralType()) &&
          !overlapsInUnion(Stored, Pointer))
        return false;
      // A local or a temporary (an element made for an insertion,
      // `f_Insert(CState{})`), which can't be the pointer, unless reached
      // through what is stored in it.
      return !Into ||
             (Into->Root != ERoot::Local && Into->Root != ERoot::Temporary) ||
             llvm::any_of(Into->Steps, [](const auto &Step) {
               return std::get<0>(Step) == CAccess::Deref ||
                      std::get<0>(Step) == CAccess::Load;
             });
    }
    case EOp::Ends:
      return llvm::any_of(Each.Ends, [&](const CEnd &End) {
        const auto *Destructor =
            dyn_cast_or_null<CXXDestructorDecl>(End.Destructor);
        return End.Destructor &&
               !(Destructor && (Destructor->isTrivial() ||
                                OfMemberClass(Destructor->getParent())));
      });
    case EOp::Field:
    case EOp::Base:
    case EOp::Element:
    case EOp::Deref:
    case EOp::Addr:
    case EOp::Load:
    case EOp::Pointer:
    case EOp::PtrAdd:
    case EOp::Compute:
    case EOp::Move:
    case EOp::MkClosure:
    case EOp::InitDone:
    case EOp::Decl:
    case EOp::Unwound:
    case EOp::EndLife:
    case EOp::Param:
    case EOp::CatchParam:
    case EOp::FormFn:
    case EOp::Point:
      return false;
    }
    return true;
  };
  // A store of null into the pointer of the same object: the clearing.
  auto Clears = [&](const CInstruction &Each) {
    return Each.Op == EOp::Store && Each.Operands.size() == 1 &&
           Each.Operands[0].Kind == EOperand::Null && IsSlot(Each.Target);
  };
  // A write of a slot the object is reached through, or of the removed
  // entry's local.
  auto Writes = [&](const CInstruction &Each, unsigned Local) {
    if (Each.Op != EOp::Store && Each.Op != EOp::Decl)
      return false;
    return Each.Target.Kind == EOperand::Place &&
           (Each.Target.Id == Local ||
            llvm::is_contained(Object.Slots, Each.Target.Id) ||
            llvm::is_contained(Slot.Slots, Each.Target.Id));
  };
  // (c1, c2) Before the removal, on every way to it: the pointer was set to
  // null, or a test found it isn't the removed entry, with nothing between
  // that disturbs (a forward must-analysis; on each way: Cleared, or Tested
  // (cleared, or found not to be the entry, whose local is unchanged
  // since), or None; the meet is the least).
  {
    const unsigned NoLocal = ~0u;
    const unsigned Local = Entry ? *Entry : NoLocal;
    enum class EClear : uint8_t { None, Tested, Cleared };
    std::vector<EClear> In(IR.Blocks.size(), EClear::Cleared);
    std::vector<bool> Reached(IR.Blocks.size(), false);
    In[0] = EClear::None;
    Reached[0] = true;
    auto Step = [&](EClear &S, const CInstruction &Each) {
      if (Clears(Each)) {
        S = EClear::Cleared;
        return;
      }
      if (Disturbs(Each) || Writes(Each, NoLocal) ||
          (Each.Op == EOp::Store && IsSlot(Each.Target))) {
        S = EClear::None;
        return;
      }
      if (Writes(Each, Local) && S == EClear::Tested)
        S = EClear::None;
    };
    // The test on the edge out of a block that ends in a branch: on its
    // way where the condition says the pointer isn't the removed entry
    // (`P == E` false, `P != E` true, through `!`), when the comparison
    // and its loads are in that block with nothing after them that
    // disturbs or writes either.
    auto Tested = [&](unsigned iFrom, bool bTrue) {
      const CBlock &From = IR.Blocks[iFrom];
      if (!Entry || From.Terminator != ETerminator::Branch)
        return false;
      COperand Condition = From.Condition;
      bool bWay = bTrue;
      const CInstruction *Compare = nullptr;
      for (int Depth = 0; Depth < 8; ++Depth) {
        const CInstruction *Made = definition(Condition);
        if (!Made || Made->Op != EOp::Compute || Made->Operands.empty())
          return false;
        if (static_cast<ECompute>(Made->Kind) == ECompute::Not) {
          bWay = !bWay;
          Condition = Made->Operands[0];
          continue;
        }
        Compare = Made;
        break;
      }
      if (!Compare || Compare->Operands.size() != 2)
        return false;
      const ECompute Kind = static_cast<ECompute>(Compare->Kind);
      if (!((Kind == ECompute::Equal && !bWay) ||
            (Kind == ECompute::NotEqual && bWay)))
        return false;
      // One side a load of the pointer, the other the removed entry's.
      auto LoadsSlot = [&](const COperand &Operand) {
        std::optional<CAccess> Each = accessOf(Operand);
        if (!Each || Each->Steps.empty() ||
            std::get<0>(Each->Steps.back()) != CAccess::Load)
          return false;
        Each->Steps.pop_back();
        return *Each == Slot;
      };
      const bool bOrder = LoadsSlot(Compare->Operands[0]) &&
                          LocalLoaded(Compare->Operands[1]) == Entry;
      const bool bSwapped = LoadsSlot(Compare->Operands[1]) &&
                            LocalLoaded(Compare->Operands[0]) == Entry;
      if (!bOrder && !bSwapped)
        return false;
      // Everything after the first instruction of the comparison (its own
      // and its operands', defined in this block) to the branch.
      unsigned First = From.Instructions.size();
      for (unsigned i = 0; i < From.Instructions.size(); ++i)
        if (&From.Instructions[i] == Compare)
          First = i;
      if (First == From.Instructions.size())
        return false;
      for (int Back = 0; Back < 16 && First > 0; ++Back) {
        const CInstruction &Before = From.Instructions[First - 1];
        if (Before.Op == EOp::Load || Before.Op == EOp::Deref ||
            Before.Op == EOp::Addr || Before.Op == EOp::Field ||
            Before.Op == EOp::Base || Before.Op == EOp::Pointer)
          --First;
        else
          break;
      }
      for (unsigned i = First; i < From.Instructions.size(); ++i) {
        const CInstruction &Each = From.Instructions[i];
        if (Disturbs(Each) || Writes(Each, Local) ||
            (Each.Op == EOp::Store && IsSlot(Each.Target)))
          return false;
      }
      return true;
    };
    // To a fixpoint: a block's state only falls.
    for (bool bChanged = true; bChanged;) {
      bChanged = false;
      for (unsigned iFrom = 0; iFrom < IR.Blocks.size(); ++iFrom) {
        if (!Reached[iFrom])
          continue;
        EClear S = In[iFrom];
        for (const CInstruction &Each : IR.Blocks[iFrom].Instructions)
          Step(S, Each);
        const CBlock &From = IR.Blocks[iFrom];
        for (unsigned e = 0; e < From.Successors.size(); ++e) {
          EClear Out = S;
          if (From.Successors[e].Kind != EEdge::Normal)
            Out = EClear::None;
          else if (From.Terminator == ETerminator::Branch && e < 2 &&
                   Out == EClear::None && Tested(iFrom, e == 0))
            Out = EClear::Tested;
          const unsigned To = From.Successors[e].Block;
          const EClear Now =
              Reached[To] ? std::min(In[To], Out) : Out;
          if (!Reached[To] || Now != In[To]) {
            In[To] = Now;
            Reached[To] = true;
            bChanged = true;
          }
        }
      }
    }
    EClear S = In[iBlock];
    for (unsigned i = 0; i < iIndex; ++i)
      Step(S, IR.Blocks[iBlock].Instructions[i]);
    if (S == EClear::Cleared || (Entry && S == EClear::Tested))
      return true;
  }
  // (c1 after) From the removal on every way, the pointer set to null
  // before anything that disturbs, reads it or leaves the function: a walk
  // of the ways out of the removal (not its own exceptional way: it didn't
  // remove; of a removal through a move, nor that of the instruction that
  // binds what the move gives, \p Binds).
  llvm::DenseSet<std::pair<unsigned, unsigned>> Seen;
  llvm::SmallVector<std::pair<unsigned, unsigned>, 8> Work;
  auto Next = [&](unsigned iFrom, unsigned iAt, bool bOwn) {
    const CBlock &From = IR.Blocks[iFrom];
    if (iAt < From.Instructions.size()) {
      Work.push_back({iFrom, iAt});
      return true;
    }
    // A block that ends returning or leaving: the pointer still points to
    // what was removed.
    if (From.Successors.empty())
      return false;
    for (const CEdge &Edge : From.Successors) {
      if (bOwn && Edge.Kind != EEdge::Normal)
        continue;
      Work.push_back({Edge.Block, 0});
    }
    return true;
  };
  // A test of the pointer for null that ends the block of its load (`if
  // (P)`, `if (P != nullptr)`, through `!`), with nothing after the load that
  // disturbs or writes: the index of the way where it isn't null (on the
  // other it is null: cleared already), or none.
  auto NullTest = [&](unsigned iAt, unsigned jAt) -> std::optional<unsigned> {
    const CBlock &In = IR.Blocks[iAt];
    if (In.Terminator != ETerminator::Branch || In.Successors.size() != 2 ||
        In.Successors[0].Kind != EEdge::Normal ||
        In.Successors[1].Kind != EEdge::Normal)
      return std::nullopt;
    const CInstruction *Load = &In.Instructions[jAt];
    COperand Condition = In.Condition;
    // (Whether the condition holding says the pointer isn't null.)
    bool bNotNull = true;
    for (int Depth = 0; Depth < 8; ++Depth) {
      const CInstruction *Made = definition(Condition);
      if (!Made || Made->Op != EOp::Compute || Made->Operands.empty())
        return std::nullopt;
      const ECompute Kind = static_cast<ECompute>(Made->Kind);
      if (Kind == ECompute::Not) {
        bNotNull = !bNotNull;
        Condition = Made->Operands[0];
        continue;
      }
      bool bTested = false;
      if (Kind == ECompute::Truth && Made->Operands.size() == 1)
        bTested = definition(Made->Operands[0]) == Load;
      else if ((Kind == ECompute::Equal || Kind == ECompute::NotEqual) &&
               Made->Operands.size() == 2)
        for (const unsigned Side : {0u, 1u})
          if (definition(Made->Operands[Side]) == Load &&
              Made->Operands[1 - Side].Kind == EOperand::Null)
            bTested = true;
      if (!bTested)
        return std::nullopt;
      if (Kind == ECompute::Equal)
        bNotNull = !bNotNull;
      for (unsigned i = jAt + 1; i < In.Instructions.size(); ++i) {
        const CInstruction &After = In.Instructions[i];
        if (Disturbs(After) || Writes(After, ~0u) ||
            (After.Op == EOp::Store && IsSlot(After.Target)))
          return std::nullopt;
      }
      return bNotNull ? 0u : 1u;
    }
    return std::nullopt;
  };
  if (!Next(iBlock, iIndex + 1, true))
    return false;
  while (!Work.empty()) {
    const auto [iAt, jAt] = Work.pop_back_val();
    if (!Seen.insert({iAt, jAt}).second)
      continue;
    const CBlock &At = IR.Blocks[iAt];
    if (jAt >= At.Instructions.size()) {
      if (!Next(iAt, jAt, false))
        return false;
      continue;
    }
    const CInstruction &Each = At.Instructions[jAt];
    if (Clears(Each))
      continue;
    if (Each.Op == EOp::Load && IsSlot(Each.Target))
      if (const std::optional<unsigned> NotNull = NullTest(iAt, jAt)) {
        Work.push_back({At.Successors[*NotNull].Block, 0});
        continue;
      }
    if (Disturbs(Each) || Writes(Each, ~0u) ||
        (Each.Op == EOp::Store && IsSlot(Each.Target)) ||
        (Each.Op == EOp::Load && IsSlot(Each.Target)))
      return false;
    if (!Next(iAt, jAt + 1, &Each == Binds))
      return false;
  }
  return true;
}

bool CVerification::fixedThis(const COperand &Operand,
                              llvm::DenseSet<unsigned> &Seen) {
  auto IsThis = [&](unsigned Place) {
    const CPlace &Made = Solver.place(Place);
    return Made.Root == ERoot::This &&
           llvm::all_of(Made.Path, [](const CStep &Step) {
             return Step.Kind == EStep::Base;
           });
  };
  switch (Operand.Kind) {
  case EOperand::Place:
  case EOperand::Address:
  case EOperand::Object:
    return IsThis(Operand.Id);
  case EOperand::Register:
    break;
  case EOperand::None:
  case EOperand::Null:
  case EOperand::Function:
  case EOperand::Number:
  case EOperand::Unknown:
    return false;
  }
  if (!Seen.insert(Operand.Id).second)
    return false;
  const auto It = Definitions.find(Operand.Id);
  if (It == Definitions.end())
    return false;
  for (const auto &[Block, Index] : It->second) {
    const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
    bool bThis = false;
    switch (Made.Op) {
    case EOp::Deref:
    case EOp::Addr:
    case EOp::Base:
      bThis = fixedThis(Made.Target, Seen);
      break;
    case EOp::Pointer:
      bThis = (static_cast<EPointer>(Made.Kind) == EPointer::Base ||
               static_cast<EPointer>(Made.Kind) == EPointer::Derived ||
               static_cast<EPointer>(Made.Kind) == EPointer::Const) &&
              fixedThis(Made.Operands.empty() ? Made.Target : Made.Operands[0],
                        Seen);
      break;
    case EOp::Move:
      bThis = !Made.Operands.empty() &&
              llvm::all_of(Made.Operands, [&](const COperand &Arm) {
                return fixedThis(Arm, Seen);
              });
      break;
    case EOp::Load:
      // A local the lowering names, made from `this`.
      if (Made.Target.Kind == EOperand::Place &&
          IR.PeeledLocals.contains(Made.Target.Id))
        if (const auto Found = FixedInitializers.find(Made.Target.Id);
            Found != FixedInitializers.end())
          bThis = llvm::all_of(Found->second, [&](const CInstruction *Store) {
            return fixedThis(Store->Operands[0], Seen);
          });
      break;
    default:
      break;
    }
    if (!bThis)
      return false;
  }
  return true;
}

bool CVerification::fixedTracedThis(const COperand &Operand,
                                    const FieldDecl *Member) {
  bool bFound = false;
  bool bOther = false;
  llvm::DenseSet<unsigned> Seen;
  std::function<void(const COperand &)> Walk = [&](const COperand &Given) {
    switch (Given.Kind) {
    case EOperand::Place:
    case EOperand::Address:
    case EOperand::Object: {
      const CPlace &Made = Solver.place(Given.Id);
      bool bPrefixThis = Made.Root == ERoot::This;
      for (const CStep &Step : Made.Path) {
        if (Step.Kind == EStep::Field && Step.Declaration == Member) {
          (bPrefixThis ? bFound : bOther) = true;
          return;
        }
        if (Step.Kind != EStep::Base)
          bPrefixThis = false;
      }
      return;
    }
    case EOperand::Register:
      break;
    case EOperand::None:
    case EOperand::Null:
    case EOperand::Function:
    case EOperand::Number:
    case EOperand::Unknown:
      return;
    }
    if (!Seen.insert(Given.Id).second)
      return;
    const auto It = Definitions.find(Given.Id);
    if (It == Definitions.end())
      return;
    for (const auto &[Block, Index] : It->second) {
      const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
      if (Made.Op == EOp::Field && Made.Declaration == Member) {
        llvm::DenseSet<unsigned> ThisSeen;
        (fixedThis(Made.Target, ThisSeen) ? bFound : bOther) = true;
        continue;
      }
      if (Made.Op == EOp::Load && Made.Target.Kind == EOperand::Place &&
          IR.PeeledLocals.contains(Made.Target.Id)) {
        for (const CInstruction *Store :
             FixedInitializers.lookup(Made.Target.Id))
          Walk(Store->Operands[0]);
        continue;
      }
      Walk(Made.Target);
      for (const COperand &Each : Made.Operands)
        Walk(Each);
    }
  };
  Walk(Operand);
  return bFound && !bOther;
}

/// Whether \p Part is \p Own, a base of it, or the class of what it holds by
/// value (a data member, an element of a member array, at any depth): what
/// the handle is made of, not what it designates.
static bool handleInternal(const CXXRecordDecl *Own, const CXXRecordDecl *Part) {
  llvm::SmallPtrSet<const CXXRecordDecl *, 8> Seen;
  llvm::SmallVector<const CXXRecordDecl *, 8> Work{Own};
  while (!Work.empty()) {
    const CXXRecordDecl *Class = Work.pop_back_val();
    if (!Class || !(Class = Class->getDefinition()) ||
        !Seen.insert(Class->getCanonicalDecl()).second)
      continue;
    if (Class->getCanonicalDecl() == Part->getCanonicalDecl())
      return true;
    for (const CXXBaseSpecifier &Base : Class->bases())
      Work.push_back(Base.getType()->getAsCXXRecordDecl());
    for (const FieldDecl *Field : Class->fields())
      Work.push_back(Field->getType()
                         .getCanonicalType()
                         ->getBaseElementTypeUnsafe()
                         ->getAsCXXRecordDecl());
  }
  return false;
}

CVerification::EHandleResult
CVerification::handleResultOf(QualType Result, const CXXRecordDecl *Own,
                              const CInstruction &Made) const {
  const QualType Type = Result.getCanonicalType();
  switch (Type->getTypeClass()) {
  // A pointer or reference: into what the handle designates (the element or
  // a part of it), unless to a pointer, to the handle itself, or to what the
  // handle is made of (a base of it, what it holds by value).
  case Type::LValueReference:
  case Type::RValueReference:
  case Type::Pointer: {
    const QualType Pointee = Type->getPointeeType().getCanonicalType();
    // To an element type of the owner that gives the handle, whatever that
    // type is (a pointer, of a container of pointers): the element. The
    // handle as written at the call, and the class the operation is of.
    llvm::SmallVector<QualType, 2> Elements;
    if (Types) {
      if (!Made.ObjectType.isNull())
        Types->trustedHandleElements(Made.ObjectType.getNonReferenceType(),
                                     Elements);
      if (Own)
        Types->trustedHandleElements(Context.getCanonicalTagType(Own),
                                     Elements);
    }
    if (llvm::is_contained(Elements, Pointee.getUnqualifiedType()))
      return EHandleResult::View;
    if (Pointee->isPointerType() || Pointee->isReferenceType() ||
        Pointee->isMemberPointerType() || Pointee->isObjCObjectPointerType() ||
        Pointee->isBlockPointerType())
      return EHandleResult::Other;
    const CXXRecordDecl *Into = Pointee->getAsCXXRecordDecl();
    if (Into && Own && Into->getCanonicalDecl() == Own->getCanonicalDecl())
      return EHandleResult::Self;
    if (Into && Own && handleInternal(Own, Into))
      return EHandleResult::Other;
    return EHandleResult::View;
  }
  // A class by value: the handle's own class is a copy of it.
  case Type::Record: {
    const CXXRecordDecl *Class = Type->getAsCXXRecordDecl();
    return Class && Own && Class->getCanonicalDecl() == Own->getCanonicalDecl()
               ? EHandleResult::Copy
               : EHandleResult::Other;
  }
  // A scalar that isn't a pointer.
  case Type::Builtin:
    return Type->isIntegralOrEnumerationType() ||
                   Type->isRealFloatingType() || Type->isVoidType() ||
                   Type->isNullPtrType()
               ? EHandleResult::Read
               : EHandleResult::Other;
  case Type::Enum:
  case Type::BitInt:
    return EHandleResult::Read;
  // Anything else.
  case Type::ArrayParameter:
  case Type::Atomic:
  case Type::Auto:
  case Type::BlockPointer:
  case Type::Complex:
  case Type::ConstantArray:
  case Type::ConstantMatrix:
  case Type::DeducedTemplateSpecialization:
  case Type::ExtVector:
  case Type::FunctionNoProto:
  case Type::FunctionProto:
  case Type::HLSLAttributedResource:
  case Type::HLSLInlineSpirv:
  case Type::IncompleteArray:
  case Type::MemberPointer:
  case Type::ObjCInterface:
  case Type::ObjCObject:
  case Type::ObjCObjectPointer:
  case Type::OverflowBehavior:
  case Type::Pipe:
  case Type::VariableArray:
  case Type::Vector:
  case Type::DependentAddressSpace:
  case Type::DependentBitInt:
  case Type::DependentName:
  case Type::DependentSizedArray:
  case Type::DependentSizedExtVector:
  case Type::DependentSizedMatrix:
  case Type::DependentVector:
  case Type::InjectedClassName:
  case Type::PackExpansion:
  case Type::SubstBuiltinTemplatePack:
  case Type::SubstTemplateTypeParmPack:
  case Type::TemplateTypeParm:
  case Type::UnresolvedUsing:
  // Sugar, which a canonical type never is.
  case Type::Adjusted:
  case Type::Attributed:
  case Type::BTFTagAttributed:
  case Type::CountAttributed:
  case Type::Decayed:
  case Type::MacroQualified:
  case Type::ObjCTypeParam:
  case Type::Paren:
  case Type::PredefinedSugar:
  case Type::SubstTemplateTypeParm:
  case Type::Typedef:
  case Type::Using:
  case Type::Decltype:
  case Type::PackIndexing:
  case Type::TemplateSpecialization:
  case Type::TypeOf:
  case Type::TypeOfExpr:
  case Type::UnaryTransform:
    return EHandleResult::Other;
  }
  llvm_unreachable("every class of type is classified");
}

CVerification::EHandleUse
CVerification::handleUseOf(EHandleResult Result) {
  switch (Result) {
  case EHandleResult::View:
  case EHandleResult::Read:
    return EHandleUse::Trusted;
  case EHandleResult::Self:
    return EHandleUse::Gives;
  case EHandleResult::Copy:
    return EHandleUse::Copies;
  case EHandleResult::Other:
    return EHandleUse::Untrusted;
  }
  llvm_unreachable("every kind of result is classified");
}

CVerification::EHandleUse
CVerification::handleUse(const CInstruction &Made, unsigned Position) const {
  const bool bTarget = Position == TargetOperand;
  // Its making: the object a call, a construction, an initialization or a
  // closure makes is the handle object itself.
  const bool bMaking = bTarget && (Made.Target.Kind == EOperand::Place ||
                                   Made.Target.Kind == EOperand::Object);
  // Called through it: never.
  if (Position == CalleeOperand)
    return EHandleUse::Untrusted;
  switch (Made.Op) {
  // A data member or an element of it, its bytes read as a value (a bit
  // cast), its address offset or computed with: none is an operation of the
  // handle's own.
  case EOp::Field:
  case EOp::Element:
  case EOp::Load:
  case EOp::PtrAdd:
  case EOp::Compute:
    return EHandleUse::Untrusted;
  // Its address, a dereference of it, a base subobject of it.
  case EOp::Addr:
  case EOp::Deref:
  case EOp::Base:
    return bTarget ? EHandleUse::Gives : EHandleUse::Untrusted;
  // A conditional or a comma of it.
  case EOp::Move:
    return bTarget ? EHandleUse::Untrusted : EHandleUse::Gives;
  case EOp::Store:
    // Initialized where it is made; assigned, or stored anywhere (its
    // address kept, its value written), it isn't followed.
    if (bMaking)
      switch (static_cast<EStore>(Made.Kind)) {
      case EStore::Init:
        return EHandleUse::Trusted;
      case EStore::Assign:
      case EStore::Bind:
        return EHandleUse::Untrusted;
      }
    return EHandleUse::Untrusted;
  case EOp::Pointer:
    switch (static_cast<EPointer>(Made.Kind)) {
    // A conversion that keeps designating it.
    case EPointer::Base:
    case EPointer::Derived:
    case EPointer::Const:
    case EPointer::Unconst:
      return EHandleUse::Gives;
    case EPointer::Bits:
    case EPointer::FromInt:
    case EPointer::ToInt:
    case EPointer::Dynamic:
    case EPointer::OrNull:
      return EHandleUse::Untrusted;
    }
    return EHandleUse::Untrusted;
  case EOp::Construct: {
    if (bTarget)
      return bMaking ? EHandleUse::Trusted : EHandleUse::Untrusted;
    // A copy or a move of it into the object constructed.
    const auto *Constructor =
        dyn_cast_or_null<CXXConstructorDecl>(Made.Declaration);
    return Constructor && Constructor->isCopyOrMoveConstructor() &&
                   Position == 0
               ? EHandleUse::Copies
               : EHandleUse::Untrusted;
  }
  case EOp::Call: {
    if (bTarget)
      return bMaking ? EHandleUse::Trusted : EHandleUse::Untrusted;
    const auto *Callee = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
    if (callNotNamed(static_cast<ECall>(Made.Kind)) || !Callee ||
        Position >= Made.Operands.size() ||
        (Made.BoundTarget && Position >= Made.BoundFirst))
      return EHandleUse::Untrusted;
    // A recognised move or forward of it.
    if (Made.Result)
      if (const COperand *Moved =
              movedArgument({EOperand::Register, Made.Result});
          Moved && Moved == &Made.Operands[Position])
        return EHandleUse::Gives;
    // Its own operators: as the object of a member operator, or the first
    // operand of a free one.
    const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
    const bool bOperand =
        Position == 0 && (!Method || !isa<CXXConstructorDecl>(Method));
    const CXXRecordDecl *Own =
        Method ? Method->getParent()
        : Callee->getNumParams()
            ? Callee->getParamDecl(0)
                  ->getType()
                  .getNonReferenceType()
                  ->getAsCXXRecordDecl()
            : nullptr;
    // The parameter it is given to, of an operand that isn't the object.
    const unsigned Offset =
        Method && Method->isImplicitObjectMemberFunction() ? 1 : 0;
    const ParmVarDecl *Parameter =
        Position >= Offset && Position - Offset < Callee->getNumParams()
            ? Callee->getParamDecl(Position - Offset)
            : nullptr;
    switch (Callee->getOverloadedOperator()) {
    // What it is into: followed as a view of that.
    case OO_Star:
    case OO_Subscript:
    case OO_Arrow:
      return bOperand ? handleUseOf(handleResultOf(Callee->getReturnType(), Own, Made))
                      : EHandleUse::Untrusted;
    // A step: a reference to it is it; a handle by value is a copy, at
    // another place in its owner; a number (a difference) is a read.
    case OO_PlusPlus:
    case OO_MinusMinus:
    case OO_PlusEqual:
    case OO_MinusEqual:
    case OO_Plus:
    case OO_Minus: {
      if (!bOperand)
        return EHandleUse::Untrusted;
      return handleUseOf(handleResultOf(Callee->getReturnType(), Own, Made));
    }
    // A comparison, as either side: read, when it can't change it (a const
    // member function's object; a parameter by value or by reference to
    // const).
    case OO_EqualEqual:
    case OO_ExclaimEqual:
    case OO_Less:
    case OO_LessEqual:
    case OO_Greater:
    case OO_GreaterEqual:
    case OO_Spaceship: {
      if (Method && Offset == 1 && Position == 0)
        return Method->isConst() ? EHandleUse::Trusted : EHandleUse::Untrusted;
      if (!Parameter)
        return EHandleUse::Untrusted;
      const QualType Type = Parameter->getType();
      return (Type->isReferenceType() || Type->isPointerType()) &&
                     !Type->getPointeeType().isConstQualified()
                 ? EHandleUse::Untrusted
                 : EHandleUse::Trusted;
    }
    default:
      break;
    }
    // A const member function or a conversion of it with no parameter, by
    // what it gives (handleResultOf), as its operators.
    if (bOperand && Method && Offset == 1 && Method->getNumParams() == 0 &&
        !isa<CXXDestructorDecl>(Method) &&
        (Method->isConst() || isa<CXXConversionDecl>(Method)) &&
        Method->getRefQualifier() != RQ_RValue)
      return handleUseOf(handleResultOf(Callee->getReturnType(), Own, Made));
    // Any other member function (its assignment, a named member that isn't
    // const, its destructor called by name) or function given it.
    return EHandleUse::Untrusted;
  }
  // Its making as a closure object.
  case EOp::MkClosure:
    return bMaking ? EHandleUse::Trusted : EHandleUse::Untrusted;
  // Suspended with, returned, thrown, a parameter or a catch parameter made
  // by what isn't this body, a default applied, code that can't be told.
  case EOp::Suspend:
  case EOp::Ret:
  case EOp::Coret:
  case EOp::RampRet:
  case EOp::Throw:
  case EOp::Param:
  case EOp::CatchParam:
  case EOp::FormFn:
  case EOp::Default:
  case EOp::Unknown:
    return EHandleUse::Untrusted;
  // Its declaration, its end, and what acts on no value.
  case EOp::InitDone:
  case EOp::Decl:
  case EOp::Ends:
  case EOp::Unwound:
  case EOp::EndLife:
  case EOp::Point:
    return EHandleUse::Trusted;
  }
  return EHandleUse::Untrusted;
}

llvm::DenseSet<unsigned>
CVerification::fixedHandles(const llvm::DenseSet<unsigned> &Candidates) const {
  // Of a place, the candidate whole object it is in, and whether it is that
  // object or a base subobject of it (else a part: a data member, an
  // element, what it points to).
  auto ObjectOf = [&](unsigned Place, bool &bWhole) -> int {
    bWhole = true;
    unsigned At = Place;
    for (int Up = Solver.parentOf(At); Up >= 0; Up = Solver.parentOf(At)) {
      if (Solver.place(At).Path.back().Kind != EStep::Base)
        bWhole = false;
      At = static_cast<unsigned>(Up);
    }
    return Candidates.contains(At) ? static_cast<int>(At) : -1;
  };
  // The registers that designate a candidate (its address, a reference to
  // it), by what gives them (EHandleUse::Gives).
  llvm::DenseMap<unsigned, llvm::SmallVector<unsigned, 1>> Designating;
  auto Designated = [&](const COperand &Operand,
                        llvm::SmallVectorImpl<unsigned> &Whole,
                        llvm::SmallVectorImpl<unsigned> &Parts) {
    switch (Operand.Kind) {
    case EOperand::Place:
    case EOperand::Address:
    case EOperand::Object: {
      bool bWhole = true;
      if (const int Object = ObjectOf(Operand.Id, bWhole); Object >= 0)
        (bWhole ? Whole : Parts).push_back(static_cast<unsigned>(Object));
      return;
    }
    case EOperand::Register:
      if (const auto Found = Designating.find(Operand.Id);
          Found != Designating.end())
        Whole.append(Found->second.begin(), Found->second.end());
      return;
    case EOperand::None:
    case EOperand::Null:
    case EOperand::Function:
    case EOperand::Number:
    case EOperand::Unknown:
      return;
    }
  };
  // Each operand position of an instruction: the target, the operands, an
  // indirect call's callee (an `ends`' objects are ended: trusted).
  auto EachPosition = [&](const CInstruction &Made, auto &&Visit) {
    Visit(TargetOperand, Made.Target);
    Visit(CalleeOperand, Made.Callee);
    for (unsigned k = 0; k < Made.Operands.size(); ++k)
      Visit(k, Made.Operands[k]);
  };
  for (bool bMore = true; bMore;) {
    bMore = false;
    for (const CBlock &Block : IR.Blocks)
      for (const CInstruction &Made : Block.Instructions) {
        if (!Made.Result)
          continue;
        EachPosition(Made, [&](unsigned Position, const COperand &Operand) {
          llvm::SmallVector<unsigned, 2> Whole, Parts;
          Designated(Operand, Whole, Parts);
          if (Whole.empty() ||
              handleUse(Made, Position) != EHandleUse::Gives)
            return;
          auto &Into = Designating[Made.Result];
          for (const unsigned Object : Whole)
            if (!llvm::is_contained(Into, Object)) {
              Into.push_back(Object);
              bMore = true;
            }
        });
      }
  }
  // Every use: one off the list, or a part named, isn't followed; a copy is
  // followed only into a candidate that is itself followed.
  llvm::DenseSet<unsigned> Untrusted;
  llvm::DenseMap<unsigned, llvm::SmallVector<unsigned, 1>> CopiedInto;
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Made : Block.Instructions)
      EachPosition(Made, [&](unsigned Position, const COperand &Operand) {
        llvm::SmallVector<unsigned, 2> Whole, Parts;
        Designated(Operand, Whole, Parts);
        Untrusted.insert(Parts.begin(), Parts.end());
        if (Whole.empty())
          return;
        switch (handleUse(Made, Position)) {
        case EHandleUse::Trusted:
        case EHandleUse::Gives:
          return;
        case EHandleUse::Copies: {
          bool bWhole = true;
          const int Into =
              Made.Target.Kind == EOperand::Place ||
                      Made.Target.Kind == EOperand::Object
                  ? ObjectOf(Made.Target.Id, bWhole)
                  : -1;
          if (Into >= 0 && bWhole) {
            for (const unsigned Object : Whole)
              CopiedInto[Object].push_back(static_cast<unsigned>(Into));
            return;
          }
          Untrusted.insert(Whole.begin(), Whole.end());
          return;
        }
        case EHandleUse::Untrusted:
          Untrusted.insert(Whole.begin(), Whole.end());
          return;
        }
      });
  for (bool bMore = true; bMore;) {
    bMore = false;
    for (const auto &[Object, Into] : CopiedInto)
      if (!Untrusted.contains(Object) &&
          llvm::any_of(Into, [&](unsigned Copy) {
            return Untrusted.contains(Copy);
          })) {
        Untrusted.insert(Object);
        bMore = true;
      }
  }
  llvm::DenseSet<unsigned> Followed;
  for (const unsigned Object : Candidates)
    if (!Untrusted.contains(Object))
      Followed.insert(Object);
  return Followed;
}

void CVerification::fixedWhere(const CInstruction &Made,
                               const NamedDecl *&Where, unsigned &WhereKind,
                               bool bGenericInEnclosing) const {
  bool bLambda = false;
  const Decl *Initializer = nullptr;
  for (unsigned At = Made.Context; At < IR.Contexts.size();
       At = IR.Contexts[At].Parent) {
    if (IR.Contexts[At].Kind == EContext::InlinedLambda)
      bLambda = true;
    if (IR.Contexts[At].Kind == EContext::DefaultInitializer && !Initializer)
      Initializer = IR.Contexts[At].Declaration;
    if (!At)
      break;
  }
  // A lambda's call operator or a block, a root of its own (or a captured
  // statement's body): the function, member or variable it is written in.
  const Decl *Owner = IR.Owner;
  for (int Depth = 0; Depth < 64 && Owner; ++Depth) {
    if (const auto *Block = dyn_cast<BlockDecl>(Owner)) {
      bLambda = true;
      Owner = Decl::castFromDeclContext(Block->getDeclContext());
      continue;
    }
    if (const auto *Captured = dyn_cast<CapturedDecl>(Owner)) {
      Owner = Decl::castFromDeclContext(Captured->getDeclContext());
      continue;
    }
    const auto *Method = dyn_cast<CXXMethodDecl>(Owner);
    // (The call operator of a generic lambda is a body of its own, named so,
    // as the old engine names it; the phase rule names what it is in.)
    if (!Method || !Method->getParent()->isLambda() ||
        (Method->getParent()->isGenericLambda() && !bGenericInEnclosing))
      break;
    bLambda = true;
    const CXXRecordDecl *Closure = Method->getParent();
    if (const Decl *In = Closure->getLambdaContextDecl();
        isa_and_nonnull<FieldDecl, VarDecl>(In) && !isa<ParmVarDecl>(In)) {
      Owner = In;
      break;
    }
    Owner = dyn_cast_or_null<Decl>(Closure->getDeclContext());
  }
  WhereKind = 0;
  if (Initializer) {
    Where = dyn_cast<NamedDecl>(Initializer);
    WhereKind = 2;
  } else if (isa_and_nonnull<FieldDecl, VarDecl>(Owner)) {
    Where = cast<NamedDecl>(Owner);
    WhereKind = 2;
  } else if (const auto *Function = dyn_cast_or_null<FunctionDecl>(Owner)) {
    Where = diagnosticDecl(Function);
    WhereKind = bLambda ? 1 : 0;
  } else
    Where = dyn_cast_or_null<NamedDecl>(Owner);
}

void CVerification::fixedUses() {
  FixedFound.emplace();
  bool bSet = false;
  bool bConstMembers = false;
  for (const CRow &Row : Rows) {
    bSet = bSet || Row.Annotation == EAnnotation::SetInConstructor;
    bConstMembers = bConstMembers || Row.Annotation == EAnnotation::ConstMember;
  }
  if (!bSet && !bConstMembers)
    return;
  // A defaulted or implicit copy or move constructor or assignment has no
  // body of its own: what it does is the operation that calls it (the holder
  // report, at the call), as the old engine has it (isVerifiedRoot). (Of a
  // defaulted default constructor, the default member initializers it runs
  // are judged.)
  if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(IR.Owner);
      Method && !Method->getParent()->isLambda() &&
      (Method->isDefaulted() || Method->isImplicit()) &&
      (Method->isCopyAssignmentOperator() || Method->isMoveAssignmentOperator() ||
       (isa<CXXConstructorDecl>(Method) &&
        cast<CXXConstructorDecl>(Method)->isCopyOrMoveConstructor())))
    return;
  auto Verified = [&](const Decl *Declared) -> const FieldDecl * {
    const auto *Field = dyn_cast_or_null<FieldDecl>(Declared);
    return Field && ((bSet && carries(Field, EAnnotation::SetInConstructor)) ||
                     (bConstMembers &&
                      carries(Field, EAnnotation::ConstMember)))
               ? Field
               : nullptr;
  };
  // The class whose object the root makes or ends on `This` (a lambda
  // called in place there is inlined; one that leaves, or a coroutine, is a
  // root of its own).
  const CXXRecordDecl *Makes = madeClass();
  auto Constructing = [&](const CFixedView &View) {
    return Makes && View.bThis && Makes == madeClassOf(View.Member);
  };
  // The locals followed (A5, design (b); A6), their initializing stores and
  // their loads.
  llvm::DenseMap<const Decl *, unsigned> LocalPlaces;
  for (unsigned Id = 0; Id < IR.Places.size(); ++Id)
    if (IR.Places[Id].Root == ERoot::Local && IR.Places[Id].Path.empty())
      LocalPlaces[IR.Places[Id].anchorDecl()] = Id;
  FixedFollowed.insert(IR.PeeledLocals.begin(), IR.PeeledLocals.end());
  // The handle objects (fix list 16): a handle (a class by value an accessor
  // gives) is followed only in a temporary, a hidden iterator of a
  // range-based `for`, or a local of a trusted handle type (an iterator of a
  // declared owner, CONTRACTS.md §1.C.6) whose cell the cells pass leaves
  // EXACT, and only while EVERY use of that object, and of every value that
  // designates it, is on the closed list of its trusted operations
  // (handleUse). Anywhere else the making is judged as a handle kept where
  // it isn't followed: it leaves. One declared const is left out: its cell
  // is EXACT whatever takes its address.
  llvm::DenseSet<unsigned> HandleCandidates;
  llvm::DenseSet<unsigned> HandleLocals;
  for (unsigned Id = 0; Id < IR.Places.size(); ++Id) {
    const CPlace &Each = IR.Places[Id];
    if (!Each.Path.empty())
      continue;
    if (Each.Root == ERoot::Temporary) {
      HandleCandidates.insert(Id);
      continue;
    }
    if (Each.Root != ERoot::Local)
      continue;
    const auto *Local =
        dyn_cast_or_null<VarDecl>(Each.anchorDecl());
    const CCellObject *Object = Solver.cellObject(Id);
    if (Local && !isa<ParmVarDecl>(Local) && Object && Object->Place == Id &&
        Object->Kind == ECellKind::Handle && !Object->bTaken &&
        !Object->bConst && !Object->bParameter) {
      HandleCandidates.insert(Id);
      HandleLocals.insert(Id);
    }
  }
  for (const auto &[Hidden, Loop] : IR.RangeLoopVariables)
    if (const auto Found = LocalPlaces.find(Hidden); Found != LocalPlaces.end()) {
      FixedFollowed.insert(Found->second);
      HandleCandidates.insert(Found->second);
    }
  FixedHandles = fixedHandles(HandleCandidates);
  for (const unsigned Id : HandleLocals)
    if (FixedHandles.contains(Id))
      FixedFollowed.insert(Id);
  llvm::DenseMap<unsigned, llvm::SmallVector<unsigned, 2>> LoadsOf;
  for (const CBlock &Made : IR.Blocks)
    for (const CInstruction &Each : Made.Instructions) {
      if (Each.Op == EOp::Load && Each.Target.Kind == EOperand::Place &&
          Each.Result && FixedFollowed.contains(Each.Target.Id))
        LoadsOf[Each.Target.Id].push_back(Each.Result);
      if (Each.Op == EOp::Store && !Each.Operands.empty() &&
          Each.Target.Kind == EOperand::Place &&
          FixedFollowed.contains(Each.Target.Id) &&
          static_cast<EStore>(Each.Kind) != EStore::Assign)
        FixedInitializers[Each.Target.Id].push_back(&Each);
    }

  // THE FOLLOWING: views of registers, and what followed places hold.
  struct CWork {
    unsigned Block, Index, Position;
    CFixedView View;
  };
  std::vector<CWork> Work;
  llvm::DenseMap<unsigned, llvm::SmallVector<CFixedView, 1>> RegisterViews;
  llvm::DenseMap<unsigned, llvm::SmallVector<CFixedView, 1>> PlaceViews;
  auto AddRegister = [&](unsigned Register, CFixedView View) {
    if (!Register)
      return;
    auto &Views = RegisterViews[Register];
    if (llvm::is_contained(Views, View))
      return;
    Views.push_back(View);
    if (const auto Found = RegisterUses.find(Register);
        Found != RegisterUses.end())
      for (const CUse &Use : Found->second)
        Work.push_back({Use.Block, Use.Index, Use.Operand, View});
  };
  // What a followed local holds (its loads give it), or a handle object
  // (its uses are uses of the handle, each a trusted operation of it:
  // fixedHandles).
  auto AddPlace = [&](unsigned Place, CFixedView View) {
    auto &Views = PlaceViews[Place];
    if (llvm::is_contained(Views, View))
      return;
    Views.push_back(View);
    if (View.Kind != EFixedView::Handle) {
      for (const unsigned Loaded : LoadsOf.lookup(Place))
        AddRegister(Loaded, View);
      return;
    }
    if (const auto Found = Uses.find(Place); Found != Uses.end())
      for (const CUse &Use : Found->second)
        Work.push_back({Use.Block, Use.Index, Use.Operand, View});
  };
  // A handle made in, or copied into, \p Into: followed when it is a handle
  // object (fixedHandles); kept anywhere else, it leaves.
  auto HandleInto = [&](const COperand &Into) {
    return (Into.Kind == EOperand::Place || Into.Kind == EOperand::Address ||
            Into.Kind == EOperand::Object) &&
           FixedHandles.contains(Into.Id);
  };
  auto Record = [&](unsigned Block, unsigned Index, unsigned Position,
                   const CFixedView &View, CRowFinding::EKind Kind,
                   const Stmt *At) {
    // A const member changes only through a view a cast that takes its
    // const away formed (CONTRACTS.md §2.1).
    if (View.Member->getType().isConstQualified() && !View.bCast &&
        !carries(View.Member, EAnnotation::SetInConstructor))
      return;
    // In a default member initializer's use, at what it is written with
    // there (where the old engine reports it), not at the use; of one a
    // constructor runs, once, as the initializer's.
    const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
    // (Of the instruction, or of what makes the value it is given there.)
    unsigned Context = Made.Context;
    const FieldDecl *Default = Made.DefaultMember;
    if (Position < Made.Operands.size() &&
        Made.Operands[Position].Kind == EOperand::Register)
      if (const CInstruction *Value = definition(Made.Operands[Position])) {
        Context = Value->Context;
        if (!Default)
          Default = Value->DefaultMember;
      }
    if (Default) {
      if (Position < Made.OperandSources.size() &&
          Made.OperandSources[Position])
        At = Made.OperandSources[Position];
      else if (Position < Made.Operands.size() &&
               Made.Operands[Position].Kind == EOperand::Register &&
               Made.Operands[Position].Id < IR.RegisterSources.size() &&
               IR.RegisterSources[Made.Operands[Position].Id])
        At = IR.RegisterSources[Made.Operands[Position].Id];
      (*FixedFound)[{Block, Index}].push_back(
          {Position, View.Member, Kind, At, Default});
      return;
    }
    for (unsigned C = Context; C < IR.Contexts.size() && C;
         C = IR.Contexts[C].Parent)
      if (IR.Contexts[C].Kind == EContext::DefaultInitializer) {
        if (Position < Made.OperandSources.size() &&
            Made.OperandSources[Position])
          At = Made.OperandSources[Position];
        else if (Position < Made.Operands.size() &&
                 Made.Operands[Position].Kind == EOperand::Register &&
                 Made.Operands[Position].Id < IR.RegisterSources.size() &&
                 IR.RegisterSources[Made.Operands[Position].Id])
          At = IR.RegisterSources[Made.Operands[Position].Id];
        break;
      }
    (*FixedFound)[{Block, Index}].push_back(
        {Position, View.Member, Kind, At});
  };

  // The views each place operand is, by its path: each member that never
  // changes on it followed by containment steps only (a member that isn't
  // `mutable` or a reference, an element, a base); a data member of a
  // declared owner named past it is the owner's internals, reported where it
  // is named (§5.2) and not followed.
  auto PlaceOperand = [&](unsigned Block, unsigned Index, unsigned Position,
                          const COperand &Operand) {
    if (Operand.Kind != EOperand::Place && Operand.Kind != EOperand::Address &&
        Operand.Kind != EOperand::Object)
      return;
    const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
    const CPlace &Place = Solver.place(Operand.Id);
    bool bConstPrefix = false;
    bool bThisPrefix = Place.Root == ERoot::This;
    for (size_t i = 0; i < Place.Path.size(); ++i) {
      const CStep &Step = Place.Path[i];
      const auto *Member = Step.Kind == EStep::Field ? Verified(Step.Declaration)
                                                     : nullptr;
      if (Member) {
        CFixedView View;
        View.Member = Member;
        View.Kind = Operand.Kind == EOperand::Address ? EFixedView::Pointer
                                                      : EFixedView::Object;
        View.bThis = bThisPrefix;
        View.bConst = bConstPrefix || Member->getType().isConstQualified();
        QualType Class = Member->getType();
        bool bPart = true;
        for (size_t j = i + 1; j < Place.Path.size() && bPart; ++j) {
          const CStep &Next = Place.Path[j];
          switch (Next.Kind) {
          case EStep::Field: {
            const auto *Field = dyn_cast_or_null<FieldDecl>(Next.Declaration);
            if (!Field || Field->isMutable() ||
                Field->getType()->isReferenceType()) {
              bPart = false;
              break;
            }
            if (!Class.isNull() &&
                isDeclaredOwnerType(Class.getNonReferenceType(), Context)) {
              Record(Block, Index, Position, View, CRowFinding::EKind::Changed,
                    Position < Made.OperandSources.size() &&
                            Made.OperandSources[Position]
                        ? Made.OperandSources[Position]
                        : Made.Source);
              bPart = false;
              View.Member = nullptr;
              break;
            }
            View.bConst = View.bConst || Field->getType().isConstQualified();
            Class = Field->getType();
            break;
          }
          case EStep::Element:
            if (const ArrayType *Array =
                    Class.isNull() ? nullptr : Context.getAsArrayType(Class))
              Class = Array->getElementType();
            break;
          case EStep::Base:
            if (const auto *Base =
                    dyn_cast_or_null<CXXRecordDecl>(Next.Declaration))
              Class = Context.getCanonicalTagType(Base);
            break;
          case EStep::Deref:
          case EStep::Any:
            bPart = false;
            break;
          }
        }
        if (bPart && View.Member)
          Work.push_back({Block, Index, Position, View});
      }
      // (A member of an anonymous struct or union is named on the object
      // that holds it.)
      if (Step.Kind != EStep::Base &&
          !(Step.Kind == EStep::Field &&
            isa_and_nonnull<FieldDecl>(Step.Declaration) &&
            cast<FieldDecl>(Step.Declaration)->isAnonymousStructOrUnion()))
        bThisPrefix = false;
      if (Step.Kind == EStep::Field)
        if (const auto *Field = dyn_cast_or_null<FieldDecl>(Step.Declaration))
          bConstPrefix = bConstPrefix || Field->getType().isConstQualified();
    }
  };
  for (unsigned Block = 0; Block < IR.Blocks.size(); ++Block)
    for (unsigned Index = 0; Index < IR.Blocks[Block].Instructions.size();
         ++Index) {
      const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
      for (unsigned k = 0; k < Made.Operands.size(); ++k)
        PlaceOperand(Block, Index, k, Made.Operands[k]);
      PlaceOperand(Block, Index, TargetOperand, Made.Target);
      // A member named on an object a register designates.
      if (Made.Op == EOp::Field)
        if (const FieldDecl *Member = Verified(Made.Declaration)) {
          llvm::DenseSet<unsigned> Seen;
          CFixedView View;
          View.Member = Member;
          View.bThis = fixedThis(Made.Target, Seen);
          View.bConst = Member->getType().isConstQualified();
          AddRegister(Made.Result, View);
        }
      // A cast that takes const away forms a non-const view of what
      // malterlib-cast-away-const's peeling traces its operand back to
      // (CONTRACTS.md §2.12 phase 2; decision D1).
      if (Made.Op == EOp::Pointer &&
          static_cast<EPointer>(Made.Kind) == EPointer::Unconst)
        for (const ValueDecl *Traced : Made.Traced)
          if (const FieldDecl *Member = Verified(Traced)) {
            CFixedView View;
            View.Member = Member;
            View.Kind = EFixedView::Pointer;
            View.bCast = true;
            View.bThis = fixedTracedThis(
                Made.Operands.empty() ? Made.Target : Made.Operands[0], Member);
            AddRegister(Made.Result, View);
          }
    }

  // Each use, classified by the instruction it is an operand of.
  while (!Work.empty()) {
    const CWork Each = Work.back();
    Work.pop_back();
    const unsigned Block = Each.Block, Index = Each.Index;
    const unsigned Position = Each.Position;
    const CFixedView &View = Each.View;
    const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
    const Stmt *At = Made.Source;
    const bool bTarget = Position == TargetOperand;
    auto Change = [&](const Stmt *Where) {
      Record(Block, Index, Position, View, CRowFinding::EKind::Changed, Where);
    };
    // A view that leaves: a const one is fine everywhere (r350).
    auto Leaves = [&]() {
      if (!View.bConst)
        Change(At);
    };
    auto With = [&](EFixedView Kind) {
      CFixedView Other = View;
      Other.Kind = Kind;
      return Other;
    };
    // What a call or a store designating it gives, followed as a view of it
    // where a constructor may change it (r349, r353).
    auto Gives = [&](const FunctionDecl *Callee) {
      if (!Callee)
        return;
      // A class by value (also the object a constructor makes from it) is a
      // handle into it: in a handle object it is followed; kept anywhere
      // else, it leaves.
      const QualType Result = isa<CXXConstructorDecl>(Callee)
                                  ? QualType()
                                  : Callee->getReturnType();
      if (isa<CXXConstructorDecl>(Callee) ||
          (!Result.isNull() && Result->isRecordType())) {
        if (HandleInto(Made.Target))
          AddPlace(Made.Target.Id, With(EFixedView::Handle));
        else if (Made.Target.Kind == EOperand::Place ||
                 Made.Target.Kind == EOperand::Object)
          Leaves();
        return;
      }
      if (!Made.Result)
        return;
      if (Result->isReferenceType()) {
        if (!Result.getNonReferenceType().isConstQualified())
          AddRegister(Made.Result, With(EFixedView::Object));
      } else if (Result->isPointerType()) {
        if (!Result->getPointeeType().isConstQualified())
          AddRegister(Made.Result, With(EFixedView::Pointer));
      }
    };
    switch (Made.Op) {
    case EOp::Field: {
      if (!bTarget)
        break;
      const auto *Field = dyn_cast_or_null<FieldDecl>(Made.Declaration);
      // A member a pointer to data member names (`M.*pm`): which one can't be
      // told, so it is taken for a part of it.
      if (!Made.Declaration) {
        AddRegister(Made.Result, With(EFixedView::Object));
        break;
      }
      if (!Field || Field->isMutable() || Field->getType()->isReferenceType())
        break;
      // A data member of a declared owner that is a part of it: the owner's
      // internals (§5.2).
      if (const auto *Class = dyn_cast<CXXRecordDecl>(Field->getParent());
          Class &&
          isDeclaredOwnerType(Context.getCanonicalTagType(Class), Context)) {
        Change(At);
        break;
      }
      CFixedView Part = With(EFixedView::Object);
      Part.bConst = Part.bConst || Field->getType().isConstQualified();
      AddRegister(Made.Result, Part);
      break;
    }
    case EOp::Base:
    case EOp::Element:
      if (bTarget)
        AddRegister(Made.Result, With(EFixedView::Object));
      break;
    case EOp::Deref:
      if (bTarget && View.Kind == EFixedView::Pointer)
        AddRegister(Made.Result, With(EFixedView::Object));
      // A handle, by its address or its place, is the handle.
      else if (bTarget && View.Kind == EFixedView::Handle)
        AddRegister(Made.Result, View);
      break;
    case EOp::Addr:
      if (bTarget && View.Kind == EFixedView::Object)
        AddRegister(Made.Result, With(EFixedView::Pointer));
      else if (bTarget && View.Kind == EFixedView::Handle)
        AddRegister(Made.Result, View);
      break;
    case EOp::Load:
      // A1: a read.
      break;
    case EOp::Store: {
      if (bTarget) {
        // Written (an initialization is the object's making).
        if (static_cast<EStore>(Made.Kind) == EStore::Assign &&
            View.Kind != EFixedView::Handle && !Constructing(View))
          Change(At);
        break;
      }
      if (Position != 0)
        break;
      // A copy of a whole object from it: a read.
      if (Made.Operands[0].Kind == EOperand::Object ||
          View.Kind == EFixedView::Object)
        break;
      // A handle stored (its address kept): no trusted operation of it, so
      // a handle object followed is never stored (fixedHandles).
      if (View.Kind == EFixedView::Handle) {
        Leaves();
        break;
      }
      // Into a local the lowering names, or a hidden iterator: followed.
      if (Made.Target.Kind == EOperand::Place &&
          FixedFollowed.contains(Made.Target.Id)) {
        AddPlace(Made.Target.Id, View);
        break;
      }
      // Stored anywhere else: made const there (A2), or a view that leaves.
      QualType Into = Made.Type;
      if (Into.isNull() && Made.Target.Kind == EOperand::Place)
        Into = Solver.placeType(Made.Target.Id);
      if (!Into.isNull() &&
          ((Into->isPointerType() && Into->getPointeeType().isConstQualified()) ||
           (Into->isReferenceType() &&
            Into.getNonReferenceType().isConstQualified())))
        break;
      Leaves();
      break;
    }
    case EOp::Call:
    case EOp::Construct: {
      if (bTarget || Position >= Made.Operands.size())
        break;
      const auto *Callee = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
      const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
      const bool bIndirect = Made.Op == EOp::Call &&
                             callNotNamed(static_cast<ECall>(Made.Kind));
      const unsigned Offset =
          Made.Op == EOp::Call && Method &&
                  Method->isImplicitObjectMemberFunction() &&
                  !isa<CXXConstructorDecl>(Method)
              ? 1
              : 0;
      // Of an actor call the binder models, the member function it runs.
      const FunctionDecl *Target = Made.BoundTarget ? Made.BoundTarget : Callee;
      const bool bActor =
          Made.BoundTarget && Position >= Made.BoundFirst;
      unsigned iParameter = ~0u;
      if (bActor) {
        const auto *Run = dyn_cast<CXXMethodDecl>(Made.BoundTarget);
        iParameter = Position - Made.BoundFirst +
                     (Run && Run->isExplicitObjectMemberFunction() ? 1 : 0);
      } else if (Position >= Offset)
        iParameter = Position - Offset;
      const ParmVarDecl *Parameter =
          Target && iParameter < Target->getNumParams()
              ? Target->getParamDecl(iParameter)
              : nullptr;
      // Given to a function declared DMibDropsAnnotation (`fg_Unannotated`):
      // the user's explicit word that the member loses its annotation
      // there; what it gives isn't followed (Assignment 91 item 2).
      if (Made.Op == EOp::Call && !bActor && Parameter &&
          dropsAnnotation(Callee))
        break;
      // Given anything else that holds a callable (A3, A4 (d)).
      auto GivenCallable = [&]() {
        for (unsigned k = 0; k < Made.Operands.size(); ++k) {
          if (k == Position)
            continue;
          if (k < Made.OperandOwnTypes.size())
            for (const QualType Own : Made.OperandOwnTypes[k])
              if (!Own.isNull() && holdsCallableAnywhere(Own, Context))
                return true;
          if (Callee && k >= Offset && k - Offset < Callee->getNumParams() &&
              holdsCallableAnywhere(
                  Callee->getParamDecl(k - Offset)->getType().getNonReferenceType(),
                  Context))
            return true;
        }
        return false;
      };
      // Whether a constructor's change through this call is a change made
      // while constructing (§2.2 (4), r355): a callee known directly, the
      // view bound to a declared parameter or the object, not kept, not a
      // coroutine's, not an actor call. Else judged as anywhere else.
      auto AllowedWhileConstructing = [&](bool bObject) {
        if (!Constructing(View) || !Callee || bIndirect || bActor)
          return false;
        if (bObject) {
          if (!Method || (Method->isExplicitObjectMemberFunction() &&
                          keepsArgument(Method, 0)))
            return false;
        } else if (!Parameter ||
                   keepsArgument(Callee, Parameter->getFunctionScopeIndex()))
          return false;
        return !coroutineResult(Callee);
      };
      // A change, dropped where a constructor makes the member (what the
      // call gives followed on), reported anywhere else.
      auto Changed = [&](bool bObject, bool bGives) {
        if (AllowedWhileConstructing(bObject)) {
          if (bGives)
            Gives(Callee);
          return;
        }
        Change(At);
      };
      // What an accessor gives (A3, A4 (c)): a reference or a pointer is a
      // view, a class by value a handle; anything else is a change.
      auto Accessor = [&](bool bObject) {
        const QualType Result = Callee->getReturnType();
        if (Result->isReferenceType()) {
          if (!Result.getNonReferenceType().isConstQualified())
            AddRegister(Made.Result, With(EFixedView::Object));
          return;
        }
        if (Result->isPointerType()) {
          if (!Result->getPointeeType().isConstQualified())
            AddRegister(Made.Result, With(EFixedView::Pointer));
          return;
        }
        if (Result->isRecordType()) {
          // A handle in what the call makes: a handle object is followed;
          // kept anywhere else, it leaves.
          if (HandleInto(Made.Target))
            AddPlace(Made.Target.Id, With(EFixedView::Handle));
          else
            Leaves();
          return;
        }
        Changed(bObject, false);
      };
      // A recognised move or forward: what it gives is its argument; as an
      // xvalue it is moved from, a change wherever it goes (r332).
      if (Made.Result)
        if (const COperand *Moved =
                movedArgument({EOperand::Register, Made.Result});
            Moved && Moved == &Made.Operands[Position]) {
          const QualType Result =
              Callee ? Callee->getReturnType() : QualType();
          // A handle moved is still the handle (the old engine's `named`
          // follows it through the move).
          if (View.Kind == EFixedView::Handle) {
            AddRegister(Made.Result, View);
            break;
          }
          // (A move from what is const is a copy.)
          if (!Result.isNull() && Result->isRValueReferenceType() &&
              !Result.getNonReferenceType().isConstQualified() &&
              !Constructing(View))
            Change(At);
          else
            AddRegister(Made.Result,
                        With(!Result.isNull() && Result->isReferenceType()
                                 ? EFixedView::Object
                                 : View.Kind));
          break;
        }
      // An xvalue given to an actor call the binder models: the binder moves
      // from it, a change as a recognised move there is (r332); a handle is
      // judged as the handle it still is.
      if (bActor && Position < 32 && ((Made.BoundMoved >> Position) & 1) &&
          View.Kind != EFixedView::Handle && !Constructing(View)) {
        Change(Position < Made.OperandSources.size() &&
                       Made.OperandSources[Position]
                   ? Made.OperandSources[Position]
                   : At);
        break;
      }
      // The object of a member function (A3; a handle's operators, A5).
      const bool bObject =
          Made.Op == EOp::Call && Method && !isa<CXXConstructorDecl>(Method) &&
          !bActor &&
          (Offset == 1 ? Position == 0
                       : Method->isExplicitObjectMemberFunction() &&
                             Position == 0);
      if (bObject && View.Kind != EFixedView::Pointer) {
        if (Method->isStatic())
          break;
        if (isa<CXXDestructorDecl>(Method)) {
          Changed(true, false);
          break;
        }
        bool bConstObject = Method->isConst();
        if (Method->isExplicitObjectMemberFunction()) {
          const QualType Self = Method->getParamDecl(0)->getType();
          bConstObject = !Self->isReferenceType() ||
                         Self.getNonReferenceType().isConstQualified();
          if (!bConstObject &&
              (keepsArgument(Method, 0) || coroutineResult(Method))) {
            Leaves();
            break;
          }
        } else if (!bConstObject && coroutineResult(Method)) {
          Leaves();
          break;
        }
        if (View.Kind == EFixedView::Handle) {
          // A handle's own operators (A5) and its const member functions or
          // conversions without parameters (fixedHandles: no other member
          // function is called on a followed handle), by what they give
          // (handleResultOf): a view of what it is into, the handle itself,
          // a copy of it (in the object the call makes), or a read; a
          // comparison reads.
          switch (Method->getOverloadedOperator()) {
          case OO_EqualEqual:
          case OO_ExclaimEqual:
          case OO_Less:
          case OO_LessEqual:
          case OO_Greater:
          case OO_GreaterEqual:
          case OO_Spaceship:
            continue;
          default:
            break;
          }
          const QualType Result = Callee->getReturnType();
          switch (handleResultOf(Result, Method->getParent(), Made)) {
          case EHandleResult::View:
            if (!Result->getPointeeType().isConstQualified())
              AddRegister(Made.Result,
                          With(Result->isPointerType() ? EFixedView::Pointer
                                                       : EFixedView::Object));
            break;
          case EHandleResult::Self:
            AddRegister(Made.Result, View);
            break;
          case EHandleResult::Copy:
            if (HandleInto(Made.Target))
              AddPlace(Made.Target.Id, View);
            else
              Leaves();
            break;
          case EHandleResult::Read:
            break;
          // Not on a followed handle (fixedHandles).
          case EHandleResult::Other:
            Leaves();
            break;
          }
          continue;
        }
        if (bConstObject)
          break;
        if (GivenCallable() || !(Made.ConstTwins & 1)) {
          Changed(true, true);
          break;
        }
        // On a declared owner, by the object's own type (r332, r339).
        QualType Own = !Made.OperandOwnTypes.empty() &&
                               !Made.OperandOwnTypes[0].empty()
                           ? Made.OperandOwnTypes[0].front()
                           : Context.getCanonicalTagType(Method->getParent());
        if (!Own.isNull() && Own->isPointerType())
          Own = Own->getPointeeType();
        if (Own.isNull() ||
            !isDeclaredOwnerType(Own.getNonReferenceType(), Context)) {
          Changed(true, true);
          break;
        }
        Accessor(true);
        break;
      }
      // An argument (A2, A4).
      if (!Parameter || bIndirect) {
        Changed(false, true);
        break;
      }
      // Bound to a reference (the IR gives it the address), or given as a
      // pointer: a view that can change it unless to const; by value a copy.
      const QualType Type = Parameter->getType();
      const bool bNonConst =
          View.Kind == EFixedView::Handle ||
          (Type->isReferenceType()
               ? !Type.getNonReferenceType().isConstQualified()
           : Type->isPointerType()
               ? View.Kind == EFixedView::Pointer &&
                     !Type->getPointeeType().isConstQualified()
               : false);
      // Of a const member through a cast: not followed into a written call
      // (§2.1); an allocation `new` makes (a placement over it) isn't one.
      if (!carries(View.Member, EAnnotation::SetInConstructor) &&
          View.Member->getType().isConstQualified() && !Made.bImplicit)
        break;
      // Kept by the callee, or by one that runs after the call returns: a
      // view that leaves, in a constructor too (r349, r352).
      if (bNonConst && (bActor || coroutineResult(Target) ||
                        keepsArgument(Target, iParameter))) {
        Leaves();
        break;
      }
      // A handle given to an operator not as its object (A5, the old engine's
      // handleOperator): compared, it reads; a free `*` or `[]` gives what it
      // is into; `+` and `-` give a handle at another place in it (or a
      // number, a read); any other changes it.
      if (View.Kind == EFixedView::Handle && Callee &&
          Callee->getOverloadedOperator() != OO_None) {
        switch (Callee->getOverloadedOperator()) {
        case OO_EqualEqual:
        case OO_ExclaimEqual:
        case OO_Less:
        case OO_LessEqual:
        case OO_Greater:
        case OO_GreaterEqual:
        case OO_Spaceship:
          continue;
        case OO_Plus:
        case OO_Minus:
          Gives(Callee);
          continue;
        case OO_Star:
        case OO_Subscript:
          if (!Method) {
            Accessor(false);
            continue;
          }
          break;
        default:
          break;
        }
      }
      // A copy of a handle (its copy or move constructor, or its copy or
      // move assignment from it): another handle, followed in a temporary or
      // a followed local; anywhere else, and given to any other call, it
      // leaves, in a constructor too (the old engine's handle given to a
      // call, or assigned to what isn't a local).
      if (View.Kind == EFixedView::Handle) {
        const auto *Constructor = dyn_cast_or_null<CXXConstructorDecl>(Callee);
        const COperand *Into = nullptr;
        if (Made.Op == EOp::Construct && Constructor &&
            Constructor->isCopyOrMoveConstructor() && Position == 0)
          Into = &Made.Target;
        else if (Made.Op == EOp::Call && Method && Offset == 1 &&
                 Position == 1 &&
                 (Method->isCopyAssignmentOperator() ||
                  Method->isMoveAssignmentOperator()))
          Into = &Made.Operands[0];
        if (Into && HandleInto(*Into))
          AddPlace(Into->Id, View);
        else
          Leaves();
        break;
      }
      if (!bNonConst)
        break;
      // A copy or a move of it, or what is assigned from it, is another
      // object: nothing to follow from it.
      const bool bSpecial =
          Method && (isa<CXXConstructorDecl>(Method)
                         ? cast<CXXConstructorDecl>(Method)
                               ->isCopyOrMoveConstructor()
                         : Method->isCopyAssignmentOperator() ||
                               Method->isMoveAssignmentOperator());
      // (Bound to a reference, the IR gives the address: either view.)
      if (Type->isLValueReferenceType() && !Method &&
          isDeclaredOwnerType(Type.getNonReferenceType(), Context) &&
          !GivenCallable() && iParameter < 32 &&
          ((Made.ConstTwins >> iParameter) & 1)) {
        Accessor(false);
        break;
      }
      Changed(false, !bSpecial);
      break;
    }
    case EOp::Ret: {
      if (Position != 0)
        break;
      // A default argument's root gives its value to its parameter: one by
      // reference or pointer to non-const, or a handle by value, defaulted to
      // it is a change, decided once where it is written (r334, r335).
      if (const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(IR.Owner)) {
        const QualType Type = Parameter->getType();
        if (View.Kind == EFixedView::Handle ||
            (Type->isReferenceType()
                 ? !Type.getNonReferenceType().isConstQualified()
                 : Type->isPointerType() && View.Kind == EFixedView::Pointer &&
                       !Type->getPointeeType().isConstQualified()))
          Change(At);
        break;
      }
      // A default member initializer's root gives its value to its member:
      // stored there (a view kept in a member leaves, in a constructor too).
      if (const auto *Field = dyn_cast_or_null<FieldDecl>(IR.Owner)) {
        const QualType Type = Field->getType();
        if (View.Kind == EFixedView::Handle ||
            (Type->isReferenceType()
                 ? !Type.getNonReferenceType().isConstQualified()
                 : Type->isPointerType() && View.Kind == EFixedView::Pointer &&
                       !Type->getPointeeType().isConstQualified()))
          Leaves();
        break;
      }
      const auto *Function = dyn_cast_or_null<FunctionDecl>(IR.Owner);
      const QualType Result =
          Function ? Function->getReturnType() : QualType();
      if (View.Kind != EFixedView::Handle &&
          (Result.isNull() ||
           (Result->isReferenceType()
                ? Result.getNonReferenceType().isConstQualified()
            : Result->isPointerType()
                ? Result->getPointeeType().isConstQualified()
                : View.Kind == EFixedView::Object)))
        break;
      Leaves();
      break;
    }
    case EOp::PtrAdd:
      if (Position == 0)
        AddRegister(Made.Result, View);
      break;
    case EOp::Pointer:
      switch (static_cast<EPointer>(Made.Kind)) {
      case EPointer::Base:
      case EPointer::Derived:
      case EPointer::Bits:
      case EPointer::Dynamic:
      case EPointer::OrNull:
        AddRegister(Made.Result, View);
        break;
      case EPointer::Const: {
        CFixedView Converted = View;
        Converted.bConst = true;
        AddRegister(Made.Result, Converted);
        break;
      }
      case EPointer::Unconst: {
        CFixedView Converted = View;
        Converted.bConst = false;
        Converted.bCast = true;
        AddRegister(Made.Result, Converted);
        break;
      }
      case EPointer::ToInt:
        // Converted to an integer: reported (docs).
        Leaves();
        break;
      case EPointer::FromInt:
        break;
      }
      break;
    case EOp::Move:
      AddRegister(Made.Result, View);
      break;
    case EOp::Unknown:
    case EOp::RampRet:
      Leaves();
      break;
    // Read, tested, or what acts on places without changing what they hold.
    case EOp::Compute:
    case EOp::MkClosure:
    case EOp::Suspend:
    case EOp::Coret:
    case EOp::Throw:
    case EOp::InitDone:
    case EOp::Decl:
    case EOp::Ends:
    case EOp::Unwound:
    case EOp::EndLife:
    case EOp::Param:
    case EOp::CatchParam:
    case EOp::FormFn:
    case EOp::Default:
    case EOp::Point:
      break;
    }
  }

  // A holder operation (FixedHolder): of an object that isn't the function's
  // own (a local or a temporary), outside the constructors and the
  // destructor of the member's class acting on `This`.
  if (!bSet)
    return;
  for (unsigned Block = 0; Block < IR.Blocks.size(); ++Block)
    for (unsigned Index = 0; Index < IR.Blocks[Block].Instructions.size();
         ++Index) {
      const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
      for (const auto &[k, Field] : Made.HolderChanged) {
        if (k >= Made.Operands.size() ||
            !carries(Field, EAnnotation::SetInConstructor))
          continue;
        llvm::SmallVector<unsigned, 2> Places;
        llvm::DenseSet<unsigned> Seen;
        formPlaces(Made.Operands[k], Places, Seen);
        if (!Places.empty() &&
            llvm::all_of(Places, [&](unsigned Place) {
              const ERoot Root = Solver.place(Place).Root;
              return Root == ERoot::Local || Root == ERoot::Temporary;
            }))
          continue;
        llvm::DenseSet<unsigned> ThisSeen;
        if (Makes && Makes == madeClassOf(Field) &&
            fixedThis(Made.Operands[k], ThisSeen))
          continue;
        (*FixedFound)[{Block, Index}].push_back(
            {k, Field, CRowFinding::EKind::HolderChanged, Made.Source});
      }
    }
}

void CVerification::visit(unsigned Block, unsigned Index, CState &S) {
  CurrentBlock = Block;
  CurrentIndex = Index;
  const CInstruction &Instruction = IR.Blocks[Block].Instructions[Index];
  collectionParts(Instruction, S);
  entriesLost(Instruction, S);
  if (Credits && Credits->bListViews) {
    switch (Instruction.Op) {
    case EOp::Load:
      consumed(Instruction, Instruction.Target, ConstTargetBit, "loaded",
               Instruction.Source);
      break;
    case EOp::Store:
      consumed(Instruction, Instruction.Target, ConstTargetBit,
               "a store's destination", Instruction.Source);
      break;
    case EOp::Compute:
      switch (static_cast<ECompute>(Instruction.Kind)) {
      case ECompute::Equal:
      case ECompute::NotEqual:
      case ECompute::Not:
      case ECompute::Truth:
        for (unsigned k = 0; k < Instruction.Operands.size(); ++k)
          consumed(Instruction, Instruction.Operands[k], k, "tested",
                   Instruction.Source);
        break;
      case ECompute::Other:
        break;
      }
      break;
    default:
      break;
    }
  }
  // `DMibKeepsGivenFunction`: where Kept(f) is let go.
  if (!KeptLetGo)
    keptUses();
  if (const auto It = KeptLetGo->find({Block, Index}); It != KeptLetGo->end())
    for (const auto &[Position, Parameter, Rule] : It->second)
      report(CRowFinding::EKind::Unproven, Instruction, Position, Parameter,
             Rule);
  // The members that never change: what this instruction changes.
  if (!FixedFound)
    fixedUses();
  if (const auto It = FixedFound->find({Block, Index}); It != FixedFound->end())
    for (const CFixedFinding &Each : It->second) {
      if (!FixedDone
               .insert({Block, Index, Each.Position,
                        static_cast<unsigned>(Each.Kind), Each.Member})
               .second)
        continue;
      CRowFinding Finding;
      Finding.Kind = Each.Kind;
      Finding.Annotation = carries(Each.Member, EAnnotation::SetInConstructor)
                               ? EAnnotation::SetInConstructor
                               : EAnnotation::ConstMember;
      Finding.At = Each.At;
      Finding.Anchor = Instruction.Anchor;
      Finding.Declared = Each.Member;
      if (Each.Default) {
        Finding.Where = Each.Default;
        Finding.WhereKind = 2;
      } else
        fixedWhere(Instruction, Finding.Where, Finding.WhereKind);
      Report(Finding);
    }
  // `DMibNotGivenBack`: what the caller can read after the call.
  switch (Instruction.Op) {
  case EOp::Store:
  case EOp::Call:
  case EOp::Construct:
  case EOp::Throw:
  case EOp::Unknown:
    kept(Instruction);
    break;
  default:
    break;
  }
  switch (Instruction.Op) {
  case EOp::Store:
    store(Instruction, S);
    break;
  case EOp::Call:
  case EOp::Construct:
    // The sinks of an annotated collection: its construction (also by a call
    // whose callee has no declaration, a block's or a function pointer's,
    // that makes it as its result object), its whole replacement, a call on
    // it (CONTRACTS.md §2.3 (2), (3)).
    collectionCall(Instruction, S);
    call(Instruction, S);
    break;
  case EOp::Ret:
    ret(Instruction, S);
    break;
  default:
    break;
  }
}

void verifyRows(llvm::ArrayRef<CRow> Rows, CFlowSolver &Solver,
                ASTContext &Context, CTypeSummary *Types,
                std::function<void(const CRowFinding &)> Report,
                CCaptureCredits *Credits, CDefaultSolutions *Defaults) {
  auto Verification = std::make_shared<CVerification>(
      Rows, Solver, Context, Types, std::move(Report), Credits);
  Verification->Solutions = Defaults;
  Verification->outside();
  Solver.setVisitor([Verification](unsigned Block, unsigned Index,
                                   CState &S) {
    Verification->visit(Block, Index, S);
  });
  Solver.setLeaveVisitor([Verification](unsigned Block, unsigned Index,
                                        unsigned Operand, CState &S,
                                        const CValue &Own,
                                        const CValue &Carried, bool bFollowed) {
    Verification->leavesAt(Block, Index, Operand, S, Own, Carried, bFollowed);
  });
}

} // namespace clang::tidy::malterlib::flow
