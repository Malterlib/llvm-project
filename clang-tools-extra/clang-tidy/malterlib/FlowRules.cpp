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
#include "OncePerTypeVisitor.h"
#include "StackSegments.h"
#include "StorageModel.h"
#include "TypeSummary.h"
#include "clang/AST/ASTLambda.h"
#include "clang/AST/DeclCXX.h"
#include "clang/AST/DeclObjC.h"
#include "clang/AST/RecursiveASTVisitor.h"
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

llvm::ArrayRef<CRow> freshStorageRows() {
  // Each return of the function's own body.
  static const CRow Rows[] = {
      {EAnnotation::FreshStorage, ECell::Sink, ESite::Return,
       ESynthetic::Static, EProof::FreshStorage},
  };
  return Rows;
}

llvm::ArrayRef<CRow> advancesWithinRows() {
  // Each write into the pointer a parameter declared so refers to, in the
  // function's own body; (1), (3) and (4) are n/a for the verification.
  static const CRow Rows[] = {
      {EAnnotation::AdvancesWithin, ECell::Sink, ESite::Kept,
       ESynthetic::Static, EProof::AdvancesWithin},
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

llvm::ArrayRef<CRow> localEntriesRows() {
  // Each use of a name of an annotated collection, by what is done with it
  // (CVerification::localUses).
  static const CRow Rows[] = {
      {EAnnotation::LocalEntries, ECell::Sink, ESite::LocalUse,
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
  case EAnnotation::AdvancesWithin:
    return "DMibAdvancesWithin";
  case EAnnotation::FreshStorage:
    return "DMibFreshStorage";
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
  case EAnnotation::LocalEntries:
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
  static const EAnnotation Advances[] = {EAnnotation::AdvancesWithin};
  static const EAnnotation Fresh[] = {EAnnotation::FreshStorage};
  static const EAnnotation Keeps[] = {EAnnotation::KeepsGivenFunction};
  static const EAnnotation InPlace[] = {EAnnotation::RunsGivenFunctionInPlace};
  static const EAnnotation Fixed[] = {EAnnotation::SetInConstructor,
                                      EAnnotation::ConstMember};
  static const EAnnotation Cleared[] = {EAnnotation::ActorEntryCleared};
  static const EAnnotation PhaseRule[] = {EAnnotation::ActorEntries};
  static const EAnnotation KeptArgument[] = {EAnnotation::KeepsArgument};
  static const EAnnotation LocalRule[] = {EAnnotation::LocalEntries};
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
  case EAnnotation::AdvancesWithin:
    return Advances;
  case EAnnotation::FreshStorage:
    return Fresh;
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
  case EAnnotation::LocalEntries:
    return LocalRule;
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

bool unverifiedSkips(const CRow &Row) {
  switch (Row.Site) {
  // Sources: what is read of a declaration feeds the sinks; the function's
  // own DMibKeepsGivenFunction parameter in its body is its own declaration.
  case ESite::Load:
  case ESite::CallResult:
  case ESite::AwaitResult:
  case ESite::CollectionElement:
  case ESite::MemberElement:
    return false;
  case ESite::KeptParameter:
    return true;
  // Sinks of what the body gives to OTHER declarations (members, the
  // parameters of what it calls, collections): kept.
  case ESite::Store:
  case ESite::Argument:
  case ESite::BoundArgument:
  case ESite::CollectionConstruct:
  case ESite::CollectionAssign:
  case ESite::CollectionCall:
  case ESite::SlotResult:
  case ESite::Changed:
  case ESite::HolderChanged:
  case ESite::CallParameter:
    return false;
  // The collection rule's uses (DMibActorEntries): what the body does to
  // the collections, its removals and boundaries, as main's Removal and
  // EntriesLost: kept.
  case ESite::LocalUse:
    return false;
  // Its own result's annotations at each return (DMibReturnsPart's
  // verification, DMibStaticStorage, the thread-local and entries results),
  // and its own parameters' DMibNotGivenBack, DMibKeepsGivenFunction and
  // DMibRunsGivenFunctionInPlace: the body against its own declarations.
  case ESite::Return:
  case ESite::Coreturn:
  case ESite::Kept:
  case ESite::Vouched:
  case ESite::AwaitedCall:
  case ESite::InPlaceCall:
  case ESite::LetGo:
    return true;
  // Views of annotated members and functions leaving: kept. Of
  // ConstParameterKept, the caller side (its locals) is kept, the callee
  // side (its own parameters) dropped where it is reported.
  case ESite::MutableViewEscapes:
  case ESite::PointerFormation:
  case ESite::FunctionLeaves:
  case ESite::ConstParameterKept:
  case ESite::FixedViewLeaves:
    return false;
  }
  return false;
}

bool givesArgumentBack(const FunctionDecl *Callee, unsigned iOperand) {
  if (!Callee)
    return false;
  const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
  const unsigned Offset = Method && Method->isImplicitObjectMemberFunction() &&
                                  !isa<CXXConstructorDecl>(Method)
                              ? 1
                              : 0;
  // (The implicit object, of the object form: one path for it and the
  // parameters.)
  if (iOperand < Offset)
    return resultDesignatesObject(Callee);
  if (iOperand - Offset >= Callee->getNumParams())
    return false;
  const unsigned iParameter = iOperand - Offset;
  return resultDesignatesParameter(Callee, iParameter) ||
         (Offset == 0 && givesItsArgumentBack(Callee));
}

static bool keptArgumentSubject(const Decl *Declared);

bool declaresResultSources(const FunctionDecl *Callee) {
  if (resultDesignatesObject(Callee))
    return true;
  for (unsigned i = 0; i < Callee->getNumParams(); ++i)
    if (resultDesignatesParameter(Callee, i))
      return true;
  return false;
}

bool unlinksEntryParameter(const FunctionDecl *Callee, unsigned iParameter) {
  if (!Callee || iParameter >= Callee->getNumParams())
    return false;
  if (declaredUnlinksEntry(Callee, iParameter))
    return true;
  const ParmVarDecl *Listed =
      unlinkedParameterOf(dyn_cast<CXXMethodDecl>(Callee));
  return Listed && Listed->getFunctionScopeIndex() == iParameter;
}

bool givesNothingBack(const FunctionDecl *Callee, unsigned iOperand) {
  if (!Callee || givesArgumentBack(Callee, iOperand))
    return false;
  // A function declared DMibFreshStorage: its result is new storage, never a
  // designation of an argument or of the object.
  if (freshStorageFunction(Callee))
    return true;
  const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
  const unsigned Offset = Method && Method->isImplicitObjectMemberFunction() &&
                                  !isa<CXXConstructorDecl>(Method)
                              ? 1
                              : 0;
  // An argument of a callee that declares its result's sources and doesn't
  // name it (a map's key, converted or forwarded, `Map[CKey(_Name)]` of a
  // subscript declared to give a part of the map), the object included.
  if (iOperand < Offset + Callee->getNumParams() &&
      declaresResultSources(Callee))
    return true;
  if (iOperand < Offset || iOperand - Offset >= Callee->getNumParams())
    return false;
  const unsigned iParameter = iOperand - Offset;
  return keepsArgument(Callee, iParameter) ||
         keptArgumentSubject(Callee->getParamDecl(iParameter));
}

bool returnedAsDeclared(const FunctionDecl *Function,
                        const ParmVarDecl *Parameter) {
  return Function && Parameter &&
         (resultDesignatesParameter(Function,
                                    Parameter->getFunctionScopeIndex()) ||
          givesItsArgumentBack(Function));
}

bool copiesDesignations(const FunctionDecl *Callee) {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
  if (!Method || Method->isUserProvided())
    return false;
  if (const auto *Constructor = dyn_cast<CXXConstructorDecl>(Method))
    return Constructor->isCopyOrMoveConstructor();
  return Method->isCopyAssignmentOperator() ||
         Method->isMoveAssignmentOperator();
}

bool shortLivedLocal(const Decl *Declared) {
  const auto *Variable = dyn_cast_or_null<VarDecl>(Declared);
  return Variable && Variable->hasLocalStorage() &&
         !Variable->getType()->isReferenceType();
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
  // The function itself or a parameter of it (its misuses are reported at
  // the declaration, §4); the row verifies the result's declared sources,
  // DMibReturnsReachable() too (for lifetime: no part notion reads this
  // row's credit).
  case EAnnotation::ReturnsPart:
    return isa<FunctionDecl>(Declared) &&
           (returnsPart(cast<FunctionDecl>(Declared)) ||
            returnsReachable(cast<FunctionDecl>(Declared)));
  // A parameter by reference or pointer to const not declared
  // DMibKeepsArgument: the axiom is checked on it.
  case EAnnotation::KeepsArgument:
    return keptArgumentSubject(Declared);
  // A parameter declared so, not a misuse (§4); a function with one.
  // A parameter declared so, not a misuse (§4); a function with one.
  case EAnnotation::AdvancesWithin:
    if (const auto *Parameter = dyn_cast<ParmVarDecl>(Declared))
      return isa_and_nonnull<FunctionDecl>(Parameter->getDeclContext()) &&
             advancesWithinParameter(
                 cast<FunctionDecl>(Parameter->getDeclContext()),
                 Parameter->getFunctionScopeIndex());
    if (const auto *Function = dyn_cast<FunctionDecl>(Declared))
      for (unsigned i = 0; i < Function->getNumParams(); ++i)
        if (advancesWithinParameter(Function, i))
          return true;
    return false;
  // A function declared so.
  case EAnnotation::FreshStorage:
    return isa_and_nonnull<FunctionDecl>(Declared) &&
           freshStorageFunction(cast<FunctionDecl>(Declared));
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
  // A function whose body is verified (keepsGivenFunctionVerified:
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
  // A member that is verified: declared so, or const, and neither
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
  // Any declaration declared so: a member, a parameter, a variable, a
  // function for its result.
  case EAnnotation::LocalEntries:
    return localEntriesPhases(Declared).has_value();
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
           (writtenWith(Declared, AnnotationReturnsPart) ||
            writtenWith(Declared, AnnotationReturnsReachable));
  // A parameter written so.
  case EAnnotation::NotGivenBack:
    return isa_and_nonnull<ParmVarDecl>(Declared) &&
           writtenWith(Declared, AnnotationNotGivenBack);
  case EAnnotation::AdvancesWithin:
    return isa_and_nonnull<ParmVarDecl>(Declared) &&
           writtenWith(Declared, AnnotationAdvancesWithin);
  case EAnnotation::FreshStorage:
    return isa_and_nonnull<FunctionDecl>(Declared) &&
           writtenWith(Declared, AnnotationFreshStorage);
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
  // Any declaration written so, a template's pattern too; a phase flag (what
  // holds one is judged by the rule's holder events).
  case EAnnotation::LocalEntries:
    return writtenWith(Declared, AnnotationActorEntries) ||
           writtenWith(Declared, AnnotationActorPhaseFlag);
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

/// The lambda expression of the closure class \p Closure.
static const LambdaExpr *lambdaOfClosure(const CXXRecordDecl *Closure,
                                         ASTContext &Context) {
  const LambdaExpr *Lambda =
      lambdaOfCallOperator(Closure->getLambdaCallOperator(), Context);
  // (Of a closure written in an instantiated template, that is the
  // pattern's lambda expression: the one of this class is in the body of the
  // function the class is declared in.)
  if (Lambda && Lambda->getLambdaClass() != Closure) {
    Lambda = nullptr;
    if (const auto *Around =
            dyn_cast_or_null<FunctionDecl>(Closure->getDeclContext());
        Around && Around->getBody()) {
      struct CFind : TCVisitOnce<CFind> {
        const CXXRecordDecl *Closure;
        const LambdaExpr *Found = nullptr;
        bool shouldVisitImplicitCode() const { return true; }
        bool VisitLambdaExpr(LambdaExpr *E) {
          if (E->getLambdaClass() == Closure)
            Found = E;
          return !Found;
        }
      } Find;
      Find.Closure = Closure;
      Find.TraverseStmt(const_cast<Stmt *>(Around->getBody()));
      Lambda = Find.Found;
    }
  }
  // (Where that can't tell it, a lambda in a constructor's initializer: the
  // expression the class is the parent map's parent of.)
  if (!Lambda) {
    TraversalKindScope AsIs(Context, TK_AsIs);
    for (const DynTypedNode &Parent :
         parentsOf(Context, DynTypedNode::create(*Closure)))
      if ((Lambda = Parent.get<LambdaExpr>()))
        break;
  }
  return Lambda;
}

/// Whether the lambda \p Closure is a part of the body it is written in
/// (calledOnlyInPlace): what the maker's solve gives its captures is its
/// own; else a capture is a boundary, decided by its declaration.
static bool closureInPlace(const CXXRecordDecl *Closure, ASTContext &Context) {
  if (!Closure || !Closure->isLambda())
    return false;
  auto [It, bNew] =
      astCache<CClosuresInPlace>(Context).Of.try_emplace(Closure, false);
  if (bNew) {
    // (A coroutine's frame outlives the call that starts it, but one awaited
    // to completion where it is called leaves nothing: a part of the body it
    // is written in, as a closure called there is.)
    const LambdaExpr *Made = lambdaOfClosure(Closure, Context);
    const bool bInPlace =
        calledOnlyInPlace(Made, Context) || awaitedWhereCalled(Made, Context);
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
        if (Each.Op == EOp::MkClosure && Each.Target.Kind == EOperand::Place)
          if (const auto *Class =
                  dyn_cast_or_null<CXXRecordDecl>(Each.Declaration))
            ClosurePlaces.try_emplace(Each.Target.Id, Class);
        if (Each.Op == EOp::MkClosure &&
            static_cast<EClosure>(Each.Kind) == EClosure::Leaves &&
            Each.Target.Kind == EOperand::Place) {
          LeavingClosures.insert(Each.Target.Id);
          // Of the axiom of RULES §0: one called only in place
          // (calledOnlyInPlace), run when its maker's scope ends
          // (runsAtScopeEnd) or kept by a local object (keptByLocalObject)
          // keeps nothing beyond the call.
          const auto *Class = dyn_cast_or_null<CXXRecordDecl>(Each.Declaration);
          // (A coroutine's frame outlives the call: it leaves, unless it
          // is awaited to completion where it is called; a closure given to
          // a parameter declared DMibRunsGivenFunctionBeforeCompletion of a
          // call awaited there doesn't leave: awaitedWhereCalled; nor does
          // the cleanup of an awaited async destroy, run and awaited when
          // the scope ends: awaitedAtScopeEnd.)
          const CXXMethodDecl *Operator = Class && Class->isLambda()
                                              ? Class->getLambdaCallOperator()
                                              : nullptr;
          const bool bCoroutine =
              Operator &&
              isa_and_nonnull<CoroutineBodyStmt>(Operator->getBody());
          const bool bAwaited =
              Operator &&
              (awaitedWhereCalled(lambdaOfClosure(Class, Context), Context) ||
               awaitedAtScopeEnd(lambdaOfClosure(Class, Context), Context));
          if (!bAwaited &&
              !(Operator && !bCoroutine &&
                (closureInPlace(Class, Context) ||
                 runsAtScopeEnd(lambdaOfClosure(Class, Context), Context) ||
                 keptByLocalObject(lambdaOfClosure(Class, Context), Context) ||
                 givenIntoResult(lambdaOfClosure(Class, Context), Context))))
            KeptLeavingClosures.insert(Each.Target.Id);
        }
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
  /// A root of no instruction (a closure that only binds a reference to what
  /// it captured) is visited at none: its uses are judged here.
  void judgeRootWithoutInstructions();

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
  /// Of the local rule: as movedArgument, also through a function whose
  /// parameter is declared DMibForwardsArgument (D15): the argument it gives
  /// back.
  const COperand *localMovedArgument(const COperand &Operand) const;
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
  /// stores that REACH it (CONTRACTS.md §2.8 after its first audit): a
  /// tracked local (threadLocalTracked), each store reaching the read proven;
  /// one a way without a store reaches, or an exceptional way (judged by
  /// every store of the local).
  bool threadLocalReaching(unsigned Place, std::pair<unsigned, unsigned> At,
                           CState &S, CProofs &Seen);
  /// A tracked local (as isTrackedLocal): its address never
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
  /// of the local: a handler sees what the whole `try`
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
  /// lambda called in place or a folded local reference names (which aren't
  /// tracked).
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
  /// Of each insertion by a key the replay met: the one place of the
  /// collection, -1 where it isn't one.
  llvm::DenseMap<const CInstruction *, int> AddedCollections;
  llvm::SmallVector<unsigned, 4> KeyChain;
  llvm::DenseMap<unsigned, llvm::SmallVector<CReachingStore, 1>> CapturedBy;
  llvm::DenseMap<const FieldDecl *, llvm::SmallVector<CReachingStore, 2>>
      AliasWritesOf;
  llvm::DenseMap<const FieldDecl *, llvm::SmallVector<CReachingStore, 2>>
      ObjectWritesOf;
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
  llvm::DenseMap<const FieldDecl *, bool> FreshKeyRoots;

  // `DMibReturnsPart` (CONTRACTS.md §2.9 (2), SOLVER.md §9e): what a `return`
  // gives, proven `partOf` the root the function declares, on value forms
  // alone, form by form.
  /// The function whose returns are judged.
  const FunctionDecl *PartFunction = nullptr;
  /// The verification of DMibReturnsReachable(): the declared sources are
  /// the parameters (and the object form) declared so; any member (a raw
  /// pointer, a reference, mutable), any dereference and any step reach on
  /// from a source, static storage is accepted, and a call gives what its
  /// declaration says is a part of or reachable from what it is given.
  bool bReachableMode = false;
  /// Of bReachableMode, while a place a value is stored into is judged
  /// (partBecame): what has static storage is no source there.
  bool bNoStatic = false;
  /// Of bReachableMode, the verification of a DMibReturnsPart() member
  /// function of a VIEW type (ViewTypes): what the view designates is
  /// reachable from the view's own subobjects, so the object is a source
  /// reached from like one declared DMibReturnsReachable().
  bool bObjectSource = false;
  /// The probe of `DMibFreshStorage`'s verification: every parameter and the
  /// object of PartFunction (declared DMibFreshStorage) are sources of the
  /// part rule, to ask whether a return provably is a part of one.
  bool bFreshProbe = false;
  /// The `return` being judged: a value linked into a member declared
  /// DMibOwnsLinked, or stored into one declared DMibOwnedPart, is a part
  /// from there on, of the returns it runs before (partBecame).
  const CInstruction *PartReturn = nullptr;
  std::optional<CMakingOrder> PartOrder;
  /// \p Object designates a member declared DMibOwnsLinked (through bases)
  /// that is a part of a declared source.
  bool partOwnsLinked(const COperand &Object, CProofs &Seen);
  /// The member \p Object designates (through bases) that is declared
  /// DMibOwnsLinked, or null.
  const FieldDecl *ownsLinkedMemberOf(const COperand &Object) const;
  /// Whether the call \p Made is a DMibReturnsReachable() accessor (the object
  /// form) called on a member of the own object declared DMibOwnsLinked: what
  /// it gives is linked in a collection the object owns, a part of the
  /// object, as DMibReturnsPart's verification (partCall) counts it. The own
  /// object of the collection rule credits it by the same predicate (D13).
  bool localOwnsLinkedAccessor(const CInstruction &Made) const;
  /// The local pointer \p Place's value is a part of a declared source from
  /// a point that runs before PartReturn on every way, after every store
  /// into the local: given to the linking parameter (EntryUnlinkingMethods)
  /// of a function called on a member declared DMibOwnsLinked that is a
  /// part, or stored into a member whose pointee is a part
  /// (memberPointeeIsPart: DMibOwnedPart) of a part.
  bool partBecame(unsigned Place, CProofs &Seen);
  /// Of bReachableMode: \p Operand's value is the local pointer \p Place's
  /// value or an address inside what it points to (a member, a base, an
  /// element of what it points to, `&p->m_Link`).
  bool partDerivedFromLocal(const COperand &Operand, unsigned Place);
  /// \p Operand designates the object the function is called on or a part of
  /// it that it holds by value: `this`, a base, a member that isn't a
  /// reference or `mutable`, an element (partObject, then by containment).
  bool partOwnStorage(const COperand &Operand);
  /// \p Function is a member function of a view type declared to return a part
  /// of the object it is called on (the object form, not a named member).
  bool viewPartAccessor(const FunctionDecl *Function) const;
  /// Of bReachableMode: the \p Load of the value a root slot parameter (a
  /// reference to a pointer declared DMibReturnsReachable()) holds, at \p At:
  /// what it points to is reachable from the slot: the incoming value, or any
  /// store into the slot that reaches the load is proven reachable too.
  bool partSlotLoaded(const CInstruction &Load,
                      std::pair<unsigned, unsigned> At, CProofs &Seen);
  /// What a `return` gives: the value a root slot parameter of the VALUE
  /// reading holds (partSlotValue), or a part (partProven), or of a class
  /// result by value a handle (partHandle).
  bool partReturned(const COperand &Operand);
  /// Of a class result by value: the result object \p Place (the return
  /// slot, or a temporary) CONTAINS or HOLDS A VIEW OF the declared source:
  /// every write of it is a construction whose every parameter declared
  /// DMibKeepsArgument is given a part or a view of a declared source
  /// (partContained), at least one; or a copy or move of a by-value
  /// parameter declared so (the parameter moved into the result).
  bool partResultObject(unsigned Place, CProofs &Seen);
  /// The declaration of the pointer a call through a value calls (a variable,
  /// data member or parameter holding a function pointer), or null.
  const ValueDecl *pointerCalleeDeclaration(const CInstruction &Call) const;
  /// Of partResultObject, an object that no construction writes whole, the
  /// result object, a temporary or a local variable by value: AGGREGATE
  /// initialization binds reference and pointer members, and they keep what
  /// they are bound to. Every store into a member that can refer (canReferBack)
  /// is a part or a view of a declared source (partContained), at least one;
  /// no construction or call writes such a member; nothing else names the
  /// object or a part of it but a load, a store, its lifetime, or a copy or
  /// move constructor taking it as its source.
  bool partAggregate(unsigned Place, CProofs &Seen);
  /// \p Given, an argument of a constructor of a result object, is a part or
  /// a view of a declared source (partProven), a by-value parameter declared
  /// so (partByValueSource), what has static storage, or a temporary copied
  /// or moved from one of these.
  bool partContained(const COperand &Given, CProofs &Seen);
  /// \p Given is the by-value parameter declared so itself, or its value,
  /// never changed (partByValueUnchanged).
  bool partByValueSource(const COperand &Given);
  bool partByValueUnchanged(unsigned Place);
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
  /// Of bReachableMode: \p Operand is proven a part of a source declared
  /// DMibReturnsPart() by that verification (partProven out of the mode).
  bool partStrictly(const COperand &Operand);
  bool partPlace(unsigned Place) const;
  bool partLoaded(const COperand &Designated, CProofs &Seen);
  /// \p Place is a part of a declared source: partPlace, or contained in a
  /// part through what a pointer it is reached by points to (a member whose
  /// pointee is a part, memberPointeeIsPart; a local proven by its stores).
  bool partReachedPlace(unsigned Place, CProofs &Seen);
  /// The local \p Place is proven by all its stores, by partProven.
  bool partLocal(unsigned Place);
  /// Of each mode (bReachableMode).
  std::optional<llvm::DenseSet<unsigned>> PartLocals[16];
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
  /// `DMibAdvancesWithin`: what \p Instruction (a store, a call or another
  /// use of the pointer) does to the pointer that each parameter of the
  /// function declared so refers to, or points to: every store is within what
  /// the pointer held on entry (advancedProven), it is given only to a
  /// parameter declared so or one that only reads it, and nothing else names
  /// it.
  void advances(const CInstruction &Instruction);
  /// \p Operand names the pointer \p Slot (a reference to a pointer, or a
  /// pointer to one) refers to or points to: as the place itself (a store's
  /// target), or by its address (an argument).
  bool advancesSlot(const COperand &Operand, const ParmVarDecl *Slot,
                    bool bAddress);
  /// \p Operand's value is null, or within what the pointer \p Slot held on
  /// entry: a load of it, a step of one (pointer arithmetic), the address of
  /// a part of what one points to, a conversion to a base or adding const of
  /// one, a conditional's arms, a call declared to give a part of what it is
  /// given that is, a local pointer all of whose stores are (\p Locals: the
  /// ones being judged, assumed).
  bool advancedProven(const COperand &Operand, const ParmVarDecl *Slot,
                      CProofs &Seen, llvm::DenseSet<unsigned> &Locals);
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
  /// THE LOCAL RULE of DMibActorEntries (malterlib-actor-phase's
  /// DebugPhaseRows `local`): what a name of an annotated collection is
  /// followed as within the body. A view starts where the collection is
  /// NAMED (a member, a parameter, a variable, a function's result declared
  /// DMibActorEntries) and is followed forward through the registers and the
  /// locals of the body; every use is judged by one closed switch over the
  /// instruction kinds, and at every boundary the receiving declaration
  /// decides. A use the switch doesn't list is reported.
  enum class ELocalKind : uint8_t {
    /// The collection itself (a place, or what a register designates).
    Object,
    /// A pointer to it (an address, a reference bound to it).
    Pointer,
    /// An iterator or a view of it: a whole object in a place.
    Handle,
    /// An entry of it (what a function declared to give one gives): harmless
    /// but where another list's unlinking function is given it.
    Entry,
    /// A changeable key of it: written, it changes the collection's order.
    Key,
  };
  /// What the operand an entry, an iterator or a view was taken from
  /// designates (CLocalView::From).
  enum class ELocalFrom : uint8_t {
    /// Not known: the entry can't be told linked within its collection.
    None,
    /// The collection itself.
    Collection,
    /// The object whose member FromMember is the collection (an accessor
    /// declared DMibActorEntriesOf called on it).
    Object,
    /// A member of the object whose member FromMember is the collection (a
    /// member declared DMibActorEntriesOf, loaded).
    Sibling,
    /// The function's own `this`, whose member FromMember is the collection
    /// (a parameter declared DMibActorEntriesOf).
    This,
  };
  /// Whose collection a view is: the object it is named on.
  enum class ELocalRoot : uint8_t {
    /// `this`, through members held by value only.
    This,
    /// What a parameter refers to.
    Received,
    /// The function's own storage: a local or a temporary by value, a
    /// by-value parameter, what `new` makes.
    Own,
    /// Anything else: through a pointer or a reference, a call's result.
    Other,
  };
  struct CLocalView {
    const NamedDecl *Declared = nullptr;
    unsigned Phases = 0;
    ELocalKind Kind = ELocalKind::Object;
    ELocalRoot Root = ELocalRoot::Other;
    /// Of an iterator or a view: which (EListReceiver::Iterator or View).
    EListReceiver Receiver = EListReceiver::Collection;
    bool bConst = false;
    /// The object the member is named on, as written (the own-object
    /// predicate is asked of it), or null.
    const Expr *Object = nullptr;
    /// Of Received: the parameter.
    const ValueDecl *Through = nullptr;
    /// A member that carries no DMibActorEntries, named by a pointer declared
    /// DMibActorEntryCleared: only its removals are judged, by that rule.
    bool bClearedOnly = false;
    /// Of an entry the body can't tell the collection of: the parameter of
    /// the function that gives it (Declared). Given to what unlinks it, the
    /// parameter must be declared DMibUnlinksEntry itself.
    const ParmVarDecl *EntryParameter = nullptr;
    /// Of an entry, an iterator or a view: which collection object it was
    /// taken from, for linking within it (localLinkedWithin). FromBlock,
    /// FromIndex: the instruction it was taken at (~0u: none, the function's
    /// own `this`); FromPosition: its operand (TargetOperand: its target).
    unsigned FromBlock = ~0u;
    unsigned FromIndex = 0;
    unsigned FromPosition = 0;
    ELocalFrom From = ELocalFrom::None;
    /// Of ELocalFrom::Object, Sibling, This: the collection, a member of
    /// that object (Declared, of an entry declared DMibActorEntriesOf it).
    const FieldDecl *FromMember = nullptr;
    bool operator==(const CLocalView &Other) const {
      return Declared == Other.Declared && Kind == Other.Kind &&
             bClearedOnly == Other.bClearedOnly &&
             Root == Other.Root && Receiver == Other.Receiver &&
             bConst == Other.bConst && Object == Other.Object &&
             Through == Other.Through &&
             EntryParameter == Other.EntryParameter &&
             FromBlock == Other.FromBlock && FromIndex == Other.FromIndex &&
             FromPosition == Other.FromPosition && From == Other.From &&
             FromMember == Other.FromMember;
    }
  };
  /// Whether an entry given to what unlinks it, a member function called on
  /// \p Receiving (at \p Block, \p Index), is linked within the collection it
  /// is an entry of: \p Receiving designates that same collection object, or
  /// a member of the same object declared DMibActorEntriesOf that
  /// collection (its entries are the collection's), and nothing between
  /// where the entry was taken and here changes the variables either is
  /// reached through (THE "NOT CHANGED SINCE" PASS's designations).
  bool localLinkedWithin(const CLocalView &View, const COperand &Receiving,
                         unsigned Block, unsigned Index,
                         bool bLeavesOnLinking) const;
  /// The member a call's object \p Receiving is (past its bases), or null.
  const FieldDecl *localReceivingMember(const COperand &Receiving) const;
  struct CLocalFinding {
    const Stmt *At = nullptr;
    SourceLocation Anchor;
    const NamedDecl *Declared = nullptr;
    std::string Text;
  };
  /// Of each instruction, the local rule's reports at it.
  std::optional<llvm::DenseMap<std::pair<unsigned, unsigned>,
                               llvm::SmallVector<CLocalFinding, 1>>>
      LocalFound;
  /// Decides LocalFound once per root.
  void localUses();
  /// Of a closure's root: the captured variables its maker made from `this`
  /// (localPlaceRoot).
  llvm::DenseMap<const Decl *, ELocalRoot> LocalCapturedRoots;
  /// Whose collection a member named on the object \p Operand designates is
  /// (ELocalRoot), by the instructions that make it, a closed switch.
  ELocalRoot localRootOf(const COperand &Operand, const ValueDecl *&Through,
                         llvm::DenseSet<unsigned> &Seen) const;
  /// The root of what may be either \p Merged (none yet: nothing) or
  /// \p Each: the same one; the function's own storage, which is always
  /// allowed, joined with another is that other (what the other needs, the
  /// whole needs); two other roots are any object.
  static ELocalRoot localJoinRoots(std::optional<ELocalRoot> Merged,
                                   ELocalRoot Each);
  /// What \p Operand is reached from, through members (pointer members
  /// too), elements, every pointer cast but to and from an integer, moves
  /// and forwards: the parameter it designates or points into (a
  /// ParmVarDecl, also one a closure in place captures), the function's own
  /// object (\p bThis), or null. A pointer converted to an unrelated type
  /// (EPointer::Bits) is followed only with \p bBits.
  const ParmVarDecl *localReachedFrom(const COperand &Operand, bool &bThis,
                                      llvm::DenseSet<unsigned> &Seen,
                                      bool bBits) const;
  /// Whether \p Local (a place of a local variable by value) is only ever
  /// made by a call of a function declared DMibFreshStorage.
  bool localFreshLocal(unsigned Local) const;
  /// Whether \p Object designates such a local or one of its bases.
  bool localFreshObject(const COperand &Object) const;
  /// Whether \p Pointer is made by a cast taking const away.
  bool localConstCastAway(const COperand &Pointer) const;
  /// What \p Operand designates, as the steps from a place (its path) or
  /// from a pointer loaded from a variable: equal designations are the same
  /// object while those variables (\p Slots) don't change.
  bool localDesignation(
      const COperand &Operand,
      llvm::SmallVectorImpl<std::pair<unsigned, const void *>> &Out,
      llvm::SmallVectorImpl<unsigned> &Slots, unsigned Depth = 0) const;
  /// The local variable a key operand \p Key is read from (-1: none), and
  /// the declaration it is read from (\p Declared: the variable, a member, a
  /// parameter, the variable a closure's capture is of).
  int localKeyVariable(const COperand &Key, const NamedDecl *&Declared,
                       unsigned Depth = 0, bool *bCapture = nullptr) const;
  /// Owner (names rule N5): why the removal at \p Block, \p Index of \p View
  /// by its first argument is of the entry this function added (a key
  /// declared DMibActorEntryKey of the collection; or the fresh key made for
  /// the same collection and added by, unchanged since), or null;
  /// \p bCaptured: the key is a closure's capture, not declared.
  const char *localOwnedKey(unsigned Block, unsigned Index,
                            const CLocalView &View, bool &bCaptured) const;
  /// THE "NOT CHANGED SINCE" PASS: whether the instruction at \p FromBlock,
  /// \p FromIndex comes before the one at \p ToBlock, \p ToIndex on every way
  /// to it, and nothing between may change \p Places (by declarations: a
  /// store, a call given it or what holds it changeably, an indirect call, a
  /// suspension, what can't be told).
  bool localUnchangedBetween(unsigned FromBlock, unsigned FromIndex,
                             unsigned ToBlock, unsigned ToIndex,
                             llvm::ArrayRef<unsigned> Places,
                             llvm::ArrayRef<const CInstruction *> Allowed = {},
                             bool bFirstOnEveryWay = true) const;
  /// DMibActorEntryCleared (names rule N4): whether \p Pointer of the
  /// object \p Collection designates (\p Member of it) is set to null on
  /// every way to the removal at \p Block, \p Index with nothing between
  /// that can set it again, or on every way from the removal before
  /// anything that can read it runs (THE "NOT CHANGED SINCE" PASS's
  /// designations: the same object while the variables it is reached
  /// through don't change).
  bool localClearedAround(unsigned Block, unsigned Index,
                          const COperand &Collection, const FieldDecl *Member,
                          const FieldDecl *Pointer) const;
  /// The same, of the collection \p Designated designates (THE "NOT CHANGED
  /// SINCE" PASS's designation, \p Slots the variables it is reached
  /// through): the object holding \p Member and \p Pointer is that
  /// designation without its last member.
  bool localClearedOf(unsigned Block, unsigned Index,
                      llvm::SmallVector<std::pair<unsigned, const void *>, 4>
                          Designated,
                      llvm::SmallVector<unsigned, 4> Slots,
                      const FieldDecl *Member, const FieldDecl *Pointer,
                      bool bBefore = true) const;
  /// The collection an entry, an iterator or a view \p View was taken from
  /// (its ELocalFrom), as a designation; \p ThisRoot: the place of the
  /// function's own `this` (ELocalFrom::This), or ~0u when there is none.
  bool localTakenFrom(
      const CLocalView &View, unsigned ThisRoot,
      llvm::SmallVectorImpl<std::pair<unsigned, const void *>> &Out,
      llvm::SmallVectorImpl<unsigned> &Slots) const;
  /// The place of the function's own `this` the IR names, or ~0u.
  unsigned localThisRoot() const;
  /// Whether the local \p Place is used other than by loads and stores
  /// (its address taken): what it holds isn't only what its stores give.
  bool localTaken(unsigned Place) const;
  /// Of a place, whose a member named at its path's step \p Upto is.
  ELocalRoot localPlaceRoot(const CPlace &Place, size_t Upto,
                            const ValueDecl *&Through) const;
  /// Why the code at \p Made may make the collection \p View designates lose
  /// entries (AUTHORITY), or null.
  const char *localAuthority(const CInstruction &Made,
                             const CLocalView &View) const;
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
  /// \p Holder and \p bLocalView: of KeptConstParameters' local lifetime
  /// (CRowFinding::Holder, CRowFinding::bLocalView).
  void report(CRowFinding::EKind Kind, const CInstruction &Instruction,
              unsigned iOperand, const NamedDecl *Declared,
              std::optional<EAnnotation> Rule = std::nullopt,
              const NamedDecl *Holder = nullptr, bool bLocalView = false);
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
  llvm::DenseSet<std::pair<const CInstruction *, const FieldDecl *>>
      ClearedDone;
  /// Of entriesOwnRoot: actorPartParameter of each parameter asked, once.
  mutable llvm::DenseMap<const ParmVarDecl *, bool> ActorParts;
  /// The instructions entriesFlag reported at.
  llvm::DenseSet<std::pair<const CInstruction *, const FieldDecl *>>
      FlagsReported;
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
  /// The class whose object the root makes or ends on `This`: of a
  /// constructor or the destructor, its class; of a default member
  /// initializer's root, the member's (it runs in a constructor). Null
  /// otherwise.
  const CXXRecordDecl *madeClass() const;
  /// Of entriesHolder's object that an owner refers to (its OwnerRefers
  /// place, which may have no type): the type the owner owns.
  QualType HolderReferredType;
  /// Of entriesHolder: the owners' places whose referents are being judged,
  /// the outermost first (the recursion through what owners
  /// refer to is bounded by construction): a referent that is one of them,
  /// or comes back to one past the path limit's `Any`, is judged there.
  llvm::SmallVector<unsigned, 4> HolderReferring;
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
  };
  llvm::DenseMap<unsigned, llvm::SmallVector<CHandleOf, 1>> HandleSources;
  /// Of each handle place: the instructions that made it a handle.
  llvm::DenseMap<unsigned, llvm::SmallVector<const CInstruction *, 1>>
      HandleMakings;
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
  /// Of the axiom of RULES §0 (constParameterKept): the closures that leave
  /// the function, not called only in place nor run at its scope's end.
  llvm::DenseSet<unsigned> KeptLeavingClosures;
  /// The closure objects made in the root (MkClosure's place), each with
  /// its class: a capture is a place they hold (KeptConstParameters' local
  /// lifetime, holderOfPlace).
  llvm::DenseMap<unsigned, const CXXRecordDecl *> ClosurePlaces;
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
  /// the const-view bit on the formation (CInstruction::ConstViews:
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
  /// that object isn't made (`This` doesn't have its value): "has its value"
  /// of the entries sources there.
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
  /// Reports at the instruction itself (where a call is reported).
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
  /// The configuration of the local rule of DMibActorEntries (verifyRows).
  const CLocalEntriesConfig *LocalConfig = nullptr;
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
  /// Of KeptConstParameters' local lifetime: where what is stored into (or
  /// kept by an object at) a place is held.
  struct CHolders {
    /// Somewhere that can be read after every local of the function ended:
    /// outside its own storage.
    bool bLeaves = false;
    /// Of each such place within an object the function reaches (what a
    /// pointer of its own storage points to, what an owner of it owns): that
    /// object (a place), and whether only what is strictly within the place
    /// is in it (an owner's place); -1 when there is none. A view of a part
    /// of that same object stored there keeps nothing beyond it.
    llvm::SmallVector<std::pair<int, bool>, 2> Within;
    /// The local variables of the function that hold it in its own storage.
    llvm::SmallVector<const VarDecl *, 2> Locals;
    /// Whether some place of the function's own storage holds it.
    bool bOwn = false;
  };
  /// Classifies the place \p Id as a holder (CHolders): a local's storage
  /// (a part of it, also through a member declared DMibOwnedPart or a buffer
  /// owner), a temporary's (ending with its full expression), a capture of a
  /// closure made here that doesn't leave (held by the locals closureHolders
  /// names); anything else (what another pointer points to, what a shared,
  /// weak or unique owner owns, which may outlive it, a capture of a closure
  /// that leaves, a member, a global, a parameter's referent) leaves.
  void holderOfPlace(unsigned Id, CHolders &Into);
  /// Classifies each target of \p Destination (holderOfPlace). An `unknown`
  /// that an undeclared member function's reference or pointer result gives
  /// is where its object is (the conservative assumption that such a result
  /// designates its object); any other `unknown` leaves.
  void holdersOf(const CValue &Destination, CState &S, CHolders &Into,
                 unsigned Depth = 0);
  /// Whether \p Place is in an object \p Holders names as Within (the same
  /// object: N2).
  bool withinHeldObject(unsigned Place, const CHolders &Holders) const;
  /// Whether every place of \p Holders that leaves holds a part of the object
  /// \p Place is within (withinHeldObject).
  bool leavesBeyond(unsigned Place, const CHolders &Holders) const;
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

/// Whether \p Root is a function the entries rows don't verify: a copy or
/// move constructor or assignment with no body of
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
                           std::optional<EAnnotation> Rule,
                           const NamedDecl *Holder, bool bLocalView) {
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
  Finding.Holder = Holder;
  Finding.bLocalView = bLocalView;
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
  // A value the solver tells is null on every path that reaches here (a
  // parameter or a local assigned null before it is read): null is what
  // satisfies a static-storage declaration.
  if (const CValue Reaching = Solver.valueOf(S, Operand);
      !Reaching.Targets.empty() && !Reaching.bStale &&
      llvm::all_of(Reaching.Targets, [](const CTarget Target) {
        return Target.kind() == ETarget::Null;
      }))
    return true;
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

const COperand *
CVerification::localMovedArgument(const COperand &Operand) const {
  if (const COperand *Moved = movedArgument(Operand))
    return Moved;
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
  const int Parameter = localForwardedParameter(Callee);
  if (Parameter < 0)
    return nullptr;
  const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
  const unsigned Position =
      static_cast<unsigned>(Parameter) +
      (Method && Method->isImplicitObjectMemberFunction() ? 1 : 0);
  return Position < Made.Operands.size() ? &Made.Operands[Position] : nullptr;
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
                      // (A generic lambda no call instantiated has no code
                      // that runs: nothing it could read is judged.)
                      if (const FunctionTemplateDecl *Template =
                              Class->getDependentLambdaCallOperator();
                          Template &&
                          Template->spec_begin() == Template->spec_end())
                        return false;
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
      {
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
        if (bConstView
                ? keepsArgument(Callee, Use.Operand)
                : !hasAnnotation(Parameter,
                                 AnnotationRunsGivenFunctionInPlace) &&
                      !hasAnnotation(Parameter,
                                     AnnotationRunsGivenFunctionToCompletion))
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
      // object path the argument can be an entry on.)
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
  if (!Callee) {
    // A call through a function pointer or a pointer to member declared with
    // its parameters (D28): what is given to a parameter its declarator
    // declares is verified as the argument of a declared function's.
    if (Instruction.Op != EOp::Call ||
        static_cast<ECall>(Instruction.Kind) != ECall::Indirect)
      return;
    const llvm::SmallVector<const ParmVarDecl *, 4> Declared =
        declaredPointerParameters(pointerCalleeDeclaration(Instruction));
    for (unsigned iOperand = 0;
         iOperand < Instruction.Operands.size() && iOperand < Declared.size();
         ++iOperand) {
      const COperand &Operand = Instruction.Operands[iOperand];
      if (Operand.Kind == EOperand::Register && Defaults.contains(Operand.Id))
        continue;
      EAnnotation Annotation;
      if (!sinkOf(Declared[iOperand], ESite::Argument, Annotation) ||
          Annotation != EAnnotation::StaticStorage)
        continue;
      prove(Annotation, proven(Operand, S), Instruction, iOperand,
            Declared[iOperand]);
    }
    return;
  }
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
      // (not a constructor's: no path is asked there).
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

/// Whether the solver's place \p Id is a part of the object its path's first
/// \p From steps name: the object itself, a subobject held by value (a
/// member, a base, an element), or what it reaches through a member whose
/// pointee is a part (memberPointeeIsPart: declared DMibOwnedPart, or a
/// shared, unique or buffer owner: what it points to lives as long as the
/// object holds it); not what another raw pointer or reference member points
/// to, which has its own lifetime.
static bool partOfItsRoot(const CFlowSolver &Solver, unsigned Id, size_t From,
                          ASTContext &Context) {
  for (int At = static_cast<int>(Id); At >= 0;
       At = Solver.parentOf(static_cast<unsigned>(At))) {
    const CPlace &Place = Solver.place(static_cast<unsigned>(At));
    if (Place.Path.size() <= From)
      return true;
    const CStep &Last = Place.Path.back();
    if (Last.Kind == EStep::Any && Last.Index != 0)
      return false;
    if (Last.Kind != EStep::Deref)
      continue;
    const int Holder = Solver.parentOf(static_cast<unsigned>(At));
    if (Holder < 0)
      return false;
    // (THE predicate: a member declared DMibOwnedPart, or an owner.)
    const CPlace &Held = Solver.place(static_cast<unsigned>(Holder));
    const auto *Member =
        !Held.Path.empty() && Held.Path.back().Kind == EStep::Field
            ? dyn_cast_or_null<FieldDecl>(Held.Path.back().Declaration)
            : nullptr;
    if (!memberPointeeIsPart(
            Member, Solver.placeType(static_cast<unsigned>(Holder)), Context))
      return false;
  }
  return true;
}

/// Whether the expression \p Written converts an address to an integer by
/// an explicit cast (`reinterpret_cast<umint>(&_Data)`), not looking into
/// closures written in it.
static bool addressMadeInteger(const Stmt *Written) {
  llvm::SmallVector<const Stmt *, 16> Work;
  if (Written)
    Work.push_back(Written);
  while (!Work.empty()) {
    const Stmt *At = Work.pop_back_val();
    if (!At || isa<LambdaExpr, BlockExpr>(At))
      continue;
    if (const auto *Cast = dyn_cast<ExplicitCastExpr>(At))
      if (Cast->getCastKind() == CK_PointerToIntegral)
        return true;
    for (const Stmt *Child : childrenOnce(At))
      Work.push_back(Child);
  }
  return false;
}

/// The statement the scope of the local \p Variable is: the innermost
/// block, selection, iteration statement, handler or lambda around its
/// declaration; null of a parameter (the function's: every local of it is
/// within) or of what can't be told.
static const Stmt *localScope(const VarDecl *Variable, ASTContext &Context) {
  if (!Variable || isa<ParmVarDecl>(Variable))
    return nullptr;
  TraversalKindScope AsIs(Context, TK_AsIs);
  DynTypedNodeList Parents = parentsOf(Context, *Variable);
  for (int Depth = 0; Depth < 64 && Parents.size() == 1; ++Depth) {
    const Stmt *At = Parents[0].get<Stmt>();
    if (!At)
      return nullptr;
    if (isa<CompoundStmt, IfStmt, SwitchStmt, WhileStmt, DoStmt, ForStmt,
            CXXForRangeStmt, ObjCForCollectionStmt, CXXCatchStmt,
            ObjCAtCatchStmt, LambdaExpr>(At))
      return At;
    Parents = parentsOf(Context, *At);
  }
  return nullptr;
}

/// Whether the local \p Holder of the same function can be read after the
/// local \p Viewed ended: it is declared in a scope that encloses
/// \p Viewed's (a parameter by value encloses every local). Declared in the
/// same scope or an inner one, it ends no later (only its destructor runs
/// after a local declared after it ends).
static bool outlivesLocal(const VarDecl *Holder, const VarDecl *Viewed,
                          ASTContext &Context) {
  if (!Holder || !Viewed || Holder == Viewed || isa<ParmVarDecl>(Viewed))
    return false;
  if (isa<ParmVarDecl>(Holder))
    return true;
  const Stmt *Outer = localScope(Holder, Context);
  const Stmt *Inner = localScope(Viewed, Context);
  if (!Outer || !Inner || Outer == Inner)
    return false;
  TraversalKindScope AsIs(Context, TK_AsIs);
  DynTypedNodeList Parents = parentsOf(Context, *Inner);
  for (int Depth = 0; Depth < 256 && !Parents.empty(); ++Depth) {
    const Stmt *At = Parents[0].get<Stmt>();
    if (!At)
      return false;
    if (At == Outer)
      return true;
    Parents = parentsOf(Context, *At);
  }
  return false;
}

namespace {
/// Of each local owner, whether its ownership leaves before its scope ends
/// (ownershipLeaves).
struct COwnershipLeaves {
  llvm::DenseMap<const VarDecl *, bool> Of;
};
} // namespace

/// Whether the local \p Owner, an owner (a shared, unique or buffer owner of
/// OwnerTypes), may not own what it owns when its scope ends, on some way of
/// its function: a member function declared DMibReleasesOwned (a standard
/// unique owner's `release`) is called on it, it is moved from (a move, a
/// cast to an rvalue reference), or, of a shared owner, it is copied into
/// what leaves the function (a member, a global, what is returned). What it
/// owns then doesn't end with it (KeptConstParameters' local lifetime).
static bool ownershipLeaves(const VarDecl *Owner, ASTContext &Context) {
  if (!Owner)
    return false;
  const EOwnerKind Kind = ownerKindOf(Owner->getType(), Context);
  bool bShared = false;
  switch (Kind) {
  case EOwnerKind::Shared:
  case EOwnerKind::SharedBuffer:
    bShared = true;
    break;
  case EOwnerKind::Unique:
  case EOwnerKind::Buffer:
    break;
  case EOwnerKind::None: {
    // A class with a member declared DMibOwnedPart is an owner of what that
    // member points to, as a unique owner is: what it gives up by a member
    // function declared DMibReleasesOwned no longer ends with it.
    const CXXRecordDecl *Class =
        Owner->getType().getNonReferenceType()->getAsCXXRecordDecl();
    bool bOwnsPart = false;
    if (Class && Class->hasDefinition())
      for (const FieldDecl *Field : Class->getDefinition()->fields())
        bOwnsPart = bOwnsPart || ownedPartMember(Field);
    if (!bOwnsPart)
      return false;
    break;
  }
  case EOwnerKind::Weak:
    return false;
  }
  auto [It, bNew] =
      astCache<COwnershipLeaves>(Context).Of.try_emplace(Owner, false);
  if (!bNew)
    return It->second;
  const auto *Function = dyn_cast<FunctionDecl>(Owner->getDeclContext());
  const Stmt *Body = Function ? Function->getBody() : nullptr;
  if (!Body)
    return false;
  TraversalKindScope AsIs(Context, TK_AsIs);
  // The first parent of a name of it that isn't parentheses or an implicit
  // conversion.
  auto Above = [&](const Expr *Name, const Expr *&Below) -> const Stmt * {
    Below = Name;
    for (int Depth = 0; Depth < 8; ++Depth) {
      const auto Parents = parentsOf(Context, *Below);
      if (Parents.size() != 1)
        return nullptr;
      const auto *Parent = Parents[0].get<Stmt>();
      if (!isa_and_nonnull<ParenExpr, ImplicitCastExpr>(Parent))
        return Parent;
      Below = cast<Expr>(Parent);
    }
    return nullptr;
  };
  // Of a name of it given to a copy: where the copy goes leaves.
  std::function<bool(const Expr *, unsigned)> CopiedOut =
      [&](const Expr *Name, unsigned Nesting) {
    if (Nesting > 4)
      return false;
    const Expr *Below = Name;
    const Stmt *At = Above(Name, Below);
    for (int Depth = 0; At && Depth < 6; ++Depth) {
      if (isa<ReturnStmt, CoreturnStmt>(At))
        return true;
      // A capture by copy of a closure: the copy lives in the closure, which
      // leaves where it is copied out (stored in a member, returned).
      if (const auto *Lambda = dyn_cast<LambdaExpr>(At)) {
        auto Init = Lambda->capture_init_begin();
        for (const LambdaCapture &Capture : Lambda->captures()) {
          if (*Init == Below)
            return Capture.getCaptureKind() == LCK_ByCopy &&
                   CopiedOut(Lambda, Nesting + 1);
          ++Init;
        }
        return false;
      }
      // A member function of the owner that gives another owner of what it
      // owns (`f_ShareAsConst()`, `f_Share()`): the copy is what it gives.
      if (const auto *Access = dyn_cast<MemberExpr>(At)) {
        const auto *Method = dyn_cast<CXXMethodDecl>(Access->getMemberDecl());
        if (!Method)
          return false;
        const EOwnerKind Gives = ownerKindOf(Method->getReturnType(), Context);
        if (Gives != EOwnerKind::Shared && Gives != EOwnerKind::SharedBuffer)
          return false;
        const auto Calls = parentsOf(Context, *Access);
        const auto *Call =
            Calls.size() == 1 ? Calls[0].get<CXXMemberCallExpr>() : nullptr;
        if (!Call)
          return false;
        Below = Call;
        At = Above(Below, Below);
        continue;
      }
      if (const auto *Assign = dyn_cast<CXXOperatorCallExpr>(At)) {
        if (Assign->getOperator() != OO_Equal || Assign->getNumArgs() != 2)
          return false;
        // (Into what it is reached through: a member, an element of one
        // `m_Watches[Descriptor] = pWatch`, a subscript or an accessor of
        // such, a dereference; or a variable that isn't local.)
        const Expr *Into = Assign->getArg(0)->IgnoreParenImpCasts();
        for (int Step = 0; Into && Step < 8; ++Step) {
          if (isa<MemberExpr, UnaryOperator>(Into))
            return true;
          if (const auto *Subscript = dyn_cast<ArraySubscriptExpr>(Into)) {
            Into = Subscript->getBase()->IgnoreParenImpCasts();
            continue;
          }
          if (const auto *Call = dyn_cast<CXXOperatorCallExpr>(Into);
              Call && Call->getNumArgs() > 0 &&
              (Call->getOperator() == OO_Subscript ||
               Call->getOperator() == OO_Star ||
               Call->getOperator() == OO_Arrow)) {
            Into = Call->getArg(0)->IgnoreParenImpCasts();
            continue;
          }
          if (const auto *Call = dyn_cast<CXXMemberCallExpr>(Into);
              Call && Call->getImplicitObjectArgument()) {
            Into = Call->getImplicitObjectArgument()->IgnoreParenImpCasts();
            continue;
          }
          break;
        }
        const auto *Named = dyn_cast_or_null<DeclRefExpr>(Into);
        const auto *Variable =
            Named ? dyn_cast<VarDecl>(Named->getDecl()) : nullptr;
        return Variable && !Variable->hasLocalStorage();
      }
      if (!isa<CXXConstructExpr, MaterializeTemporaryExpr, CXXBindTemporaryExpr,
               ExprWithCleanups, ImplicitCastExpr, ParenExpr>(At))
        return false;
      Below = cast<Expr>(At);
      At = Above(Below, Below);
    }
    return false;
  };
  struct CNames : TCVisitOnce<CNames> {
    const VarDecl *Owner;
    llvm::SmallVector<const DeclRefExpr *, 8> Found;
    bool shouldVisitImplicitCode() const { return true; }
    bool shouldVisitLambdaBody() const { return false; }
    bool VisitDeclRefExpr(DeclRefExpr *E) {
      if (E->getDecl() == Owner)
        Found.push_back(E);
      return true;
    }
  } Names;
  Names.Owner = Owner;
  Names.TraverseStmt(const_cast<Stmt *>(Body));
  bool bLeaves = false;
  for (const DeclRefExpr *Name : Names.Found) {
    const Expr *Below = Name;
    const Stmt *At = Above(Name, Below);
    // Released: a member function declared so called on it.
    if (const auto *Member = dyn_cast_or_null<MemberExpr>(At)) {
      const auto *Method = dyn_cast<CXXMethodDecl>(Member->getMemberDecl());
      const IdentifierInfo *Identifier =
          Method ? Method->getIdentifier() : nullptr;
      if (Method &&
          (releasesOwned(Method) || (Kind == EOwnerKind::Unique && Identifier &&
                                     Identifier->getName() == "release" &&
                                     Method->getParent()->isInStdNamespace())))
        bLeaves = true;
    }
    // Moved from.
    if (const auto *Call = dyn_cast_or_null<CallExpr>(At);
        Call && Call->isXValue() && isRecognisedMoveOrForward(Call))
      bLeaves = true;
    if (const auto *Cast = dyn_cast_or_null<ExplicitCastExpr>(At);
        Cast && Cast->isXValue())
      bLeaves = true;
    // Of a shared owner: copied into what leaves.
    if (bShared && CopiedOut(Name, 0))
      bLeaves = true;
    if (bLeaves)
      break;
  }
  astCache<COwnershipLeaves>(Context).Of[Owner] = bLeaves;
  return bLeaves;
}

void CVerification::holderOfPlace(unsigned Id, CHolders &Into) {
  const CPlace &Place = Solver.place(Id);
  switch (Place.Root) {
  case ERoot::Local:
  case ERoot::Temporary:
    break;
  case ERoot::ParamReferent:
  case ERoot::This:
  case ERoot::Global:
  case ERoot::ThreadLocal:
  case ERoot::Captured:
  case ERoot::ReturnSlot:
  case ERoot::StaticLiteral:
  case ERoot::Heap:
  case ERoot::Exception:
  case ERoot::MakerObject:
  case ERoot::Synthetic:
    Into.Within.push_back({-1, false});
    return;
  }
  // From the place out to its root: the innermost object it is within that
  // isn't the function's own storage, and a closure's capture.
  for (int At = static_cast<int>(Id); At >= 0;
       At = Solver.parentOf(static_cast<unsigned>(At))) {
    const CPlace &Each = Solver.place(static_cast<unsigned>(At));
    const int Up = Solver.parentOf(static_cast<unsigned>(At));
    // What an owner (shared, weak, unique) owns, below its place (an owner
    // access's result designates the owner): it may outlive the owner;
    // except what a local unique owner owns that keeps it to its scope's
    // end (ownershipLeaves): it ends with that local, which holds it.
    if (static_cast<unsigned>(At) != Id) {
      switch (
          ownerKindOf(Solver.placeType(static_cast<unsigned>(At)), Context)) {
      case EOwnerKind::Unique:
        if (Each.Root == ERoot::Local && Each.Path.empty())
          if (const auto *Owner = dyn_cast_or_null<VarDecl>(Each.anchorDecl());
              Owner && shortLivedLocal(Owner) &&
              !ownershipLeaves(Owner, Context))
            break;
        [[fallthrough]];
      case EOwnerKind::Shared:
      case EOwnerKind::SharedBuffer:
        // What a local shared owner owns ends with the last local that
        // shares it, when none of them leaves (every owner is a local that
        // stays, ownershipLeaves, localOwnerStaysLocal): it is held by those
        // locals as a unique owner's is.
        if (Each.Root == ERoot::Local && Each.Path.empty())
          if (const auto *Owner = dyn_cast_or_null<VarDecl>(Each.anchorDecl());
              Owner && shortLivedLocal(Owner) &&
              !ownershipLeaves(Owner, Context) &&
              localOwnerStaysLocal(Owner, Context))
            break;
        [[fallthrough]];
      case EOwnerKind::Weak:
        Into.Within.push_back({At, true});
        return;
      case EOwnerKind::Buffer:
      case EOwnerKind::None:
        break;
      }
    }
    // What a pointer of it points to: the function's own only through a
    // member declared DMibOwnedPart or a buffer owner (its elements).
    if (!Each.Path.empty() && Each.Path.back().Kind == EStep::Deref &&
        Up >= 0) {
      const CPlace &Held = Solver.place(static_cast<unsigned>(Up));
      const auto *Member =
          !Held.Path.empty() && Held.Path.back().Kind == EStep::Field
              ? dyn_cast_or_null<FieldDecl>(Held.Path.back().Declaration)
              : nullptr;
      if (!ownedPartMember(Member) &&
          ownerKindOf(Solver.placeType(static_cast<unsigned>(Up)), Context) !=
              EOwnerKind::Buffer) {
        Into.Within.push_back({At, false});
        return;
      }
    }
    // A capture of a closure made here: of one that leaves, it leaves; of
    // one that doesn't, held by the locals that keep the closure (none: it
    // ends with the full expression or the scope that makes it).
    if (Up >= 0)
      if (const auto Closure = ClosurePlaces.find(static_cast<unsigned>(Up));
          Closure != ClosurePlaces.end()) {
        if (KeptLeavingClosures.contains(static_cast<unsigned>(Up))) {
          Into.Within.push_back({-1, false});
          return;
        }
        Into.bOwn = true;
        for (const VarDecl *Local :
             closureHolders(lambdaOfClosure(Closure->second, Context), Context))
          if (!llvm::is_contained(Into.Locals, Local))
            Into.Locals.push_back(Local);
        // (The closure object itself is held where it is: its own root.)
      }
  }
  Into.bOwn = true;
  if (Place.Root == ERoot::Local)
    if (const auto *Local = dyn_cast_or_null<VarDecl>(Place.anchorDecl());
        Local && !llvm::is_contained(Into.Locals, Local))
      Into.Locals.push_back(Local);
}

void CVerification::holdersOf(const CValue &Destination, CState &S,
                              CHolders &Into, unsigned Depth) {
  for (const CTarget Target : Destination.Targets)
    switch (Target.kind()) {
    case ETarget::Null:
      break;
    case ETarget::Place:
      holderOfPlace(Target.id(), Into);
      break;
    case ETarget::Unknown: {
      // (C-N2's conservative assumption: the result of a member function
      // that doesn't declare where it comes from designates its object.)
      const CInstruction *Made = Solver.siteInstruction(Target.id());
      const auto *Method =
          Made && Made->Op == EOp::Call
              ? dyn_cast_or_null<CXXMethodDecl>(Made->Declaration)
              : nullptr;
      if (Depth < 4 && Method && Method->isImplicitObjectMemberFunction() &&
          !isa<CXXConstructorDecl>(Method) && !Made->Operands.empty() &&
          (Method->getReturnType()->isReferenceType() ||
           Method->getReturnType()->isPointerType()) &&
          !declaresResultSources(Method)) {
        holdersOf(Solver.valueOf(S, Made->Operands[0]), S, Into, Depth + 1);
        break;
      }
      Into.Within.push_back({-1, false});
      break;
    }
    case ETarget::Uninit:
    case ETarget::Function:
      Into.Within.push_back({-1, false});
      break;
    }
  Into.bLeaves = !Into.Within.empty();
}

bool CVerification::withinHeldObject(unsigned Place,
                                     const CHolders &Holders) const {
  return llvm::any_of(Holders.Within, [&](const std::pair<int, bool> &Object) {
    if (Object.first < 0)
      return false;
    for (int At = static_cast<int>(Place); At >= 0;
         At = Solver.parentOf(static_cast<unsigned>(At)))
      if (At == Object.first)
        return !Object.second || static_cast<unsigned>(At) != Place;
    return false;
  });
}

bool CVerification::leavesBeyond(unsigned Place,
                                 const CHolders &Holders) const {
  return llvm::any_of(Holders.Within, [&](const std::pair<int, bool> &Object) {
    if (Object.first < 0)
      return true;
    CHolders One;
    One.Within.push_back(Object);
    return !withinHeldObject(Place, One);
  });
}

const ValueDecl *
CVerification::pointerCalleeDeclaration(const CInstruction &Call) const {
  // What the callee value is: a load of a variable, a member or a parameter
  // holding a pointer (`m_fFunction(...)`, `pTable->m_fFunction(...)`).
  const CInstruction *Load = Call.Callee.Kind == EOperand::Register
                                 ? definition(Call.Callee)
                                 : nullptr;
  if (!Load || Load->Op != EOp::Load)
    return nullptr;
  if (Load->Target.Kind == EOperand::Register) {
    const CInstruction *Member = definition(Load->Target);
    return Member && Member->Op == EOp::Field
               ? dyn_cast_or_null<FieldDecl>(Member->Declaration)
               : nullptr;
  }
  if (Load->Target.Kind != EOperand::Place &&
      Load->Target.Kind != EOperand::Address)
    return nullptr;
  const CPlace &Place = Solver.place(Load->Target.Id);
  if (!Place.Path.empty() && Place.Path.back().Kind == EStep::Field)
    return dyn_cast_or_null<FieldDecl>(Place.Path.back().Declaration);
  return Place.Path.empty()
             ? dyn_cast_or_null<ValueDecl>(declarationNamed(Place))
             : nullptr;
}

void CVerification::constParameterKept(const CInstruction &Instruction,
                                       unsigned iOperand, CState &S,
                                       const CValue &Own) {
  if (!hasRow(Rows, EAnnotation::KeepsArgument, ECell::Leaving,
              ESite::ConstParameterKept))
    return;
  // Kept by a store or returned (else given to a keeping parameter, or what
  // can't be told).
  bool bStored = false;
  bool bReturned = false;
  // Where it is put (a store's destination, the object that keeps it): of
  // the function's own storage only (bOwnHolders), still the call's; a local
  // of the function it designates is then kept only by a holder that
  // outlives it (local lifetime).
  CHolders Holders;
  bool bOwnHolders = false;
  // Of a parameter declared DMibKeepsArgument it is given to: whether the
  // object it designates is kept itself, and what is kept of what a copy of
  // its value refers to.
  bool bGiven = false;
  bool bKeptItself = true;
  // Given to a parameter of a free function declared DMibKeepsArgument (not
  // of a constructor or a member function, whose object keeps it, nor a
  // copy), written without a template parameter: the argument itself is
  // kept beyond the call, a local given by reference as one given by address.
  bool bFreeKeeps = false;
  // Held by the result object of a call (bIntoResult): a local given so is
  // kept where the result is.
  bool bHeldByResult = false;
  CValue Carried;
  // What objects in it designate by what they keep (the solver's keptBy, of
  // each place and what holds it), and of a value read out of such an
  // object, what the object designates.
  auto Designated = [&](const CValue &Of) {
    CValue Out;
    llvm::SmallVector<unsigned, 8> Work;
    llvm::DenseSet<unsigned> Seen;
    for (const CTarget Target : Of.Targets)
      if (Target.kind() == ETarget::Place)
        Work.push_back(Target.id());
    while (!Work.empty() && Seen.size() < 64) {
      const unsigned Each = Work.pop_back_val();
      for (int At = static_cast<int>(Each); At >= 0;
           At = Solver.parentOf(static_cast<unsigned>(At))) {
        if (!Seen.insert(static_cast<unsigned>(At)).second)
          break;
        // (A closure that leaves: its captures are judged where they are
        // stored into it.)
        if (KeptLeavingClosures.contains(static_cast<unsigned>(At)))
          continue;
        if (const CValue *Kept = Solver.keptBy(static_cast<unsigned>(At)))
          for (const CTarget Target : Kept->Targets) {
            Out.add(Target);
            if (Target.kind() == ETarget::Place)
              Work.push_back(Target.id());
          }
      }
    }
    return Out;
  };
  // What an object copied whole carries: what it designates (Designated),
  // and of one of the function's own storage what its members hold (the
  // solver's carried: what every cell of it holds), and what that
  // designates.
  auto Copied = [&](const CValue &Of) {
    CValue Out = Designated(Of);
    CValue Contents;
    for (const CTarget Target : Solver.carried(S, Of).Targets)
      if (llvm::none_of(Of.Targets, [&](const CTarget Each) {
            return Each.kind() == Target.kind() && Each.id() == Target.id();
          }))
        Contents.add(Target);
    Out.join(Designated(Contents));
    Out.join(Contents);
    return Out;
  };
  switch (Instruction.Op) {
  // Stored into the function's own storage (holderOfPlace): still the
  // call's; into anything else (a member, a global, what a pointer or an
  // owner designates, a capture of a closure that leaves), kept.
  case EOp::Store: {
    if (iOperand != 0)
      return;
    bStored = true;
    const CValue Destination = Solver.valueOf(S, Instruction.Target);
    holdersOf(Destination, S, Holders);
    bOwnHolders = Holders.bOwn && !Holders.bLeaves;
    // Stored into what can't carry a view (canReferBack of the destination's
    // type: an arithmetic, enumeration or other view-free value): a copy of
    // a value read out of or computed from it keeps nothing, unless the
    // value is an address made an integer by a cast written here. The
    // destination's type is the type an assignment's left side is written
    // as, or of each place it designates (one predicate for a parameter's
    // and a local's path: `o_Map[i] = nBatch;` through a subscript whose
    // element can't be told).
    const bool bViewFreeWritten =
        !Instruction.Type.isNull() &&
        !canReferBack(Instruction.Type.getNonReferenceType(), Context);
    if ((bViewFreeWritten ||
         (!Destination.Targets.empty() &&
          llvm::all_of(Destination.Targets,
                       [&](const CTarget Target) {
                         if (Target.kind() != ETarget::Place)
                           return false;
                         const QualType Type = Solver.placeType(Target.id());
                         return !Type.isNull() && !canReferBack(Type, Context);
                       }))) &&
        !addressMadeInteger(Instruction.OperandSources.empty()
                                ? nullptr
                                : Instruction.OperandSources[0]))
      return;
    break;
  }
  // Returned by reference or pointer: the caller can keep it.
  case EOp::Ret: {
    const auto *Function = dyn_cast_or_null<FunctionDecl>(IR.Owner);
    if (!Function || (!Function->getReturnType()->isReferenceType() &&
                      !Function->getReturnType()->isPointerType()))
      return;
    // A pointer to a function is code with static storage duration, never a
    // view of an object: nothing it is read from ends with that object.
    if (Function->getReturnType()->isFunctionPointerType() ||
        Function->getReturnType()->isFunctionReferenceType())
      return;
    bReturned = true;
    break;
  }
  // Given to a parameter declared to keep it.
  case EOp::Call:
  case EOp::Construct: {
    const auto *Callee =
        dyn_cast_or_null<FunctionDecl>(Instruction.Declaration);
    // A call through a function pointer or a pointer to member declared with
    // its parameters (D28): they carry the annotations as a declared
    // function's do.
    if (!Callee && Instruction.Op == EOp::Call &&
        static_cast<ECall>(Instruction.Kind) == ECall::Indirect &&
        iOperand < Instruction.Operands.size()) {
      const llvm::SmallVector<const ParmVarDecl *, 4> Declared =
          declaredPointerParameters(pointerCalleeDeclaration(Instruction));
      if (iOperand >= Declared.size() ||
          !llvm::any_of(Declared[iOperand]->specific_attrs<AnnotateAttr>(),
                        [](const AnnotateAttr *Attribute) {
                          return Attribute->getAnnotation() ==
                                 AnnotationKeepsArgument;
                        }))
        return;
      const ParmVarDecl *Parameter = Declared[iOperand];
      bKeptItself = !Parameter->getType()->isDependentType();
      bFreeKeeps = bKeptItself;
      if (canReferBack(Parameter->getType().getNonReferenceType(), Context))
        Carried =
            Parameter->getType()->isReferenceType() ? Solver.load(S, Own) : Own;
      if (!bKeptItself && Carried.Targets.empty())
        return;
      bGiven = !bReturned;
      break;
    }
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
    // Given to a parameter declared DMibReturnsPart() or DMibForwardsArgument
    // (or, of the object form, the object) of a call whose result is a class
    // by value: the result object contains it, or holds a view of it.
    const bool bObjectOperand = iOperand == 0 && Offset == 1;
    const bool bByValueResult = Instruction.Op == EOp::Call &&
                                (Instruction.Target.Kind == EOperand::Place ||
                                 Instruction.Target.Kind == EOperand::Object) &&
                                !Callee->getReturnType()->isReferenceType() &&
                                !Callee->getReturnType()->isPointerType();
    if (bObjectOperand
            ? !(bByValueResult && resultDesignatesObject(Callee))
            : iOperand < Offset || iOperand - Offset >= Callee->getNumParams())
      return;
    // A free function (no object) whose parameter is declared to keep what it
    // is given and that returns an object by value that can hold a view (a
    // filter closure made of what it is given): the result keeps it, where the
    // result is a temporary the same full expression consumes (given to a
    // parameter that runs it in place, or discarded: nothing outlives the
    // expression); anywhere else a keeping free function keeps it beyond.
    const bool bResultKeeps =
        bByValueResult && !bObjectOperand && !Method &&
        keepsArgument(Callee, iOperand - Offset) &&
        canReferBack(Callee->getReturnType().getNonReferenceType(), Context) &&
        isa_and_nonnull<CallExpr>(Instruction.Source) &&
        temporaryResultConsumedInPlace(cast<CallExpr>(Instruction.Source),
                                       Context);
    const bool bIntoResult =
        bByValueResult &&
        (bObjectOperand || bResultKeeps ||
         resultDesignatesParameter(Callee, iOperand - Offset));
    // A copy or move the compiler makes (not user-provided) copies what the
    // object it copies designates (the solver's keptBy), nothing else.
    const bool bCopy = !bObjectOperand && copiesDesignations(Callee);
    const bool bKeeps =
        !bObjectOperand && keepsArgument(Callee, iOperand - Offset);
    if (!bCopy && !bIntoResult && !bKeeps)
      return;
    // What the parameter keeps: the object its argument designates
    // (keepsArgumentItself), and what a copy of its value can refer to, by
    // its instantiated type (canReferBack): of a reference what the referent
    // holds, of a pointer what it points to. A copy of a plain value keeps
    // nothing.
    // Of a constructor or a non-static member function: the object keeps it
    // (the solver's keptBy). The object in the function's own storage (a
    // local, a temporary) keeps nothing beyond the function: what is done
    // with that object is judged as done with the argument; the function's
    // result object: returned; anywhere else: kept there.
    const bool bObjectKeeps =
        Instruction.Op == EOp::Construct || Offset == 1 || bIntoResult;
    if (bObjectKeeps) {
      const CValue Object =
          Solver.valueOf(S, Instruction.Op == EOp::Construct || bIntoResult
                                ? Instruction.Target
                                : Instruction.Operands[0]);
      bool bOwnStorage = !Object.Targets.empty();
      bool bResult = false;
      CHolders Objects;
      for (const CTarget Target : Object.Targets) {
        // What a local owner gives by `->`, `*` or `f_Get()` (an access that
        // declares nowhere what it gives: the owner's object): held by the
        // owner, which ends with its scope when it and every owner that
        // shares it stays local.
        if (Target.kind() == ETarget::Unknown) {
          const CInstruction *Site = Solver.siteInstruction(Target.id());
          const auto *Access =
              Site && Site->Op == EOp::Call
                  ? dyn_cast_or_null<CXXMethodDecl>(Site->Declaration)
                  : nullptr;
          const VarDecl *LocalOwner = nullptr;
          if (Access && !Site->Operands.empty() &&
              (Access->getOverloadedOperator() == OO_Arrow ||
               Access->getOverloadedOperator() == OO_Star ||
               (Access->getIdentifier() &&
                Access->getName() == "f_Get"))) {
            const CValue Owners = Solver.valueOf(S, Site->Operands[0]);
            if (Owners.Targets.size() == 1 &&
                Owners.Targets[0].kind() == ETarget::Place) {
              const CPlace &OwnerPlace = Solver.place(Owners.Targets[0].id());
              const auto *Variable = dyn_cast_or_null<VarDecl>(
                  OwnerPlace.Root == ERoot::Local && OwnerPlace.Path.empty()
                      ? OwnerPlace.anchorDecl()
                      : nullptr);
              const EOwnerKind Kind =
                  Variable ? ownerKindOf(Variable->getType(), Context)
                           : EOwnerKind::None;
              if (Variable && shortLivedLocal(Variable) &&
                  (Kind == EOwnerKind::Unique ||
                   Kind == EOwnerKind::Shared ||
                   Kind == EOwnerKind::SharedBuffer) &&
                  !ownershipLeaves(Variable, Context) &&
                  (Kind == EOwnerKind::Unique ||
                   localOwnerStaysLocal(Variable, Context)))
                LocalOwner = Variable;
            }
          }
          if (LocalOwner) {
            Objects.bOwn = true;
            if (!llvm::is_contained(Objects.Locals, LocalOwner))
              Objects.Locals.push_back(LocalOwner);
            continue;
          }
          bOwnStorage = false;
          break;
        }
        if (Target.kind() != ETarget::Place) {
          bOwnStorage = false;
          break;
        }
        if (Solver.place(Target.id()).Root == ERoot::ReturnSlot) {
          bResult = true;
          continue;
        }
        holderOfPlace(Target.id(), Objects);
      }
      bOwnStorage = bOwnStorage && Objects.Within.empty();
      // (The object in the function's own storage: what is done with it is
      // done with the argument; of a local it designates, kept by that
      // object, which may outlive it.)
      if (bOwnStorage && !bResult) {
        Holders = std::move(Objects);
        bOwnHolders = true;
      }
      bReturned = bOwnStorage && bResult;
    }
    // (Of the result: the object, and what a reference or pointer argument
    // designates itself; of an object by value, what it designates.)
    if (bIntoResult && !bKeeps) {
      const ParmVarDecl *Parameter =
          bObjectOperand ? nullptr : Callee->getParamDecl(iOperand - Offset);
      bKeptItself = !Parameter || Parameter->getType()->isReferenceType() ||
                    Parameter->getType()->isPointerType();
      Carried = Designated(Own);
      if (!bKeptItself && Carried.Targets.empty())
        return;
      bGiven = !bReturned;
      bHeldByResult = bKeptItself;
      break;
    }
    const ParmVarDecl *Parameter = Callee->getParamDecl(iOperand - Offset);
    bKeptItself = !bCopy && keepsArgumentItself(Callee, iOperand - Offset);
    bFreeKeeps = bKeptItself && !bObjectKeeps && !bIntoResult;
    if (bCopy)
      Carried = Copied(Own);
    else if (canReferBack(Parameter->getType().getNonReferenceType(), Context))
      Carried =
          Parameter->getType()->isReferenceType() ? Solver.load(S, Own) : Own;
    if (!bKeptItself && Carried.Targets.empty())
      return;
    bGiven = !bReturned;
    break;
  }
  case EOp::RampRet:
  case EOp::Unknown:
    break;
  default:
    return;
  }
  // Returned: given back as declared (DMibReturnsPart(), a move or a
  // forward), else reported as returned (Unproven); kept otherwise
  // (Unfollowed).
  const auto *Owner = dyn_cast_or_null<FunctionDecl>(IR.Owner);
  // What a parameter declared DMibStaticStorage designates has static storage
  // and never ends: kept by a member or variable declared so, or returned
  // from a function whose result is declared so, it is no lifetime question
  // (callers give it what is static; what is kept is that again).
  auto KeptAsStatic = [&](const ParmVarDecl *Parameter) {
    if (!staticStorageOfDeclaration(Parameter))
      return false;
    if (bReturned)
      return Owner && staticStorageOfDeclaration(Owner);
    if (!bStored)
      return false;
    // The member it is stored into, named by a place, or by a member step on
    // an object a pointer designates (`pPreBlock->m_pFile = _pFile`): any
    // object's, the member's own declaration deciding.
    if (Instruction.Target.Kind == EOperand::Register) {
      const CInstruction *Member = definition(Instruction.Target);
      return Member && Member->Op == EOp::Field &&
             staticStorageOfDeclaration(Member->Declaration);
    }
    if (Instruction.Target.Kind != EOperand::Place ||
        Instruction.Target.Id >= IR.Places.size())
      return false;
    const CPlace &Into = Solver.place(Instruction.Target.Id);
    const Decl *Held = Into.Path.empty() ? Into.anchorDecl() : nullptr;
    if (!Into.Path.empty() && Into.Path.back().Kind == EStep::Field)
      Held = Into.Path.back().Declaration;
    return Held && staticStorageOfDeclaration(Held);
  };
  auto Kept = [&](const ParmVarDecl *Parameter, unsigned At) {
    // (Held by the function's own storage only: still the call's.)
    if (bOwnHolders)
      return;
    if (KeptAsStatic(Parameter))
      return;
    if (bReturned && returnedAsDeclared(Owner, Parameter))
      return;
    // (The callee side of a function declared DMibUnverified: its own
    // parameters' declarations are taken as given, unverifiedSkips.)
    if (unverifiedFunction(Owner))
      return;
    report(bReturned ? CRowFinding::EKind::Unproven
                     : CRowFinding::EKind::Unfollowed,
           Instruction, At, Parameter, EAnnotation::KeepsArgument);
  };
  // A pointer parameter's value, loaded from its own (unchanged) slot,
  // through conversions that keep it.
  if (iOperand < Instruction.Operands.size() && bKeptItself) {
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
        Kept(Parameter, iOperand);
      break;
    }
  }
  CValue ReadFrom;
  if (iOperand < Instruction.Operands.size() && !bGiven) {
    COperand Given = Instruction.Operands[iOperand];
    for (int Depth = 0; Depth < 8; ++Depth) {
      const CInstruction *Made = definition(Given);
      if (!Made)
        break;
      if (Made->Op == EOp::Load && Made->Target.Kind == EOperand::Place) {
        ReadFrom.add(CTarget::make(ETarget::Place, Made->Target.Id, false));
        break;
      }
      if (Made->Op == EOp::Load || Made->Op == EOp::Addr ||
          Made->Op == EOp::Deref)
        Given = Made->Target;
      else if (Made->Op == EOp::Pointer && !Made->Operands.empty())
        Given = Made->Operands[0];
      else
        break;
    }
  }
  CValue KeptValue = bKeptItself ? Own : CValue();
  KeptValue.join(Carried);
  // (An object given by value: the object, whose designations it keeps.)
  CValue Objects = KeptValue;
  if (bGiven && iOperand < Instruction.Operands.size() &&
      Instruction.Operands[iOperand].Kind == EOperand::Object)
    Objects.add(CTarget::make(ETarget::Place, Instruction.Operands[iOperand].Id,
                              false));
  CValue Designations = Designated(Objects);
  Designations.join(Designated(ReadFrom));
  KeptValue.join(Designations);
  for (const CTarget Target : KeptValue.Targets) {
    if (Target.kind() != ETarget::Place)
      continue;
    const CPlace &Place = Solver.place(Target.id());
    // A pointer parameter's own slot (captured by reference, its address
    // kept): what it points to can be read through it after the call.
    if (Place.Root == ERoot::Local && Place.Path.empty() && !bReturned)
      if (const auto *Pointer =
              dyn_cast_or_null<ParmVarDecl>(declaredAs(Place.anchorDecl()));
          Pointer && Pointer->getType()->isPointerType() &&
          dyn_cast<Decl>(Pointer->getDeclContext()) == IR.Owner &&
          carries(Pointer, EAnnotation::KeepsArgument)) {
        Kept(Pointer, iOperand < Instruction.Operands.size() ? iOperand : ~0u);
        continue;
      }
    // What a pointer parameter points to, as its own (unchanged) slot
    // stepped `Deref`: a value of it copied into what is kept.
    if (Place.Root == ERoot::Local && !Place.Path.empty() &&
        Place.Path.front().Kind == EStep::Deref) {
      const auto *Pointer =
          dyn_cast_or_null<ParmVarDecl>(declaredAs(Place.anchorDecl()));
      int Slot = static_cast<int>(Target.id());
      while (Solver.parentOf(static_cast<unsigned>(Slot)) >= 0)
        Slot = Solver.parentOf(static_cast<unsigned>(Slot));
      if (Pointer && Pointer->getType()->isPointerType() &&
          dyn_cast<Decl>(Pointer->getDeclContext()) == IR.Owner &&
          carries(Pointer, EAnnotation::KeepsArgument) &&
          partOfItsRoot(Solver, Target.id(), 1, Context) &&
          llvm::none_of(Stores, [&](const CInstruction *Store) {
            return Store->Target.Kind == EOperand::Place &&
                   Store->Target.Id == static_cast<unsigned>(Slot);
          }))
        Kept(Pointer, iOperand < Instruction.Operands.size() ? iOperand : ~0u);
      continue;
    }
    if (Place.Root != ERoot::ParamReferent)
      continue;
    const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(Place.anchorDecl());
    // (What a raw pointer or reference member of it points to isn't a part
    // of it, partOfItsRoot; of a reference to a pointer, what that pointer
    // points to is what the argument designates.)
    if (!partOfItsRoot(
            Solver, Target.id(),
            Parameter &&
                    Parameter->getType().getNonReferenceType()->isPointerType()
                ? 1
                : 0,
            Context))
      continue;
    if (Parameter &&
        dyn_cast<Decl>(Parameter->getDeclContext()) == IR.Owner &&
        carries(Parameter, EAnnotation::KeepsArgument))
      Kept(Parameter, iOperand < Instruction.Operands.size() ? iOperand : ~0u);
  }
  // A local of the function (its address, a view of a part of it; given
  // back by a call that gives it back by its declaration, givenBackLocal;
  // what a copy of a value given to a parameter declared DMibKeepsArgument
  // refers to; what an object keeps) held where it can be read after it
  // ends: stored or kept outside the function's own storage (not within the
  // same object it is a part of, N2), returned, or held by a local that
  // outlives it (declared in a scope enclosing its own).
  if (!bStored && !bReturned && !bGiven)
    return;
  // (Of what is given, what the parameter keeps; of what is stored or
  // returned, itself, or of an object copied, what the copy carries.)
  CValue LocalsKept =
      (bGiven && !bHeldByResult) || !bKeptItself ? Carried : Own;
  if (bHeldByResult)
    LocalsKept.join(Carried);
  if (bFreeKeeps)
    LocalsKept.join(Own);
  LocalsKept.join(Designations);
  for (const CTarget Target : LocalsKept.Targets) {
    if (Target.kind() != ETarget::Place)
      continue;
    const CPlace &Place = Solver.place(Target.id());
    const auto *Local = Place.Root == ERoot::Local &&
                                partOfItsRoot(Solver, Target.id(), 0, Context)
                            ? dyn_cast_or_null<VarDecl>(Place.anchorDecl())
                            : nullptr;
    if (!shortLivedLocal(Local) ||
        dyn_cast<Decl>(Local->getDeclContext()) != IR.Owner)
      continue;
    // (An owner whose ownership leaves before its scope ends: what it owned
    // doesn't end with it.)
    if (ownershipLeaves(Local, Context))
      continue;
    // (Kept only by the function's own storage: by a local that outlives
    // it.)
    const VarDecl *Holder = nullptr;
    if (bOwnHolders) {
      for (const VarDecl *Each : Holders.Locals)
        if (!Holder && outlivesLocal(Each, Local, Context))
          Holder = Each;
      if (!Holder)
        continue;
    } else if (bStored && !leavesBeyond(Target.id(), Holders))
      continue;
    const bool bDesignated =
        llvm::any_of(Designations.Targets, [&](const CTarget Each) {
          return Each.kind() == ETarget::Place && Each.id() == Target.id();
        });
    report(bReturned ? CRowFinding::EKind::Unproven
           : bGiven || !Designations.Targets.empty()
               ? CRowFinding::EKind::NoValue
               : CRowFinding::EKind::Unfollowed,
           Instruction, iOperand < Instruction.Operands.size() ? iOperand : ~0u,
           Local, EAnnotation::KeepsArgument, Holder,
           !bGiven && !bHeldByResult && !bDesignated &&
               !Solver.givenBackLocal(Local));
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
  // where the const-view condition reaches the call: its form shows no view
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
  // conditional, a conversion), where the lowering didn't find the const-view
  // condition at the formation. Nothing else makes a view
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

/// Whether \p Place is a member of a closure (one step: a field of a lambda's
/// class).
static bool isLambdaMember(const CPlace &Place) {
  if (Place.Path.size() != 1 || Place.Path[0].Kind != EStep::Field)
    return false;
  const auto *Field = dyn_cast_or_null<FieldDecl>(Place.Path[0].Declaration);
  const auto *Closure =
      Field ? dyn_cast<CXXRecordDecl>(Field->getParent()) : nullptr;
  return Closure && Closure->isLambda();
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
        // (Its own making: a temporary of a type-erased class constructed
        // from a callable, the one construction that writes it whole.)
        // (Or a capture by copy of a closure, constructed into its member.)
        if ((In(Each.Target) &&
             !(Each.Op == EOp::Construct && Each.Target.Id == Closure) &&
             !(Each.Op == EOp::Construct &&
               Each.Target.Kind == EOperand::Place &&
               Solver.parentOf(Each.Target.Id) == static_cast<int>(Closure) &&
               isLambdaMember(Solver.place(Each.Target.Id)))) ||
            In(Each.Callee))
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
  // with: the function's own body, each return (of a lambda's call operator
  // too, its parameters declared like any function's).
  if (Function &&
      (IR.Kind == ERootKind::Function || IR.Kind == ERootKind::Lambda) &&
      hasRow(Rows, EAnnotation::ReturnsPart, ECell::Sink, ESite::Return) &&
      carries(Function, EAnnotation::ReturnsPart)) {
    PartFunction = Function;
    PartReturn = &Instruction;
    // Each return a part of a source declared DMibReturnsPart(), or reached
    // from one declared DMibReturnsReachable() (any chain of members and
    // dereferences, static storage, null): one of them answers it.
    bool bProven =
        returnsPart(Function) && partReturned(Instruction.Operands[0]);
    if (!bProven && returnsReachable(Function)) {
      bReachableMode = true;
      bProven = partReturned(Instruction.Operands[0]);
      bReachableMode = false;
    }
    // A part of a view is what it designates: reached from its own
    // subobjects.
    if (!bProven && returnsPart(Function) && viewPartAccessor(Function)) {
      bReachableMode = true;
      bObjectSource = true;
      bProven = partReturned(Instruction.Operands[0]);
      bObjectSource = false;
      bReachableMode = false;
    }
    PartReturn = nullptr;
    prove(EAnnotation::ReturnsPart, bProven, Instruction, 0, Function);
  }
  // `DMibFreshStorage`: the result is new storage, so a return that provably
  // is a part of a parameter or of the object contradicts it; what can't be
  // told is trusted.
  if (Function && IR.Kind == ERootKind::Function &&
      hasRow(Rows, EAnnotation::FreshStorage, ECell::Sink, ESite::Return) &&
      freshStorageFunction(Function) &&
      Instruction.Operands[0].Kind != EOperand::Null) {
    PartFunction = Function;
    PartReturn = &Instruction;
    bFreshProbe = true;
    const bool bPart = partReturned(Instruction.Operands[0]);
    bFreshProbe = false;
    PartReturn = nullptr;
    if (bPart)
      report(CRowFinding::EKind::Unproven, Instruction, 0, Function,
             EAnnotation::FreshStorage);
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
      Annotation == EAnnotation::FreshStorage ||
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
      // gives proves nothing (a call of no function declared so). Otherwise
      // every arm, reached or not; an arm the lowering emitted nothing for
      // gives no value.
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
      // integer (an explicit cast is followed only when it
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
    // Stepped by a number: what it points to isn't a part by containment.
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
  // it is loaded from names (as `provenCallTarget`: one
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
  // The given form (CONTRACTS.md §2.8, after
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
         (bFreshProbe ||
          (bReachableMode
               ? resultReachableFromParameter(
                     PartFunction, Parameter->getFunctionScopeIndex())
               : returnsPartOfParameter(PartFunction,
                                        Parameter->getFunctionScopeIndex())));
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
  // (Of DMibReturnsReachable(), what has static storage too.)
  if (bReachableMode && !bNoStatic &&
      (Root.Root == ERoot::Global || Root.Root == ERoot::StaticLiteral))
    return true;
  const FieldDecl *Member =
      bReachableMode ? nullptr : returnsPartMember(PartFunction);
  const std::optional<StringRef> Name =
      bReachableMode ? std::nullopt : returnsPartName(PartFunction);
  const bool bObject =
      bFreshProbe ||
      (bReachableMode ? returnsReachableOfObject(PartFunction) || bObjectSource
                      : returnsPartOfObject(PartFunction));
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
  // (Reached from a source declared DMibReturnsReachable(): by any steps.)
  if (bReachableMode)
    return true;
  // Containment: a member that isn't `mutable` or a reference, a base, an
  // element; through a pointer only of a member whose pointee is a part
  // (memberPointeeIsPart: declared DMibOwnedPart); never somewhere the path
  // limit made unknown.
  for (const size_t First = i; i < Steps.size(); ++i)
    switch (Steps[i].Kind) {
    case EStep::Field:
      if (const auto *Field = dyn_cast_or_null<FieldDecl>(Steps[i].Declaration);
          !Field || Field->isMutable() || Field->getType()->isReferenceType())
        return false;
      break;
    case EStep::Base:
    case EStep::Element:
      break;
    case EStep::Deref: {
      const auto *Field =
          i > First && Steps[i - 1].Kind == EStep::Field
              ? dyn_cast_or_null<FieldDecl>(Steps[i - 1].Declaration)
              : nullptr;
      if (!Field || !memberPointeeIsPart(Field, Field->getType(), Context))
        return false;
      break;
    }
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
    return partHandle(Operand, Seen) || partResultObject(Operand.Id, Seen);
  // A result by value that isn't a pointer: the root parameter itself, as a
  // handle is (what isn't a glvalue or a pointer is judged as a handle).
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

bool CVerification::partResultObject(unsigned Place, CProofs &Seen) {
  // The result object itself, or a temporary: written once, by what makes
  // it (a named local can be changed after it is made: not followed).
  const CPlace &Made = Solver.place(Place);
  if (!Made.Path.empty() ||
      (Made.Root != ERoot::ReturnSlot && Made.Root != ERoot::Temporary))
    return false;
  const auto It = Writes.find(Place);
  if (It == Writes.end() || It->second.empty())
    return partAggregate(Place, Seen);
  for (const CInstruction *Write : It->second) {
    const auto *Constructor =
        dyn_cast_or_null<CXXConstructorDecl>(Write->Declaration);
    if (Write->Op != EOp::Construct || !Constructor ||
        Write->Target.Kind == EOperand::Register || Write->Target.Id != Place)
      return false;
    // A copy or move of what is contained: the result is it.
    if (Constructor->isCopyOrMoveConstructor() &&
        !keepsArgument(Constructor, 0)) {
      if (Write->Operands.empty())
        return false;
      const COperand &From = Write->Operands[0];
      if (partByValueSource(From))
        continue;
      if ((From.Kind == EOperand::Object || From.Kind == EOperand::Place ||
           From.Kind == EOperand::Address) &&
          From.Id != Place &&
          (partResultObject(From.Id, Seen) ||
           // A named local, aggregate initialized and never changed after.
           (Solver.place(From.Id).Root == ERoot::Local &&
            partAggregate(From.Id, Seen))))
        continue;
      return false;
    }
    // What the object keeps by its constructor's declaration, every one a
    // part or view of a declared source.
    bool bAny = false;
    for (unsigned i = 0;
         i < Constructor->getNumParams() && i < Write->Operands.size(); ++i) {
      if (!keepsArgument(Constructor, i))
        continue;
      if (!partContained(Write->Operands[i], Seen))
        return false;
      bAny = true;
    }
    if (!bAny)
      return false;
  }
  return true;
}

bool CVerification::partAggregate(unsigned Place, CProofs &Seen) {
  const CPlace &Made = Solver.place(Place);
  if (!Made.Path.empty())
    return false;
  if (Made.Root == ERoot::Local) {
    const auto *Variable = dyn_cast_or_null<VarDecl>(declarationNamed(Made));
    if (!Variable || isa<ParmVarDecl>(Variable) ||
        Variable->getType()->isReferenceType() ||
        Variable->isExceptionVariable())
      return false;
  } else if (Made.Root != ERoot::ReturnSlot && Made.Root != ERoot::Temporary)
    return false;
  // Whether \p Id is the object or a part of it (a member, a base, an
  // element, what a pointer member points to).
  auto Within = [&](unsigned Id) {
    for (int At = static_cast<int>(Id); At >= 0; At = Solver.parentOf(At))
      if (static_cast<unsigned>(At) == Place)
        return true;
    return false;
  };
  auto WithinOperand = [&](const COperand &Operand) {
    return (Operand.Kind == EOperand::Place ||
            Operand.Kind == EOperand::Address ||
            Operand.Kind == EOperand::Object) &&
           Within(Operand.Id);
  };
  bool bAny = false;
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Each : Block.Instructions) {
      if (Each.Op == EOp::Decl || Each.Op == EOp::Ends ||
          Each.Op == EOp::Unwound || Each.Op == EOp::EndLife ||
          Each.Op == EOp::InitDone || Each.Op == EOp::Ret)
        continue;
      // What names it: only a copy or move constructor reading it.
      const auto *Copy =
          Each.Op == EOp::Construct
              ? dyn_cast_or_null<CXXConstructorDecl>(Each.Declaration)
              : nullptr;
      for (unsigned i = 0; i < Each.Operands.size(); ++i)
        if (WithinOperand(Each.Operands[i]) &&
            !(Copy && Copy->isCopyOrMoveConstructor() && i == 0 &&
              !WithinOperand(Each.Target)))
          return false;
      if (Each.Op == EOp::Load || !WithinOperand(Each.Target))
        continue;
      // What writes it or a part of it.
      if (Each.Op != EOp::Store || Each.Operands.empty()) {
        // A construction, a call or a default: of a part that can't refer,
        // nothing to keep; the whole object is the constructors' (the caller's
        // other path).
        if (Each.Target.Id == Place ||
            canReferBack(Solver.placeType(Each.Target.Id), Context))
          return false;
        continue;
      }
      if (!canReferBack(Solver.placeType(Each.Target.Id), Context))
        continue;
      if (!partContained(Each.Operands[0], Seen))
        return false;
      bAny = true;
    }
  return bAny;
}

bool CVerification::partContained(const COperand &Given, CProofs &Seen) {
  if (partByValueSource(Given))
    return true;
  // What has static storage outlives any result.
  if ((Given.Kind == EOperand::Object || Given.Kind == EOperand::Place ||
       Given.Kind == EOperand::Address) &&
      (Solver.place(Given.Id).Root == ERoot::Global ||
       Solver.place(Given.Id).Root == ERoot::StaticLiteral))
    return true;
  if (const COperand *Moved = movedArgument(Given))
    return partContained(*Moved, Seen);
  if ((Given.Kind == EOperand::Object || Given.Kind == EOperand::Place ||
       Given.Kind == EOperand::Address) &&
      Solver.place(Given.Id).Root == ERoot::Temporary &&
      Solver.place(Given.Id).Path.empty())
    if (const auto It = Writes.find(Given.Id);
        It != Writes.end() && It->second.size() == 1 &&
        It->second.front()->Op == EOp::Construct &&
        !It->second.front()->Operands.empty())
      if (const auto *Copy = dyn_cast_or_null<CXXConstructorDecl>(
              It->second.front()->Declaration);
          Copy && Copy->isCopyOrMoveConstructor())
        return partContained(It->second.front()->Operands[0], Seen);
  return partProven(Given, Seen);
}

bool CVerification::partByValueSource(const COperand &Given) {
  COperand At = Given;
  // Its value: a load of it.
  if (At.Kind == EOperand::Register) {
    const CInstruction *Made = definition(At);
    if (!Made || Made->Op != EOp::Load)
      return false;
    At = Made->Target;
  }
  if (At.Kind != EOperand::Object && At.Kind != EOperand::Place &&
      At.Kind != EOperand::Address)
    return false;
  const CPlace &Made = Solver.place(At.Id);
  const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(declarationNamed(Made));
  return Made.Root == ERoot::Local && Made.Path.empty() &&
         partRootParameter(Parameter) &&
         !Parameter->getType()->isReferenceType() &&
         !Parameter->getType()->isPointerType() && partByValueUnchanged(At.Id);
}

bool CVerification::partByValueUnchanged(unsigned Place) {
  // Nothing stored into it, and named otherwise only to be read: loaded,
  // copied or moved from (into the result), or the object of a const member
  // function.
  storesByPlace();
  if (StoresInto.contains(Place))
    return false;
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Each : Block.Instructions) {
      if (Each.Op == EOp::Load || Each.Op == EOp::Decl ||
          Each.Op == EOp::Ends || Each.Op == EOp::Unwound ||
          Each.Op == EOp::Param)
        continue;
      const auto *Callee = dyn_cast_or_null<FunctionDecl>(Each.Declaration);
      const auto *Copy = dyn_cast_or_null<CXXConstructorDecl>(Callee);
      const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
      for (unsigned i = 0; i < Each.Operands.size(); ++i) {
        const COperand &Operand = Each.Operands[i];
        if ((Operand.Kind != EOperand::Place &&
             Operand.Kind != EOperand::Address &&
             Operand.Kind != EOperand::Object) ||
            Operand.Id != Place)
          continue;
        const bool bRead =
            (Each.Op == EOp::Construct && Copy &&
             Copy->isCopyOrMoveConstructor() && i == 0) ||
            (Each.Op == EOp::Call && Method && i == 0 &&
             Method->isImplicitObjectMemberFunction() && Method->isConst() &&
             !isa<CXXConstructorDecl>(Method));
        if (!bRead)
          return false;
      }
      if ((Each.Target.Kind == EOperand::Place ||
           Each.Target.Kind == EOperand::Address) &&
          Each.Target.Id == Place)
        return false;
    }
  return true;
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
  // Of the value it holds converted to another pointer to the same address
  // (`static_cast<CCtx const *>(_pContext)` of a `void * const &` slot, a
  // pointer to const of it, to a base or a derived class): what it
  // designates is the same, whatever type it is read as. Not through an
  // integer, nor dynamic or checked.
  if (const CInstruction *Converted = OneDefinition(Operand);
      Converted && Converted->Op == EOp::Pointer) {
    switch (static_cast<EPointer>(Converted->Kind)) {
    case EPointer::Bits:
    case EPointer::Base:
    case EPointer::Const:
    case EPointer::Derived:
    case EPointer::Unconst:
      return partSlotValue(Converted->Operands.empty()
                               ? Converted->Target
                               : Converted->Operands[0]);
    case EPointer::Dynamic:
    case EPointer::OrNull:
    case EPointer::FromInt:
    case EPointer::ToInt:
      return false;
    }
    return false;
  }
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
  // Of the VALUE reading, a slot that is a pointer to const (of
  // DMibReturnsReachable(), what such a slot holds is reached from it by
  // its declaration alone).
  if (!partRootParameter(Parameter) ||
      (!bReachableMode &&
       !returnsLoadedPart(PartFunction, Parameter->getFunctionScopeIndex())))
    return false;
  const QualType Held = Parameter->getType()->getPointeeType();
  return Held->isPointerType() && Held.isConstQualified();
}

/// Whether the conversion written as \p Source gives a view of an object's
/// own bytes: a pointer or reference to a character type, `std::byte` or
/// `void`.
static bool ownBytes(const Stmt *Source, ASTContext &Context) {
  const auto *Cast = dyn_cast_or_null<Expr>(Source);
  if (!Cast)
    return false;
  QualType To = Cast->getType();
  To = To->isPointerType() ? To->getPointeeType() : To.getNonReferenceType();
  if (To.isNull())
    return false;
  To = To.getCanonicalType().getUnqualifiedType();
  // Of one character type to another of the SAME size (`wchar_t const *` as
  // `ch32 const *` where wchar_t is 32 bits, a template instantiated with it):
  // the elements are the same bytes, read as the other character type. Of
  // the unsigned integers likewise only when the sizes are equal.
  if (const auto *Explicit = dyn_cast<CastExpr>(Cast)) {
    QualType From = Explicit->getSubExpr()->getType();
    From = From->isPointerType() ? From->getPointeeType()
                                 : From.getNonReferenceType();
    if (!From.isNull()) {
      From = From.getCanonicalType().getUnqualifiedType();
      auto bCharacterLike = [](QualType Type) {
        return Type->isAnyCharacterType() ||
               (Type->isUnsignedIntegerType() && !Type->isBooleanType() &&
                !Type->isEnumeralType());
      };
      if (bCharacterLike(From) && bCharacterLike(To) &&
          (From->isAnyCharacterType() || To->isAnyCharacterType()) &&
          Context.getTypeSize(From) == Context.getTypeSize(To))
        return true;
    }
  }
  // (Of the character types the one byte ones: `char`, `signed char`,
  // `unsigned char` and `char8_t`; not `char16_t`, `char32_t` or `wchar_t`,
  // which are not the bytes of an object.)
  if (To->isVoidType() || To->isCharType() || To->isChar8Type() ||
      To->isStdByteType())
    return true;
  return false;
}

/// Whether the conversion written as \p Source is of a pointer to `void`
/// (`static_cast<CContext const *>(_pContext)`): void carries no type of its
/// own, the address is what it was given, typed; "another type's bytes" is a
/// cast from one object type to an unrelated one.
static bool fromVoidPointer(const Stmt *Source) {
  const auto *Cast = dyn_cast_or_null<CastExpr>(Source);
  if (!Cast)
    return false;
  // (Of a pointer VALUE converted to a pointer: a reference cast of the slot
  // itself, `reinterpret_cast<CDigest *&>(_pContext)`, reads the slot as
  // another type's.)
  const QualType From = Cast->getSubExpr()->getType();
  return Cast->isPRValue() && Cast->getType()->isPointerType() &&
         From->isPointerType() && From->getPointeeType()->isVoidType();
}

/// Whether the pointer conversion \p Made (an EOp::Pointer) keeps the object
/// and its address, so that what it gives is what its operand is: to a base or
/// a derived class, adding or removing const (whether const may be removed is
/// malterlib-cast-away-const's question), and to its own bytes (ownBytes).
/// Not to another type's bytes (\p bAnyBytes, for what is only kept alive),
/// through an integer, or dynamic. The one place the verifications of
/// DMibReturnsPart and DMibAdvancesWithin ask.
static bool castKeepsObject(const CInstruction &Made, ASTContext &Context,
                            bool bAnyBytes = false) {
  switch (static_cast<EPointer>(Made.Kind)) {
  case EPointer::Bits:
    return bAnyBytes || ownBytes(Made.Source, Context) ||
           fromVoidPointer(Made.Source);
  case EPointer::Base:
  case EPointer::Const:
  case EPointer::Derived:
  case EPointer::Unconst:
    return true;
  case EPointer::Dynamic:
  case EPointer::OrNull:
  case EPointer::FromInt:
  case EPointer::ToInt:
    return false;
  }
  return false;
}

bool CVerification::partProven(const COperand &Operand, CProofs &Seen) {
  // (Of DMibReturnsReachable(), a part of a source declared DMibReturnsPart()
  // answers too, as that declaration's verification proves it: each return,
  // and each value merged into one, by one of the declarations.)
  if (bReachableMode && partStrictly(Operand))
    return true;
  switch (Operand.Kind) {
  case EOperand::Null:
    return true;
  case EOperand::Place:
  case EOperand::Address:
  case EOperand::Object:
    return partReachedPlace(Operand.Id, Seen);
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
      bProven = partLoaded(Made.Target, Seen) ||
                partSlotLoaded(Made, {Block, Index}, Seen);
      break;
    case EOp::Field: {
      const auto *Field = dyn_cast_or_null<FieldDecl>(Made.Declaration);
      llvm::DenseSet<unsigned> ObjectSeen;
      // Member of the member form, on exactly the object.
      if (Member && Field &&
          Field->getCanonicalDecl() == Member->getCanonicalDecl())
        bProven = partObject(Made.Target, ObjectSeen);
      else
        bProven = Field &&
                  (bReachableMode || (!Field->isMutable() &&
                                      !Field->getType()->isReferenceType())) &&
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
      // A lambda called in place returns no declared result (a call of no
      // function declared so).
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
      // The same object (the object is unchanged; whether const may be
      // removed is malterlib-cast-away-const's question): to a base or a
      // derived class, adding or removing const, and to its own bytes (a
      // pointer to a character type, `std::byte` or `void`). Not to other
      // bytes, through an integer, or dynamic.
      // (Reachable is of lifetime: any type the address is read as.)
      if (castKeepsObject(Made, Context, bReachableMode))
        bProven = partProven(
            Made.Operands.empty() ? Made.Target : Made.Operands[0], Seen);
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

bool CVerification::partStrictly(const COperand &Operand) {
  if (!returnsPart(PartFunction))
    return false;
  const bool bWas = bReachableMode;
  bReachableMode = false;
  CProofs Strict;
  const bool bProven = partProven(Operand, Strict);
  bReachableMode = bWas;
  return bProven;
}

bool CVerification::partReachedPlace(unsigned Place, CProofs &Seen) {
  if (bReachableMode && partStrictly({EOperand::Place, Place}))
    return true;
  if (partPlace(Place))
    return true;
  // (Of DMibReturnsReachable(): reached by any step from a place that is,
  // or from what a pointer a local or a parameter holds points to.)
  if (bReachableMode) {
    for (int Depth = 0; Depth < 32; ++Depth) {
      const CPlace &Made = Solver.place(Place);
      const int Parent = Solver.parentOf(Place);
      if (Made.Path.empty() || Parent < 0)
        return false;
      if (Made.Path.back().Kind == EStep::Deref &&
          partLoaded({EOperand::Place, static_cast<unsigned>(Parent)}, Seen))
        return true;
      Place = static_cast<unsigned>(Parent);
      if (partPlace(Place))
        return true;
    }
    return false;
  }
  // Up through what contains: a member that isn't `mutable` or a reference,
  // a base, an element; at a dereference, the pointer: a load of it that
  // points to a part (partLoaded: a member whose pointee is a part, a local
  // proven by its stores, a pointer parameter declared so).
  for (int Depth = 0; Depth < 16; ++Depth) {
    const CPlace &Made = Solver.place(Place);
    const int Parent = Solver.parentOf(Place);
    if (Made.Path.empty() || Parent < 0)
      return false;
    const CStep &Last = Made.Path.back();
    switch (Last.Kind) {
    case EStep::Field:
      if (const auto *Field = dyn_cast_or_null<FieldDecl>(Last.Declaration);
          !Field || Field->isMutable() || Field->getType()->isReferenceType())
        return false;
      break;
    case EStep::Base:
    case EStep::Element:
      break;
    case EStep::Deref:
      return partLoaded({EOperand::Place, static_cast<unsigned>(Parent)}, Seen);
    case EStep::Any:
      return false;
    }
    Place = static_cast<unsigned>(Parent);
    if (partPlace(Place))
      return true;
  }
  return false;
}

bool CVerification::partLoaded(const COperand &Designated, CProofs &Seen) {
  storesByPlace();
  // A reference member of the by-value result object of a call declared to
  // give a part (DMibReturnsPart(), object or parameter form): the result is
  // declared to hold parts of what the call is given, so what a reference
  // member of it designates is a part when every source it names is
  // (`operator () (...).m_Value` of a result struct that refers into the
  // object's own arrays).
  if (Designated.Kind == EOperand::Place ||
      Designated.Kind == EOperand::Address) {
    const CPlace &Slot = Solver.place(Designated.Id);
    const int Holder = Solver.parentOf(Designated.Id);
    if (Slot.Root == ERoot::Temporary && Slot.Path.size() == 1 &&
        Slot.Path[0].Kind == EStep::Field && Holder >= 0)
      if (const auto *Field =
              dyn_cast_or_null<FieldDecl>(Slot.Path[0].Declaration);
          Field && Field->getType()->isReferenceType())
        for (const CBlock &Block : IR.Blocks)
          for (const CInstruction &Made : Block.Instructions) {
            if (Made.Op != EOp::Call || Made.Target.Kind != EOperand::Place ||
                Made.Target.Id != static_cast<unsigned>(Holder))
              continue;
            const auto *Callee =
                dyn_cast_or_null<FunctionDecl>(Made.Declaration);
            if (!Callee || callNotNamed(static_cast<ECall>(Made.Kind)) ||
                !returnsPart(Callee) ||
                Callee->getReturnType()->isReferenceType() ||
                Callee->getReturnType()->isPointerType())
              continue;
            const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
            const unsigned Offset =
                Method && Method->isImplicitObjectMemberFunction() ? 1 : 0;
            bool bAny = false, bAll = true;
            if (returnsPartOfObject(Callee)) {
              bAny = true;
              bAll = bAll && !Made.Operands.empty() &&
                     (partOwnStorage(Made.Operands[0]) ||
                      partProven(Made.Operands[0], Seen));
            }
            for (unsigned iParameter = 0; iParameter < Callee->getNumParams();
                 ++iParameter)
              if (returnsPartOfParameter(Callee, iParameter)) {
                bAny = true;
                bAll = bAll && iParameter + Offset < Made.Operands.size() &&
                       partProven(Made.Operands[iParameter + Offset], Seen);
              }
            if (bAny && bAll)
              return true;
          }
  }
  // The object form of a view type (ViewTypes): its own pointer member,
  // reached by value from the object, holds what the view designates, which
  // is what such an accessor gives (`return m_pData;` of
  // `TCStr<CStrTraitsPtr_*>`): one declaration true of owning and viewing
  // instantiations alike.
  if (Designated.Kind == EOperand::Place ||
      Designated.Kind == EOperand::Address) {
    const auto *Method = dyn_cast_or_null<CXXMethodDecl>(PartFunction);
    const CPlace &Slot = Solver.place(Designated.Id);
    const std::optional<StringRef> Name =
        Method ? returnsPartName(Method) : std::nullopt;
    if (Method && !Method->isStatic() && returnsPartOfObject(Method) &&
        (!Name || Name->empty()) && Slot.Root == ERoot::This &&
        !Slot.Path.empty() && Slot.Path.back().Kind == EStep::Field &&
        llvm::all_of(Slot.Path,
                     [](const CStep &Step) {
                       if (Step.Kind == EStep::Base)
                         return true;
                       const auto *Field =
                           Step.Kind == EStep::Field
                               ? dyn_cast_or_null<FieldDecl>(Step.Declaration)
                               : nullptr;
                       return Field && !Field->getType()->isReferenceType();
                     }) &&
        isDefaultViewType(Context.getCanonicalTagType(Method->getParent()),
                          Context))
      if (const auto *Field =
              dyn_cast_or_null<FieldDecl>(Slot.Path.back().Declaration);
          Field && Field->getType()->isPointerType())
        return true;
  }
  // (Of DMibReturnsReachable(): what a pointer held anywhere reachable points
  // to is reachable, through any member.)
  if (bReachableMode &&
      (Designated.Kind == EOperand::Place ||
       Designated.Kind == EOperand::Address) &&
      !Solver.place(Designated.Id).Path.empty() &&
      partReachedPlace(Designated.Id, Seen))
    return true;
  // (Of DMibReturnsReachable(): of a slot named through a register, a
  // pointee, a member or an element of what is reachable, what it holds
  // points to what is reachable: `*(*_pToRet)` through a pointer the source
  // holds.)
  if (bReachableMode && Designated.Kind == EOperand::Register)
    if (const CInstruction *Slot = definition(Designated);
        Slot && (Slot->Op == EOp::Deref || Slot->Op == EOp::Field ||
                 Slot->Op == EOp::Element || Slot->Op == EOp::Base) &&
        partProven(Slot->Target, Seen))
      return true;
  // A member whose pointee is a part (memberPointeeIsPart: declared
  // DMibOwnedPart) of a part: what it points to is a part, reached on
  // through such members of what was reached.
  if (Designated.Kind == EOperand::Place ||
      Designated.Kind == EOperand::Address) {
    const CPlace &Place = Solver.place(Designated.Id);
    const int Holder = Solver.parentOf(Designated.Id);
    if (!Place.Path.empty() && Place.Path.back().Kind == EStep::Field &&
        Holder >= 0)
      if (const auto *Field =
              dyn_cast_or_null<FieldDecl>(Place.Path.back().Declaration);
          Field && !Field->isMutable() &&
          memberPointeeIsPart(Field, Field->getType(), Context) &&
          partReachedPlace(static_cast<unsigned>(Holder), Seen))
        return true;
  } else if (Designated.Kind == EOperand::Register) {
    // (Of a slot named through a register: the member step, or every arm of
    // a conditional naming such slots.)
    std::function<bool(const COperand &, unsigned)> OwnedSlot =
        [&](const COperand &Slot, unsigned Depth) {
          if (Depth >= 8 || Slot.Kind != EOperand::Register)
            return false;
          const auto It = Definitions.find(Slot.Id);
          if (It == Definitions.end() || It->second.empty())
            return false;
          // (Every definition: each arm of a conditional is one.)
          for (const auto &[Block, Index] : It->second) {
            const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
            if (Made.Op == EOp::Move) {
              if (Made.Operands.empty() ||
                  !llvm::all_of(Made.Operands, [&](const COperand &Arm) {
                    return OwnedSlot(Arm, Depth + 1);
                  }))
                return false;
              continue;
            }
            const auto *Field =
                Made.Op == EOp::Field
                    ? dyn_cast_or_null<FieldDecl>(Made.Declaration)
                    : nullptr;
            if (!Field ||
                (!bReachableMode &&
                 (Field->isMutable() ||
                  !memberPointeeIsPart(Field, Field->getType(), Context))) ||
                !partProven(Made.Target, Seen))
              return false;
          }
          return true;
        };
    if (OwnedSlot(Designated, 0))
      return true;
  }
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
    // A cursor, a reference to a pointer declared DMibAdvancesWithin and the
    // source of the result too: what it holds is always a pointer within the
    // text it held when called (its own stores are verified to keep it
    // there), so a load of it is a pointer into what the argument designates.
    if (const auto *Cursor = dyn_cast_or_null<ParmVarDecl>(rootDeclaration(Place));
        Place.Root == ERoot::ParamReferent && Cursor &&
        partRootParameter(Cursor) && Cursor->getType()->isReferenceType() &&
        Cursor->getType().getNonReferenceType()->isPointerType() &&
        advancesWithinParameter(PartFunction, Cursor->getFunctionScopeIndex()))
      return true;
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
  if (!Places.empty() &&
      llvm::all_of(Places,
                   [&](unsigned Place) { return localCandidate(Place); }) &&
      llvm::all_of(Places, [&](unsigned Place) { return partLocal(Place); }))
    return true;
  // A local pointer whose value became a part before the return.
  if ((Designated.Kind == EOperand::Place ||
       Designated.Kind == EOperand::Address) &&
      Solver.place(Designated.Id).Root == ERoot::Local &&
      Solver.place(Designated.Id).Path.empty() &&
      partBecame(Designated.Id, Seen))
    return true;
  return false;
}

const FieldDecl *
CVerification::ownsLinkedMemberOf(const COperand &Object) const {
  const FieldDecl *Member = nullptr;
  COperand At = Object;
  for (int Depth = 0; Depth < 8 && !Member; ++Depth) {
    if (At.Kind == EOperand::Place || At.Kind == EOperand::Address ||
        At.Kind == EOperand::Object) {
      // (The member, through the bases of it a call is made on.)
      const CPlace &Place = Solver.place(At.Id);
      for (auto Step = Place.Path.rbegin(); Step != Place.Path.rend(); ++Step) {
        if (Step->Kind == EStep::Base)
          continue;
        if (Step->Kind == EStep::Field)
          Member = dyn_cast_or_null<FieldDecl>(Step->Declaration);
        break;
      }
      break;
    }
    const CInstruction *Made = definition(At);
    if (!Made)
      return nullptr;
    if (Made->Op == EOp::Addr || Made->Op == EOp::Base) {
      At = Made->Target;
      continue;
    }
    if (Made->Op == EOp::Field)
      Member = dyn_cast_or_null<FieldDecl>(Made->Declaration);
    break;
  }
  return Member && ownsLinkedMember(Member) ? Member : nullptr;
}

bool CVerification::partOwnsLinked(const COperand &Object, CProofs &Seen) {
  return ownsLinkedMemberOf(Object) && partProven(Object, Seen);
}

bool CVerification::localOwnsLinkedAccessor(const CInstruction &Made) const {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Made.Declaration);
  return Made.Op == EOp::Call && Method &&
         Method->isImplicitObjectMemberFunction() && !Made.Operands.empty() &&
         returnsReachableOfObject(Method) &&
         ownsLinkedMemberOf(Made.Operands[0]);
}

bool CVerification::partBecame(unsigned Place, CProofs &Seen) {
  if (!PartReturn)
    return false;
  // Where the return is.
  std::optional<std::pair<unsigned, unsigned>> Return;
  for (unsigned iBlock = 0; iBlock < IR.Blocks.size() && !Return; ++iBlock)
    for (unsigned i = 0; i < IR.Blocks[iBlock].Instructions.size(); ++i)
      if (&IR.Blocks[iBlock].Instructions[i] == PartReturn) {
        Return = {iBlock, i};
        break;
      }
  if (!Return)
    return false;
  if (!PartOrder)
    PartOrder.emplace(IR);
  // The value the local holds: a load of it.
  auto LoadOf = [&](const COperand &Given) {
    const CInstruction *Made =
        Given.Kind == EOperand::Register ? definition(Given) : nullptr;
    return Made && Made->Op == EOp::Load &&
           Made->Target.Kind == EOperand::Place && Made->Target.Id == Place;
  };
  llvm::SmallVector<std::pair<unsigned, unsigned>, 4> Stores;
  for (unsigned iBlock = 0; iBlock < IR.Blocks.size(); ++iBlock)
    for (unsigned i = 0; i < IR.Blocks[iBlock].Instructions.size(); ++i)
      if (const CInstruction &Made = IR.Blocks[iBlock].Instructions[i];
          Made.Op == EOp::Store && Made.Target.Kind == EOperand::Place &&
          Made.Target.Id == Place)
        Stores.push_back({iBlock, i});
  for (unsigned iBlock = 0; iBlock < IR.Blocks.size(); ++iBlock)
    for (unsigned i = 0; i < IR.Blocks[iBlock].Instructions.size(); ++i) {
      const CInstruction &Made = IR.Blocks[iBlock].Instructions[i];
      bool bBecomes = false;
      if (Made.Op == EOp::Call) {
        // Linked into a member declared DMibOwnsLinked that is a part.
        const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Made.Declaration);
        if (Method && Method->isImplicitObjectMemberFunction() &&
            !Made.Operands.empty())
          for (unsigned iParameter = 0;
               iParameter < Method->getNumParams() && !bBecomes; ++iParameter)
            bBecomes = iParameter + 1 < Made.Operands.size() &&
                       unlinksEntryParameter(Method, iParameter) &&
                       LoadOf(Made.Operands[iParameter + 1]) &&
                       partOwnsLinked(Made.Operands[0], Seen);
      } else if (bReachableMode && Made.Op == EOp::Store &&
                 !Made.Operands.empty() &&
                 partDerivedFromLocal(Made.Operands[0], Place)) {
        // Stored into a place reached from a source: what it points to (or
        // into) is reachable from the store on.
        // (Not of what has static storage, nor by the proofs made with it.)
        CProofs Reached;
        const bool bStaticWas = bNoStatic;
        bNoStatic = true;
        bBecomes = Made.Target.Kind == EOperand::Place ||
                           Made.Target.Kind == EOperand::Address
                       ? partReachedPlace(Made.Target.Id, Reached)
                       : partProven(Made.Target, Reached);
        bNoStatic = bStaticWas;
      } else if (Made.Op == EOp::Store && !Made.Operands.empty() &&
                 LoadOf(Made.Operands[0])) {
        // Stored into a member whose pointee is a part, of a part.
        const FieldDecl *Member = nullptr;
        bool bHolder = false;
        if (const CInstruction *Field = definition(Made.Target);
            Field && Field->Op == EOp::Field) {
          Member = dyn_cast_or_null<FieldDecl>(Field->Declaration);
          bHolder = Member && partProven(Field->Target, Seen);
        } else if (Made.Target.Kind == EOperand::Place) {
          const CPlace &Into = Solver.place(Made.Target.Id);
          const int Holder = Solver.parentOf(Made.Target.Id);
          if (!Into.Path.empty() && Into.Path.back().Kind == EStep::Field &&
              Holder >= 0) {
            Member = dyn_cast_or_null<FieldDecl>(Into.Path.back().Declaration);
            bHolder =
                Member && partReachedPlace(static_cast<unsigned>(Holder), Seen);
          }
        }
        bBecomes = bHolder && !Member->isMutable() &&
                   memberPointeeIsPart(Member, Member->getType(), Context);
      }
      if (!bBecomes ||
          !PartOrder->dominates(iBlock, i, Return->first, Return->second))
        continue;
      if (llvm::all_of(Stores, [&](const std::pair<unsigned, unsigned> &Store) {
            return PartOrder->dominates(Store.first, Store.second, iBlock, i);
          }))
        return true;
    }
  return false;
}

bool CVerification::partOwnStorage(const COperand &Operand) {
  if (bReachableMode)
    return false;
  COperand At = Operand;
  for (int Depth = 0; Depth < 8; ++Depth) {
    if (At.Kind == EOperand::Place || At.Kind == EOperand::Address ||
        At.Kind == EOperand::Object) {
      for (const CStep &Step : Solver.place(At.Id).Path)
        if (Step.Kind == EStep::Deref || Step.Kind == EStep::Any)
          return false;
      return partPlace(At.Id);
    }
    const CInstruction *Made = definition(At);
    if (!Made)
      return false;
    if (Made->Op == EOp::Addr || Made->Op == EOp::Base) {
      At = Made->Target;
      continue;
    }
    if (Made->Op != EOp::Pointer)
      return false;
    switch (static_cast<EPointer>(Made->Kind)) {
    case EPointer::Base:
    case EPointer::Const:
    case EPointer::Derived:
    case EPointer::Unconst:
      At = Made->Operands.empty() ? Made->Target : Made->Operands[0];
      continue;
    case EPointer::Bits:
    case EPointer::Dynamic:
    case EPointer::OrNull:
    case EPointer::FromInt:
    case EPointer::ToInt:
      return false;
    }
    return false;
  }
  return false;
}

bool CVerification::partDerivedFromLocal(const COperand &Operand,
                                         unsigned Place) {
  COperand At = Operand;
  for (int Depth = 0; Depth < 16; ++Depth) {
    const CInstruction *Made = definition(At);
    if (!Made)
      return false;
    switch (Made->Op) {
    case EOp::Load:
      return Made->Target.Kind == EOperand::Place && Made->Target.Id == Place;
    case EOp::Addr:
    case EOp::Deref:
    case EOp::Base:
    case EOp::Element:
      At = Made->Target;
      continue;
    case EOp::Field:
      // A member that is the object's own storage, not what a reference
      // member refers to.
      if (const auto *Field = dyn_cast_or_null<FieldDecl>(Made->Declaration);
          !Field || Field->getType()->isReferenceType())
        return false;
      At = Made->Target;
      continue;
    case EOp::Pointer:
      switch (static_cast<EPointer>(Made->Kind)) {
      case EPointer::Base:
      case EPointer::Const:
      case EPointer::Derived:
      case EPointer::Unconst:
        At = Made->Operands.empty() ? Made->Target : Made->Operands[0];
        continue;
      case EPointer::Bits:
      case EPointer::Dynamic:
      case EPointer::OrNull:
      case EPointer::FromInt:
      case EPointer::ToInt:
        return false;
      }
      return false;
    default:
      return false;
    }
  }
  return false;
}

bool CVerification::viewPartAccessor(const FunctionDecl *Function) const {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Function);
  const std::optional<StringRef> Name =
      Method ? returnsPartName(Method) : std::nullopt;
  return Method && !Method->isStatic() && returnsPartOfObject(Method) &&
         (!Name || Name->empty()) &&
         isDefaultViewType(Context.getCanonicalTagType(Method->getParent()),
                           Context);
}

bool CVerification::partSlotLoaded(const CInstruction &Load,
                                   std::pair<unsigned, unsigned> At,
                                   CProofs &Seen) {
  if (!bReachableMode || (Load.Target.Kind != EOperand::Place &&
                          Load.Target.Kind != EOperand::Address))
    return false;
  const CPlace &Slot = Solver.place(Load.Target.Id);
  if (Slot.Root != ERoot::ParamReferent || !Slot.Path.empty())
    return false;
  const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(rootDeclaration(Slot));
  if (!partRootParameter(Parameter) ||
      !Parameter->getType()->isReferenceType() ||
      !Parameter->getType().getNonReferenceType()->isPointerType())
    return false;
  storesByPlace();
  // Never changed: the incoming value.
  if (!StoresInto.contains(Load.Target.Id))
    return true;
  // The slot is named only to be loaded or stored into (no alias to write
  // through), and no closure takes it.
  reachingIndex();
  if (UntrackedPlaces.contains(Load.Target.Id))
    return false;
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Each : Block.Instructions) {
      auto Names = [&](const COperand &Operand) {
        return (Operand.Kind == EOperand::Place ||
                Operand.Kind == EOperand::Address ||
                Operand.Kind == EOperand::Object) &&
               Operand.Id == Load.Target.Id;
      };
      if (llvm::any_of(Each.Operands, Names))
        return false;
      if (Each.Op != EOp::Load && Each.Op != EOp::Store &&
          Each.Op != EOp::Param && Names(Each.Target))
        return false;
    }
  llvm::SmallVector<const CInstruction *, 4> Stores;
  reachingStores(Load.Target.Id, At, Stores);
  if (llvm::is_contained(Stores, ReachingAll)) {
    for (const COperand &Stored : StoresInto.lookup(Load.Target.Id))
      if (!partProven(Stored, Seen))
        return false;
  }
  for (const CInstruction *Each : Stores)
    if (Each != ReachingEntry && Each != ReachingAll &&
        !partProven(Each->Operands[0], Seen))
      return false;
  return true;
}

bool CVerification::partLocal(unsigned Place) {
  if (AssumedPartLocals)
    return Place != InitializedNow && AssumedPartLocals->contains(Place);
  std::optional<llvm::DenseSet<unsigned>> &PartLocals =
      this->PartLocals[(bReachableMode ? 1 : 0) + (bNoStatic ? 2 : 0) +
                       (bObjectSource ? 4 : 0) + (bFreshProbe ? 8 : 0)];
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
      // To a derived class of a pointer to a base subobject of the place
      // (`static_cast<CPlain *>(static_cast<CPlainBase *>(&m_Array[i]))`): the
      // object it is the base of, so the designation is that of the place
      // without its base steps (an element of an array stays one).
      if (static_cast<EPointer>(Made.Kind) == EPointer::Derived &&
          !Made.Operands.empty() &&
          (Made.Operands[0].Kind == EOperand::Place ||
           Made.Operands[0].Kind == EOperand::Address) &&
          !Solver.place(Made.Operands[0].Id).Path.empty() &&
          Solver.place(Made.Operands[0].Id).Path.back().Kind == EStep::Base) {
        int At = static_cast<int>(Made.Operands[0].Id);
        while (At >= 0 && !Solver.place(At).Path.empty() &&
               Solver.place(At).Path.back().Kind == EStep::Base)
          At = Solver.parentOf(static_cast<unsigned>(At));
        if (At >= 0 && WholePlace(static_cast<unsigned>(At)))
          return true;
        break;
      }
      // Past a conversion that keeps the object and the address (the one
      // predicate partProven asks): what comes back out is the same
      // designation as before, a pointer to that whole member.
      if (castKeepsObject(Made, Context, bReachableMode) &&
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
      bObject = castKeepsObject(Made, Context, bReachableMode) &&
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
  // The explicit drop (DMibDropsAnnotation, `return fg_Unannotated(
  // s_SafeWrite);`): the function says this path is outside its
  // declaration.
  if (Made.Op == EOp::Call &&
      dropsAnnotation(dyn_cast_or_null<FunctionDecl>(Made.Declaration)))
    return true;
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
  // A DMibReturnsReachable() accessor (the object form) called on a member
  // declared DMibOwnsLinked that is a part: what it gives belongs to the
  // object, a part of it.
  if (Method && !Made.Operands.empty() && returnsReachableOfObject(Callee) &&
      partOwnsLinked(Made.Operands[0], Seen))
    return true;
  // (Of DMibReturnsReachable(): a callee declared to give a part of, or what
  // is reachable from, what it is given, given what is reachable: by
  // composition of the declarations, never a body. Each source it names is
  // given what is reachable.)
  if (bReachableMode && (returnsPart(Callee) || returnsReachable(Callee))) {
    bool bAny = false;
    if (resultDesignatesObject(Callee)) {
      if (!Method || Made.Operands.empty() ||
          !partProven(Made.Operands[0], Seen))
        return false;
      bAny = true;
    }
    for (unsigned iParameter = 0; iParameter < Callee->getNumParams();
         ++iParameter) {
      if (!returnsPartOfParameter(Callee, iParameter) &&
          !resultReachableFromParameter(Callee, iParameter))
        continue;
      if (iParameter + Offset >= Made.Operands.size() ||
          !partProven(Made.Operands[iParameter + Offset], Seen))
        return false;
      bAny = true;
    }
    return bAny;
  }
  // Of DMibReturnsReachable(): a member function that declares nowhere what
  // its result comes from, called on a source (tinyxml2's `FirstChild()` of
  // a node): the rule reads its result as designating its object, so what it
  // gives is reachable from the object, which is what is reachable from the
  // source when the object is.
  if (bReachableMode && Method && !Made.Operands.empty() &&
      Method->isImplicitObjectMemberFunction() &&
      !isa<CXXConstructorDecl>(Method) && !returnsPart(Callee) &&
      !returnsReachable(Callee) && !declaresResultSources(Callee) &&
      (Callee->getReturnType()->isPointerType() ||
       Callee->getReturnType()->isReferenceType()))
    return partProven(Made.Operands[0], Seen);
  // A member function declared DMibReplacesHeldValue that gives a reference
  // or pointer (a variant's `f_Set<1>()`: the alternative it has just
  // constructed): by its declaration the result is the value now held, a part
  // of the object it is called on, constructed from nothing it is given.
  if (!bReachableMode && Method && !Made.Operands.empty() &&
      Method->isImplicitObjectMemberFunction() && !returnsPart(Callee) &&
      replacesHeldValueDeclared(Method) &&
      (Callee->getReturnType()->isReferenceType() ||
       Callee->getReturnType()->isPointerType()) &&
      (partOwnStorage(Made.Operands[0]) || partProven(Made.Operands[0], Seen)))
    return true;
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
      // The object's own (or a base's, or a by-value member's) accessor on
      // `this`: a part of it by its declaration alone.
      if (!partOwnStorage(Made.Operands[0]) &&
          !Part(Made.Operands[0], partResultKind(Callee, std::nullopt),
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
  // A recognised accessor of a declared owner that is a part (as
  // ownerAccessorGivesElement): by its declared result, not C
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
    // related to the element too (as argumentCanGiveBack: an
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
  // the language (a loop variable of a range over a part).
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
  // (not assigned, nothing untracks it).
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
      // (Given by reference to a cursor parameter declared DMibAdvancesWithin:
      // what it holds afterwards is within what it held.)
      const auto *Callee = Each.Op == EOp::Call
                               ? dyn_cast_or_null<FunctionDecl>(Each.Declaration)
                               : nullptr;
      const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
      const unsigned Offset =
          Method && Method->isImplicitObjectMemberFunction() ? 1 : 0;
      for (unsigned i = 0; i < Each.Operands.size(); ++i) {
        const COperand &Operand = Each.Operands[i];
        if ((Operand.Kind == EOperand::Place ||
             Operand.Kind == EOperand::Address) &&
            Operand.Id == Place) {
          if (Callee && !callNotNamed(static_cast<ECall>(Each.Kind)) &&
              i >= Offset && i - Offset < Callee->getNumParams() &&
              advancesWithinParameter(Callee, i - Offset))
            continue;
          return false;
        }
      }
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
          // (Or a cursor parameter declared DMibAdvancesWithin: what it holds
          // afterwards is a pointer within what it held, still into the same
          // text.)
          if (i - Offset >= Callee->getNumParams() ||
              !(Reads(Callee->getParamDecl(i - Offset)->getType()) ||
                advancesWithinParameter(Callee, i - Offset)))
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

// `DMibAdvancesWithin`.

bool CVerification::advancesSlot(const COperand &Operand,
                                 const ParmVarDecl *Slot, bool bAddress) {
  const bool bReference = Slot->getType()->isReferenceType();
  auto IsPlace = [&](const COperand &Of) {
    return (Of.Kind == EOperand::Place || Of.Kind == EOperand::Address ||
            Of.Kind == EOperand::Object) &&
           Solver.place(Of.Id).Root == ERoot::ParamReferent &&
           Solver.place(Of.Id).Path.empty() &&
           rootDeclaration(Solver.place(Of.Id)) == Slot;
  };
  // The pointer parameter's own value (a load of it): the slot's address.
  auto IsPointer = [&](const COperand &Of) {
    const CInstruction *Made = definition(Of);
    return Made && Made->Op == EOp::Load &&
           (Made->Target.Kind == EOperand::Place ||
            Made->Target.Kind == EOperand::Address) &&
           Solver.place(Made->Target.Id).Root == ERoot::Local &&
           Solver.place(Made->Target.Id).Path.empty() &&
           declarationNamed(Solver.place(Made->Target.Id)) == Slot;
  };
  auto IsLvalue = [&](const COperand &Of) {
    if (bReference)
      return IsPlace(Of);
    const CInstruction *Made = definition(Of);
    return Made && Made->Op == EOp::Deref && IsPointer(Made->Target);
  };
  if (!bAddress)
    return IsLvalue(Operand);
  if (bReference ? IsPlace(Operand) : IsPointer(Operand))
    return true;
  const CInstruction *Made = definition(Operand);
  return Made && Made->Op == EOp::Addr && IsLvalue(Made->Target);
}

bool CVerification::advancedProven(const COperand &Operand,
                                   const ParmVarDecl *Slot, CProofs &Seen,
                                   llvm::DenseSet<unsigned> &Locals) {
  switch (Operand.Kind) {
  case EOperand::Null:
    return true;
  case EOperand::Place:
  case EOperand::Address:
  case EOperand::Object:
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
  storesByPlace();
  for (const auto &[Block, Index] : It->second) {
    const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
    bool bProven = false;
    switch (Made.Op) {
    case EOp::Load:
      if (advancesSlot(Made.Target, Slot, false)) {
        bProven = true;
        break;
      }
      // A local pointer, all of whose stores are within.
      if ((Made.Target.Kind == EOperand::Place ||
           Made.Target.Kind == EOperand::Address) &&
          localCandidate(Made.Target.Id)) {
        const unsigned Place = Made.Target.Id;
        if (Locals.contains(Place)) {
          bProven = true;
          break;
        }
        Locals.insert(Place);
        bProven = true;
        for (const COperand &Stored : StoresInto.lookup(Place))
          bProven = bProven && advancedProven(Stored, Slot, Seen, Locals);
        for (const COperand &Stored : Initializers.lookup(Place))
          bProven = bProven && advancedProven(Stored, Slot, Seen, Locals);
        Locals.erase(Place);
      }
      break;
    case EOp::PtrAdd:
      bProven = !Made.Operands.empty() &&
                advancedProven(Made.Operands[0], Slot, Seen, Locals);
      break;
    case EOp::Pointer:
      // (A cast that keeps the object and its address: castKeepsObject, as
      // DMibReturnsPart's verification asks.)
      if (castKeepsObject(Made, Context))
        bProven = advancedProven(Made.Operands.empty() ? Made.Target
                                                       : Made.Operands[0],
                                 Slot, Seen, Locals);
      break;
    case EOp::Addr: {
      // `&*p`, `&p[i]`, `&p->m_Member`: the address of a part of what a value
      // within points to.
      COperand At = Made.Target;
      for (int Depth = 0; Depth < 16 && At.Kind == EOperand::Register;
           ++Depth) {
        const CInstruction *Step = definition(At);
        if (!Step)
          break;
        if (Step->Op == EOp::Deref || Step->Op == EOp::Base ||
            Step->Op == EOp::Element) {
          At = Step->Target;
          continue;
        }
        if (Step->Op == EOp::Field) {
          const auto *Field = dyn_cast_or_null<FieldDecl>(Step->Declaration);
          if (!Field || Field->getType()->isReferenceType())
            break;
          At = Step->Target;
          continue;
        }
        break;
      }
      // (Not an `&` of a bare place, nor of a step that wasn't made of a
      // value.)
      bProven = At.Kind == EOperand::Register && At.Id != Made.Target.Id &&
                advancedProven(At, Slot, Seen, Locals);
      break;
    }
    case EOp::Move:
      bProven = !Made.Operands.empty() &&
                llvm::all_of(Made.Operands, [&](const COperand &Arm) {
                  return (Arm.Kind == EOperand::Register &&
                          !Definitions.contains(Arm.Id)) ||
                         advancedProven(Arm, Slot, Seen, Locals);
                });
      break;
    case EOp::Call: {
      // A function declared to give a part of what it is given, given a
      // value within (composition by declaration).
      const auto *Callee = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
      if (!Callee || callNotNamed(static_cast<ECall>(Made.Kind)))
        break;
      if (const COperand *Moved = movedArgument(Operand)) {
        bProven = advancedProven(*Moved, Slot, Seen, Locals);
        break;
      }
      const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
      const unsigned Offset =
          Method && Method->isImplicitObjectMemberFunction() ? 1 : 0;
      bool bAny = false;
      bool bAll = true;
      if (returnsPartOfObject(Callee)) {
        bAny = true;
        bAll = !Made.Operands.empty() &&
               advancedProven(Made.Operands[0], Slot, Seen, Locals);
      }
      for (unsigned i = 0; bAll && i < Callee->getNumParams(); ++i)
        if (returnsPartOfParameter(Callee, i)) {
          bAny = true;
          bAll = i + Offset < Made.Operands.size() &&
                 advancedProven(Made.Operands[i + Offset], Slot, Seen, Locals);
        }
      bProven = bAny && bAll;
      break;
    }
    case EOp::Field:
    case EOp::Base:
    case EOp::Element:
    case EOp::Deref:
    case EOp::Construct:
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

void CVerification::advances(const CInstruction &Instruction) {
  if (!hasRow(Rows, EAnnotation::AdvancesWithin, ECell::Sink, ESite::Kept))
    return;
  const auto *Function = dyn_cast_or_null<FunctionDecl>(IR.Owner);
  if (!Function || IR.Kind != ERootKind::Function)
    return;
  for (unsigned iSlot = 0; iSlot < Function->getNumParams(); ++iSlot) {
    if (!advancesWithinParameter(Function, iSlot))
      continue;
    const ParmVarDecl *Slot = Function->getParamDecl(iSlot);
    // A pointer parameter that is itself reassigned names another pointer:
    // not followed.
    if (!Slot->getType()->isReferenceType()) {
      storesByPlace();
      bool bKept = true;
      for (const auto &[Place, Stored] : StoresInto)
        if (Solver.place(Place).Root == ERoot::Local &&
            Solver.place(Place).Path.empty() &&
            declarationNamed(Solver.place(Place)) == Slot)
          bKept = false;
      if (!bKept) {
        report(CRowFinding::EKind::Unfollowed, Instruction, 0, Slot,
               EAnnotation::AdvancesWithin);
        continue;
      }
    }
    switch (Instruction.Op) {
    case EOp::Store: {
      if (Instruction.Operands.empty())
        break;
      if (advancesSlot(Instruction.Target, Slot, false)) {
        CProofs Seen;
        llvm::DenseSet<unsigned> Locals;
        if (!advancedProven(Instruction.Operands[0], Slot, Seen, Locals))
          report(CRowFinding::EKind::Unproven, Instruction, 0, Slot,
                 EAnnotation::AdvancesWithin);
      }
      // Its address stored somewhere: written through there, not followed.
      if (advancesSlot(Instruction.Operands[0], Slot, true))
        report(CRowFinding::EKind::Unfollowed, Instruction, 0, Slot,
               EAnnotation::AdvancesWithin);
      break;
    }
    case EOp::Call:
    case EOp::Construct: {
      const auto *Callee =
          dyn_cast_or_null<FunctionDecl>(Instruction.Declaration);
      const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
      const unsigned Offset =
          Method && Method->isImplicitObjectMemberFunction() &&
                  !isa<CXXConstructorDecl>(Method)
              ? 1
              : 0;
      for (unsigned k = 0; k < Instruction.Operands.size(); ++k) {
        if (!advancesSlot(Instruction.Operands[k], Slot, true))
          continue;
        // Given to a parameter declared so, or one that only reads it (a
        // reference or a pointer to a pointer to const, by value).
        bool bAllowed = false;
        if (Callee && !callNotNamed(static_cast<ECall>(Instruction.Kind)) &&
            k >= Offset && k - Offset < Callee->getNumParams()) {
          const unsigned iParameter = k - Offset;
          const QualType Type = Callee->getParamDecl(iParameter)->getType();
          bAllowed = advancesWithinParameter(Callee, iParameter) ||
                     ((Type->isReferenceType() || Type->isPointerType()) &&
                      Type->getPointeeType().isConstQualified());
        }
        if (!bAllowed)
          report(CRowFinding::EKind::Unfollowed, Instruction, k, Slot,
                 EAnnotation::AdvancesWithin);
      }
      break;
    }
    case EOp::MkClosure:
    case EOp::Ret:
    case EOp::Coret:
    case EOp::RampRet:
    case EOp::Throw:
      for (unsigned k = 0; k < Instruction.Operands.size(); ++k)
        if (advancesSlot(Instruction.Operands[k], Slot, true))
          report(CRowFinding::EKind::Unfollowed, Instruction, k, Slot,
                 EAnnotation::AdvancesWithin);
      break;
    default:
      break;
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
      // (A closure kept in a local that is only called, or given to a
      // parameter declared so, is in place by the shared analysis,
      // calledOnlyInPlace: the one notion the in-place analysis of
      // malterlib-actor-phase asks.)
      // (Of a closure held by a local variable: one written where it is
      // called is made in place by its lowering, and one given to a
      // parameter by its own rule.)
      const bool bHeldInPlace =
          Closure && Closure->isLambda() && Into.Root == ERoot::Local &&
          closureInPlace(Closure, Context) &&
          !isCalledInPlace(lambdaOfClosure(Closure, Context), Context);
      if ((Into.Root == ERoot::Temporary || bHeldInPlace) && Field &&
          bByReference && Credits &&
          !Credits->InPlaceClosuresFollowed.contains(Closure) &&
          Solver.parentOf(Made.Target.Id) >= 0 &&
          (bHeldInPlace ||
           inPlaceClosure(
               static_cast<unsigned>(Solver.parentOf(Made.Target.Id))))) {
        llvm::SmallVector<const Decl *, 1> &Recorded =
            Credits->InPlaceCallableOf[Field];
        if (!llvm::is_contained(Recorded, State.Parameter))
          Recorded.push_back(State.Parameter);
        return EKeptUse::Consumed;
      }
      if ((Into.Root == ERoot::Temporary || bHeldInPlace) && Field &&
          Field->getType()->isReferenceType() && Closure &&
          Closure->isLambda() &&
          (bHeldInPlace ||
           KeptInPlace.contains({Into.anchorKey(), Into.Context}))) {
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
    // Tested: a const member function called on it (a conversion to bool, an
    // emptiness test) that gives a number keeps nothing of it.
    if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Made.Declaration);
        Position == 0 && Method && Method->isImplicitObjectMemberFunction() &&
        Method->isConst() && !isa<CXXConstructorDecl>(Method) &&
        !callNotNamed(static_cast<ECall>(Made.Kind)) &&
        Method->getReturnType().getCanonicalType()->isArithmeticType())
      return EKeptUse::Ignore;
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
  // (In place by where it is written, or by the shared analysis: a local
  // closure that is only called.)
  const auto *CopyInto =
      Into.Path.size() == 1 && Into.Path[0].Kind == EStep::Field
          ? dyn_cast_or_null<FieldDecl>(Into.Path[0].Declaration)
          : nullptr;
  const auto *CopyClosure =
      CopyInto ? dyn_cast<CXXRecordDecl>(CopyInto->getParent()) : nullptr;
  if ((Into.Root == ERoot::Temporary || Into.Root == ERoot::Local) &&
      Into.Path.size() == 1 && Into.Path[0].Kind == EStep::Field &&
      (KeptInPlace.contains({Into.anchorKey(), Into.Context}) ||
       // (A closure written at an argument bound to a parameter that runs it
       // in place, D29: its body is the function's body, as a held one's.)
       (Into.Root == ERoot::Temporary && Solver.parentOf(Made.Target.Id) >= 0 &&
        inPlaceClosure(static_cast<unsigned>(Solver.parentOf(Made.Target.Id)))) ||
       (Into.Root == ERoot::Local && CopyClosure && CopyClosure->isLambda() &&
        closureInPlace(CopyClosure, Context) &&
        !isCalledInPlace(lambdaOfClosure(CopyClosure, Context), Context))))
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
  // Of a closure kept in a local, its own root follows the copy (what the
  // closure's body does with it is judged there as in the maker's body): a
  // making after that root has followed lets the copy go.
  if (State.Rule == EAnnotation::RunsGivenFunctionInPlace &&
      (Into.Root == ERoot::Local || Into.Root == ERoot::Temporary) &&
      CopyInto && CopyClosure && CopyClosure->isLambda() &&
      !isCalledInPlace(lambdaOfClosure(CopyClosure, Context), Context)) {
    if (!Credits || Credits->InPlaceClosuresFollowed.contains(CopyClosure))
      return EKeptUse::LetGo;
    llvm::SmallVector<const Decl *, 1> &Recorded =
        Credits->InPlaceCopyOf[CopyInto];
    if (!llvm::is_contained(Recorded, State.Parameter))
      Recorded.push_back(State.Parameter);
  }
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
  // Converted into a temporary of a type-erased class made at the argument: its
  // converting constructor declares that it keeps the callable
  // (DMibKeepsArgument, as for any holder), and the temporary, bound to a
  // parameter that runs it in place, lives only for the call.
  if (Made.Op == EOp::Construct)
    if (const auto *Constructor = dyn_cast<CXXConstructorDecl>(Callee);
        Constructor && k < Constructor->getNumParams() &&
        !Constructor->isCopyOrMoveConstructor() &&
        keepsArgument(Constructor, k) &&
        Made.Target.Kind == EOperand::Place &&
        Made.Target.Id < IR.Places.size() &&
        IR.Places[Made.Target.Id].Root == ERoot::Temporary &&
        IR.Places[Made.Target.Id].Path.empty() &&
        inPlaceClosure(Made.Target.Id))
      return true;
  // An address given where no reference is bound: the address taken.
  if (!Parameter ||
      (How == EKept::Address && !Parameter->getType()->isReferenceType()))
    return false;
  const auto *Of = cast<FunctionDecl>(Parameter->getDeclContext());
  return runsInPlaceParameter(Of, Parameter->getFunctionScopeIndex()) ||
         // (A parameter that runs it to completion before it returns is at
         // least that.)
         runsToCompletionParameter(Of, Parameter->getFunctionScopeIndex());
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
    // (By copy, an init capture too: the copy is a member of the closure;
    // every use of it in the body is judged as the same use of the callable
    // written in the maker's body.)
    for (const LambdaCapture &Capture : Lambda->captures()) {
      if (!Capture.capturesVariable() || Capture.getCaptureKind() != LCK_ByCopy)
        continue;
      const FieldDecl *Field = Captures.lookup(Capture.getCapturedVar());
      const auto Recorded =
          Field ? Credits->InPlaceCopyOf.find(Field)
                : Credits->InPlaceCopyOf.end();
      if (Recorded == Credits->InPlaceCopyOf.end())
        continue;
      for (const Decl *Parameter : Recorded->second) {
        for (unsigned Id = 0; Id < IR.Places.size(); ++Id) {
          const CPlace &Each = IR.Places[Id];
          if (Each.Root == ERoot::This && Each.Path.size() == 1 &&
              Each.Path[0].Kind == EStep::Field &&
              Each.Path[0].Declaration == Field)
            RecordedPlaces.push_back({Parameter, Id});
        }
        const auto *Of = dyn_cast<ParmVarDecl>(Parameter);
        if (Of && !llvm::is_contained(
                      Followed,
                      std::make_pair(Of, EAnnotation::RunsGivenFunctionInPlace)))
          Followed.push_back({Of, EAnnotation::RunsGivenFunctionInPlace});
      }
    }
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
    // copy into a temporary that nothing uses is let go where it is made: of
    // each, where it is made and whether it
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
    // where it is bound.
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
  // (A member of a union is a step of a path too.)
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
  // An explicit object parameter is no path.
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
  // One definition: a conditional of objects names no path.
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
  return Expected.Of &&
         ((Credits && Credits->RemovesFrom && IR.Owner &&
           Credits->RemovesFrom(IR.Owner, Expected.Of)) ||
          givenToForeignCode(Expected));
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
      // A cast that keeps the address and adds no non-const (no const
      // removed, not through an integer).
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
  // path.
  // (Every arm annotated alike, or not annotated: the call on it is a call
  // on the annotated ones, each arm judged.)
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
  // collection would run it on its slots; null of one too. An
  // element given to a pointer or reference to the element type is judged as
  // an element, whatever its class holds (an entry holding an actor handle,
  // whose class has a call operator).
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
      // below; anything else nothing.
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
  // address is reported. A reference bound to it is given its
  // address, not dereferenced again.)
  auto UsedOnlyAs = [&](llvm::function_ref<bool(const CInstruction &User,
                                                unsigned iOperand)>
                            Allowed) { return usedOnlyAs(Instruction, Allowed); };
  // A reference to a slot: a view of it formed where the call is, const only
  // by the const-view condition there (ConstResultBit, CONTRACTS.md §2.5.0,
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
  // written, a leaving unless the const-view condition makes it const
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

const CXXRecordDecl *CVerification::madeClass() const {
  if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(IR.Owner);
      Method && isa<CXXConstructorDecl, CXXDestructorDecl>(Method))
    return Method->getParent()->getCanonicalDecl();
  if (const auto *Field = dyn_cast_or_null<FieldDecl>(IR.Owner);
      Field && IR.Kind == ERootKind::DefaultInitializer)
    return madeClassOf(Field);
  return nullptr;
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
    // (The call operator of a generic lambda is a body of its own, named so;
    // the phase rule names what it is in.)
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
  // report, at the call; isVerifiedRoot). (Of a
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
    // there, not at the use; of one a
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
        return !promiseResult(Callee);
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
          // A handle moved is still the handle (followed through the move).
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
              (keepsArgument(Method, 0) || promiseResult(Method))) {
            Leaves();
            break;
          }
        } else if (!bConstObject && promiseResult(Method)) {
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
      if (bNonConst && (bActor || promiseResult(Target) ||
                        keepsArgument(Target, iParameter))) {
        Leaves();
        break;
      }
      // A handle given to an operator not as its object (A5, handleOperator):
      // compared, it reads; a free `*` or `[]` gives what it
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
      // leaves, in a constructor too (a handle given to a call, or assigned
      // to what isn't a local).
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

/// The object the annotated member \p Member is named on in \p S, as written
/// (of a pointer or reference member, the member itself), or null.
static const Expr *localObjectOf(const Stmt *S, const Decl *Member) {
  const auto *E = dyn_cast_or_null<Expr>(S);
  for (int Steps = 0; E && Member && Steps < 16; ++Steps) {
    E = E->IgnoreParenImpCasts();
    if (const auto *Named = dyn_cast<MemberExpr>(E)) {
      if (Named->getMemberDecl()->getCanonicalDecl() ==
          Member->getCanonicalDecl()) {
        const QualType Type = Named->getMemberDecl()->getType();
        return Type->isPointerType() || Type->isReferenceType()
                   ? Named
                   : Named->getBase();
      }
      E = Named->getBase();
      continue;
    }
    if (const auto *Unary = dyn_cast<UnaryOperator>(E)) {
      E = Unary->getSubExpr();
      continue;
    }
    if (const auto *Subscript = dyn_cast<ArraySubscriptExpr>(E)) {
      E = Subscript->getBase();
      continue;
    }
    if (const auto *Call = dyn_cast<CXXMemberCallExpr>(E)) {
      E = Call->getImplicitObjectArgument();
      continue;
    }
    if (const auto *Call = dyn_cast<CallExpr>(E); Call && Call->getNumArgs()) {
      E = Call->getArg(0);
      continue;
    }
    if (const auto *Temporary = dyn_cast<MaterializeTemporaryExpr>(E)) {
      E = Temporary->getSubExpr();
      continue;
    }
    return nullptr;
  }
  return nullptr;
}

/// Whether \p E is in an unevaluated operand (`sizeof`, `noexcept`, a `typeid`
/// that isn't evaluated) or in the branch of an `if constexpr` that is
/// discarded, through the lambdas it is in: not a use.
static bool localDiscarded(const Stmt *E, ASTContext &Context) {
  if (!E)
    return false;
  DynTypedNode Node = DynTypedNode::create(*E);
  const Stmt *Child = E;
  for (int Steps = 0; Steps < 256; ++Steps) {
    const auto Parents = parentsOf(Context, Node);
    if (Parents.empty())
      return false;
    Node = Parents[0];
    if (Node.get<TypeLoc>())
      return false;
    if (const auto *Function = Node.get<FunctionDecl>()) {
      const auto *Method = dyn_cast<CXXMethodDecl>(Function);
      if (!Method || !Method->getParent()->isLambda())
        return false;
      continue;
    }
    if (Node.get<Decl>())
      continue;
    const Stmt *S = Node.get<Stmt>();
    if (!S)
      return false;
    if (isa<UnaryExprOrTypeTraitExpr, CXXNoexceptExpr>(S))
      return true;
    if (const auto *Typeid = dyn_cast<CXXTypeidExpr>(S);
        Typeid && !Typeid->isPotentiallyEvaluated())
      return true;
    if (const auto *If = dyn_cast<IfStmt>(S);
        If && If->isConstexpr() && Child != If->getCond() &&
        Child != If->getInit())
      if (const std::optional<llvm::APSInt> Value =
              If->getCond() && !If->getCond()->isValueDependent()
                  ? If->getCond()->getIntegerConstantExpr(Context)
                  : std::nullopt) {
        const bool bTaken = *Value != 0;
        if ((Child == If->getThen() && !bTaken) ||
            (Child == If->getElse() && bTaken))
          return true;
      }
    Child = S;
  }
  return false;
}

/// Whether \p S is the call a range-based `for` makes to begin or end its
/// range (the initializer of its hidden `__begin` or `__end`): the range is
/// iterated by the language, which gives its entries.
namespace {
/// Which call of a range-based `for` a call is: none, the one making its
/// begin iterator, or its end.
enum class ELocalRangeFor : uint8_t { None, Begin, End };
} // namespace
static ELocalRangeFor localRangeForCall(const Stmt *S, ASTContext &Context) {
  for (int Steps = 0; S && Steps < 8; ++Steps) {
    const auto Parents = parentsOf(Context, *S);
    if (Parents.empty())
      return ELocalRangeFor::None;
    if (const auto *Hidden = Parents[0].get<VarDecl>()) {
      if (!Hidden->isImplicit() || !Hidden->getIdentifier())
        return ELocalRangeFor::None;
      if (Hidden->getName().starts_with("__begin"))
        return ELocalRangeFor::Begin;
      if (Hidden->getName().starts_with("__end"))
        return ELocalRangeFor::End;
      return ELocalRangeFor::None;
    }
    S = Parents[0].get<Expr>();
    if (!isa_and_nonnull<ImplicitCastExpr, MaterializeTemporaryExpr,
                         ExprWithCleanups, CXXBindTemporaryExpr>(S))
      return ELocalRangeFor::None;
  }
  return ELocalRangeFor::None;
}

/// What an object of \p Type holds that a holder operation reaches: the
/// members declared DMibActorEntries (heldFields: by value at any depth, in
/// its bases, through an owner that isn't to an actor) and the phase flags; an
/// array holds what its elements hold; a class template made with a holder's
/// class (an optional, a container of holders) holds what its template
/// argument holds. Once per type.
namespace {
struct CLocalHeld {
  llvm::DenseMap<const clang::Type *,
                 std::pair<llvm::SmallVector<const FieldDecl *, 2>,
                           llvm::SmallVector<const FieldDecl *, 2>>>
      Held;
  std::optional<std::vector<const CXXRecordDecl *>> Polymorphic;
  /// Of them, those that hold an annotated member or a phase flag.
  std::optional<std::vector<const CXXRecordDecl *>> PolymorphicHolders;
  /// Of localHolderType: per type, whether it is a holder (bit 0) and
  /// whether it or a class derived from it is one (bit 1).
  llvm::DenseMap<const clang::Type *, uint8_t> Holder;
  /// Of localNamed, per declaration; of localRootWritten, per callee whether
  /// a call of it is written with what the rule judges.
  llvm::DenseMap<const Decl *, bool> Named, Callee;
  /// Of localRootWritten, localHolderType per type as written.
  llvm::DenseMap<std::pair<void *, unsigned>, bool> Written;
  /// Of localRootWritten, per root (its owner and default).
  llvm::DenseMap<std::pair<const Decl *, const Expr *>, bool> Roots;
};
} // namespace

/// The members an object of \p Type holds by value (its own, its bases',
/// its members' at any depth, not an array's elements, not through a
/// pointer) that a pointer of the same object is declared to be cleared with
/// (DMibActorEntryCleared): each with the steps from the object to it, as
/// THE "NOT CHANGED SINCE" PASS designates them.
static void localClearedHeld(
    QualType Type,
    llvm::SmallVectorImpl<
        std::pair<llvm::SmallVector<std::pair<unsigned, const void *>, 4>,
                  const FieldDecl *>> &Out,
    llvm::SmallVector<std::pair<unsigned, const void *>, 4> Path = {},
    unsigned Depth = 0) {
  const CXXRecordDecl *Class = Type.isNull() ? nullptr : Type->getAsCXXRecordDecl();
  if (!Class || !Class->hasDefinition() || Depth > 8)
    return;
  Class = Class->getDefinition();
  for (const CXXBaseSpecifier &Base : Class->bases()) {
    auto Into = Path;
    Into.push_back({3, Base.getType()->getAsCXXRecordDecl()});
    localClearedHeld(Base.getType(), Out, std::move(Into), Depth + 1);
  }
  for (const FieldDecl *Field : Class->fields()) {
    auto Into = Path;
    Into.push_back({1, Field});
    if (!entryClearedPointers(Field).empty())
      Out.push_back({Into, Field});
    if (!Field->getType()->isReferenceType() &&
        !Field->getType()->isPointerType())
      localClearedHeld(Field->getType(), Out, std::move(Into), Depth + 1);
  }
}

static void localHeldBy(QualType Type, const ASTContext &Context,
                        llvm::SmallVectorImpl<const FieldDecl *> &Members,
                        llvm::SmallVectorImpl<const FieldDecl *> &Flags,
                        unsigned Depth = 0) {
  if (!Type.isNull() && Type->isArrayType())
    Type = QualType(Type->getBaseElementTypeUnsafe(), 0);
  if (Type.isNull() || Type->isDependentType() || !Type->getAsCXXRecordDecl())
    return;
  auto &Cache = astCache<CLocalHeld>(Context).Held;
  const clang::Type *Key = Type.getCanonicalType().getTypePtr();
  if (const auto It = Cache.find(Key); It != Cache.end()) {
    Members.append(It->second.first.begin(), It->second.first.end());
    Flags.append(It->second.second.begin(), It->second.second.end());
    return;
  }
  llvm::SmallVector<const FieldDecl *, 2> OwnMembers, OwnFlags;
  heldFields(
      Type,
      [](const FieldDecl *Field) {
        return localEntriesPhases(Field).has_value();
      },
      OwnMembers);
  if (holdsPhaseFlag(Type))
    phaseHeldFlags(Type, OwnFlags);
  if (OwnMembers.empty() && OwnFlags.empty() && Depth <= 2)
    if (const auto *Made = dyn_cast<ClassTemplateSpecializationDecl>(
            Type->getAsCXXRecordDecl()))
      for (const TemplateArgument &Argument : Made->getTemplateArgs().asArray())
        if (Argument.getKind() == TemplateArgument::Type &&
            !isActorClass(Argument.getAsType()->getAsCXXRecordDecl()))
          localHeldBy(Argument.getAsType(), Context, OwnMembers, OwnFlags,
                      Depth + 1);
  Cache[Key] = {OwnMembers, OwnFlags};
  Members.append(OwnMembers.begin(), OwnMembers.end());
  Flags.append(OwnFlags.begin(), OwnFlags.end());
}

/// The polymorphic classes of the translation unit (what a pointer to a base
/// with a virtual destructor can point to).
static llvm::ArrayRef<const CXXRecordDecl *>
localPolymorphicClasses(ASTContext &Context) {
  std::optional<std::vector<const CXXRecordDecl *>> &Classes =
      astCache<CLocalHeld>(Context).Polymorphic;
  if (!Classes) {
    Classes.emplace();
    for (const clang::Type *Each : snapshotOf(Context.getTypes()))
      if (const CXXRecordDecl *Class =
              isa<RecordType>(Each) ? Each->getAsCXXRecordDecl() : nullptr;
          Class && Class->hasDefinition() && !Class->isDependentType() &&
          Class->getDefinition()->isPolymorphic())
        Classes->push_back(Class->getDefinition());
  }
  return *Classes;
}

/// Whether an object of type \p From can reach, by DECLARED TYPES only, an
/// object of one of \p Holders through the pointers and references it holds:
/// through its members held by value, its bases, its arrays' elements and a
/// closure's captures, a pointer or reference member reaches what its
/// pointee is (a class, one derived from it in the unit or a base of it) and
/// on through what that holds. A pointer to `void`, to a function or to
/// what isn't complete reaches everything (a type-erased callable keeps
/// one). What isn't a pointer, a reference or a class reaches nothing.
static bool localTypeReaches(QualType From,
                             llvm::ArrayRef<QualType> Holders,
                             ASTContext &Context) {
  auto Matches = [&](const CXXRecordDecl *Class) {
    return llvm::any_of(Holders, [&](QualType Target) {
      const CXXRecordDecl *Each = Target->getAsCXXRecordDecl();
      if (!Each)
        return Context.hasSameUnqualifiedType(Context.getCanonicalTagType(Class),
                                              Target);
      Each = Each->getDefinition() ? Each->getDefinition() : Each;
      return Each->getCanonicalDecl() == Class->getCanonicalDecl() ||
             (Class->hasDefinition() && Each->hasDefinition() &&
              (Class->isDerivedFrom(Each) || Each->isDerivedFrom(Class)));
    });
  };
  llvm::SmallVector<std::pair<QualType, bool>, 16> Work{{From, false}};
  llvm::DenseSet<std::pair<const clang::Type *, unsigned>> Seen;
  while (!Work.empty()) {
    QualType Type = Work.back().first;
    const bool bPointee = Work.back().second;
    Work.pop_back();
    if (Type.isNull())
      continue;
    Type = Context.getBaseElementType(Type.getNonReferenceType())
               .getCanonicalType();
    if (!Seen.insert({Type.getTypePtr(), bPointee ? 1u : 0u}).second)
      continue;
    // A pointer member's pointee: what it is, and what that holds.
    if (const clang::Type *Pointee = Type->getPointeeOrArrayElementType();
        Type->isPointerType() || Type->isMemberPointerType()) {
      if (Type->isMemberPointerType() || Pointee->isVoidType() ||
          Pointee->isFunctionType() || Pointee->isIncompleteType())
        return true;
      Work.push_back({QualType(Pointee, 0), true});
      continue;
    }
    if (bPointee && llvm::any_of(Holders, [&](QualType Target) {
          return Context.hasSameUnqualifiedType(Target, Type);
        }))
      return true;
    const CXXRecordDecl *Class = Type->getAsCXXRecordDecl();
    if (!Class || !Class->hasDefinition())
      continue;
    Class = Class->getDefinition();
    if (bPointee) {
      if (Matches(Class))
        return true;
      // (What a pointer to a polymorphic class points to may be of a class
      // derived from it.)
      if (Class->isPolymorphic())
        for (const CXXRecordDecl *Derived : localPolymorphicClasses(Context))
          if (Derived->isDerivedFrom(Class))
            Work.push_back({Context.getCanonicalTagType(Derived), true});
    }
    for (const CXXBaseSpecifier &Base : Class->bases())
      Work.push_back({Base.getType(), bPointee});
    for (const FieldDecl *Field : Class->fields()) {
      const QualType Held = Field->getType();
      // (A reference member refers to what its type is.)
      if (Held->isReferenceType())
        Work.push_back({Held.getNonReferenceType(), true});
      else
        Work.push_back({Held, bPointee});
    }
  }
  return false;
}

/// Whether \p Class (or a base of it) has a data member that holds an
/// annotated member or a phase flag BY VALUE (itself, an element of an array
/// member, or what such a member holds by value): not through a pointer or
/// a reference.
static bool localHoldsHolderByValue(const CXXRecordDecl *Class,
                                    ASTContext &Context, unsigned Depth = 0) {
  if (!Class || !Class->hasDefinition() || Depth > 4)
    return false;
  Class = Class->getDefinition();
  for (const CXXBaseSpecifier &Base : Class->bases())
    if (localHoldsHolderByValue(Base.getType()->getAsCXXRecordDecl(), Context,
                                Depth + 1))
      return true;
  for (const FieldDecl *Field : Class->fields()) {
    QualType Type = Field->getType();
    if (Type->isReferenceType() || Type->isPointerType())
      continue;
    // (The annotated member itself, or a phase flag, held by value: the
    // class is the holder, whatever the member's type is.)
    if (localEntriesPhases(Field) || phaseFlagMember(Field))
      return true;
    Type = QualType(Type->getBaseElementTypeUnsafe(), 0);
    if (!Type->getAsCXXRecordDecl() || Type->isDependentType())
      continue;
    llvm::SmallVector<const FieldDecl *, 2> Members, Flags;
    localHeldBy(Type, Context, Members, Flags);
    if ((!Members.empty() || !Flags.empty()) &&
        (localEntriesPhases(Field) || phaseFlagMember(Field) ||
         localHoldsHolderByValue(Type->getAsCXXRecordDecl(), Context,
                                 Depth + 1) ||
         llvm::any_of(Type->getAsCXXRecordDecl()->fields(),
                      [](const FieldDecl *Inner) {
                        return localEntriesPhases(Inner) ||
                               phaseFlagMember(Inner);
                      })))
      return true;
  }
  return false;
}

/// Whether \p Type (through references, pointers and arrays) is a holder
/// (localHeldBy), owns one, or is a class template made with one; with
/// \p bDerived also a class with a virtual destructor that a holder of the
/// unit derives from (what a pointer to it can end).
static bool localHolderType(QualType Type, ASTContext &Context, bool bDerived,
                            unsigned Depth = 0) {
  if (Type.isNull() || Depth > 4)
    return false;
  Type = Type.getNonReferenceType();
  while (Type->isPointerType() || Type->isArrayType())
    Type = Type->isPointerType()
               ? Type->getPointeeType()
               : QualType(Type->getBaseElementTypeUnsafe(), 0);
  const CXXRecordDecl *Class = Type->getAsCXXRecordDecl();
  if (!Class || Type->isDependentType())
    return false;
  // (Cached of the outermost question only: one asked deeper stops at the
  // depth.)
  auto &Cache = astCache<CLocalHeld>(Context).Holder;
  const clang::Type *Key = Type.getCanonicalType().getTypePtr();
  if (const auto It = Cache.find(Key); Depth == 0 && It != Cache.end())
    return bDerived ? (It->second & 2) : (It->second & 1);
  llvm::SmallVector<const FieldDecl *, 2> Members, Flags;
  localHeldBy(Type, Context, Members, Flags);
  bool bHolder = !Members.empty() || !Flags.empty();
  // (Or a member by value that a pointer of the same object is declared to
  // be cleared with: moved out, assigned or exchanged, it loses its entries,
  // DMibActorEntryCleared.)
  if (!bHolder) {
    llvm::SmallVector<
        std::pair<llvm::SmallVector<std::pair<unsigned, const void *>, 4>,
                  const FieldDecl *>,
        2>
        Cleared;
    localClearedHeld(Type, Cleared);
    bHolder = !Cleared.empty();
  }
  if (!bHolder && Class->hasDefinition()) {
    if (const QualType Owned = ownedType(Class); !Owned.isNull())
      bHolder = localHolderType(Owned, Context, false, Depth + 1);
    if (const auto *Made = dyn_cast<ClassTemplateSpecializationDecl>(Class))
      for (const TemplateArgument &Argument : Made->getTemplateArgs().asArray())
        if (!bHolder && Argument.getKind() == TemplateArgument::Type)
          bHolder =
              localHolderType(Argument.getAsType(), Context, false, Depth + 1);
  }
  uint8_t Bits = bHolder ? 3 : 0;
  if (!bHolder && Depth == 0 && Class->hasDefinition() &&
      Class->getDestructor() && Class->getDestructor()->isVirtual()) {
    // (The polymorphic classes of the unit that hold one, once.)
    auto &Holders = astCache<CLocalHeld>(Context).PolymorphicHolders;
    if (!Holders) {
      Holders.emplace();
      for (const CXXRecordDecl *Each : localPolymorphicClasses(Context)) {
        Members.clear();
        Flags.clear();
        localHeldBy(Context.getCanonicalTagType(Each), Context, Members,
                    Flags);
        if (!Members.empty() || !Flags.empty())
          Holders->push_back(Each);
      }
    }
    if (llvm::any_of(*Holders, [&](const CXXRecordDecl *Derived) {
          return Derived->isDerivedFrom(Class);
        }))
      Bits |= 2;
  }
  if (Depth == 0)
    Cache[Key] = Bits;
  return bDerived ? (Bits & 2) : (Bits & 1);
}

/// Of a parameter of a function declared a phase function (D6): whether
/// what a call gives it is judged at the call: a changeable reference or
/// pointer to a holder of an annotated member or a phase flag (\p Members:
/// the members and flags it holds), or to a collection (declared
/// DMibActorEntries or not: D6 settles authority, D12 the boundary).
static bool
localPhaseParameterJudged(const ParmVarDecl *Parameter,
                          const ASTContext &Context,
                          llvm::SmallVectorImpl<const FieldDecl *> &Members) {
  const QualType Type = Parameter->getType();
  if (!Type->isReferenceType() && !Type->isPointerType())
    return false;
  QualType Held = Type.getNonReferenceType();
  if (Held->isPointerType())
    Held = Held->getPointeeType();
  if (Held.isConstQualified())
    return false;
  llvm::SmallVector<const FieldDecl *, 2> Flags;
  localHeldBy(Held, Context, Members, Flags);
  Members.append(Flags.begin(), Flags.end());
  const CXXRecordDecl *Class = Held->getAsCXXRecordDecl();
  const auto [Container, Element] =
      Class ? localAnnotatedContainer(Class)
            : std::pair<const CXXRecordDecl *, unsigned>();
  const bool bCollection =
      isListedContainer(Held, Context) ||
      (Container && Container == Class && Element != LocalNoElement);
  return !Members.empty() || bCollection;
}

/// Whether \p Callee is a constructor or an assignment its class's author
/// wrote (not implicit or defaulted, wherever it is defaulted): its body is
/// judged on its own.
/// Whether \p Class is a class template made with a holder's class that holds
/// no holder by value itself (a container of holders: a vector, a map, a
/// bag): its elements are what a holder is made of, its operations are the
/// container's code, judged at the call (D7), whoever wrote them.
static bool localContainerOfHolders(const CXXRecordDecl *Class) {
  if (!Class || !Class->hasDefinition() ||
      !isa<ClassTemplateSpecializationDecl>(Class))
    return false;
  ASTContext &Context = Class->getASTContext();
  // (A pointer class that owns nothing, of OwnerTypes `pointer` or `weak`,
  // refers to the holder: clearing or replacing it ends no holder.)
  if (localHoldsHolderByValue(Class, Context) || referringWithoutOwning(Class))
    return false;
  // (What it is made with, a holder, that it holds through a pointer, a
  // reference or an array by its declared types: a bag of numbers made with a
  // holder's class holds none.)
  llvm::SmallVector<QualType, 2> Holders;
  for (const TemplateArgument &Argument :
       cast<ClassTemplateSpecializationDecl>(Class)
           ->getTemplateArgs()
           .asArray())
    if (Argument.getKind() == TemplateArgument::Type &&
        localHolderType(Argument.getAsType(), Context, false))
      Holders.push_back(Argument.getAsType());
  return !Holders.empty() &&
         (isListedContainer(Context.getCanonicalTagType(Class), Context) ||
          localTypeReaches(Context.getCanonicalTagType(Class), Holders,
                           Context));
}

static bool localUserWritten(const FunctionDecl *Callee) {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
  // (An owner's operations are what owners do: judged at the call; so are the
  // copy and move of a container of holders, whose body is the container's
  // own code.)
  return Method && Method->getParent()->hasDefinition() &&
         ownedType(Method->getParent()).isNull() &&
         !(localContainerOfHolders(Method->getParent()) &&
           (Method->isCopyAssignmentOperator() ||
            Method->isMoveAssignmentOperator() ||
            (isa<CXXConstructorDecl>(Method) &&
             (cast<CXXConstructorDecl>(Method)->isCopyConstructor() ||
              cast<CXXConstructorDecl>(Method)->isMoveConstructor())))) &&
         (isa<CXXConstructorDecl>(Method) ||
          Method->getOverloadedOperator() == OO_Equal) &&
         Method->isUserProvided() && !Method->isDefaulted();
}

/// The calls of the call operator of the closure class \p Closure in
/// \p Body, in every spelling (`f(...)`, `f.operator()(...)`, through
/// parentheses and casts), with their objects and arguments.
static void localClosureCalls(
    const Stmt *Body, const CXXRecordDecl *Closure,
    llvm::SmallVectorImpl<std::pair<const Expr *, llvm::ArrayRef<const Expr *>>>
        &Calls) {
  llvm::SmallVector<const Stmt *, 32> Work{Body};
  while (!Work.empty()) {
    const Stmt *Each = Work.pop_back_val();
    if (!Each)
      continue;
    if (const auto *Called = dyn_cast<CXXOperatorCallExpr>(Each);
        Called && Called->getOperator() == OO_Call &&
        Called->getNumArgs() >= 1 &&
        Called->getArg(0)->getType()->getAsCXXRecordDecl() == Closure)
      Calls.push_back({Called->getArg(0),
                       llvm::ArrayRef(Called->getArgs() + 1,
                                      Called->getNumArgs() - 1)});
    else if (const auto *Member = dyn_cast<CXXMemberCallExpr>(Each);
             Member && Member->getMethodDecl() &&
             Member->getMethodDecl()->getOverloadedOperator() == OO_Call &&
             Member->getMethodDecl()->getParent() == Closure)
      Calls.push_back(
          {Member->getImplicitObjectArgument(),
           llvm::ArrayRef(Member->getArgs(), Member->getNumArgs())});
    // (`f.operator ()(...)` of a call operator with an explicit object
    // parameter: a plain call given the object first.)
    else if (const auto *Plain = dyn_cast<CallExpr>(Each);
             Plain && !isa<CXXOperatorCallExpr, CXXMemberCallExpr>(Plain) &&
             Plain->getNumArgs() >= 1)
      if (const auto *Method =
              dyn_cast_or_null<CXXMethodDecl>(Plain->getDirectCallee());
          Method && Method->isExplicitObjectMemberFunction() &&
          Method->getOverloadedOperator() == OO_Call &&
          Method->getParent() == Closure)
        Calls.push_back({Plain->getArg(0),
                         llvm::ArrayRef(Plain->getArgs() + 1,
                                        Plain->getNumArgs() - 1)});
    for (const Stmt *Child : childrenOnce(Each))
      Work.push_back(Child);
    // (The body of a block written in the body is a part of it.)
    if (const auto *Block = dyn_cast<BlockExpr>(Each))
      Work.push_back(Block->getBody());
  }
}

/// Which argument of a call of the closure's call operator (localClosureCalls:
/// the arguments after the object) \p Parameter is given; none for an
/// explicit object parameter, which is the closure itself.
static std::optional<unsigned>
localClosureArgumentIndex(const ParmVarDecl *Parameter) {
  const auto *Operator =
      dyn_cast_or_null<CXXMethodDecl>(Parameter->getDeclContext());
  const unsigned Index = Parameter->getFunctionScopeIndex();
  if (!Operator || !Operator->isExplicitObjectMemberFunction())
    return Index;
  if (Index == 0)
    return std::nullopt;
  return Index - 1;
}

/// The lambda expression of the closure class \p Closure in the function
/// it is made in (\p Maker), or null.
static const LambdaExpr *localLambdaOf(const CXXRecordDecl *Closure,
                                       const FunctionDecl *&Maker,
                                       const Stmt *&Body,
                                       ASTContext &Context) {
  const CXXMethodDecl *Call =
      Closure && Closure->isLambda() ? Closure->getLambdaCallOperator() : nullptr;
  Maker = Call && Call->getBody()
              ? enclosingPhaseFunction(Call->getBody(), Context)
              : nullptr;
  Body = nullptr;
  // (A closure written in the body of a function template's specialization,
  // a generic lambda's call operator: its lambda expression is in that
  // instantiated body, not in the pattern the enclosing function's is.)
  if (const auto *Around =
          Closure ? dyn_cast_or_null<FunctionDecl>(Closure->getDeclContext())
                  : nullptr;
      Around && Around->isTemplateInstantiation() && Around->getBody())
    Maker = Around;
  if (Maker)
    Body = Maker->getBody();
  // (A closure written in a default member initializer, also inside the
  // closures made there: the initializer is what it is made in, D24.)
  if (!Maker)
    for (const DeclContext *Each = Closure ? Closure->getDeclContext() : nullptr;
         Each && !Body;) {
      const auto *Operator = dyn_cast<CXXMethodDecl>(Each);
      if (!Operator || !Operator->getParent()->isLambda())
        break;
      const CXXRecordDecl *Outer = Operator->getParent();
      if (const auto *Field =
              dyn_cast_or_null<FieldDecl>(Outer->getLambdaContextDecl()))
        Body = Field->getInClassInitializer();
      Each = Outer->getDeclContext();
    }
  if (!Body)
    return nullptr;
  llvm::SmallVector<const Stmt *, 32> Work{Body};
  while (!Work.empty()) {
    const Stmt *Each = Work.pop_back_val();
    if (!Each)
      continue;
    if (const auto *Made = dyn_cast<LambdaExpr>(Each);
        Made && Made->getLambdaClass() == Closure)
      return Made;
    for (const Stmt *Child : childrenOnce(Each))
      Work.push_back(Child);
    if (const auto *Block = dyn_cast<BlockExpr>(Each))
      Work.push_back(Block->getBody());
  }
  return nullptr;
}

/// Whether what the data member \p Field (a pointer, or an array of
/// pointers) points to is a part of its object (D13: declared DMibOwnedPart,
/// memberPointeeIsPart).
static bool localPartPointer(const Decl *Field) {
  const auto *Member = dyn_cast_or_null<FieldDecl>(Field);
  return Member && ownedPartCandidate(Member) &&
         memberPointeeIsPart(Member, Member->getType(),
                             Member->getASTContext());
}

/// Whether \p E designates `this` (or what it holds by value, also through
/// `*`, `&`, what an owner member owns and what a pointer member declared
/// DMibOwnedPart points to).
static bool localDesignatesThis(const Expr *E) {
  for (int Steps = 0; E && Steps < 16; ++Steps) {
    E = E->IgnoreParenImpCasts();
    if (isa<CXXThisExpr>(E))
      return true;
    if (const auto *Unary = dyn_cast<UnaryOperator>(E)) {
      E = Unary->getSubExpr();
      continue;
    }
    // What an owner member owns.
    if (const auto *Operator = dyn_cast<CXXOperatorCallExpr>(E);
        Operator && Operator->getNumArgs() >= 1 &&
        (Operator->getOperator() == OO_Arrow ||
         Operator->getOperator() == OO_Star)) {
      const CXXRecordDecl *Owner =
          Operator->getArg(0)->getType()->getAsCXXRecordDecl();
      if (!Owner || !Owner->hasDefinition() || ownedType(Owner).isNull())
        return false;
      E = Operator->getArg(0);
      continue;
    }
    // What an owner member's named access gives (`f_Get()` of
    // OwnerAccessMethods, D24): what it owns, as `*` and `->` give.
    if (const auto *Call = dyn_cast<CXXMemberCallExpr>(E)) {
      const CXXMethodDecl *Method = Call->getMethodDecl();
      const CXXRecordDecl *Owner = Method ? Method->getParent() : nullptr;
      if (!Owner || !Owner->hasDefinition() || ownedType(Owner).isNull() ||
          ownerAccessOf(Method).isNull() || !Call->getImplicitObjectArgument())
        return false;
      E = Call->getImplicitObjectArgument();
      continue;
    }
    // An element of an array of pointers declared DMibOwnedPart.
    if (const auto *Subscript = dyn_cast<ArraySubscriptExpr>(E)) {
      const auto *Array =
          dyn_cast<MemberExpr>(Subscript->getBase()->IgnoreParenImpCasts());
      if (!Array || !localPartPointer(Array->getMemberDecl()))
        return false;
      E = Array->getBase();
      continue;
    }
    const auto *Member = dyn_cast<MemberExpr>(E);
    if (!Member || !isa<FieldDecl>(Member->getMemberDecl()) ||
        Member->getMemberDecl()->getType()->isReferenceType() ||
        (Member->getMemberDecl()->getType()->isPointerType() &&
         !localPartPointer(Member->getMemberDecl())))
      return false;
    E = Member->getBase();
  }
  return false;
}

/// Whether \p Parameter is of a closure that runs within its maker (D2)
/// and every call of it there, in any spelling, gives it `this` (or what
/// `this` holds by value, also through `*`): then it is the maker's own
/// object.
static bool localInPlaceArgumentIsThis(const ParmVarDecl *Parameter,
                                       ASTContext &Context) {
  const auto *Call =
      Parameter ? dyn_cast_or_null<CXXMethodDecl>(Parameter->getDeclContext())
                : nullptr;
  if (!Call || !Call->getParent()->isLambda() ||
      !closureInPlace(Call->getParent(), Context))
    return false;
  const FunctionDecl *Maker = nullptr;
  const Stmt *MakerBody = nullptr;
  if (!localLambdaOf(Call->getParent(), Maker, MakerBody, Context))
    return false;
  const std::optional<unsigned> Index = localClosureArgumentIndex(Parameter);
  if (!Index)
    return false;
  llvm::SmallVector<std::pair<const Expr *, llvm::ArrayRef<const Expr *>>, 2>
      Calls;
  localClosureCalls(MakerBody, Call->getParent(), Calls);
  return !Calls.empty() &&
         llvm::all_of(Calls, [&](const auto &Each) {
           return *Index < Each.second.size() &&
                  localDesignatesThis(Each.second[*Index]);
         });
}

/// Whether \p Parameter is of a closure that runs within its maker (D2) and
/// every call of it there gives it a local object of the maker (by value, not
/// a reference or a pointer), or its address: its own storage, in no list. The
/// parameter is what the calls give.
static bool localInPlaceArgumentIsOwnStorage(const ParmVarDecl *Parameter,
                                             ASTContext &Context) {
  const auto *Call =
      Parameter ? dyn_cast_or_null<CXXMethodDecl>(Parameter->getDeclContext())
                : nullptr;
  if (!Call || !Call->getParent()->isLambda() ||
      !closureInPlace(Call->getParent(), Context))
    return false;
  const FunctionDecl *Maker = nullptr;
  const Stmt *MakerBody = nullptr;
  if (!localLambdaOf(Call->getParent(), Maker, MakerBody, Context))
    return false;
  const std::optional<unsigned> Index = localClosureArgumentIndex(Parameter);
  if (!Index)
    return false;
  llvm::SmallVector<std::pair<const Expr *, llvm::ArrayRef<const Expr *>>, 2>
      Calls;
  localClosureCalls(MakerBody, Call->getParent(), Calls);
  return !Calls.empty() &&
         llvm::all_of(Calls, [&](const auto &Each) {
           if (*Index >= Each.second.size())
             return false;
           const Expr *Given = Each.second[*Index]->IgnoreParenImpCasts();
           if (const auto *Address = dyn_cast<UnaryOperator>(Given);
               Address && Address->getOpcode() == UO_AddrOf)
             Given = Address->getSubExpr()->IgnoreParenImpCasts();
           const auto *Ref = dyn_cast<DeclRefExpr>(Given);
           const auto *Local = Ref ? dyn_cast<VarDecl>(Ref->getDecl()) : nullptr;
           return Local && Local->hasLocalStorage() &&
                  !Local->getType()->isReferenceType() &&
                  !Local->getType()->isPointerType() &&
                  !Local->getType()->isArrayType();
         });
}

/// Whether \p Local is a local pointer variable that is never pointed
/// elsewhere: every use of it in \p Body reads its value (a load), or
/// captures it into a closure (by copy, or by reference: what the closure
/// does with it is in the walk, its body being in \p Body).
static bool localNeverRepointed(const VarDecl *Local, const Stmt *Body,
                                ASTContext &Context) {
  if (!Body)
    return false;
  llvm::SmallVector<const Stmt *, 32> Work{Body};
  while (!Work.empty()) {
    const Stmt *Each = Work.pop_back_val();
    if (!Each)
      continue;
    if (const auto *Lambda = dyn_cast<LambdaExpr>(Each)) {
      // (The captures' initializations, then the body.)
      for (const auto &[Capture, Init] :
           llvm::zip(Lambda->captures(), Lambda->capture_inits()))
        if (!(Capture.capturesVariable() &&
              Capture.getCapturedVar() == Local &&
              Capture.getCaptureKind() == LCK_ByRef))
          Work.push_back(Init);
      Work.push_back(Lambda->getBody());
      continue;
    }
    if (const auto *Ref = dyn_cast<DeclRefExpr>(Each);
        Ref && Ref->getDecl() == Local) {
      const auto Parents = parentsOf(Context, *Ref);
      const auto *Read =
          Parents.empty() ? nullptr : Parents[0].get<ImplicitCastExpr>();
      if (!Read || Read->getCastKind() != CK_LValueToRValue)
        return false;
    }
    for (const Stmt *Child : childrenOnce(Each))
      Work.push_back(Child);
  }
  return true;
}

/// Of a local pointer \p Local of \p Body that is only read, captured, or
/// given a whole new value (its initializer and assignments): the annotated
/// member every value it is given that isn't null is the address of, and
/// whether each of them is of `this` (localDesignatesThis). Nothing when it
/// is changed otherwise (a step, its address taken), given what isn't such
/// an address, or the addresses of different members. (D2: a closure that
/// runs in place capturing it by reference reads one of those values.)
static std::optional<std::pair<const FieldDecl *, bool>>
localStoredMemberOf(const VarDecl *Local, const Stmt *Body,
                    ASTContext &Context) {
  if (!Local || !Body || !Local->getType()->isPointerType())
    return std::nullopt;
  const FieldDecl *Member = nullptr;
  bool bThis = true, bFailed = false;
  // A value given to it: null, or the address of an annotated member.
  auto Given = [&](const Expr *Value) {
    if (!Value)
      return;
    Value = Value->IgnoreParenImpCasts();
    if (Value->isNullPointerConstant(Context,
                                     Expr::NPC_ValueDependentIsNotNull))
      return;
    const auto *Address = dyn_cast<UnaryOperator>(Value);
    const auto *Named =
        Address && Address->getOpcode() == UO_AddrOf
            ? dyn_cast<MemberExpr>(Address->getSubExpr()->IgnoreParenImpCasts())
            : nullptr;
    const auto *Field =
        Named ? dyn_cast<FieldDecl>(Named->getMemberDecl()) : nullptr;
    if (!Field || !localEntriesPhases(Field) || (Member && Member != Field)) {
      bFailed = true;
      return;
    }
    Member = Field;
    bThis &= localDesignatesThis(Named->getBase());
  };
  Given(Local->getInit());
  llvm::SmallVector<const Stmt *, 32> Work{Body};
  while (!Work.empty() && !bFailed) {
    const Stmt *Each = Work.pop_back_val();
    if (!Each)
      continue;
    if (const auto *Lambda = dyn_cast<LambdaExpr>(Each)) {
      for (const auto &[Capture, Init] :
           llvm::zip(Lambda->captures(), Lambda->capture_inits()))
        if (!(Capture.capturesVariable() &&
              Capture.getCapturedVar() == Local))
          Work.push_back(Init);
      Work.push_back(Lambda->getBody());
      continue;
    }
    if (const auto *Assign = dyn_cast<BinaryOperator>(Each);
        Assign && Assign->getOpcode() == BO_Assign) {
      if (const auto *Ref =
              dyn_cast<DeclRefExpr>(Assign->getLHS()->IgnoreParenImpCasts());
          Ref && Ref->getDecl() == Local) {
        Given(Assign->getRHS());
        Work.push_back(Assign->getRHS());
        continue;
      }
    }
    if (const auto *Ref = dyn_cast<DeclRefExpr>(Each);
        Ref && Ref->getDecl() == Local) {
      const auto Parents = parentsOf(Context, *Ref);
      const auto *Read =
          Parents.empty() ? nullptr : Parents[0].get<ImplicitCastExpr>();
      if (!Read || Read->getCastKind() != CK_LValueToRValue)
        bFailed = true;
    }
    for (const Stmt *Child : childrenOnce(Each))
      Work.push_back(Child);
  }
  if (bFailed || !Member)
    return std::nullopt;
  return std::make_pair(Member, bThis);
}

/// Whether \p Local is a local reference, or a pointer that is never pointed
/// elsewhere (const, or by every use of it in the function it is made in),
/// made from `this` by members held by value or what an owner member owns:
/// it designates the own object.
static bool localMadeFromThis(const VarDecl *Local, ASTContext *Context) {
  if (!Local || !Local->hasLocalStorage() || !Local->getInit() ||
      !(Local->getType()->isReferenceType() ||
        Local->getType()->isPointerType()))
    return false;
  if (Local->getType()->isPointerType() &&
      !Local->getType().isConstQualified()) {
    const auto *Maker = Context ? dyn_cast_or_null<FunctionDecl>(
                                      Local->getParentFunctionOrMethod())
                                : nullptr;
    if (!Maker || !localNeverRepointed(Local, Maker->getBody(), *Context))
      return false;
  }
  return localDesignatesThis(Local->getInit());
}

/// The name \p E designates a collection by, through `&` and `*`, and
/// whether it is of the own object (`this`): an
/// annotated member (of the own object when named on `this` by members held
/// by value, else of any object), a variable declared DMibActorEntries, a
/// local reference or never repointed pointer made from an annotated member
/// (D2: what a closure that runs in place is given is its parameter's).
static std::optional<std::pair<const NamedDecl *, bool>>
localNameOf(const Expr *E, ASTContext &Context) {
  for (int Steps = 0; E && Steps < 16; ++Steps) {
    E = E->IgnoreParenImpCasts();
    if (const auto *Unary = dyn_cast<UnaryOperator>(E);
        Unary && (Unary->getOpcode() == UO_AddrOf ||
                  Unary->getOpcode() == UO_Deref)) {
      E = Unary->getSubExpr();
      continue;
    }
    break;
  }
  if (!E)
    return std::nullopt;
  auto OfMember = [&](const MemberExpr *Member)
      -> std::optional<std::pair<const NamedDecl *, bool>> {
    const auto *Field =
        Member ? dyn_cast<FieldDecl>(Member->getMemberDecl()) : nullptr;
    if (!Field || !localEntriesPhases(Field))
      return std::nullopt;
    const bool bOwn = !Field->getType()->isReferenceType() &&
                      !Field->getType()->isPointerType() &&
                      localDesignatesThis(Member->getBase());
    return std::pair<const NamedDecl *, bool>(
        Field, bOwn);
  };
  if (const auto *Member = dyn_cast<MemberExpr>(E))
    return OfMember(Member);
  const auto *Ref = dyn_cast<DeclRefExpr>(E);
  const auto *Variable = Ref ? dyn_cast<VarDecl>(Ref->getDecl()) : nullptr;
  if (!Variable)
    return std::nullopt;
  if (localEntriesPhases(Variable))
    return std::pair<const NamedDecl *, bool>(
        Variable, localMadeFromThis(Variable, &Context));
  if (!Variable->hasLocalStorage() || !Variable->getInit() ||
      !(Variable->getType()->isReferenceType() ||
        (Variable->getType()->isPointerType() &&
         (Variable->getType().isConstQualified() ||
          localMadeFromThis(Variable, &Context)))))
    return std::nullopt;
  const Expr *Init = Variable->getInit();
  for (int Steps = 0; Init && Steps < 8; ++Steps) {
    Init = Init->IgnoreParenImpCasts();
    if (const auto *Address = dyn_cast<UnaryOperator>(Init);
        Address && Address->getOpcode() == UO_AddrOf) {
      Init = Address->getSubExpr();
      continue;
    }
    break;
  }
  return OfMember(dyn_cast_or_null<MemberExpr>(Init));
}

/// Whether the call operator \p Operator of a closure that runs in place,
/// giving a reference or a pointer, gives \p Parameter back at every
/// return (through `&` and `*`): its result designates what the parameter
/// is given (D2).
static bool localClosureGivesBack(const CXXMethodDecl *Operator,
                                  const ParmVarDecl *Parameter,
                                  ASTContext &Context) {
  if (!Operator->getParent()->isLambda() || !Operator->getBody() ||
      Parameter->getDeclContext() != Operator ||
      !(Operator->getReturnType()->isReferenceType() ||
        Operator->getReturnType()->isPointerType()))
    return false;
  unsigned nReturns = 0;
  llvm::SmallVector<const Stmt *, 32> Work{Operator->getBody()};
  while (!Work.empty()) {
    const Stmt *Each = Work.pop_back_val();
    if (!Each || isa<LambdaExpr>(Each))
      continue;
    if (const auto *Return = dyn_cast<ReturnStmt>(Each)) {
      const Expr *Value = Return->getRetValue();
      for (int Steps = 0; Value && Steps < 16; ++Steps) {
        Value = Value->IgnoreParenImpCasts();
        const auto *Unary = dyn_cast<UnaryOperator>(Value);
        if (!Unary || (Unary->getOpcode() != UO_AddrOf &&
                       Unary->getOpcode() != UO_Deref))
          break;
        Value = Unary->getSubExpr();
      }
      const auto *Ref = dyn_cast_or_null<DeclRefExpr>(Value);
      if (!Ref || Ref->getDecl() != Parameter)
        return false;
      ++nReturns;
    }
    for (const Stmt *Child : childrenOnce(Each))
      Work.push_back(Child);
  }
  return nReturns && closureInPlace(Operator->getParent(), Context);
}

/// Of the call operator \p Operator of a closure that runs in place and
/// isn't declared, giving a reference or a pointer: the name its returns
/// designate (localNameOf), and whether every return designates one of the
/// own object (D2: its result is a value of the body that calls it).
static std::optional<std::pair<const NamedDecl *, bool>>
localClosureResultName(const CXXMethodDecl *Operator, ASTContext &Context) {
  if (!Operator || !Operator->getParent()->isLambda() ||
      localEntriesPhases(Operator) || !Operator->getBody() ||
      !(Operator->getReturnType()->isReferenceType() ||
        Operator->getReturnType()->isPointerType()))
    return std::nullopt;
  std::optional<std::pair<const NamedDecl *, bool>> Name;
  bool bAllThis = true;
  llvm::SmallVector<const Stmt *, 32> Returns{Operator->getBody()};
  while (!Returns.empty()) {
    const Stmt *Each = Returns.pop_back_val();
    if (!Each || isa<LambdaExpr>(Each))
      continue;
    if (const auto *Return = dyn_cast<ReturnStmt>(Each)) {
      const auto Given = Return->getRetValue()
                             ? localNameOf(Return->getRetValue(), Context)
                             : std::nullopt;
      bAllThis = bAllThis && Given && Given->second;
      if (Given && !Name)
        Name = Given;
    }
    for (const Stmt *Child : childrenOnce(Each))
      Returns.push_back(Child);
  }
  if (!Name || !closureInPlace(Operator->getParent(), Context))
    return std::nullopt;
  return std::pair<const NamedDecl *, bool>(Name->first, bAllThis);
}

/// Whether the local variable \p Variable is assigned a whole new value in
/// the function it is declared in (`It = ...`, by an operator of its class or
/// the language's).
static bool localAssignedWhole(const VarDecl *Variable) {
  // (The body the variable is declared in: a function's, or an Objective-C
  // block's.)
  const DeclContext *Parent = Variable->getParentFunctionOrMethod();
  const Stmt *Body = nullptr;
  if (const auto *Function = dyn_cast_or_null<FunctionDecl>(Parent))
    Body = Function->getBody();
  else if (const auto *Block = dyn_cast_or_null<BlockDecl>(Parent))
    Body = Block->getBody();
  if (!Body)
    return true;
  auto Names = [&](const Expr *E) {
    const auto *Ref = E ? dyn_cast<DeclRefExpr>(E->IgnoreParenImpCasts())
                        : nullptr;
    return Ref && Ref->getDecl() == Variable;
  };
  llvm::SmallVector<const Stmt *, 32> Work{Body};
  while (!Work.empty()) {
    const Stmt *Each = Work.pop_back_val();
    if (!Each)
      continue;
    if (const auto *Binary = dyn_cast<BinaryOperator>(Each);
        Binary && Binary->isAssignmentOp() && Names(Binary->getLHS()))
      return true;
    if (const auto *Operator = dyn_cast<CXXOperatorCallExpr>(Each);
        Operator && Operator->getOperator() == OO_Equal &&
        Operator->getNumArgs() >= 1 && Names(Operator->getArg(0)))
      return true;
    for (const Stmt *Child : childrenOnce(Each))
      Work.push_back(Child);
  }
  return false;
}

/// The name \p E designates a collection by when \p E is an iterator of it
/// (D2: what a closure that runs in place is given is its parameter's, for
/// an iterator of the collection as for the collection): a call on a name
/// (localNameOf) of a function that makes an iterator by the container's
/// declaration or the lists (\p Config; without it, any member function of
/// the name: the question whether a root needs judging), or a local
/// initialized so and never assigned a whole new value, through copies and
/// temporaries.
static std::optional<std::pair<const NamedDecl *, bool>>
localIteratorNameOf(const Expr *E, ASTContext &Context,
                    const CLocalEntriesConfig *Config, int Depth = 0) {
  if (!E || Depth > 4)
    return std::nullopt;
  for (int Steps = 0; E && Steps < 8; ++Steps) {
    E = E->IgnoreImplicit()->IgnoreParens();
    if (const auto *Construct = dyn_cast<CXXConstructExpr>(E);
        Construct && Construct->getNumArgs() == 1 &&
        Construct->getConstructor()->isCopyOrMoveConstructor()) {
      E = Construct->getArg(0);
      continue;
    }
    if (const auto *Temporary = dyn_cast<MaterializeTemporaryExpr>(E)) {
      E = Temporary->getSubExpr();
      continue;
    }
    if (const auto *Bound = dyn_cast<CXXBindTemporaryExpr>(E)) {
      E = Bound->getSubExpr();
      continue;
    }
    break;
  }
  if (const auto *Call = dyn_cast_or_null<CXXMemberCallExpr>(E)) {
    const CXXMethodDecl *Method = Call->getMethodDecl();
    const Expr *Object = Call->getImplicitObjectArgument();
    const auto Name = Object ? localNameOf(Object, Context) : std::nullopt;
    if (!Method || !Name)
      return std::nullopt;
    if (!Config)
      return Name;
    QualType Collection = Object->getType().getNonReferenceType();
    if (Collection->isPointerType())
      Collection = Collection->getPointeeType();
    CListUse Use;
    Use.Callee = Method;
    Use.Call = memberCallOf(Call, true);
    Use.Operand = EListOperand::Object;
    Use.Collection = Collection.getUnqualifiedType();
    if (localEffectOf(Use, *Config, Context, nullptr, nullptr).Effect ==
        EListEffect::MakesIterator)
      return Name;
    return std::nullopt;
  }
  if (const auto *Ref = dyn_cast_or_null<DeclRefExpr>(E))
    if (const auto *Variable = dyn_cast<VarDecl>(Ref->getDecl());
        Variable && Variable->hasLocalStorage() && !isa<ParmVarDecl>(Variable) &&
        !Variable->getType()->isReferenceType() && Variable->getInit() &&
        !localAssignedWhole(Variable))
      return localIteratorNameOf(Variable->getInit(), Context, Config,
                                 Depth + 1);
  return std::nullopt;
}

/// Of the call operator \p Operator of a closure that runs in place: for
/// each parameter that isn't declared DMibActorEntries, the name the calls
/// of its maker give it (localNameOf) and whether every call gives one of
/// the own object (D2: a parameter is a local alias of what it is given).
static void localClosureParameterNames(
    const CXXMethodDecl *Operator, ASTContext &Context,
    llvm::SmallVectorImpl<
        std::pair<const ParmVarDecl *, std::pair<const NamedDecl *, bool>>>
        &Names,
    const CLocalEntriesConfig *Config = nullptr,
    llvm::SmallPtrSetImpl<const ParmVarDecl *> *Iterators = nullptr) {
  const FunctionDecl *Maker = nullptr;
  const Stmt *MakerBody = nullptr;
  if (!Operator || !Operator->getParent()->isLambda() ||
      llvm::none_of(Operator->parameters(),
                    [](const ParmVarDecl *Parameter) {
                      return !localEntriesPhases(Parameter);
                    }) ||
      !closureInPlace(Operator->getParent(), Context) ||
      !localLambdaOf(Operator->getParent(), Maker, MakerBody, Context))
    return;
  llvm::SmallVector<std::pair<const Expr *, llvm::ArrayRef<const Expr *>>, 2>
      Calls;
  localClosureCalls(MakerBody, Operator->getParent(), Calls);
  for (const ParmVarDecl *Parameter : Operator->parameters()) {
    if (localEntriesPhases(Parameter))
      continue;
    const bool bView = Parameter->getType()->isReferenceType() ||
                       Parameter->getType()->isPointerType();
    const std::optional<unsigned> Index = localClosureArgumentIndex(Parameter);
    if (!Index)
      continue;
    std::optional<std::pair<const NamedDecl *, bool>> Name;
    bool bAllThis = true;
    bool bIterator = false;
    for (const auto &Each : Calls) {
      const Expr *Argument =
          *Index < Each.second.size() ? Each.second[*Index] : nullptr;
      auto Given = Argument && bView ? localNameOf(Argument, Context)
                                     : std::nullopt;
      // An iterator of the collection given: the parameter is that iterator.
      if (!Given && Argument)
        if ((Given = localIteratorNameOf(Argument, Context, Config)))
          bIterator = true;
      bAllThis = bAllThis && Given && Given->second;
      if (Given && !Name)
        Name = Given;
    }
    if (!Name)
      continue;
    Names.push_back({Parameter, {Name->first, bAllThis}});
    if (bIterator && Iterators)
      Iterators->insert(Parameter);
  }
}

/// The variable a closure's data member \p Field captures, or null.
static const ValueDecl *localCapturedVariable(const FieldDecl *Field) {
  const auto *Closure = dyn_cast_or_null<CXXRecordDecl>(Field->getParent());
  if (!Closure || !Closure->isLambda())
    return nullptr;
  llvm::DenseMap<const ValueDecl *, FieldDecl *> Captures;
  FieldDecl *ThisField = nullptr;
  Closure->getCaptureFields(Captures, ThisField);
  for (const auto &[Variable, Captured] : Captures)
    if (Captured == Field)
      return Variable;
  return nullptr;
}

/// With MALTERLIB_NAMES_UNJUDGED=trace: the local rule's trace, in the names
/// rule's format (the classification reads it).
static bool localTracing() {
  static const bool bTrace = [] {
    const char *Mode = getenv("MALTERLIB_NAMES_UNJUDGED");
    return Mode && llvm::StringRef(Mode) == "trace";
  }();
  return bTrace;
}

CVerification::ELocalRoot
CVerification::localPlaceRoot(const CPlace &Place, size_t Upto,
                              const ValueDecl *&Through) const {
  // What a pointer or a reference stored on the way designates can be any
  // object; of a pointer parameter's first step, what its caller gives.
  unsigned nDeref = 0;
  bool bFirst = false;
  for (size_t i = 0; i < Upto && i < Place.Path.size(); ++i) {
    // (Past a pointer member declared DMibOwnedPart, or an element of an
    // array of them: a part of the same object, D13.)
    if (Place.Path[i].Kind == EStep::Deref && i > 0 &&
        (localPartPointer(Place.Path[i - 1].Declaration) ||
         (Place.Path[i - 1].Kind == EStep::Element && i > 1 &&
          localPartPointer(Place.Path[i - 2].Declaration))))
      continue;
    if (Place.Path[i].Kind == EStep::Deref || Place.Path[i].Kind == EStep::Any) {
      ++nDeref;
      bFirst = i == 0;
    }
  }
  const Decl *Anchor = anchorKindOf(Place.Root) == EAnchorKind::Declaration
                           ? Place.anchorDecl()
                           : nullptr;
  if (nDeref) {
    // Through a closure's capture of a variable its maker made from `this`.
    if (nDeref == 1 && Place.Root == ERoot::This && Place.Path.size() >= 2 &&
        Place.Path[0].Kind == EStep::Field && Place.Path[1].Kind == EStep::Deref)
      if (const auto *Field =
              dyn_cast_or_null<FieldDecl>(Place.Path[0].Declaration))
        if (const ValueDecl *Captured = localCapturedVariable(Field))
          if (const auto Found = LocalCapturedRoots.find(Captured);
              Found != LocalCapturedRoots.end())
            return Found->second;
    const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(Anchor);
    if (nDeref == 1 && bFirst && Place.Root == ERoot::Local && Parameter &&
        Parameter->getType()->isPointerType()) {
      if (localInPlaceArgumentIsThis(Parameter, Context))
        return ELocalRoot::This;
      Through = Parameter;
      return ELocalRoot::Received;
    }
    return ELocalRoot::Other;
  }
  switch (Place.Root) {
  case ERoot::Local:
  case ERoot::Temporary:
  case ERoot::Heap:
  case ERoot::ReturnSlot:
    return ELocalRoot::Own;
  case ERoot::ParamReferent: {
    const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(Anchor);
    // A non-const rvalue reference parameter: its caller gives it to be moved
    // from.
    if (Parameter && Parameter->getType()->isRValueReferenceType() &&
        !Parameter->getType().getNonReferenceType().isConstQualified())
      return ELocalRoot::Own;
    // A parameter of a closure that runs in place, given `this` (D2).
    if (localInPlaceArgumentIsThis(Parameter, Context))
      return ELocalRoot::This;
    Through = Parameter;
    return ELocalRoot::Received;
  }
  case ERoot::This:
  case ERoot::MakerObject:
    return ELocalRoot::This;
  // What a closure refers to by a capture: of a variable its maker made
  // from `this` (a reference to a member held by value, a pointer to it),
  // the maker's object (D4, D10); any other, any object (D5).
  case ERoot::Captured:
    if (const auto Found = LocalCapturedRoots.find(Anchor);
        Found != LocalCapturedRoots.end())
      return Found->second;
    return ELocalRoot::Other;
  case ERoot::Global:
  case ERoot::ThreadLocal:
  case ERoot::StaticLiteral:
  case ERoot::Exception:
  case ERoot::Synthetic:
    return ELocalRoot::Other;
  }
  return ELocalRoot::Other;
}

bool CVerification::localDesignation(
    const COperand &Operand,
    llvm::SmallVectorImpl<std::pair<unsigned, const void *>> &Out,
    llvm::SmallVectorImpl<unsigned> &Slots, unsigned Depth) const {
  if (Depth > 16)
    return false;
  switch (Operand.Kind) {
  case EOperand::Place:
  case EOperand::Address:
  case EOperand::Object: {
    // A place by its root and its steps, as the instructions that step from
    // a place write them (so both forms of one object are equal); what a
    // pointer stored on the way designates depends on that pointer (the
    // prefix before the step: its variable).
    llvm::SmallVector<unsigned, 8> Chain;
    for (int At = static_cast<int>(Operand.Id); At >= 0;
         At = Solver.parentOf(static_cast<unsigned>(At)))
      Chain.push_back(static_cast<unsigned>(At));
    // (Chain: the place, its prefixes, the root place last.)
    Out.push_back({0, reinterpret_cast<const void *>(
                          static_cast<uintptr_t>(Chain.back()))});
    for (size_t i = Chain.size() - 1; i-- > 0;) {
      const CStep &Step = Solver.place(Chain[i]).Path.back();
      switch (Step.Kind) {
      case EStep::Field:
        Out.push_back({1, Step.Declaration});
        break;
      case EStep::Base:
        Out.push_back({3, Step.Declaration});
        break;
      // (An element that can't be told: no designation.)
      case EStep::Element:
        if (Step.Index < 0)
          return false;
        Out.push_back({5 + static_cast<unsigned>(Step.Index), nullptr});
        break;
      case EStep::Deref:
        Slots.push_back(Chain[i + 1]);
        Out.clear();
        Out.push_back({2, reinterpret_cast<const void *>(
                              static_cast<uintptr_t>(Chain[i + 1]))});
        break;
      case EStep::Any:
        return false;
      }
    }
    return true;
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
  const auto It = Definitions.find(Operand.Id);
  if (It == Definitions.end() || It->second.size() != 1)
    return false;
  const CInstruction &Made =
      IR.Blocks[It->second[0].first].Instructions[It->second[0].second];
  switch (Made.Op) {
  case EOp::Field:
    if (!localDesignation(Made.Target, Out, Slots, Depth + 1))
      return false;
    Out.push_back({1, Made.Declaration});
    return true;
  case EOp::Base:
    if (!localDesignation(Made.Target, Out, Slots, Depth + 1))
      return false;
    Out.push_back({3, Made.Declaration});
    return true;
  // (An element that can't be told: no designation.)
  case EOp::Element:
    if (Made.Index < 0 || !localDesignation(Made.Target, Out, Slots, Depth + 1))
      return false;
    Out.push_back({5 + static_cast<unsigned>(Made.Index), nullptr});
    return true;
  case EOp::Addr:
    return localDesignation(Made.Target, Out, Slots, Depth + 1);
  // The address a variable holding a reference or a pointer gives: what it
  // designates, while it doesn't change.
  case EOp::Load:
    if (Made.Target.Kind == EOperand::Place &&
        (Solver.place(Made.Target.Id).Root == ERoot::Local ||
         Solver.place(Made.Target.Id).Root == ERoot::Temporary) &&
        Solver.place(Made.Target.Id).Path.empty())
      if (const auto *Variable = dyn_cast_or_null<ValueDecl>(
              Solver.place(Made.Target.Id).anchorDecl());
          Variable && (Variable->getType()->isReferenceType() ||
                       Variable->getType()->isPointerType())) {
        Slots.push_back(Made.Target.Id);
        Out.push_back({2, reinterpret_cast<const void *>(
                              static_cast<uintptr_t>(Made.Target.Id))});
        return true;
      }
    // A capture of a closure that is a pointer or a reference (the closure's
    // captured `this`, a captured pointer): a variable of the closure's
    // object holding what it designates, as a local is.
    if (Made.Target.Kind == EOperand::Place &&
        Solver.place(Made.Target.Id).Root == ERoot::This &&
        Solver.place(Made.Target.Id).Path.size() == 1 &&
        Solver.place(Made.Target.Id).Path[0].Kind == EStep::Field)
      if (const auto *Capture = dyn_cast_or_null<FieldDecl>(
              Solver.place(Made.Target.Id).Path[0].Declaration);
          Capture && Capture->getParent()->isLambda() &&
          (Capture->getType()->isReferenceType() ||
           Capture->getType()->isPointerType())) {
        Slots.push_back(Made.Target.Id);
        Out.push_back({2, reinterpret_cast<const void *>(
                              static_cast<uintptr_t>(Made.Target.Id))});
        return true;
      }
    return false;
  case EOp::Deref: {
    // The pointer loaded from a variable: designated by that variable. (A
    // pointer stepped by a known number first: that element of it.)
    const CInstruction *Pointer = definition(Made.Target);
    const CInstruction *Stepped = nullptr;
    if (Pointer && Pointer->Op == EOp::PtrAdd) {
      if (!Pointer->bOffsetKnown || Pointer->Operands.empty())
        return false;
      Stepped = Pointer;
      Pointer = definition(Pointer->Operands[0]);
    }
    const auto Step = [&] {
      if (Stepped)
        Out.push_back({9, reinterpret_cast<const void *>(
                              static_cast<intptr_t>(Stepped->Offset))});
      return true;
    };
    if (Pointer && Pointer->Op == EOp::Load &&
        Pointer->Target.Kind == EOperand::Place) {
      Slots.push_back(Pointer->Target.Id);
      Out.push_back({2, reinterpret_cast<const void *>(
                            static_cast<uintptr_t>(Pointer->Target.Id))});
      return Step();
    }
    if (Pointer && Pointer->Op == EOp::Addr)
      return localDesignation(Pointer->Target, Out, Slots, Depth + 1) && Step();
    // A pointer member of an object a register designates, loaded (of a
    // closure's captured `this`: `this->mp_pOther->mp_M`): what it points
    // to, named by the object's designation, the member and the pointee
    // step; the slots of the object's designation (the captured pointer)
    // are what a store through a register or a call that may change `this`
    // breaks.
    if (Pointer && Pointer->Op == EOp::Load &&
        Pointer->Target.Kind == EOperand::Register) {
      const CInstruction *Member = definition(Pointer->Target);
      if (Member && Member->Op == EOp::Field &&
          isa_and_nonnull<FieldDecl>(Member->Declaration) &&
          localDesignation(Member->Target, Out, Slots, Depth + 1)) {
        Out.push_back({1, Member->Declaration});
        Out.push_back({10, nullptr});
        return Step();
      }
      return false;
    }
    // A pointer an owner's access gives: what the owner owns.
    if (Pointer && Pointer->Op == EOp::Call && !Stepped)
      return localDesignation(Made.Target, Out, Slots, Depth + 1);
    return false;
  }
  case EOp::Pointer:
    switch (static_cast<EPointer>(Made.Kind)) {
    case EPointer::Base:
    case EPointer::Derived:
    case EPointer::Const:
    case EPointer::Unconst:
      return !Made.Operands.empty() &&
             localDesignation(Made.Operands[0], Out, Slots, Depth + 1);
    case EPointer::Bits:
    case EPointer::FromInt:
    case EPointer::ToInt:
    case EPointer::Dynamic:
    case EPointer::OrNull:
      return false;
    }
    return false;
  case EOp::Call:
    if (const COperand *Moved =
            localMovedArgument({EOperand::Register, Operand.Id}))
      return localDesignation(*Moved, Out, Slots, Depth + 1);
    // What an owner held in a variable or a member owns, by an access of it
    // (`->`, `*`, `f_Get()`): designated by that owner while it doesn't
    // change, as a pointer stored there.
    if (const auto *Callee = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
        Callee && !ownerAccessOf(Callee).isNull() && !Made.Operands.empty()) {
      COperand Owner = Made.Operands[0];
      if (Owner.Kind == EOperand::Register)
        if (const CInstruction *Address = definition(Owner);
            Address && Address->Op == EOp::Addr)
          Owner = Address->Target;
      if (Owner.Kind == EOperand::Place || Owner.Kind == EOperand::Address ||
          Owner.Kind == EOperand::Object) {
        Slots.push_back(Owner.Id);
        Out.push_back({2, reinterpret_cast<const void *>(
                              static_cast<uintptr_t>(Owner.Id))});
        return true;
      }
      // An owner member of an object a register designates (of a closure's
      // captured `this`: `this->mp_pH`): what it owns, named by the object's
      // designation, the member and the pointee step; the slots of the
      // object's designation (the captured pointer) are what a store through
      // a register or a call that may change `this` breaks, the owner's own
      // replacement among them (a non-const call on it).
      if (Owner.Kind == EOperand::Register) {
        const CInstruction *Member = definition(Owner);
        if (Member && Member->Op == EOp::Field &&
            isa_and_nonnull<FieldDecl>(Member->Declaration) &&
            localDesignation(Member->Target, Out, Slots, Depth + 1)) {
          Out.push_back({1, Member->Declaration});
          Out.push_back({10, nullptr});
          return true;
        }
        return false;
      }
    }
    // An element of a designated container by a constant subscript
    // (`operator []` given numbers the code writes).
    if (const auto *Subscript = dyn_cast_or_null<CXXMethodDecl>(Made.Declaration);
        Subscript && Subscript->getOverloadedOperator() == OO_Subscript &&
        Made.Operands.size() == 2 && Made.OperandSources.size() == 2)
      if (const auto *Index = dyn_cast_or_null<Expr>(Made.OperandSources[1]))
        if (const std::optional<llvm::APSInt> Value =
                Index->getIntegerConstantExpr(Context);
            Value && Value->isSignedIntN(32) &&
            localDesignation(Made.Operands[0], Out, Slots, Depth + 1)) {
          // (The container: what changes it between moves its elements.)
          COperand Container = Made.Operands[0];
          if (Container.Kind == EOperand::Register)
            if (const CInstruction *Address = definition(Container);
                Address && Address->Op == EOp::Addr)
              Container = Address->Target;
          if (Container.Kind != EOperand::Place &&
              Container.Kind != EOperand::Address &&
              Container.Kind != EOperand::Object)
            return false;
          Slots.push_back(Container.Id);
          Out.push_back({10, reinterpret_cast<const void *>(
                                 static_cast<intptr_t>(Value->getExtValue()))});
          return true;
        }
    return false;
  case EOp::Store:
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
    return false;
  }
  return false;
}

unsigned CVerification::localThisRoot() const {
  auto RootOf = [&](const COperand &Operand) -> unsigned {
    if (Operand.Kind != EOperand::Place && Operand.Kind != EOperand::Address &&
        Operand.Kind != EOperand::Object)
      return ~0u;
    unsigned Id = Operand.Id;
    for (int Up = Solver.parentOf(Id); Up >= 0; Up = Solver.parentOf(Id))
      Id = static_cast<unsigned>(Up);
    return Solver.place(Id).Root == ERoot::This &&
                   Solver.place(Id).Path.empty()
               ? Id
               : ~0u;
  };
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Each : Block.Instructions) {
      if (const unsigned Id = RootOf(Each.Target); Id != ~0u)
        return Id;
      for (const COperand &Operand : Each.Operands)
        if (const unsigned Id = RootOf(Operand); Id != ~0u)
          return Id;
    }
  return ~0u;
}

bool CVerification::localTakenFrom(
    const CLocalView &View, unsigned ThisRoot,
    llvm::SmallVectorImpl<std::pair<unsigned, const void *>> &Out,
    llvm::SmallVectorImpl<unsigned> &Slots) const {
  // What the operand it was taken from designates, or a member of that
  // object.
  const COperand *TakenFrom = nullptr;
  if (View.FromBlock < IR.Blocks.size() &&
      View.FromIndex < IR.Blocks[View.FromBlock].Instructions.size()) {
    const CInstruction &Taken =
        IR.Blocks[View.FromBlock].Instructions[View.FromIndex];
    TakenFrom = View.FromPosition == TargetOperand ? &Taken.Target
                : View.FromPosition < Taken.Operands.size()
                    ? &Taken.Operands[View.FromPosition]
                    : nullptr;
  }
  switch (View.From) {
  case ELocalFrom::None:
    return false;
  case ELocalFrom::Collection:
    return TakenFrom && localDesignation(*TakenFrom, Out, Slots);
  case ELocalFrom::Object:
  case ELocalFrom::Sibling:
    if (!TakenFrom || !View.FromMember ||
        !localDesignation(*TakenFrom, Out, Slots))
      return false;
    // (A member of the object: the object.)
    if (View.From == ELocalFrom::Sibling) {
      if (Out.empty() || Out.back().first != 1)
        return false;
      Out.pop_back();
    }
    Out.push_back({1, View.FromMember});
    return true;
  case ELocalFrom::This:
    if (!View.FromMember || ThisRoot == ~0u)
      return false;
    Out.push_back(
        {0, reinterpret_cast<const void *>(static_cast<uintptr_t>(ThisRoot))});
    Out.push_back({1, View.FromMember});
    return true;
  }
  return false;
}

const FieldDecl *
CVerification::localReceivingMember(const COperand &Receiving) const {
  llvm::SmallVector<std::pair<unsigned, const void *>, 8> To;
  llvm::SmallVector<unsigned, 4> Slots;
  if (!localDesignation(Receiving, To, Slots))
    return nullptr;
  while (To.size() > 1 && To.back().first == 3)
    To.pop_back();
  return To.size() > 1 && To.back().first == 1
             ? dyn_cast_or_null<FieldDecl>(
                   static_cast<const Decl *>(To.back().second))
             : nullptr;
}

bool CVerification::localLinkedWithin(const CLocalView &View,
                                      const COperand &Receiving, unsigned Block,
                                      unsigned Index,
                                      bool bLeavesOnLinking) const {
  llvm::SmallVector<std::pair<unsigned, const void *>, 8> To, From;
  llvm::SmallVector<unsigned, 4> Slots;
  if (!localDesignation(Receiving, To, Slots) || To.empty())
    return false;
  // What the entry's collection is (of the function's own `this`: the root
  // the receiving place starts at).
  const unsigned ThisRoot =
      To.front().first == 0 &&
              Solver
                      .place(static_cast<unsigned>(
                          reinterpret_cast<uintptr_t>(To.front().second)))
                      .Root == ERoot::This
          ? static_cast<unsigned>(reinterpret_cast<uintptr_t>(To.front().second))
          : ~0u;
  if (!localTakenFrom(View, ThisRoot, From, Slots))
    return false;
  // (Past the bases of a collection: the same object.)
  for (auto *Each : {&To, &From})
    while (Each->size() > 1 && Each->back().first == 3)
      Each->pop_back();
  // The same collection object, or a member of the same object declared
  // DMibActorEntriesOf that collection.
  bool bWithin = To == From;
  if (!bWithin && To.size() == From.size() && To.back().first == 1 &&
      From.back().first == 1 &&
      std::equal(To.begin(), To.end() - 1, From.begin())) {
    const auto *Holding =
        dyn_cast_or_null<FieldDecl>(static_cast<const Decl *>(To.back().second));
    const auto *Collection = dyn_cast_or_null<FieldDecl>(
        static_cast<const Decl *>(From.back().second));
    // (An entry that the linking takes out of its collection (an intrusive
    // collection's, or a transfer between collections of one node-owning
    // kind) is out of it whatever the receiving member is declared: only
    // an entry of another kind of collection stays in it.)
    bWithin = Holding && Collection &&
              entriesOfDeclaration(Holding) == Collection && !bLeavesOnLinking;
  }
  if (!bWithin)
    return false;
  // (Reached through variables: the same object while they don't change.)
  if (Slots.empty())
    return true;
  return View.FromBlock < IR.Blocks.size() &&
         localUnchangedBetween(View.FromBlock, View.FromIndex, Block, Index,
                               Slots);
}

int CVerification::localKeyVariable(const COperand &Key,
                                    const NamedDecl *&Declared,
                                    unsigned Depth, bool *bCapture) const {
  if (Depth > 8)
    return -1;
  switch (Key.Kind) {
  case EOperand::Place:
  case EOperand::Address:
  case EOperand::Object: {
    const CPlace &Place = Solver.place(Key.Id);
    if (!Place.Path.empty() && Place.Path.back().Kind == EStep::Field) {
      const auto *Field =
          dyn_cast_or_null<FieldDecl>(Place.Path.back().Declaration);
      Declared = Field;
      if (const ValueDecl *Captured = Field ? localCapturedVariable(Field)
                                            : nullptr) {
        Declared = Captured;
        if (bCapture)
          *bCapture = true;
        return -1;
      }
      // A member of the function's own local struct (by value, through
      // members only): followed as a variable of its own.
      const Decl *Anchor = anchorKindOf(Place.Root) == EAnchorKind::Declaration
                               ? Place.anchorDecl()
                               : nullptr;
      if (Place.Root == ERoot::Local && isa_and_nonnull<VarDecl>(Anchor) &&
          !isa<ParmVarDecl>(Anchor) &&
          llvm::all_of(Place.Path, [](const auto &Step) {
            return Step.Kind == EStep::Field;
          }))
        return static_cast<int>(Key.Id);
      return -1;
    }
    if (!Place.Path.empty())
      return -1;
    if (anchorKindOf(Place.Root) == EAnchorKind::Declaration)
      Declared = dyn_cast_or_null<NamedDecl>(Place.anchorDecl());
    // A temporary made from the key: what it is made from.
    if (Place.Root == ERoot::Temporary) {
      const auto &Made = Writes.lookup(Key.Id);
      if (Made.size() == 1 && Made[0]->Op == EOp::Store &&
          !Made[0]->Operands.empty())
        return localKeyVariable(Made[0]->Operands[0], Declared, Depth + 1,
                                bCapture);
      return -1;
    }
    return Place.Root == ERoot::Local ? static_cast<int>(Key.Id) : -1;
  }
  case EOperand::Register: {
    const CInstruction *Made = definition(Key);
    if (!Made)
      return -1;
    if (Made->Op == EOp::Load || Made->Op == EOp::Deref ||
        Made->Op == EOp::Addr)
      return localKeyVariable(Made->Target, Declared, Depth + 1, bCapture);
    if (Made->Op == EOp::Move && Made->Operands.size() == 1)
      return localKeyVariable(Made->Operands[0], Declared, Depth + 1,
                              bCapture);
    if (Made->Op == EOp::Call)
      if (const COperand *Moved = localMovedArgument(Key))
        return localKeyVariable(*Moved, Declared, Depth + 1, bCapture);
    return -1;
  }
  case EOperand::None:
  case EOperand::Null:
  case EOperand::Function:
  case EOperand::Number:
  case EOperand::Unknown:
    return -1;
  }
  return -1;
}

const char *CVerification::localOwnedKey(unsigned Block, unsigned Index,
                                         const CLocalView &View,
                                         bool &bCaptured) const {
  const CInstruction &Removal0 = IR.Blocks[Block].Instructions[Index];
  // (The trace: which test of the proof fails.)
  const auto Fail = [&](int Test) -> const char * {
    if (localTracing() && Removal0.Source)
      llvm::outs() << "names-trace "
                   << Context.getSourceManager()
                          .getExpansionLoc(Removal0.Source->getBeginLoc())
                          .printToString(Context.getSourceManager())
                   << " N5 not proven, test " << Test << "\n";
    return nullptr;
  };
  bCaptured = false;
  const CInstruction &Removal = IR.Blocks[Block].Instructions[Index];
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Removal.Declaration);
  if (Removal.Op != EOp::Call || !Method || Removal.Operands.size() < 2)
    return Fail(1);
  // The key: the removal's first argument; its declaration may say it is
  // the collection's owned key.
  const NamedDecl *Declared = nullptr;
  bool bCapture = false;
  const int Key = localKeyVariable(Removal.Operands[1], Declared, 0, &bCapture);
  if (const AnnotateAttr *Owned =
          localAnnotation(Declared, "malterlib-actor-entry-key");
      Owned && Owned->args_size() > 0)
    if (const auto *Text = dyn_cast<StringLiteral>(
            (*Owned->args_begin())->IgnoreImplicit());
        Text && Text->getString() == View.Declared->getName())
      return "owned-key-declared";
  // A key that crosses into a closure that can run later (a capture) must
  // be declared so.
  if (bCapture) {
    // In a closure that runs within its maker (D2), by the key the maker
    // made fresh and added the entry by (the module's own-entry-key test on
    // the maker's body).
    const auto *Call = dyn_cast_or_null<CXXMethodDecl>(IR.Owner);
    const CLocalEntriesConfig Owned =
        LocalConfig ? *LocalConfig : CLocalEntriesConfig();
    const auto *Removed = dyn_cast_or_null<CallExpr>(Removal.Source);
    const auto *Member = dyn_cast<FieldDecl>(View.Declared);
    if (Call && Call->getParent()->isLambda() && Owned.Lists && Removed &&
        Member && Removed->getNumArgs() > 0 &&
        closureInPlace(Call->getParent(), Context))
      if (const FunctionDecl *Maker =
              enclosingPhaseFunction(Removal.Source, Context);
          Maker &&
          isOwnEntryKey(Removed->getArg(isa<CXXOperatorCallExpr>(Removed) ? 1 : 0),
                        Member, Maker, Owned.Lists->FreshKeyFunctions,
                        Context, View.Object))
        return "owned-key-in-place";
    bCaptured = true;
    return Fail(2);
  }
  if (Key < 0 || isa_and_nonnull<ParmVarDecl>(Declared))
    return Fail(3);
  const CLocalEntriesConfig Config =
      LocalConfig ? *LocalConfig : CLocalEntriesConfig();
  if (!Config.Lists)
    return Fail(4);
  // The collection removed from, by its designation.
  llvm::SmallVector<std::pair<unsigned, const void *>, 4> Collection;
  llvm::SmallVector<unsigned, 2> Slots;
  if (!localDesignation(Removal.Operands[0], Collection, Slots))
    return Fail(5);
  // (Past the bases of a collection: the same object. A collection whose
  // class derives from the listed container is called through its base.)
  const auto StripBases =
      [](llvm::SmallVectorImpl<std::pair<unsigned, const void *>>
             &Designation) {
        while (Designation.size() > 1 && Designation.back().first == 3)
          Designation.pop_back();
      };
  StripBases(Collection);
  // (An unchanged copy of the key is the key: back to the variable the copies
  // are made from.)
  auto FreshRoot = [&](int Variable, llvm::SmallVectorImpl<unsigned> &Chain) {
    for (int Steps = 0; Variable >= 0 && Steps < 8; ++Steps) {
      Chain.push_back(static_cast<unsigned>(Variable));
      const auto &Made = Writes.lookup(static_cast<unsigned>(Variable));
      if (Made.size() != 1)
        return Variable;
      const CInstruction &Write = *Made[0];
      const COperand *From = nullptr;
      if (Write.Op == EOp::Store && !Write.Operands.empty())
        From = &Write.Operands[0];
      else if (const auto *Copy =
                   dyn_cast_or_null<CXXConstructorDecl>(Write.Declaration);
               Write.Op == EOp::Construct && Copy &&
               Copy->isCopyOrMoveConstructor() && !Write.Operands.empty())
        From = &Write.Operands[0];
      const NamedDecl *Unused = nullptr;
      const int Next = From ? localKeyVariable(*From, Unused) : -1;
      if (Next < 0 || Next == Variable)
        return Variable;
      Variable = Next;
    }
    return Variable;
  };
  llvm::SmallVector<unsigned, 2> KeyChain;
  const int Fresh0 = FreshRoot(Key, KeyChain);
  // Every write of the key: the result of a fresh key's function given the
  // same collection.
  llvm::SmallVector<const CInstruction *, 4> KeyWrites(
      Writes.lookup(static_cast<unsigned>(Fresh0)));
  // (Also an assignment operator called on it: a write of what it is given.)
  if (const auto Found = Uses.find(static_cast<unsigned>(Fresh0));
      Found != Uses.end())
    for (const CUse &Use : Found->second) {
      const CInstruction &Each = IR.Blocks[Use.Block].Instructions[Use.Index];
      const auto *Assign = dyn_cast_or_null<CXXMethodDecl>(Each.Declaration);
      if (Each.Op == EOp::Call && Use.Operand == 0 && Assign &&
          (Assign->isCopyAssignmentOperator() ||
           Assign->isMoveAssignmentOperator()))
        KeyWrites.push_back(&Each);
    }
  if (KeyWrites.empty())
    return Fail(6);
  for (const CInstruction *Write : KeyWrites) {
    const CInstruction *Fresh = Write;
    if (Write->Op == EOp::Store && !Write->Operands.empty())
      Fresh = Write->Operands[0].Kind == EOperand::Register
                  ? definition(Write->Operands[0])
                  : nullptr;
    // (Assigned: from what it is given, a temporary the fresh call made.)
    if (Write->Op == EOp::Call && isa_and_nonnull<CXXMethodDecl>(Write->Declaration) &&
        cast<CXXMethodDecl>(Write->Declaration)->isOverloadedOperator() &&
        Write->Operands.size() > 1) {
      Fresh = nullptr;
      const COperand &Given = Write->Operands[1];
      if (Given.Kind == EOperand::Register)
        Fresh = definition(Given);
      else if (Given.Kind == EOperand::Place || Given.Kind == EOperand::Address ||
               Given.Kind == EOperand::Object)
        if (const auto &Made = Writes.lookup(Given.Id);
            Made.size() == 1 && Solver.place(Given.Id).Root == ERoot::Temporary)
          Fresh = Made[0];
    }
    const auto *Call = Fresh ? dyn_cast_or_null<CallExpr>(Fresh->Source) : nullptr;
    if (!Fresh || Fresh->Op != EOp::Call || !Call ||
        !matchesNamePattern(calleeName(Call), Config.Lists->FreshKeyFunctions) ||
        Fresh->Operands.empty())
      return Fail(7);
    llvm::SmallVector<std::pair<unsigned, const void *>, 4> Of;
    llvm::SmallVector<unsigned, 2> OfSlots;
    if (!localDesignation(Fresh->Operands[0], Of, OfSlots))
      return Fail(8);
    StripBases(Of);
    if (Of != Collection)
      return Fail(8);
  }
  // An addition to the same collection by that key, before the removal on
  // every way to it, with nothing between that may change the key or what
  // the collection is reached through.
  for (unsigned B = 0; B < IR.Blocks.size(); ++B)
    for (unsigned I = 0; I < IR.Blocks[B].Instructions.size(); ++I) {
      const CInstruction &Add = IR.Blocks[B].Instructions[I];
      const auto *Adder = dyn_cast_or_null<CXXMethodDecl>(Add.Declaration);
      if (Add.Op != EOp::Call || !Adder || Add.Operands.size() < 2 ||
          (B == Block && I == Index))
        continue;
      llvm::SmallVector<std::pair<unsigned, const void *>, 4> Of;
      llvm::SmallVector<unsigned, 2> OfSlots;
      if (!localDesignation(Add.Operands[0], Of, OfSlots))
        continue;
      StripBases(Of);
      if (Of != Collection)
        continue;
      CListUse Use;
      Use.Callee = Adder;
      Use.Call = memberCallOf(Add.Source, true);
      Use.Collection = Context.getCanonicalTagType(Adder->getParent());
      // (Adding: by its declaration, DMibAddsEntry; for a function that
      // isn't declared, by the lists' effect: an addition, or one of the
      // lists' lookup operators, `operator []` and `operator ()`, which insert
      // what they don't find; or one of the lists' EntryAddingMethods, which
      // name the key it adds by. What only gives an entry or a key, a lookup
      // (`f_FindEqual`), an element access, adds nothing.)
      const EListEffect Effect =
          localEffectOf(Use, Config, Context, nullptr, nullptr).Effect;
      const Expr *Inserted = Use.Call ? insertedKeyOf(Use.Call, true) : nullptr;
      const std::optional<CLocalDeclared> Declared =
          localDeclaredEntries(Adder);
      const bool bAdds =
          Declared ? Declared->Kind == "adds"
                   : Effect == EListEffect::Adds ||
                         (Effect == EListEffect::Lookup &&
                          isLookupOperator(Adder->getOverloadedOperator()));
      if (!bAdds && !Inserted)
        continue;
      int AddKey = -1;
      const NamedDecl *Unused = nullptr;
      for (unsigned k = 1; k < Add.Operands.size(); ++k)
        if (!Inserted ||
            (k < Add.OperandSources.size() && Add.OperandSources[k] &&
             isa<Expr>(Add.OperandSources[k]) &&
             cast<Expr>(Add.OperandSources[k])->IgnoreParenImpCasts() ==
                 Inserted->IgnoreParenImpCasts())) {
          AddKey = localKeyVariable(Add.Operands[k], Unused);
          break;
        }
      llvm::SmallVector<unsigned, 2> AddChain;
      if (AddKey < 0 || FreshRoot(AddKey, AddChain) != Fresh0)
        continue;
      llvm::SmallVector<unsigned, 4> Places(Slots.begin(), Slots.end());
      Places.append(KeyChain.begin(), KeyChain.end());
      Places.append(AddChain.begin(), AddChain.end());
      if (!localUnchangedBetween(B, I, Block, Index, Places))
        continue;
      // And from each fresh write of the key to the addition: the key it
      // adds by is the one made fresh for that collection (the copies' own
      // makings and the fresh writes aren't changes).
      llvm::SmallVector<const CInstruction *, 8> Makings(KeyWrites.begin(),
                                                         KeyWrites.end());
      for (const unsigned Variable : Places)
        for (const CInstruction *Each : Writes.lookup(Variable))
          if (llvm::is_contained(KeyChain, Variable) ||
              llvm::is_contained(AddChain, Variable))
            Makings.push_back(Each);
      // (The collection's own functions called on it, another addition by
      // the key among them, act on the collection only.)
      for (const CBlock &Each : IR.Blocks)
        for (const CInstruction &Call : Each.Instructions) {
          const auto *Own = dyn_cast_or_null<CXXMethodDecl>(Call.Declaration);
          llvm::SmallVector<std::pair<unsigned, const void *>, 4> On;
          llvm::SmallVector<unsigned, 2> OnSlots;
          if (Call.Op == EOp::Call && Own &&
              Own->isImplicitObjectMemberFunction() && !Call.Operands.empty() &&
              Own->getParent()->getCanonicalDecl() ==
                  Adder->getParent()->getCanonicalDecl() &&
              localDesignation(Call.Operands[0], On, OnSlots) &&
              (StripBases(On), On == Collection))
            Makings.push_back(&Call);
        }
      const bool bFreshKept = llvm::all_of(KeyWrites, [&](const CInstruction *Write) {
        for (unsigned WB = 0; WB < IR.Blocks.size(); ++WB)
          for (unsigned WI = 0; WI < IR.Blocks[WB].Instructions.size(); ++WI)
            if (&IR.Blocks[WB].Instructions[WI] == Write)
              return localUnchangedBetween(WB, WI, B, I, Places, Makings,
                                           /*bFirstOnEveryWay=*/false);
        return false;
      });
      if (bFreshKept)
        return "owned-key";
    }
  return Fail(9);
}

bool CVerification::localUnchangedBetween(
    unsigned FromBlock, unsigned FromIndex, unsigned ToBlock,
    unsigned ToIndex, llvm::ArrayRef<unsigned> Places,
    llvm::ArrayRef<const CInstruction *> Allowed, bool bFirstOnEveryWay) const {
  // On every way to the removal, the addition first: the removal's block
  // isn't reached from the entry without it. (\p bFirstOnEveryWay false:
  // only what lies between on the ways from one to the other.)
  if (FromBlock == ToBlock) {
    if (FromIndex >= ToIndex)
      return false;
  } else if (bFirstOnEveryWay) {
    llvm::SmallVector<unsigned, 16> Work{0};
    llvm::DenseSet<unsigned> Seen{0};
    while (!Work.empty()) {
      const unsigned Each = Work.pop_back_val();
      if (Each == ToBlock)
        return false;
      if (Each == FromBlock)
        continue;
      for (const CEdge &Edge : IR.Blocks[Each].Successors)
        if (Seen.insert(Edge.Block).second)
          Work.push_back(Edge.Block);
    }
  }
  // What is between: the blocks reached from the addition's that reach the
  // removal's (with the rest of the addition's block and the start of the
  // removal's), on the ways that don't come back to the addition's block:
  // the addition runs on every way to the removal (above), so what counts is
  // the last time it ran, the way from it to the removal, and a loop that
  // makes the key and adds by it again each time round is that way again,
  // not a longer one. (FB3.)
  auto Reach = [&](unsigned From, bool bForward) {
    llvm::DenseSet<unsigned> Seen;
    llvm::SmallVector<unsigned, 16> Work{From};
    while (!Work.empty()) {
      const unsigned Each = Work.pop_back_val();
      if (bForward) {
        for (const CEdge &Edge : IR.Blocks[Each].Successors)
          if (Seen.insert(Edge.Block).second && Edge.Block != FromBlock)
            Work.push_back(Edge.Block);
      } else
        for (unsigned Other = 0; Other < IR.Blocks.size(); ++Other)
          for (const CEdge &Edge : IR.Blocks[Other].Successors)
            if (Edge.Block == Each && Seen.insert(Other).second &&
                Other != FromBlock)
              Work.push_back(Other);
    }
    return Seen;
  };
  const llvm::DenseSet<unsigned> After = Reach(FromBlock, true);
  const llvm::DenseSet<unsigned> Before = Reach(ToBlock, false);
  // (A way round from the removal to itself that doesn't run the addition
  // again: the next turn removes by the key a second time, L13.)
  if (FromBlock != ToBlock && Before.contains(ToBlock))
    return false;
  // Whether a place is \p Place or holds it (a prefix of its path).
  auto Covers = [&](unsigned Written, unsigned Place) {
    for (int At = static_cast<int>(Place); At >= 0; At = Solver.parentOf(At))
      if (static_cast<unsigned>(At) == Written)
        return true;
    return false;
  };
  auto RootOf = [&](unsigned Place) {
    unsigned At = Place;
    for (int Up = Solver.parentOf(At); Up >= 0; Up = Solver.parentOf(At))
      At = static_cast<unsigned>(Up);
    return Solver.place(At).Root;
  };
  // Whether a local's address goes anywhere but to a reference or pointer to
  // const of a call (what can then change it through it).
  auto Escapes = [&](unsigned Place) {
    const auto Found = Uses.find(Place);
    if (Found == Uses.end())
      return false;
    return llvm::any_of(Found->second, [&](const CUse &Use) {
      const CInstruction &User = IR.Blocks[Use.Block].Instructions[Use.Index];
      switch (User.Op) {
      case EOp::Decl:
      case EOp::Ends:
      case EOp::Unwound:
      case EOp::EndLife:
      case EOp::InitDone:
      case EOp::Point:
        return false;
      case EOp::Call:
      case EOp::Construct: {
        const auto *Callee = dyn_cast_or_null<FunctionDecl>(User.Declaration);
        const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
        const unsigned Offset =
            User.Op == EOp::Call && Method &&
                    Method->isImplicitObjectMemberFunction() &&
                    !isa<CXXConstructorDecl>(Method)
                ? 1
                : 0;
        if (!Callee || Use.Operand == TargetOperand)
          return true;
        if (Use.Operand < Offset)
          return !Method->isConst();
        if (Use.Operand - Offset >= Callee->getNumParams())
          return true;
        const QualType Type =
            Callee->getParamDecl(Use.Operand - Offset)->getType();
        return !((Type->isReferenceType() &&
                  Type.getNonReferenceType().isConstQualified()) ||
                 (Type->isPointerType() &&
                  Type->getPointeeType().isConstQualified()));
      }
      case EOp::Field:
      case EOp::Base:
      case EOp::Element:
      case EOp::Deref:
      case EOp::Addr:
      case EOp::Load:
      case EOp::Store:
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
      case EOp::Param:
      case EOp::CatchParam:
      case EOp::FormFn:
      case EOp::Default:
      case EOp::Unknown:
        return true;
      }
      return true;
    });
  };
  // Whether an object of type \p Held reaches, through the pointers and
  // references it holds (by declared types: localTypeReaches), what holds a
  // tracked variable that something but the function can reach (not a local
  // whose address isn't taken): the variable's own type, its object's, and
  // each between.
  auto ReachesTracked = [&](QualType Held) {
    llvm::SmallVector<QualType, 8> Holders;
    for (const unsigned Place : Places) {
      if (RootOf(Place) == ERoot::Local && !Escapes(Place))
        continue;
      for (int At = static_cast<int>(Place); At >= 0; At = Solver.parentOf(At))
        if (const QualType Type = Solver.placeType(static_cast<unsigned>(At));
            !Type.isNull())
          Holders.push_back(Type);
    }
    return !Holders.empty() && !Held.isNull() &&
           localTypeReaches(Held, Holders, Context);
  };
  // Whether a store whose written type is \p Written (null: not known) can
  // change a variable of type \p Held, by the declared types: the same type,
  // a class and one related to it by inheritance, or anything written through
  // a character type, a byte or `void`.
  auto StoreCompatible = [&](QualType Written, QualType Held) {
    if (Written.isNull() || Held.isNull())
      return true;
    Written =
        Written.getNonReferenceType().getCanonicalType().getUnqualifiedType();
    Held = Held.getNonReferenceType().getCanonicalType().getUnqualifiedType();
    if (Written->isVoidType() || Written->isAnyCharacterType() ||
        Written->isStdByteType() || Written->isDependentType() ||
        Held->isDependentType())
      return true;
    if (Written == Held)
      return true;
    const CXXRecordDecl *WrittenClass = Written->getAsCXXRecordDecl();
    const CXXRecordDecl *HeldClass = Held->getAsCXXRecordDecl();
    if (WrittenClass && HeldClass && WrittenClass->hasDefinition() &&
        HeldClass->hasDefinition())
      return WrittenClass->isDerivedFrom(HeldClass) ||
             HeldClass->isDerivedFrom(WrittenClass);
    // A class holds what it holds: a store of its member's type into it.
    if (HeldClass && HeldClass->hasDefinition())
      return true;
    return false;
  };
  // THE CLOBBERS, by declarations: a store into it (or through a pointer);
  // a call that may change it (given it, or what holds it, by a changeable
  // reference or pointer, or a non-const member function of what holds it;
  // any call for a variable of static storage), an indirect call, a
  // suspension, code that can't be told; a call given an object that
  // reaches it by the pointers and references the object's declared type
  // holds (a non-const member function called on it, given by a changeable
  // reference or pointer or by value, a closure called), and the end of such
  // an object by a destructor that isn't trivial.
  auto Clobbers = [&](const CInstruction &Made) {
    switch (Made.Op) {
    case EOp::Ends:
      return llvm::any_of(Made.Ends, [&](const CEnd &Ended) {
        const auto *Destructor =
            dyn_cast_or_null<CXXDestructorDecl>(Ended.Destructor);
        return Destructor && !Destructor->isTrivial() &&
               (Ended.Object.Kind == EOperand::Place ||
                Ended.Object.Kind == EOperand::Object) &&
               ReachesTracked(Solver.placeType(Ended.Object.Id));
      });
    case EOp::Store:
      if (Made.Target.Kind == EOperand::Place ||
          Made.Target.Kind == EOperand::Object)
        return llvm::any_of(Places, [&](unsigned Place) {
          return Covers(Made.Target.Id, Place);
        });
      // A store through a pointer breaks what it can be by its declared
      // type (D21): a variable of a compatible type whose address can have
      // left; a pointer to a character type, a byte or `void` breaks all.
      return llvm::any_of(Places, [&](unsigned Place) {
        if (RootOf(Place) == ERoot::Local && !Escapes(Place))
          return false;
        // (A closure's captured pointer, the captured `this`, is a pointer to
        // its class and stands for what is reached through it: the pointer
        // and the pointers and references the class holds, which a store of
        // their type changes; D23, by declared types in every context.)
        const CPlace &Held = Solver.place(Place);
        if (Held.Root == ERoot::This && Held.Path.size() == 1 &&
            Held.Path[0].Kind == EStep::Field)
          if (const auto *Capture =
                  dyn_cast_or_null<FieldDecl>(Held.Path[0].Declaration);
              Capture && Capture->getParent()->isLambda()) {
            if (StoreCompatible(Made.Type, Capture->getType()))
              return true;
            const CXXRecordDecl *Pointee =
                Capture->getType()->getPointeeCXXRecordDecl();
            if (!Pointee || !Pointee->hasDefinition())
              return true;
            auto HoldsReached = [&](const CXXRecordDecl *Class) {
              return llvm::any_of(Class->fields(), [&](const FieldDecl *Each) {
                const QualType Type = Each->getType();
                return (Type->isPointerType() || Type->isReferenceType()) &&
                       StoreCompatible(Made.Type, Type);
              });
            };
            if (HoldsReached(Pointee))
              return true;
            bool bBases = false;
            Pointee->forallBases([&](const CXXRecordDecl *Base) {
              bBases |= HoldsReached(Base);
              return !bBases;
            });
            return bBases;
          }
        return StoreCompatible(Made.Type, Solver.placeType(Place));
      });
    case EOp::Call:
    case EOp::Construct: {
      const auto *Callee = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
      if (!Callee || (Made.Op == EOp::Call &&
                      callNotNamed(static_cast<ECall>(Made.Kind))))
        return true;
      const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
      const unsigned Offset =
          Made.Op == EOp::Call && Method &&
                  Method->isImplicitObjectMemberFunction() &&
                  !isa<CXXConstructorDecl>(Method)
              ? 1
              : 0;
      // (A swap, an exchange, a move or a forward the lists name acts on what
      // it is given only, not through it.)
      const bool bOnlyGiven =
          listedMoveOrForward(Callee) ||
          (Callee->getIdentifier() && (isSwapFunction(Callee->getName()) ||
                                       isExchangeFunction(Callee->getName())));
      for (unsigned k = 0; k < Made.Operands.size(); ++k) {
        // (Changeable: it may be changed. Reaching: what it holds by pointer
        // or reference may be changed through it: also given by value, and
        // a closure's call, const or not.)
        bool bChangeable = false, bReaching = false;
        if (k < Offset) {
          bChangeable = !Method->isConst();
          bReaching = bChangeable || Method->getParent()->isLambda();
        } else if (k - Offset < Callee->getNumParams()) {
          const QualType Type = Callee->getParamDecl(k - Offset)->getType();
          bChangeable = (Type->isReferenceType() &&
                         !Type.getNonReferenceType().isConstQualified()) ||
                        (Type->isPointerType() &&
                         !Type->getPointeeType().isConstQualified());
          bReaching = bChangeable || (!Type->isReferenceType() &&
                                      !Type->isPointerType() &&
                                      Type->getAsCXXRecordDecl());
        } else
          bChangeable = bReaching = true;
        bReaching &= !bOnlyGiven;
        if (!bChangeable && !bReaching)
          continue;
        const COperand &Given = Made.Operands[k];
        if (Given.Kind == EOperand::Place || Given.Kind == EOperand::Address ||
            Given.Kind == EOperand::Object) {
          if (bChangeable && llvm::any_of(Places, [&](unsigned Place) {
                return Covers(Given.Id, Place);
              }))
            return true;
          if (bReaching && ReachesTracked(Solver.placeType(Given.Id)))
            return true;
          continue;
        }
        if (!bChangeable)
          continue;
        // Given what a register designates: of `this`, what `this` holds may
        // change; anything else may designate any object but the
        // function's locals that aren't taken.
        llvm::DenseSet<unsigned> Seen;
        const ValueDecl *Through = nullptr;
        const ELocalRoot Root = localRootOf(Given, Through, Seen);
        if (llvm::any_of(Places, [&](unsigned Place) {
              const ERoot Of = RootOf(Place);
              return (Of == ERoot::This && Root != ELocalRoot::Own) ||
                     (Of != ERoot::Local && Of != ERoot::This) ||
                     Escapes(Place);
            }))
          return true;
      }
      // Any call may change a variable of static storage.
      return llvm::any_of(Places, [&](unsigned Place) {
        return RootOf(Place) == ERoot::Global ||
               RootOf(Place) == ERoot::ThreadLocal;
      });
    }
    case EOp::Suspend:
    case EOp::Unknown:
    case EOp::RampRet:
      return true;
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
    case EOp::Ret:
    case EOp::Coret:
    case EOp::Throw:
    case EOp::InitDone:
    case EOp::Decl:
    case EOp::Unwound:
    case EOp::EndLife:
    case EOp::Param:
    case EOp::CatchParam:
    case EOp::FormFn:
    case EOp::Default:
    case EOp::Point:
      return false;
    }
    return true;
  };
  for (unsigned B = 0; B < IR.Blocks.size(); ++B) {
    const bool bFrom = B == FromBlock, bTo = B == ToBlock;
    // (Of both in one block, the instructions between them are what lies
    // between: a way round a loop passes the addition again, and what counts
    // is the last time it ran, FB3.)
    if (!bFrom && !bTo &&
        (FromBlock == ToBlock || !(After.contains(B) && Before.contains(B))))
      continue;
    const auto &Instructions = IR.Blocks[B].Instructions;
    const unsigned Begin = bFrom ? FromIndex + 1 : 0;
    const unsigned End = bTo ? ToIndex : Instructions.size();
    for (unsigned I = Begin; I < End; ++I)
      if (!llvm::is_contained(Allowed, &Instructions[I]) &&
          Clobbers(Instructions[I]))
        return false;
  }
  return true;
}

bool CVerification::localClearedAround(unsigned Block, unsigned Index,
                                      const COperand &Collection,
                                      const FieldDecl *Member,
                                      const FieldDecl *Pointer) const {
  llvm::SmallVector<std::pair<unsigned, const void *>, 4> Designated;
  llvm::SmallVector<unsigned, 4> Slots;
  if (!localDesignation(Collection, Designated, Slots))
    return false;
  return localClearedOf(Block, Index, std::move(Designated), std::move(Slots),
                        Member, Pointer);
}

bool CVerification::localClearedOf(
    unsigned Block, unsigned Index,
    llvm::SmallVector<std::pair<unsigned, const void *>, 4> Designated,
    llvm::SmallVector<unsigned, 4> Slots, const FieldDecl *Member,
    const FieldDecl *Pointer, bool bBefore) const {
  // The object a designation of \p Field ends in: its designation without
  // that member.
  using CDesignation = llvm::SmallVector<std::pair<unsigned, const void *>, 4>;
  auto ObjectFrom = [&](const FieldDecl *Field, CDesignation &Object) {
    if (Object.empty())
      return false;
    // (Past the anonymous structs and unions the member is declared in:
    // the same object, NY9.)
    auto Anonymous = [](const void *Declared) {
      const auto *Each = static_cast<const Decl *>(Declared);
      const auto *Member = dyn_cast_or_null<FieldDecl>(Each);
      return Member && Member->isAnonymousStructOrUnion();
    };
    // (A base of the collection is the collection: its functions are
    // called on it.)
    while (Object.size() > 1 && Object.back().first == 3)
      Object.pop_back();
    if (Object.back().first == 0)
      for (unsigned Id = static_cast<unsigned>(
               reinterpret_cast<uintptr_t>(Object.back().second));
           !Solver.place(Id).Path.empty() &&
           Solver.place(Id).Path.back().Kind == EStep::Base;) {
        const int Up = Solver.parentOf(Id);
        if (Up < 0)
          break;
        Id = static_cast<unsigned>(Up);
        Object.back().second =
            reinterpret_cast<const void *>(static_cast<uintptr_t>(Id));
      }
    const auto [Kind, What] = Object.back();
    if (Kind == 1) {
      if (What != static_cast<const void *>(Field))
        return false;
      Object.pop_back();
      while (!Object.empty() && Object.back().first == 1 &&
             Anonymous(Object.back().second))
        Object.pop_back();
      return !Object.empty();
    }
    if (Kind != 0)
      return false;
    unsigned Id = static_cast<unsigned>(reinterpret_cast<uintptr_t>(What));
    if (Solver.place(Id).Path.empty() ||
        Solver.place(Id).Path.back().Kind != EStep::Field ||
        Solver.place(Id).Path.back().Declaration != Field)
      return false;
    for (int Up = Solver.parentOf(Id);; Up = Solver.parentOf(Id)) {
      if (Up < 0)
        return false;
      Id = static_cast<unsigned>(Up);
      const CPlace &Place = Solver.place(Id);
      if (Place.Path.empty() || Place.Path.back().Kind != EStep::Field ||
          !Anonymous(Place.Path.back().Declaration))
        break;
    }
    Object.back() = {0, reinterpret_cast<const void *>(
                            static_cast<uintptr_t>(Id))};
    return true;
  };
  auto ObjectOf = [&](const COperand &Operand, const FieldDecl *Field,
                      CDesignation &Object,
                      llvm::SmallVectorImpl<unsigned> &OfSlots) {
    return localDesignation(Operand, Object, OfSlots) &&
           ObjectFrom(Field, Object);
  };
  CDesignation Object = std::move(Designated);
  if (!ObjectFrom(Member, Object))
    return false;
  auto IsPointer = [&](const COperand &Operand) {
    CDesignation Other;
    llvm::SmallVector<unsigned, 4> Unused;
    return ObjectOf(Operand, Pointer, Other, Unused) && Other == Object;
  };
  // Another pointer declared to be cleared with Member, of the same object
  // (its clearing is the same condition, of that pointer); the collection
  // itself (its own functions run its own code, trusted as its accessors
  // are).
  auto IsSibling = [&](const COperand &Operand) {
    for (const FieldDecl *Each : entryClearedPointers(Member)) {
      CDesignation Other;
      llvm::SmallVector<unsigned, 4> Unused;
      if (Each != Pointer && ObjectOf(Operand, Each, Other, Unused) &&
          Other == Object)
        return true;
    }
    return false;
  };
  auto IsCollection = [&](const COperand &Operand) {
    CDesignation Other;
    llvm::SmallVector<unsigned, 4> Unused;
    return ObjectOf(Operand, Member, Other, Unused) && Other == Object;
  };
  // A constructor or destructor of Member's own class (or a class it
  // derives from) or of its element type, which the collection's own
  // functions make and end (an element given to an insertion).
  const CXXRecordDecl *MemberClass = Member->getType()->getAsCXXRecordDecl();
  auto OfMemberClass = [&](const CXXMethodDecl *Method) {
    if (!Method || !MemberClass)
      return false;
    const CXXRecordDecl *Class = Method->getParent()->getCanonicalDecl();
    return Class == MemberClass->getCanonicalDecl() ||
           (MemberClass->hasDefinition() &&
            MemberClass->getDefinition()->isDerivedFrom(Class)) ||
           isElementTypeOf(Context.getCanonicalTagType(Class),
                           Member->getType(), Context);
  };
  // Null: also through the conversions of a null pointer constant.
  std::function<bool(const COperand &, unsigned)> IsNullAt =
      [&](const COperand &Value, unsigned Depth) {
        if (Value.Kind == EOperand::Null ||
            (Value.Kind == EOperand::Number && Value.Id == 0))
          return true;
        const CInstruction *Made =
            Value.Kind == EOperand::Register && Depth < 4 ? definition(Value)
                                                          : nullptr;
        return Made &&
               (Made->Op == EOp::Pointer || Made->Op == EOp::Compute) &&
               Made->Operands.size() == 1 &&
               IsNullAt(Made->Operands[0], Depth + 1);
      };
  auto IsNull = [&](const COperand &Value) { return IsNullAt(Value, 0); };
  // The value of the pointer: a load of it, through conversions.
  std::function<bool(const COperand &, unsigned)> PointerValue =
      [&](const COperand &Value, unsigned Depth) {
        const CInstruction *Made =
            Value.Kind == EOperand::Register && Depth < 4 ? definition(Value)
                                                          : nullptr;
        if (!Made)
          return false;
        if (Made->Op == EOp::Load)
          return IsPointer(Made->Target);
        return Made->Op == EOp::Pointer && Made->Operands.size() == 1 &&
               PointerValue(Made->Operands[0], Depth + 1);
      };
  // The variables the removal is given its entry in (a pointer or a
  // reference to it: a local's value, or the local itself).
  llvm::SmallVector<unsigned, 2> EntryPlaces;
  auto LocalOf = [&](const COperand &Value) -> int {
    COperand At = Value;
    for (int Depth = 0; Depth < 4; ++Depth) {
      if (At.Kind == EOperand::Place || At.Kind == EOperand::Address ||
          At.Kind == EOperand::Object) {
        const CPlace &Place = Solver.place(At.Id);
        return Place.Root == ERoot::Local && Place.Path.empty()
                   ? static_cast<int>(At.Id)
                   : -1;
      }
      const CInstruction *Made =
          At.Kind == EOperand::Register ? definition(At) : nullptr;
      if (!Made)
        return -1;
      // (A load, an address or a dereference steps from its target; a
      // conversion of a pointer from its operand.)
      if (Made->Op == EOp::Load || Made->Op == EOp::Addr ||
          Made->Op == EOp::Deref)
        At = Made->Target;
      else if (Made->Op == EOp::Pointer && !Made->Operands.empty())
        At = Made->Operands[0];
      else
        return -1;
    }
    return -1;
  };
  {
    const CInstruction &Removal = IR.Blocks[Block].Instructions[Index];
    for (size_t k = 1; k < Removal.Operands.size(); ++k)
      if (const int Local = LocalOf(Removal.Operands[k]); Local >= 0)
        EntryPlaces.push_back(static_cast<unsigned>(Local));
  }
  // Of a block ending in a test of the pointer, the successor on which it
  // is null or isn't the removed entry (`if (p)`, `if (!p)`, `p == nullptr`,
  // `p != nullptr`, `p == pEntry`, `p != pEntry`), or -1.
  auto SafeSuccessor = [&](const CBlock &Code) -> int {
    if (Code.Terminator != ETerminator::Branch || Code.Successors.size() != 2)
      return -1;
    bool bInvert = false;
    COperand Test = Code.Condition;
    for (int Depth = 0; Depth < 6; ++Depth) {
      const CInstruction *Made =
          Test.Kind == EOperand::Register ? definition(Test) : nullptr;
      if (!Made)
        return -1;
      // (Holding: 0, the first successor; else 1.)
      auto Edge = [&](bool bSafeWhenHolds) {
        return (bSafeWhenHolds != bInvert) ? 0 : 1;
      };
      if (Made->Op == EOp::Load && IsPointer(Made->Target))
        return Edge(false);
      if (Made->Op != EOp::Compute)
        return -1;
      switch (static_cast<ECompute>(Made->Kind)) {
      case ECompute::Not:
        if (Made->Operands.size() != 1)
          return -1;
        bInvert = !bInvert;
        Test = Made->Operands[0];
        continue;
      case ECompute::Truth:
        return Made->Operands.size() == 1 &&
                       PointerValue(Made->Operands[0], 0)
                   ? Edge(false)
                   : -1;
      case ECompute::Equal:
      case ECompute::NotEqual: {
        if (Made->Operands.size() != 2)
          return -1;
        const bool bEqual =
            static_cast<ECompute>(Made->Kind) == ECompute::Equal;
        for (int Side = 0; Side < 2; ++Side) {
          if (!PointerValue(Made->Operands[Side], 0))
            continue;
          const COperand &Other = Made->Operands[1 - Side];
          if (IsNull(Other))
            return Edge(bEqual);
          if (const int Local = LocalOf(Other);
              Local >= 0 &&
              llvm::is_contained(EntryPlaces, static_cast<unsigned>(Local)))
            return Edge(!bEqual);
        }
        return -1;
      }
      case ECompute::Other:
        return -1;
      }
      return -1;
    }
    return -1;
  };
  // What each instruction between is to the pointer: sets it to null; may
  // set it again or read it (a call, a construction, a suspension, code
  // that can't be told, a store into what isn't a local or into a variable
  // the object is reached through, the end of an object with a destructor,
  // and after the removal a read of it or the way out); neither.
  enum class EEffect { Clears, Disturbs, Neither };
  auto NumberMember = [&](const COperand &Into) {
    const FieldDecl *Field = nullptr;
    if (Into.Kind == EOperand::Place || Into.Kind == EOperand::Object) {
      const CPlace &Place = Solver.place(Into.Id);
      if (!Place.Path.empty() && Place.Path.back().Kind == EStep::Field)
        Field = dyn_cast_or_null<FieldDecl>(Place.Path.back().Declaration);
    } else if (const CInstruction *Named =
                   Into.Kind == EOperand::Register ? definition(Into)
                                                   : nullptr;
               Named && Named->Op == EOp::Field)
      Field = dyn_cast_or_null<FieldDecl>(Named->Declaration);
    return Field && !Field->getParent()->isUnion() &&
           (Field->getType()->isArithmeticType() ||
            Field->getType()->isEnumeralType());
  };
  // Whether \p Operand is the function's own local or temporary (not one
  // the object is reached through).
  auto OwnLocal = [&](const COperand &Operand) {
    return (Operand.Kind == EOperand::Place ||
            Operand.Kind == EOperand::Object ||
            Operand.Kind == EOperand::Address) &&
           (Solver.place(Operand.Id).Root == ERoot::Local ||
            Solver.place(Operand.Id).Root == ERoot::Temporary) &&
           !llvm::is_contained(Slots, Operand.Id);
  };
  // Whether \p Ended is the object holding the pointer or holds it: the
  // pointer ends with it, nothing can read it after.
  auto EndsPointer = [&](const COperand &Ended) {
    CDesignation Whole;
    llvm::SmallVector<unsigned, 4> Unused;
    return localDesignation(Ended, Whole, Unused) && !Whole.empty() &&
           Whole.size() <= Object.size() &&
           std::equal(Whole.begin(), Whole.end(), Object.begin());
  };
  // (\p bTest: in a block ending in a test of the pointer, whose read of it
  // is the test's.)
  auto EffectOf = [&](const CInstruction &Each, bool bAfter,
                      bool bTest = false) {
    switch (Each.Op) {
    case EOp::Store: {
      if (IsPointer(Each.Target))
        return !Each.Operands.empty() && IsNull(Each.Operands[0])
                   ? EEffect::Clears
                   : EEffect::Disturbs;
      if (IsSibling(Each.Target) && !Each.Operands.empty() &&
          IsNull(Each.Operands[0]))
        return EEffect::Neither;
      // A member of a number or enumeration type named on its object (not
      // one of a union, which can hold the pointer's storage), as a place or
      // on the object a register designates.
      if (NumberMember(Each.Target))
        return EEffect::Neither;
      if (Each.Target.Kind != EOperand::Address && OwnLocal(Each.Target))
        return EEffect::Neither;
      return EEffect::Disturbs;
    }
    case EOp::Load:
      return bAfter && !bTest && IsPointer(Each.Target) ? EEffect::Disturbs
                                                        : EEffect::Neither;
    // The end of an object with a destructor runs code, but of Member's own
    // class (a value a removal assigns, `Member = {}`, and its temporary's
    // end), which runs the collection's own code.
    // After the removal, the end of the object holding the pointer (or of
    // what holds it): nothing can read it any more. The ends before it run
    // in their order.
    case EOp::EndLife:
    case EOp::Ends:
      for (const CEnd &End : Each.Ends) {
        if (bAfter && !End.bMaybe && EndsPointer(End.Object))
          return EEffect::Clears;
        if (End.Destructor &&
            !OfMemberClass(dyn_cast<CXXMethodDecl>(End.Destructor)))
          return EEffect::Disturbs;
      }
      return EEffect::Neither;
    case EOp::Call: {
      // A move or forward function (gives its argument back); a function of
      // the collection's own class called on it.
      const auto *Callee = dyn_cast_or_null<FunctionDecl>(Each.Declaration);
      if (Callee && Callee->getIdentifier() &&
          isMoveOrForwardFunction(Callee->getName()))
        return EEffect::Neither;
      if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
          Method && Method->isImplicitObjectMemberFunction() &&
          !Each.Operands.empty() && IsCollection(Each.Operands[0]))
        return EEffect::Neither;
      return EEffect::Disturbs;
    }
    case EOp::Construct:
      return OfMemberClass(
                 dyn_cast_or_null<CXXMethodDecl>(Each.Declaration))
                 ? EEffect::Neither
                 : EEffect::Disturbs;
    // A default applied runs its expression: without side effects (no
    // call, no store) it runs no code; what it initializes is a number
    // member, the function's own local or temporary, or a parameter.
    case EOp::Default: {
      const auto *Expression = dyn_cast_or_null<Expr>(Each.Source);
      if (!Expression || Expression->HasSideEffects(Context))
        return EEffect::Disturbs;
      const auto *Field = dyn_cast_or_null<FieldDecl>(Each.Declaration);
      if (isa_and_nonnull<ParmVarDecl>(Each.Declaration) ||
          (Field && !Field->getParent()->isUnion() &&
           (Field->getType()->isArithmeticType() ||
            Field->getType()->isEnumeralType())) ||
          (!Each.Operands.empty() && OwnLocal(Each.Operands[0])))
        return EEffect::Neither;
      return EEffect::Disturbs;
    }
    case EOp::Suspend:
    case EOp::Unknown:
    case EOp::Throw:
    case EOp::Ret:
    case EOp::Coret:
    case EOp::RampRet:
    case EOp::MkClosure:
      return EEffect::Disturbs;
    case EOp::Field:
    case EOp::Base:
    case EOp::Element:
    case EOp::Deref:
    case EOp::Addr:
    case EOp::Pointer:
    case EOp::PtrAdd:
    case EOp::Compute:
    case EOp::Move:
    case EOp::InitDone:
    case EOp::Decl:
    case EOp::Unwound:
    case EOp::Param:
    case EOp::CatchParam:
    case EOp::FormFn:
    case EOp::Point:
      return EEffect::Neither;
    }
    return EEffect::Disturbs;
  };
  // Every way from the removal (forward) or to it (backward), instruction
  // by instruction, over the edges that aren't exceptional (an exception is
  // thrown by what disturbs).
  auto EveryWay = [&](bool bAfter) {
    llvm::SmallVector<std::pair<unsigned, int>, 16> Work;
    llvm::DenseSet<unsigned> Seen;
    Work.push_back({Block, static_cast<int>(Index)});
    while (!Work.empty()) {
      auto [At, From] = Work.pop_back_val();
      const auto &Code = IR.Blocks[At].Instructions;
      bool bDone = false;
      if (bAfter) {
        const bool bTest = SafeSuccessor(IR.Blocks[At]) >= 0;
        for (size_t i = From + 1; i < Code.size() && !bDone; ++i)
          switch (EffectOf(Code[i], true, bTest)) {
          case EEffect::Clears:
            bDone = true;
            break;
          case EEffect::Disturbs:
            return false;
          case EEffect::Neither:
            break;
          }
        if (bDone)
          continue;
        if (At == IR.Exit || At == IR.UnwindExit ||
            IR.Blocks[At].Successors.empty())
          return false;
        // (Past a test of the pointer, only the way on which it isn't
        // null or the removed entry.)
        const int Null = SafeSuccessor(IR.Blocks[At]);
        for (size_t k = 0; k < IR.Blocks[At].Successors.size(); ++k) {
          const CEdge &Edge = IR.Blocks[At].Successors[k];
          if (static_cast<int>(k) != Null && Edge.Kind != EEdge::Exception &&
              Seen.insert(Edge.Block).second)
            Work.push_back({Edge.Block, -1});
        }
      } else {
        for (int i = (From < 0 ? static_cast<int>(Code.size()) : From) - 1;
             i >= 0 && !bDone; --i)
          switch (EffectOf(Code[i], false)) {
          case EEffect::Clears:
            bDone = true;
            break;
          case EEffect::Disturbs:
            return false;
          case EEffect::Neither:
            break;
          }
        if (bDone)
          continue;
        if (At == IR.Entry)
          return false;
        // (From a test of the pointer, the way on which it is null or isn't
        // the removed entry needs nothing more.)
        bool bAny = false;
        for (unsigned Other = 0; Other < IR.Blocks.size(); ++Other)
          for (size_t k = 0; k < IR.Blocks[Other].Successors.size(); ++k) {
            const CEdge &Edge = IR.Blocks[Other].Successors[k];
            if (Edge.Block != At || Edge.Kind == EEdge::Exception)
              continue;
            bAny = true;
            if (SafeSuccessor(IR.Blocks[Other]) == static_cast<int>(k))
              continue;
            if (Seen.insert(Other).second)
              Work.push_back({Other, -1});
          }
        if (!bAny)
          return false;
      }
    }
    return true;
  };
  // (\p bBefore false: the event sets the pointer itself, a clearing before
  // it doesn't count.)
  return (bBefore && EveryWay(false)) || EveryWay(true);
}

bool CVerification::localTaken(unsigned Place) const {
  const auto Found = Uses.find(Place);
  if (Found == Uses.end())
    return false;
  return llvm::any_of(Found->second, [&](const CUse &Use) {
    switch (IR.Blocks[Use.Block].Instructions[Use.Index].Op) {
    case EOp::Decl:
    case EOp::Ends:
    case EOp::Unwound:
    case EOp::EndLife:
    case EOp::InitDone:
    case EOp::Point:
      return false;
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
    case EOp::MkClosure:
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
      return true;
    }
    return true;
  });
}

CVerification::ELocalRoot
CVerification::localJoinRoots(std::optional<ELocalRoot> Merged,
                              ELocalRoot Each) {
  if (!Merged || *Merged == Each || *Merged == ELocalRoot::Own)
    return Each;
  if (Each == ELocalRoot::Own)
    return *Merged;
  return ELocalRoot::Other;
}

CVerification::ELocalRoot
CVerification::localRootOf(const COperand &Operand, const ValueDecl *&Through,
                           llvm::DenseSet<unsigned> &Seen) const {
  switch (Operand.Kind) {
  case EOperand::Place:
  case EOperand::Address:
  case EOperand::Object: {
    const CPlace &Place = Solver.place(Operand.Id);
    return localPlaceRoot(Place, Place.Path.size(), Through);
  }
  case EOperand::Register:
    break;
  case EOperand::None:
  case EOperand::Null:
  case EOperand::Function:
  case EOperand::Number:
  case EOperand::Unknown:
    return ELocalRoot::Other;
  }
  if (!Seen.insert(Operand.Id).second)
    return ELocalRoot::Other;
  const auto It = Definitions.find(Operand.Id);
  if (It == Definitions.end())
    return ELocalRoot::Other;
  std::optional<ELocalRoot> Found;
  for (const auto &[Block, Index] : It->second) {
    const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
    ELocalRoot Root = ELocalRoot::Other;
    switch (Made.Op) {
    case EOp::Deref:
    case EOp::Addr:
    case EOp::Base:
    case EOp::Element:
      Root = localRootOf(Made.Target, Through, Seen);
      break;
    // A member held by value is in its object; through a pointer or a
    // reference member, any object.
    case EOp::Field: {
      const auto *Field = dyn_cast_or_null<FieldDecl>(Made.Declaration);
      if (Field && !Field->getType()->isPointerType() &&
          !Field->getType()->isReferenceType())
        Root = localRootOf(Made.Target, Through, Seen);
      break;
    }
    case EOp::Pointer:
      switch (static_cast<EPointer>(Made.Kind)) {
      case EPointer::Base:
      case EPointer::Derived:
      case EPointer::Const:
      case EPointer::Unconst:
      case EPointer::Dynamic:
      case EPointer::OrNull:
        if (!Made.Operands.empty())
          Root = localRootOf(Made.Operands[0], Through, Seen);
        break;
      // (The function's own storage, also storage that holds no object yet,
      // stays its own as a pointer of any type.)
      case EPointer::Bits:
        if (!Made.Operands.empty() &&
            localRootOf(Made.Operands[0], Through, Seen) == ELocalRoot::Own)
          Root = ELocalRoot::Own;
        break;
      case EPointer::FromInt:
      case EPointer::ToInt:
        break;
      }
      break;
    case EOp::Move: {
      std::optional<ELocalRoot> Arms;
      for (const COperand &Arm : Made.Operands) {
        const ELocalRoot Each = localRootOf(Arm, Through, Seen);
        Arms = localJoinRoots(Arms, Each);
      }
      Root = Arms.value_or(ELocalRoot::Other);
      break;
    }
    // A pointer loaded: of a pointer parameter, what its caller gives; of
    // the capture of `this` of a closure, its maker's object; of a pointer
    // member declared DMibOwnedPart (or an element of an array of them),
    // what it points to is a part of its object (D13).
    case EOp::Load:
      if (Made.Target.Kind == EOperand::Place) {
        const CPlace &Slot = Solver.place(Made.Target.Id);
        size_t Member = Slot.Path.size();
        if (Member > 0 && Slot.Path[Member - 1].Kind == EStep::Element)
          --Member;
        if (Member > 0 && Slot.Path[Member - 1].Kind == EStep::Field &&
            localPartPointer(Slot.Path[Member - 1].Declaration)) {
          Root = localPlaceRoot(Slot, Member - 1, Through);
          break;
        }
      } else if (const CInstruction *Slot = definition(Made.Target)) {
        const CInstruction *Member = Slot;
        if (Member->Op == EOp::Element)
          Member = definition(Member->Target);
        if (Member && Member->Op == EOp::Field &&
            localPartPointer(Member->Declaration)) {
          Root = localRootOf(Member->Target, Through, Seen);
          break;
        }
      }
      if (Made.Target.Kind == EOperand::Place) {
        const CPlace &Slot = Solver.place(Made.Target.Id);
        const Decl *Anchor =
            anchorKindOf(Slot.Root) == EAnchorKind::Declaration
                ? Slot.anchorDecl()
                : nullptr;
        if (Slot.Root == ERoot::Local && Slot.Path.empty() &&
            isa_and_nonnull<ParmVarDecl>(Anchor)) {
          Through = cast<ParmVarDecl>(Anchor);
          Root = localInPlaceArgumentIsThis(cast<ParmVarDecl>(Anchor), Context)
                     ? ELocalRoot::This
                     : ELocalRoot::Received;
          // (A pointer parameter the body points elsewhere, by an assignment
          // or a step written in it: any object.)
          if (llvm::any_of(Writes.lookup(Made.Target.Id),
                           [](const CInstruction *Write) {
                             return Write->Op == EOp::Store &&
                                    isa_and_nonnull<BinaryOperator,
                                                    UnaryOperator>(
                                        Write->Source);
                           }))
            Root = ELocalRoot::Other;
        } else if ((Slot.Root == ERoot::Local && Slot.Path.empty()) ||
                   Slot.Root == ERoot::Temporary) {
          // A local pointer of the body that nothing else takes (its address
          // isn't used): what every store into it gives (a null pointer
          // designates no object).
          if (!Seen.insert(Made.Target.Id | 0x80000000u).second ||
              localTaken(Made.Target.Id))
            break;
          std::optional<ELocalRoot> Stored;
          for (const CInstruction *Write : Writes.lookup(Made.Target.Id)) {
            if (Write->Op == EOp::Store && !Write->Operands.empty() &&
                Write->Operands[0].Kind == EOperand::Null)
              continue;
            const ELocalRoot Each =
                Write->Op == EOp::Store && !Write->Operands.empty()
                    ? localRootOf(Write->Operands[0], Through, Seen)
                    : ELocalRoot::Other;
            Stored = localJoinRoots(Stored, Each);
          }
          Root = Stored.value_or(ELocalRoot::Other);
        } else if ((Slot.Root == ERoot::Local ||
                    Slot.Root == ERoot::Temporary) &&
                   Slot.Path.size() == 1 && Slot.Path[0].Kind == EStep::Field) {
          // A pointer member of the function's own object made by a function
          // declared DMibFreshStorage: storage that holds no object yet.
          if (const int Object = Solver.parentOf(Made.Target.Id);
              Object >= 0 &&
              localFreshObject({EOperand::Place, static_cast<unsigned>(Object)}))
            Root = ELocalRoot::Own;
        } else if (Slot.Root == ERoot::This && Slot.Path.size() == 1 &&
                   Slot.Path[0].Kind == EStep::Field)
          if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(IR.Owner);
              Method && Method->getParent()->isLambda()) {
            llvm::DenseMap<const ValueDecl *, FieldDecl *> Captures;
            FieldDecl *ThisField = nullptr;
            Method->getParent()->getCaptureFields(Captures, ThisField);
            if (ThisField && ThisField == Slot.Path[0].Declaration)
              Root = ELocalRoot::This;
            // A capture of a variable the maker made from `this`.
            else if (const auto *Field = dyn_cast_or_null<FieldDecl>(
                         Slot.Path[0].Declaration))
              if (const ValueDecl *Captured = localCapturedVariable(Field))
                if (const auto Found = LocalCapturedRoots.find(Captured);
                    Found != LocalCapturedRoots.end())
                  Root = Found->second;
          }
      }
      break;
    case EOp::Call: {
      // A recognised move or forward gives back its argument.
      if (const COperand *Moved = localMovedArgument({EOperand::Register, Operand.Id})) {
        Root = localRootOf(*Moved, Through, Seen);
        break;
      }
      if (Made.Operands.size() == 1 &&
          listedMoveOrForward(dyn_cast_or_null<FunctionDecl>(Made.Declaration))) {
        Root = localRootOf(Made.Operands[0], Through, Seen);
        break;
      }
      // Storage that holds no object yet: of a function declared
      // DMibFreshStorage, and what a member function of the function's own
      // object made so gives.
      if (const auto *Fresh = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
          Fresh &&
          (freshStorageFunction(Fresh) ||
           (isa<CXXMethodDecl>(Fresh) &&
            cast<CXXMethodDecl>(Fresh)->isImplicitObjectMemberFunction() &&
            !Made.Operands.empty() && localFreshObject(Made.Operands[0])))) {
        Root = ELocalRoot::Own;
        break;
      }
      // An object a call gives by value: a temporary of the function, its
      // own storage.
      if (const auto *Called = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
          Called && !Called->getReturnType()->isReferenceType() &&
          Called->getReturnType()->getAsCXXRecordDecl()) {
        Root = ELocalRoot::Own;
        break;
      }
      // A function declared DMibReturnsPart gives a part of the object it
      // is called on, or of the argument its parameter declared so is given
      // (D5).
      if (const auto *Part = dyn_cast_or_null<FunctionDecl>(Made.Declaration)) {
        const auto *Method = dyn_cast<CXXMethodDecl>(Part);
        const unsigned Offset =
            Method && Method->isImplicitObjectMemberFunction() ? 1 : 0;
        if (Offset && !Made.Operands.empty() &&
            (returnsPartOfObject(Part) || localOwnsLinkedAccessor(Made))) {
          Root = localRootOf(Made.Operands[0], Through, Seen);
          break;
        }
        std::optional<ELocalRoot> Of;
        for (unsigned i = 0; i < Part->getNumParams() &&
                             i + Offset < Made.Operands.size();
             ++i)
          if (returnsPartOfParameter(Part, i)) {
            const ELocalRoot Each =
                localRootOf(Made.Operands[i + Offset], Through, Seen);
            Of = localJoinRoots(Of, Each);
          }
        if (Of) {
          Root = *Of;
          break;
        }
      }
      // What a local owner the function made from a new object owns (an
      // owner's access on it): its own storage.
      const auto *Callee = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
      // (An owner a register designates: what it owns is held by that
      // owner's object.)
      if (Callee && !ownerAccessOf(Callee).isNull() && !Made.Operands.empty() &&
          Made.Operands[0].Kind == EOperand::Register) {
        Root = localRootOf(Made.Operands[0], Through, Seen);
        break;
      }
      if (Callee && !ownerAccessOf(Callee).isNull() && !Made.Operands.empty() &&
          Made.Operands[0].Kind != EOperand::Register &&
          Made.Operands[0].Kind != EOperand::None &&
          Made.Operands[0].Kind != EOperand::Null &&
          Made.Operands[0].Kind != EOperand::Function &&
          Made.Operands[0].Kind != EOperand::Number &&
          Made.Operands[0].Kind != EOperand::Unknown) {
        const CPlace &Owner = Solver.place(Made.Operands[0].Id);
        const auto &Made0 = Writes.lookup(Made.Operands[0].Id);
        if ((Owner.Root == ERoot::Local || Owner.Root == ERoot::Temporary) &&
            Owner.Path.empty())
          Root = !Made0.empty() &&
                         llvm::all_of(Made0,
                                      [](const CInstruction *Write) {
                                        return Write->Op == EOp::Call &&
                                               isConstructionFunction(
                                                   dyn_cast_or_null<
                                                       FunctionDecl>(
                                                       Write->Declaration));
                                      })
                     ? ELocalRoot::Own
                     : ELocalRoot::Other;
        // What an owner member owns is held by its object (an owner held by
        // value from `this`: its own object).
        else
          Root = localRootOf(Made.Operands[0], Through, Seen);
      }
      break;
    }
    // An element of the same array.
    case EOp::PtrAdd:
      if (!Made.Operands.empty())
        Root = localRootOf(Made.Operands[0], Through, Seen);
      break;
    case EOp::Store:
    case EOp::Construct:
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
      break;
    }
    Found = localJoinRoots(Found, Root);
  }
  return Found.value_or(ELocalRoot::Other);
}

const ParmVarDecl *
CVerification::localReachedFrom(const COperand &Operand, bool &bThis,
                                llvm::DenseSet<unsigned> &Seen,
                                bool bBits) const {
  bThis = false;
  // Of a place: by its root (a member of `this`, of a closure a capture of a
  // parameter of its maker, a parameter's referent, a pointer parameter's
  // pointee).
  const auto OfPlace = [&](unsigned Id) -> const ParmVarDecl * {
    const CPlace &Place = Solver.place(Id);
    const Decl *Anchor = anchorKindOf(Place.Root) == EAnchorKind::Declaration
                             ? Place.anchorDecl()
                             : nullptr;
    switch (Place.Root) {
    case ERoot::This:
    case ERoot::MakerObject:
      if (!Place.Path.empty() && Place.Path[0].Kind == EStep::Field)
        if (const auto *Field =
                dyn_cast_or_null<FieldDecl>(Place.Path[0].Declaration))
          if (const auto *Captured = dyn_cast_or_null<ParmVarDecl>(
                  localCapturedVariable(Field)))
            return Captured;
      bThis = true;
      return nullptr;
    case ERoot::ParamReferent:
    case ERoot::Captured:
      return dyn_cast_or_null<ParmVarDecl>(Anchor);
    case ERoot::Local:
      if (!Place.Path.empty() && (Place.Path[0].Kind == EStep::Deref ||
                                  Place.Path[0].Kind == EStep::Any))
        return dyn_cast_or_null<ParmVarDecl>(Anchor);
      return nullptr;
    case ERoot::Temporary:
    case ERoot::Heap:
    case ERoot::ReturnSlot:
    case ERoot::Global:
    case ERoot::ThreadLocal:
    case ERoot::StaticLiteral:
    case ERoot::Exception:
    case ERoot::Synthetic:
      return nullptr;
    }
    return nullptr;
  };
  switch (Operand.Kind) {
  case EOperand::Place:
  case EOperand::Address:
  case EOperand::Object:
    return OfPlace(Operand.Id);
  case EOperand::Register:
    break;
  case EOperand::None:
  case EOperand::Null:
  case EOperand::Function:
  case EOperand::Number:
  case EOperand::Unknown:
    return nullptr;
  }
  if (!Seen.insert(Operand.Id).second)
    return nullptr;
  const auto It = Definitions.find(Operand.Id);
  if (It == Definitions.end())
    return nullptr;
  std::optional<std::pair<const ParmVarDecl *, bool>> Found;
  for (const auto &[Block, Index] : It->second) {
    const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
    const ParmVarDecl *Each = nullptr;
    bool bEachThis = false;
    // Every definition the same, or none of it.
    const auto Agree = [&] {
      const std::pair<const ParmVarDecl *, bool> Got{Each, bEachThis};
      if (!Found)
        Found = Got;
      else if (*Found != Got)
        Found = std::pair<const ParmVarDecl *, bool>{nullptr, false};
    };
    switch (Made.Op) {
    case EOp::Deref:
    case EOp::Addr:
    case EOp::Base:
    case EOp::Element:
    case EOp::Field:
      Each = localReachedFrom(Made.Target, bEachThis, Seen, bBits);
      break;
    case EOp::Pointer:
      switch (static_cast<EPointer>(Made.Kind)) {
      case EPointer::Bits:
        if (!bBits)
          break;
        [[fallthrough]];
      case EPointer::Base:
      case EPointer::Derived:
      case EPointer::Const:
      case EPointer::Unconst:
      case EPointer::Dynamic:
      case EPointer::OrNull:
        if (!Made.Operands.empty())
          Each = localReachedFrom(Made.Operands[0], bEachThis, Seen, bBits);
        break;
      case EPointer::FromInt:
      case EPointer::ToInt:
        break;
      }
      break;
    case EOp::PtrAdd:
      if (!Made.Operands.empty())
        Each = localReachedFrom(Made.Operands[0], bEachThis, Seen, bBits);
      break;
    case EOp::Move:
      for (const COperand &Arm : Made.Operands) {
        Each = localReachedFrom(Arm, bEachThis, Seen, bBits);
        Agree();
      }
      continue;
    // A pointer loaded: of a pointer parameter, what its caller gives; of a
    // local pointer nothing else takes, what every store into it gives; of
    // a member, from its object.
    case EOp::Load:
      if (Made.Target.Kind == EOperand::Place) {
        const CPlace &Slot = Solver.place(Made.Target.Id);
        const Decl *Anchor =
            anchorKindOf(Slot.Root) == EAnchorKind::Declaration
                ? Slot.anchorDecl()
                : nullptr;
        if (Slot.Root == ERoot::Local && Slot.Path.empty() &&
            isa_and_nonnull<ParmVarDecl>(Anchor))
          Each = cast<ParmVarDecl>(Anchor);
        else if ((Slot.Root == ERoot::Local && Slot.Path.empty()) ||
                 Slot.Root == ERoot::Temporary) {
          if (localTaken(Made.Target.Id))
            break;
          for (const CInstruction *Write : Writes.lookup(Made.Target.Id)) {
            Each = nullptr;
            bEachThis = false;
            if (Write->Op == EOp::Store && !Write->Operands.empty())
              Each = localReachedFrom(Write->Operands[0], bEachThis, Seen, bBits);
            Agree();
          }
          continue;
        } else
          Each = OfPlace(Made.Target.Id), bEachThis = bThis;
      }
      break;
    case EOp::Call: {
      if (const COperand *Moved =
              localMovedArgument({EOperand::Register, Operand.Id})) {
        Each = localReachedFrom(*Moved, bEachThis, Seen, bBits);
        break;
      }
      const auto *Callee = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
      if (Made.Operands.size() == 1 && listedMoveOrForward(Callee)) {
        Each = localReachedFrom(Made.Operands[0], bEachThis, Seen, bBits);
        break;
      }
      if (!Callee)
        break;
      // An exchange gives the value its first argument held: of a pointer,
      // where that pointed.
      if (Callee->getIdentifier() && isExchangeFunction(Callee->getName()) &&
          !Made.Operands.empty() && !isa<CXXMethodDecl>(Callee)) {
        Each = localReachedFrom(Made.Operands[0], bEachThis, Seen, bBits);
        break;
      }
      const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
      const unsigned Offset =
          Method && Method->isImplicitObjectMemberFunction() ? 1 : 0;
      // What an owner owns, given by one of its member functions (an
      // access, a detach): reached from the owner.
      if (Offset && !Made.Operands.empty() &&
          !ownedType(Method->getParent()).isNull() &&
          Callee->getReturnType()->isPointerType() &&
          Callee->getReturnType()->getPointeeType()->getAsCXXRecordDecl() &&
          Callee->getReturnType()->getPointeeType()->getAsCXXRecordDecl() ==
              ownedType(Method->getParent())->getAsCXXRecordDecl()) {
        Each = localReachedFrom(Made.Operands[0], bEachThis, Seen, bBits);
        break;
      }
      if (Offset && !Made.Operands.empty() &&
          (returnsPartOfObject(Callee) || localOwnsLinkedAccessor(Made))) {
        Each = localReachedFrom(Made.Operands[0], bEachThis, Seen, bBits);
        break;
      }
      for (unsigned i = 0;
           i < Callee->getNumParams() && i + Offset < Made.Operands.size(); ++i)
        if (returnsPartOfParameter(Callee, i)) {
          Each = localReachedFrom(Made.Operands[i + Offset], bEachThis, Seen, bBits);
          break;
        }
      break;
    }
    case EOp::Store:
    case EOp::Construct:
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
      break;
    }
    Agree();
  }
  bThis = Found && Found->second;
  return Found ? Found->first : nullptr;
}

bool CVerification::localFreshLocal(unsigned Local) const {
  const CPlace &Place = Solver.place(Local);
  if ((Place.Root != ERoot::Local && Place.Root != ERoot::Temporary) ||
      !Place.Path.empty())
    return false;
  // Every write that makes it (not a member function called on it later):
  // a call of a function declared so.
  bool bMade = false;
  for (const CInstruction *Write : Writes.lookup(Local)) {
    const bool bMakes = (Write->Target.Kind == EOperand::Place ||
                         Write->Target.Kind == EOperand::Object) &&
                        Write->Target.Id == Local;
    // (Assigned: what it holds is what it is given.)
    if (const auto *Assign =
            dyn_cast_or_null<CXXMethodDecl>(Write->Declaration);
        !bMakes && Assign &&
        (Assign->isCopyAssignmentOperator() ||
         Assign->isMoveAssignmentOperator()))
      return false;
    if (!bMakes)
      continue;
    if (Write->Op != EOp::Call ||
        !freshStorageFunction(
            dyn_cast_or_null<FunctionDecl>(Write->Declaration)))
      return false;
    bMade = true;
  }
  return bMade;
}

bool CVerification::localConstCastAway(const COperand &Pointer) const {
  const CInstruction *Made =
      Pointer.Kind == EOperand::Register ? definition(Pointer) : nullptr;
  return Made && Made->Op == EOp::Pointer &&
         static_cast<EPointer>(Made->Kind) == EPointer::Unconst;
}

bool CVerification::localFreshObject(const COperand &Object) const {
  for (COperand Each = Object;;) {
    switch (Each.Kind) {
    case EOperand::Place:
    case EOperand::Address:
    case EOperand::Object: {
      // (A base of it: its path's base steps.)
      unsigned Id = Each.Id;
      while (true) {
        const CPlace &Place = Solver.place(Id);
        if (Place.Path.empty() || Place.Path.back().Kind != EStep::Base)
          break;
        const int Parent = Solver.parentOf(Id);
        if (Parent < 0)
          return false;
        Id = static_cast<unsigned>(Parent);
      }
      return localFreshLocal(Id);
    }
    case EOperand::Register: {
      const CInstruction *Made = definition(Each);
      if (!Made || (Made->Op != EOp::Base && Made->Op != EOp::Addr))
        return false;
      Each = Made->Target;
      continue;
    }
    case EOperand::None:
    case EOperand::Null:
    case EOperand::Function:
    case EOperand::Number:
    case EOperand::Unknown:
      return false;
    }
    return false;
  }
}

const char *CVerification::localAuthority(const CInstruction &Made,
                                          const CLocalView &View) const {
  // The function's own storage: not an actor's collection.
  if (View.Root == ELocalRoot::Own)
    return "own-storage";
  const Stmt *At = Made.Source;
  for (const Stmt *Each : Made.OperandSources)
    if (!At)
      At = Each;
  const FunctionDecl *Function =
      At ? enclosingPhaseFunction(At, Context)
         : dyn_cast_or_null<FunctionDecl>(IR.Owner);
  // A constructor or destructor on its own object and what it holds by
  // value (also a default member initializer, which is the constructors'
  // code, and an Objective-C initializer), outside a closure that can run
  // later.
  const auto *ObjC = dyn_cast_or_null<ObjCMethodDecl>(IR.Owner);
  // (Of a closure written in a default member initializer: the initializer
  // is what it is made in, D24.)
  auto InInitializer = [&] {
    const auto *Call = dyn_cast_or_null<CXXMethodDecl>(IR.Owner);
    for (int Depth = 0; Call && Call->getParent()->isLambda() && Depth < 16;
         ++Depth) {
      const CXXRecordDecl *Closure = Call->getParent();
      if (isa_and_nonnull<FieldDecl>(Closure->getLambdaContextDecl()))
        return true;
      Call = dyn_cast_or_null<CXXMethodDecl>(Closure->getDeclContext());
    }
    return false;
  };
  const bool bMakes =
      isa_and_nonnull<CXXConstructorDecl, CXXDestructorDecl>(Function) ||
      (!Function &&
       (isa_and_nonnull<FieldDecl>(IR.Owner) || InInitializer())) ||
      (ObjC && ObjC->getMethodFamily() == OMF_init);
  if (View.Root == ELocalRoot::This && bMakes &&
      !(At && inDeferredLambda(At, Context)))
    return "constructor-or-destructor";
  // A function of the member's phases (or a closure made in one, which has
  // its maker's authority), on its own object: `this` and what it holds by
  // value, and what a callee declared DMibReturnsPart gives of it (D5); any
  // other call's result, a global, a pointer member's pointee, a capture
  // that isn't `this` is any object. A parameter of a function declared of
  // those phases may be acted on there: its callers are judged at the call
  // (D6).
  const unsigned EntryPhases = View.Phases & ~ActorPhase_Owner;
  const unsigned Current = contextPhases(Function);
  if (View.Root == ELocalRoot::Received && View.Through)
    if (const auto *Of =
            dyn_cast_or_null<FunctionDecl>(View.Through->getDeclContext());
        Of && contextPhases(Of) && !(contextPhases(Of) & ~EntryPhases))
      return "phase-parameter";
  if (!Current || (Current & ~EntryPhases))
    return nullptr;
  if (View.Root == ELocalRoot::This)
    return "phase-this";
  return nullptr;
}

/// Whether \p Declared is a NAME the local rule follows: a declaration
/// carrying DMibActorEntries (a member, a parameter, a variable, a function
/// for its result), or a member a pointer is declared to be cleared with
/// (DMibActorEntryCleared). Once per declaration.
static bool localNamed(const Decl *Declared, ASTContext &Context) {
  if (!Declared)
    return false;
  const auto [It, bNew] =
      astCache<CLocalHeld>(Context).Named.try_emplace(Declared, false);
  if (bNew) {
    const auto *Field = dyn_cast<FieldDecl>(Declared);
    It->second = localEntriesPhases(Declared).has_value() ||
                 (Field && !entryClearedPointers(Field).empty());
  }
  return It->second;
}

/// Whether \p E (past parentheses) is an explicit cast that takes const away
/// from a pointer to no class (`const_cast<void *>(p)`): a const view of
/// bytes made changeable.
static bool localConstCastAwayWritten(const Expr *E) {
  const auto *Cast = E ? dyn_cast<ExplicitCastExpr>(E->IgnoreParens()) : nullptr;
  return Cast && Cast->getSubExpr()->getType()->isPointerType() &&
         Cast->getSubExpr()->getType()->getPointeeType().isConstQualified() &&
         Cast->getType()->isPointerType() &&
         !Cast->getType()->getPointeeType().isConstQualified();
}

/// Whether \p Class is a collection (a listed container, or a class that
/// declares its element) or derived from one.
static bool localCollectionClass(const CXXRecordDecl *Class,
                                 ASTContext &Context) {
  const auto IsCollection = [&](const CXXRecordDecl *Each) {
    const auto [Container, Element] = localAnnotatedContainer(Each);
    return isListedContainer(Context.getCanonicalTagType(Each), Context) ||
           (Container == Each && Element != LocalNoElement);
  };
  return Class && (IsCollection(Class) ||
                   (Class->hasDefinition() &&
                    !Class->forallBases([&](const CXXRecordDecl *Base) {
                      return !IsCollection(Base);
                    })));
}

static bool localRootWrittenOnce(ERootKind Kind, const Decl *Owner,
                                 const Expr *Default, ASTContext &Context);

bool localRootWritten(ERootKind Kind, const Decl *Owner, const Expr *Default,
                      ASTContext &Context) {
  // (Asked of each root by every pass: answered once.)
  const auto [It, bNew] =
      astCache<CLocalHeld>(Context).Roots.try_emplace({Owner, Default}, false);
  if (bNew)
    It->second = localRootWrittenOnce(Kind, Owner, Default, Context);
  return It->second;
}

static bool localRootWrittenOnce(ERootKind Kind, const Decl *Owner,
                                 const Expr *Default, ASTContext &Context) {
  // A NAME: as localRootJudged's.
  auto Named = [&](const Decl *Declared) {
    return localNamed(Declared, Context);
  };
  auto &Written = astCache<CLocalHeld>(Context).Written;
  auto Holder = [&](QualType Type, bool bDerived = false) {
    if (Type.isNull())
      return false;
    const auto [It, bNew] =
        Written.try_emplace({Type.getAsOpaquePtr(), bDerived ? 1u : 0u}, false);
    if (bNew)
      It->second = localHolderType(Type, Context, bDerived);
    return It->second;
  };
  // A class whose own members (or bases) a constructor, a destructor or an
  // Objective-C method acts on implicitly: one holding a name or a holder.
  auto Holds = [&](const CXXRecordDecl *Class) {
    if (!Class || !Class->hasDefinition())
      return false;
    if (Holder(Context.getCanonicalTagType(Class)))
      return true;
    for (const FieldDecl *Field : Class->getDefinition()->fields())
      if (Named(Field) || Holder(Field->getType()))
        return true;
    return false;
  };
  llvm::SmallVector<const Stmt *, 64> Work;
  switch (Kind) {
  case ERootKind::Function:
  case ERootKind::Lambda: {
    const auto *Function = dyn_cast_or_null<FunctionDecl>(Owner);
    if (!Function)
      return true;
    if (Named(Function) || llvm::any_of(Function->parameters(), Named) ||
        llvm::any_of(Function->parameters(), [&](const ParmVarDecl *Each) {
          return Holder(Each->getType());
        }))
      return true;
    if (const auto *Method = dyn_cast<CXXMethodDecl>(Function)) {
      if ((isa<CXXConstructorDecl, CXXDestructorDecl>(Method) ||
           Method->isCopyAssignmentOperator() ||
           Method->isMoveAssignmentOperator()) &&
          Holds(Method->getParent()))
        return true;
      if (const auto *Constructor = dyn_cast<CXXConstructorDecl>(Method))
        for (const CXXCtorInitializer *Init : Constructor->inits()) {
          if (Named(Init->getMember()))
            return true;
          Work.push_back(Init->getInit());
        }
      // A closure's capture of a name of its maker.
      if (Method->getParent()->isLambda()) {
        llvm::DenseMap<const ValueDecl *, FieldDecl *> Captures;
        FieldDecl *ThisField = nullptr;
        Method->getParent()->getCaptureFields(Captures, ThisField);
        for (const auto &[Variable, Field] : Captures) {
          if (Named(Variable) || Named(Field) ||
              (Variable && Holder(Variable->getType())))
            return true;
          const auto *Local = dyn_cast_or_null<VarDecl>(Variable);
          const Expr *Init = Local ? Local->getInit() : nullptr;
          // (A capture of an iterator of a name.)
          if (localIteratorNameOf(Init, Context, nullptr))
            return true;
          for (int Steps = 0; Init && Steps < 8; ++Steps) {
            Init = Init->IgnoreParenImpCasts();
            if (const auto *Unary = dyn_cast<UnaryOperator>(Init)) {
              Init = Unary->getSubExpr();
              continue;
            }
            break;
          }
          if (const auto *Member = dyn_cast_or_null<MemberExpr>(Init);
              Member && Named(Member->getMemberDecl()))
            return true;
          // (A local pointer the maker points only to null or to one member
          // declared so, captured by reference: localUses.)
          if (const auto *Maker =
                  Local && Field && Field->getType()->isReferenceType()
                      ? dyn_cast_or_null<FunctionDecl>(Local->getParentFunctionOrMethod())
                      : nullptr;
              Maker && localStoredMemberOf(Local, Maker->getBody(), Context))
            return true;
        }
        // A parameter of a closure that runs in place given a name.
        llvm::SmallVector<
            std::pair<const ParmVarDecl *, std::pair<const NamedDecl *, bool>>,
            2>
            Given;
        localClosureParameterNames(Method, Context, Given);
        if (!Given.empty())
          return true;
      }
    }
    Work.push_back(Function->getBody());
    break;
  }
  case ERootKind::VariableInitializer: {
    const auto *Variable = dyn_cast_or_null<VarDecl>(Owner);
    if (!Variable || Named(Variable) || Holder(Variable->getType()))
      return true;
    Work.push_back(Variable->getInit());
    break;
  }
  case ERootKind::DefaultArgument:
  case ERootKind::DefaultInitializer: {
    const auto *Declared = dyn_cast_or_null<ValueDecl>(Owner);
    if (!Declared || Named(Declared) || Holder(Declared->getType()))
      return true;
    if (isa<FieldDecl>(Declared) &&
        Holds(dyn_cast<CXXRecordDecl>(Declared->getDeclContext())))
      return true;
    Work.push_back(Default);
    break;
  }
  case ERootKind::Block: {
    const auto *Block = dyn_cast_or_null<BlockDecl>(Owner);
    if (!Block)
      return true;
    for (const BlockDecl::Capture &Capture : Block->captures())
      if (Named(Capture.getVariable()) ||
          (Capture.getVariable() && Holder(Capture.getVariable()->getType())))
        return true;
    Work.push_back(Block->getBody());
    break;
  }
  case ERootKind::ObjCMethod: {
    const auto *Method = dyn_cast_or_null<ObjCMethodDecl>(Owner);
    if (!Method)
      return true;
    if (const ObjCInterfaceDecl *Class = Method->getClassInterface())
      for (const ObjCIvarDecl *Ivar = Class->all_declared_ivar_begin(); Ivar;
           Ivar = Ivar->getNextIvar())
        if (Named(Ivar) || Holder(Ivar->getType()))
          return true;
    Work.push_back(Method->getBody());
    break;
  }
  }
  // A callee by its declaration: declared so; a phase function given a
  // holder or a collection; a holder's member function; a parameter of a
  // holder's type (through a pointer for what ends, makes again or writes
  // bytes).
  auto calleeJudged = [&](const FunctionDecl *Callee) {
    // (Also a closure that runs in place giving a name; a function that
    // unlinks an entry it is given: the chain of DMibUnlinksEntry.)
    if (Named(Callee) ||
        localClosureResultName(dyn_cast<CXXMethodDecl>(Callee), Context) ||
        localUnlinksAnyEntry(Callee))
      return true;
    if (contextPhases(Callee))
      for (const ParmVarDecl *Parameter : Callee->parameters()) {
        llvm::SmallVector<const FieldDecl *, 2> Members;
        if (localPhaseParameterJudged(Parameter, Context, Members))
          return true;
      }
    const bool bThroughPointer =
        localBytesFunction(Callee) ||
        placementOfCallee(Callee) != EPlacement::None;
    if (const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
        Method && Holder(Context.getCanonicalTagType(Method->getParent()), true))
      return true;
    for (const ParmVarDecl *Parameter : Callee->parameters())
      if (Holder(Parameter->getType(), bThroughPointer))
        return true;
    return false;
  };
  // Every expression and declaration the root's code is written with,
  // implicit ones included (what a default argument or a default member
  // initializer gives where it is used, the source of an opaque value).
  llvm::SmallPtrSet<const Stmt *, 16> Sources;
  while (!Work.empty()) {
    const Stmt *Each = Work.pop_back_val();
    if (!Each)
      continue;
    if (const auto *Declared = dyn_cast<DeclStmt>(Each))
      for (const Decl *One : Declared->decls())
        if (const auto *Variable = dyn_cast<VarDecl>(One)) {
          if (Named(Variable) || Holder(Variable->getType()))
            return true;
          Work.push_back(Variable->getInit());
        }
    if (const auto *E = dyn_cast<Expr>(Each)) {
      if (Holder(E->getType()))
        return true;
      if (const auto *Ref = dyn_cast<DeclRefExpr>(E); Ref && Named(Ref->getDecl()))
        return true;
      if (const auto *Member = dyn_cast<MemberExpr>(E);
          Member && Named(Member->getMemberDecl()))
        return true;
      if (const auto *Ivar = dyn_cast<ObjCIvarRefExpr>(E);
          Ivar && Named(Ivar->getDecl()))
        return true;
      // (What an opaque value stands for is reached from each of its uses: a
      // co_await's has three; each expression once.)
      if (const auto *Argument = dyn_cast<CXXDefaultArgExpr>(E);
          Argument && Sources.insert(Argument->getExpr()).second)
        Work.push_back(Argument->getExpr());
      if (const auto *Initializer = dyn_cast<CXXDefaultInitExpr>(E);
          Initializer && Sources.insert(Initializer->getExpr()).second)
        Work.push_back(Initializer->getExpr());
      if (const auto *Opaque = dyn_cast<OpaqueValueExpr>(E);
          Opaque && Opaque->getSourceExpr() &&
          Sources.insert(Opaque->getSourceExpr()).second)
        Work.push_back(Opaque->getSourceExpr());
      if (const auto *New = dyn_cast<CXXNewExpr>(E);
          New && Holder(New->getAllocatedType(), true))
        return true;
      if (const auto *Delete = dyn_cast<CXXDeleteExpr>(E);
          Delete && Holder(Delete->getDestroyedType(), true))
        return true;
      // A cast: of a holder's address (not a read of a value, a decay or an
      // arithmetic conversion, which convert no address); an explicit one
      // taking const away from a collection.
      if (const auto *Cast = dyn_cast<CastExpr>(E);
          Cast && Cast->getCastKind() != CK_LValueToRValue &&
          Cast->getCastKind() != CK_FunctionToPointerDecay &&
          Cast->getCastKind() != CK_ArrayToPointerDecay &&
          Cast->getCastKind() != CK_IntegralCast &&
          Cast->getCastKind() != CK_IntegralToBoolean &&
          Cast->getCastKind() != CK_FloatingCast &&
          Cast->getCastKind() != CK_BuiltinFnToFnPtr) {
        if (Holder(Cast->getSubExpr()->getType(), true))
          return true;
        auto Designated = [](QualType Type) {
          Type = Type.getNonReferenceType();
          return Type->isPointerType() ? Type->getPointeeType() : Type;
        };
        const QualType From = Designated(Cast->getSubExpr()->getType());
        const QualType To = Designated(Cast->getType());
        // (Or an explicit one making a changeable collection of a pointer to
        // no class.)
        if (isa<ExplicitCastExpr>(Cast) && Cast->getType()->isPointerType() &&
            Cast->getSubExpr()->getType()->isPointerType() &&
            localConstCastAwayWritten(Cast->getSubExpr()) &&
            !From->getAsCXXRecordDecl() && !To.isConstQualified() &&
            localCollectionClass(To->getAsCXXRecordDecl(), Context))
          return true;
        if (isa<ExplicitCastExpr>(Cast) && From.isConstQualified() &&
            !To.isConstQualified())
          for (const QualType Type : {From, To})
            if (const auto *Class = Type->getAsCXXRecordDecl()) {
              const auto [Container, Element] = localAnnotatedContainer(Class);
              if (isListedContainer(Type, Context) ||
                  (Container == Class && Element != LocalNoElement))
                return true;
            }
      }
      const FunctionDecl *Callee = nullptr;
      if (const auto *Call = dyn_cast<CallExpr>(E))
        Callee = Call->getDirectCallee();
      else if (const auto *Construct = dyn_cast<CXXConstructExpr>(E))
        Callee = Construct->getConstructor();
      if (Callee) {
        // (By the callee's declaration, once per callee.)
        const auto [Known, bNew] =
            astCache<CLocalHeld>(Context).Callee.try_emplace(Callee, false);
        if (bNew)
          Known->second = calleeJudged(Callee);
        if (Known->second)
          return true;
        const bool bThroughPointer =
            localBytesFunction(Callee) ||
            placementOfCallee(Callee) != EPlacement::None;
        if (bThroughPointer)
          if (const auto *Call = dyn_cast<CallExpr>(E))
            for (const Expr *Given : Call->arguments())
              if (Holder(Given->IgnoreParenImpCasts()->getType(), true))
                return true;
        // A virtual function called on an object of a known class: the
        // overrider the call is made to there.
        if (const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
            Method && Method->isVirtual())
          if (const auto *Call = dyn_cast<CXXMemberCallExpr>(E))
            if (const Expr *Object = Call->getImplicitObjectArgument()) {
              QualType Type = Object->getType();
              if (Type->isPointerType())
                Type = Type->getPointeeType();
              if (const auto *Class = Type->getAsCXXRecordDecl();
                  Class && Class->hasDefinition())
                if (const CXXMethodDecl *Overrider =
                        Method->getCorrespondingMethodInClass(
                            Class->getDefinition()))
                  if (Named(Overrider))
                    return true;
            }
      }
    }
    for (const Stmt *Child : childrenOnce(Each))
      Work.push_back(Child);
  }
  return false;
}

bool localRootJudged(const CFunctionIR &IR, ASTContext &Context,
                     const llvm::BitVector *Kept) {
  // A NAME: a declaration carrying DMibActorEntries (a member, a parameter,
  // a variable, a function for its result), or a member a pointer is
  // declared to be cleared with (DMibActorEntryCleared).
  auto Named = [&](const Decl *Declared) {
    return localNamed(Declared, Context);
  };
  if (const auto *Function = dyn_cast_or_null<FunctionDecl>(IR.Owner)) {
    if (Named(Function) || llvm::any_of(Function->parameters(), Named))
      return true;
    // A closure's capture of a name of its maker: a variable declared so,
    // or one made from a member declared so (the names localUses gives a
    // closure that runs in place).
    if (const auto *Method = dyn_cast<CXXMethodDecl>(Function);
        Method && Method->getParent()->isLambda()) {
      llvm::DenseMap<const ValueDecl *, FieldDecl *> Captures;
      FieldDecl *ThisField = nullptr;
      Method->getParent()->getCaptureFields(Captures, ThisField);
      for (const auto &[Variable, Field] : Captures) {
        if (Named(Variable) || Named(Field))
          return true;
        const auto *Local = dyn_cast_or_null<VarDecl>(Variable);
        const Expr *Init = Local ? Local->getInit() : nullptr;
        // (A capture of an iterator of a name.)
        if (localIteratorNameOf(Init, Context, nullptr))
          return true;
        for (int Steps = 0; Init && Steps < 8; ++Steps) {
          Init = Init->IgnoreParenImpCasts();
          if (const auto *Unary = dyn_cast<UnaryOperator>(Init)) {
            Init = Unary->getSubExpr();
            continue;
          }
          break;
        }
        if (const auto *Member = dyn_cast_or_null<MemberExpr>(Init);
            Member && Named(Member->getMemberDecl()))
          return true;
        // (A local pointer the maker points only to null or to one member
        // declared so, captured by reference: localUses.)
        if (const auto *Maker =
                Local && Field && Field->getType()->isReferenceType()
                    ? dyn_cast_or_null<FunctionDecl>(Local->getParentFunctionOrMethod())
                    : nullptr;
            Maker && localStoredMemberOf(Local, Maker->getBody(), Context))
          return true;
      }
      // A parameter of a closure that runs in place given a name.
      llvm::SmallVector<
          std::pair<const ParmVarDecl *, std::pair<const NamedDecl *, bool>>,
          2>
          Given;
      localClosureParameterNames(Method, Context, Given);
      if (!Given.empty())
        return true;
    }
  }
  // (A default argument's root: what it gives its parameter.)
  if (const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(IR.Owner);
      Parameter && localHolderType(Parameter->getType(), Context, false))
    return true;
  // A place whose anchor or a member on its path is a name.
  for (const CPlace &Place : IR.Places) {
    if (Named(Place.anchorDecl()))
      return true;
    for (const CStep &Step : Place.Path)
      if (Named(Step.Declaration))
        return true;
  }
  for (unsigned Block = 0; Block < IR.Blocks.size(); ++Block) {
    if (Kept && !Kept->test(Block))
      continue;
    for (const CInstruction &Made : IR.Blocks[Block].Instructions) {
      // A member named on a register, a function declared so called, a
      // closure that runs in place giving a name.
      if (Named(Made.Declaration) ||
          localClosureResultName(
              dyn_cast_or_null<CXXMethodDecl>(Made.Declaration), Context))
        return true;
      const auto *Callee = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
      // A function that unlinks an entry it is given (the chain of
      // DMibUnlinksEntry).
      if (Callee && localUnlinksAnyEntry(Callee))
        return true;
      // A holder or a collection given to a phase function's parameter (D6).
      if (Callee && contextPhases(Callee))
        for (const ParmVarDecl *Parameter : Callee->parameters()) {
          llvm::SmallVector<const FieldDecl *, 2> Members;
          if (localPhaseParameterJudged(Parameter, Context, Members))
            return true;
        }
      // A pointer to no class made a changeable collection.
      if (const auto *Cast = dyn_cast_or_null<CastExpr>(Made.Source);
          Made.Op == EOp::Pointer &&
          static_cast<EPointer>(Made.Kind) == EPointer::Bits && Cast &&
          localConstCastAwayWritten(Cast->getSubExpr()) &&
          Cast->getType()->isPointerType() &&
          !Cast->getType()->getPointeeType().isConstQualified() &&
          Cast->getSubExpr()->getType()->isPointerType() &&
          !Cast->getSubExpr()->getType()->getPointeeType()->getAsCXXRecordDecl() &&
          localCollectionClass(
              Cast->getType()->getPointeeType()->getAsCXXRecordDecl(), Context))
        return true;
      // A cast taking const away from a collection's type.
      if (Made.Op == EOp::Pointer &&
          static_cast<EPointer>(Made.Kind) == EPointer::Unconst &&
          !Made.ObjectType.isNull())
        if (const QualType Type = Made.ObjectType.getNonReferenceType();
            const auto *Class = Type->getAsCXXRecordDecl()) {
          const auto [Container, Element] = localAnnotatedContainer(Class);
          if (isListedContainer(Type, Context) ||
              (Container == Class && Element != LocalNoElement))
            return true;
        }
      // HOLDERS: what an operation acts on, by every type it is written
      // with (what it is given, what it is called on, what it makes or
      // ends); a class with a virtual destructor a holder derives from where
      // what is ended, converted, made again or written as bytes is reached
      // through a pointer.
      const bool bThroughPointer =
          Made.Op == EOp::EndLife || Made.Op == EOp::Pointer ||
          (Callee && (localBytesFunction(Callee) ||
                      placementOfCallee(Callee) != EPlacement::None)) ||
          isa_and_nonnull<CXXNewExpr>(Made.Source);
      auto Holder = [&](QualType Type) {
        return localHolderType(Type, Context, bThroughPointer);
      };
      if (Callee) {
        if (const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
            Method && Holder(Context.getCanonicalTagType(Method->getParent())))
          return true;
        for (const ParmVarDecl *Parameter : Callee->parameters())
          if (Holder(Parameter->getType()))
            return true;
      }
      if (!Made.ObjectType.isNull() && Holder(Made.ObjectType))
        return true;
      if (const auto *Written = dyn_cast_or_null<Expr>(Made.Source)) {
        if (Holder(Written->getType()))
          return true;
        if (const auto *New = dyn_cast<CXXNewExpr>(Written);
            New && Holder(New->getAllocatedType()))
          return true;
        if (const auto *Delete = dyn_cast<CXXDeleteExpr>(Written);
            Delete && Holder(Delete->getDestroyedType()))
          return true;
        if (const auto *Cast = dyn_cast<CastExpr>(Written);
            Cast && Holder(Cast->getSubExpr()->getType()))
          return true;
        if (const CMemberCall Call = memberCallOf(Written, true)) {
          if (const CXXMethodDecl *Method = Call.getMethodDecl();
              Method &&
              Holder(Context.getCanonicalTagType(Method->getParent())))
            return true;
          if (const Expr *Object = Call.getImplicitObjectArgument();
              Object && Holder(Object->getType()))
            return true;
        }
      }
      for (const Stmt *Each : Made.OperandSources)
        if (const auto *Given = dyn_cast_or_null<Expr>(Each);
            Given && Holder(Given->getType()))
          return true;
    }
  }
  return false;
}

/// Whether an instruction of operation \p Op gives the register it makes the
/// object its target place is stepped from (the use switch of localUses
/// follows a view into it): the closed list of the operations.
static bool localStepsFromTarget(EOp Op) {
  switch (Op) {
  case EOp::Field:
  case EOp::Base:
  case EOp::Element:
  case EOp::Deref:
  case EOp::Addr:
    return true;
  case EOp::Load:
  case EOp::Store:
  case EOp::Call:
  case EOp::Construct:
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

void CVerification::localUses() {
  LocalFound.emplace();
  if (llvm::none_of(Rows, [](const CRow &Row) {
        return Row.Annotation == EAnnotation::LocalEntries;
      }))
    return;
  // Only a root that names something the rule judges, by its code as
  // written and by its IR (the same questions CFlowEngine::rowsOf and
  // CFlowEngine::solveNeeded ask for the rule: a root they don't ask for is
  // neither lowered, solved nor verified for it).
  if (!localRootWritten(IR.Kind, IR.Owner, IR.Key, Context) ||
      !localRootJudged(IR, Context, nullptr))
    return;
  // A defaulted or implicit copy or move constructor or assignment has no
  // body of its own: what it does is the operation that calls it (judged at
  // the call, memberwise).
  if (const auto *Method = dyn_cast_or_null<CXXMethodDecl>(IR.Owner);
      Method && !Method->getParent()->isLambda() &&
      (Method->isDefaulted() || Method->isImplicit()) &&
      (Method->isCopyAssignmentOperator() ||
       Method->isMoveAssignmentOperator() ||
       (isa<CXXConstructorDecl>(Method) &&
        cast<CXXConstructorDecl>(Method)->isCopyOrMoveConstructor())))
    return;
  const CLocalEntriesConfig Config =
      LocalConfig ? *LocalConfig : CLocalEntriesConfig();
  const SourceManager &SM = Context.getSourceManager();
  // (The trace: the lines of the root's function, for the classification.)
  if (localTracing())
    if (const auto *Function = dyn_cast_or_null<FunctionDecl>(IR.Owner);
        Function && Function->doesThisDeclarationHaveABody()) {
      const SourceRange Range = Function->getSourceRange();
      llvm::outs() << "names-function "
                   << SM.getExpansionLoc(Range.getBegin()).printToString(SM)
                   << " " << SM.getExpansionLineNumber(Range.getEnd()) << " "
                   << Function->getQualifiedNameAsString()
                   << (Function->getTemplateInstantiationPattern()
                           ? " instantiation"
                           : "")
                   << "\n";
    }
  auto Trace = [&](const Stmt *At, const std::string &What) {
    if (!localTracing() || !At)
      return;
    llvm::outs() << "names-trace "
                 << SM.getExpansionLoc(At->getBeginLoc()).printToString(SM)
                 << " " << What << "\n";
  };

  // A closure that runs only within the function it is made in (D2): its
  // captures of a name of that function (a local reference or pointer made
  // from an annotated member of `this`, an init-capture of one, a variable
  // declared DMibActorEntries) are that name here.
  llvm::DenseMap<const Decl *, std::pair<const NamedDecl *, ELocalRoot>>
      CapturedNames;
  // Of those parameters, the ones given an iterator of the name: the
  // parameter is that iterator.
  llvm::SmallPtrSet<const ParmVarDecl *, 2> IteratorParameters;
  // Of those captures, the ones of an iterator of the name (by reference or
  // by copy: the captured variable and the closure's member): the capture is
  // that iterator.
  llvm::SmallPtrSet<const Decl *, 4> IteratorCaptures;
  // (Of any closure: the captured variables made from `this` by members
  // held by value, the maker's object.)
  if (const auto *Call = dyn_cast_or_null<CXXMethodDecl>(IR.Owner);
      Call && Call->getParent()->isLambda()) {
    llvm::DenseMap<const ValueDecl *, FieldDecl *> Captures;
    FieldDecl *ThisField = nullptr;
    Call->getParent()->getCaptureFields(Captures, ThisField);
    for (const auto &[Variable, Field] : Captures) {
      if (localMadeFromThis(dyn_cast_or_null<VarDecl>(Variable), &Context))
        LocalCapturedRoots[Variable] = ELocalRoot::This;
    }
  }
  if (const auto *Call = dyn_cast_or_null<CXXMethodDecl>(IR.Owner);
      Call && Call->getParent()->isLambda()) {
    const bool bInPlace = closureInPlace(Call->getParent(), Context);
    llvm::DenseMap<const ValueDecl *, FieldDecl *> Captures;
    FieldDecl *ThisField = nullptr;
    Call->getParent()->getCaptureFields(Captures, ThisField);
    for (const auto &[Variable, Field] : Captures) {
      if (!Field || !Variable ||
          (!Field->getType()->isReferenceType() &&
           !Field->getType()->isPointerType()))
        continue;
      // A variable declared DMibActorEntries is that name in any closure
      // (the capture's variable carries the declaration, D3); of the maker's
      // object only in a closure in place (D5: what a capture that leaves
      // designates is any object).
      if (localEntriesPhases(Variable)) {
        const auto Found = LocalCapturedRoots.find(Variable);
        const ELocalRoot Root = bInPlace && Found != LocalCapturedRoots.end()
                                    ? Found->second
                                    : ELocalRoot::Other;
        CapturedNames[Field] = {Variable, Root};
        CapturedNames[Variable] = {Variable, Root};
        continue;
      }
      if (!bInPlace)
        continue;
      const auto *Local = dyn_cast<VarDecl>(Variable);
      const Expr *Init = Local ? Local->getInit() : nullptr;
      for (int Steps = 0; Init && Steps < 8; ++Steps) {
        Init = Init->IgnoreParenImpCasts();
        if (const auto *Address = dyn_cast<UnaryOperator>(Init);
            Address && Address->getOpcode() == UO_AddrOf) {
          Init = Address->getSubExpr();
          continue;
        }
        break;
      }
      const auto *Named = dyn_cast_or_null<MemberExpr>(Init);
      const auto *Member =
          Named ? dyn_cast<FieldDecl>(Named->getMemberDecl()) : nullptr;
      if (Member && localEntriesPhases(Member) &&
          isa<CXXThisExpr>(Named->getBase()->IgnoreParenImpCasts()) &&
          (Local->getType()->isReferenceType() || Local->isInitCapture() ||
           Local->getType().isConstQualified() ||
           (Local->getType()->isPointerType() &&
            localMadeFromThis(Local, &Context))))
      {
        CapturedNames[Field] = {Member, ELocalRoot::This};
        CapturedNames[Variable] = {Member, ELocalRoot::This};
        continue;
      }
      // A local pointer of the maker captured by reference that the maker
      // points elsewhere, only ever to null or to the address of one
      // annotated member: that member's name here (D2: the closure reads the
      // value the maker's stores put there), of the own object when each is
      // `this`'s, else of any object. (Stated limit: the store's order
      // against the closure's calls isn't looked at.)
      const auto *Maker =
          Local ? dyn_cast_or_null<FunctionDecl>(
                      Local->getParentFunctionOrMethod())
                : nullptr;
      if (Field->getType()->isReferenceType() && Maker)
        if (const auto Stored =
                localStoredMemberOf(Local, Maker->getBody(), Context)) {
          const ELocalRoot Root =
              Stored->second ? ELocalRoot::This : ELocalRoot::Other;
          CapturedNames[Field] = {Stored->first, Root};
          CapturedNames[Variable] = {Stored->first, Root};
        }
    }
    // A parameter of a closure that runs in place is a local alias of what
    // each call gives it (D2): a name given at a call is that name here, of
    // the maker's object when every call gives one of `this`. (A parameter
    // declared DMibActorEntries is a name of its own.)
    llvm::SmallVector<
        std::pair<const ParmVarDecl *, std::pair<const NamedDecl *, bool>>, 2>
        Given;
    if (bInPlace)
      localClosureParameterNames(Call, Context, Given, &Config,
                                 &IteratorParameters);
    for (const auto &[Parameter, Name] : Given)
      CapturedNames[Parameter] = {Name.first, Name.second ? ELocalRoot::This
                                                          : ELocalRoot::Other};
    // A capture of an iterator of a name (D2, as a parameter given one): by
    // reference or by copy, it is that iterator in the closure's body.
    const FunctionDecl *Maker = nullptr;
    const Stmt *MakerBody = nullptr;
    if (const LambdaExpr *Lambda =
            bInPlace ? localLambdaOf(Call->getParent(), Maker, MakerBody,
                                     Context)
                     : nullptr)
      for (const auto &[Capture, Init] :
           llvm::zip(Lambda->captures(), Lambda->capture_inits())) {
        if (!Capture.capturesVariable() || !Init)
          continue;
        const ValueDecl *Variable = Capture.getCapturedVar();
        const auto Found = Captures.find(Variable);
        if (Found == Captures.end() || !Found->second ||
            CapturedNames.contains(Variable) || localEntriesPhases(Variable))
          continue;
        if (const auto Name = localIteratorNameOf(Init, Context, &Config)) {
          const std::pair<const NamedDecl *, ELocalRoot> Iterator = {
              Name->first,
              Name->second ? ELocalRoot::This : ELocalRoot::Other};
          CapturedNames[Found->second] = Iterator;
          CapturedNames[Variable] = Iterator;
          IteratorCaptures.insert(Found->second);
          IteratorCaptures.insert(Variable);
        }
      }
  }

  // THE PLACES FOLLOWED: the locals and temporaries of the body (whole
  // objects) and the captures of the closures called where they are made;
  // a local declared DMibActorEntries is a name of its own.
  llvm::DenseSet<unsigned> InPlaceClosures;
  for (const CBlock &Block : IR.Blocks)
    for (const CInstruction &Each : Block.Instructions) {
      if (Each.Op == EOp::MkClosure &&
          static_cast<EClosure>(Each.Kind) != EClosure::Leaves &&
          Each.Target.Kind == EOperand::Place)
        InPlaceClosures.insert(Each.Target.Id);
    }
  // Each load of a place, where it is (block, index) and its result.
  llvm::DenseMap<unsigned, llvm::SmallVector<std::array<unsigned, 3>, 2>>
      LoadsAt;
  for (unsigned iBlock = 0; iBlock < IR.Blocks.size(); ++iBlock)
    for (unsigned iMade = 0; iMade < IR.Blocks[iBlock].Instructions.size();
         ++iMade)
      if (const CInstruction &Each = IR.Blocks[iBlock].Instructions[iMade];
          Each.Op == EOp::Load && Each.Target.Kind == EOperand::Place &&
          Each.Result)
        LoadsAt[Each.Target.Id].push_back({iBlock, iMade, Each.Result});
  auto Followed = [&](const COperand &Into) {
    if (Into.Kind != EOperand::Place && Into.Kind != EOperand::Object &&
        Into.Kind != EOperand::Address)
      return false;
    const CPlace &Place = Solver.place(Into.Id);
    if (Place.Path.empty()) {
      if (Place.Root == ERoot::Temporary)
        return true;
      if (Place.Root != ERoot::Local)
        return false;
      return !localEntriesPhases(Place.anchorDecl());
    }
    const int Up = Solver.parentOf(Into.Id);
    return Place.Path.size() == 1 && Place.Path[0].Kind == EStep::Field &&
           Up >= 0 && InPlaceClosures.contains(static_cast<unsigned>(Up));
  };

  struct CWork {
    unsigned Block, Index, Position;
    CLocalView View;
    /// The operand designates a variable holding the view (a pointer, an
    /// entry, a key), not the view's value.
    bool bSlot = false;
  };
  std::vector<CWork> Work;
  llvm::DenseMap<unsigned, llvm::SmallVector<CLocalView, 1>> RegisterViews,
      SlotRegisters, PlaceViews;
  auto AddRegister = [&](unsigned Register, const CLocalView &View) {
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
  // A register designating a variable that holds the view.
  auto AddSlotRegister = [&](unsigned Register, const CLocalView &View) {
    if (!Register)
      return;
    auto &Views = SlotRegisters[Register];
    if (llvm::is_contained(Views, View))
      return;
    Views.push_back(View);
    if (const auto Found = RegisterUses.find(Register);
        Found != RegisterUses.end())
      for (const CUse &Use : Found->second)
        Work.push_back({Use.Block, Use.Index, Use.Operand, View, true});
  };
  // What a place followed holds: a handle object (its uses are the
  // handle's), or a variable holding a pointer, an entry or a key (its
  // loads give it; any other use of the variable is judged as one).
  // Of a variable holding a view: the stores that put each view there, and
  // the variables a view was put into otherwise.
  llvm::DenseMap<unsigned,
                 llvm::SmallVector<std::pair<CLocalView, const CInstruction *>, 2>>
      ViewStores;
  llvm::DenseSet<unsigned> ViewsUnfiltered;
  // Whether a store that put \p View into \p Place reaches the load at
  // (\p Block, \p Index): the forward view follows the variable's value.
  auto StoredReaches = [&](unsigned Place, const CLocalView &View,
                           unsigned Block, unsigned Index) {
    if (ViewsUnfiltered.contains(Place))
      return true;
    // (A variable whose address is used otherwise than to load or store it,
    // captured by reference or given away: what is stored into it later can
    // be read through that address at any time.)
    if (const auto Found = Uses.find(Place); Found != Uses.end())
      for (const CUse &Use : Found->second) {
        const CInstruction &At = IR.Blocks[Use.Block].Instructions[Use.Index];
        const bool bPlain =
            ((At.Op == EOp::Load || At.Op == EOp::Store) &&
             At.Target.Kind == EOperand::Place && At.Target.Id == Place &&
             Use.Operand == TargetOperand) ||
            At.Op == EOp::Decl || At.Op == EOp::InitDone ||
            At.Op == EOp::EndLife || At.Op == EOp::Ends ||
            At.Op == EOp::Unwound || At.Op == EOp::Point;
        if (!bPlain) {
          ViewsUnfiltered.insert(Place);
          return true;
        }
      }
    llvm::SmallVector<const CInstruction *, 4> Reaching;
    reachingStores(Place, {Block, Index}, Reaching);
    if (UntrackedPlaces.contains(Place) || Reaching.empty() ||
        llvm::is_contained(Reaching, ReachingEntry) ||
        llvm::is_contained(Reaching, ReachingAll))
      return true;
    return llvm::any_of(ViewStores.lookup(Place), [&](const auto &Each) {
      return Each.first == View && llvm::is_contained(Reaching, Each.second);
    });
  };
  // Of a handle (an iterator, a view object, held by value): a whole
  // assignment of it (its copy or move assignment operator called on it)
  // replaces what it held, so a view of it reaches a use only on a way back
  // from the use that meets no such assignment, or one that put that view
  // there (localIteratorNameOf's "never assigned a whole new value", as a
  // re-pointed pointer's stores). (The uses each view was given, once.)
  llvm::DenseMap<unsigned, llvm::SmallVector<std::pair<CLocalView, CUse>, 4>>
      HandleUsesGiven;
  auto WholeAssignment = [&](const CInstruction &Made, unsigned Place) {
    const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Made.Declaration);
    return Made.Op == EOp::Call && Method &&
           (Method->isCopyAssignmentOperator() ||
            Method->isMoveAssignmentOperator()) &&
           !Made.Operands.empty() &&
           (Made.Operands[0].Kind == EOperand::Place ||
            Made.Operands[0].Kind == EOperand::Object) &&
           Made.Operands[0].Id == Place;
  };
  auto HandleReaches = [&](unsigned Place, const CLocalView &View,
                           const CUse &Use) {
    // Back from the use: true when a way meets the entry, or an assignment
    // that put the view, before any other assignment of the handle.
    llvm::SmallVector<std::pair<unsigned, unsigned>, 8> Back{
        {Use.Block, Use.Index}};
    llvm::DenseSet<unsigned> Searched;
    while (!Back.empty()) {
      const auto [Block, Limit] = Back.pop_back_val();
      bool bEnded = false;
      for (unsigned I = Limit; I-- > 0;) {
        const CInstruction &Made = IR.Blocks[Block].Instructions[I];
        if (!WholeAssignment(Made, Place))
          continue;
        const auto &Stores = ViewStores.lookup(Place);
        if (llvm::is_contained(Stores, std::make_pair(View, &Made)))
          return true;
        bEnded = true;
        break;
      }
      if (bEnded)
        continue;
      if (Block == 0)
        return true;
      bool bPredecessor = false;
      for (unsigned Other = 0; Other < IR.Blocks.size(); ++Other)
        for (const CEdge &Edge : IR.Blocks[Other].Successors)
          if (Edge.Block == Block) {
            bPredecessor = true;
            if (Searched.insert(Other).second)
              Back.push_back(
                  {Other, static_cast<unsigned>(
                              IR.Blocks[Other].Instructions.size())});
          }
      if (!bPredecessor)
        return true;
    }
    return false;
  };
  auto AddPlace = [&](unsigned Place, const CLocalView &View,
                      const CInstruction *By = nullptr) {
    auto &Views = PlaceViews[Place];
    const bool bNew = !llvm::is_contained(Views, View);
    // (The store that put the view into a variable: a load gets it only
    // where such a store reaches it; a variable pointed elsewhere before the
    // load holds what that store put there. A view put there by anything
    // else reaches every load.)
    bool bNewStore = false;
    if (By) {
      auto &Stores = ViewStores[Place];
      if (!llvm::is_contained(Stores, std::make_pair(View, By))) {
        Stores.push_back({View, By});
        bNewStore = true;
      }
    } else if (bNew)
      ViewsUnfiltered.insert(Place);
    if (!bNew && !bNewStore)
      return;
    if (bNew)
      Views.push_back(View);
    // (A variable of a pointer or reference type holds the view; an object
    // of any other type is the handle.)
    const QualType Type = Solver.placeType(Place);
    const bool bSlot = View.Kind != ELocalKind::Handle ||
                       (!Type.isNull() && (Type->isPointerType() ||
                                           Type->isReferenceType()));
    if (bSlot)
      for (const auto &[LoadBlock, LoadIndex, Loaded] : LoadsAt.lookup(Place))
        if (StoredReaches(Place, View, LoadBlock, LoadIndex))
          AddRegister(Loaded, View);
    // (A handle: each use the view reaches, once; a new assignment that
    // puts it there can reach more.)
    if (!bSlot) {
      if (const auto Found = Uses.find(Place); Found != Uses.end())
        for (const CUse &Use : Found->second) {
          auto &Given = HandleUsesGiven[Place];
          if (llvm::any_of(Given, [&](const auto &Each) {
                return Each.first == View && Each.second.Block == Use.Block &&
                       Each.second.Index == Use.Index &&
                       Each.second.Operand == Use.Operand;
              }) ||
              !HandleReaches(Place, View, Use))
            continue;
          Given.push_back({View, Use});
          Work.push_back({Use.Block, Use.Index, Use.Operand, View, bSlot});
        }
      return;
    }
    if (!bNew)
      return;
    if (const auto Found = Uses.find(Place); Found != Uses.end())
      for (const CUse &Use : Found->second)
        Work.push_back({Use.Block, Use.Index, Use.Operand, View, bSlot});
  };
  auto OperandAt = [](const CInstruction &Made, unsigned Position) {
    return Position < Made.OperandSources.size() &&
                   Made.OperandSources[Position]
               ? Made.OperandSources[Position]
               : Made.Source;
  };
  auto Record = [&](unsigned Block, unsigned Index, const Stmt *At,
                    const NamedDecl *Declared, const std::string &Text) {
    if (localDiscarded(At ? At : IR.Blocks[Block].Instructions[Index].Source,
                       Context))
      return;
    (*LocalFound)[{Block, Index}].push_back(
        {At, IR.Blocks[Block].Instructions[Index].Anchor, Declared, Text});
  };
  auto RootName = [](ELocalRoot Root) {
    switch (Root) {
    case ELocalRoot::This:
      return "this";
    case ELocalRoot::Received:
      return "received";
    case ELocalRoot::Own:
      return "own";
    case ELocalRoot::Other:
      return "other";
    }
    return "other";
  };
  // D6: what is given to a parameter of a function declared a phase
  // function must be the caller's own object: `this` and what it holds by
  // value (D5), the function's own storage, or a parameter of the caller's
  // own phase function.
  // (The arguments D6 judged as a followed name's use: not judged again
  // by their type at the call.)
  llvm::DenseSet<std::pair<const CInstruction *, unsigned>> D6Judged;
  auto OwnForPhaseCall = [&](ELocalRoot Root, const ValueDecl *Through) {
    if (Root == ELocalRoot::This || Root == ELocalRoot::Own)
      return true;
    const auto *Of = Through ? dyn_cast_or_null<FunctionDecl>(
                                   Through->getDeclContext())
                             : nullptr;
    return Root == ELocalRoot::Received && Of && contextPhases(Of);
  };
  auto Seed = [&](const Stmt *At, const CLocalView &View) {
    Trace(At, "use '" + View.Declared->getNameAsString() + "' root " +
                  RootName(View.Root));
  };
  // The collection's own type (of a pointer, a reference, an array, a
  // function's result: what it designates).
  auto CollectionOf = [](const NamedDecl *Declared) {
    QualType Type;
    if (const auto *Function = dyn_cast<FunctionDecl>(Declared))
      Type = Function->getReturnType();
    else if (const auto *Value = dyn_cast<ValueDecl>(Declared))
      Type = Value->getType();
    if (Type.isNull())
      return Type;
    Type = Type.getNonReferenceType();
    if (Type->isPointerType())
      Type = Type->getPointeeType();
    while (const ArrayType *Array = Type->getAsArrayTypeUnsafe())
      Type = Array->getElementType();
    return Type;
  };

  // THE SEEDS: where a collection is NAMED.
  // A place operand whose path names one: an annotated member (by value the
  // collection, a pointer or reference one the variable holding it), or
  // whose root is an annotated parameter or variable.
  auto PlaceOperand = [&](unsigned Block, unsigned Index, unsigned Position,
                          const COperand &Operand) {
    if (Operand.Kind != EOperand::Place && Operand.Kind != EOperand::Address &&
        Operand.Kind != EOperand::Object)
      return;
    const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
    const CPlace &Place = Solver.place(Operand.Id);
    const unsigned Bit = Position == TargetOperand ? ConstTargetBit
                         : Position < DiscardedResultBit ? Position
                                                          : ~0u;
    // (The const-view condition, where what is done with the view doesn't
    // tell it: what a cast converts.)
    // (A conversion of what isn't const by its own type is no const view,
    // whatever the formation of a local reference bound to it says: `void *p
    // = &rM;` of `auto &rM = mp_M;`.)
    bool bConstView =
        Bit != ~0u && Made.Op == EOp::Pointer && ((Made.ConstViews >> Bit) & 1);
    if (bConstView)
      if (const auto *Cast = dyn_cast_or_null<CastExpr>(Made.Source)) {
        QualType Converted = Cast->getSubExpr()->getType();
        if (Converted->isPointerType())
          Converted = Converted->getPointeeType();
        bConstView = Converted.getNonReferenceType().isConstQualified();
      }
    // A variable of the maker a closure captures by reference, a parameter
    // of a closure that runs in place: the name it is made from or given
    // (D2, D3); a reference designates the collection, a pointer variable
    // holds it.
    if ((Place.Root == ERoot::Captured ||
         ((Place.Root == ERoot::ParamReferent || Place.Root == ERoot::Local) &&
          isa_and_nonnull<ParmVarDecl>(Place.anchorDecl()))) &&
        Position != TargetOperand)
      if (const auto Found = CapturedNames.find(Place.anchorDecl());
          Found != CapturedNames.end()) {
        CLocalView View;
        View.Declared = Found->second.first;
        View.Phases = localEntriesPhases(View.Declared).value_or(0);
        View.Root = Found->second.second;
        // A parameter given an iterator of the name, a capture of one: the
        // iterator object.
        if (const auto *Parameter =
                dyn_cast_or_null<ParmVarDecl>(Place.anchorDecl());
            (Parameter && IteratorParameters.contains(Parameter)) ||
            IteratorCaptures.contains(Place.anchorDecl())) {
          if (!Place.Path.empty())
            return;
          View.Kind = ELocalKind::Handle;
          View.Receiver = EListReceiver::Iterator;
          Seed(OperandAt(Made, Position), View);
          Work.push_back({Block, Index, Position, View, false});
          return;
        }
        const auto *Variable = dyn_cast<ValueDecl>(Place.anchorDecl());
        const bool bSlotVariable =
            Variable && Variable->getType()->isPointerType();
        if (!Place.Path.empty() &&
            !(bSlotVariable && Place.Path.size() == 1 &&
              Place.Path[0].Kind == EStep::Deref))
          return;
        View.Kind = Operand.Kind == EOperand::Address || bSlotVariable
                        ? ELocalKind::Pointer
                        : ELocalKind::Object;
        if (bSlotVariable && !Place.Path.empty())
          View.Kind = Operand.Kind == EOperand::Address ? ELocalKind::Pointer
                                                        : ELocalKind::Object;
        Seed(OperandAt(Made, Position), View);
        Work.push_back({Block, Index, Position, View,
                        bSlotVariable && Place.Path.empty()});
        return;
      }
    // An iterator of a name the closure captured by copy: its member (D2).
    if (Place.Root == ERoot::This && Place.Path.size() == 1 &&
        Place.Path[0].Kind == EStep::Field && Position != TargetOperand &&
        IteratorCaptures.contains(Place.Path[0].Declaration)) {
      const auto &Iterator = CapturedNames.find(Place.Path[0].Declaration)->second;
      CLocalView View;
      View.Declared = Iterator.first;
      View.Phases = localEntriesPhases(View.Declared).value_or(0);
      View.Root = Iterator.second;
      View.Kind = ELocalKind::Handle;
      View.Receiver = EListReceiver::Iterator;
      Seed(OperandAt(Made, Position), View);
      Work.push_back({Block, Index, Position, View, false});
      return;
    }
    // Each named declaration on the path: the anchor (step -1) and each
    // member; the last one names it.
    const NamedDecl *Named = nullptr;
    size_t At = 0;
    if (anchorKindOf(Place.Root) == EAnchorKind::Declaration &&
        Place.Root != ERoot::Captured && Place.Root != ERoot::MakerObject &&
        Place.Root != ERoot::Synthetic)
      if (const auto *Anchor = dyn_cast_or_null<NamedDecl>(Place.anchorDecl());
          Anchor && !isa<FieldDecl>(Anchor) && localEntriesPhases(Anchor))
        Named = Anchor;
    bool bClearedOnly = false;
    for (size_t i = 0; i < Place.Path.size(); ++i)
      if (Place.Path[i].Kind == EStep::Field)
        if (const auto *Field =
                dyn_cast_or_null<FieldDecl>(Place.Path[i].Declaration);
            Field && (localEntriesPhases(Field) ||
                      !entryClearedPointers(Field).empty())) {
          Named = Field;
          At = i + 1;
          bClearedOnly = !localEntriesPhases(Field);
        }
    if (!Named)
      return;
    CLocalView View;
    View.Declared = Named;
    View.Phases = localEntriesPhases(Named).value_or(0);
    View.bClearedOnly = bClearedOnly;
    View.bConst = bConstView;
    const QualType Type = cast<ValueDecl>(Named)->getType();
    // Of a parameter declared so: what its caller gives; of a member, the
    // object it is named on.
    if (isa<FieldDecl>(Named)) {
      View.Root = localPlaceRoot(Place, At - 1, View.Through);
      View.Object = localObjectOf(OperandAt(Made, Position), Named);
    } else if (const auto *Parameter = dyn_cast<ParmVarDecl>(Named)) {
      View.Root = Type->isReferenceType() || Type->isPointerType()
                      ? (localInPlaceArgumentIsThis(Parameter, Context)
                             ? ELocalRoot::This
                             : ELocalRoot::Received)
                      : ELocalRoot::Own;
      View.Through = Parameter;
    } else {
      View.Root = Place.Root == ERoot::Local && !Type->isReferenceType() &&
                          !Type->isPointerType()
                      ? ELocalRoot::Own
                      : ELocalRoot::Other;
      // A local reference or pointer declared so, made from `this` (by
      // members held by value) and never pointed elsewhere: the own object.
      if (View.Root == ELocalRoot::Other &&
          localMadeFromThis(dyn_cast<VarDecl>(Named), &Context))
        View.Root = ELocalRoot::This;
    }
    // A pointer or a reference declared so: the variable holding it, its
    // pointee past the next step.
    bool bSlot = Type->isPointerType() ||
                 (Type->isReferenceType() && Place.Root != ERoot::ParamReferent);
    if (bSlot && At < Place.Path.size() &&
        Place.Path[At].Kind == EStep::Deref) {
      bSlot = false;
      ++At;
      if (isa<FieldDecl>(Named))
        View.Root = ELocalRoot::Other;
    }
    // Past the collection: an element of an array of them, a base of it, the
    // same collection; a data member of it, its representation.
    for (size_t i = At; i < Place.Path.size() && !bSlot; ++i)
      switch (Place.Path[i].Kind) {
      case EStep::Element:
      case EStep::Base:
        break;
      case EStep::Field:
      case EStep::Deref:
      case EStep::Any:
        if (!View.bConst && !View.bClearedOnly)
          Record(Block, Index, OperandAt(Made, Position), Named,
                 localWhat(Named, View.Phases) +
                     ", but a data member of it is named here, its "
                     "representation (names rule N1f)");
        return;
      }
    // (Of a load's, a store's or a call's own place, only its
    // representation is judged here: what is loaded, stored or made is
    // judged as the value it is. An instruction that steps from its place
    // (to a base, a member, an element, a pointee, an address: a derived to
    // base conversion of a view held in a local reference) gives a register
    // the view follows.)
    if (Position == TargetOperand && Made.Op != EOp::Construct &&
        !localStepsFromTarget(Made.Op))
      return;
    View.Kind = Operand.Kind == EOperand::Address ? ELocalKind::Pointer
                                                  : ELocalKind::Object;
    if (bSlot)
      View.Kind = ELocalKind::Pointer;
    Seed(OperandAt(Made, Position), View);
    Work.push_back({Block, Index, Position, View, bSlot});
  };
  for (unsigned Block = 0; Block < IR.Blocks.size(); ++Block)
    for (unsigned Index = 0; Index < IR.Blocks[Block].Instructions.size();
         ++Index) {
      const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
      for (unsigned k = 0; k < Made.Operands.size(); ++k)
        PlaceOperand(Block, Index, k, Made.Operands[k]);
      // What a construction makes in place (a member's construction in a
      // constructor, a placement); the representation named by the place
      // an instruction loads, stores or makes.
      PlaceOperand(Block, Index, TargetOperand, Made.Target);
      // (A load's or a store's place is its target: a load of a variable
      // holding a pointer declared so gives it.)
      if (Made.Op == EOp::Load && Made.Target.Kind == EOperand::Place &&
          !CapturedNames.empty()) {
        const CPlace &Place = Solver.place(Made.Target.Id);
        const Decl *Captured =
            Place.Root == ERoot::This && Place.Path.size() == 1 &&
                    Place.Path[0].Kind == EStep::Field
                ? Place.Path[0].Declaration
            : (Place.Root == ERoot::Captured ||
               (Place.Root == ERoot::Local &&
                isa_and_nonnull<ParmVarDecl>(Place.anchorDecl()))) &&
                    Place.Path.empty()
                ? Place.anchorDecl()
                : nullptr;
        if (Captured)
          if (const auto Found = CapturedNames.find(Captured);
              Found != CapturedNames.end()) {
            CLocalView View;
            View.Declared = Found->second.first;
            View.Phases = localEntriesPhases(View.Declared).value_or(0);
            View.Kind = ELocalKind::Pointer;
            View.Root = Found->second.second;
            Seed(Made.Source, View);
            AddRegister(Made.Result, View);
          }
      }
      if (Made.Op == EOp::Load && Made.Target.Kind == EOperand::Place) {
        const CPlace &Place = Solver.place(Made.Target.Id);
        const NamedDecl *Named = nullptr;
        if (!Place.Path.empty() && Place.Path.back().Kind == EStep::Field)
          Named = dyn_cast_or_null<FieldDecl>(Place.Path.back().Declaration);
        else if (Place.Path.empty() &&
                 anchorKindOf(Place.Root) == EAnchorKind::Declaration &&
                 Place.Root != ERoot::Captured &&
                 Place.Root != ERoot::MakerObject &&
                 Place.Root != ERoot::Synthetic)
          Named = dyn_cast_or_null<NamedDecl>(Place.anchorDecl());
        if (Named && localEntriesPhases(Named) &&
            (cast<ValueDecl>(Named)->getType()->isPointerType() ||
             cast<ValueDecl>(Named)->getType()->isReferenceType())) {
          CLocalView View;
          View.Declared = Named;
          View.Phases = *localEntriesPhases(Named);
          View.Kind = ELocalKind::Pointer;
          View.bConst = cast<ValueDecl>(Named)
                            ->getType()
                            ->getPointeeType()
                            .isConstQualified();
          if (const auto *Parameter = dyn_cast<ParmVarDecl>(Named)) {
            // (Of a closure that runs in place given `this` at every call,
            // the maker's object, D2.)
            View.Root = localInPlaceArgumentIsThis(Parameter, Context)
                            ? ELocalRoot::This
                            : ELocalRoot::Received;
            View.Through = Parameter;
          } else if (localMadeFromThis(dyn_cast<VarDecl>(Named), &Context))
            View.Root = ELocalRoot::This;
          View.Object = localObjectOf(Made.Source, Named);
          Seed(Made.Source, View);
          AddRegister(Made.Result, View);
        }
      }
      // A member named on an object a register designates.
      if (Made.Op == EOp::Field)
        if (const auto *Field = dyn_cast_or_null<FieldDecl>(Made.Declaration);
            Field && (localEntriesPhases(Field) ||
                      !entryClearedPointers(Field).empty())) {
          CLocalView View;
          View.Declared = Field;
          View.Phases = localEntriesPhases(Field).value_or(0);
          View.bClearedOnly = !localEntriesPhases(Field);
          llvm::DenseSet<unsigned> Seen;
          View.Root = localRootOf(Made.Target, View.Through, Seen);
          View.Object = localObjectOf(Made.Source, Field);
          Seed(Made.Source, View);
          if (Field->getType()->isPointerType() ||
              Field->getType()->isReferenceType()) {
            View.Root = ELocalRoot::Other;
            View.Kind = ELocalKind::Pointer;
            AddSlotRegister(Made.Result, View);
          } else
            AddRegister(Made.Result, View);
        }
      // What a closure that runs in place gives, a value of the body (D2):
      // the name each of its returns designates.
      if (Made.Op == EOp::Call)
        if (const auto *Operator =
                dyn_cast_or_null<CXXMethodDecl>(Made.Declaration))
          if (const auto Name = localClosureResultName(Operator, Context)) {
            CLocalView View;
            View.Declared = Name->first;
            View.Phases = localEntriesPhases(Name->first).value_or(0);
            const QualType Result = Operator->getReturnType();
            View.Kind = Result->isPointerType() ? ELocalKind::Pointer
                                                : ELocalKind::Object;
            View.bConst = Result->isPointerType()
                              ? Result->getPointeeType().isConstQualified()
                              : Result.getNonReferenceType().isConstQualified();
            View.Root = Name->second ? ELocalRoot::This : ELocalRoot::Other;
            Seed(Made.Source, View);
            AddRegister(Made.Result, View);
          }
      // What a function declared so gives.
      if (Made.Op == EOp::Call)
        if (const auto *Callee = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
            Callee && localEntriesPhases(Callee)) {
          CLocalView View;
          View.Declared = Callee;
          View.Phases = *localEntriesPhases(Callee);
          const QualType Result = Callee->getReturnType();
          View.Kind = Result->isPointerType() ? ELocalKind::Pointer
                                              : ELocalKind::Object;
          View.bConst = Result->isPointerType()
                            ? Result->getPointeeType().isConstQualified()
                            : Result.getNonReferenceType().isConstQualified();
          // (What a call's result designates can be any object, but what a
          // callee declared DMibReturnsPart gives of the object it is called
          // on, D5.)
          if (const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
              Method && Method->isImplicitObjectMemberFunction() &&
              !Made.Operands.empty() &&
              (returnsPartOfObject(Method) || localOwnsLinkedAccessor(Made))) {
            llvm::DenseSet<unsigned> Seen;
            View.Root = localRootOf(Made.Operands[0], View.Through, Seen);
          }
          Seed(Made.Source, View);
          if (Result->isReferenceType() || Result->isPointerType())
            AddRegister(Made.Result, View);
          else if (Result->getAsCXXRecordDecl() && !isListedContainer(
                                                       Result, Context) &&
                   Followed(Made.Target)) {
            View.Kind = ELocalKind::Handle;
            View.Receiver = EListReceiver::Iterator;
            AddPlace(Made.Target.Id, View);
          }
        }
    }

  // ENTRIES BY DECLARATION, for what unlinks them (the chain of
  // DMibUnlinksEntry): what is declared DMibActorEntriesOf(Member) of a
  // collection declared DMibActorEntries (a member function's result, a
  // pointer member, a parameter) is an entry of that member of its object;
  // any other parameter of the function by reference or pointer is an entry
  // the body can't tell the collection of, unless it is declared
  // DMibUnlinksEntry (its callers are judged at their calls). A local, a new
  // object, a by-value parameter (own storage) needs nothing.
  auto EntryOfMember = [&](const Decl *Declared) -> const FieldDecl * {
    const FieldDecl *Member = entriesOfDeclaration(Declared);
    return Member && localEntriesPhases(Member) ? Member : nullptr;
  };
  if (const auto *Function = dyn_cast_or_null<FunctionDecl>(IR.Owner)) {
    // (The places of the parameters: a pointer's variable is loaded, a
    // reference's referent used.)
    llvm::SmallVector<unsigned, 8> ParameterPlaces;
    auto ParameterPlace = [&](unsigned Id) {
      const CPlace &Place = Solver.place(Id);
      const auto *Parameter =
          dyn_cast_or_null<ParmVarDecl>(Place.anchorDecl());
      if (Parameter && Place.Path.empty() &&
          Parameter->getDeclContext() == Function &&
          (Place.Root == ERoot::Local || Place.Root == ERoot::ParamReferent))
        ParameterPlaces.push_back(Id);
    };
    for (const auto &[Id, PlaceUses] : Uses)
      ParameterPlace(Id);
    for (const auto &[Id, Loads] : LoadsAt)
      ParameterPlace(Id);
    llvm::sort(ParameterPlaces);
    ParameterPlaces.erase(llvm::unique(ParameterPlaces), ParameterPlaces.end());
    for (const unsigned Id : ParameterPlaces) {
      const CPlace &Place = Solver.place(Id);
      const auto *Parameter = cast<ParmVarDecl>(Place.anchorDecl());
      const QualType Type = Parameter->getType();
      // (A pointer: the variable holding it; a reference: its referent. An
      // rvalue reference refers to what its caller gives to be moved from:
      // own storage.)
      const bool bPointer = Type->isPointerType();
      if ((!bPointer && !Type->isLValueReferenceType()) ||
          bPointer != (Place.Root == ERoot::Local) ||
          localEntriesPhases(Parameter) || CapturedNames.contains(Parameter) ||
          IteratorParameters.contains(Parameter) ||
          localAnnotation(Parameter, "malterlib-unlinks-entry") ||
          localInPlaceArgumentIsOwnStorage(Parameter, Context))
        continue;
      CLocalView View;
      View.Kind = ELocalKind::Entry;
      if (const FieldDecl *Member = EntryOfMember(Parameter)) {
        // (Its callers give an entry of that member of the object the
        // function is called on, as DMibActorEntriesOf verifies.)
        View.Declared = Member;
        View.Phases = *localEntriesPhases(Member);
        View.Root = ELocalRoot::This;
        View.From = ELocalFrom::This;
        View.FromMember = Member;
      } else if (entriesOfName(Parameter))
        // (An entry of a collection whose entries aren't judged.)
        continue;
      else {
        View.Declared = Parameter;
        View.EntryParameter = Parameter;
        View.Root = ELocalRoot::Received;
        View.Through = Parameter;
      }
      Seed(Function->getBody(), View);
      if (bPointer)
        AddPlace(Id, View, ReachingEntry);
      else
        for (const CUse &Use : Uses.lookup(Id))
          Work.push_back({Use.Block, Use.Index, Use.Operand, View, false});
    }
  }
  for (unsigned Block = 0; Block < IR.Blocks.size(); ++Block)
    for (unsigned Index = 0; Index < IR.Blocks[Block].Instructions.size();
         ++Index) {
      const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
      if (!Made.Result)
        continue;
      CLocalView View;
      View.Kind = ELocalKind::Entry;
      // What an accessor declared so gives, called on an object.
      if (Made.Op == EOp::Call)
        if (const auto *Method =
                dyn_cast_or_null<CXXMethodDecl>(Made.Declaration);
            Method && Method->isImplicitObjectMemberFunction() &&
            !Made.Operands.empty() &&
            (Method->getReturnType()->isPointerType() ||
             Method->getReturnType()->isReferenceType()))
          if (const FieldDecl *Member = EntryOfMember(Method)) {
            View.Declared = Member;
            View.Phases = *localEntriesPhases(Member);
            llvm::DenseSet<unsigned> Seen;
            View.Root = localRootOf(Made.Operands[0], View.Through, Seen);
            View.From = ELocalFrom::Object;
            View.FromBlock = Block;
            View.FromIndex = Index;
            View.FromPosition = 0;
            View.FromMember = Member;
            Seed(Made.Source, View);
            AddRegister(Made.Result, View);
          }
      // What a pointer member declared so holds, loaded.
      if (Made.Op == EOp::Load && Made.Target.Kind == EOperand::Place) {
        const CPlace &Place = Solver.place(Made.Target.Id);
        const auto *Pointer =
            !Place.Path.empty() && Place.Path.back().Kind == EStep::Field
                ? dyn_cast_or_null<FieldDecl>(Place.Path.back().Declaration)
                : nullptr;
        if (Pointer && Pointer->getType()->isPointerType())
          if (const FieldDecl *Member = EntryOfMember(Pointer)) {
            View.Declared = Member;
            View.Phases = *localEntriesPhases(Member);
            View.Root = localPlaceRoot(Place, Place.Path.size() - 1,
                                       View.Through);
            View.From = ELocalFrom::Sibling;
            View.FromBlock = Block;
            View.FromIndex = Index;
            View.FromPosition = TargetOperand;
            View.FromMember = Member;
            Seed(Made.Source, View);
            AddRegister(Made.Result, View);
          }
      }
    }

  // (The place of the function's own `this`, once: of an entry taken from
  // it by a parameter's declaration.)
  std::optional<unsigned> KnownThisRoot;
  auto ThisRoot = [&] {
    if (!KnownThisRoot)
      KnownThisRoot = localThisRoot();
    return *KnownThisRoot;
  };
  // EACH USE, classified by the instruction it is an operand of.
  llvm::DenseSet<std::pair<unsigned, unsigned>> ReachedUnconst;
  // Where an object is made at the address a received pointer holds (a
  // placement new): the node there is a fresh one, in no list; and the links
  // of a received entry, judged after the walk against them.
  llvm::SmallVector<std::tuple<const ParmVarDecl *, unsigned, unsigned>, 2>
      MadeAtParameter;
  struct CPendingLink {
    unsigned Block, Index;
    const Stmt *At;
    const ParmVarDecl *Parameter;
  };
  llvm::SmallVector<CPendingLink, 2> PendingLinks;
  while (!Work.empty()) {
    const CWork Each = Work.back();
    Work.pop_back();
    const unsigned Block = Each.Block, Index = Each.Index;
    const unsigned Position = Each.Position;
    const CLocalView &View = Each.View;
    const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
    const Stmt *At = OperandAt(Made, Position);
    const bool bTarget = Position == TargetOperand;
    const bool bCollection = View.Kind == ELocalKind::Object ||
                             View.Kind == ELocalKind::Pointer;
    auto What = [&]() { return localWhat(View.Declared, View.Phases); };
    auto With = [&](ELocalKind Kind) {
      CLocalView Other = View;
      Other.Kind = Kind;
      return Other;
    };
    // DMibActorEntryCleared (N4): each pointer declared to be cleared with
    // the member is set to null next to a removal, of the same object; a
    // constructor or destructor on its own object is exempt. The collection:
    // what the operand designates; of an entry, an iterator or a view, the
    // collection it was taken from. (Recorded with the pointer as its
    // declaration: a report of the member's own at the same place is
    // another.)
    auto Cleared = [&](const Stmt *Where) {
      const auto *Member = dyn_cast<FieldDecl>(View.Declared);
      if (!Member || entryClearedPointers(Member).empty())
        return;
      if (const char *Reason = localAuthority(Made, View);
          Reason && llvm::StringRef(Reason) == "constructor-or-destructor")
        return;
      llvm::SmallVector<std::pair<unsigned, const void *>, 4> Designated;
      llvm::SmallVector<unsigned, 4> Slots;
      bool bDesignated = false;
      switch (View.Kind) {
      case ELocalKind::Entry:
      case ELocalKind::Handle:
        bDesignated = localTakenFrom(View, ThisRoot(), Designated, Slots);
        break;
      // (A key changed or given away loses no entry.)
      case ELocalKind::Key:
        return;
      case ELocalKind::Object:
      case ELocalKind::Pointer:
        bDesignated = localDesignation(
            bTarget ? Made.Target
            : Position < Made.Operands.size() ? Made.Operands[Position]
                                              : Made.Target,
            Designated, Slots);
        break;
      }
      for (const FieldDecl *Pointer : entryClearedPointers(Member))
        if (!bDesignated || !localClearedOf(Block, Index, Designated, Slots,
                                            Member, Pointer))
          Record(Block, Index, Where, Pointer,
                 "'" + Member->getNameAsString() +
                     "' loses an entry here, but '" +
                     Pointer->getNameAsString() +
                     "', declared to be cleared with the entry it points to "
                     "(DMibActorEntryCleared), isn't set to null on every "
                     "way to it with nothing that can set it again between, "
                     "or on every way from it before anything can read it "
                     "(names rule N4)");
    };
    // A report: of a member with cleared pointers, what the rule reports of
    // a changeable view (a boundary, a function not declared or listed, a
    // use not listed, code that can't be named) is a possible removal, whose
    // clearing is checked there too.
    auto Report = [&](const Stmt *Where, const std::string &Text) {
      Cleared(Where);
      if (View.bClearedOnly)
        return;
      Record(Block, Index, Where, View.Declared, What() + ", but " + Text);
    };
    auto NeedsAuthority = [&](const Stmt *Where, const std::string &How,
                              llvm::StringRef Arm) {
      if (Arm != "N1c")
        Cleared(Where);
      if (View.bClearedOnly)
        return;
      if (const char *Reason = localAuthority(Made, View))
        return Trace(Where, (Arm + " allowed " + Reason).str());
      Record(Block, Index, Where, View.Declared,
             What() + ", but it " + How +
                 " here without the authority of those phases on its own "
                 "object (names rule " +
                 Arm.str() + ")");
    };
    // A changeable view crossing a boundary into \p Receiver: allowed when
    // the receiving declaration carries DMibActorEntries itself.
    auto Leaves = [&](const Stmt *Where, const std::string &How,
                      const NamedDecl *Receiver, bool bNamed = true) {
      // (A const view of an iterator or a view can still be copied.)
      if ((View.bConst && View.Kind != ELocalKind::Handle) ||
          View.Kind == ELocalKind::Entry)
        return;
      // (At what is named, past `&`.)
      for (int Steps = 0; Steps < 8 && isa_and_nonnull<Expr>(Where); ++Steps) {
        const Expr *Named = cast<Expr>(Where)->IgnoreParenImpCasts();
        const auto *Address = dyn_cast<UnaryOperator>(Named);
        Where = Named;
        if (!Address || Address->getOpcode() != UO_AddrOf)
          break;
        Where = Address->getSubExpr();
      }
      if (View.Kind == ELocalKind::Key)
        return NeedsAuthority(Where, "gives a changeable key of it away", "N1c");
      // (Received by a declaration: its removals there aren't verified
      // against the pointers cleared with the member.)
      if (Receiver && localEntriesPhases(Receiver)) {
        Cleared(Where);
        return Trace(Where, "N1d allowed declared-receiver");
      }
      // A parameter or the result of a closure that runs in place: a local
      // alias, a value of the body (D2, D9); its uses are judged in its body
      // as the name it is given.
      const auto *Closure = dyn_cast_or_null<CXXMethodDecl>(Receiver);
      if (const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(Receiver))
        Closure = dyn_cast<CXXMethodDecl>(Parameter->getDeclContext());
      if (Closure && Closure->getParent()->isLambda() &&
          closureInPlace(Closure->getParent(), Context))
        return Trace(Where, "D2 allowed closure-in-place");
      Report(Where, "it " + How +
                        (Receiver && bNamed
                             ? " '" + Receiver->getNameAsString() + "'"
                             : std::string()) +
                        ", which doesn't declare it DMibActorEntries; declare "
                        "it, or hand it on explicitly by a function declared "
                        "DMibDropsAnnotation (fg_Unannotated) (names rule "
                        "N1d)");
    };
    // A use the rule doesn't list.
    auto Unlisted = [&](const Stmt *Where, const std::string &Text) {
      if (View.bConst || View.Kind == ELocalKind::Entry)
        return;
      Report(Where, Text + " (names rule N1f)");
    };
    // Where a view stored into \p Into goes: the receiving declaration.
    auto StoreInto = [&](const COperand &Into, const Stmt *Where,
                         bool Assigned = false,
                         const CInstruction *By = nullptr) {
      if (Followed(Into))
        return AddPlace(Into.Id, View, By);
      if (Into.Kind != EOperand::Place && Into.Kind != EOperand::Object &&
          Into.Kind != EOperand::Address) {
        // Into a member of an object a register designates.
        if (const CInstruction *Member = definition(Into);
            Member && Member->Op == EOp::Field &&
            isa_and_nonnull<FieldDecl>(Member->Declaration))
          return Leaves(Where,
                        Assigned ? "is stored here into"
                                 : "is stored here into the member",
                        cast<FieldDecl>(Member->Declaration));
        return Leaves(Where, "is stored here where the body doesn't follow it,",
                      nullptr);
      }
      const CPlace &Place = Solver.place(Into.Id);
      if (Place.Root == ERoot::ReturnSlot)
        return Leaves(Where, "is returned here by",
                      dyn_cast_or_null<NamedDecl>(IR.Owner));
      for (size_t i = Place.Path.size(); i-- > 0;) {
        if (Place.Path[i].Kind == EStep::Deref ||
            Place.Path[i].Kind == EStep::Any)
          return Leaves(Where,
                        "is stored here where the body doesn't follow it,",
                        nullptr);
        if (Place.Path[i].Kind != EStep::Field)
          continue;
        const auto *Field =
            dyn_cast_or_null<FieldDecl>(Place.Path[i].Declaration);
        if (!Field)
          break;
        if (const ValueDecl *Captured = localCapturedVariable(Field)) {
          if ((View.bConst && View.Kind != ELocalKind::Handle) ||
              View.Kind == ELocalKind::Entry)
            return;
          // A closure that runs only within this function is its body's (D2):
          // its uses are judged in its own body.
          if (closureInPlace(
                  dyn_cast<CXXRecordDecl>(Field->getParent()), Context))
            return Trace(Where, "D2 allowed closure-in-place");
          if (View.Kind == ELocalKind::Key)
            return NeedsAuthority(Where, "gives a changeable key of it away",
                                  "N1c");
          if (localEntriesPhases(Captured)) {
            Cleared(Where);
            return Trace(Where, "N1d allowed declared-receiver");
          }
          return Report(Where, "a local that refers to it is captured here by "
                               "a closure that can run later; declare the "
                               "local DMibActorEntries, or hand it on "
                               "explicitly by a function declared "
                               "DMibDropsAnnotation (fg_Unannotated) (names "
                               "rule N1d)");
        }
        return Leaves(Where,
                      Assigned ? "is stored here into"
                               : "is stored here into the member",
                      Field);
      }
      const auto *Variable =
          anchorKindOf(Place.Root) == EAnchorKind::Declaration
              ? dyn_cast_or_null<NamedDecl>(Place.anchorDecl())
              : nullptr;
      Leaves(Where, Variable ? "is bound here to"
                             : "is stored here where the body doesn't follow it,",
             Variable);
    };
    // What a call on the collection or its iterator gives, by its result's
    // type: an iterator or a view (a class by value), into what the call
    // makes; an entry, a key or a view of the representation (a reference or
    // a pointer to non-const).
    // An entry, an iterator or a view taken here from the collection: from
    // the collection object this operand designates (localLinkedWithin);
    // taken from an iterator or a view, from what that was taken from.
    auto Taken = [&](CLocalView Part) {
      if (Part.From == ELocalFrom::None && bCollection) {
        Part.From = ELocalFrom::Collection;
        Part.FromBlock = Block;
        Part.FromIndex = Index;
        Part.FromPosition = Position;
      }
      return Part;
    };
    auto Gives = [&](const FunctionDecl *Callee, EListEffect Effect,
                     QualType Collection) {
      const QualType Result = Callee->getReturnType();
      const bool bRecord = !Result->isReferenceType() &&
                           !Result->isPointerType() &&
                           Result->getAsCXXRecordDecl();
      if (bRecord) {
        if (Effect != EListEffect::MakesIterator &&
            Effect != EListEffect::MakesView &&
            !(View.Kind == ELocalKind::Handle &&
              Result->getAsCXXRecordDecl()->getCanonicalDecl() ==
                  cast<CXXMethodDecl>(Callee)->getParent()->getCanonicalDecl()))
          return;
        CLocalView Handle = Taken(With(ELocalKind::Handle));
        if (Effect == EListEffect::MakesView)
          Handle.Receiver = EListReceiver::View;
        else if (Effect == EListEffect::MakesIterator)
          Handle.Receiver = EListReceiver::Iterator;
        if (Followed(Made.Target))
          return AddPlace(Made.Target.Id, Handle);
        if (Made.Target.Kind == EOperand::Place ||
            Made.Target.Kind == EOperand::Object) {
          const CPlace &Place = Solver.place(Made.Target.Id);
          const NamedDecl *Receiver = nullptr;
          if (Place.Root == ERoot::ReturnSlot)
            Receiver = dyn_cast_or_null<NamedDecl>(IR.Owner);
          else if (!Place.Path.empty() &&
                   Place.Path.back().Kind == EStep::Field)
            Receiver = dyn_cast_or_null<NamedDecl>(Place.Path.back().Declaration);
          else if (anchorKindOf(Place.Root) == EAnchorKind::Declaration)
            Receiver = dyn_cast_or_null<NamedDecl>(Place.anchorDecl());
          return Leaves(Made.Source,
                        "is copied here, an iterator or view of it, into",
                        Receiver);
        }
        return;
      }
      if (!Made.Result)
        return;
      const QualType Pointee = Result->isPointerType()
                                   ? Result->getPointeeType()
                                   : Result->isReferenceType()
                                         ? Result.getNonReferenceType()
                                         : QualType();
      if (Pointee.isNull() || Pointee.isConstQualified())
        return;
      if (View.Kind != ELocalKind::Handle && localGivesKey(Callee, Config)) {
        CLocalView Key = With(ELocalKind::Key);
        return AddRegister(Made.Result, Key);
      }
      // A changeable pointer or reference to what isn't one of its element
      // types: a view of its representation, followed as the collection.
      llvm::SmallVector<QualType, 2> Elements;
      if (View.Kind != ELocalKind::Handle && !Collection.isNull()) {
        localElementTypes(Collection, Config, Context, Elements);
        // (The element types are those of the class that declares the
        // function: what a base container's `operator []` gives is an
        // element of the collection that derives from it, FC3.)
        if (const auto *Declaring = dyn_cast_or_null<CXXMethodDecl>(Callee);
            Declaring &&
            Declaring->getParent() != Collection->getAsCXXRecordDecl()) {
          llvm::SmallVector<QualType, 2> OfDeclaring;
          localElementTypes(Context.getCanonicalTagType(Declaring->getParent()),
                            Config, Context, OfDeclaring);
          Elements.append(OfDeclaring.begin(), OfDeclaring.end());
        }
      }
      const QualType Plain = Pointee.getCanonicalType().getUnqualifiedType();
      if (!Elements.empty() &&
          llvm::none_of(Elements, [&](QualType Element) {
            return Element.getCanonicalType().getUnqualifiedType() == Plain;
          })) {
        CLocalView Representation =
            With(Result->isPointerType() ? ELocalKind::Pointer
                                         : ELocalKind::Object);
        Representation.Receiver = EListReceiver::View;
        return AddRegister(Made.Result, Representation);
      }
      AddRegister(Made.Result, Taken(With(ELocalKind::Entry)));
    };

    // A use of a variable holding the view (a pointer, an entry, a key),
    // not of its value: read, written or ended, or given on by reference.
    if (Each.bSlot) {
      switch (Made.Op) {
      case EOp::Load:
        if (bTarget)
          AddRegister(Made.Result, View);
        continue;
      case EOp::Store:
        // Written: what is stored is judged as its own value.
        if (bTarget)
          continue;
        // The variable's address kept: captured by reference by a closure
        // that can run later, or stored anywhere else.
        if (View.Kind != ELocalKind::Entry && Position == 0 &&
            Made.Target.Kind == EOperand::Place) {
          const CPlace &Into = Solver.place(Made.Target.Id);
          const auto *Field =
              !Into.Path.empty() && Into.Path.back().Kind == EStep::Field
                  ? dyn_cast_or_null<FieldDecl>(Into.Path.back().Declaration)
                  : nullptr;
          if (const ValueDecl *Captured =
                  Field ? localCapturedVariable(Field) : nullptr) {
            if (closureInPlace(dyn_cast<CXXRecordDecl>(Field->getParent()),
                                    Context))
              Trace(At, "D2 allowed closure-in-place");
            else if (localEntriesPhases(Captured)) {
              if (!View.bConst)
                Cleared(At);
              Trace(At, "N1d allowed declared-receiver");
            } else if (!View.bConst)
              Report(At, "a local that refers to it is captured here by a "
                         "closure that can run later; declare the local "
                         "DMibActorEntries, or hand it on explicitly by a "
                         "function declared DMibDropsAnnotation "
                         "(fg_Unannotated) (names rule N1d)");
            continue;
          }
        }
        break;
      case EOp::Decl:
      case EOp::InitDone:
      case EOp::Ends:
      case EOp::Unwound:
      case EOp::EndLife:
      case EOp::Point:
      case EOp::Compute:
        continue;
      case EOp::Call:
      case EOp::Construct: {
        const auto *Callee = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
        const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
        const unsigned Offset =
            Made.Op == EOp::Call && Method &&
                    Method->isImplicitObjectMemberFunction() &&
                    !isa<CXXConstructorDecl>(Method)
                ? 1
                : 0;
        const ParmVarDecl *Parameter =
            Callee && !bTarget && Position >= Offset &&
                    Position - Offset < Callee->getNumParams()
                ? Callee->getParamDecl(Position - Offset)
                : nullptr;
        // A pointer to it converted to bytes, also a const one.
        if (localBytesFunction(Callee) && View.Kind != ELocalKind::Entry) {
          Record(Block, Index, At, View.Declared,
                 What() + ", but a view of it is converted or written as "
                          "bytes here by '" +
                     Callee->getNameAsString() + "' (names rule N1f)");
          continue;
        }
        // Bound to a reference to a pointer to const, or to a const one
        // whose pointee is const: read.
        if (Parameter && Parameter->getType()->isReferenceType()) {
          const QualType Held = Parameter->getType().getNonReferenceType();
          if (Held.isConstQualified() &&
              (!Held->isPointerType() ||
               Held->getPointeeType().isConstQualified()))
            continue;
        }
        if (View.Kind == ELocalKind::Entry)
          continue;
        Leaves(At,
               "is given here by non-const reference or pointer to '" +
                   (Callee ? Callee->getNameAsString() : std::string("?")) +
                   "', whose parameter",
               Parameter);
        continue;
      }
      default:
        break;
      }
      if (View.Kind != ELocalKind::Entry)
        Unlisted(At, "it is used here, through the variable that holds a "
                     "pointer to it, in a way the names rule doesn't list");
      continue;
    }

    switch (Made.Op) {
    case EOp::Field:
      if (!bTarget)
        break;
      // A data member of it: its representation.
      if (bCollection || View.Kind == ELocalKind::Handle)
        Unlisted(At, "a data member of it is named here, its representation");
      else
        AddRegister(Made.Result, View);
      break;
    case EOp::Base:
    case EOp::Element:
      if (bTarget)
        AddRegister(Made.Result, View);
      break;
    case EOp::Deref:
      if (!bTarget)
        break;
      AddRegister(Made.Result,
                  View.Kind == ELocalKind::Pointer ? With(ELocalKind::Object)
                                                   : View);
      break;
    case EOp::Addr:
      if (!bTarget)
        break;
      AddRegister(Made.Result,
                  View.Kind == ELocalKind::Object ? With(ELocalKind::Pointer)
                                                  : View);
      break;
    case EOp::Load:
      // Read.
      break;
    case EOp::Store: {
      if (bTarget) {
        // Written as a whole (not by its own assignment): replaced.
        if (bCollection && !View.bConst)
          NeedsAuthority(Made.Source, "is assigned", "N1e");
        else if (View.Kind == ELocalKind::Key)
          NeedsAuthority(Made.Source, "has a changeable key of it written",
                         "N1c");
        break;
      }
      if (Position != 0)
        break;
      // A copy of the whole collection: a read.
      if (bCollection && (View.Kind == ELocalKind::Object ||
                          Made.Operands[0].Kind == EOperand::Object))
        break;
      if (View.Kind == ELocalKind::Entry) {
        if (Followed(Made.Target))
          AddPlace(Made.Target.Id, View);
        break;
      }
      // Into a const view: read from there on (a local of the body holding
      // it is followed as one).
      QualType Into = Made.Type;
      if (Into.isNull() && Made.Target.Kind == EOperand::Place)
        Into = Solver.placeType(Made.Target.Id);
      if (!Into.isNull() &&
          ((Into->isPointerType() && Into->getPointeeType().isConstQualified()) ||
           (Into->isReferenceType() &&
            Into.getNonReferenceType().isConstQualified()))) {
        if (Followed(Made.Target)) {
          CLocalView Converted = View;
          Converted.bConst = true;
          AddPlace(Made.Target.Id, Converted, &Made);
        }
        break;
      }
      StoreInto(Made.Target, At,
                static_cast<EStore>(Made.Kind) == EStore::Assign, &Made);
      break;
    }
    case EOp::Call:
    case EOp::Construct: {
      const auto *Callee = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
      const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
      // Made again where it is (a placement): replaced.
      if (bTarget) {
        if (bCollection && !View.bConst && Made.Op == EOp::Construct)
          NeedsAuthority(Made.Source, "is made again where it is", "N1e");
        if (View.EntryParameter && Made.Op == EOp::Construct)
          MadeAtParameter.push_back({View.EntryParameter, Block, Index});
        break;
      }
      if (Position >= Made.Operands.size())
        break;
      // Iterated by a range-based `for`: the language's iteration, no
      // boundary. Its begin iterator is an iterator of what is iterated (its
      // uses, and the loop variable's when `*` of it gives the iterator
      // itself, are followed as any iterator's); its end is only compared
      // with.
      switch (localRangeForCall(Made.Source, Context)) {
      case ELocalRangeFor::None:
        break;
      case ELocalRangeFor::End:
        continue;
      case ELocalRangeFor::Begin: {
        if (View.Kind == ELocalKind::Entry || View.Kind == ELocalKind::Key)
          continue;
        CLocalView Iterator = Taken(With(ELocalKind::Handle));
        Iterator.Receiver = EListReceiver::Iterator;
        const QualType Result =
            Callee ? Callee->getReturnType() : QualType();
        if (Result.isNull())
          continue;
        // (A pointer or a reference: to an entry.)
        if (Result->isReferenceType() || Result->isPointerType()) {
          if (Made.Result)
            AddRegister(Made.Result, Taken(With(ELocalKind::Entry)));
          continue;
        }
        if (Result->getAsCXXRecordDecl() && Followed(Made.Target))
          AddPlace(Made.Target.Id, Iterator);
        continue;
      }
      }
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
      const bool bActor = Made.BoundTarget && Position >= Made.BoundFirst;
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
      const auto *Given = dyn_cast_or_null<Expr>(At);
      const CMemberCall Call = memberCallOf(Made.Source, true);
      const QualType Collection = CollectionOf(View.Declared);
      // Handed on explicitly without its annotation: what is done through
      // the result isn't judged.
      const bool bObject =
          Made.Op == EOp::Call && Method && !isa<CXXConstructorDecl>(Method) &&
          !bActor &&
          (Offset == 1 ? Position == 0
                       : Method->isExplicitObjectMemberFunction() &&
                             Position == 0);
      if (!bObject && Callee && dropsAnnotation(Callee)) {
        Trace(At, "N1d allowed dropped");
        break;
      }
      // A recognised move or forward: what it gives is its argument; the
      // collection given to one is moved from.
      if (Made.Result)
        if (const COperand *Moved =
                localMovedArgument({EOperand::Register, Made.Result});
            Moved && Moved == &Made.Operands[Position]) {
          // (A move alone moves nothing: what its result is bound to or
          // constructs decides, D8.)
          const QualType Result = Callee ? Callee->getReturnType() : QualType();
          CLocalView Given =
              bCollection ? With(!Result.isNull() && Result->isReferenceType()
                                     ? ELocalKind::Object
                                     : View.Kind)
                          : View;
          // A parameter DECLARED to give its argument back
          // (resultRefersToParameter: DMibForwardsArgument, DMibReturnsPart):
          // a result of one of the collection's element types is an entry of
          // it. The declaration says nothing else of what the function does
          // with the argument: the binding is judged as any argument's.
          const bool bDeclared =
              movedArgument({EOperand::Register, Made.Result}) != Moved;
          if (bDeclared && bCollection && !Result.isNull() &&
              !Collection.isNull()) {
            const QualType Part =
                (Result->isPointerType() ? Result->getPointeeType()
                                         : Result.getNonReferenceType())
                    .getCanonicalType()
                    .getUnqualifiedType();
            llvm::SmallVector<QualType, 2> Elements;
            localElementTypes(Collection, Config, Context, Elements);
            if (llvm::any_of(Elements, [&](QualType Element) {
                  return Element.getCanonicalType().getUnqualifiedType() ==
                         Part;
                }))
              Given = Taken(With(ELocalKind::Entry));
          }
          AddRegister(Made.Result, Given);
          if (!bDeclared)
            break;
        }
      // An xvalue given to an actor call the binder models: moved from.
      if (bActor && Position < 32 && ((Made.BoundMoved >> Position) & 1) &&
          bCollection && !View.bConst) {
        NeedsAuthority(At, "is moved from", "N1e");
        break;
      }
      // THE OBJECT of a member function.
      if (bObject) {
        if (Method->isStatic() || View.Kind == ELocalKind::Entry)
          break;
        if (View.Kind == ELocalKind::Key) {
          if (!Method->isConst())
            NeedsAuthority(Made.Source, "has a changeable key of it changed",
                           "N1c");
          break;
        }
        if (View.Kind == ELocalKind::Handle) {
          if (isa<CXXDestructorDecl>(Method) ||
              Method->isCopyAssignmentOperator() ||
              Method->isMoveAssignmentOperator())
            break;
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
        } else {
          if (View.bConst)
            break;
          if (isa<CXXDestructorDecl>(Method)) {
            NeedsAuthority(Made.Source, "is ended", "N1e");
            break;
          }
          // Assigned as a whole: its entries are replaced.
          if (View.Receiver == EListReceiver::Collection &&
              (Method->getOverloadedOperator() == OO_Equal ||
               Method->isCopyAssignmentOperator() ||
               Method->isMoveAssignmentOperator())) {
            NeedsAuthority(Made.Source, "is assigned", "N1e");
            break;
          }
        }
        // What the function does to the entries: by the container's
        // declaration, else by the lists.
        CListUse Use;
        Use.Callee = Method;
        Use.Call = Call;
        Use.Operand = EListOperand::Object;
        Use.Receiver = View.Kind == ELocalKind::Handle
                           ? View.Receiver
                           : View.Receiver == EListReceiver::View
                                 ? EListReceiver::View
                                 : EListReceiver::Collection;
        Use.Collection = Collection;
        if (Use.Receiver == EListReceiver::Iterator)
          Use.IteratorClass = Method->getParent();
        const CXXMethodDecl *Conflict = nullptr;
        std::string ConflictText;
        const CListEffect Effect =
            localEffectOf(Use, Config, Context, &Conflict, &ConflictText);
        if (Conflict)
          (*LocalFound)[{Block, Index}].push_back(
              {nullptr, Conflict->getLocation(), View.Declared, ConflictText});
        switch (Effect.Effect) {
        case EListEffect::Removes:
        case EListEffect::MovesElements:
        case EListEffect::Consumes: {
          // Owner (N5): one entry removed by the key this function added it
          // by, made fresh for the collection and unchanged since; a key
          // that crosses a boundary is the collection's owned key only where
          // its declaration says so (DMibActorEntryKey).
          bool bCaptured = false;
          if ((View.Phases & ActorPhase_Owner) && !View.bClearedOnly &&
              View.Kind != ELocalKind::Handle && Made.Operands.size() > 1 &&
              !localAuthority(Made, View)) {
            if (const char *Reason =
                    localOwnedKey(Block, Index, View, bCaptured)) {
              Cleared(Made.Source);
              Trace(Made.Source, std::string("N5 allowed ") + Reason);
              break;
            }
            Cleared(Made.Source);
            Record(Block, Index, Made.Source, View.Declared,
                   What() + " and by the calls that added them, but it loses "
                            "or moves entries by '" +
                       Method->getNameAsString() + "' here by " +
                       (bCaptured
                            ? "the fresh key a closure that can run later "
                              "captured; declare the captured key "
                              "DMibActorEntryKey("
                            : "a key that isn't proven the fresh key this "
                              "call added the entry by; declare the key where "
                              "it crosses a boundary DMibActorEntryKey(") +
                       View.Declared->getNameAsString() +
                       ") (names rule N5)");
            break;
          }
          NeedsAuthority(Made.Source,
                         "loses or moves entries by '" +
                             Method->getNameAsString() + "'",
                         "N1a");
          break;
        }
        case EListEffect::ConstObject:
        case EListEffect::Lookup:
        case EListEffect::Adds:
        case EListEffect::MakesValue:
        case EListEffect::ElementAccess:
        case EListEffect::Harmless:
        case EListEffect::Copies:
        case EListEffect::MakesIterator:
        case EListEffect::MakesView:
          // A reference to the iterator or view itself: it.
          if (View.Kind == ELocalKind::Handle && Made.Result) {
            const QualType Result = Method->getReturnType();
            if ((Result->isReferenceType() || Result->isPointerType()) &&
                handleResultOf(Result, Method->getParent(), Made) ==
                    EHandleResult::Self) {
              AddRegister(Made.Result, View);
              break;
            }
          }
          Gives(Method, Effect.Effect, Collection);
          break;
        // A non-const member function no list and no declaration
        // classifies: it can remove; it needs authority, and the answer is
        // a declaration.
        case EListEffect::NotListed: {
          // (The call has the authority of the phases, or it is reported; what
          // a function of a listed container that no list classifies gives is
          // followed as before either way, a view of the representation:
          // keeping it is a lost annotation whatever the authority, D17.)
          const char *Reason = localAuthority(Made, View);
          if (Reason) {
            Cleared(Made.Source);
            Trace(Made.Source, std::string("N1a allowed ") + Reason);
          } else {
            Trace(Made.Source,
                  "N1a unlisted " + Method->getQualifiedNameAsString());
            Report(Made.Source,
                   "'" + Method->getNameAsString() +
                       "' isn't declared to keep entries (DMibAddsEntry, "
                       "DMibGivesEntry, DMibKeepsEntries) or to remove them "
                       "(DMibRemovesEntries); declare it, list it "
                       "(EntryGivingMethods, EntryAddingMethods, "
                       "RemovingMethods), or call it in a function of those "
                       "phases (names rule N1a)");
          }
          if (isListedContainer(
                  Context.getCanonicalTagType(Method->getParent()), Context))
            Gives(Method, EListEffect::Harmless, Collection);
          break;
        }
        case EListEffect::IsCollection:
        case EListEffect::GivesUnfollowed:
        case EListEffect::Virtual:
        case EListEffect::GivenCallable:
        case EListEffect::UnlinksEntry:
          // (A call the lists don't say keeps the entries needs authority,
          // as a function no list classifies does: the function's own
          // storage and the phases' own object have it, FB2.)
          if (const char *Reason = localAuthority(Made, View)) {
            Cleared(Made.Source);
            Trace(Made.Source, std::string("N1a allowed ") + Reason);
            break;
          }
          Report(Made.Source, "'" + Method->getNameAsString() +
                                  "' is called on it here, which the lists "
                                  "don't say keeps its entries (names rule "
                                  "N1a)");
          break;
        }
        break;
      }
      // AN ARGUMENT.
      // An entry: given to another list's unlinking function, it is taken
      // out of this collection.
      // (DMibUnlinksEntry on the parameter, else the lists' EntryUnlinkingMethods.)
      if (View.Kind == ELocalKind::Entry) {
        Trace(At, "entry given to '" +
                      (Target ? Target->getNameAsString() : std::string("?")) +
                      "' parameter " + std::to_string(iParameter));
        if (bIndirect || !Target || iParameter == ~0u)
          break;
        // A LINKING function (insert, insert after: the entry leaves the
        // list it is linked in) or a REMOVING one of a list, which acts on
        // the receiving list only: the entry is by its contract an element
        // of that list. Its removal is judged by that list's own annotation
        // where it is the receiver, never an unlinking from an unknown
        // collection; of the collection the entry was taken from, only when
        // that is of the function's own kind.
        const bool bLinks = unlinksEntryParameter(Target, iParameter);
        // (A removing function takes the entry it removes by a changeable
        // reference or pointer, `f_Remove(t_CData &)`: a parameter taking it
        // by value, by const reference or by rvalue reference, a growth
        // function's `f_Insert(t_CData &&)` given a moved element, takes the
        // element's value and leaves the entry where it is.)
        const QualType EntryParameter =
            iParameter < Target->getNumParams()
                ? Target->getParamDecl(iParameter)->getType()
                : QualType();
        const bool bRemoves =
            !bLinks && !EntryParameter.isNull() &&
            ((EntryParameter->isLValueReferenceType() &&
              !EntryParameter.getNonReferenceType().isConstQualified()) ||
             (EntryParameter->isPointerType() &&
              !EntryParameter->getPointeeType().isConstQualified())) &&
            localRemovesFromReceiver(Target, Call, Config, Context);
        if (!bLinks && !(bRemoves && localOwnKind(View.Declared, Target)))
          break;
        // An entry the body can't tell the collection of, given by a
        // parameter: the parameter must say that its callers give only
        // entries they may remove (the chain of DMibUnlinksEntry; each
        // caller is judged at its call).
        if (View.EntryParameter && bRemoves)
          break;
        if (View.EntryParameter) {
          PendingLinks.push_back({Block, Index, At, View.EntryParameter});
          break;
        }
        // Linked again into the collection it is an entry of (or, of a
        // collection linking takes nothing out of, into a member of the same
        // object declared to hold that collection's entries): it stays in
        // it.
        const bool bLinking = !bActor && Offset == 1 && !Made.Operands.empty();
        const bool bLeavesOnLinking =
            localLeavesOnLinking(View.Declared, Target);
        if (bLinking && localLinkedWithin(View, Made.Operands[0], Block, Index,
                                          bLeavesOnLinking)) {
          Trace(At, "N1a allowed linked-within");
          break;
        }
        // An owning collection (a map, a pool) keeps the entry when it is
        // linked into a list of another kind: that list holds a view of it,
        // and must say so (DMibActorEntriesOf), else the annotation is lost
        // there. An intrusive collection, and an owning one linked into a
        // collection of its own kind (a transfer of the node), lose the
        // entry: its removal, below.
        if (bLinking && !bLeavesOnLinking) {
          if (const FieldDecl *Holding =
                  localReceivingMember(Made.Operands[0])) {
            if (!View.bClearedOnly)
              Record(Block, Index, Made.Source, Holding,
                     "'" + Holding->getNameAsString() +
                         "' is given an entry of '" +
                         View.Declared->getNameAsString() +
                         "' but isn't declared DMibActorEntriesOf(" +
                         View.Declared->getNameAsString() +
                         "), so what it holds isn't verified when '" +
                         View.Declared->getNameAsString() +
                         "' loses it (names rule N1d)");
            break;
          }
        }
        NeedsAuthority(Made.Source,
                       "loses an entry to '" + Target->getNameAsString() +
                           "', which unlinks it from the list it is in",
                       "N1a");
        break;
      }
      // Its bytes written or converted (a const view's bytes only read).
      if (Callee && localBytesFunction(Callee)) {
        if (!View.bConst)
          Report(At, "it is converted or written as bytes here by '" +
                         Callee->getNameAsString() + "' (names rule N1f)");
        break;
      }
      if (View.bConst)
        break;
      if (!Callee || bIndirect) {
        Report(At, "it is given here to code that can't be named (names rule "
                   "N1d)");
        break;
      }
      // Given to a parameter the callee is declared to end, move from or
      // make an object in (DMibEndsArgument, DMibMovesFromArgument,
      // DMibConstructsInPlace; `std::destroy_at`, `std::construct_at` by the
      // lists): it is ended, moved from or made again there.
      if (bCollection && View.Receiver == EListReceiver::Collection &&
          !bActor && iParameter != ~0u) {
        bool bContract = true;
        switch (localArgumentContract(Callee, static_cast<int>(iParameter))) {
        case ELocalContract::Ends:
          NeedsAuthority(Made.Source, "is ended by a function declared to end it",
                         "N1e");
          break;
        case ELocalContract::MovesFrom:
          NeedsAuthority(Made.Source,
                         "is moved from by a function declared to move from it",
                         "N1e");
          break;
        case ELocalContract::ConstructsInPlace:
          NeedsAuthority(Made.Source,
                         "is made again by a function declared to make an "
                         "object there",
                         "N1e");
          break;
        case ELocalContract::None:
          bContract = false;
          break;
        }
        if (bContract)
          break;
      }
      // Swapped or exchanged: the collection as a whole; an iterator or a
      // view, into the other.
      const bool bSwap =
          Callee->getIdentifier() && isSwapFunction(Callee->getName()) &&
          Made.Operands.size() == 2 && !Method;
      const bool bExchange = Callee->getIdentifier() &&
                             isExchangeFunction(Callee->getName()) &&
                             Position == 0 && !Method;
      if (bSwap || bExchange) {
        if (bCollection && View.Receiver == EListReceiver::Collection) {
          NeedsAuthority(Made.Source, bSwap ? "is swapped" : "is exchanged",
                         "N1e");
          break;
        }
        if (bSwap) {
          const COperand &Other = Made.Operands[1 - Position];
          if (Followed(Other))
            AddPlace(Other.Id, View);
          else
            Leaves(At, "is swapped here into what the body doesn't follow,",
                   nullptr);
          break;
        }
        if (View.Kind == ELocalKind::Handle) {
          if (Followed(Made.Target))
            AddPlace(Made.Target.Id, View);
          else
            Leaves(At, "is exchanged here into what the body doesn't follow,",
                   nullptr);
        } else
          AddRegister(Made.Result, View);
        break;
      }
      if (!Parameter) {
        Leaves(At,
               "is given here past the parameters of '" +
                   Callee->getNameAsString() + "',",
               nullptr);
        break;
      }
      const QualType Type = Parameter->getType();
      // A parameter declared to make the collection it is given lose entries.
      if (bCollection && View.Receiver == EListReceiver::Collection &&
          !bActor && localRemovesParameter(Callee, iParameter)) {
        NeedsAuthority(Made.Source,
                       "loses entries to '" + Callee->getNameAsString() + "'",
                       "N1a");
        break;
      }
      if (View.Kind == ELocalKind::Key) {
        if ((Type->isReferenceType() &&
             !Type.getNonReferenceType().isConstQualified()) ||
            (Type->isPointerType() && !Type->getPointeeType().isConstQualified()))
          NeedsAuthority(At, "gives a changeable key of it away", "N1c");
        break;
      }
      if (View.Kind == ELocalKind::Handle) {
        // Compared: read.
        if (llvm::is_contained({OO_EqualEqual, OO_ExclaimEqual, OO_Less,
                                OO_Greater, OO_LessEqual, OO_GreaterEqual,
                                OO_Spaceship},
                               Callee->getOverloadedOperator()))
          break;
        // A container's own function given its iterator: judged as the call
        // on the container (not an iterator class's own constructor or
        // function, which the copy below follows; not another kind of
        // container's, `TCVector<Iterator>::f_Insert(It)`, which keeps a copy
        // of it).
        if (Method && localOwnKind(View.Declared, Method) &&
            (isListedContainer(Context.getCanonicalTagType(Method->getParent()),
                               Context) ||
             [&] {
               const auto [Container, Element] =
                   localAnnotatedContainer(Method->getParent());
               return Container == Method->getParent() &&
                      Element != LocalNoElement;
             }()))
          break;
        // A copy of it: into a local of the body, followed; anywhere else a
        // boundary.
        const auto *Constructor = dyn_cast<CXXConstructorDecl>(Callee);
        if (Made.Op == EOp::Construct && Constructor &&
            Constructor->isCopyOrMoveConstructor() && Position == 0) {
          if (Followed(Made.Target)) {
            AddPlace(Made.Target.Id, View);
            break;
          }
          StoreInto(Made.Target, At);
          break;
        }
        if (Method && Offset == 1 && Position == 1 &&
            (Method->isCopyAssignmentOperator() ||
             Method->isMoveAssignmentOperator())) {
          StoreInto(Made.Operands[0], At, true, &Made);
          break;
        }
        // (Also by reference to const: a copy of it can be made there.)
        Leaves(At, "is copied here, an iterator or view of it, into",
               Parameter);
        break;
      }
      // The collection, by value or as a const view: copied or read.
      const bool bNonConst =
          Type->isReferenceType()
              ? !Type.getNonReferenceType().isConstQualified()
          : Type->isPointerType()
              ? View.Kind == ELocalKind::Pointer &&
                    !Type->getPointeeType().isConstQualified()
              : false;
      if (!bNonConst)
        break;
      // Bound to an rvalue reference: moved from.
      if (Type->isRValueReferenceType() &&
          View.Receiver == EListReceiver::Collection) {
        NeedsAuthority(Made.Source, "is moved from", "N1e");
        break;
      }
      // Given to a parameter declared DMibActorEntries of a function declared
      // a phase function, which may act on it in that phase: the caller's
      // own object (D6). (Undeclared: a boundary, below; and judged by its
      // type at the call.)
      if (!bActor && contextPhases(Target) && localEntriesPhases(Parameter)) {
        D6Judged.insert({&Made, Position});
        if (View.bClearedOnly || OwnForPhaseCall(View.Root, View.Through)) {
          // (The phase function's removals through its parameter aren't
          // verified against the pointers cleared with the member.)
          Cleared(At);
          Trace(At, "D6 allowed own-object");
          break;
        }
        Report(At, "it is given here to the phase function '" +
                       Target->getNameAsString() +
                       "', which may act on it, but it isn't shown to be this "
                       "actor's own (names rule D6)");
        break;
      }
      // What the lists say of the call given it (a fresh key's function, a
      // container's constructor or assignment copying it, one that
      // removes).
      CListUse Use;
      Use.Callee = Callee;
      Use.Call = Call;
      Use.Given = Given;
      Use.Operand = EListOperand::Argument;
      Use.iParameter = iParameter;
      Use.Receiver = View.Receiver;
      Use.Collection = Collection;
      switch (localEffectOf(Use, Config, Context, nullptr, nullptr).Effect) {
      case EListEffect::Removes:
      case EListEffect::MovesElements:
      case EListEffect::Consumes:
        NeedsAuthority(Made.Source,
                       "loses entries by '" + Callee->getNameAsString() + "'",
                       "N1a");
        continue;
      case EListEffect::Lookup:
      case EListEffect::Copies:
      case EListEffect::ConstObject:
        continue;
      case EListEffect::Harmless:
      case EListEffect::Adds:
      case EListEffect::MakesValue:
      case EListEffect::ElementAccess:
      case EListEffect::MakesIterator:
      case EListEffect::MakesView:
      case EListEffect::IsCollection:
      case EListEffect::GivesUnfollowed:
      case EListEffect::Virtual:
      case EListEffect::GivenCallable:
      case EListEffect::NotListed:
      case EListEffect::UnlinksEntry:
        break;
      }
      // A closure that runs in place giving the parameter back: its result
      // is the same name, a value of the body (D2).
      if (const auto *Operator = dyn_cast<CXXMethodDecl>(Callee);
          Operator && Parameter &&
          localClosureGivesBack(Operator, Parameter, Context)) {
        const QualType Result = Operator->getReturnType();
        CLocalView Given = View;
        Given.Kind = Result->isPointerType() ? ELocalKind::Pointer
                                             : ELocalKind::Object;
        Given.bConst = Result->isPointerType()
                           ? Result->getPointeeType().isConstQualified()
                           : Result.getNonReferenceType().isConstQualified();
        AddRegister(Made.Result, Given);
      }
      Leaves(At,
             "is given here by non-const reference or pointer to '" +
                 Callee->getNameAsString() + "', whose parameter",
             Parameter);
      break;
    }
    case EOp::Ret: {
      if (Position != 0 || View.Kind == ELocalKind::Entry)
        break;
      // A default argument's root gives its value to its parameter; a
      // default member initializer's to its member.
      if (const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(IR.Owner)) {
        const QualType Type = Parameter->getType();
        if (View.Kind == ELocalKind::Handle ||
            (Type->isReferenceType()
                 ? !Type.getNonReferenceType().isConstQualified()
                 : Type->isPointerType() &&
                       View.Kind == ELocalKind::Pointer &&
                       !Type->getPointeeType().isConstQualified()))
          Leaves(At, "is given here as the default argument of", Parameter);
        break;
      }
      if (const auto *Field = dyn_cast_or_null<FieldDecl>(IR.Owner)) {
        const QualType Type = Field->getType();
        if (View.Kind == ELocalKind::Handle ||
            (Type->isReferenceType()
                 ? !Type.getNonReferenceType().isConstQualified()
                 : Type->isPointerType() &&
                       View.Kind == ELocalKind::Pointer &&
                       !Type->getPointeeType().isConstQualified()))
          Leaves(At, "is stored here into the member", Field);
        break;
      }
      const auto *Function = dyn_cast_or_null<FunctionDecl>(IR.Owner);
      const QualType Result =
          Function ? Function->getReturnType() : QualType();
      // By value or as a const view: a copy or a read.
      if (View.Kind != ELocalKind::Handle &&
          (Result.isNull() ||
           (Result->isReferenceType()
                ? Result.getNonReferenceType().isConstQualified()
            : Result->isPointerType()
                ? Result->getPointeeType().isConstQualified()
                : View.Kind == ELocalKind::Object)))
        break;
      Leaves(At, "is returned here by", Function);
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
      case EPointer::Dynamic:
      case EPointer::OrNull:
        AddRegister(Made.Result, View);
        break;
      case EPointer::Const: {
        CLocalView Converted = View;
        Converted.bConst = true;
        AddRegister(Made.Result, Converted);
        break;
      }
      case EPointer::Unconst:
        ReachedUnconst.insert({Block, Index});
        if (View.bConst && View.Kind != ELocalKind::Entry) {
          Record(Block, Index, Made.Source, View.Declared,
                 What() + ", but the const of a view of it is cast away here "
                          "(names rule N1f)");
          break;
        }
        AddRegister(Made.Result, View);
        break;
      // Converted to bytes or to another class: no name survives. (A
      // pointer's bits read as a pointer, `__builtin_bit_cast(T *, p)`, which
      // the lowering makes a pointer from an integer: a view's bits are never
      // an integer's, so it is this conversion.)
      case EPointer::FromInt:
      case EPointer::Bits: {
        // To a pointer or reference to const: a const view from here on.
        QualType To = isa_and_nonnull<CastExpr>(Made.Source)
                          ? cast<CastExpr>(Made.Source)->getType()
                          : QualType();
        const bool bToConst =
            !To.isNull() &&
            (To->isPointerType() ? To->getPointeeType().isConstQualified()
                                 : To.isConstQualified());
        if (View.bConst || bToConst || View.Kind == ELocalKind::Entry) {
          CLocalView Converted = View;
          Converted.bConst = View.bConst || bToConst;
          AddRegister(Made.Result, Converted);
          break;
        }
        if (const auto *Cast = dyn_cast_or_null<ExplicitCastExpr>(Made.Source))
          Unlisted(Cast, "it is cast here");
        else if (const auto *Converted =
                     dyn_cast_or_null<CastExpr>(Made.Source))
          Unlisted(At, std::string("it is converted here (") +
                           Converted->getCastKindName() + ")");
        else
          Unlisted(At, "it is converted here");
        break;
      }
      // Converted to an integer, also a const view: no name survives.
      case EPointer::ToInt:
        if (View.Kind != ELocalKind::Entry)
          Record(Block, Index, At, View.Declared,
                 What() + ", but " +
                     (View.bConst ? "a view of it is" : "it is") +
                     " converted here to an integer (names rule N1f)");
        break;
      }
      break;
    case EOp::Move:
      AddRegister(Made.Result, View);
      break;
    // Thrown: a boundary no declaration receives.
    case EOp::Throw:
      Leaves(At, "is thrown here", nullptr);
      break;
    // What the lowering can't tell: it leaves what the rule follows.
    case EOp::Unknown:
    case EOp::RampRet:
      Unlisted(At, "it leaves here what the names rule follows");
      break;
    // Read, tested, or what acts on places without changing what they hold.
    case EOp::Compute:
    case EOp::MkClosure:
    case EOp::Suspend:
    case EOp::Coret:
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
  // A received entry given to what unlinks it: reported, but not where the
  // object the pointer designates was made first, on every way to the link
  // (a placement new: a fresh node is in no list).
  for (const CPendingLink &Link : PendingLinks) {
    bool bFresh = false;
    for (const auto &[Parameter, MadeBlock, MadeIndex] : MadeAtParameter)
      if (Parameter == Link.Parameter &&
          localUnchangedBetween(MadeBlock, MadeIndex, Link.Block, Link.Index,
                                {}, {}, /*bFirstOnEveryWay=*/true))
        bFresh = true;
    if (!bFresh)
      Record(Link.Block, Link.Index, Link.At, Link.Parameter,
             "'" + Link.Parameter->getNameAsString() +
                 "' is given to what unlinks it; declare it "
                 "DMibUnlinksEntry so that callers give only entries "
                 "they may remove (names rule N1a)");
  }



  // In a template's instantiation (not an actor class template's own code),
  // and in a placement, swap or exchange function.
  bool bGenericCode = false, bPlacementCode = false, bContainerCode = false;
  // (A member of a class template's specialization: a container handling
  // its own elements, D7.)
  const auto *OwnerMethod = dyn_cast_or_null<CXXMethodDecl>(IR.Owner);
  const bool bClassTemplateMember =
      OwnerMethod && isa<ClassTemplateSpecializationDecl>(OwnerMethod->getParent());
  for (const DeclContext *Each = dyn_cast_or_null<DeclContext>(IR.Owner); Each;
       Each = Each->getParent()) {
    if (const auto *Method = dyn_cast<CXXMethodDecl>(Each);
        Method && isActorClass(Method->getParent())) {
      bGenericCode = bPlacementCode = bContainerCode = false;
      break;
    }
    // Code of a class declared a container of its element
    // (DMibEntryContainer), or of a class nested in one: what it does to
    // what it holds is judged at the calls of the container's declared
    // functions (D7).
    if (const auto *Record = dyn_cast<CXXRecordDecl>(Each))
      if (const auto [Container, Element] = localAnnotatedContainer(Record);
          Container && Element != LocalNoElement)
        bContainerCode = true;
    const auto *Function = dyn_cast<FunctionDecl>(Each);
    if (!Function)
      continue;
    bGenericCode |= Function->getTemplateInstantiationPattern() != nullptr;
    bPlacementCode |= placementOfCallee(Function) != EPlacement::None ||
                      (Function->getIdentifier() &&
                       (isSwapFunction(Function->getName()) ||
                        isExchangeFunction(Function->getName())));
  }

  // HOLDERS, by their type (names rule N2): what holds an annotated
  // collection or a phase flag (by value, in a base, through an owner, an
  // array of them, a class template made with one) replaced, moved out,
  // swapped, exchanged, ended (an explicit destructor, `delete`, an owner's
  // reset or assignment, a removal from a container of them), made again
  // where it is, or its address converted to no class, needs the authority
  // of the member's phases unless it is the function's own storage. A
  // user-written constructor or assignment of the holder's class is judged in
  // its own body.
  // (\p Clearing: the event makes what the object holds lose its entries
  // while a pointer declared to be cleared with them stays (moved out) or is
  // given another value (assigned, exchanged): a removal from each such
  // member, whose pointer must be set to null (DMibActorEntryCleared). An
  // object ended, made again or swapped as a whole takes its pointers with
  // its entries.)
  enum class EClearing : uint8_t { None, Stays, Assigned };
  // (D18: a member function whose body ends or replaces a holder that is the
  // class's own storage is free in its body when it is DECLARED to: a
  // constructor, a destructor, an assignment, DMibReplacesHeldValue or a name
  // of holderReplacingNames, a removing declaration or name of a container;
  // each call is then judged at the call. An undeclared one is reported at
  // its first such operation, with the wording to declare it.)
  const bool bDeclaredReplacing =
      OwnerMethod && (isa<CXXConstructorDecl, CXXDestructorDecl>(OwnerMethod) ||
                      OwnerMethod->isCopyAssignmentOperator() ||
                      OwnerMethod->isMoveAssignmentOperator() ||
                      replacesHeldValue(OwnerMethod) ||
                      localMutatesElements(OwnerMethod, Config, Context));
  bool bBodyReported = false;
  // What the pointer variable \p Variable designates (an address of it, a
  // copy of that address, either of several) points to: of a local pointer
  // nothing else takes, what every store into it gives (a null pointer
  // designates no object); of a pointer member declared DMibOwnedPart, a
  // part of its object; anything else, any object.
  std::function<ELocalRoot(const COperand &, unsigned)> PointeeRoot =
      [&](const COperand &Variable, unsigned Depth) -> ELocalRoot {
    if (Depth >= 8)
      return ELocalRoot::Other;
    if (Variable.Kind == EOperand::Register) {
      const auto Found = Definitions.find(Variable.Id);
      if (Found == Definitions.end())
        return ELocalRoot::Other;
      std::optional<ELocalRoot> Each;
      for (const auto &[Block, Index] : Found->second) {
        const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
        const COperand *From =
            Made.Op == EOp::Addr ? &Made.Target
            : Made.Op == EOp::Move && Made.Operands.size() == 1
                ? &Made.Operands[0]
                : nullptr;
        Each = localJoinRoots(Each, From ? PointeeRoot(*From, Depth + 1)
                                         : ELocalRoot::Other);
      }
      return Each.value_or(ELocalRoot::Other);
    }
    if (Variable.Kind != EOperand::Place && Variable.Kind != EOperand::Address &&
        Variable.Kind != EOperand::Object)
      return ELocalRoot::Other;
    const CPlace &Place = Solver.place(Variable.Id);
    if (Place.Root == ERoot::Local && Place.Path.empty() &&
        !localTaken(Variable.Id)) {
      std::optional<ELocalRoot> Stored;
      for (const CInstruction *Write : Writes.lookup(Variable.Id)) {
        if (Write->Op == EOp::Store && !Write->Operands.empty() &&
            Write->Operands[0].Kind == EOperand::Null)
          continue;
        const ValueDecl *Through = nullptr;
        llvm::DenseSet<unsigned> Seen;
        Stored = localJoinRoots(
            Stored, Write->Op == EOp::Store && !Write->Operands.empty()
                        ? localRootOf(Write->Operands[0], Through, Seen)
                        : ELocalRoot::Other);
      }
      return Stored.value_or(ELocalRoot::Other);
    }
    if (!Place.Path.empty() && Place.Path.back().Kind == EStep::Field &&
        localPartPointer(Place.Path.back().Declaration)) {
      const ValueDecl *Through = nullptr;
      return localPlaceRoot(Place, Place.Path.size() - 1, Through);
    }
    return ELocalRoot::Other;
  };
  // A null pointer on every way to where it is read, which designates no
  // object, so an event on it acts on none: null (also converted), or a load
  // of a local pointer nothing else takes whose every store reaching the
  // load puts a null pointer there (a re-pointed local holds what the stores
  // reaching its load put there, as a view does).
  std::function<bool(const COperand &, unsigned)> NullOnEveryWay =
      [&](const COperand &Value, unsigned Depth) -> bool {
    if (Value.Kind == EOperand::Null ||
        (Value.Kind == EOperand::Number && Value.Id == 0))
      return true;
    if (Value.Kind != EOperand::Register || Depth >= 8)
      return false;
    const auto Found = Definitions.find(Value.Id);
    if (Found == Definitions.end() || Found->second.size() != 1)
      return false;
    const auto [Block, Index] = Found->second.front();
    const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
    if (Made.Op == EOp::Pointer)
      return Made.Operands.size() == 1 &&
             NullOnEveryWay(Made.Operands[0], Depth + 1);
    if (Made.Op == EOp::Move)
      return !Made.Operands.empty() &&
             llvm::all_of(Made.Operands, [&](const COperand &Arm) {
               return NullOnEveryWay(Arm, Depth + 1);
             });
    if (Made.Op != EOp::Load || Made.Target.Kind != EOperand::Place)
      return false;
    const CPlace &Slot = Solver.place(Made.Target.Id);
    if (!((Slot.Root == ERoot::Local && Slot.Path.empty()) ||
          Slot.Root == ERoot::Temporary) ||
        localTaken(Made.Target.Id))
      return false;
    llvm::SmallVector<const CInstruction *, 4> Reaching;
    reachingStores(Made.Target.Id, {Block, Index}, Reaching);
    if (UntrackedPlaces.contains(Made.Target.Id) || Reaching.empty() ||
        llvm::is_contained(Reaching, ReachingEntry) ||
        llvm::is_contained(Reaching, ReachingAll))
      return false;
    return llvm::all_of(Reaching, [&](const CInstruction *Each) {
      return Each->Op == EOp::Store && !Each->Operands.empty() &&
             NullOnEveryWay(Each->Operands[0], Depth + 1);
    });
  };
  auto HolderEvent = [&](unsigned Block, unsigned Index, const Stmt *At,
                         const COperand &Object, QualType Type,
                         bool bPointee, llvm::StringRef How,
                         bool bVirtual = false,
                         std::optional<ELocalRoot> OwnedRoot = std::nullopt,
                         const Expr *ObjectExpr = nullptr,
                         EClearing Clearing = EClearing::None) {
    if (Type.isNull() || NullOnEveryWay(Object, 0))
      return;
    Type = Type.getNonReferenceType();
    if (bPointee) {
      if (!Type->isPointerType())
        return;
      Type = Type->getPointeeType();
    }
    llvm::SmallVector<const FieldDecl *, 2> Members, Flags;
    localHeldBy(Type, Context, Members, Flags);
    // Ended through a pointer to a class with a virtual destructor: what any
    // class of the unit derived from it holds.
    llvm::SmallVector<
        std::pair<llvm::SmallVector<std::pair<unsigned, const void *>, 4>,
                  const FieldDecl *>,
        2>
        ClearedHeld;
    if (Clearing != EClearing::None)
      localClearedHeld(Type, ClearedHeld);
    if ((bPointee || bVirtual) && Members.empty() && Flags.empty())
      if (const CXXRecordDecl *Base = Type->getAsCXXRecordDecl();
          Base && Base->hasDefinition() && Base->getDestructor() &&
          Base->getDestructor()->isVirtual())
        for (const CXXRecordDecl *Derived : localPolymorphicClasses(Context))
          if (Derived->isDerivedFrom(Base))
            localHeldBy(Context.getCanonicalTagType(Derived), Context, Members,
                        Flags);
    if (Members.empty() && Flags.empty() && ClearedHeld.empty())
      return;
    const ValueDecl *Through = nullptr;
    llvm::DenseSet<unsigned> Seen;
    ELocalRoot Root = localRootOf(Object, Through, Seen);
    // A pointer given in a variable (a reference to it): what the stores
    // into that variable point to.
    if (bPointee && (Object.Kind == EOperand::Place ||
                     Object.Kind == EOperand::Object)) {
      std::optional<ELocalRoot> Stored;
      for (const CInstruction *Write : Writes.lookup(Object.Id)) {
        const ELocalRoot Each =
            Write->Op == EOp::Store && !Write->Operands.empty()
                ? localRootOf(Write->Operands[0], Through, Seen)
                : ELocalRoot::Other;
        Stored = localJoinRoots(Stored, Each);
      }
      Root = Stored.value_or(ELocalRoot::Other);
    }
    if (OwnedRoot)
      Root = *OwnedRoot;
    // What a parameter (or, of a member function, its object) the function
    // is declared to end, move from or make an object in designates: the
    // declaration is the contract, each call is judged (not this body).
    bool bReachedThis = false;
    llvm::DenseSet<unsigned> SeenReached;
    const ParmVarDecl *Reached =
        localReachedFrom(Object, bReachedThis, SeenReached, true);
    if (Reached && localArgumentContract(
                       dyn_cast_or_null<FunctionDecl>(Reached->getDeclContext()),
                       static_cast<int>(Reached->getFunctionScopeIndex())) !=
                       ELocalContract::None)
      return;
    if (bReachedThis && OwnerMethod &&
        localArgumentContract(OwnerMethod, -1) != ELocalContract::None)
      return;
    // (Through its members, not through its bytes read as another type.)
    SeenReached.clear();
    localReachedFrom(Object, bReachedThis, SeenReached, false);
    // In a template's instantiation (not an actor class template's own
    // code) only what it was given (reached from a parameter) is judged;
    // what it holds itself (of a class template's member: what `this`
    // reaches through the class's own members, a container's elements, D7)
    // and the work of a placement, swap or exchange function are judged at
    // their callers.
    const bool bOwnStorage =
        (Root == ELocalRoot::This || bReachedThis) && bClassTemplateMember;
    const bool bUndeclaredBody =
        bGenericCode && OwnerMethod && !bPlacementCode &&
        Root != ELocalRoot::Own &&
        (bOwnStorage ||
         (bContainerCode && (Root == ELocalRoot::This || bReachedThis))) &&
        !bDeclaredReplacing;
    if (bGenericCode && !bUndeclaredBody &&
        (bPlacementCode || bContainerCode || Root == ELocalRoot::Own ||
         bOwnStorage))
      return;
    // (The trace: what the object's root is, by the kind of its operand and
    // the instruction or place that makes it.)
    if (localTracing()) {
      std::string Made = "operand " + std::to_string(int(Object.Kind));
      if (Object.Kind == EOperand::Register) {
        if (const CInstruction *Def = definition(Object)) {
          Made += " made by op " + std::to_string(int(Def->Op));
          if (const auto *Named = dyn_cast_or_null<NamedDecl>(Def->Declaration))
            Made += " " + Named->getQualifiedNameAsString();
        }
      } else if (Object.Kind != EOperand::None && Object.Kind != EOperand::Null &&
                 Object.Kind != EOperand::Function &&
                 Object.Kind != EOperand::Number &&
                 Object.Kind != EOperand::Unknown) {
        const CPlace &Place = Solver.place(Object.Id);
        Made += " place root " + std::to_string(int(Place.Root)) + " path " +
                std::to_string(Place.Path.size());
      }
      Trace(At, "N2 judged root " + std::to_string(int(Root)) + " " + Made);
    }
    CLocalView View;
    View.Root = Root;
    View.Through = Through;
    // (The object as written: what is given, or of a member call its
    // object.)
    if (ObjectExpr)
      View.Object = ObjectExpr->IgnoreParenImpCasts();
    else if (const CMemberCall Call = memberCallOf(At, true);
             Call && Call.getImplicitObjectArgument())
      View.Object = Call.getImplicitObjectArgument();
    else if (const auto *Written = dyn_cast_or_null<Expr>(At))
      View.Object = Written->IgnoreParenImpCasts();
    // DMibActorEntryCleared: each member it holds whose pointer must be set
    // to null around the event (a constructor or destructor on its own
    // object is exempt).
    if (!ClearedHeld.empty()) {
      llvm::SmallVector<std::pair<unsigned, const void *>, 4> Whole;
      llvm::SmallVector<unsigned, 4> Slots;
      bool bDesignated = false;
      // (A pointer given in a variable: what it points to.)
      if (bPointee && (Object.Kind == EOperand::Place ||
                       Object.Kind == EOperand::Object)) {
        Whole.push_back({2, reinterpret_cast<const void *>(
                                static_cast<uintptr_t>(Object.Id))});
        Slots.push_back(Object.Id);
        bDesignated = true;
      } else
        bDesignated = localDesignation(Object, Whole, Slots);
      for (const auto &[Path, Member] : ClearedHeld) {
        View.Declared = Member;
        View.Phases = localEntriesPhases(Member).value_or(0);
        if (const char *Reason =
                localAuthority(IR.Blocks[Block].Instructions[Index], View);
            Reason && llvm::StringRef(Reason) == "constructor-or-destructor")
          continue;
        auto Designated = Whole;
        Designated.append(Path.begin(), Path.end());
        for (const FieldDecl *Pointer : entryClearedPointers(Member))
          if (!bDesignated ||
              !localClearedOf(Block, Index, Designated, Slots, Member, Pointer,
                              Clearing == EClearing::Stays))
            Record(Block, Index, At, Pointer,
                   "'" + Member->getNameAsString() +
                       "' loses its entries here, its object " + How.str() +
                       ", but '" + Pointer->getNameAsString() +
                       "', declared to be cleared with the entry it points "
                       "to (DMibActorEntryCleared), isn't set to null on "
                       "every way to it with nothing that can set it again "
                       "between, or on every way from it before anything can "
                       "read it (names rule N4)");
      }
      View.Phases = 0;
    }
    for (const FieldDecl *Flag : Flags) {
      View.Declared = Flag;
      // (The function's own storage, a constructor or destructor on its
      // own object: what localAuthority allows without a phase.)
      if (const char *Reason =
              localAuthority(IR.Blocks[Block].Instructions[Index], View)) {
        Trace(At, std::string("N2 allowed ") + Reason);
        return;
      }
      if (bUndeclaredBody) {
        if (bBodyReported)
          return;
        bBodyReported = true;
      }
      Record(Block, Index, At, Flag,
             "'" + Flag->getNameAsString() +
                 "', the flag of a phase, which is only ever set to true, is "
                 "held by what is " +
                 How.str() + " here" +
                 (bUndeclaredBody
                      ? ", in '" + OwnerMethod->getNameAsString() +
                            "', which isn't declared to end or replace what "
                            "it holds; declare it"
                      : std::string()) +
                 " (names rule N2, the flags)");
      return;
    }
    for (const FieldDecl *Member : Members) {
      const std::optional<unsigned> Phases = localEntriesPhases(Member);
      if (!Phases)
        continue;
      View.Declared = Member;
      View.Phases = *Phases;
      if (const char *Reason =
              localAuthority(IR.Blocks[Block].Instructions[Index], View)) {
        Trace(At, std::string("N2 allowed ") + Reason);
        continue;
      }
      if (bUndeclaredBody) {
        if (bBodyReported)
          return;
        bBodyReported = true;
        Record(Block, Index, At, Member,
               localWhat(Member, *Phases) + ", but what holds it is " +
                   How.str() + " here, in '" + OwnerMethod->getNameAsString() +
                   "', which isn't declared to end or replace what it holds "
                   "(DMibReplacesHeldValue, a name of holderReplacingNames, "
                   "or a removing declaration of a container), so its "
                   "callers can't be judged; declare it (names rule N2)");
        return;
      }
      Record(Block, Index, At, Member,
             localWhat(Member, *Phases) + ", but what holds it is " +
                 How.str() +
                 " here without the authority of those phases on its own "
                 "object (names rule N2)");
      return;
    }
  };

  // Each instruction a holder operation can be, by the declarations it
  // calls; what the object it acts on is, by its place root (localRootOf).
  for (unsigned Block = 0; Block < IR.Blocks.size(); ++Block)
    for (unsigned Index = 0; Index < IR.Blocks[Block].Instructions.size();
         ++Index) {
      const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
      auto Source = [&](unsigned k) -> const Expr * {
        return k < Made.OperandSources.size()
                   ? dyn_cast_or_null<Expr>(Made.OperandSources[k])
                   : nullptr;
      };
      auto OperandOf = [&](const Expr *Given) -> int {
        for (unsigned k = 0; Given && k < Made.Operands.size(); ++k)
          if (Source(k) && Source(k)->IgnoreParenImpCasts() ==
                               Given->IgnoreParenImpCasts())
            return static_cast<int>(k);
        return -1;
      };
      // What an owner owns ends with it (not what an actor owns, which its
      // own destructor ends).
      // D20: a local owner that holds nothing on every way to the event ends
      // nothing: made by default or from a null pointer, and no write that
      // reaches the event (an assignment, a non-const call, an address given)
      // since, nor a way round to it again that doesn't make it again.
      auto HoldsNothing = [&](unsigned EventBlock, unsigned EventIndex,
                              const COperand &Owner) {
        if (Owner.Kind != EOperand::Place && Owner.Kind != EOperand::Object)
          return false;
        const CPlace &Place = Solver.place(Owner.Id);
        if ((Place.Root != ERoot::Local && Place.Root != ERoot::Temporary) ||
            !Place.Path.empty())
          return false;
        // (The blocks reached from \p From, not going through \p Stop.)
        auto ReachedFrom = [&](unsigned From, unsigned Stop) {
          llvm::DenseSet<unsigned> Seen;
          llvm::SmallVector<unsigned, 8> Work{From};
          while (!Work.empty()) {
            const unsigned Each = Work.pop_back_val();
            for (const CEdge &Edge : IR.Blocks[Each].Successors)
              if (Seen.insert(Edge.Block).second && Edge.Block != Stop)
                Work.push_back(Edge.Block);
          }
          return Seen;
        };
        unsigned MadeBlock = ~0u;
        bool bMade = false;
        // The writes of the whole object (a construction, an assignment's
        // call whose target it is): a construction by default or from a null
        // pointer, the only one.
        for (const CInstruction *Write : Writes.lookup(Owner.Id)) {
          if (Write->Op != EOp::Construct ||
              !(Write->Operands.empty() ||
                (Write->Operands.size() == 1 &&
                 (Write->Operands[0].Kind == EOperand::Null ||
                  (Write->Operands[0].Kind == EOperand::Number &&
                   Write->Operands[0].Id == 0)))) ||
              bMade)
            return false;
          for (unsigned B = 0; B < IR.Blocks.size(); ++B)
            for (const CInstruction &Each : IR.Blocks[B].Instructions)
              if (&Each == Write)
                MadeBlock = B;
          bMade = true;
        }
        for (const CUse &Use : Uses.lookup(Owner.Id)) {
          if (Use.Block == EventBlock && Use.Index == EventIndex)
            continue;
          const CInstruction &User =
              IR.Blocks[Use.Block].Instructions[Use.Index];
          switch (User.Op) {
          case EOp::Decl:
          case EOp::Ends:
          case EOp::Unwound:
          case EOp::EndLife:
          case EOp::Point:
          case EOp::InitDone:
            continue;
          case EOp::Construct:
            return false;
          case EOp::Call: {
            const auto *Method =
                dyn_cast_or_null<CXXMethodDecl>(User.Declaration);
            if (Use.Operand == 0 && Method && Method->isConst())
              continue;
            // (A use after the event, on no way to it, changes nothing it
            // ends.)
            const bool bAfter =
                Use.Block == EventBlock
                    ? Use.Index > EventIndex
                    : !ReachedFrom(Use.Block, ~0u).contains(EventBlock);
            if (bAfter && !(Use.Block == EventBlock &&
                            ReachedFrom(EventBlock, ~0u).contains(EventBlock)))
              continue;
            return false;
          }
          case EOp::Load:
            continue;
          case EOp::Field:
          case EOp::Base:
          case EOp::Element:
          case EOp::Deref:
          case EOp::Addr:
          case EOp::Store:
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
          case EOp::Param:
          case EOp::CatchParam:
          case EOp::FormFn:
          case EOp::Default:
          case EOp::Unknown:
            return false;
          }
        }
        // (Made before the event, and the event not on a way round to
        // itself that doesn't make it again.)
        return bMade &&
               (MadeBlock == EventBlock ||
                ReachedFrom(MadeBlock, ~0u).contains(EventBlock)) &&
               !ReachedFrom(EventBlock, MadeBlock).contains(EventBlock);
      };
      // What an owner owns ends with it (not what an actor owns, which its
      // own destructor ends).
      auto OwnerEnds = [&](const Stmt *At, const COperand &Owner,
                           QualType Owned, llvm::StringRef How) {
        if (Owned.isNull() || localFrameworkActor(Owned->getAsCXXRecordDecl()))
          return;
        if (HoldsNothing(Block, Index, Owner))
          return;
        // What an owner owns: of the function's own local owner made from a
        // new object (a construction function's call), its own storage; of
        // any other local owner, any object; of an owner member, its object.
        std::optional<ELocalRoot> OwnedRoot;
        if (Owner.Kind != EOperand::Register && Owner.Kind != EOperand::None &&
            Owner.Kind != EOperand::Null && Owner.Kind != EOperand::Function &&
            Owner.Kind != EOperand::Number && Owner.Kind != EOperand::Unknown)
          if (const CPlace &Place = Solver.place(Owner.Id);
              (Place.Root == ERoot::Local || Place.Root == ERoot::Temporary) &&
              Place.Path.empty()) {
            const auto &Made0 = Writes.lookup(Owner.Id);
            // (An owner parameter by value: its caller gave it, with what it
            // owns, to the function: its own storage, also in a coroutine,
            // whose frame's copy is made from it.)
            const Decl *Anchor = anchorKindOf(Place.Root) == EAnchorKind::Declaration
                                     ? Place.anchorDecl()
                                     : nullptr;
            if (isa_and_nonnull<ParmVarDecl>(Anchor))
              OwnedRoot = ELocalRoot::Own;
            else
            OwnedRoot = !Made0.empty() &&
                                llvm::all_of(Made0,
                                             [](const CInstruction *Write) {
                                               return Write->Op == EOp::Call &&
                                                      isConstructionFunction(
                                                          dyn_cast_or_null<
                                                              FunctionDecl>(
                                                              Write
                                                                  ->Declaration));
                                             })
                            ? ELocalRoot::Own
                            : ELocalRoot::Other;
          }
        HolderEvent(Block, Index, At, Owner, Owned, false, How, false,
                    OwnedRoot);
      };
      switch (Made.Op) {
      case EOp::Call:
      case EOp::Construct: {
        // What it makes where its result goes: made again there (a
        // placement), unless it is the function's own storage or a
        // constructor's member.
        // A placement `new`: what it is given is made again where it is.
        if (const auto *New = dyn_cast_or_null<CXXNewExpr>(Made.Source);
            New && Made.Op == EOp::Call && New->getNumPlacementArgs() > 0 &&
            Made.Operands.size() > 1) {
          // (The place as `void *`: the same place.)
          COperand Where = Made.Operands[1];
          if (const CInstruction *Cast = definition(Where);
              Cast && Cast->Op == EOp::Pointer &&
              static_cast<EPointer>(Cast->Kind) == EPointer::Bits &&
              !Cast->Operands.empty())
            if (const auto *Converted =
                    dyn_cast_or_null<CastExpr>(Cast->Source);
                Converted && Converted->getType()->isPointerType() &&
                Converted->getType()->getPointeeType()->isVoidType())
              Where = Cast->Operands[0];
          HolderEvent(Block, Index, New, Where,
                      Context.getPointerType(New->getAllocatedType()), true,
                      "made again by a placement new");
        }
        const auto *Callee = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
        if (!Callee || (Made.Op == EOp::Call &&
                        callNotNamed(static_cast<ECall>(Made.Kind))))
          break;
        const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
        const unsigned Offset =
            Made.Op == EOp::Call && Method &&
                    Method->isImplicitObjectMemberFunction() &&
                    !isa<CXXConstructorDecl>(Method)
                ? 1
                : 0;
        // Arguments bound to an rvalue reference that isn't const: moved
        // out (an owner moved: what it owns leaves with it). A user-written
        // constructor or assignment is judged in its own body.
        // (A parameter declared DMibForwardsArgument gives its argument
        // back: binding to it moves nothing, D15.)
        const int Forwarded = localForwardedParameter(Callee);
        if (!localUserWritten(Callee))
          for (unsigned k = Offset; k < Made.Operands.size() &&
                                    k - Offset < Callee->getNumParams();
               ++k) {
            if (static_cast<int>(k - Offset) == Forwarded)
              continue;
            const QualType Type = Callee->getParamDecl(k - Offset)->getType();
            const Expr *Given = Source(k);
            if (!Given || !Type->isRValueReferenceType() ||
                Type.getNonReferenceType().isConstQualified() ||
                !Given->IgnoreParenImpCasts()->isXValue())
              continue;
            if (const CXXRecordDecl *Owner =
                    Given->getType()->getAsCXXRecordDecl();
                Owner && Owner->hasDefinition() &&
                !ownedType(Owner).isNull()) {
              OwnerEnds(Given, Made.Operands[k], ownedType(Owner),
                        "moved out with its owner");
              continue;
            }
            HolderEvent(Block, Index, Given, Made.Operands[k], Given->getType(),
                        false, "moved out", false, std::nullopt, nullptr,
                        EClearing::Stays);
          }
        // Given to a parameter (or, of a member function, as its object)
        // the callee is declared to end, move from or make an object in:
        // what it designates is ended, moved out or made again here.
        {
          const auto How = [](ELocalContract Contract) -> llvm::StringRef {
            switch (Contract) {
            case ELocalContract::Ends:
              return "ended by a function declared to end it";
            case ELocalContract::MovesFrom:
              return "moved out by a function declared to move from it";
            case ELocalContract::ConstructsInPlace:
              return "made again by a function declared to make an object "
                     "there";
            case ELocalContract::None:
              break;
            }
            return "";
          };
          if (Offset == 1 && !Made.Operands.empty())
            if (const ELocalContract Contract =
                    localArgumentContract(Callee, -1);
                Contract != ELocalContract::None)
              HolderEvent(Block, Index, Made.Source, Made.Operands[0],
                          Context.getCanonicalTagType(Method->getParent()),
                          false, How(Contract), false, std::nullopt, nullptr,
                          Contract == ELocalContract::MovesFrom
                              ? EClearing::Stays
                              : EClearing::None);
          for (unsigned k = Offset; k < Made.Operands.size() &&
                                    k - Offset < Callee->getNumParams();
               ++k) {
            const ELocalContract Contract =
                localArgumentContract(Callee, static_cast<int>(k - Offset));
            const Expr *Given = Source(k);
            if (Contract == ELocalContract::None || !Given)
              continue;
            const QualType Type = Callee->getParamDecl(k - Offset)->getType();
            // A pointer given by reference: the variable holding it.
            COperand Object = Made.Operands[k];
            if (Type->isReferenceType() &&
                Type.getNonReferenceType()->isPointerType() &&
                Object.Kind == EOperand::Address)
              Object.Kind = EOperand::Place;
            // (By the argument's own type, before it is converted to the
            // parameter's.)
            const QualType Own = Given->IgnoreParenImpCasts()->getType();
            HolderEvent(Block, Index, Given, Object, Own,
                        Own->isPointerType(), How(Contract),
                        Contract == ELocalContract::Ends, std::nullopt, nullptr,
                        Contract == ELocalContract::MovesFrom
                            ? EClearing::Stays
                            : EClearing::None);
          }
        }
        // A collection or a holder given by a changeable reference or pointer
        // to a parameter of a function declared a phase function, which may
        // act on it there: the caller's own object, by its type, whether or
        // not it is a name the rule follows (D6). (A parameter declared
        // DMibActorEntries given a followed name is judged as its use.) Of a
        // holder of a phase flag too.
        if (contextPhases(Callee))
          for (unsigned k = Offset; k < Made.Operands.size() &&
                                    k - Offset < Callee->getNumParams();
               ++k) {
            const ParmVarDecl *Parameter = Callee->getParamDecl(k - Offset);
            llvm::SmallVector<const FieldDecl *, 2> Members;
            if (!localPhaseParameterJudged(Parameter, Context, Members) ||
                D6Judged.contains({&Made, k}))
              continue;
            const ValueDecl *Through = nullptr;
            llvm::DenseSet<unsigned> Seen;
            // (A pointer given by a reference or a pointer to const, which
            // the function can't point elsewhere: it acts on what the pointer
            // points to, which is judged.)
            const QualType Given = Parameter->getType();
            const QualType Referent =
                Given->isReferenceType() ? Given.getNonReferenceType()
                : Given->isPointerType() ? Given->getPointeeType()
                                         : QualType();
            const ELocalRoot Root =
                !Referent.isNull() && Referent->isPointerType() &&
                        Referent.isConstQualified()
                    ? PointeeRoot(Made.Operands[k], 0)
                    : localRootOf(Made.Operands[k], Through, Seen);
            if (OwnForPhaseCall(Root, Through))
              continue;
            const Stmt *At = Source(k) ? Source(k) : Made.Source;
            Record(Block, Index, At, Parameter,
                   "'" + Parameter->getNameAsString() +
                       "' of the phase function '" +
                       Callee->getNameAsString() +
                       "', which may act on what it is given in that phase, "
                       "is given here what isn't shown to be this actor's "
                       "own" +
                       (Members.empty()
                            ? std::string()
                            : " (it holds '" +
                                  Members.front()->getNameAsString() + "')") +
                       " (names rule D6)");
          }
        if (Made.Op != EOp::Call)
          break;
        // Assigned (an owner assigned: what it owned ends).
        if (Method && Offset == 1 && !Made.Operands.empty() &&
            Method->getOverloadedOperator() == OO_Equal) {
          if (!ownedType(Method->getParent()).isNull()) {
            OwnerEnds(Made.Source, Made.Operands[0],
                      ownedType(Method->getParent()),
                      "ended by its owner's reset");
            break;
          }
          if (!localUserWritten(Method))
            HolderEvent(Block, Index, Made.Source, Made.Operands[0],
                        Context.getCanonicalTagType(Method->getParent()), false,
                        "assigned", false, std::nullopt, nullptr,
                        EClearing::Assigned);
          break;
        }
        const auto *Call = dyn_cast_or_null<CallExpr>(Made.Source);
        if (Call) {
          // Swapped, exchanged.
          if (const auto [Left, Right] = swappedArguments(Call); Left) {
            for (const Expr *Each : {Left, Right})
              if (const int k = OperandOf(Each); k >= 0)
                HolderEvent(Block, Index, Call, Made.Operands[k],
                            Each->getType(), false, "swapped", false,
                            std::nullopt, Each);
            break;
          }
          if (Callee->getIdentifier() &&
              isExchangeFunction(Callee->getName()) &&
              Call->getNumArgs() == 2) {
            if (const int k = OperandOf(Call->getArg(0)); k >= 0)
              HolderEvent(Block, Index, Call, Made.Operands[k],
                          Call->getArg(0)->getType(), false, "exchanged",
                          false, std::nullopt, Call->getArg(0),
                          EClearing::Assigned);
            break;
          }
          // Its bytes written or converted, given by reference or by a
          // pointer not converted already (a conversion to no class is the
          // event where it is made).
          if (localBytesFunction(Callee) ||
              placementOfCallee(Callee) == EPlacement::Writes) {
            for (unsigned k = 0; k < Made.Operands.size(); ++k) {
              const Expr *Given = Source(k);
              const CInstruction *Value =
                  Made.Operands[k].Kind == EOperand::Register
                      ? definition(Made.Operands[k])
                      : nullptr;
              if (!Given || (Value && Value->Op == EOp::Pointer))
                continue;
              // A pointer given by reference (`bit_cast(const From &)`): the
              // variable holding it is what the operand designates.
              const bool bByReference =
                  k >= Offset && k - Offset < Callee->getNumParams() &&
                  Callee->getParamDecl(k - Offset)->getType()->isReferenceType();
              COperand Object = Made.Operands[k];
              if (bByReference && Object.Kind == EOperand::Address)
                Object.Kind = EOperand::Place;
              HolderEvent(Block, Index, Given, Object, Given->getType(),
                          Given->getType()->isPointerType(),
                          "converted or written as bytes");
            }
            break;
          }
          // (Made again or ended in place: by the callee's contract, above.)
          if (placementOfCallee(Callee) != EPlacement::None)
            break;
        }
        if (!Method || Offset != 1 || Made.Operands.empty() ||
            isa<CXXDestructorDecl>(Method))
          break;
        const QualType Object = Context.getCanonicalTagType(Method->getParent());
        // The object of a member function qualified `&&` that isn't const:
        // moved out.
        if (Method->getRefQualifier() == RQ_RValue && !Method->isConst()) {
          HolderEvent(Block, Index, Made.Source, Made.Operands[0], Object,
                      false, "moved out", false, std::nullopt, nullptr,
                      EClearing::Stays);
          break;
        }
        // An owner's reset or clear: what it owns ends.
        if (!ownedType(Method->getParent()).isNull() &&
            replacesHeld(Method, Method->getParent())) {
          OwnerEnds(Made.Source, Made.Operands[0],
                    ownedType(Method->getParent()),
                    "ended by its owner's reset");
          break;
        }
        // A function declared to replace or end what its object holds by
        // value (replacesHeldValue: DMibReplacesHeldValue, or by its name for
        // a class that can't be annotated: `mp_State.f_CreateNew()` of an
        // optional), with its body here or not, of a class that holds a
        // holder's members by value (not through a pointer): what it holds
        // ends (a container's are its declared functions). An undeclared one
        // isn't seen: its body, here or not, isn't read.
        const auto [Container, Element] =
            localAnnotatedContainer(Method->getParent());
        // D22: a call on the function's own object (`this`, explicit or
        // implied) of a member function of the same class or a base of it,
        // classified only by name (holderReplacingNames), is no event: the
        // callee's body is judged where it is written, with its own phases.
        // A callee DECLARED DMibReplacesHeldValue stays an event on `this`.
        bool bOwnByName = false;
        if (OwnerMethod && !replacesHeldValueDeclared(Method) &&
            (OwnerMethod->getParent() == Method->getParent() ||
             (OwnerMethod->getParent()->hasDefinition() &&
              OwnerMethod->getParent()->isDerivedFrom(Method->getParent())))) {
          llvm::SmallVector<std::pair<unsigned, const void *>, 4> Designated;
          llvm::SmallVector<unsigned, 2> Slots;
          bOwnByName =
              localDesignation(Made.Operands[0], Designated, Slots) &&
              !Designated.empty() &&
              Solver.place(static_cast<unsigned>(reinterpret_cast<uintptr_t>(
                               Designated.front().second)))
                      .Root == ERoot::This &&
              llvm::all_of(llvm::drop_begin(Designated),
                           [](const auto &Step) { return Step.first == 3; });
        }
        if (!Container && !isListedContainer(Object, Context) && !bOwnByName &&
            replacesHeldValue(Method) &&
            (localHoldsHolderByValue(Method->getParent(), Context) ||
             localContainerOfHolders(Method->getParent()))) {
          HolderEvent(Block, Index, Made.Source, Made.Operands[0], Object,
                      false,
                      "replaced by its own '" + Method->getNameAsString() + "'");
          break;
        }
        // A container of such objects loses one (an annotated collection's
        // own removal is judged as its name's).
        if (!isListedContainer(Object, Context) &&
            !(Container && Element != LocalNoElement))
          break;
        if (Made.Operands[0].Kind != EOperand::Register &&
            Made.Operands[0].Kind != EOperand::None &&
            Made.Operands[0].Kind != EOperand::Null &&
            Made.Operands[0].Kind != EOperand::Function &&
            Made.Operands[0].Kind != EOperand::Number &&
            Made.Operands[0].Kind != EOperand::Unknown) {
          const CPlace &Place = Solver.place(Made.Operands[0].Id);
          if (!Place.Path.empty() && Place.Path.back().Kind == EStep::Field &&
              localEntriesPhases(Place.Path.back().Declaration))
            break;
        }
        CListUse Use;
        Use.Callee = Method;
        Use.Call = memberCallOf(Made.Source, true);
        Use.Collection = Object;
        // (A buffer owner's removing names move its elements as well: a
        // closed switch over what the lists and declarations say.)
        bool bRemoves = false;
        switch (localEffectOf(Use, Config, Context, nullptr, nullptr).Effect) {
        case EListEffect::Removes:
        case EListEffect::Consumes:
          bRemoves = true;
          break;
        // (A buffer owner's functions that relocate its elements: a removing
        // name of the lists shrinks it, an adding one only moves them.)
        case EListEffect::MovesElements:
          bRemoves = Config.Lists && Method->getIdentifier() &&
                     matchesNamePattern(identifierTextOf(Method),
                                        Config.Lists->RemovingMethods);
          break;
        case EListEffect::ConstObject:
        case EListEffect::Lookup:
        case EListEffect::Adds:
        case EListEffect::MakesValue:
        case EListEffect::ElementAccess:
        case EListEffect::Harmless:
        case EListEffect::Copies:
        case EListEffect::MakesIterator:
        case EListEffect::MakesView:
        case EListEffect::NotListed:
        case EListEffect::IsCollection:
        case EListEffect::GivesUnfollowed:
        case EListEffect::Virtual:
        case EListEffect::GivenCallable:
        case EListEffect::UnlinksEntry:
          break;
        }
        if (!bRemoves)
          break;
        llvm::SmallVector<QualType, 2> Elements;
        localElementTypes(Object, Config, Context, Elements);
        for (const QualType &Each : Elements)
          HolderEvent(Block, Index, Made.Source, Made.Operands[0], Each, false,
                      "removed from a container, which ends it,");
        break;
      }
      // Ended: by `delete`, or by its destructor called explicitly.
      case EOp::EndLife: {
        QualType Ended;
        llvm::StringRef How = "ended";
        if (const auto *Delete = dyn_cast_or_null<CXXDeleteExpr>(Made.Source)) {
          Ended = Delete->getDestroyedType();
          How = "ended by delete";
        } else if (const CMemberCall Call = memberCallOf(Made.Source);
                   Call && Call.getMethodDecl())
          Ended = Context.getCanonicalTagType(Call.getMethodDecl()->getParent());
        if (!Ended.isNull())
          HolderEvent(Block, Index, Made.Source, Made.Target, Ended,
                      false, How, /*bVirtual=*/true);
        break;
      }
      // Its address converted to no class (a pointer to what isn't a class,
      // an integer).
      case EOp::Pointer: {
        const auto *Cast = dyn_cast_or_null<CastExpr>(Made.Source);
        const auto Kind = static_cast<EPointer>(Made.Kind);
        if (!Cast || Made.Operands.empty())
          break;
        const QualType To = Cast->getType();
        // (A pointer's bits read as a pointer, `__builtin_bit_cast(T *, p)`,
        // which the lowering makes a pointer from an integer: the cast of its
        // bits it is, unless to a pointer to the same type.)
        const QualType From = Cast->getSubExpr()->getType();
        const bool bPointerBits =
            Kind == EPointer::FromInt && From->isPointerType() &&
            !(To->isPointerType() &&
              Context.hasSameUnqualifiedType(To->getPointeeType(),
                                             From->getPointeeType()));
        if (Kind != EPointer::Bits && Kind != EPointer::ToInt &&
            Kind != EPointer::Dynamic && !bPointerBits)
          break;
        // (To a pointer to const: only read; in a template's instantiation:
        // its caller's.) To a pointer to a class its own isn't derived from
        // or a base of (its bytes read as another class, a reinterpretation):
        // as to no class.
        const bool bOtherClass =
            (Kind == EPointer::Bits || bPointerBits) &&
            ((To->isPointerType() && To->getPointeeType()->getAsCXXRecordDecl() &&
              !To->getPointeeType().isConstQualified()) ||
             (Cast->isGLValue() && To->getAsCXXRecordDecl() &&
              !To.isConstQualified()));
        if (bGenericCode ||
            (!To->isIntegerType() && !bOtherClass &&
             !(To->isPointerType() &&
               !To->getPointeeType()->getAsCXXRecordDecl() &&
               !To->getPointeeType().isConstQualified())))
          break;
        // (A reference reinterpreted: the object itself.)
        HolderEvent(Block, Index, Cast, Made.Operands[0],
                    Cast->getSubExpr()->getType(),
                    Cast->getSubExpr()->getType()->isPointerType(),
                    bOtherClass ? "converted to an address of another class"
                                : "converted to an address of no class");
        break;
      }
      // A default argument's value given to its parameter: moved out when
      // the parameter is an rvalue reference to non-const.
      case EOp::Ret:
        if (const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(IR.Owner);
            Parameter && !Made.Operands.empty() &&
            Parameter->getType()->isRValueReferenceType() &&
            !Parameter->getType().getNonReferenceType().isConstQualified())
          if (const Expr *Given = Source(0);
              Given && Given->IgnoreParenImpCasts()->isXValue())
            HolderEvent(Block, Index, Given, Made.Operands[0], Given->getType(),
                        false, "moved out", false, std::nullopt, nullptr,
                        EClearing::Stays);
        break;
      case EOp::Field:
      case EOp::Base:
      case EOp::Element:
      case EOp::Deref:
      case EOp::Addr:
      case EOp::Load:
      case EOp::Store:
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

  // A cast that takes the const away from a collection that no name the
  // rule follows reaches, or that makes a changeable collection of a pointer
  // to no class (`void *`, bytes): reported (outside a template's
  // instantiation).
  // D19: only GENERIC code is exempt: in the template's pattern the type the
  // cast converts is not known to be a container (a bare template parameter,
  // a dependent name, a decltype). A type the pattern names by its class
  // template (an actor class template's `TCMap<t_CKey, CE> const &fp_C()
  // const`) is reported in the instantiation.
  const auto *Function = dyn_cast_or_null<FunctionDecl>(IR.Owner);
  const FunctionDecl *Pattern =
      Function ? Function->getTemplateInstantiationPattern() : nullptr;
  llvm::DenseMap<unsigned, QualType> PatternTypes;
  if (Pattern && Pattern->getBody()) {
    llvm::SmallVector<const Stmt *, 32> Work{Pattern->getBody()};
    while (!Work.empty()) {
      const Stmt *Each = Work.pop_back_val();
      if (!Each)
        continue;
      if (const auto *Cast = dyn_cast<ExplicitCastExpr>(Each))
        PatternTypes.try_emplace(Cast->getBeginLoc().getRawEncoding(),
                                 Cast->getType());
      for (const Stmt *Child : childrenOnce(Each))
        Work.push_back(Child);
    }
  }
  // Whether the cast written at \p Source is generic code: in the pattern
  // the class its result designates isn't named by a class template.
  auto GenericCast = [&](const Stmt *Source) {
    if (!Pattern)
      return false;
    if (!Pattern->getBody())
      return true;
    const auto Found =
        Source ? PatternTypes.find(Source->getBeginLoc().getRawEncoding())
               : PatternTypes.end();
    if (Found == PatternTypes.end())
      return true;
    QualType Written = Found->second.getNonReferenceType();
    while (Written->isPointerType())
      Written = Written->getPointeeType();
    Written = Written.getCanonicalType();
    // (A class named by its template, or a class: known.)
    return !(isa<RecordType>(Written) ||
             isa<TemplateSpecializationType>(Written) ||
             isa<InjectedClassNameType>(Written));
  };
  for (unsigned Block = 0; Block < IR.Blocks.size(); ++Block)
    for (unsigned Index = 0; Index < IR.Blocks[Block].Instructions.size();
         ++Index) {
      const CInstruction &Made = IR.Blocks[Block].Instructions[Index];
      if (GenericCast(Made.Source))
        continue;
      if (const auto *Cast = dyn_cast_or_null<CastExpr>(Made.Source);
          Made.Op == EOp::Pointer &&
          static_cast<EPointer>(Made.Kind) == EPointer::Bits && Cast &&
          !ReachedUnconst.contains({Block, Index}) && !Made.Operands.empty() &&
          localConstCastAway(Made.Operands[0]) &&
          Cast->getType()->isPointerType() &&
          !Cast->getType()->getPointeeType().isConstQualified() &&
          Cast->getSubExpr()->getType()->isPointerType() &&
          !Cast->getSubExpr()->getType()->getPointeeType()->getAsCXXRecordDecl())
        if (const auto *Class =
                Cast->getType()->getPointeeType()->getAsCXXRecordDecl()) {
          // (The collection's class or one derived from it.)
          if (localCollectionClass(Class, Context))
            Record(Block, Index, Made.Source, Class,
                   "a pointer to no class is made here a changeable "
                   "collection, which the names rule can't follow to its name "
                   "(names rule N1f)");
        }
      if (Made.Op != EOp::Pointer ||
          static_cast<EPointer>(Made.Kind) != EPointer::Unconst ||
          Made.ObjectType.isNull() || ReachedUnconst.contains({Block, Index}))
        continue;
      const QualType Type = Made.ObjectType.getNonReferenceType();
      const auto *Class = Type->getAsCXXRecordDecl();
      if (!Class)
        continue;
      const auto [Container, Element] = localAnnotatedContainer(Class);
      if (isListedContainer(Type, Context) ||
          (Container == Class && Element != LocalNoElement))
        Record(Block, Index, Made.Source, Class,
               "the const of a collection is cast away here, through a view "
               "the names rule can't follow to its name (names rule N1f)");
    }
}

void CVerification::judgeRootWithoutInstructions() {
  if (llvm::all_of(IR.Blocks, [](const CBlock &Block) {
        return Block.Instructions.empty();
      }))
    keptUses();
}

void CVerification::visit(unsigned Block, unsigned Index, CState &S) {
  CurrentBlock = Block;
  CurrentIndex = Index;
  const CInstruction &Instruction = IR.Blocks[Block].Instructions[Index];
  collectionParts(Instruction, S);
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
  // The local rule of DMibActorEntries: its reports at this instruction,
  // each once.
  if (!LocalFound)
    localUses();
  if (const auto It = LocalFound->find({Block, Index}); It != LocalFound->end()) {
    for (const CLocalFinding &Each : It->second) {
      CRowFinding Finding;
      Finding.Kind = CRowFinding::EKind::Changed;
      Finding.Annotation = EAnnotation::LocalEntries;
      Finding.At = Each.At;
      Finding.Anchor = Each.Anchor;
      Finding.Declared = Each.Declared;
      Finding.Text = Each.Text;
      fixedWhere(Instruction, Finding.Where, Finding.WhereKind);
      Report(Finding);
    }
    LocalFound->erase(It);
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
  // `DMibAdvancesWithin`: what this instruction does to the pointer a
  // parameter declared so refers to.
  advances(Instruction);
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
                CCaptureCredits *Credits, CDefaultSolutions *Defaults,
                const CLocalEntriesConfig *Local) {
  auto Verification = std::make_shared<CVerification>(
      Rows, Solver, Context, Types, std::move(Report), Credits);
  Verification->Solutions = Defaults;
  Verification->LocalConfig = Local;
  Verification->outside();
  Verification->judgeRootWithoutInstructions();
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
