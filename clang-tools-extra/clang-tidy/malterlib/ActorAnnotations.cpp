//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "ActorAnnotations.h"
#include "ASTSnapshot.h"
#include "CheckedAccess.h"
#include "AnnotationVerifier.h"
#include "CoroutineUtils.h"
#include "FlowLowering.h"
#include "ListEffects.h"
#include "OncePerTypeVisitor.h"
#include "StorageModel.h"
#include "ValueFlow.h"
#include "clang/AST/Attr.h"
#include "clang/AST/DeclObjC.h"
#include "clang/AST/ParentMapContext.h"
#include "clang/AST/RecursiveASTVisitor.h"
#include "clang/AST/StmtCXX.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/ScopeExit.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/Support/SaveAndRestore.h"
#include <functional>
#include <optional>

namespace clang::tidy::malterlib {

/// Each name that the arguments of \p Attribute list, like "Destroy" and
/// "StopApp" of "Destroy, StopApp", with the phase it names (0: none).
static void forEachPhaseName(
    const AnnotateAttr *Attribute,
    llvm::function_ref<void(StringRef Name, unsigned Phase)> Each) {
  for (const Expr *Argument : Attribute->args()) {
    // A wide or UTF-16/32 literal names nothing, like an argument that isn't
    // a literal.
    const std::optional<StringRef> Text = literalTextOf(Argument);
    if (!Text)
      continue;
    llvm::SmallVector<StringRef, 4> Names;
    Text->split(Names, ',', -1, false);
    for (StringRef Name : Names) {
      Name = Name.trim();
      if (Name.equals_insensitive("Destroy"))
        Each(Name, ActorPhase_Destroy);
      else if (Name.equals_insensitive("StopApp"))
        Each(Name, ActorPhase_StopApp);
      else if (Name.equals_insensitive("Owner"))
        Each(Name, ActorPhase_Owner);
      else
        Each(Name, 0);
    }
  }
}

/// The phases that the arguments of \p Attribute name, like "Destroy,
/// StopApp".
static unsigned parsePhases(const AnnotateAttr *Attribute) {
  unsigned Phases = 0;
  forEachPhaseName(Attribute,
                   [&](StringRef, unsigned Phase) { Phases |= Phase; });
  return Phases;
}

std::optional<llvm::StringRef> phaseAnnotationMacro(llvm::StringRef Kind) {
  if (Kind == AnnotationActorEntries)
    return llvm::StringRef("DMibActorEntries");
  if (Kind == AnnotationActorPhase)
    return llvm::StringRef("DMibActorPhase");
  if (Kind == AnnotationActorPhaseEntry)
    return llvm::StringRef("DMibActorPhaseEntry");
  if (Kind == AnnotationActorPhaseFlag)
    return llvm::StringRef("DMibActorPhaseFlag");
  if (Kind == AnnotationActorPhaseGuard)
    return llvm::StringRef("DMibActorPhaseGuard");
  return std::nullopt;
}

llvm::SmallVector<llvm::StringRef, 1>
unknownPhaseNames(const AnnotateAttr *Attribute) {
  llvm::SmallVector<StringRef, 1> Unknown;
  forEachPhaseName(Attribute, [&](StringRef Name, unsigned Phase) {
    if (!Phase)
      Unknown.push_back(Name);
  });
  return Unknown;
}

/// Whether \p Kind is a phase annotation of a function, which is read from
/// the first declaration only, the one every caller sees.
static bool firstDeclarationKind(StringRef Kind) {
  return Kind == AnnotationActorPhase || Kind == AnnotationActorPhaseEntry ||
         Kind == AnnotationActorPhaseGuard;
}

/// The annotation of \p Kind on \p D itself, on any of its declarations; of
/// a phase annotation of a function, on its first declaration only, which
/// every caller sees, so its body runs in the phases its callers know (one on
/// a later declaration alone, or different there, is a misuse reported there,
/// laterPhaseMisuse).
static const AnnotateAttr *ownAnnotation(const Decl *D, StringRef Kind) {
  if (firstDeclarationKind(Kind) && isa<FunctionDecl>(D)) {
    for (const auto *Attribute :
         D->getCanonicalDecl()->specific_attrs<AnnotateAttr>())
      if (Attribute->getAnnotation() == Kind)
        return Attribute;
    return nullptr;
  }
  for (const Decl *Redeclaration : D->redecls()) {
    for (const auto *Attribute : Redeclaration->specific_attrs<AnnotateAttr>())
      if (Attribute->getAnnotation() == Kind)
        return Attribute;
  }
  return nullptr;
}

/// What \p D, a specialization the user wrote for one instantiation, is
/// written over (round 345): of an explicit specialization of a function or
/// class template, the template; of an explicitly specialized member of a
/// class template's instantiation, the member it is instantiated from; of a
/// member template specialized for one instantiation of its class, the
/// member template of the class template; of a member partial
/// specialization, the one of the class template. Null when \p D isn't one,
/// or it specializes nothing that is written elsewhere.
static const Decl *specializedOriginal(const Decl *D) {
  if (const auto *Function = dyn_cast_or_null<FunctionDecl>(D)) {
    if (Function->getTemplateSpecializationKind() ==
        TSK_ExplicitSpecialization) {
      if (const FunctionTemplateDecl *Primary = Function->getPrimaryTemplate())
        return Primary->getTemplatedDecl();
      return Function->getInstantiatedFromMemberFunction();
    }
    if (const FunctionTemplateDecl *Template =
            Function->getDescribedFunctionTemplate();
        Template && Template->isMemberSpecialization())
      if (const FunctionTemplateDecl *From =
              Template->getInstantiatedFromMemberTemplate())
        return From->getTemplatedDecl();
    return nullptr;
  }
  const auto *Record = dyn_cast_or_null<CXXRecordDecl>(D);
  if (!Record)
    return nullptr;
  if (const auto *Partial =
          dyn_cast<ClassTemplatePartialSpecializationDecl>(Record))
    return Partial->getInstantiatedFromMember();
  if (const auto *Specialization =
          dyn_cast<ClassTemplateSpecializationDecl>(Record)) {
    if (Specialization->getSpecializationKind() == TSK_ExplicitSpecialization)
      return Specialization->getSpecializedTemplate()->getTemplatedDecl();
    return nullptr;
  }
  if (Record->getTemplateSpecializationKind() == TSK_ExplicitSpecialization)
    return Record->getInstantiatedFromMemberClass();
  if (const ClassTemplateDecl *Template = Record->getDescribedClassTemplate();
      Template && Template->isMemberSpecialization())
    if (const ClassTemplateDecl *From =
            Template->getInstantiatedFromMemberTemplate())
      return From->getTemplatedDecl();
  return nullptr;
}

/// Whether \p D itself is a specialization the user wrote for one
/// instantiation (round 345): an explicit specialization of a class, a
/// member class, a non-template member or a function template; a partial
/// specialization; a member template specialized for one instantiation of
/// its class.
static bool writtenSpecialization(const Decl *D) {
  // A static data member specialized explicitly, `template <> int const
  // *CS<int>::ms_p = ...;` (round 351), or a variable template's.
  if (const auto *Variable = dyn_cast_or_null<VarDecl>(D))
    return Variable->getTemplateSpecializationKind() ==
           TSK_ExplicitSpecialization;
  if (const auto *Function = dyn_cast_or_null<FunctionDecl>(D)) {
    if (Function->getTemplateSpecializationKind() == TSK_ExplicitSpecialization)
      return true;
    const FunctionTemplateDecl *Template =
        Function->getDescribedFunctionTemplate();
    return Template && Template->isMemberSpecialization();
  }
  const auto *Record = dyn_cast_or_null<CXXRecordDecl>(D);
  if (!Record)
    return false;
  if (isa<ClassTemplatePartialSpecializationDecl>(Record) ||
      Record->getTemplateSpecializationKind() == TSK_ExplicitSpecialization)
    return true;
  const ClassTemplateDecl *Template = Record->getDescribedClassTemplate();
  return Template && Template->isMemberSpecialization();
}

/// What \p D was instantiated from, one step (fromExplicitSpecialization): of
/// a function template's instantiation the template's pattern, as clang
/// selects it (a member specialization stops the way); of a member template
/// of a class template's instantiation the member template it is made from;
/// of a member function the member of the template; of a class template's
/// instantiation the pattern, primary or partial; of a member class the
/// member of the template.
static const Decl *instantiatedFromOneStep(const Decl *D) {
  if (const auto *Variable = dyn_cast_or_null<VarDecl>(D))
    return Variable->getInstantiatedFromStaticDataMember();
  if (const auto *Function = dyn_cast_or_null<FunctionDecl>(D)) {
    if (const FunctionDecl *Pattern =
            Function->getTemplateInstantiationPattern();
        Pattern && Pattern != Function)
      return Pattern;
    if (const FunctionTemplateDecl *Template =
            Function->getDescribedFunctionTemplate())
      if (const FunctionTemplateDecl *From =
              Template->getInstantiatedFromMemberTemplate())
        return From->getTemplatedDecl();
    return Function->getInstantiatedFromMemberFunction();
  }
  const auto *Record = dyn_cast_or_null<CXXRecordDecl>(D);
  if (!Record)
    return nullptr;
  if (const auto *Specialization =
          dyn_cast<ClassTemplateSpecializationDecl>(Record);
      Specialization && !isa<ClassTemplatePartialSpecializationDecl>(Record)) {
    if (Specialization->getSpecializationKind() == TSK_ExplicitSpecialization)
      return nullptr;
    const llvm::PointerUnion<ClassTemplateDecl *,
                             ClassTemplatePartialSpecializationDecl *>
        From = Specialization->getSpecializedTemplateOrPartial();
    if (auto *Partial =
            dyn_cast<ClassTemplatePartialSpecializationDecl *>(From))
      return Partial;
    return cast<ClassTemplateDecl *>(From)->getTemplatedDecl();
  }
  if (const ClassTemplateDecl *Template = Record->getDescribedClassTemplate())
    if (const ClassTemplateDecl *From =
            Template->getInstantiatedFromMemberTemplate())
      return From->getTemplatedDecl();
  return Record->getInstantiatedFromMemberClass();
}

bool fromExplicitSpecialization(const Decl *D) {
  for (int Depth = 0; D && Depth < 16; ++Depth) {
    if (writtenSpecialization(D))
      return true;
    const Decl *Next = instantiatedFromOneStep(D);
    if (Next == D)
      return false;
    D = Next;
  }
  return false;
}

/// The annotation of \p Kind on \p D itself as written: of a specialization
/// the user wrote (writtenSpecialization), on its own declarations only,
/// not one clang made at the place of what it specializes, whose
/// annotations it doesn't have (round 345).
static const AnnotateAttr *ownWrittenAnnotation(const Decl *D, StringRef Kind) {
  const Decl *Original = specializedOriginal(D);
  if (!Original)
    return ownAnnotation(D, Kind);
  llvm::SmallVector<SourceLocation, 2> Places;
  for (const Decl *Each : Original->redecls())
    Places.push_back(Each->getLocation());
  for (const Decl *Redeclaration : D->redecls()) {
    if (llvm::is_contained(Places, Redeclaration->getLocation()))
      continue;
    for (const auto *Attribute : Redeclaration->specific_attrs<AnnotateAttr>())
      if (Attribute->getAnnotation() == Kind && !Attribute->isInherited())
        return Attribute;
  }
  return nullptr;
}

/// The annotation of \p Kind on \p D, or on what it was instantiated from.
static const AnnotateAttr *ownOrPatternAnnotation(const Decl *D,
                                                  StringRef Kind) {
  for (int Depth = 0; D && Depth < 8; ++Depth) {
    if (const AnnotateAttr *Attribute = ownAnnotation(D, Kind))
      return Attribute;
    const Decl *Pattern = nullptr;
    if (const auto *Function = dyn_cast<FunctionDecl>(D))
      Pattern = Function->getTemplateInstantiationPattern();
    else if (const auto *Field = dyn_cast<FieldDecl>(D)) {
      // The field at the same place of the pattern, which has its fields in
      // the same order, each pattern's fields listed once. (An instance variable
      // of Objective-C is in no record.)
      if (const auto *Record =
              dyn_cast_or_null<CXXRecordDecl>(Field->getParent());
          Record && Record->getTemplateInstantiationPattern()) {
        struct CPatternFields {
          llvm::DenseMap<const RecordDecl *,
                         llvm::SmallVector<const FieldDecl *, 0>>
              Fields;
        };
        const CXXRecordDecl *PatternRecord =
            Record->getTemplateInstantiationPattern();
        auto [It, Inserted] = astCache<CPatternFields>(Field->getASTContext())
                                  .Fields.try_emplace(PatternRecord);
        if (Inserted)
          llvm::append_range(It->second, PatternRecord->fields());
        const unsigned Index = Field->getFieldIndex();
        if (Index < It->second.size() &&
            identifierTextOf(It->second[Index]) == identifierTextOf(Field))
          Pattern = It->second[Index];
      }
    }
    if (Pattern == D)
      return nullptr;
    D = Pattern;
  }
  return nullptr;
}

/// \p Method and the member functions it overrides, through each of them,
/// each once, which a hierarchy of shared bases reaches along many paths.
static llvm::SmallVector<const CXXMethodDecl *, 8>
overrideClosure(const CXXMethodDecl *Method) {
  llvm::SmallVector<const CXXMethodDecl *, 8> Closure{Method};
  llvm::SmallPtrSet<const CXXMethodDecl *, 8> Visited{Method};
  for (size_t iMethod = 0; iMethod < Closure.size(); ++iMethod)
    for (const CXXMethodDecl *Overridden :
         snapshotOf(Closure[iMethod]->overridden_methods()))
      if (Visited.insert(Overridden).second)
        Closure.push_back(Overridden);
  return Closure;
}

/// The annotation of \p Kind on \p D, on what it was instantiated from, or for
/// a member function on a function it overrides.
static const AnnotateAttr *findAnnotation(const Decl *D, StringRef Kind) {
  if (!D)
    return nullptr;
  if (const auto *Method = dyn_cast<CXXMethodDecl>(D)) {
    for (const CXXMethodDecl *Overridden : overrideClosure(Method))
      if (const AnnotateAttr *Attribute =
              ownOrPatternAnnotation(Overridden, Kind))
        return Attribute;
    return nullptr;
  }
  return ownOrPatternAnnotation(D, Kind);
}

namespace {
/// Of each declaration, stated fact and parameter index, whether it is
/// annotated with the fact (runsGivenFunction, keepsArgument, keepsThis,
/// distinctParameter, setByOwnClass, setInConstructor), read once.
struct CStatedFacts {
  llvm::DenseMap<std::tuple<const Decl *, const char *, unsigned>, bool>
      Annotated;
  /// Of each function, annotation and parameter index (0: the function
  /// itself), what counts of it (statedAnnotation).
  llvm::DenseMap<std::tuple<const Decl *, const char *, unsigned>,
                 const AnnotateAttr *>
      Stated;
};
} // namespace

/// Whether \p D has the annotation \p Kind (ownOrPatternAnnotation), told
/// once for each declaration.
static bool statedFact(const Decl *D, StringRef Kind) {
  if (!D)
    return false;
  llvm::DenseMap<std::tuple<const Decl *, const char *, unsigned>, bool>
      &Annotated = astCache<CStatedFacts>(D->getASTContext()).Annotated;
  if (const auto It = Annotated.find({D, Kind.data(), 0});
      It != Annotated.end())
    return It->second;
  const bool Found = ownOrPatternAnnotation(D, Kind) != nullptr;
  Annotated[{D, Kind.data(), 0}] = Found;
  return Found;
}

bool runsGivenFunction(const FunctionDecl *Function) {
  return Function &&
         statedFact(Function->getCanonicalDecl(), AnnotationRunsGivenFunction);
}

/// Whether the parameter \p iParameter of \p Function has the annotation
/// \p Kind, on any declaration of the function or of what it was
/// instantiated from, whose parameters are each declaration's own; told once
/// for each function and parameter.
static bool parameterFact(const FunctionDecl *Function, unsigned iParameter,
                          StringRef Kind) {
  if (!Function)
    return false;
  const FunctionDecl *Canonical = Function->getCanonicalDecl();
  llvm::DenseMap<std::tuple<const Decl *, const char *, unsigned>, bool>
      &Annotated = astCache<CStatedFacts>(Function->getASTContext()).Annotated;
  if (const auto It = Annotated.find({Canonical, Kind.data(), iParameter + 1});
      It != Annotated.end())
    return It->second;
  bool Found = false;
  int Depth = 0;
  // Of the pattern, the parameter the one of the instance is made from, a
  // pack for each that it expands to (patternParameterOf).
  unsigned iOf = iParameter;
  for (const FunctionDecl *Of = Canonical; Of && !Found && Depth < 8;
       ++Depth) {
    for (const FunctionDecl *Redeclaration : Of->redecls())
      if (const ParmVarDecl *Parameter = parameterAt(Redeclaration, iOf);
          Parameter && ownAnnotation(Parameter, Kind))
        Found = true;
    const FunctionDecl *Pattern = Of->getTemplateInstantiationPattern();
    const ParmVarDecl *Patterned =
        Pattern && Pattern != Of ? patternParameterOf(Of, iOf) : nullptr;
    const std::optional<unsigned> iPatterned =
        parameterIndexIn(Pattern, Patterned);
    Of = iPatterned ? Pattern->getCanonicalDecl() : nullptr;
    iOf = iPatterned.value_or(0);
  }
  Annotated[{Canonical, Kind.data(), iParameter + 1}] = Found;
  return Found;
}

/// Whether the class \p Record carries the class-level annotation \p Kind,
/// read by this one helper for every such annotation (round 337): an
/// implicit instantiation has it when the pattern it is instantiated from,
/// the primary template or a partial specialization, carries it; a
/// specialization nothing was declared for yet has the primary template's;
/// an explicit or a partial specialization has it only by its own. A member
/// class of a class template has its pattern's.
static bool classFact(const CXXRecordDecl *Record, StringRef Kind) {
  for (int Depth = 0; Record && Depth < 8; ++Depth) {
    if (ownWrittenAnnotation(Record, Kind))
      return true;
    // A specialization the user wrote, by its own annotation only (the one
    // test, writtenSpecialization, round 345): a class, a partial
    // specialization, a member class, a member class template specialized
    // for one instantiation of its class.
    if (writtenSpecialization(Record))
      return false;
    if (const auto *Specialization =
            dyn_cast<ClassTemplateSpecializationDecl>(Record)) {
      if (isa<ClassTemplatePartialSpecializationDecl>(Specialization))
        return false;
      switch (Specialization->getSpecializationKind()) {
      case TSK_ExplicitSpecialization:
        return false;
      case TSK_Undeclared:
        Record = Specialization->getSpecializedTemplate()->getTemplatedDecl();
        continue;
      case TSK_ImplicitInstantiation:
      case TSK_ExplicitInstantiationDeclaration:
      case TSK_ExplicitInstantiationDefinition: {
        const llvm::PointerUnion<ClassTemplateDecl *,
                                 ClassTemplatePartialSpecializationDecl *>
            From = Specialization->getSpecializedTemplateOrPartial();
        Record = isa<ClassTemplatePartialSpecializationDecl *>(From)
                     ? cast<ClassTemplatePartialSpecializationDecl *>(From)
                     : cast<ClassTemplateDecl *>(From)->getTemplatedDecl();
        continue;
      }
      }
      return false;
    }
    // A member class or member class template of a class template's
    // instantiation, by the member of the template.
    const CXXRecordDecl *Member =
        dyn_cast_or_null<CXXRecordDecl>(instantiatedFromOneStep(Record));
    if (!Member || Member == Record)
      return false;
    Record = Member;
  }
  return false;
}

bool keepsGivenFunction(const CXXRecordDecl *Record) {
  return classFact(Record, AnnotationKeepsGivenFunction);
}

static bool firstDeclarationFact(const FunctionDecl *Function, StringRef Kind);

bool isLambdaFunction(const FunctionDecl *Function) {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Function);
  return Method && Method->getParent()->isLambda();
}

const FunctionDecl *functionThatRuns(const FunctionDecl *Function) {
  // A constructor reached through `using Base::Base` is the base's (round
  // 347): its code runs, by its declarations and its class.
  for (int Depth = 0; Depth < 8; ++Depth) {
    const auto *Inheriting = dyn_cast_or_null<CXXConstructorDecl>(Function);
    if (!Inheriting || !Inheriting->isInheritingConstructor())
      break;
    const CXXConstructorDecl *Base =
        Inheriting->getInheritedConstructor().getConstructor();
    if (!Base || Base == Inheriting)
      break;
    Function = Base;
  }
  return Function;
}

bool keepsGivenFunction(const FunctionDecl *Function) {
  // Of the code that runs (functionThatRuns, round 347).
  Function = functionThatRuns(Function);
  // On a lambda or its parameter, a misuse credited nowhere.
  if (!Function || isLambdaFunction(Function))
    return false;
  // As its first declaration states it, which every call sees; of an
  // instantiation, its template's; an explicit specialization only by its
  // own.
  if (firstDeclarationFact(Function, AnnotationKeepsGivenFunction))
    return true;
  // On one of its parameters, the callable it keeps.
  for (unsigned iParameter = 0; iParameter < Function->getNumParams();
       ++iParameter)
    if (firstDeclarationParameterFact(Function, iParameter,
                                      AnnotationKeepsGivenFunction))
      return true;
  return keepsGivenFunctionByClass(Function);
}

const CXXRecordDecl *nonMemberOperatorClass(const FunctionDecl *Function) {
  if (!Function || isa<CXXMethodDecl>(Function) ||
      !Function->isOverloadedOperator() || Function->getNumParams() < 1)
    return nullptr;
  return Function->getParamDecl(0)
      ->getType()
      .getNonReferenceType()
      ->getAsCXXRecordDecl();
}

bool keepsGivenFunctionByClass(const FunctionDecl *Function) {
  // Of a class declared so, its constructors and operators; not one
  // explicitly specialized for one instantiation, which is credited only by
  // its own declaration. Also every operator whose object operand is of the
  // class, a non-member one, a hidden friend or a free function, as the
  // name rule covers them for a listed class (round 332).
  // Of a declaration that comes from a specialization the user wrote, also
  // a member template specialized for one instantiation of its class, only
  // its own annotation (fromExplicitSpecialization, round 345). Of the code
  // that runs (functionThatRuns, round 347).
  Function = functionThatRuns(Function);
  if (!Function || fromExplicitSpecialization(Function))
    return false;
  if (const CXXRecordDecl *Object = nonMemberOperatorClass(Function))
    return keepsGivenFunction(Object);
  const auto *Method = dyn_cast<CXXMethodDecl>(Function);
  return Method &&
         (isa<CXXConstructorDecl>(Method) || Method->isOverloadedOperator()) &&
         keepsGivenFunction(Method->getParent());
}

/// The annotation of \p Kind that counts for \p Function, or with \p
/// iParameter for that parameter of it, by the one rule of every annotation
/// of a function, its result or a parameter: of an instantiation, what it is
/// made from states (of a parameter, the one it is made from); of an
/// explicit specialization, its own first declaration, not what it is given
/// of its template; of anything else, its first declaration. What a later
/// declaration alone states counts nowhere (statedOnlyLater).
bool bodilessFunction(const FunctionDecl *Function) {
  if (!Function)
    return false;
  if (const FunctionDecl *Pattern = Function->getTemplateInstantiationPattern())
    Function = Pattern;
  return llvm::any_of(Function->redecls(), [](const FunctionDecl *Each) {
    return Each->isDeleted() || Each->isDefaulted();
  });
}

bool verifiedOnBody(StringRef Kind, bool OnParameter) {
  if (Kind == AnnotationReturnsPart ||
      Kind == AnnotationReturnsPartOrStatic ||
      Kind == AnnotationKeepsGivenFunction ||
      Kind == AnnotationReturnsAsyncDestroy ||
      Kind == AnnotationReadAtScopeEnd || Kind == AnnotationRunsAtScopeEnd)
    return true;
  return !OnParameter &&
         (Kind == AnnotationReturnsThreadLocal ||
          Kind == AnnotationReturnsGivenThreadLocal ||
          Kind == AnnotationStaticStorage || Kind == AnnotationActorEntriesOf);
}

const AnnotateAttr *bodilessMisuse(const FunctionDecl *Function,
                                   StringRef Kind) {
  if (!Function || Function->getTemplateInstantiationPattern() ||
      !bodilessFunction(Function))
    return nullptr;
  auto Written = [&](const Decl *D, bool OnParameter) -> const AnnotateAttr * {
    if (!verifiedOnBody(Kind, OnParameter))
      return nullptr;
    for (const auto *Attribute : D->specific_attrs<AnnotateAttr>())
      if (Attribute->getAnnotation() == Kind && !Attribute->isInherited())
        return Attribute;
    return nullptr;
  };
  if (const AnnotateAttr *Attribute = Written(Function, false))
    return Attribute;
  for (const ParmVarDecl *Parameter : Function->parameters())
    if (const AnnotateAttr *Attribute = Written(Parameter, true))
      return Attribute;
  return nullptr;
}

/// (With \p All every one, where it is stated more than once.)
static const AnnotateAttr *
statedAnnotations(const FunctionDecl *Function,
                  std::optional<unsigned> iParameter, StringRef Kind,
                  llvm::SmallVectorImpl<const AnnotateAttr *> *All);

const AnnotateAttr *statedAnnotation(const FunctionDecl *Function,
                                     std::optional<unsigned> iParameter,
                                     StringRef Kind) {
  if (!Function)
    return nullptr;
  // Told once: a call's callee is asked for every word, again at each call.
  const auto [It, Inserted] =
      astCache<CStatedFacts>(Function->getASTContext())
          .Stated.try_emplace(
              {Function, Kind.data(), iParameter ? *iParameter + 1 : 0});
  if (Inserted)
    It->second = statedAnnotations(Function, iParameter, Kind, nullptr);
  return It->second;
}

static const AnnotateAttr *
statedAnnotations(const FunctionDecl *Function,
                  std::optional<unsigned> iParameter, StringRef Kind,
                  llvm::SmallVectorImpl<const AnnotateAttr *> *All) {
  // A verified annotation of a function with no body of its own to verify,
  // defaulted or deleted, is a misuse credited nowhere (round 334).
  if (bodilessFunction(Function) &&
      verifiedOnBody(Kind, iParameter.has_value()))
    return nullptr;
  for (int Depth = 0; Function && Depth < 8; ++Depth) {
    const TemplateSpecializationKind Specialization =
        Function->getTemplateSpecializationKind();
    // Of an instantiation, what it was instantiated from; of a member of a
    // class template's instantiation, the member of the template.
    if (isTemplateInstantiation(Specialization)) {
      const FunctionDecl *From = Function->getTemplateInstantiationPattern();
      if (!From)
        From = Function->getInstantiatedFromMemberFunction();
      if (!From || From == Function)
        return nullptr;
      if (iParameter) {
        const std::optional<unsigned> iPatterned =
            parameterIndexIn(From, patternParameterOf(Function, *iParameter));
        if (!iPatterned)
          return nullptr;
        iParameter = *iPatterned;
      }
      Function = From;
      continue;
    }
    // What the template an explicit specialization specializes states, at
    // its places, which the declaration deduction made of it is given; and
    // its own first declaration, the first written, not one deduction made
    // at the template's place.
    // Of a member template specialized for one instantiation of its class
    // alike (writtenSpecialization, round 345).
    llvm::SmallVector<SourceLocation, 2> Inherited;
    const FunctionDecl *First = Function->getFirstDecl();
    if (writtenSpecialization(Function)) {
      const auto *Template =
          dyn_cast_or_null<FunctionDecl>(specializedOriginal(Function));
      llvm::SmallVector<SourceLocation, 2> TemplatePlaces;
      if (Template)
        for (const FunctionDecl *Redeclaration : Template->redecls()) {
          TemplatePlaces.push_back(Redeclaration->getLocation());
          const Decl *Of = iParameter ? static_cast<const Decl *>(parameterAt(
                                            Redeclaration, *iParameter))
                                      : Redeclaration;
          if (Of)
            for (const auto *Attribute : Of->specific_attrs<AnnotateAttr>())
              if (Attribute->getAnnotation() == Kind)
                Inherited.push_back(Attribute->getLocation());
        }
      const SourceManager &SM = Function->getASTContext().getSourceManager();
      const FunctionDecl *Written = nullptr;
      for (const FunctionDecl *Each : Function->redecls())
        if (!llvm::is_contained(TemplatePlaces, Each->getLocation()) &&
            (!Written || SM.isBeforeInTranslationUnit(Each->getLocation(),
                                                      Written->getLocation())))
          Written = Each;
      if (Written)
        First = Written;
    }
    const Decl *Of =
        iParameter ? static_cast<const Decl *>(parameterAt(First, *iParameter))
                   : First;
    if (!Of)
      return nullptr;
    const AnnotateAttr *Stated = nullptr;
    for (const auto *Attribute : Of->specific_attrs<AnnotateAttr>())
      if (Attribute->getAnnotation() == Kind && !Attribute->isInherited() &&
          !llvm::is_contained(Inherited, Attribute->getLocation())) {
        if (!All)
          return Attribute;
        All->push_back(Attribute);
        Stated = Stated ? Stated : Attribute;
      }
    return Stated;
  }
  return nullptr;
}

bool statedOnlyLater(const FunctionDecl *Function,
                     std::optional<unsigned> iParameter, StringRef Kind) {
  // Not of an instantiation, whose declarations are its pattern's; of an
  // explicit specialization alike, against its own first declaration. Not
  // of a bodiless function, whose annotation is reported as a misuse
  // (bodilessMisuse, round 334).
  if (!Function ||
      isTemplateInstantiation(Function->getTemplateSpecializationKind()) ||
      (bodilessFunction(Function) &&
       verifiedOnBody(Kind, iParameter.has_value())))
    return false;
  const Decl *Of =
      iParameter ? static_cast<const Decl *>(parameterAt(Function, *iParameter))
                 : Function;
  // Its own, not what an explicit specialization is given of its template.
  llvm::SmallVector<SourceLocation, 2> Inherited;
  if (writtenSpecialization(Function))
    if (const auto *Template =
            dyn_cast_or_null<FunctionDecl>(specializedOriginal(Function)))
      for (const FunctionDecl *Redeclaration : Template->redecls())
        if (const Decl *Each =
                iParameter ? static_cast<const Decl *>(
                                 parameterAt(Redeclaration, *iParameter))
                           : Redeclaration)
          for (const auto *Attribute : Each->specific_attrs<AnnotateAttr>())
            Inherited.push_back(Attribute->getLocation());
  return Of &&
         llvm::any_of(Of->specific_attrs<AnnotateAttr>(),
                      [&](const AnnotateAttr *Attribute) {
                        return Attribute->getAnnotation() == Kind &&
                               !Attribute->isInherited() &&
                               !llvm::is_contained(Inherited,
                                                   Attribute->getLocation());
                      }) &&
         !statedAnnotation(Function, iParameter, Kind);
}

static bool firstDeclarationFact(const FunctionDecl *Function, StringRef Kind) {
  return statedAnnotation(Function, std::nullopt, Kind) != nullptr;
}

bool declaredNotCoroutine(const FunctionDecl *Function) {
  return firstDeclarationFact(Function, AnnotationNotCoroutine);
}

// Of what may be a coroutine (mayBeCoroutine), no result annotation
// but DMibStaticStorage is credited (round 326).
bool statedThreadLocalBoth(const FunctionDecl *Function) {
  return firstDeclarationFact(Function, AnnotationReturnsThreadLocal) &&
         firstDeclarationFact(Function, AnnotationReturnsGivenThreadLocal);
}

/// The functions still on ThreadLocalFunctions of the check that runs
/// (CListedThreadLocalScope).
static thread_local llvm::function_ref<bool(const FunctionDecl *)>
    s_ListedThreadLocal;

/// The key of the list of the check that runs (listedThreadLocalKey).
static thread_local unsigned s_ListedThreadLocalKey = 0;

CListedThreadLocalScope::CListedThreadLocalScope(
    llvm::function_ref<bool(const FunctionDecl *)> Listed,
    llvm::ArrayRef<llvm::StringRef> Names)
    : Outer(s_ListedThreadLocal), OuterKey(s_ListedThreadLocalKey) {
  // One key per list content, interned.
  static thread_local std::map<std::string, unsigned> s_Keys;
  std::string Content;
  for (const llvm::StringRef Name : Names) {
    Content += Name.str();
    Content += '\n';
  }
  s_ListedThreadLocalKey =
      s_Keys.try_emplace(Content, s_Keys.size() + 1).first->second;
  s_ListedThreadLocal = Listed;
}

CListedThreadLocalScope::~CListedThreadLocalScope() {
  s_ListedThreadLocal = Outer;
  s_ListedThreadLocalKey = OuterKey;
}

unsigned listedThreadLocalKey() { return s_ListedThreadLocalKey; }

/// Whether \p Function is still on ThreadLocalFunctions: it has no thread
/// annotations then (round 332).
static bool listedThreadLocal(const FunctionDecl *Function) {
  return s_ListedThreadLocal && s_ListedThreadLocal(Function);
}

bool listedThreadLocalFunction(const FunctionDecl *Function) {
  return listedThreadLocal(Function);
}

// Both on one function credit neither (round 327).
bool returnsThreadLocal(const FunctionDecl *Function) {
  // The stated fact first: whether the result is a coroutine's is the
  // costly question.
  return !isLambdaFunction(Function) &&
         firstDeclarationFact(Function, AnnotationReturnsThreadLocal) &&
         !mayBeCoroutine(Function) && !statedThreadLocalBoth(Function) &&
         !listedThreadLocal(Function);
}

bool returnsGivenThreadLocal(const FunctionDecl *Function) {
  // The stated fact first: whether the result is a coroutine's is the
  // costly question.
  return !isLambdaFunction(Function) &&
         firstDeclarationFact(Function, AnnotationReturnsGivenThreadLocal) &&
         !mayBeCoroutine(Function) && !statedThreadLocalBoth(Function) &&
         !listedThreadLocal(Function);
}

static const AnnotateAttr *returnsPartAnnotation(const FunctionDecl *Function);

/// Whether \p Function, a member function of an instantiation of a class
/// template, is written to return `T`, `T &` or `T *` of a template parameter
/// of the class that this instantiation binds to a reference type
/// (`TCMapNode<int const &>`): the result is what a reference member refers
/// to, which is reachable from the object, not a part of it.
/// The template parameter \p Written is, or removes the reference of (a
/// template named `TCRemoveReference`, `remove_reference` or
/// `remove_reference_t`, written as an alias or as its `::type`), through the
/// sugar of aliases; null when it is neither.
static bool removesReference(const TemplateDecl *Template) {
  if (!Template || !Template->getIdentifier())
    return false;
  const StringRef Name = Template->getName();
  return Name == "TCRemoveReference" || Name == "remove_reference" ||
         Name == "remove_reference_t";
}

static const TemplateTypeParmType *
parameterOrItsReferenceRemoved(QualType Written, const ASTContext &Context) {
  auto Removes = [](const TemplateDecl *Template) {
    return removesReference(Template);
  };
  for (int Depth = 0; Depth < 12 && !Written.isNull(); ++Depth) {
    if (const auto *Parameter = Written->getAs<TemplateTypeParmType>())
      return Parameter;
    if (const auto *Specialization =
            Written->getAs<TemplateSpecializationType>()) {
      const TemplateName Name = Specialization->getTemplateName();
      if (Removes(Name.getAsTemplateDecl()) &&
          !Specialization->template_arguments().empty() &&
          Specialization->template_arguments()[0].getKind() ==
              TemplateArgument::Type) {
        Written = Specialization->template_arguments()[0].getAsType();
        continue;
      }
    } else if (const auto *Dependent = Written->getAs<DependentNameType>()) {
      // `typename std::remove_reference<T>::type`.
      const NestedNameSpecifier Qualifier = Dependent->getQualifier();
      if (Qualifier.getKind() == NestedNameSpecifier::Kind::Type)
        if (const auto *Specialization =
                Qualifier.getAsType()->getAs<TemplateSpecializationType>();
            Specialization && Dependent->getIdentifier() &&
            Dependent->getIdentifier()->getName() == "type" &&
            Removes(Specialization->getTemplateName().getAsTemplateDecl()) &&
            !Specialization->template_arguments().empty() &&
            Specialization->template_arguments()[0].getKind() ==
                TemplateArgument::Type) {
          Written = Specialization->template_arguments()[0].getAsType();
          continue;
        }
      return nullptr;
    }
    const QualType Next = Written.getSingleStepDesugaredType(Context);
    if (Next == Written)
      break;
    Written = Next;
  }
  return nullptr;
}

static bool resultThroughReferenceArgument(const FunctionDecl *Function) {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Function);
  const auto *Specialization =
      Method ? dyn_cast<ClassTemplateSpecializationDecl>(Method->getParent())
             : nullptr;
  const FunctionDecl *Pattern =
      Specialization ? Function->getTemplateInstantiationPattern() : nullptr;
  if (!Pattern)
    return false;
  QualType Written = Pattern->getReturnType();
  while (Written->isReferenceType() || Written->isPointerType())
    Written = Written->getPointeeType();
  // Written as a member alias of the class that removes the reference of what
  // names the value (`using CUserData = TCRemoveReference<typename
  // TCMapUserData<K, V>::CType>`): the alias of THIS instantiation says
  // whether what it removes it from is a reference.
  for (QualType At = Written; !At.isNull();) {
    if (const auto *Alias = At->getAs<TypedefType>()) {
      const TypedefNameDecl *Declared = Alias->getDecl();
      if (Declared->getDeclContext()->isRecord()) {
        for (const NamedDecl *Member : Specialization->lookup(Declared->getDeclName()))
          if (const auto *Instance = dyn_cast<TypedefNameDecl>(Member))
            for (QualType Under = Instance->getUnderlyingType();
                 !Under.isNull();) {
              if (const auto *Spec = Under->getAs<TemplateSpecializationType>();
                  Spec && removesReference(Spec->getTemplateName().getAsTemplateDecl()) &&
                  !Spec->template_arguments().empty() &&
                  Spec->template_arguments()[0].getKind() ==
                      TemplateArgument::Type &&
                  Spec->template_arguments()[0].getAsType()->isReferenceType())
                return true;
              const QualType Next =
                  Under.getSingleStepDesugaredType(Function->getASTContext());
              if (Next == Under)
                break;
              Under = Next;
            }
      }
    }
    const QualType Next = At.getSingleStepDesugaredType(Function->getASTContext());
    if (Next == At)
      break;
    At = Next;
  }
  const auto *Parameter =
      parameterOrItsReferenceRemoved(Written, Function->getASTContext());
  const llvm::ArrayRef<TemplateArgument> Arguments =
      Specialization->getTemplateArgs().asArray();
  if (!Parameter ||
      Parameter->getDepth() != Specialization->getSpecializedTemplate()
                                   ->getTemplateParameters()
                                   ->getDepth() ||
      Parameter->getIndex() >= Arguments.size())
    return false;
  const TemplateArgument &Argument = Arguments[Parameter->getIndex()];
  return Argument.getKind() == TemplateArgument::Type &&
         Argument.getAsType()->isReferenceType();
}

bool returnsPartOfObject(const FunctionDecl *Function) {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Function);
  if (!Method || Method->isStatic() || !returnsPartAnnotation(Function))
    return false;
  // Of such an instantiation the declaration means what the reference member
  // refers to: reachable from the object (returnsReachableOfObject).
  if (resultThroughReferenceArgument(Function))
    return false;
  // Not of an object or member that is a slot whose referent is returned
  // (returnsPartOfObjectSlotMisuse, round 336).
  if (returnsPartOfObjectSlotMisuse(Function))
    return false;
  // Naming a member, only one that is a part (returnsPartMember).
  const std::optional<StringRef> Name = returnsPartName(Function);
  return !Name || Name->empty() || returnsPartMember(Function);
}

/// Whether \p Type is that of a slot, for DMibReturnsPart's misuse (round
/// 336): a pointer, an iterator, a view or a handle (a class with `*` or
/// `->`); never an owner, what it owns being a part of it.
static bool slotPartType(QualType Type, const ASTContext &Context) {
  Type = Type.getCanonicalType().getUnqualifiedType();
  if (Type->isPointerType())
    return true;
  if (!Type->isRecordType() || isOwnerOfAnyKind(Type, Context) ||
      isDeclaredOwnerType(Type, Context))
    return false;
  if (isIteratorType(Type) || isDefaultViewType(Type, Context) ||
      matchesTypeName(Type, vocabulary().ViewTypes.names(), Context))
    return true;
  const CXXRecordDecl *Class = Type->getAsCXXRecordDecl();
  if (!Class || !Class->hasDefinition())
    return false;
  for (const OverloadedOperatorKind Kind : {OO_Star, OO_Arrow}) {
    llvm::SmallVector<const NamedDecl *, 4> Found;
    lookupMember(Class->getDefinition(),
                 Context.DeclarationNames.getCXXOperatorName(Kind),
                 /*NonStatic=*/false, Found);
    if (!Found.empty())
      return true;
  }
  return false;
}

bool returnsPartSlotMisuse(QualType Slot, const FunctionDecl *Function) {
  // What a slot points to is never a part of it: the result's referent must
  // be the slot type itself or something the slot holds by value (round
  // 336, generalizing round 329's reference to a pointer). (Only of a raw
  // pointer, below: whether a class is a slot, slotPartType, isn't asked. This
  // is asked at every call.)
  if (!Function || Slot.isNull() || Slot->isDependentType() ||
      !Slot.getCanonicalType()->isPointerType())
    return false;
  const QualType Result = Function->getReturnType();
  if (Result->isDependentType())
    return false;
  // A result by value can contain or hold a view of the slot itself (a new
  // node that refers to the object): no misuse; what it returns is verified
  // in the body (partResultObject), and a copy of the position the slot
  // holds is what is loaded from it (round 343).
  if (!Result->isReferenceType() && !Result->isPointerType())
    return false;
  // A reference or pointer result: of a raw pointer slot, unless the slot
  // itself, what is loaded from it; of a slot of class type, both readings
  // (partResultKind, round 347), no misuse.
  return Slot.getCanonicalType().getUnqualifiedType() !=
         Result->getPointeeType().getCanonicalType().getUnqualifiedType();
}

/// The type of the part \p Function names: of the parameter \p iParameter
/// what it refers or points to, or itself by value; of the object form the
/// member named, or the class.
static QualType namedPartType(const FunctionDecl *Function,
                              std::optional<unsigned> iParameter) {
  if (iParameter) {
    if (*iParameter >= Function->getNumParams())
      return {};
    const QualType Type = Function->getParamDecl(*iParameter)->getType();
    return Type->isReferenceType() || Type->isPointerType()
               ? Type->getPointeeType()
               : Type;
  }
  const auto *Method = dyn_cast<CXXMethodDecl>(Function);
  if (!Method)
    return {};
  if (const auto *Field =
          dyn_cast_or_null<FieldDecl>(returnsPartNamed(Function)))
    return Field->getType();
  return Function->getASTContext().getCanonicalTagType(Method->getParent());
}

bool returnsLoadedPart(const FunctionDecl *Function,
                       std::optional<unsigned> iParameter) {
  return partResultKind(Function, iParameter) != EPartResult::Place;
}

EPartResult partResultKind(const FunctionDecl *Function,
                           std::optional<unsigned> iParameter) {
  if (!Function)
    return EPartResult::Place;
  const QualType Part = namedPartType(Function, iParameter);
  const QualType Result = Function->getReturnType();
  if (Part.isNull() || Part->isDependentType() || Result->isDependentType())
    return EPartResult::Place;
  const ASTContext &Context = Function->getASTContext();
  const bool Slot = slotPartType(Part, Context);
  auto Same = [](QualType A, QualType B) {
    return A.getCanonicalType().getUnqualifiedType() ==
           B.getCanonicalType().getUnqualifiedType();
  };
  // (place) a reference or pointer to the part itself, or of a part that
  // isn't a slot to what it holds by containment or owns; an iterator or a
  // handle by value into what isn't a slot, which a pointer is too.
  // Of a slot of class type (an iterator, a handle, a view), which can hold
  // data by value too, a reference or pointer into what isn't the slot
  // itself can be a member of it or what it points to: both (round 347),
  // every report of either reading and a credit only when both credit. A
  // raw pointer slot has nothing inside to give: what it points to.
  if (Result->isReferenceType() || Result->isPointerType()) {
    if (!Slot || Same(Result->getPointeeType(), Part))
      return EPartResult::Place;
    return Part->isPointerType() ? EPartResult::Value : EPartResult::Both;
  }
  if (slotPartType(Result, Context))
    return Slot ? EPartResult::Value : EPartResult::Place;
  // (value) anything else by value, a record copy.
  return EPartResult::Value;
}

bool returnsPartOfObjectSlotMisuse(const FunctionDecl *Function) {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Function);
  if (!Method || Method->isStatic())
    return false;
  const std::optional<StringRef> Name = returnsPartName(Function);
  if (Name && !Name->empty()) {
    const auto *Field = dyn_cast_or_null<FieldDecl>(returnsPartNamed(Function));
    return Field && returnsPartSlotMisuse(Field->getType(), Function);
  }
  return returnsPartSlotMisuse(
      Function->getASTContext().getCanonicalTagType(Method->getParent()),
      Function);
}

/// Whether \p Function or a parameter of it is declared
/// `DMibReturnsPartOrStatic()`, as the declaration rules count it.
static bool statesPartOrStatic(const FunctionDecl *Function) {
  if (statedAnnotation(Function, std::nullopt, AnnotationReturnsPartOrStatic))
    return true;
  for (unsigned iParameter = 0; iParameter < Function->getNumParams();
       ++iParameter)
    if (statedAnnotation(Function, iParameter, AnnotationReturnsPartOrStatic))
      return true;
  return false;
}

bool returnsPartOfParameter(const FunctionDecl *Function, unsigned iParameter) {
  // The stated fact first: whether the result is a coroutine's is the
  // costly question. Declared DMibNotGivenBack too: a misuse, neither is
  // credited (CONTRACTS.md §4).
  // (Of a lambda's parameter too: a declaration like any other, its body
  // verified against it.)
  return Function &&
         firstDeclarationParameterFact(Function, iParameter,
                                       AnnotationReturnsPart) &&
         !firstDeclarationParameterFact(Function, iParameter,
                                        AnnotationNotGivenBack) &&
         !statesPartOrStatic(Function) && !mayBeCoroutine(Function);
}

bool replacesHeldValueDeclared(const CXXMethodDecl *Method) {
  return Method && !Method->isConst() && !Method->isStatic() &&
         !isa<CXXConstructorDecl, CXXDestructorDecl>(Method) &&
         statedFact(Method->getCanonicalDecl(), AnnotationReplacesHeldValue);
}

void declaredFirst(llvm::SmallVectorImpl<const VarDecl *> &Variables,
                   const ASTContext &Context) {
  const SourceManager &SM = Context.getSourceManager();
  llvm::sort(Variables, [&](const VarDecl *Left, const VarDecl *Right) {
    if (Left->getLocation() != Right->getLocation())
      return SM.isBeforeInTranslationUnit(Left->getLocation(),
                                          Right->getLocation());
    // (Of one place, two instantiations: in the order they were made.)
    return Left->getID() < Right->getID();
  });
}

bool writtenEndReads(const CXXDestructorDecl *Destructor) {
  return Destructor && Destructor->isUserProvided() &&
         !Destructor->isDefaulted() &&
         !firstDeclarationFact(Destructor, AnnotationEndReadsNothing);
}

bool endReadsNothingOnlyItself(const CXXDestructorDecl *Destructor) {
  return Destructor && Destructor->isVirtual() &&
         Destructor->isUserProvided() && !Destructor->isDefaulted() &&
         !writtenEndReads(Destructor);
}

bool replacesHeldValue(const CXXMethodDecl *Method) {
  if (!Method || Method->isConst() || Method->isStatic() ||
      isa<CXXConstructorDecl, CXXDestructorDecl>(Method))
    return false;
  if (statedFact(Method->getCanonicalDecl(), AnnotationReplacesHeldValue))
    return true;
  return Method->getIdentifier() &&
         llvm::is_contained(holderReplacingNames(), Method->getName());
}

bool resultRefersToParameter(const FunctionDecl *Function,
                             unsigned iParameter) {
  return Function &&
         (parameterFact(Function, iParameter, AnnotationForwardsArgument) ||
          returnsPartOfParameter(Function, iParameter));
}

bool onlyGivenBack(const FunctionDecl *Function, unsigned iParameter) {
  return resultRefersToParameter(Function, iParameter) &&
         declaresNoKeeping(Function, iParameter);
}

bool declaresNoKeeping(const FunctionDecl *Function, unsigned iParameter) {
  // (Of the function's own words these are all that say it keeps or runs what
  // it is given: a new one has to be asked here too.)
  if (!Function || iParameter >= Function->getNumParams() ||
      keepsArgument(Function, iParameter) || keepsGivenFunction(Function) ||
      runsGivenFunction(Function))
    return false;
  unsigned iOf = iParameter;
  const FunctionDecl *Of = Function->getCanonicalDecl();
  for (int Depth = 0; Of; ++Depth) {
    if (Depth == 8)
      return false;
    for (const FunctionDecl *Redeclaration : Of->redecls())
      if (const ParmVarDecl *Parameter = parameterAt(Redeclaration, iOf))
        for (const auto *Each : Parameter->specific_attrs<AnnotateAttr>())
          if (Each->getAnnotation() != AnnotationReturnsPart &&
              Each->getAnnotation() != AnnotationForwardsArgument &&
              Each->getAnnotation() != AnnotationRunsGivenFunctionInPlace)
            return false;
    const FunctionDecl *Pattern = Of->getTemplateInstantiationPattern();
    const std::optional<unsigned> iPatterned =
        Pattern && Pattern != Of
            ? parameterIndexIn(Pattern, patternParameterOf(Of, iOf))
            : std::nullopt;
    Of = iPatterned ? Pattern->getCanonicalDecl() : nullptr;
    iOf = iPatterned.value_or(0);
  }
  return true;
}

bool keepsContentWithin(const CXXRecordDecl *Record) {
  return classFact(Record, AnnotationKeepsContentWithin);
}

bool endRunsContent(const CXXRecordDecl *Record) {
  return classFact(Record, AnnotationEndRunsContent);
}

bool tellsContentHeld(const FieldDecl *Field) {
  return Field && Field->getType()->isBooleanType() &&
         statedFact(Field, AnnotationTellsContentHeld);
}

bool resultHoldsCopyOfParameter(const FunctionDecl *Function,
                                unsigned iParameter) {
  return Function && !isLambdaFunction(Function) &&
         firstDeclarationParameterFact(Function, iParameter,
                                       AnnotationResultHoldsCopyOfArgument) &&
         !Function->getReturnType()->isVoidType() && !mayBeCoroutine(Function);
}

bool keepsCopyOfArgument(const FunctionDecl *Function, unsigned iParameter) {
  return Function && !isLambdaFunction(Function) &&
         firstDeclarationParameterFact(Function, iParameter,
                                       AnnotationKeepsCopyOfArgument);
}

void keptInNames(const FunctionDecl *Function, unsigned iParameter,
                 llvm::SmallVectorImpl<StringRef> &Names) {
  if (!Function || isLambdaFunction(Function) ||
      iParameter >= Function->getNumParams())
    return;
  llvm::SmallVector<const AnnotateAttr *, 2> Stated;
  statedAnnotations(Function, iParameter, AnnotationKeepsArgumentIn, &Stated);
  for (const AnnotateAttr *Each : Stated)
    for (const Expr *Argument : Each->args())
      if (const std::optional<StringRef> Text = literalTextOf(Argument))
        Names.push_back(Text->trim());
}

const FieldDecl *memberNamed(const CXXRecordDecl *Class, StringRef Name) {
  llvm::SmallVector<const CXXRecordDecl *, 4> Open{Class};
  llvm::SmallPtrSet<const CXXRecordDecl *, 4> Asked;
  for (size_t i = 0; i < Open.size(); ++i) {
    const CXXRecordDecl *Of = Open[i] ? Open[i]->getDefinition() : nullptr;
    if (!Of || !Asked.insert(Of).second)
      continue;
    for (const Decl *Each : Of->decls())
      if (const auto *Field = dyn_cast<FieldDecl>(Each)) {
        if (Field->getIdentifier() && Field->getName() == Name)
          return Field;
        if (Field->isAnonymousStructOrUnion())
          Open.push_back(Field->getType()->getAsCXXRecordDecl());
      }
    for (const CXXBaseSpecifier &Base : Of->bases())
      Open.push_back(Base.getType()->getAsCXXRecordDecl());
  }
  return nullptr;
}

bool keepsValueOf(const FunctionDecl *Function, unsigned iParameter) {
  return keepsArgument(Function, iParameter) ||
         keepsCopyOfArgument(Function, iParameter);
}

bool sharesStateWithArgument(const FunctionDecl *Function, unsigned iParameter) {
  return Function && !isLambdaFunction(Function) &&
         firstDeclarationParameterFact(Function, iParameter,
                                       AnnotationSharesStateWithArgument);
}

bool notGivenBackParameter(const FunctionDecl *Function, unsigned iParameter) {
  return Function && !isLambdaFunction(Function) &&
         firstDeclarationParameterFact(Function, iParameter,
                                       AnnotationNotGivenBack) &&
         !firstDeclarationParameterFact(Function, iParameter,
                                        AnnotationReturnsPart) &&
         !firstDeclarationParameterFact(Function, iParameter,
                                        AnnotationReturnsPartOrStatic) &&
         !mayBeCoroutine(Function);
}

bool runsBeforeCompletionParameter(const FunctionDecl *Function,
                                   unsigned iParameter) {
  return Function && !isLambdaFunction(Function) &&
         parameterFact(Function, iParameter,
                       AnnotationRunsGivenFunctionBeforeCompletion);
}

bool returnsGivenResultParameter(const FunctionDecl *Function,
                                 unsigned iParameter) {
  return Function && !isLambdaFunction(Function) &&
         parameterFact(Function, iParameter,
                       AnnotationReturnsGivenFunctionResult);
}

bool runsToCompletionParameter(const FunctionDecl *Function,
                               unsigned iParameter) {
  return Function && !isLambdaFunction(Function) &&
         parameterFact(Function, iParameter,
                       AnnotationRunsGivenFunctionToCompletion);
}

bool runsInPlaceParameter(const FunctionDecl *Function, unsigned iParameter) {
  // A function of the configuration's list (InPlaceCallees: the standard
  // library's `std::apply`, `std::invoke`, `std::visit`), which can't be
  // annotated: the one place both checks ask.
  if (Function && !isLambdaFunction(Function) &&
      listedInPlaceCallee(Function, iParameter))
    return true;
  if (!Function || isLambdaFunction(Function) ||
      !firstDeclarationParameterFact(Function, iParameter,
                                     AnnotationRunsGivenFunctionInPlace))
    return false;
  // Together with what says the opposite, or something else, of the same
  // function's callables: neither is credited by this annotation.
  if (statedAnnotation(Function, std::nullopt, AnnotationKeepsGivenFunction) ||
      statedAnnotation(Function, std::nullopt, AnnotationRunsGivenFunction))
    return false;
  for (unsigned i = 0; i < Function->getNumParams(); ++i)
    if (firstDeclarationParameterFact(Function, i, AnnotationKeepsGivenFunction))
      return false;
  return !mayBeCoroutine(Function);
}

bool givenFunctionRunsArgumentParameter(const FunctionDecl *Function,
                                        unsigned iParameter) {
  return Function && !isLambdaFunction(Function) &&
         firstDeclarationParameterFact(
             Function, iParameter, AnnotationGivenFunctionRunsArgumentInPlace);
}

bool runsHeldFunctionsParameter(const FunctionDecl *Function,
                                unsigned iParameter) {
  return Function && !isLambdaFunction(Function) &&
         firstDeclarationParameterFact(Function, iParameter,
                                       AnnotationRunsHeldFunctionsInPlace) &&
         !mayBeCoroutine(Function);
}

/// The `DMibReturnsPart` annotation of \p Function itself, as the
/// declaration rules count it (statedAnnotation).
static const AnnotateAttr *returnsPartAnnotation(const FunctionDecl *Function) {
  if (isLambdaFunction(Function))
    return nullptr;
  // The stated fact first: whether the result is a coroutine's is the
  // costly question.
  const AnnotateAttr *Stated =
      statedAnnotation(Function, std::nullopt, AnnotationReturnsPart);
  return Stated && !statesPartOrStatic(Function) && !mayBeCoroutine(Function)
             ? Stated
             : nullptr;
}

std::optional<StringRef> returnsPartName(const FunctionDecl *Function) {
  const AnnotateAttr *Attribute = returnsPartAnnotation(Function);
  if (!Attribute)
    return std::nullopt;
  for (const Expr *Argument : Attribute->args())
    if (const std::optional<StringRef> Text = literalTextOf(Argument))
      return Text->trim();
  return StringRef();
}

const NamedDecl *returnsPartNamed(const FunctionDecl *Function) {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Function);
  const std::optional<StringRef> Name = returnsPartName(Function);
  if (!Method || Method->isStatic() || !Name || Name->empty())
    return nullptr;
  llvm::SmallVector<const NamedDecl *, 2> Found;
  if (!lookupMember(
          Method->getParent(),
          DeclarationName(&const_cast<ASTContext &>(Method->getASTContext())
                               .Idents.get(*Name)),
          /*NonStatic=*/false, Found) ||
      Found.size() != 1)
    return nullptr;
  return Found.front();
}

const FieldDecl *returnsPartMember(const FunctionDecl *Function) {
  // A data member held by value that isn't `mutable`: a reference, mutable
  // or static member is a misuse, credited nowhere.
  const auto *Field = dyn_cast_or_null<FieldDecl>(returnsPartNamed(Function));
  if (!Field || Field->isMutable() || Field->getType()->isReferenceType() ||
      returnsPartSlotMisuse(Field->getType(), Function))
    return nullptr;
  return Field->getCanonicalDecl();
}

bool returnsPartOrStaticOfObject(const FunctionDecl *Function) {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Function);
  if (!Method || Method->isStatic() || isLambdaFunction(Function))
    return false;
  return (statedAnnotation(Function, std::nullopt,
                           AnnotationReturnsPartOrStatic) ||
          (statedAnnotation(Function, std::nullopt, AnnotationReturnsPart) &&
           statesPartOrStatic(Function))) &&
         !resultThroughReferenceArgument(Function) && !mayBeCoroutine(Function);
}

bool returnsPartOrStaticOfParameter(const FunctionDecl *Function,
                                    unsigned iParameter) {
  // (Of a lambda's parameter too, as returnsPartOfParameter.)
  return Function &&
         (firstDeclarationParameterFact(Function, iParameter,
                                        AnnotationReturnsPartOrStatic) ||
          (firstDeclarationParameterFact(Function, iParameter,
                                         AnnotationReturnsPart) &&
           statesPartOrStatic(Function))) &&
         !firstDeclarationParameterFact(Function, iParameter,
                                        AnnotationNotGivenBack) &&
         !mayBeCoroutine(Function);
}

bool givesPartOrStatic(const Expr *E) {
  const auto *Call = dyn_cast_or_null<CallExpr>(E);
  return Call && returnsPartOrStatic(Call->getDirectCallee());
}

bool canReturnPartOfObject(const FunctionDecl *Function) {
  return returnsPartOfObject(Function) || returnsPartOrStaticOfObject(Function);
}

bool canReturnPartOfParameter(const FunctionDecl *Function,
                              unsigned iParameter) {
  return returnsPartOfParameter(Function, iParameter) ||
         returnsPartOrStaticOfParameter(Function, iParameter);
}

bool returnsPartOrStatic(const FunctionDecl *Function) {
  if (!Function)
    return false;
  if (returnsPartOrStaticOfObject(Function))
    return true;
  for (unsigned iParameter = 0; iParameter < Function->getNumParams();
       ++iParameter)
    if (returnsPartOrStaticOfParameter(Function, iParameter))
      return true;
  return false;
}

/// Whether \p Function itself is declared DMibReturnsPart(), or
/// DMibReturnsPartOrStatic(), and what it returns is by its instantiation what a
/// reference member refers to (resultThroughReferenceArgument).
static bool partThroughReference(const FunctionDecl *Function) {
  return (statedAnnotation(Function, std::nullopt, AnnotationReturnsPart) ||
          statedAnnotation(Function, std::nullopt,
                           AnnotationReturnsPartOrStatic)) &&
         resultThroughReferenceArgument(Function);
}

bool returnsReachableOfObject(const FunctionDecl *Function) {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Function);
  return Method && !Method->isStatic() && !isLambdaFunction(Function) &&
         (statedAnnotation(Function, std::nullopt,
                           AnnotationReturnsReachable) ||
          partThroughReference(Function)) &&
         !mayBeCoroutine(Function);
}

bool resultReachableFromParameter(const FunctionDecl *Function,
                                  unsigned iParameter) {
  return Function &&
         firstDeclarationParameterFact(Function, iParameter,
                                       AnnotationReturnsReachable) &&
         !firstDeclarationParameterFact(Function, iParameter,
                                        AnnotationNotGivenBack) &&
         !mayBeCoroutine(Function);
}

bool returnsReachable(const FunctionDecl *Function) {
  if (!Function)
    return false;
  if (returnsReachableOfObject(Function))
    return true;
  for (unsigned iParameter = 0; iParameter < Function->getNumParams();
       ++iParameter)
    if (resultReachableFromParameter(Function, iParameter))
      return true;
  return false;
}

bool resultDesignatesParameter(const FunctionDecl *Function,
                               unsigned iParameter) {
  return resultRefersToParameter(Function, iParameter) ||
         resultReachableFromParameter(Function, iParameter) ||
         returnsPartOrStaticOfParameter(Function, iParameter);
}

bool everySourceIsPart(const FunctionDecl *Function) {
  if (!returnsPart(Function) || returnsReachableOfObject(Function))
    return false;
  for (unsigned i = 0; i < Function->getNumParams(); ++i)
    if (!returnsPartOfParameter(Function, i) &&
        resultDesignatesParameter(Function, i))
      return false;
  return true;
}

bool resultOfSeveral(const FunctionDecl *Function) {
  if (!Function)
    return false;
  unsigned nSources = resultDesignatesObject(Function) ? 1 : 0;
  for (unsigned i = 0; i < Function->getNumParams() && nSources < 2; ++i)
    nSources += resultDesignatesParameter(Function, i) ? 1 : 0;
  return nSources > 1;
}

bool resultOnlyOfObject(const FunctionDecl *Function) {
  if (!Function || !resultDesignatesObject(Function) ||
      returnsPartOrStatic(Function))
    return false;
  for (unsigned i = 0; i < Function->getNumParams(); ++i)
    if (resultDesignatesParameter(Function, i))
      return false;
  return true;
}

bool resultDesignatesObject(const FunctionDecl *Function) {
  return returnsPartOfObject(Function) || returnsReachableOfObject(Function) ||
         returnsPartOrStaticOfObject(Function);
}

bool returnsPart(const FunctionDecl *Function) {
  if (!Function)
    return false;
  if (returnsPartOfObject(Function))
    return true;
  for (unsigned iParameter = 0; iParameter < Function->getNumParams();
       ++iParameter)
    if (returnsPartOfParameter(Function, iParameter))
      return true;
  return false;
}

bool statedOnlyLater(const FunctionDecl *Function, StringRef Kind) {
  return statedOnlyLater(Function, std::nullopt, Kind);
}

bool keepsGivenFunctionItself(const FunctionDecl *Function) {
  return !isLambdaFunction(Function) &&
         firstDeclarationFact(Function, AnnotationKeepsGivenFunction);
}

bool keepsGivenFunctionParameter(const FunctionDecl *Function,
                                 unsigned iParameter) {
  return Function && !isLambdaFunction(Function) &&
         firstDeclarationParameterFact(Function, iParameter,
                                       AnnotationKeepsGivenFunction);
}

bool firstDeclarationParameterFact(const FunctionDecl *Function,
                                   unsigned iParameter, StringRef Kind) {
  return statedAnnotation(Function, iParameter, Kind) != nullptr;
}

const NamedDecl *writtenAt(const FunctionDecl *Function,
                           std::optional<unsigned> iParameter, StringRef Kind) {
  if (const FunctionDecl *Pattern = Function->getTemplateInstantiationPattern())
    Function = Pattern;
  const NamedDecl *Written = nullptr;
  // (Of several, the first.)
  for (const FunctionDecl *Each = Function->getMostRecentDecl(); Each;
       Each = Each->getPreviousDecl()) {
    const NamedDecl *Of = Each;
    if (iParameter)
      Of = *iParameter < Each->getNumParams() ? Each->getParamDecl(*iParameter)
                                              : nullptr;
    if (Of && llvm::any_of(Of->specific_attrs<AnnotateAttr>(),
                           [&](const AnnotateAttr *Attribute) {
                             return Attribute->getAnnotation() == Kind &&
                                    !Attribute->isInherited();
                           }))
      Written = Of;
  }
  return Written;
}

bool parameterStatedOnlyLater(const FunctionDecl *Function, StringRef Kind) {
  if (!Function)
    return false;
  for (unsigned iParameter = 0; iParameter < Function->getNumParams();
       ++iParameter)
    if (statedOnlyLater(Function, iParameter, Kind))
      return true;
  return false;
}

bool annotatedLambda(const LambdaExpr *Lambda, StringRef Kind) {
  const CXXMethodDecl *Operator = Lambda ? Lambda->getCallOperator() : nullptr;
  if (!Operator)
    return false;
  auto Has = [&](const Decl *D) {
    return llvm::any_of(D->specific_attrs<AnnotateAttr>(),
                        [&](const AnnotateAttr *Attribute) {
                          return Attribute->getAnnotation() == Kind;
                        });
  };
  return Has(Operator) ||
         llvm::any_of(Operator->parameters(),
                      [&](const ParmVarDecl *Parameter) { return Has(Parameter); });
}

/// Whether the parameter \p iParameter of \p Function, declared
/// DMibKeepsArgument, keeps the object it is given itself, as it is written:
/// any but one that names a template parameter and can be given a copy's source
/// (by value, `T const &`, `T &&`), of which only what a copy refers to is
/// kept. A `T &` that isn't to const isn't given to be copied, unless it is
/// declared so.
static bool keepsObjectAsWritten(const FunctionDecl *Function,
                                 unsigned iParameter) {
  const FunctionDecl *Pattern = Function->getTemplateInstantiationPattern();
  if (!Pattern || iParameter >= Pattern->getNumParams())
    return true;
  QualType Written = Pattern->getParamDecl(iParameter)->getType();
  if (const auto *Pack = Written->getAs<PackExpansionType>())
    Written = Pack->getPattern();
  return !Written->isDependentType() ||
         (Written->isLValueReferenceType() &&
          !Written->getPointeeType().isConstQualified() &&
          !keepsCopyOfArgument(Function, iParameter));
}

/// Whether the parameter \p iParameter of \p Function, an instantiation, is
/// one a forwarding function passes on, and nothing else: its pattern's
/// parameter is a forwarding reference (`tf_CParam &&`, also a pack element),
/// and every use of it in the body is `fg_Forward<tf_CParam>(p)` (a listed or
/// standard forward) given as an argument of a call or construction, to a
/// parameter that is declared to keep it (or itself is passed on so). What
/// such a forwarder keeps depends on the instantiation, which nothing but its
/// target's own declaration can say, so it is read from there: `keepsArgument`
/// of the forwarder holds of exactly the instantiations whose target keeps the
/// argument, and the forwarder needs no declaration (a declaration on the
/// pack would be false for every target that copies).
static unsigned forwardedKeeping(const FunctionDecl *Function,
                                 unsigned iParameter, unsigned Depth,
                                 bool bStaticStorage = false) {
  if (!Function || Depth > 4 || iParameter >= Function->getNumParams())
    return 0;
  const FunctionDecl *Pattern = Function->getTemplateInstantiationPattern();
  if (!Pattern || Pattern == Function || !Function->doesThisDeclarationHaveABody())
    return 0;
  static const char DerivedKeys[2] = {0, 0};
  static const char DerivedItselfKeys[2] = {0, 0};
  llvm::DenseMap<std::tuple<const Decl *, const char *, unsigned>, bool>
      &Cache = astCache<CStatedFacts>(Function->getASTContext()).Annotated;
  const auto Key = std::make_tuple(
      static_cast<const Decl *>(Function->getCanonicalDecl()),
      &DerivedKeys[bStaticStorage ? 1 : 0], iParameter + 1);
  const auto ItselfKey = std::make_tuple(
      static_cast<const Decl *>(Function->getCanonicalDecl()),
      &DerivedItselfKeys[bStaticStorage ? 1 : 0], iParameter + 1);
  if (const auto It = Cache.find(Key); It != Cache.end())
    return It->second ? (Cache.lookup(ItselfKey) ? 2u : 1u) : 0u;
  Cache[Key] = false;
  Cache[ItselfKey] = false;
  bool bAllItself = true;
  // The pattern's parameter: a forwarding reference of a template parameter.
  const ParmVarDecl *Patterned = patternParameterOf(Function, iParameter);
  if (!Patterned)
    return 0;
  QualType Written = Patterned->getType();
  if (const auto *Pack = Written->getAs<PackExpansionType>())
    Written = Pack->getPattern();
  const auto *Reference = Written->getAs<RValueReferenceType>();
  if (!Reference ||
      !Reference->getPointeeType()->getAs<TemplateTypeParmType>())
    return 0;
  const ParmVarDecl *Parameter = Function->getParamDecl(iParameter);
  ASTContext &Context = Function->getASTContext();
  // Every use of it, in the body and the member initializers.
  struct CUses : TCVisitOnce<CUses> {
    const ParmVarDecl *Parameter;
    llvm::SmallVector<const DeclRefExpr *, 2> Uses;
    bool shouldVisitImplicitCode() const { return true; }
    bool VisitDeclRefExpr(DeclRefExpr *E) {
      if (E->getDecl() == Parameter)
        Uses.push_back(E);
      return true;
    }
  } Visit;
  Visit.Parameter = Parameter;
  Visit.TraverseStmt(const_cast<Stmt *>(Function->getBody()));
  if (const auto *Constructor = dyn_cast<CXXConstructorDecl>(Function))
    for (const CXXCtorInitializer *Initializer : Constructor->inits())
      if (Initializer->getInit())
        Visit.TraverseStmt(const_cast<Expr *>(Initializer->getInit()));
  if (Visit.Uses.empty())
    return 0;
  TraversalKindScope AsIs(Context, TK_AsIs);
  for (const DeclRefExpr *Use : Visit.Uses) {
    // Through the forward.
    const Expr *Given = Use;
    const Expr *Forwarded = nullptr;
    for (int Step = 0; Step < 6; ++Step) {
      const auto Parents = Context.getParents(*Given);
      if (Parents.size() != 1)
        return 0;
      const auto *Parent = Parents[0].get<Expr>();
      if (!Parent)
        return 0;
      if (isa<ImplicitCastExpr, ParenExpr>(Parent)) {
        Given = Parent;
        continue;
      }
      const auto *Forward = dyn_cast<CallExpr>(Parent);
      const FunctionDecl *Forwarder =
          Forward ? Forward->getDirectCallee() : nullptr;
      // (One that isn't listed too, where it can give it back: what the
      // target does with it is what the caller is told.)
      if (!Forwarder || Forward->getNumArgs() != 1 ||
          Forward->getArg(0)->IgnoreParenImpCasts() != Use ||
          !(Forwarder->getBuiltinID() == Builtin::BIforward ||
            canGiveItsArgument(Forward)))
        return 0;
      Forwarded = Forward;
      break;
    }
    if (!Forwarded)
      return 0;
    // Given as an argument.
    const Expr *Argument = Forwarded;
    bool bKept = false;
    for (int Step = 0; Step < 6 && !bKept; ++Step) {
      const auto Parents = Context.getParents(*Argument);
      if (Parents.size() != 1)
        return 0;
      const auto *Parent = Parents[0].get<Expr>();
      if (!Parent)
        return 0;
      if (isa<ImplicitCastExpr, ParenExpr, MaterializeTemporaryExpr,
              CXXBindTemporaryExpr>(Parent)) {
        Argument = Parent;
        continue;
      }
      const FunctionDecl *Target = nullptr;
      llvm::SmallVector<const Expr *, 4> Arguments;
      if (const auto *Construct = dyn_cast<CXXConstructExpr>(Parent)) {
        Target = Construct->getConstructor();
        for (const Expr *Each : Construct->arguments())
          Arguments.push_back(Each);
      } else if (const auto *Call = dyn_cast<CallExpr>(Parent)) {
        Target = Call->getDirectCallee();
        const unsigned Offset =
            isa<CXXOperatorCallExpr>(Call) && Target &&
                    isa<CXXMethodDecl>(Target) &&
                    cast<CXXMethodDecl>(Target)->isImplicitObjectMemberFunction()
                ? 1
                : 0;
        for (unsigned k = Offset; k < Call->getNumArgs(); ++k)
          Arguments.push_back(Call->getArg(k));
      } else
        return 0;
      if (!Target)
        return 0;
      for (unsigned k = 0; k < Arguments.size() && k < Target->getNumParams();
           ++k)
        if (Arguments[k] == Argument) {
          const unsigned Derived =
              forwardedKeeping(Target, k, Depth + 1, bStaticStorage);
          if ((bStaticStorage
                   ? staticStorageOfDeclaration(Target->getParamDecl(k))
                   : parameterFact(Target, k, AnnotationKeepsArgument)) ||
              Derived) {
            bKept = true;
            // (Itself: of a declared parameter, as it is written; of a
            // forwarder, by what it forwards to.)
            const bool bItself =
                Derived ? Derived == 2 : keepsObjectAsWritten(Target, k);
            bAllItself = bAllItself && bItself;
          }
        }
      if (!bKept)
        return 0;
    }
    if (!bKept)
      return 0;
  }
  Cache[Key] = true;
  Cache[ItselfKey] = bAllItself;
  return bAllItself ? 2u : 1u;
}

bool forwardsStaticStorage(const Decl *D) {
  const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(D);
  const auto *Function =
      Parameter ? dyn_cast<FunctionDecl>(Parameter->getDeclContext()) : nullptr;
  return Function &&
         forwardedKeeping(Function, Parameter->getFunctionScopeIndex(), 0,
                          true) != 0;
}

bool keepsArgument(const FunctionDecl *Function, unsigned iParameter) {
  return parameterFact(Function, iParameter, AnnotationKeepsArgument) ||
         forwardedKeeping(Function, iParameter, 0) != 0;
}

/// Whether \p Parameter, of an Objective-C method or a block, is declared with
/// \p Kind: a method's on its first declaration or on that of a method it
/// overrides, which is what who sends the message sees.
static bool parameterFactOutsideFunctions(const ParmVarDecl *Parameter,
                                          StringRef Kind) {
  const DeclContext *Of = Parameter->getDeclContext();
  if (isa<BlockDecl>(Of))
    return ownAnnotation(Parameter, Kind) != nullptr;
  const auto *Method = dyn_cast<ObjCMethodDecl>(Of);
  if (!Method)
    return false;
  const llvm::ArrayRef<ParmVarDecl *> Parameters = Method->parameters();
  const unsigned iParameter =
      llvm::find(Parameters, Parameter) - Parameters.begin();
  if (iParameter == Parameters.size())
    return false;
  llvm::DenseMap<std::tuple<const Decl *, const char *, unsigned>, bool>
      &Annotated = astCache<CStatedFacts>(Method->getASTContext()).Annotated;
  const auto *First = cast<ObjCMethodDecl>(Method->getCanonicalDecl());
  const auto Key = std::make_tuple(static_cast<const Decl *>(First),
                                   Kind.data(), iParameter + 1);
  if (const auto It = Annotated.find(Key); It != Annotated.end())
    return It->second;
  llvm::SmallVector<const ObjCMethodDecl *, 4> Declarations;
  First->getOverriddenMethods(Declarations);
  Declarations.push_back(First);
  const bool bFound =
      llvm::any_of(Declarations, [&](const ObjCMethodDecl *Each) {
        return iParameter < Each->param_size() &&
               ownAnnotation(Each->parameters()[iParameter], Kind);
      });
  Annotated[Key] = bFound;
  return bFound;
}

bool keepsArgument(const ParmVarDecl *Parameter) {
  if (!Parameter)
    return false;
  if (const auto *Function =
          dyn_cast<FunctionDecl>(Parameter->getDeclContext()))
    return keepsArgument(Function, Parameter->getFunctionScopeIndex());
  // (A property keeps what it is set to.)
  const auto *Method = dyn_cast<ObjCMethodDecl>(Parameter->getDeclContext());
  return (Method && cast<ObjCMethodDecl>(Method->getCanonicalDecl())
                        ->isPropertyAccessor()) ||
         parameterFactOutsideFunctions(Parameter, AnnotationKeepsArgument);
}

bool resultDesignatesParameter(const ParmVarDecl *Parameter) {
  if (!Parameter)
    return false;
  if (const auto *Function =
          dyn_cast<FunctionDecl>(Parameter->getDeclContext()))
    return resultDesignatesParameter(Function,
                                     Parameter->getFunctionScopeIndex());
  auto Declared = [&](StringRef Kind) {
    return parameterFactOutsideFunctions(Parameter, Kind);
  };
  return (Declared(AnnotationReturnsPart) ||
          Declared(AnnotationReturnsReachable) ||
          Declared(AnnotationReturnsPartOrStatic) ||
          Declared(AnnotationForwardsArgument)) &&
         !Declared(AnnotationNotGivenBack);
}

bool runsInPlaceParameter(const ParmVarDecl *Parameter) {
  if (!Parameter)
    return false;
  if (const auto *Function =
          dyn_cast<FunctionDecl>(Parameter->getDeclContext()))
    return runsInPlaceParameter(Function, Parameter->getFunctionScopeIndex()) ||
           runsToCompletionParameter(Function,
                                     Parameter->getFunctionScopeIndex());
  return parameterFactOutsideFunctions(Parameter,
                                       AnnotationRunsGivenFunctionInPlace) ||
         parameterFactOutsideFunctions(Parameter,
                                       AnnotationRunsGivenFunctionToCompletion);
}

bool keepsArgumentItself(const FunctionDecl *Callee, unsigned iParameter) {
  if (!Callee || iParameter >= Callee->getNumParams() ||
      !keepsArgument(Callee, iParameter))
    return false;
  // A forwarder keeps the argument itself where what it forwards it to does.
  if (!parameterFact(Callee, iParameter, AnnotationKeepsArgument))
    return forwardedKeeping(Callee, iParameter, 0) == 2;
  return keepsObjectAsWritten(Callee, iParameter);
}

bool keepsThis(const ParmVarDecl *Parameter) {
  const auto *Function =
      Parameter ? dyn_cast<FunctionDecl>(Parameter->getDeclContext()) : nullptr;
  return Function && parameterFact(Function, Parameter->getFunctionScopeIndex(),
                                   AnnotationKeepsThis);
}

bool keepsThis(const FunctionDecl *Function) {
  return Function && isa<CXXMethodDecl>(Function) &&
         statedFact(Function->getCanonicalDecl(), AnnotationKeepsThis);
}

bool dropsAnnotation(const FunctionDecl *Function) {
  return Function && statedFact(Function->getCanonicalDecl(),
                                AnnotationDropsAnnotation);
}

bool releasesOwned(const FunctionDecl *Function) {
  return Function && isa<CXXMethodDecl>(Function) &&
         statedFact(Function->getCanonicalDecl(), AnnotationReleasesOwned);
}

bool waitsForCompletion(const CXXMethodDecl *Method) {
  return Method && !Method->isStatic() &&
         statedFact(Method->getCanonicalDecl(), AnnotationWaitsForCompletion);
}

bool unverifiedFunction(const FunctionDecl *Function) {
  return Function && firstDeclarationFact(Function, AnnotationUnverified);
}

bool uncheckedAddressParameter(const ParmVarDecl *Parameter) {
  const auto *Function =
      Parameter ? dyn_cast<FunctionDecl>(Parameter->getDeclContext()) : nullptr;
  return Function && parameterFact(Function, Parameter->getFunctionScopeIndex(),
                                   AnnotationUncheckedAddress);
}

bool freshStorageFunction(const FunctionDecl *Function) {
  return Function && !isLambdaFunction(Function) &&
         statedAnnotation(Function, std::nullopt, AnnotationFreshStorage) &&
         !mayBeCoroutine(Function);
}

bool advancesWithinType(QualType Type) {
  if (Type.isNull())
    return false;
  if (Type->isDependentType())
    return true;
  if (!Type->isReferenceType() && !Type->isPointerType())
    return false;
  const QualType Held = Type->getPointeeType();
  return Held->isPointerType() && !Held.isConstQualified();
}

bool advancesWithinParameter(const FunctionDecl *Function,
                             unsigned iParameter) {
  return Function && iParameter < Function->getNumParams() &&
         !isLambdaFunction(Function) &&
         advancesWithinType(Function->getParamDecl(iParameter)->getType()) &&
         parameterFact(Function, iParameter, AnnotationAdvancesWithin) &&
         !mayBeCoroutine(Function);
}

bool ownedPartMember(const FieldDecl *Field) {
  return Field && statedFact(Field, AnnotationOwnedPart) &&
         ownedPartCandidate(Field);
}

bool declaredUnlinksEntry(const FunctionDecl *Function, unsigned iParameter) {
  return parameterFact(Function, iParameter, AnnotationUnlinksEntry);
}

bool ownsLinkedMember(const FieldDecl *Field) {
  return Field && statedFact(Field, AnnotationOwnsLinked) &&
         ownsLinkedCandidate(Field);
}

bool ownsLinkedCandidate(const FieldDecl *Field) {
  if (!Field)
    return false;
  const QualType Type = Field->getType();
  return !Type->isReferenceType() &&
         (Type->isDependentType() || Type->isRecordType());
}

bool ownedPartCandidate(const FieldDecl *Field) {
  if (!Field)
    return false;
  QualType Type = Field->getType();
  if (Type->isDependentType())
    return true;
  if (const ArrayType *Array = Type->getAsArrayTypeUnsafe())
    Type = Field->getASTContext().getBaseElementType(Array);
  return Type->isPointerType();
}

bool memberPointeeIsPart(const FieldDecl *Field, QualType Type,
                         const ASTContext &Context) {
  if (ownedPartMember(Field))
    return true;
  if (Type.isNull())
    return false;
  const EOwnerKind Owner = ownerKindOf(Type, Context);
  return Owner == EOwnerKind::Shared || Owner == EOwnerKind::Unique ||
         Owner == EOwnerKind::Buffer;
}

bool returnsNew(const FunctionDecl *Function) {
  return Function && statedFact(Function->getCanonicalDecl(), AnnotationReturnsNew);
}

bool distinctParameter(const ParmVarDecl *Parameter) {
  const auto *Function =
      Parameter ? dyn_cast<FunctionDecl>(Parameter->getDeclContext()) : nullptr;
  return Function && parameterFact(Function, Parameter->getFunctionScopeIndex(),
                                   AnnotationDistinct);
}

bool hasDistinctParameter(const FunctionDecl *Function) {
  if (!Function)
    return false;
  for (unsigned iParameter = 0; iParameter < Function->getNumParams();
       ++iParameter)
    if (parameterFact(Function, iParameter, AnnotationDistinct))
      return true;
  return false;
}

bool setByOwnClass(const FieldDecl *Field) {
  return statedFact(Field, AnnotationSetByOwnClass);
}

bool intrusiveLink(const CXXRecordDecl *Record) {
  return classFact(Record, AnnotationIntrusiveLink);
}

bool intrusiveCollection(const CXXRecordDecl *Record) {
  return classFact(Record, AnnotationIntrusiveCollection);
}

bool setInConstructorOfDeclaration(const FieldDecl *Field) {
  return statedFact(Field, AnnotationSetInConstructor);
}

bool staticStorageOnActorReference(const Decl *D) {
  const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(D);
  const auto *Method =
      Parameter ? dyn_cast<CXXMethodDecl>(Parameter->getDeclContext())
                : nullptr;
  return Method && !Method->isStatic() &&
         Parameter->getType()->isReferenceType() &&
         isActorClass(Method->getParent());
}

QualType atomicPointerType(QualType Type) {
  if (Type.isNull())
    return QualType();
  QualType Held;
  if (const auto *Atomic = Type->getAs<AtomicType>())
    Held = Atomic->getValueType();
  else if (const auto *Class = dyn_cast_or_null<ClassTemplateSpecializationDecl>(
               Type->getAsCXXRecordDecl());
           Class && Class->getIdentifier() && Class->getName() == "atomic" &&
           Class->isInStdNamespace() && Class->getTemplateArgs().size() >= 1 &&
           Class->getTemplateArgs()[0].getKind() == TemplateArgument::Type)
    Held = Class->getTemplateArgs()[0].getAsType();
  if (Held.isNull() || !Held->isPointerType())
    return QualType();
  return Held.withCVRQualifiers(Held.getCVRQualifiers() |
                                Type.getCVRQualifiers());
}

bool staticStorageMisuse(const Decl *D) {
  // On a structured binding, a misuse credited nowhere (round 340).
  if (isa_and_nonnull<BindingDecl>(D))
    return true;
  // A reference parameter of a non-static member function of an actor: an
  // actor call binds it to the copy it makes.
  if (staticStorageOnActorReference(D))
    return true;
  QualType Type;
  // Of a coroutine, what its future gives (round 323).
  if (const auto *Function = dyn_cast_or_null<FunctionDecl>(D))
    Type = declaredResultType(Function);
  else if (const auto *Value = dyn_cast_or_null<ValueDecl>(D))
    Type = Value->getType();
  else
    return true;
  if (const auto *Variable = dyn_cast<VarDecl>(D);
      Variable && Variable->isExceptionVariable())
    return true;
  // Also of an anonymous struct or union, a member of the class around it,
  // in a union.
  if (const auto *Field = dyn_cast<FieldDecl>(D)) {
    for (const RecordDecl *Record = Field->getParent(); Record;
         Record = Record->isAnonymousStructOrUnion()
                      ? dyn_cast<RecordDecl>(Record->getParent())
                      : nullptr)
      if (Record->isUnion())
        return true;
  }
  // Of a pack, `tp_CValue const *...p_pValues`, each of its parameters.
  if (const auto *Expansion = Type->getAs<PackExpansionType>())
    Type = Expansion->getPattern();
  // A reference to a pointer, another reference, a view, an iterator or a
  // handle (slotPartType, the one classification): such a referent only
  // refers on, the annotation would vouch for it, not for what it shows
  // (round 349, RULES section 5).
  if (Type->isReferenceType()) {
    const QualType Referent = Type.getNonReferenceType();
    return Referent->isPointerType() || Referent->isReferenceType() ||
           Referent->isMemberPointerType() ||
           (!Referent->isDependentType() &&
            slotPartType(Referent, D->getASTContext()));
  }
  // (An atomic pointer is a pointer slot; no function gives one.)
  return !Type->isPointerType() && !Type->isDependentType() &&
         (isa<FunctionDecl>(D) || atomicPointerType(Type).isNull());
}

bool staticStorageArray(const Decl *D) {
  if (!isa_and_nonnull<FieldDecl, ParmVarDecl>(D) || !staticStorageStated(D) ||
      staticStorageOnActorReference(D))
    return false;
  if (const auto *Field = dyn_cast<FieldDecl>(D))
    for (const RecordDecl *Record = Field->getParent(); Record;
         Record = Record->isAnonymousStructOrUnion()
                      ? dyn_cast<RecordDecl>(Record->getParent())
                      : nullptr)
      if (Record->isUnion())
        return false;
  QualType Type = cast<ValueDecl>(D)->getType();
  if (isa<ParmVarDecl>(D)) {
    if (!Type->isLValueReferenceType())
      return false;
    Type = Type.getNonReferenceType();
  }
  return Type->isArrayType() &&
         D->getASTContext().getBaseElementType(Type)->isPointerType();
}

bool staticStorageSlotReference(const Decl *D) {
  if (!isa_and_nonnull<ParmVarDecl>(D) || !staticStorageStated(D) ||
      staticStorageOnActorReference(D))
    return false;
  const QualType Type = cast<ValueDecl>(D)->getType();
  // A reference to a pointer it can change: one to a const pointer can be
  // bound to a temporary and changes nothing (still the misuse it was).
  return Type->isLValueReferenceType() &&
         Type.getNonReferenceType()->isPointerType() &&
         !Type.getNonReferenceType().isConstQualified() &&
         !Type.getNonReferenceType()->getPointeeType()->isFunctionType();
}

bool staticStorageOfDeclaration(const Decl *D) {
  // (Of a parameter of an instantiation of a forwarding function: the
  // declaration of what it is forwarded to, forwardedKeeping.)
  // An array of pointers declared so speaks of what its elements point to, not
  // of itself.
  return (staticStorageStated(D) && !staticStorageMisuse(D) &&
          !staticStorageArray(D)) ||
         forwardsStaticStorage(D);
}

bool staticStorageStated(const Decl *D) {
  if (!D)
    return false;
  // As the declaration rules count it (statedAnnotation), which every use
  // sees and is verified against; one only a later declaration states
  // credits nothing (and is reported by malterlib-actor-phase).
  if (const auto *Parameter = dyn_cast<ParmVarDecl>(D)) {
    const auto *Function = dyn_cast<FunctionDecl>(Parameter->getDeclContext());
    // (A parameter of a function TYPE written in a declarator, a pointer to
    // function's or a pointer to member function's: the type's own
    // declaration, with no other declaration to state it first; D28.)
    if (!Function)
      return llvm::any_of(Parameter->specific_attrs<AnnotateAttr>(),
                          [](const AnnotateAttr *Attribute) {
                            return Attribute->getAnnotation() ==
                                   AnnotationStaticStorage;
                          });
    return statedAnnotation(Function, Parameter->getFunctionScopeIndex(),
                            AnnotationStaticStorage);
  }
  if (const auto *Function = dyn_cast<FunctionDecl>(D))
    return statedAnnotation(Function, std::nullopt, AnnotationStaticStorage);
  // Of a variable, on its first declaration itself.
  auto OwnStated = [](const Decl *First) {
    return llvm::any_of(First->specific_attrs<AnnotateAttr>(),
                        [](const AnnotateAttr *Attribute) {
                          return Attribute->getAnnotation() ==
                                 AnnotationStaticStorage;
                        });
  };
  if (const auto *Variable = dyn_cast<VarDecl>(D)) {
    // A static data member of a class template specialized explicitly is
    // covered only by its own annotation (round 351): on its own
    // declaration, written out of the class, not the member clang made in
    // the class's instantiation from the template's.
    if (Variable->isStaticDataMember() &&
        Variable->getTemplateSpecializationKind() == TSK_ExplicitSpecialization)
      return llvm::any_of(Variable->redecls(), [&](const VarDecl *Each) {
        return Each->isOutOfLine() &&
               llvm::any_of(Each->specific_attrs<AnnotateAttr>(),
                            [](const AnnotateAttr *Attribute) {
                              return !Attribute->isInherited() &&
                                     Attribute->getAnnotation() ==
                                         AnnotationStaticStorage;
                            });
      });
    const VarDecl *First = Variable->getFirstDecl();
    if (const VarDecl *Pattern = First->getTemplateInstantiationPattern())
      First = Pattern->getFirstDecl();
    return OwnStated(First);
  }
  return statedFact(D, AnnotationStaticStorage);
}

std::optional<StringRef> entriesOfName(const Decl *D) {
  if (!D)
    return std::nullopt;
  // Of a function, its result, or a parameter, as the declaration rules
  // count it (statedAnnotation); of a member, on it or its pattern.
  const AnnotateAttr *Attribute = nullptr;
  if (const auto *Parameter = dyn_cast<ParmVarDecl>(D)) {
    if (const auto *Function =
            dyn_cast<FunctionDecl>(Parameter->getDeclContext()))
      Attribute = statedAnnotation(Function, Parameter->getFunctionScopeIndex(),
                                   AnnotationActorEntriesOf);
  } else if (const auto *Function = dyn_cast<FunctionDecl>(D))
    Attribute =
        statedAnnotation(Function, std::nullopt, AnnotationActorEntriesOf);
  else
    Attribute = ownOrPatternAnnotation(D, AnnotationActorEntriesOf);
  if (!Attribute)
    return std::nullopt;
  for (const Expr *Argument : Attribute->args())
    if (const std::optional<StringRef> Text = literalTextOf(Argument))
      return Text->trim();
  return StringRef();
}

/// The member that \p Attribute, a `DMibActorEntryCleared(Member)`, names.
static StringRef entryClearedNameOf(const AnnotateAttr &Attribute) {
  for (const Expr *Argument : Attribute.args())
    if (const std::optional<StringRef> Text = literalTextOf(Argument))
      return Text->trim();
  return StringRef();
}

std::optional<StringRef> furtherEntryClearedName(const Decl *D) {
  const std::optional<StringRef> First = entryClearedName(D);
  if (!First)
    return std::nullopt;
  for (const auto *Attribute : D->specific_attrs<AnnotateAttr>())
    if (Attribute->getAnnotation() == AnnotationActorEntryCleared)
      if (const StringRef Name = entryClearedNameOf(*Attribute); Name != *First)
        return Name;
  return std::nullopt;
}

std::optional<StringRef> entryClearedName(const Decl *D) {
  // Of a member, on it or its pattern; on any other declaration, too, which
  // is a misuse the declaration check reports.
  const AnnotateAttr *Attribute =
      D ? ownOrPatternAnnotation(D, AnnotationActorEntryCleared) : nullptr;
  if (!Attribute)
    return std::nullopt;
  return entryClearedNameOf(*Attribute);
}

const RecordDecl *
namedClassOf(const FieldDecl *Field,
             llvm::SmallVectorImpl<const FieldDecl *> *Anonymous) {
  if (!Field)
    return nullptr;
  const RecordDecl *Record = Field->getParent();
  while (Record && Record->isAnonymousStructOrUnion()) {
    const auto *Outer = dyn_cast<RecordDecl>(Record->getParent());
    if (!Outer)
      return nullptr;
    // (The anonymous member of the class around it whose type it is.)
    const FieldDecl *Member = nullptr;
    for (const FieldDecl *Each : Outer->fields())
      if (const RecordDecl *Of = Each->getType()->getAsRecordDecl();
          Each->isAnonymousStructOrUnion() && Of &&
          Of->getCanonicalDecl() == Record->getCanonicalDecl())
        Member = Each;
    if (!Member)
      return nullptr;
    if (Anonymous)
      Anonymous->insert(Anonymous->begin(), Member);
    Record = Outer;
  }
  return Record;
}

const FieldDecl *entryClearedDeclaration(const Decl *D) {
  const auto *Field = dyn_cast_or_null<FieldDecl>(D);
  const std::optional<StringRef> Name = entryClearedName(Field);
  if (!Name || Name->empty())
    return nullptr;
  // (Of a pointer in an anonymous struct or union, the class around it,
  // whose member it is: NY9, the coordinator's decision.)
  const auto *Class = dyn_cast_or_null<CXXRecordDecl>(namedClassOf(Field));
  llvm::SmallVector<const NamedDecl *, 2> Found;
  if (!Class ||
      !lookupMember(Class,
                    DeclarationName(&const_cast<ASTContext &>(
                                         Field->getASTContext())
                                         .Idents.get(*Name)),
                    /*NonStatic=*/true, Found) ||
      Found.size() != 1)
    return nullptr;
  // Of the class itself: what removes from a base's member can't see a
  // pointer a derived class declares.
  const auto *Member = dyn_cast<FieldDecl>(Found.front());
  return Member && Member->getParent()->getCanonicalDecl() ==
                       Class->getCanonicalDecl()
             ? Member
             : nullptr;
}

namespace {
/// Of each declaration, the member entriesOf resolved it to.
struct CEntriesOf {
  llvm::DenseMap<const Decl *, const FieldDecl *> Members;
};
} // namespace

const FieldDecl *entriesOfDeclaration(const Decl *D) {
  // On a structured binding, a misuse credited nowhere (round 340).
  if (isa_and_nonnull<BindingDecl>(D))
    return nullptr;
  const std::optional<StringRef> Name = entriesOfName(D);
  if (!Name || Name->empty())
    return nullptr;
  // On a coroutine's result a misuse, credited nowhere (round 326).
  if (const auto *Function = dyn_cast<FunctionDecl>(D);
      Function && mayBeCoroutine(Function))
    return nullptr;
  auto [It, Inserted] =
      astCache<CEntriesOf>(D->getASTContext()).Members.try_emplace(D, nullptr);
  if (!Inserted)
    return It->second;
  // The class: of a member its record, of a parameter its member function's.
  const CXXRecordDecl *Class = nullptr;
  if (const auto *Field = dyn_cast<FieldDecl>(D))
    Class = dyn_cast<CXXRecordDecl>(Field->getParent());
  else if (const auto *Parameter = dyn_cast<ParmVarDecl>(D)) {
    if (const auto *Method =
            dyn_cast<CXXMethodDecl>(Parameter->getDeclContext()))
      Class = Method->getParent();
  } else if (const auto *Method = dyn_cast<CXXMethodDecl>(D))
    // Of a member function, its result, of a member of its object.
    Class = Method->getParent();
  // The non-static data member of that name that member lookup in the class
  // finds, one alone, as C++ member lookup finds it (lookupMember): of the
  // class, else of its bases, the nearest that declares the name along each
  // path; one member of one subobject, also of a virtual base that several
  // paths share; else (members of two subobjects, a name a nearer class
  // declares as anything else) none.
  auto Find = [&](const CXXRecordDecl *Record) -> const FieldDecl * {
    llvm::SmallVector<const NamedDecl *, 2> Found;
    if (!lookupMember(Record,
                      DeclarationName(&const_cast<ASTContext &>(D->getASTContext())
                                           .Idents.get(*Name)),
                      /*NonStatic=*/true, Found) ||
        Found.size() != 1)
      return nullptr;
    return dyn_cast<FieldDecl>(Found.front());
  };
  It->second = Find(Class);
  return It->second;
}

std::optional<std::pair<unsigned, unsigned>>
twicePhaseMisuse(const Decl *D, StringRef Kind) {
  const AnnotateAttr *First = nullptr;
  for (const auto *Attribute : D->specific_attrs<AnnotateAttr>()) {
    if (Attribute->getAnnotation() != Kind || Attribute->isInherited())
      continue;
    if (!First)
      First = Attribute;
    else if (parsePhases(Attribute) != parsePhases(First))
      return std::pair{parsePhases(First), parsePhases(Attribute)};
  }
  return std::nullopt;
}

bool phaseEntryMisuse(const FunctionDecl *Function) {
  const AnnotateAttr *Entry =
      Function ? ownAnnotation(Function, AnnotationActorPhaseEntry) : nullptr;
  if (!Entry)
    return false;
  const auto *Method = dyn_cast<CXXMethodDecl>(Function->getCanonicalDecl());
  if (!Method || Method->isStatic())
    return true;
  // The phases whose flag the class holds: declared in it, on a member
  // function or a data member, or in what it holds by value (also their
  // bases), not in its own bases, which every actor shares.
  unsigned Flags = 0;
  llvm::SmallVector<std::pair<const CXXRecordDecl *, bool>, 8> Work{
      {Method->getParent(), false}};
  llvm::SmallPtrSet<const CXXRecordDecl *, 16> Visited;
  while (!Work.empty()) {
    auto [Record, Bases] = Work.pop_back_val();
    if (!Record || !Record->hasDefinition() ||
        !Visited.insert(Record->getDefinition()).second)
      continue;
    Record = Record->getDefinition();
    for (const Decl *Member : Record->decls()) {
      const Decl *Declared = Member;
      if (const auto *Template = dyn_cast<FunctionTemplateDecl>(Member))
        Declared = Template->getTemplatedDecl();
      if (!isa<CXXMethodDecl, FieldDecl>(Declared))
        continue;
      if (const AnnotateAttr *Flag =
              ownAnnotation(Declared, AnnotationActorPhaseFlag))
        Flags |= parsePhases(Flag);
      if (const auto *Field = dyn_cast<FieldDecl>(Declared);
          Field && !Field->getType()->isReferenceType() &&
          !Field->getType()->isPointerType())
        Work.push_back(
            {Field->getType()->getBaseElementTypeUnsafe()->getAsCXXRecordDecl(),
             true});
    }
    if (Bases)
      for (const CXXBaseSpecifier &Base : Record->bases())
        Work.push_back({Base.getType()->getAsCXXRecordDecl(), true});
  }
  const unsigned Begun = parsePhases(Entry) & ~ActorPhase_Owner;
  return !Begun || (Begun & ~Flags) != 0;
}

unsigned phasesOfAnnotation(const AnnotateAttr *Attribute) {
  return parsePhases(Attribute);
}

std::optional<unsigned> annotatedPhases(const Decl *D, StringRef Kind) {
  // A DMibActorPhaseEntry where it is a misuse credits nothing
  // (phaseEntryMisuse).
  if (Kind == AnnotationActorPhaseEntry)
    if (const auto *Function = dyn_cast<FunctionDecl>(D);
        Function && phaseEntryMisuse(Function))
      return std::nullopt;
  // An override runs in the phases of each of the functions it overrides,
  // which virtual calls can reach it through, and in those of its own.
  if (const auto *Method = dyn_cast<CXXMethodDecl>(D);
      Method && Method->size_overridden_methods() > 0) {
    std::optional<unsigned> Phases;
    for (const CXXMethodDecl *Overridden : overrideClosure(Method))
      if (const AnnotateAttr *Attribute =
              Overridden == Method ? ownAnnotation(Method, Kind)
                                   : ownOrPatternAnnotation(Overridden, Kind))
        Phases = Phases.value_or(0) | parsePhases(Attribute);
    if (Phases)
      return Phases;
  }
  if (const AnnotateAttr *Attribute = findAnnotation(D, Kind)) {
    // A DMibActorEntries on a member of a class that isn't a listed
    // container credits nothing (unlistedCollection).
    if (Kind == AnnotationActorEntries)
      if (const auto *Field = dyn_cast<FieldDecl>(D);
          Field && unlistedCollection(Field))
        return std::nullopt;
    return parsePhases(Attribute);
  }
  return std::nullopt;
}

std::optional<std::pair<unsigned, std::optional<unsigned>>>
laterPhaseMisuse(const FunctionDecl *Function, StringRef Kind) {
  const FunctionDecl *First = Function->getCanonicalDecl();
  if (First == Function)
    return std::nullopt;
  const AnnotateAttr *Written = nullptr;
  for (const auto *Attribute : Function->specific_attrs<AnnotateAttr>())
    if (Attribute->getAnnotation() == Kind && !Attribute->isInherited())
      Written = Attribute;
  if (!Written)
    return std::nullopt;
  const AnnotateAttr *Stated = ownAnnotation(First, Kind);
  if (Stated && parsePhases(Stated) == parsePhases(Written))
    return std::nullopt;
  return std::pair{parsePhases(Written),
                   Stated ? std::optional<unsigned>(parsePhases(Stated))
                          : std::nullopt};
}

bool hasAnnotation(const Decl *D, StringRef Kind) {
  if (!D)
    return false;
  if (findAnnotation(D, Kind))
    return true;
  const auto *Record = dyn_cast<CXXRecordDecl>(D);
  if (const auto *Method = dyn_cast<CXXMethodDecl>(D))
    Record = Method->getParent();
  // A class derived from an annotated class is annotated too, each base
  // looked at once.
  llvm::SmallVector<const CXXRecordDecl *, 8> Work{Record};
  llvm::SmallPtrSet<const CXXRecordDecl *, 16> Visited;
  while (!Work.empty()) {
    const CXXRecordDecl *Current = Work.pop_back_val();
    if (!Current || !Visited.insert(Current).second)
      continue;
    if (ownAnnotation(Current, Kind))
      return true;
    if (const CXXRecordDecl *Pattern =
            Current->getTemplateInstantiationPattern();
        Pattern && Pattern != Current && ownAnnotation(Pattern, Kind))
      return true;
    if (Current->hasDefinition())
      for (const CXXBaseSpecifier &Base : Current->getDefinition()->bases())
        Work.push_back(Base.getType()->getAsCXXRecordDecl());
  }
  return false;
}

std::string phaseNames(unsigned Phases) {
  llvm::SmallVector<StringRef, 3> Names;
  if (Phases & ActorPhase_Destroy)
    Names.push_back("Destroy");
  if (Phases & ActorPhase_StopApp)
    Names.push_back("StopApp");
  if (Phases & ActorPhase_Owner)
    Names.push_back("Owner");
  if (Names.empty())
    return "no phase";
  std::string Result;
  for (size_t iName = 0; iName < Names.size(); ++iName) {
    if (iName > 0)
      Result += iName + 1 == Names.size() ? " and " : ", ";
    Result += Names[iName];
  }
  return Result;
}

bool inDeferredLambda(const Stmt *Site, ASTContext &Context) {
  // (A closure that a local object is given to keep runs later when that object
  // leaves, R153. That it stays local doesn't tell that the closure does: a
  // function or the destructor of its class can give it out, until 7.2.1g holds
  // the class to what it keeps, R249.)
  auto RunsInCall = [&](const FunctionDecl *Function,
                        const LambdaExpr *Lambda) {
    return flow::localKeeperStays(Lambda, Context).value_or(true) &&
           closureRunsInCall(Function, Lambda, Context);
  };
  DynTypedNode Node = DynTypedNode::create(*Site);
  const Stmt *Child = Site;
  const LambdaExpr *Inner = nullptr;
  const CXXCtorInitializer *MemberInitializer = nullptr;
  for (int Depth = 0; Depth < 256; ++Depth) {
    const auto Parents = instantiatedParents(Node, Context);
    if (Parents.empty())
      return Inner != nullptr;
    Node = Parents[0];
    // From its body, also through its call operator, not what initializes
    // its captures, which runs where it is made.
    const LambdaExpr *Lambda = Node.get<LambdaExpr>();
    if (Lambda && Child != Lambda->getBody())
      Lambda = nullptr;
    // An Objective-C block's code, which can run after what makes it ends
    // (round 350).
    if (closureOfCode(Node, Child) && Node.get<BlockDecl>())
      return true;
    const auto *Function = Node.get<FunctionDecl>();
    if (const auto *Operator = dyn_cast_or_null<CXXMethodDecl>(Function);
        Operator && Operator->getParent()->isLambda()) {
      Lambda = lambdaOfCallOperator(Operator, Context);
      // One made in an initializer, which the parents don't lead to.
      if (!Lambda)
        return (Inner && !RunsInCall(Operator, Inner)) ||
               isa_and_nonnull<CoroutineBodyStmt>(Operator->getBody()) ||
               !closureRunsInInitializer(
                   Operator->getParent()->getLambdaContextDecl(),
                   Operator->getParent(), Context);
    }
    if (Lambda) {
      if (Inner && !RunsInCall(Lambda->getCallOperator(), Inner))
        return true;
      if (isa_and_nonnull<CoroutineBodyStmt>(
              Lambda->getCallOperator()->getBody()))
        return true;
      Inner = Lambda;
      Node = DynTypedNode::create(*Lambda);
      Child = Lambda;
      continue;
    }
    if (const auto *Initialized = Node.get<CXXCtorInitializer>())
      MemberInitializer = Initialized;
    if (Function && Child == Function->getBody())
      return Inner && !RunsInCall(Function, Inner);
    if (Function)
      return Inner && !closureRunsInInitializer(MemberInitializer,
                                                Inner->getLambdaClass(),
                                                Context);
    if (Node.get<FieldDecl>() ||
        (Node.get<VarDecl>() && !Node.get<VarDecl>()->hasLocalStorage()))
      return Inner && !closureRunsInInitializer(Node.get<Decl>(),
                                                Inner->getLambdaClass(),
                                                Context);
    Child = Node.get<Stmt>();
  }
  return false;
}

const FunctionDecl *enclosingPhaseFunction(const Stmt *S, ASTContext &Context) {
  DynTypedNode Node = DynTypedNode::create(*S);
  for (int Depth = 0; Depth < 256; ++Depth) {
    const auto Parents = instantiatedParents(Node, Context);
    if (Parents.empty())
      return nullptr;
    Node = Parents[0];
    if (const auto *Function = Node.get<FunctionDecl>()) {
      const auto *Method = dyn_cast<CXXMethodDecl>(Function);
      if (!Method || !Method->getParent()->isLambda())
        return Function;
    }
  }
  return nullptr;
}

unsigned contextPhases(const FunctionDecl *Function) {
  if (!Function)
    return 0;
  unsigned Phases = 0;
  if (std::optional<unsigned> Phase =
          annotatedPhases(Function, AnnotationActorPhase))
    Phases |= *Phase;
  if (std::optional<unsigned> Entry =
          annotatedPhases(Function, AnnotationActorPhaseEntry))
    Phases |= *Entry;
  return Phases & ~ActorPhase_Owner;
}

/// What \p Object, or what it points to when it is a pointer
/// (pointeeRelation), is relative to the own object of the actor: what names
/// it is `this`, or what is proven to be it (provenOwnObject), or a parameter
/// given the object of the current actor, `_pActor` of a static or free
/// function, which its callers are checked to give it.
static CObjectRelation relationToOwnActor(
    const Expr *Object, ASTContext *Context, bool ThisIsOwn = true,
    const llvm::SmallPtrSetImpl<const ParmVarDecl *> *Foreign = nullptr) {
  auto NamesOwnObject = [ThisIsOwn, Foreign](const Expr *E) {
    if (isa<CXXThisExpr>(E))
      return ThisIsOwn;
    if (const auto *Ref = dyn_cast<DeclRefExpr>(E);
        Ref && Foreign && isa<ParmVarDecl>(Ref->getDecl()) &&
        Foreign->contains(cast<ParmVarDecl>(Ref->getDecl())))
      return false;
    // The object of `this` itself only where `this` is the own object; the
    // actor a member holds, wherever.
    if (bool bOfThis = false; provenOwnObject(E, &bOfThis))
      return !bOfThis || ThisIsOwn;
    const auto *Ref = dyn_cast<DeclRefExpr>(E);
    return Ref && isActorObjectParameter(Ref->getDecl()) && isUnchangedAt(Ref);
  };
  return pointeeRelation(Object, NamesOwnObject, Context);
}

bool isOwnActorObject(
    const Expr *Object, ASTContext *Context, bool ThisIsOwn,
    const llvm::SmallPtrSetImpl<const ParmVarDecl *> *Foreign) {
  return !Object ||
         isHeldByValue(relationToOwnActor(Object, Context, ThisIsOwn, Foreign));
}

bool reachesOwnActorObject(const Expr *E, ASTContext *Context) {
  const CObjectRelation Of = relationToOwnActor(E, Context);
  return (Of.Kind == EObjectRelation::SameObject ||
          Of.Kind == EObjectRelation::Subobject ||
          Of.Kind == EObjectRelation::Entry) &&
         !Of.bThroughPointer && !isCopyStorage(Of);
}

unsigned testedPhaseFlags(const Expr *E) {
  if (stackNearlyExhausted())
    return withStack([&] { return testedPhaseFlags(E); });
  if (!E)
    return 0;
  E = E->IgnoreParenImpCasts();
  if (const auto *Cleanups = dyn_cast<ExprWithCleanups>(E))
    return testedPhaseFlags(Cleanups->getSubExpr());
  if (const auto *Binary = dyn_cast<BinaryOperator>(E)) {
    if (Binary->getOpcode() == BO_LOr)
      return testedPhaseFlags(Binary->getLHS()) |
             testedPhaseFlags(Binary->getRHS());
    // Compared to be set, like `bFlag == true` or `bFlag != false`.
    if (Binary->getOpcode() == BO_EQ || Binary->getOpcode() == BO_NE) {
      const bool Set = Binary->getOpcode() == BO_EQ;
      for (const auto &[Flag, Literal] :
           {std::pair{Binary->getLHS(), Binary->getRHS()},
            std::pair{Binary->getRHS(), Binary->getLHS()}}) {
        if (const auto *Bool =
                dyn_cast<CXXBoolLiteralExpr>(Literal->IgnoreParenImpCasts());
            Bool && Bool->getValue() == Set)
          return testedPhaseFlags(Flag);
      }
    }
    return 0;
  }
  // The flag of the own actor: a flag of another actor, like
  // `pOther->f_IsDestroyed()`, doesn't tell about this one.
  const Decl *Flag = nullptr;
  if (const auto *Member = dyn_cast<MemberExpr>(E)) {
    if (!isOwnActorObject(Member->getBase()))
      return 0;
    Flag = Member->getMemberDecl();
  } else if (const auto *Ref = dyn_cast<DeclRefExpr>(E)) {
    // A local reference to a flag, `bool const &bDestroyed = mp_bDestroyed`,
    // reads it where it is used, unless a lambda captured a copy of it.
    // One bound to itself, `bool const &bFlag = bFlag`, tells nothing, and
    // one bound to a temporary, `auto const &bDestroyed = f_IsDestroyed()`,
    // holds the value it had. Each is told once while the outermost test is,
    // also one that others are made from many times, `bool const &b1 = b0 ||
    // b0;`.
    static thread_local int s_Aliases = 0;
    static thread_local llvm::DenseMap<const VarDecl *, unsigned>
        *s_pAliasPhases = nullptr;
    if (const auto *Alias = dyn_cast<VarDecl>(Ref->getDecl());
        Alias && Alias->getType()->isReferenceType() &&
        Alias->hasLocalStorage() && !isa<ParmVarDecl>(Alias) &&
        !Alias->isInitCapture() && Alias->getInit() &&
        !isCapturedByCopyAt(Ref)) {
      const Expr *Init = Alias->getInit();
      if (const auto *Cleanups = dyn_cast<ExprWithCleanups>(Init))
        Init = Cleanups->getSubExpr();
      if (isa<MaterializeTemporaryExpr>(Init->IgnoreParens()))
        return 0;
      std::optional<llvm::DenseMap<const VarDecl *, unsigned>> Owned;
      if (!s_pAliasPhases)
        s_pAliasPhases = &Owned.emplace();
      const llvm::scope_exit Done([&] {
        if (Owned)
          s_pAliasPhases = nullptr;
      });
      if (auto It = s_pAliasPhases->find(Alias); It != s_pAliasPhases->end())
        return It->second;
      if (s_Aliases > 32)
        return 0;
      (*s_pAliasPhases)[Alias] = 0;
      ++s_Aliases;
      const unsigned Phases = testedPhaseFlags(Alias->getInit());
      --s_Aliases;
      (*s_pAliasPhases)[Alias] = Phases;
      return Phases;
    }
    Flag = Ref->getDecl();
  } else if (const auto *Call = dyn_cast<CallExpr>(E)) {
    // Read through a member function of the flag, like `m_bStopping.load()`
    // of an atomic flag, or `m_bStopping.f_Load()` of a Malterlib one.
    if (const CMemberCall Member = memberCallOf(Call);
        Member && Member->getMethodDecl() &&
        Member->getMethodDecl()->getIdentifier() &&
        (identifierTextOf(Member->getMethodDecl()) == "load" ||
         identifierTextOf(Member->getMethodDecl()) == "f_Load") &&
        Member->getNumArgs() <= 1)
      if (const unsigned Phases =
              testedPhaseFlags(Member->getImplicitObjectArgument()))
        return Phases;
    if (const CMemberCall Member = memberCallOf(Call);
        Member && !isOwnActorObject(Member->getImplicitObjectArgument()))
      return 0;
    // A static or free getter tells about the actor it is given, like
    // `fs_IsStopping(pOther)` or `fs_IsStopping(Other)` of a handle, so that
    // has to be the own one.
    if (!isMemberCall(Call) && Call->getDirectCallee() &&
        givenAnotherActor(Call, Call->getDirectCallee()->getASTContext()))
      return 0;
    Flag = Call->getDirectCallee();
  }
  if (!Flag)
    return 0;
  return annotatedPhases(Flag, AnnotationActorPhaseFlag).value_or(0) &
         ~ActorPhase_Owner;
}

/// The context of the locals followed while the outermost result is told,
/// which tells the value of a constant condition, `false ? Error : ...`.
static thread_local const ASTContext *s_pErrorResultContext = nullptr;

/// Whether what the local \p Local is made with is an error, each local once
/// while the outermost result is told, also one that others are made from
/// many times, `auto e1 = b ? e0 : e0;`, and one made from itself tells
/// nothing more.
static bool localIsErrorResult(const VarDecl *Local) {
  static thread_local llvm::DenseMap<const VarDecl *, std::optional<bool>>
      *s_pLocals = nullptr;
  std::optional<llvm::DenseMap<const VarDecl *, std::optional<bool>>> Owned;
  if (!s_pLocals)
    s_pLocals = &Owned.emplace();
  const ASTContext *SavedContext = s_pErrorResultContext;
  s_pErrorResultContext = &Local->getASTContext();
  const llvm::scope_exit Release([&] {
    s_pErrorResultContext = SavedContext;
    if (Owned)
      s_pLocals = nullptr;
  });
  if (auto [It, Inserted] = s_pLocals->try_emplace(Local, std::nullopt);
      !Inserted)
    return It->second.value_or(false);
  const bool Result = isErrorResult(Local->getInit());
  (*s_pLocals)[Local] = Result;
  return Result;
}

/// Whether \p E is an empty result, like `{}`, `nullptr` or a default
/// constructed exception pointer, which isn't an error.
bool isErrorResult(const Expr *E) {
  if (stackNearlyExhausted())
    return withStack([&] { return isErrorResult(E); });
  for (int Depth = 0; E && Depth < 16; ++Depth) {
    E = E->IgnoreParens();
    if (const auto *Cleanups = dyn_cast<ExprWithCleanups>(E)) {
      E = Cleanups->getSubExpr();
      continue;
    }
    if (const auto *Materialize = dyn_cast<MaterializeTemporaryExpr>(E)) {
      E = Materialize->getSubExpr();
      continue;
    }
    if (const auto *Bind = dyn_cast<CXXBindTemporaryExpr>(E)) {
      E = Bind->getSubExpr();
      continue;
    }
    if (const auto *Cast = dyn_cast<CastExpr>(E)) {
      E = Cast->getSubExpr();
      continue;
    }
    if (const auto *List = dyn_cast<InitListExpr>(E)) {
      if (List->getNumInits() != 1)
        return false;
      E = List->getInit(0);
      continue;
    }
    // Either value of a conditional may be the result, or the one a constant
    // condition selects.
    if (const auto *Conditional = dyn_cast<AbstractConditionalOperator>(E)) {
      bool Value = false;
      if (s_pErrorResultContext &&
          !Conditional->getCond()->isValueDependent() &&
          foldsCondition(Conditional->getCond(), Value,
                         *s_pErrorResultContext)) {
        E = Value ? Conditional->getTrueExpr() : Conditional->getFalseExpr();
        continue;
      }
      return llvm::all_of(keptArms(Conditional),
                          [&](const Expr *Arm) { return isErrorResult(Arm); });
    }
    // A local, what it was made with when it doesn't change, `auto Error =
    // fg_MakeError(...); return Error;`, and a result that is set, which
    // ends the coroutine too, `TCAsyncResult<int> Result;
    // Result.f_SetResult(0); return Result;`.
    if (const auto *Ref = dyn_cast<DeclRefExpr>(E)) {
      const auto *Local = dyn_cast<VarDecl>(Ref->getDecl());
      if (!Local || !Local->hasLocalStorage() || isa<ParmVarDecl>(Local))
        return false;
      if (recordName(Local->getType()) == "TCAsyncResult") {
        const auto *Function = dyn_cast_or_null<FunctionDecl>(
            Local->getParentFunctionOrMethod());
        // A call that sets it, not one that copies another result,
        // `f_SetResult(Other)`, which can be unset too.
        auto SetsIt = [&](const Stmt *S) {
          const CMemberCall Call = memberCallOf(S);
          if (!Call || !Call->getMethodDecl() ||
              !Call->getMethodDecl()->getIdentifier() ||
              !identifierTextOf(Call->getMethodDecl()).starts_with("f_Set") ||
              llvm::any_of(Call->arguments(), [](const Expr *Argument) {
                return recordName(Argument->getType()) == "TCAsyncResult";
              }))
            return false;
          const auto *Object = dyn_cast<DeclRefExpr>(
              Call->getImplicitObjectArgument()->IgnoreParenImpCasts());
          return Object && Object->getDecl() == Local;
        };
        // The calls that set it, and the uses that change it otherwise, like
        // `Result.f_Clear()`, which makes it continue the coroutine: not
        // setting it, what is const and returning it, nor in a branch of an
        // `if constexpr` that is discarded. Found once for each result,
        // however many times it is returned.
        struct CResultUses {
          llvm::SmallVector<const CallExpr *, 4> Sets;
          llvm::SmallVector<const DeclRefExpr *, 4> Changes;
        };
        struct CLocals {
          llvm::DenseMap<const VarDecl *, CResultUses> Uses;
        };
        auto [UsesIt, Inserted] =
            astCache<CLocals>(Local->getASTContext()).Uses.try_emplace(Local);
        CResultUses &Uses = UsesIt->second;
        if (Inserted && Function) {
          TCRecursive<void(const Stmt *)> Find = [&](const Stmt *S) {
            if (!S)
              return;
            if (const auto *If = dyn_cast<IfStmt>(S);
                If && If->isConstexpr() && !If->getCond()->isValueDependent())
              if (const std::optional<const Stmt *> Case =
                      nondiscardedCaseOf(If)) {
                Find(If->getInit());
                Find(If->getCond());
                Find(*Case);
                return;
              }
            if (const auto *Call = dyn_cast<CallExpr>(S); Call && SetsIt(S))
              Uses.Sets.push_back(Call);
            if (const auto *Use = dyn_cast<DeclRefExpr>(S);
                Use && Use->getDecl() == Local) {
              const auto Parents =
                  instantiatedParents(*Use, Local->getASTContext());
              // A member function called on it, implicit or explicit object
              // alike (receiverCallOf).
              const CMemberCall Called =
                  Parents.empty()
                      ? CMemberCall()
                      : receiverCallOf(Parents[0], Use,
                                       Local->getASTContext());
              const CXXMethodDecl *Method =
                  Called ? Called->getMethodDecl() : nullptr;
              const bool Returned =
                  !Parents.empty() &&
                  (Parents[0].get<ReturnStmt>() ||
                   (Parents[0].get<ImplicitCastExpr>() &&
                    !instantiatedParents(Parents[0], Local->getASTContext())
                         .empty() &&
                    instantiatedParents(Parents[0], Local->getASTContext())[0]
                        .get<ReturnStmt>()));
              // Not setting it from another result, which can be unset,
              // `Result.f_SetResult(Empty)`.
              const bool SetsFromResult = Called && !SetsIt(Called);
              if (!Returned &&
                  !(Method && (hasConstObject(Method) ||
                               (Method->getIdentifier() &&
                                identifierTextOf(Method).starts_with("f_Set") &&
                                !SetsFromResult))))
                Uses.Changes.push_back(Use);
            }
            for (const Stmt *Child : keptChildren(S))
              Find(Child);
          };
          Find(Function->getBody());
        }
        // Where the last set that runs on every path before it ends: what
        // changes it before doesn't matter.
        const SourceManager &SM = Local->getASTContext().getSourceManager();
        bool Set = false;
        SourceLocation SetEnd;
        auto SetAt = [&](SourceLocation End) {
          Set = true;
          if (SetEnd.isInvalid() || SM.isBeforeInTranslationUnit(SetEnd, End))
            SetEnd = End;
        };
        for (const CallExpr *Setter : Uses.Sets)
          if (runsOnEveryPathBefore(Setter, Ref, Local->getASTContext()))
            SetAt(Setter->getEndLoc());
        // Also set in each branch of an `if` before, `if (bOther)
        // Result.f_SetResult(1); else Result.f_SetResult(2);`.
        // Not one that a jump to a label after it can skip, `if (bSkip) goto
        // Done; Result.f_SetException(...); Done:`.
        TCRecursive<bool(const Stmt *)> SetsOnEveryPath =
            [&](const Stmt *S) -> bool {
          if (!S)
            return false;
          if (const auto *E = dyn_cast<Expr>(S); E && SetsIt(E->IgnoreImplicit()))
            return true;
          if (const auto *Block = dyn_cast<CompoundStmt>(S)) {
            bool Sets = false;
            for (const Stmt *Statement : Block->body()) {
              if (hasJumpTarget(Statement))
                Sets = false;
              Sets = Sets || SetsOnEveryPath(Statement);
            }
            return Sets;
          }
          if (const auto *If = dyn_cast<IfStmt>(S))
            return llvm::all_of(keptBranches(If), [&](const Stmt *Branch) {
              return Branch && SetsOnEveryPath(Branch);
            });
          return false;
        };
        // Whether a loop around the return can run what follows it before
        // it runs again.
        bool InLoop = false;
        for (DynTypedNode Node = DynTypedNode::create(*Ref);;) {
          const auto Parents =
              instantiatedParents(Node, Local->getASTContext());
          if (Parents.empty() || endsOwnCode(Parents[0]))
            break;
          InLoop |= Parents[0].get<ForStmt>() || Parents[0].get<WhileStmt>() ||
                    Parents[0].get<DoStmt>() ||
                    Parents[0].get<CXXForRangeStmt>();
          if (const auto *Block = Parents[0].get<CompoundStmt>()) {
            std::optional<SourceLocation> BlockSet;
            for (const Stmt *Statement : Block->body()) {
              if (hasJumpTarget(Statement))
                BlockSet.reset();
              if (Statement == Node.get<Stmt>())
                break;
              if (SetsOnEveryPath(Statement))
                BlockSet = Statement->getEndLoc();
            }
            if (BlockSet)
              SetAt(*BlockSet);
          }
          Node = Parents[0];
        }
        // And nothing else changes it after, before the return, `if (...)
        // return Result; Result.f_Clear();` changes only what a later return
        // gives, unless a loop runs it again before this one.
        const bool Changed =
            Set && llvm::any_of(Uses.Changes, [&](const DeclRefExpr *Use) {
              return Use != Ref &&
                     SM.isBeforeInTranslationUnit(SetEnd, Use->getBeginLoc()) &&
                     (InLoop || SM.isBeforeInTranslationUnit(
                                    Use->getBeginLoc(), Ref->getBeginLoc()));
            });
        return Set && !Changed;
      }
      if (!Local->getInit() || isChangedVariable(Local))
        return false;
      return localIsErrorResult(Local);
    }
    if (const auto *Construct = dyn_cast<CXXConstructExpr>(E)) {
      // An error is made from what describes it, like `CException(Type,
      // File, Line, ...)`; one argument is a conversion of what it is made of.
      if (Construct->getNumArgs() >= 2)
        return true;
      if (Construct->getNumArgs() == 0)
        return false;
      E = Construct->getArg(0);
      continue;
    }
    // A conversion of what is returned, like of a `CException` to a
    // `CExceptionPointer`, is of what it converts.
    if (const CMemberCall Conversion = memberCallOf(E);
        Conversion && isa_and_nonnull<CXXConversionDecl>(
                          Conversion->getMethodDecl())) {
      E = Conversion->getImplicitObjectArgument();
      continue;
    }
    // A function that makes an error, like `fg_MakeError`, a message, or a
    // throw. Another function, a variable, a null pointer or an empty result
    // may be success.
    if (const auto *Call = dyn_cast<CallExpr>(E)) {
      const FunctionDecl *Callee = Call->getDirectCallee();
      // `std::make_exception_ptr(...)` always makes one, which the library
      // falls back to.
      if (Callee && Callee->getIdentifier() &&
          identifierTextOf(Callee) == "make_exception_ptr" &&
          Callee->isInStdNamespace())
        return true;
      // A virtual one can run an override that gives success, unless it
      // can't be overridden, or the object is of the type it is made as, a
      // temporary, `DMibErrorInstance(...).f_ExceptionPointer()`, or a local
      // that isn't a reference.
      if (const CMemberCall Member = memberCallOf(Call))
        if (const CXXMethodDecl *Method = Member->getMethodDecl();
            Method && Method->isVirtual() &&
            !Method->hasAttr<FinalAttr>() &&
            !Method->getParent()->hasAttr<FinalAttr>() &&
            !Member->hasQualifier()) {
          const Expr *Object = Member->getImplicitObjectArgument();
          const Expr *Bare = Object ? Object->IgnoreParenImpCasts() : nullptr;
          const auto *Ref = dyn_cast_or_null<DeclRefExpr>(Bare);
          const auto *Local = Ref ? dyn_cast<VarDecl>(Ref->getDecl()) : nullptr;
          const bool Known =
              Bare && !Bare->getType()->isPointerType() &&
              (isa<MaterializeTemporaryExpr, CXXTemporaryObjectExpr,
                   CXXConstructExpr, CXXBindTemporaryExpr>(
                   Object->IgnoreParens()) ||
               !Bare->isGLValue() ||
               (Local && !Local->getType()->isReferenceType()));
          if (!Known)
            return false;
        }
      // One that can be looked into makes an error when each of its returns
      // does, not `fg_GetError() { return {}; }`, also through helpers
      // however many, but one that calls itself in turn can't be told to.
      // Each once while the outermost is told, also one that several call.
      static thread_local llvm::SmallPtrSet<const FunctionDecl *, 8>
          s_InProgress;
      static thread_local llvm::DenseMap<const FunctionDecl *, bool>
          *s_pResults = nullptr;
      if (const FunctionDecl *Definition =
              Callee ? Callee->getDefinition() : nullptr;
          Definition && Definition->getBody()) {
        if (s_pResults)
          if (const auto Found = s_pResults->find(Definition);
              Found != s_pResults->end())
            return Found->second;
        if (!s_InProgress.insert(Definition).second)
          return false;
        std::optional<llvm::DenseMap<const FunctionDecl *, bool>> Owned;
        if (!s_pResults)
          s_pResults = &Owned.emplace();
        const llvm::scope_exit Release([&] {
          s_InProgress.erase(Definition);
          if (Owned)
            s_pResults = nullptr;
        });
        bool Returns = false;
        bool AllErrors = true;
        TCRecursive<void(const Stmt *)> Visit = [&](const Stmt *S) {
          if (!S || !AllErrors || isa<LambdaExpr>(S))
            return;
          if (const auto *Return = dyn_cast<ReturnStmt>(S)) {
            Returns = true;
            AllErrors = Return->getRetValue() &&
                        isErrorResult(Return->getRetValue());
          }
          // Not a return in a branch an `if constexpr` discards, or that a
          // constant condition never takes, `if (t_bAllowSuccess)`.
          for (const Stmt *Child :
               evaluatedChildren(S, Definition->getASTContext()))
            Visit(Child);
        };
        Visit(Definition->getBody());
        (*s_pResults)[Definition] = Returns && AllErrors;
        return Returns && AllErrors;
      }
      // Not one that gets the current one, like `fg_CurrentException()`,
      // which is empty outside of a handler, nor one that gets what may be
      // empty, like `f_GetException()` of a result, nor one that checks for
      // one, like `fg_CheckError()`, which gives none when it finds none.
      return Callee && Callee->getIdentifier() &&
             (identifierTextOf(Callee).contains("Error") ||
              identifierTextOf(Callee).contains("Exception")) &&
             llvm::none_of(
                 std::initializer_list<StringRef>{"Current", "Get", "Check",
                                                  "Verify", "Validate", "Test",
                                                  "Try", "Find", "If"},
                 [&](StringRef Word) {
                   return identifierTextOf(Callee).contains(Word);
                 });
    }
    // A status that isn't zero, like `return 1;`.
    if (const auto *Integer = dyn_cast<IntegerLiteral>(E))
      return !Integer->getValue().isZero();
    return isa<StringLiteral, CXXThrowExpr>(E);
  }
  return false;
}

static bool isEmptyResult(const Expr *E) { return !isErrorResult(E); }

/// Whether \p S leaves the callback with an error: a `return` of something,
/// or a `throw`.
static bool mayReturnSuccess(const Stmt *S, const ASTContext &Context);

static bool leavesWithError(const Stmt *S, const ASTContext &Context) {
  if (stackNearlyExhausted())
    return withStack([&] { return leavesWithError(S, Context); });
  if (!S || mayReturnSuccess(S, Context))
    return false;
  if (const auto *Compound = dyn_cast<CompoundStmt>(S))
    return !Compound->body_empty() &&
           leavesWithError(Compound->body_back(), Context);
  if (const auto *Return = dyn_cast<ReturnStmt>(S))
    return Return->getRetValue() && !isEmptyResult(Return->getRetValue());
  if (const auto *E = dyn_cast<Expr>(S))
    return isa<CXXThrowExpr>(E->IgnoreParenImpCasts());
  // The branch of an `if constexpr` that is kept, `if constexpr
  // (t_bCheckDestroy) return fg_MakeError(...)`, and else both branches.
  if (const auto *If = dyn_cast<IfStmt>(S)) {
    if (If->isConstexpr() && !If->getCond()->isValueDependent())
      if (const std::optional<const Stmt *> Case = nondiscardedCaseOf(If))
        return *Case && leavesWithError(*Case, Context);
    return llvm::all_of(keptBranches(If, &Context), [&](const Stmt *Branch) {
      return Branch && leavesWithError(Branch, Context);
    });
  }
  return false;
}

/// Whether \p S can return from the callback without an error, not in a
/// branch an `if constexpr` discards, or a constant condition never takes.
static bool mayReturnSuccess(const Stmt *S, const ASTContext &Context) {
  if (stackNearlyExhausted())
    return withStack([&] { return mayReturnSuccess(S, Context); });
  if (!S)
    return false;
  if (isa<LambdaExpr>(S))
    return false;
  if (const auto *Return = dyn_cast<ReturnStmt>(S))
    return !Return->getRetValue() || isEmptyResult(Return->getRetValue());
  for (const Stmt *Child : evaluatedChildren(S, Context))
    if (mayReturnSuccess(Child, Context))
      return true;
  return false;
}

unsigned guardedPhases(const LambdaExpr *Lambda) {
  const CompoundStmt *Body = Lambda->getCompoundStmtBody();
  if (!Body || Lambda->getCallOperator()->getReturnType()->isVoidType() ||
      hasJumps(Body))
    return 0;
  unsigned Phases = 0;
  const ASTContext &Context = Lambda->getCallOperator()->getASTContext();
  for (const Stmt *S : Body->body()) {
    // Also with an init statement, `if (int Unused = 0; f_IsDestroyed())`,
    // which runs before the test, and what phase it starts is not guarded,
    // below.
    if (const auto *If = dyn_cast<IfStmt>(S);
        If && !If->getConditionVariable() &&
        leavesWithError(If->getThen(), Context)) {
      Phases |= testedPhaseFlags(If->getCond());
      if (mayReturnSuccess(If->getElse(), Context))
        break;
      continue;
    }
    if (mayReturnSuccess(S, Context))
      break;
  }
  // Not a phase that the callback starts or runs itself, like `f_StopNow()`
  // after the test, which then returns success with the entries gone.
  return Phases ? Phases & ~startedPhases(Body, Context) : 0;
}

const FunctionDecl *calleeThroughPointer(const CallExpr *Call, bool Proven) {
  // By the one routine of what a local function pointer holds
  // (functionDesignatedBy, round 352), of a local only.
  const auto *Ref =
      dyn_cast<DeclRefExpr>(Call->getCallee()->IgnoreParenImpCasts());
  const auto *Local = Ref ? dyn_cast<VarDecl>(Ref->getDecl()) : nullptr;
  if (!Local || !Local->hasLocalStorage() || isa<ParmVarDecl>(Local))
    return nullptr;
  // To recognise, never weaker than before this work; as a proof, what the
  // routine tells only (round 353).
  return Proven ? functionProvenCalledBy(Call) : functionCalledBy(Call);
}

/// Whether \p E is `this`, also through unchanged local aliases of it, `auto
/// *pSelf = this` or `auto &Self = *this`, and `*` and `&`.
static bool isThisThroughAliases(const Expr *E) {
  for (int Depth = 0; E && Depth < 8; ++Depth) {
    E = E->IgnoreParenImpCasts();
    if (isa<CXXThisExpr>(E))
      return true;
    if (const auto *Unary = dyn_cast<UnaryOperator>(E);
        Unary &&
        (Unary->getOpcode() == UO_Deref || Unary->getOpcode() == UO_AddrOf)) {
      E = Unary->getSubExpr();
      continue;
    }
    const auto *Ref = dyn_cast<DeclRefExpr>(E);
    const auto *Local = Ref ? dyn_cast<VarDecl>(Ref->getDecl()) : nullptr;
    if (!Local || isa<ParmVarDecl>(Local) || !Local->hasLocalStorage() ||
        !Local->getInit() || isChangedVariable(Local) ||
        !(Local->getType()->isPointerType() ||
          Local->getType()->isReferenceType()))
      return false;
    E = Local->getInit();
  }
  return false;
}

unsigned startedPhases(const Stmt *S, const ASTContext &Context,
                       bool ThisForeign, bool bFollowsCallees) {
  unsigned Phases = 0;
  // The helpers followed, each with which of its parameters are given
  // another object, since a helper given another object first, `fs_Stop(
  // _pOther); fs_Stop(this);`, starts the phases of the own one when it is
  // given that.
  llvm::DenseSet<std::pair<const FunctionDecl *, uint64_t>> Helpers;
  llvm::DenseMap<const FunctionDecl *, unsigned> MaskCounts;
  // The parameters of the helpers followed that are given another object
  // than the own, `fs_Stop(_pOther)` of `fs_Stop(CApp *_pThis)`.
  llvm::SmallPtrSet<const ParmVarDecl *, 4> Foreign;
  // The expressions of the default arguments and default member initializers
  // looked at.
  llvm::SmallPtrSet<const Expr *, 8> VisitedDefaults;
  // Whether what is looked into is of an object made or destroyed where it
  // is, `COther Other;`, whose `this` is that object, not the own, until a
  // member function of the own one is called in it; \p ThisForeign at
  // first.
  auto Own = [&](const Expr *E) {
    const Expr *Bare = E ? E->IgnoreParenImpCasts() : nullptr;
    // Nor what is reached from it, `fp_GetImpl()->f_Destroy()`.
    if (ThisForeign && isa_and_nonnull<CXXThisExpr>(
                           Bare ? Bare->IgnoreParenImpCasts() : nullptr))
      return false;
    // Also through unchanged local aliases of it, `auto *pAlias = _pThis`.
    for (int Depth = 0; Bare && Depth < 8; ++Depth) {
      if (const auto *Deref = dyn_cast<UnaryOperator>(Bare);
          Deref && (Deref->getOpcode() == UO_Deref ||
                    Deref->getOpcode() == UO_AddrOf)) {
        Bare = Deref->getSubExpr()->IgnoreParenImpCasts();
        continue;
      }
      const auto *Ref = dyn_cast<DeclRefExpr>(Bare);
      const auto *Local = Ref ? dyn_cast<VarDecl>(Ref->getDecl()) : nullptr;
      if (!Local || isa<ParmVarDecl>(Local) || !Local->hasLocalStorage() ||
          !Local->getInit() || isChangedVariable(Local) ||
          !(Local->getType()->isPointerType() ||
            Local->getType()->isReferenceType()))
        break;
      Bare = Local->getInit()->IgnoreParenImpCasts();
    }
    if (const auto *Ref = dyn_cast_or_null<DeclRefExpr>(Bare);
        Ref && isa<ParmVarDecl>(Ref->getDecl()) &&
        Foreign.contains(cast<ParmVarDecl>(Ref->getDecl())))
      return false;
    return isOwnActorObject(E, nullptr, !ThisForeign, &Foreign);
  };
  TCRecursive<void(const Stmt *)> Started;
  // What destroying an object of \p Record runs: its destructor's body, and
  // the destructors of its members and bases, each class once.
  llvm::SmallPtrSet<const CXXRecordDecl *, 8> DestroyedRecords;
  TCRecursive<void(const CXXRecordDecl *)> Destroyed = [&](const CXXRecordDecl
                                                                 *Record) {
    if (!Record || !Record->hasDefinition())
      return;
    Record = Record->getDefinition();
    if (!DestroyedRecords.insert(Record).second)
      return;
    if (const CXXDestructorDecl *Destructor = Record->getDestructor())
      if (const FunctionDecl *Definition = Destructor->getDefinition();
          bFollowsCallees && Definition && Definition->getBody() &&
          Helpers.insert({Definition, 0}).second)
        Started(Definition->getBody());
    for (const FieldDecl *Field : Record->fields())
      if (!Field->getType()->isReferenceType())
        Destroyed(
            Field->getType()->getBaseElementTypeUnsafe()->getAsCXXRecordDecl());
    for (const CXXBaseSpecifier &Base : Record->bases())
      Destroyed(Base.getType()->getAsCXXRecordDecl());
    for (const CXXBaseSpecifier &Base : Record->vbases())
      Destroyed(Base.getType()->getAsCXXRecordDecl());
  };
  // The helpers to follow, each with what is of another object in it: one is
  // followed after what calls it rather than within it, so that a chain of
  // helpers that each call the next, as long as it is, doesn't take a stack
  // as deep.
  struct CPending {
    const FunctionDecl *Definition;
    llvm::SmallPtrSet<const ParmVarDecl *, 4> Foreign;
    bool ThisForeign;
  };
  llvm::SmallVector<CPending, 0> Pending;
  // Follows the helper \p Definition given \p Arguments, from \p Offset on
  // for its parameters: what it is given of another object is that object in
  // it. A constructor also runs its member initializers.
  // With \p ForeignThis, of another object than the own, `this` in it.
  auto Follow = [&](const FunctionDecl *Definition,
                    llvm::ArrayRef<const Expr *> Arguments, unsigned Offset,
                    bool ForeignThis) {
    if (!bFollowsCallees)
      return;
    llvm::SmallVector<const ParmVarDecl *, 4> Given;
    uint64_t Mask = 0;
    for (unsigned iArgument = Offset;
         iArgument < Arguments.size() &&
         iArgument - Offset < Definition->getNumParams();
         ++iArgument) {
      const ParmVarDecl *Parameter =
          Definition->getParamDecl(iArgument - Offset);
      const QualType Type = Parameter->getType();
      if ((Type->isPointerType() || Type->isReferenceType()) &&
          Type->getPointeeType()->getAsCXXRecordDecl() &&
          !Own(Arguments[iArgument])) {
        Given.push_back(Parameter);
        Mask |= uint64_t(1) << std::min(iArgument - Offset, 63u);
      }
    }
    // A helper is followed with at most a few sets of the parameters given
    // another object, and then with none, which can only start more, so that
    // helpers given others in many ways, like templates that call each other
    // with each, aren't followed once per way.
    if (!Helpers.contains({Definition, Mask}) &&
        ++MaskCounts[Definition] > 4) {
      Mask = 0;
      Given.clear();
    }
    if (!Helpers.insert({Definition, Mask}).second)
      return;
    // In it, the parameters given the own object are the own object, and
    // what is of another object where it is called stays so, like the
    // parameters of the function a lambda it is the call operator of is in.
    CPending Item{Definition, Foreign, ForeignThis};
    for (const ParmVarDecl *Parameter : Definition->parameters())
      Item.Foreign.erase(Parameter);
    Item.Foreign.insert_range(Given);
    Pending.push_back(std::move(Item));
  };
  Started = [&](const Stmt *S) {
    // Not what isn't evaluated, `noexcept(f_StopApp())`.
    if (!S || hasUnevaluatedOperands(S))
      return;
    if (const auto *Typeid = dyn_cast<CXXTypeidExpr>(S);
        Typeid && !Typeid->isPotentiallyEvaluated())
      return;
    // Setting the flag of a phase of the own object starts the phase,
    // `m_bStopping = true`, also of a member of it, `mp_State.m_bStopping`.
    const Expr *Assigned = nullptr;
    if (const auto *Assign = dyn_cast<BinaryOperator>(S);
        Assign && Assign->isAssignmentOp())
      Assigned = Assign->getLHS();
    else if (const auto *Operator = dyn_cast<CXXOperatorCallExpr>(S);
             Operator && Operator->isAssignmentOp() &&
             Operator->getNumArgs() >= 1)
      Assigned = Operator->getArg(0);
    if (const auto *Member =
            Assigned ? dyn_cast<MemberExpr>(Assigned->IgnoreParenImpCasts())
                     : nullptr)
      if (const std::optional<unsigned> Flagged = annotatedPhases(
              Member->getMemberDecl(), AnnotationActorPhaseFlag)) {
        const Expr *Object = Member->getBase()->IgnoreParenImpCasts();
        while (const auto *Outer = dyn_cast<MemberExpr>(Object)) {
          if (Outer->isArrow() &&
              !isa<CXXThisExpr>(Outer->getBase()->IgnoreParenImpCasts()))
            break;
          Object = Outer->getBase()->IgnoreParenImpCasts();
        }
        if (Own(Object))
          Phases |= *Flagged;
      }
    // Also a static flag named by itself, `ms_bStopping = true`.
    if (const auto *Ref =
            Assigned ? dyn_cast<DeclRefExpr>(Assigned->IgnoreParenImpCasts())
                     : nullptr;
        Ref && isa<VarDecl>(Ref->getDecl()) &&
        cast<VarDecl>(Ref->getDecl())->isStaticDataMember())
      if (const std::optional<unsigned> Flagged =
              annotatedPhases(Ref->getDecl(), AnnotationActorPhaseFlag))
        Phases |= *Flagged;
    // Making a lambda runs what initializes its captures, and its body can
    // run where it goes, unless it goes into a local that isn't used, `auto
    // fUnused = [this] { f_StopApp(); };`.
    if (const auto *Lambda = dyn_cast<LambdaExpr>(S)) {
      for (const Expr *Init : Lambda->capture_inits())
        Started(Init);
      DynTypedNode Node = DynTypedNode::create(*Lambda);
      const VarDecl *Into = nullptr;
      for (int Depth = 0; Depth < 8 && !Into; ++Depth) {
        const auto Parents =
            instantiatedParents(Node, const_cast<ASTContext &>(Context));
        if (Parents.empty())
          break;
        Into = Parents[0].get<VarDecl>();
        if (!Into && !(Parents[0].get<ImplicitCastExpr>() ||
                       Parents[0].get<MaterializeTemporaryExpr>() ||
                       Parents[0].get<CXXBindTemporaryExpr>() ||
                       Parents[0].get<ExprWithCleanups>() ||
                       Parents[0].get<ParenExpr>() ||
                       Parents[0].get<CXXConstructExpr>()))
          break;
        Node = Parents[0];
      }
      // Nor one of a scope exit whose guard is cleared before it can run,
      // `auto Rollback = g_OnScopeExit / [this] { ... }; Rollback.f_Clear();`.
      auto Cancelled = [&] {
        DynTypedNode Up = DynTypedNode::create(*Lambda);
        const VarDecl *Guard = nullptr;
        for (int Depth = 0; Depth < 16 && !Guard; ++Depth) {
          const auto Parents =
              instantiatedParents(Up, const_cast<ASTContext &>(Context));
          if (Parents.empty() ||
              !(Parents[0].get<Expr>() || Parents[0].get<VarDecl>()))
            return false;
          Guard = Parents[0].get<VarDecl>();
          Up = Parents[0];
        }
        if (!Guard || !Guard->hasLocalStorage() ||
            scopeExitLambda(Guard) != Lambda)
          return false;
        const auto Declarations =
            instantiatedParents(*Guard, const_cast<ASTContext &>(Context));
        const auto *Declaration =
            Declarations.empty() ? nullptr : Declarations[0].get<DeclStmt>();
        const auto Blocks =
            Declaration ? instantiatedParents(*Declaration,
                                              const_cast<ASTContext &>(Context))
                        : decltype(Declarations){};
        const auto *Block =
            Blocks.empty() ? nullptr : Blocks[0].get<CompoundStmt>();
        TCRecursive<bool(const Stmt *)> Leaves = [&](const Stmt *Inner) {
          if (!Inner || isa<LambdaExpr>(Inner))
            return false;
          if (isa<ReturnStmt, CoreturnStmt, BreakStmt, ContinueStmt, GotoStmt,
                  IndirectGotoStmt, CoroutineSuspendExpr>(Inner))
            return true;
          return llvm::any_of(keptChildren(Inner), Leaves);
        };
        return isClearedBeforeLeaving(Guard, Block, Leaves);
      };
      if ((!Into || !Into->hasLocalStorage() || Into->isReferenced()) &&
          !Cancelled())
        Started(Lambda->getBody());
      return;
    }
    if (const auto *Call = dyn_cast<CallExpr>(S)) {
      const FunctionDecl *Callee = Call->getDirectCallee();
      const CMemberCall Member = memberCallOf(Call);
      // Through a pointer to a function, `fStop(this)`: the one an unchanged
      // local or capture it is read from was made from, `auto fStop =
      // &fg_Stop`, or any, when it is given the object.
      if (!Callee && !Member && !isa<CXXOperatorCallExpr>(Call)) {
        // Started: what the older answer recognises, and where the routine
        // can't tell, any when it is given the object (round 353).
        Callee = calleeThroughPointer(Call);
        if (!calleeThroughPointer(Call, /*Proven=*/true) &&
            llvm::any_of(Call->arguments(),
                         [&](const Expr *Argument) { return Own(Argument); }))
          Phases = ~0u;
      }
      // Through a pointer to a member function of the object,
      // `(this->*fStop)()`: the one an unchanged local or capture it is read
      // from was made from, `auto fStop = &CApp::f_StopNow`, or any.
      if (const auto *Pointer =
              Member && !Callee
                  ? dyn_cast<BinaryOperator>(Member->getCallee()->IgnoreParens())
                  : nullptr;
          Pointer && Pointer->isPtrMemOp()) {
        const Expr *Object = Pointer->getLHS()->IgnoreParenImpCasts();
        if (const auto *Deref = dyn_cast<UnaryOperator>(Object);
            Deref && Deref->getOpcode() == UO_Deref)
          Object = Deref->getSubExpr();
        if (Own(Object)) {
          const auto *Ref =
              dyn_cast<DeclRefExpr>(Pointer->getRHS()->IgnoreParenImpCasts());
          const auto *Local = Ref ? dyn_cast<VarDecl>(Ref->getDecl()) : nullptr;
          const auto *Address =
              Local && Local->hasLocalStorage() && !isa<ParmVarDecl>(Local) &&
                      Local->getInit() && !isChangedVariable(Local)
                  ? dyn_cast<UnaryOperator>(
                        Local->getInit()->IgnoreParenImpCasts())
                  : nullptr;
          const auto *Named =
              Address && Address->getOpcode() == UO_AddrOf
                  ? dyn_cast<DeclRefExpr>(Address->getSubExpr())
                  : nullptr;
          Callee = Named ? dyn_cast<FunctionDecl>(Named->getDecl()) : nullptr;
          if (!Callee)
            Phases = ~0u;
        }
      }
      // Not a phase of another actor, `_pOther->f_StopApp()`, also of a
      // static or free one given it, `fs_StopOther(Other)` with a
      // `TCActor<CApp> Other`, unless it is given the own object too,
      // `fs_Stop(this, pOther)`, which it is followed with.
      // A member function of the object made or destroyed where it is,
      // `this` of `~CStop() { f_Cleanup(); }`, is followed with `this`
      // still of that object, for what it starts of the own one, not for
      // its own phases.
      bool ForeignReceiver = false;
      if (Callee && Member && Member->getImplicitObjectArgument() &&
          !Own(Member->getImplicitObjectArgument())) {
        if (ThisForeign &&
            isThisThroughAliases(Member->getImplicitObjectArgument()))
          ForeignReceiver = true;
        else
          Callee = nullptr;
      }
      if (Callee && !Member &&
          (!isa<CXXMethodDecl>(Callee) ||
           cast<CXXMethodDecl>(Callee)->isStatic()) &&
          givenAnotherActor(Call, const_cast<ASTContext &>(Context)) &&
          llvm::none_of(Call->arguments(),
                        [&](const Expr *Argument) { return Own(Argument); }))
        Callee = nullptr;
      // A virtual one can run any of its overrides.
      llvm::SmallVector<const FunctionDecl *, 4> Callees;
      if (Callee && Member && Member->getMethodDecl())
        for (const CXXMethodDecl *Method : dispatchedMethods(Member))
          Callees.push_back(Method);
      else if (Callee)
        Callees.push_back(Callee);
      for (const FunctionDecl *Candidate : Callees) {
        std::optional<unsigned> Runs =
            annotatedPhases(Candidate, AnnotationActorPhaseEntry);
        if (!Runs)
          Runs = annotatedPhases(Candidate, AnnotationActorPhase);
        if (ForeignReceiver) {
          if (const FunctionDecl *Definition = Candidate->getDefinition();
              !Runs && Definition && Definition->getBody())
            Follow(Definition,
                   llvm::ArrayRef<const Expr *>(Call->getArgs(),
                                                Call->getNumArgs()),
                   0, true);
          continue;
        }
        if (Runs)
          Phases |= *Runs;
        else if (const FunctionDecl *Definition = Candidate->getDefinition();
                 Definition && Definition->getBody()) {
          // Of a member function of the own object, `this` is it.
          Follow(
              Definition,
              llvm::ArrayRef<const Expr *>(Call->getArgs(), Call->getNumArgs()),
              argumentShift(Call, Definition), ThisForeign && !Member);
        }
      }
    }
    // What making an object runs, its constructor, `CStop Stop(this)` with
    // `CStop(CApp *_pThis) { _pThis->f_StopNow(); }`, also its member
    // initializers, and its destructor, which runs when it goes, also of an
    // aggregate, `CStop Stop{this}`, and the destructors of its members and
    // bases, which the destructor runs after its body.
    if (const auto *Construct = dyn_cast<CXXConstructExpr>(S)) {
      const CXXConstructorDecl *Constructor = Construct->getConstructor();
      const FunctionDecl *Definition =
          Constructor ? Constructor->getDefinition() : nullptr;
      // Of a whole object, not a base of the own, `CApp() : CBase()`.
      const bool Complete =
          Construct->getConstructionKind() == CXXConstructionKind::Complete;
      if (Definition)
        Follow(Definition,
               llvm::ArrayRef<const Expr *>(Construct->getArgs(),
                                            Construct->getNumArgs()),
               0, ThisForeign || Complete);
      const llvm::SaveAndRestore Restore(ThisForeign, ThisForeign || Complete);
      Destroyed(Construct->getType()->getAsCXXRecordDecl());
    } else if (const auto *List = dyn_cast<InitListExpr>(S);
               List && List->isSemanticForm()) {
      const llvm::SaveAndRestore Restore(ThisForeign, true);
      Destroyed(List->getType()->getAsCXXRecordDecl());
    }
    // A default initializer of a member, `int m_Unused = (f_StopNow(), 0)`,
    // which a constructor runs, and a default argument, each once: the uses
    // of one share it, also those in other default arguments, `int f1(int =
    // f0() + f0());`, and it can't name what differs between them, like the
    // object or the parameters of a helper.
    if (const auto *Default = dyn_cast<CXXDefaultInitExpr>(S);
        Default && VisitedDefaults.insert(Default->getExpr()).second)
      Started(Default->getExpr());
    if (const auto *Default = dyn_cast<CXXDefaultArgExpr>(S);
        Default && VisitedDefaults.insert(Default->getExpr()).second)
      Started(Default->getExpr());
    for (const Stmt *Child : evaluatedChildren(S, Context))
      Started(Child);
  };
  Started(S);
  while (!Pending.empty()) {
    CPending Item = Pending.pop_back_val();
    Foreign = std::move(Item.Foreign);
    ThisForeign = Item.ThisForeign;
    if (const auto *Constructor = dyn_cast<CXXConstructorDecl>(Item.Definition))
      for (const CXXCtorInitializer *Initializer : Constructor->inits())
        Started(Initializer->getInit());
    Started(Item.Definition->getBody());
  }
  return Phases;
}

unsigned destructionStartedPhases(const CXXRecordDecl *Record,
                                  const ASTContext &Context) {
  unsigned Phases = 0;
  llvm::SmallPtrSet<const CXXRecordDecl *, 8> Seen;
  TCRecursive<void(const CXXRecordDecl *)> Visit = [&](const CXXRecordDecl
                                                             *Class) {
    if (!Class || !Class->hasDefinition())
      return;
    Class = Class->getDefinition();
    if (!Seen.insert(Class).second)
      return;
    if (const CXXDestructorDecl *Destructor = Class->getDestructor())
      if (const FunctionDecl *Definition = Destructor->getDefinition();
          Definition && Definition->getBody())
        Phases |= startedPhases(Definition->getBody(), Context,
                                /*ThisForeign=*/true);
    for (const FieldDecl *Field : Class->fields())
      if (!Field->getType()->isReferenceType())
        Visit(
            Field->getType()->getBaseElementTypeUnsafe()->getAsCXXRecordDecl());
    for (const CXXBaseSpecifier &Base : Class->bases())
      Visit(Base.getType()->getAsCXXRecordDecl());
    for (const CXXBaseSpecifier &Base : Class->vbases())
      Visit(Base.getType()->getAsCXXRecordDecl());
  };
  Visit(Record);
  return Phases;
}

/// The phases the guard of the call \p Call guards, an annotated guard of the
/// own actor or `fg_OnResume` with a callback that tests the flags.
bool givenAnotherActor(const CallExpr *Call, ASTContext &Context) {
  // An object it is given by pointer or reference, which it can read.
  auto Designated = [](const Expr *Argument) -> const CXXRecordDecl * {
    QualType Type = Argument->getType();
    if (Type->isPointerType())
      Type = Type->getPointeeType();
    else if (!Argument->isGLValue())
      return nullptr;
    return Type->getAsCXXRecordDecl();
  };
  if (llvm::any_of(Call->arguments(), [&](const Expr *Argument) {
        QualType Type = Argument->getType().getNonReferenceType();
        if (Type->isPointerType())
          Type = Type->getPointeeType();
        const StringRef Name = recordName(Type);
        if (Name == "TCActor" || Name == "TCWeakActor")
          return !isOwnActor(Argument, Context);
        const CXXRecordDecl *Record = Type->getAsCXXRecordDecl();
        return Record && isActorClass(Record) &&
               !isOwnActorObject(Argument);
      }))
    return true;
  // Also only objects that aren't of the own actor, like a copy of its
  // state, `fg_IsStopping(&State)` of `auto State = mp_State`: only the live
  // object of the own actor tells its phases.
  bool Own = false;
  bool Other = false;
  for (const Expr *Argument : Call->arguments()) {
    if (!Designated(Argument))
      continue;
    if (isOwnActorObject(Argument))
      Own = true;
    else
      Other = true;
  }
  return Other && !Own;
}

/// Whether \p Object, what a guard is called on or given as the own actor
/// itself, not a member of it like a context, `b ? &m_Context : nullptr`,
/// can be null (bCanBeNull of its relation to the own actor): a conditional
/// with null, `bKeep ? this : nullptr`, or a `dynamic_cast` to a pointer, also
/// through what keeps what it is made of, like casts, aliases and helpers that
/// give back what they are given, `fg_Identity(pMaybe)`.
static bool ownObjectCanBeNull(const Expr *Object) {
  const CObjectRelation Of = relationToOwnActor(Object, nullptr);
  return Of.Kind == EObjectRelation::SameObject && !Of.bThroughPointer &&
         !isCopyStorage(Of) && Of.bCanBeNull;
}

static unsigned guardedPhasesOfCall(const Expr *Operand) {
  if (const auto *Call = dyn_cast<CallExpr>(Operand)) {
    if (const FunctionDecl *Callee = Call->getDirectCallee()) {
      if (std::optional<unsigned> Phases =
              annotatedPhases(Callee, AnnotationActorPhaseGuard)) {
        // A guard of another actor doesn't guard this one, also one given
        // the actor, like a static `fs_Guard(pOther)` or `fs_Guard(Other)`
        // of a handle.
        if (const CMemberCall Member = memberCallOf(Call);
            Member && !isOwnActorObject(Member->getImplicitObjectArgument()))
          return 0;
        if (givenAnotherActor(Call, Callee->getASTContext()))
          return 0;
        // Nor one whose own object can be null, `fs_Guard(b ? this :
        // nullptr)`, which guards nothing then: what it is called on, or
        // what it is given of the actor, a pointer to a class
        // (givenAnotherActor), not another argument, like a message,
        // `f_Guard(nullptr)` of `f_Guard(char const *_pMessage)`.
        if (const CMemberCall Member = memberCallOf(Call);
            Member && ownObjectCanBeNull(Member->getImplicitObjectArgument()))
          return 0;
        if (llvm::any_of(Call->arguments(), [&](const Expr *Argument) {
              return Argument->getType()->isPointerType() &&
                     Argument->getType()->getPointeeCXXRecordDecl() &&
                     ownObjectCanBeNull(Argument);
            }))
          return 0;
        return *Phases & ~ActorPhase_Owner;
      }
    }
  }
  if (const CallExpr *Call = asCallTo(Operand, {"fg_OnResume"})) {
    unsigned Phases = 0;
    for (const Expr *Argument : Call->arguments()) {
      if (const LambdaExpr *Lambda = asLambda(Argument))
        Phases |= guardedPhases(Lambda);
    }
    return Phases;
  }
  return 0;
}

unsigned guardedPhasesOfHolder(const Expr *Init, const ASTContext *Context) {
  if (!Init)
    return 0;
  // What every value guards, of a conditional, `bChoose ? co_await A :
  // co_await B`.
  std::optional<unsigned> Phases;
  // Also through an awaiter made before, `co_await fg_Move(Awaiter)`, and
  // either value awaited, `co_await (bChoose ? A : B)`.
  for (const CoroutineSuspendExpr *Await : holderAwaits(Init, Context)) {
    if (!Await) {
      Phases = 0;
      continue;
    }
    for (const Expr *Value : awaitedValues(Await->getOperand())) {
      const unsigned Guarded = Value ? guardedPhasesOfCall(Value) : 0;
      Phases = Phases ? *Phases & Guarded : Guarded;
    }
  }
  return Phases.value_or(0);
}

const CallExpr *ownPhaseGuardCall(const Expr *Init, const ASTContext *Context) {
  if (!Init)
    return nullptr;
  for (const CoroutineSuspendExpr *Await : holderAwaits(Init, Context))
    for (const Expr *Value : Await ? awaitedValues(Await->getOperand())
                                   : llvm::SmallVector<const Expr *, 2>()) {
      const auto *Call = dyn_cast_or_null<CallExpr>(Value);
      const FunctionDecl *Callee = Call ? Call->getDirectCallee() : nullptr;
      if (!Callee || !annotatedPhases(Callee, AnnotationActorPhaseGuard))
        continue;
      // A member function of the own actor, or one given it, reads it.
      if (const CMemberCall Member = memberCallOf(Call)) {
        if (isOwnActorObject(Member->getImplicitObjectArgument()))
          return Call;
        continue;
      }
      if (llvm::any_of(Call->arguments(), [](const Expr *Argument) {
            return isOwnActorObject(Argument);
          }))
        return Call;
    }
  return nullptr;
}

void splitOptionList(StringRef List, llvm::SmallVectorImpl<StringRef> &Out) {
  llvm::SmallVector<StringRef, 16> Parts;
  List.split(Parts, ';', -1, false);
  for (StringRef Part : Parts) {
    if (!Part.trim().empty())
      Out.push_back(Part.trim());
  }
}

bool matchesNamePattern(StringRef Name, llvm::ArrayRef<StringRef> Patterns) {
  for (StringRef Pattern : Patterns) {
    if (Pattern.consume_back("*") ? Name.starts_with(Pattern) : Name == Pattern)
      return true;
  }
  return false;
}

/// The local variables that \p Key designates, through moves, copies like
/// `auto Copy = Key`, and the captures of lambdas that copy it: the last is
/// the one it was made as.
static llvm::SmallVector<const VarDecl *, 4> keyChain(const Expr *Key) {
  llvm::SmallVector<const VarDecl *, 4> Chain;
  if (!Key)
    return Chain;
  const Expr *Inner = skipWrappers(Key)->IgnoreParenImpCasts();
  if (const auto *Call = dyn_cast<CallExpr>(Inner);
      Call && Call->getNumArgs() == 1 && isMoveFunction(calleeName(Call)))
    Inner = skipWrappers(Call->getArg(0))->IgnoreParenImpCasts();
  const auto *Ref = dyn_cast<DeclRefExpr>(Inner);
  const auto *Variable = Ref ? dyn_cast<VarDecl>(Ref->getDecl()) : nullptr;
  for (int Depth = 0; Variable && Depth < 8; ++Depth) {
    Chain.push_back(Variable);
    if (!Variable->getInit() || isa<ParmVarDecl>(Variable) ||
        Variable->getType()->isReferenceType())
      break;
    const auto *Source = dyn_cast<DeclRefExpr>(
        skipWrappers(Variable->getInit())->IgnoreParenImpCasts());
    if (!Source)
      break;
    Variable = dyn_cast<VarDecl>(Source->getDecl());
  }
  return Chain;
}

const VarDecl *keyVariable(const Expr *Key) {
  const auto Chain = keyChain(Key);
  return Chain.empty() ? nullptr : Chain.back();
}

/// The object whose collection \p E designates: the base of the member, also
/// through local references and pointers to it.
static const Expr *collectionObject(const Expr *E, int Depth = 0) {
  if (stackNearlyExhausted())
    return withStack([&] { return collectionObject(E, Depth); });
  if (!E || Depth > 4)
    return nullptr;
  E = E->IgnoreParenImpCasts();
  if (const auto *Unary = dyn_cast<UnaryOperator>(E);
      Unary && (Unary->getOpcode() == UO_Deref ||
                Unary->getOpcode() == UO_AddrOf))
    return collectionObject(Unary->getSubExpr(), Depth + 1);
  if (const auto *Ref = dyn_cast<DeclRefExpr>(E)) {
    const auto *Alias = dyn_cast<VarDecl>(Ref->getDecl());
    return Alias && Alias->getInit() && !isa<ParmVarDecl>(Alias)
               ? collectionObject(skipWrappers(Alias->getInit()), Depth + 1)
               : nullptr;
  }
  if (const auto *Member = dyn_cast<MemberExpr>(E))
    return Member->getBase()->IgnoreParenImpCasts();
  return nullptr;
}

/// Whether \p E is the root of the own object: `this`, what is proven to be
/// it (provenOwnObject), like `pThis` of `auto pThis = m_pThis`, a parameter
/// given it, or an unchanged local copy of one, like `auto *pSelf = _pActor`.
static bool isOwnRoot(const Expr *E, int Depth = 0) {
  if (stackNearlyExhausted())
    return withStack([&] { return isOwnRoot(E, Depth); });
  if (!E || Depth > 4)
    return false;
  E = E->IgnoreParenImpCasts();
  // Also cast to a base, `static_cast<CBase *>(this)`, the same object.
  while (const auto *Cast = dyn_cast<ExplicitCastExpr>(E)) {
    if (Cast->getCastKind() != CK_DerivedToBase &&
        Cast->getCastKind() != CK_UncheckedDerivedToBase &&
        Cast->getCastKind() != CK_NoOp)
      break;
    E = Cast->getSubExpr()->IgnoreParenImpCasts();
  }
  if (isa<CXXThisExpr>(E) || provenOwnObject(E))
    return true;
  const auto *Ref = dyn_cast<DeclRefExpr>(E);
  if (!Ref)
    return false;
  // A parameter given it, `_pActor` of a static or free function, not
  // changed.
  if (isActorObjectParameter(Ref->getDecl()))
    return isUnchangedAt(Ref);
  const auto *Local = dyn_cast<VarDecl>(Ref->getDecl());
  return Local && Local->hasLocalStorage() && !isa<ParmVarDecl>(Local) &&
         Local->getInit() && Local->getType()->isPointerType() &&
         !isChangedVariable(Local) && isUnchangedAt(Ref) &&
         isOwnRoot(Local->getInit(), Depth + 1);
}

/// Like isSameCollectionObject, \p Depth steps into \p Left and \p Right,
/// which a reference bound to what is reached through itself, `CApp &App =
/// App.m_Self`, would make endless.
static bool isSameCollectionObjectImpl(const Expr *Left, const Expr *Right,
                                       int Depth) {
  if (stackNearlyExhausted())
    return withStack([&] { return isSameCollectionObjectImpl(Left, Right, Depth); });
  if (!Left || !Right || Depth > 64)
    return false;
  // What a local reference is bound to, `auto &State = mp_State`.
  auto Resolve = [](const Expr *E) {
    E = E->IgnoreParenImpCasts();
    for (int Depth = 0; Depth < 4; ++Depth) {
      const auto *Ref = dyn_cast<DeclRefExpr>(E);
      const auto *Alias = Ref ? dyn_cast<VarDecl>(Ref->getDecl()) : nullptr;
      if (!Alias || !Alias->hasLocalStorage() || isa<ParmVarDecl>(Alias) ||
          !Alias->getType()->isReferenceType() || !Alias->getInit())
        break;
      E = Alias->getInit()->IgnoreParenImpCasts();
    }
    // The object itself, `*this`, also through a reference to it, `auto &App
    // = *this`, is `this`.
    if (const auto *Deref = dyn_cast<UnaryOperator>(E);
        Deref && Deref->getOpcode() == UO_Deref &&
        isa<CXXThisExpr>(Deref->getSubExpr()->IgnoreParenImpCasts()))
      E = Deref->getSubExpr()->IgnoreParenImpCasts();
    return E;
  };
  Left = Resolve(Left);
  Right = Resolve(Right);
  if (isOwnRoot(Left) && isOwnRoot(Right))
    return true;
  // The same member of the same object, like `Left.mp_Items`.
  if (const auto *LeftMember = dyn_cast<MemberExpr>(Left)) {
    const auto *RightMember = dyn_cast<MemberExpr>(Right);
    return RightMember &&
           LeftMember->getMemberDecl()->getCanonicalDecl() ==
               RightMember->getMemberDecl()->getCanonicalDecl() &&
           isSameCollectionObjectImpl(LeftMember->getBase(),
                                      RightMember->getBase(), Depth + 1);
  }
  // The same element of the same array, `mp_States[0]`, at a constant index.
  if (const auto *LeftElement = dyn_cast<ArraySubscriptExpr>(Left)) {
    const auto *RightElement = dyn_cast<ArraySubscriptExpr>(Right);
    if (!RightElement)
      return false;
    const auto *LeftIndex = dyn_cast<IntegerLiteral>(
        LeftElement->getIdx()->IgnoreParenImpCasts());
    const auto *RightIndex = dyn_cast<IntegerLiteral>(
        RightElement->getIdx()->IgnoreParenImpCasts());
    return LeftIndex && RightIndex &&
           llvm::APSInt::isSameValue(integerLiteralValueOf(LeftIndex),
                                     integerLiteralValueOf(RightIndex)) &&
           isSameCollectionObjectImpl(LeftElement->getBase(),
                                      RightElement->getBase(), Depth + 1);
  }
  if (const auto *LeftUnary = dyn_cast<UnaryOperator>(Left)) {
    const auto *RightUnary = dyn_cast<UnaryOperator>(Right);
    return RightUnary && LeftUnary->getOpcode() == RightUnary->getOpcode() &&
           isSameCollectionObjectImpl(LeftUnary->getSubExpr(),
                                      RightUnary->getSubExpr(), Depth + 1);
  }
  // What the same owning pointer points to, `mp_pState->mp_Items`.
  if (const auto *LeftCall = dyn_cast<CXXOperatorCallExpr>(Left);
      LeftCall && (LeftCall->getOperator() == OO_Arrow ||
                   LeftCall->getOperator() == OO_Star) &&
      LeftCall->getNumArgs() == 1) {
    const auto *RightCall = dyn_cast<CXXOperatorCallExpr>(Right);
    return RightCall && RightCall->getOperator() == LeftCall->getOperator() &&
           RightCall->getNumArgs() == 1 &&
           isSameCollectionObjectImpl(LeftCall->getArg(0), RightCall->getArg(0),
                                      Depth + 1);
  }
  // The same variable, which keeps pointing to the same object.
  const auto *LeftRef = dyn_cast<DeclRefExpr>(Left);
  const auto *RightRef = dyn_cast<DeclRefExpr>(Right);
  if (!LeftRef || !RightRef || LeftRef->getDecl() != RightRef->getDecl())
    return false;
  const auto *Variable = dyn_cast<VarDecl>(LeftRef->getDecl());
  return !Variable || Variable->getType()->isReferenceType() ||
         !Variable->getType()->isPointerType() || !isChangedVariable(Variable);
}

bool isSameCollectionObject(const Expr *Left, const Expr *Right) {
  return isSameCollectionObjectImpl(Left, Right, 0);
}

/// Whether \p E designates \p Field, the collection itself.
static bool isFieldMember(const Expr *E, const FieldDecl *Field,
                          int Depth = 0) {
  if (stackNearlyExhausted())
    return withStack([&] { return isFieldMember(E, Field, Depth); });
  if (!E || Depth > 4)
    return false;
  E = E->IgnoreParenImpCasts();
  if (const auto *Unary = dyn_cast<UnaryOperator>(E);
      Unary && Unary->getOpcode() == UO_Deref)
    return isFieldMember(Unary->getSubExpr(), Field, Depth + 1);
  // A local reference or pointer to the collection, like `auto &Items =
  // mp_Items`.
  if (const auto *Ref = dyn_cast<DeclRefExpr>(E)) {
    const auto *Alias = dyn_cast<VarDecl>(Ref->getDecl());
    if (!Alias || !Alias->hasLocalStorage() || !Alias->getInit() ||
        isa<ParmVarDecl>(Alias))
      return false;
    if (Alias->getType()->isReferenceType())
      return isFieldMember(Alias->getInit(), Field, Depth + 1);
    if (Alias->getType()->isPointerType() && !isChangedVariable(Alias)) {
      const auto *Address = dyn_cast<UnaryOperator>(
          skipWrappers(Alias->getInit())->IgnoreParenImpCasts());
      return Address && Address->getOpcode() == UO_AddrOf &&
             isFieldMember(Address->getSubExpr(), Field, Depth + 1);
    }
    return false;
  }
  const auto *Member = dyn_cast<MemberExpr>(E);
  return Member && Member->getMemberDecl()->getCanonicalDecl() ==
                       Field->getCanonicalDecl();
}

namespace {
/// Finds where a function adds an entry to a field by a key variable.
class InsertionFinder : public OncePerTypeVisitor<InsertionFinder> {
public:
  InsertionFinder(const VarDecl *Key, const FieldDecl *Field,
                  const Expr *Object)
      : Key(Key), Field(Field), Object(Object) {}

  bool shouldVisitLambdaBody() const { return true; }

  // An insertion by the key (insertedKeyOf: the one definition the rows'
  // list facts read), into the same collection of the same object.
  bool VisitCallExpr(CallExpr *Call) {
    const CMemberCall Member = memberCallOf(Call, true);
    const Expr *Inserted = Member ? insertedKeyOf(Member, false) : nullptr;
    if (Inserted && isFieldMember(Member->getImplicitObjectArgument(), Field) &&
        isSameCollectionObject(
            collectionObject(Member->getImplicitObjectArgument()), Object) &&
        keyVariable(Inserted) == Key)
      Found = true;
    return !Found;
  }

  bool Found = false;

private:
  const VarDecl *Key;
  const FieldDecl *Field;
  const Expr *Object;
};
} // namespace

/// Whether \p Key may be changed after it is initialized in \p Body: assigned,
/// incremented, or passed on by a non-const reference, other than to a lookup
/// or removal of \p Field, like `mp_Items.f_Remove(Key)` with a forwarding
/// reference, also through `fg_Move`.
static bool isKeyChanged(const VarDecl *Key, const FieldDecl *Field,
                         const Stmt *Body, ASTContext &Context) {
  bool Changed = false;
  TCRecursive<void(const Stmt *)> Visit = [&](const Stmt *S) {
    // Not what isn't evaluated, `sizeof(mp_Items[fg_Move(Key)])`.
    if (!S || Changed || hasUnevaluatedOperands(S))
      return;
    if (const auto *Typeid = dyn_cast<CXXTypeidExpr>(S);
        Typeid && !Typeid->isPotentiallyEvaluated())
      return;
    if (const auto *Ref = dyn_cast<DeclRefExpr>(S); Ref && Ref->getDecl() == Key) {
      DynTypedNode Node = DynTypedNode::create(*Ref);
      // Moved, what it is given to can consume it, like `mp_Items[fg_Move(Key)]`.
      bool Moved = false;
      for (int Depth = 0; Depth < 8; ++Depth) {
        const auto Parents = instantiatedParents(Node, Context);
        if (Parents.empty())
          return;
        const DynTypedNode &Parent = Parents[0];
        const auto *Child = Node.get<Expr>();
        if (Parent.get<ImplicitCastExpr>() || Parent.get<ParenExpr>() ||
            Parent.get<MaterializeTemporaryExpr>()) {
          if (const auto *Cast = Parent.get<ImplicitCastExpr>();
              Cast && Cast->getCastKind() == CK_LValueToRValue)
            return;
          Node = Parent;
          continue;
        }
        // A cast to a reference designates it, `static_cast<CStr &>(Key) =
        // Other`; one to a value copies it.
        if (const auto *Cast = Parent.get<ExplicitCastExpr>()) {
          if (!Cast->isGLValue())
            return;
          Node = Parent;
          continue;
        }
        // Either value of a conditional that is assigned, `(bChoose ? Key :
        // Spare) = Other`, or the last of a comma.
        if (const auto *Conditional =
                Parent.get<AbstractConditionalOperator>();
            Conditional && Child != Conditional->getCond() &&
            Conditional->isGLValue()) {
          Node = Parent;
          continue;
        }
        if (const auto *Comma = Parent.get<BinaryOperator>();
            Comma && Comma->getOpcode() == BO_Comma &&
            Child == Comma->getRHS() && Comma->isGLValue()) {
          Node = Parent;
          continue;
        }
        if (const auto *Binary = Parent.get<BinaryOperator>()) {
          Changed = Binary->isAssignmentOp() && Binary->getLHS() == Child;
          return;
        }
        if (const auto *Unary = Parent.get<UnaryOperator>()) {
          Changed = Unary->isIncrementDecrementOp() ||
                    (Unary->getOpcode() == UO_AddrOf &&
                     !pointsToConst(Unary->getType()));
          return;
        }
        // Assigning it, like `Key = Other`, or calling what changes it.
        if (const auto *Operator = Parent.get<CXXOperatorCallExpr>();
            Operator && Operator->isAssignmentOp() &&
            Operator->getNumArgs() >= 1 && Operator->getArg(0) == Child) {
          Changed = true;
          return;
        }
        // A member function called on it, implicit or explicit object alike
        // (receiverCallOf).
        if (const CMemberCall Called = receiverCallOf(Parent, Child, Context)) {
          const CXXMethodDecl *Method = Called->getMethodDecl();
          Changed = !Method || !hasConstObject(Method);
          return;
        }
        if (const auto *Member = Parent.get<MemberExpr>()) {
          const auto *Method = dyn_cast<CXXMethodDecl>(Member->getMemberDecl());
          Changed = Method && !hasConstObject(Method);
          return;
        }
        if (const auto *Call = Parent.get<CallExpr>()) {
          // `fg_Move(Key)` passes it on to what the move is given to.
          if (Call->getNumArgs() == 1 && !isa<CXXOperatorCallExpr>(Call) &&
              (isMoveFunction(calleeName(Call)))) {
            Moved = true;
            Node = Parent;
            continue;
          }
          // A lookup or removal of the collection by the key.
          if (const CMemberCall Member = memberCallOf(Call);
              Member && isFieldMember(Member->getImplicitObjectArgument(), Field)) {
            Changed = Moved;
            return;
          }
          if (const auto *Operator = dyn_cast<CXXOperatorCallExpr>(Call);
              Operator && Operator->getNumArgs() >= 1 &&
              isFieldMember(Operator->getArg(0), Field)) {
            Changed = Moved;
            return;
          }
          const FunctionDecl *Callee = Call->getDirectCallee();
          for (unsigned iArgument = 0; iArgument < Call->getNumArgs(); ++iArgument) {
            if (Call->getArg(iArgument) != Child)
              continue;
            const unsigned Offset = argumentShift(Call, Callee);
            if (iArgument < Offset)
              continue;
            if (!Callee || iArgument - Offset >= Callee->getNumParams()) {
              Changed = true;
              return;
            }
            const QualType Type = Callee->getParamDecl(iArgument - Offset)->getType();
            Changed = (Type->isReferenceType() &&
                       !Type.getNonReferenceType().isConstQualified()) ||
                      (Moved && !Type->isReferenceType());
          }
          return;
        }
        // Given to a constructor by a non-const reference, which can change
        // it, like `CReplaceKey Replace(Key, Existing)`.
        if (const auto *Construct = Parent.get<CXXConstructExpr>()) {
          const CXXConstructorDecl *Constructor = Construct->getConstructor();
          for (unsigned iArgument = 0; iArgument < Construct->getNumArgs();
               ++iArgument) {
            if (Construct->getArg(iArgument) != Child)
              continue;
            const QualType Type =
                iArgument < Constructor->getNumParams()
                    ? Constructor->getParamDecl(iArgument)->getType()
                    : QualType();
            Changed = Type.isNull() ||
                      (Type->isReferenceType() &&
                       !Type.getNonReferenceType().isConstQualified());
          }
          return;
        }
        if (const auto *Variable = Parent.get<VarDecl>()) {
          Changed = Variable->getType()->isReferenceType() &&
                    !Variable->getType().getNonReferenceType().isConstQualified();
          return;
        }
        return;
      }
      return;
    }
    // Nor a branch of an `if constexpr` that is discarded.
    for (const Stmt *Child : evaluatedChildren(S, Context))
      Visit(Child);
  };
  Visit(Body);
  return Changed;
}

bool isOwnEntryKey(const Expr *KeyExpr, const FieldDecl *Field,
                   const FunctionDecl *Function,
                   llvm::ArrayRef<StringRef> FreshKeyFunctions,
                   ASTContext &Context, const Expr *Object) {
  const auto Chain = keyChain(KeyExpr);
  if (Chain.empty() || !Field || !Function || !Function->getBody())
    return false;
  // Neither the key nor the copies it goes through change.
  for (const VarDecl *Key : Chain) {
    if (!Key->hasLocalStorage() || isa<ParmVarDecl>(Key) || !Key->getInit())
      return false;
    const auto *Home =
        dyn_cast_or_null<FunctionDecl>(Key->getParentFunctionOrMethod());
    if (!Home || !Home->getBody() ||
        isKeyChanged(Key, Field, Home->getBody(), Context))
      return false;
  }
  const VarDecl *Key = Chain.back();
  const auto *Init = dyn_cast<CallExpr>(
      skipWrappers(Key->getInit())->IgnoreParenImpCasts());
  if (!Init || !matchesNamePattern(calleeName(Init), FreshKeyFunctions))
    return false;
  // Fresh in the same collection, like `fg_RandomID(mp_Items)`: a key fresh
  // in another may be in this one.
  if (Init->getNumArgs() < 1 || !isFieldMember(Init->getArg(0), Field) ||
      !isSameCollectionObject(collectionObject(Init->getArg(0)), Object))
    return false;
  // Added to the same collection, of the same object.
  InsertionFinder Finder(Key, Field, Object);
  Finder.TraverseStmt(Function->getBody());
  return Finder.Found;
}

} // namespace clang::tidy::malterlib
