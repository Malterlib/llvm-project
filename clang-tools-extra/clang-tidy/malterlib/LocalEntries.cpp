//===--- LocalEntries.cpp - clang-tidy ------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "LocalEntries.h"
#include "ActorAnnotations.h"
#include "CoroutineUtils.h"
#include "clang/AST/DeclTemplate.h"
#include "clang/AST/ExprCXX.h"

using namespace clang;

namespace clang::tidy::malterlib::flow {

const AnnotateAttr *localAnnotation(const Decl *D, llvm::StringRef Name) {
  if (!D)
    return nullptr;
  for (const Decl *Each : D->redecls())
    for (const auto *Annotation : Each->specific_attrs<AnnotateAttr>())
      if (Annotation->getAnnotation() == Name)
        return Annotation;
  // A parameter of an instantiated function: as its pattern declares it.
  if (const auto *Parameter = dyn_cast<ParmVarDecl>(D))
    if (const auto *Function =
            dyn_cast_or_null<FunctionDecl>(Parameter->getDeclContext()))
      if (const FunctionDecl *Pattern =
              Function->getTemplateInstantiationPattern();
          Pattern && Pattern != Function &&
          Parameter->getFunctionScopeIndex() < Pattern->getNumParams())
        return localAnnotation(
            Pattern->getParamDecl(Parameter->getFunctionScopeIndex()), Name);
  return nullptr;
}

bool localKeptByWord(const Decl *D) {
  const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(D);
  const auto *Function =
      Parameter ? dyn_cast<FunctionDecl>(Parameter->getDeclContext()) : nullptr;
  return Function && !Function->isDependentContext() &&
         localKeepsParameter(Function, Parameter->getFunctionScopeIndex()) &&
         !unverifiedFunction(Function);
}

/// Whether \p Class is a container, or is derived from one.
static bool containerOrDerived(const CXXRecordDecl *Class, ASTContext &Context) {
  llvm::SmallVector<const CXXRecordDecl *, 4> Work{Class};
  llvm::SmallPtrSet<const CXXRecordDecl *, 4> Seen;
  while (!Work.empty()) {
    const CXXRecordDecl *Each = Work.pop_back_val();
    if (!Each || !Seen.insert(Each->getCanonicalDecl()).second)
      continue;
    if (localAnnotatedContainer(Each).first ||
        isListedContainer(Context.getCanonicalTagType(Each), Context))
      return true;
    if (Each->hasDefinition())
      for (const CXXBaseSpecifier &Base : Each->bases())
        Work.push_back(Base.getType()->getAsCXXRecordDecl());
  }
  return false;
}

bool localWordCanHold(const ParmVarDecl *Parameter) {
  QualType Type = Parameter->getType();
  if (!Type->isReferenceType() && !Type->isPointerType())
    return false;
  Type = Type->getPointeeType();
  return !Type->isDependentType() &&
         containerOrDerived(Type->getAsCXXRecordDecl(),
                            Parameter->getASTContext());
}

std::optional<unsigned> localEntriesPhases(const Decl *D) {
  if (const std::optional<unsigned> Phases =
          annotatedPhases(D, AnnotationActorEntries))
    return Phases;
  // (No phase: nothing has authority to take an entry out of it.)
  if (localKeptByWord(D))
    return 0u;
  // A member of a container that declares its element by annotation (not
  // one the lists name): from the annotation itself.
  const AnnotateAttr *Attribute = localAnnotation(D, AnnotationActorEntries);
  if (!Attribute)
    return std::nullopt;
  QualType Type;
  if (const auto *Function = dyn_cast<FunctionDecl>(D))
    Type = Function->getReturnType();
  else if (const auto *Value = dyn_cast<ValueDecl>(D))
    Type = Value->getType();
  if (Type.isNull())
    return std::nullopt;
  Type = Type.getNonReferenceType();
  if (Type->isPointerType())
    Type = Type->getPointeeType();
  if (Type->getAsCXXRecordDecl() &&
      localAnnotatedContainer(Type->getAsCXXRecordDecl()).first)
    return phasesOfAnnotation(Attribute);
  return std::nullopt;
}

/// The declaration an annotation \p Name of a member function is, if one.
static std::optional<CLocalDeclared> declarationOf(llvm::StringRef Name) {
  if (Name == "malterlib-removes-entries")
    return CLocalDeclared{"removes", "", "DMibRemovesEntries"};
  if (Name == "malterlib-gives-entry")
    return CLocalDeclared{"gives", "", "DMibGivesEntry"};
  if (Name == "malterlib-gives-entry-key")
    return CLocalDeclared{"gives", "key", "DMibGivesEntryKey"};
  if (Name == "malterlib-gives-view")
    return CLocalDeclared{"gives", "view", "DMibGivesView"};
  if (Name == "malterlib-adds-entry")
    return CLocalDeclared{"adds", "", "DMibAddsEntry"};
  if (Name == "malterlib-keeps-entries")
    return CLocalDeclared{"keeps", "", "DMibKeepsEntries"};
  return std::nullopt;
}

std::optional<CLocalDeclared>
localDeclaredEntries(const FunctionDecl *Function) {
  for (int Steps = 0; Function && Steps < 4; ++Steps) {
    for (const FunctionDecl *Each : Function->redecls())
      for (const auto *Annotation : Each->specific_attrs<AnnotateAttr>())
        if (const std::optional<CLocalDeclared> Declared =
                declarationOf(Annotation->getAnnotation()))
          return Declared;
    Function = Function->getTemplateInstantiationPattern();
  }
  return std::nullopt;
}

/// The string argument of \p Annotation, or empty.
static llvm::StringRef annotationText(const AnnotateAttr *Annotation) {
  if (!Annotation || Annotation->args_size() == 0)
    return llvm::StringRef();
  const auto *Text =
      dyn_cast<StringLiteral>((*Annotation->args_begin())->IgnoreImplicit());
  return Text ? Text->getString() : llvm::StringRef();
}

std::pair<const CXXRecordDecl *, unsigned>
localAnnotatedContainer(const CXXRecordDecl *Record) {
  for (int Depth = 0; Record && Depth < 4; ++Depth) {
    const CXXRecordDecl *Pattern = Record;
    if (const auto *Made = dyn_cast<ClassTemplateSpecializationDecl>(Record))
      Pattern = Made->getSpecializedTemplate()->getTemplatedDecl();
    else if (const CXXRecordDecl *Member =
                 Record->getInstantiatedFromMemberClass())
      Pattern = Member;
    for (const CXXRecordDecl *Each : {Record, Pattern})
      for (const auto *Annotation : Each->specific_attrs<AnnotateAttr>()) {
        if (Annotation->getAnnotation() == "malterlib-entry-iterator")
          return {Record, LocalNoElement};
        if (Annotation->getAnnotation() != "malterlib-entry-container")
          continue;
        // The template parameter named by the annotation.
        const llvm::StringRef Parameter = annotationText(Annotation);
        const ClassTemplateDecl *Template = Pattern->getDescribedClassTemplate();
        if (const auto *Made = dyn_cast<ClassTemplateSpecializationDecl>(Record))
          Template = Made->getSpecializedTemplate();
        unsigned Index = LocalNoElement;
        if (Template)
          for (unsigned k = 0; k < Template->getTemplateParameters()->size();
               ++k)
            if (Template->getTemplateParameters()->getParam(k)->getName() ==
                Parameter)
              Index = k;
        return {Record, Index};
      }
    Record = dyn_cast<CXXRecordDecl>(Record->getDeclContext());
  }
  return {nullptr, 0};
}

/// The annotation that says what the lists say of a function they name, or
/// null.
static const char *listedKind(EListEffect Effect) {
  switch (Effect) {
  case EListEffect::Removes:
  case EListEffect::MovesElements:
  case EListEffect::Consumes:
    return "removes";
  case EListEffect::Adds:
    return "adds";
  case EListEffect::MakesIterator:
  case EListEffect::MakesView:
  case EListEffect::ElementAccess:
  case EListEffect::Lookup:
    return "gives";
  // (Harmless is what the lists say of what they don't name.)
  case EListEffect::Harmless:
  case EListEffect::ConstObject:
  case EListEffect::MakesValue:
  case EListEffect::Copies:
  case EListEffect::IsCollection:
  case EListEffect::GivesUnfollowed:
  case EListEffect::Virtual:
  case EListEffect::GivenCallable:
  case EListEffect::NotListed:
  case EListEffect::UnlinksEntry:
    return nullptr;
  }
  return nullptr;
}

/// The effect a declaration \p Declared gives \p Method.
static EListEffect declaredEffect(const CLocalDeclared &Declared,
                                  const FunctionDecl *Method) {
  if (Declared.Kind == "removes")
    return EListEffect::Removes;
  if (Declared.Kind == "adds")
    return EListEffect::Adds;
  if (Declared.Kind == "keeps")
    return EListEffect::Harmless;
  if (Declared.Kind != "gives")
    return EListEffect::NotListed;
  if (Declared.Argument == "key")
    return EListEffect::Lookup;
  if (Declared.Argument == "view")
    return EListEffect::MakesView;
  const QualType Result = Method->getReturnType();
  if (!Result->isReferenceType() && !Result->isPointerType() &&
      Result->getAsCXXRecordDecl())
    return EListEffect::MakesIterator;
  return EListEffect::ElementAccess;
}

CListEffect localEffectOf(const CListUse &Use, const CLocalEntriesConfig &Config,
                          const ASTContext &Context,
                          const CXXMethodDecl **Conflict,
                          std::string *ConflictText) {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Use.Callee);
  const bool bObject = Method && Use.Operand == EListOperand::Object;
  const std::optional<CLocalDeclared> Declared =
      bObject ? localDeclaredEntries(Method) : std::nullopt;
  // (A constructor, the destructor and an assignment are what the class's
  // operations do, by the same rules with or without the lists.)
  const bool bOperation =
      Method && (isa<CXXConstructorDecl, CXXDestructorDecl>(Method) ||
                 Method->isCopyAssignmentOperator() ||
                 Method->isMoveAssignmentOperator());
  if (bObject && !Config.Lists && !bOperation &&
      localAnnotatedContainer(Method->getParent()).first) {
    CListEffect Effect;
    Effect.Effect = Declared ? declaredEffect(*Declared, Method)
                    : Method->isConst() ? EListEffect::ConstObject
                                        : EListEffect::NotListed;
    return Effect;
  }
  if (!Config.Lists) {
    CListEffect Effect;
    Effect.Effect = Declared ? declaredEffect(*Declared, Method)
                    : !Method || Method->isConst() ? EListEffect::ConstObject
                                                   : EListEffect::NotListed;
    return Effect;
  }
  const CListEffect Listed = listEffectOf(Use, *Config.Lists, Context);
  const char *Kind = listedKind(Listed.Effect);
  // A container that declares its element: what it doesn't declare and the
  // lists don't name isn't declared (a const function keeps entries).
  if (!Declared) {
    // (Of a listed container, what no declaration and no list classifies:
    // not a removing name, an iterator's, an entry giving or adding one, an
    // element access. Its by-name default is not "harmless": it needs
    // authority, whatever its result is and also when the result is
    // discarded; a const one keeps the entries.)
    if (bObject && !bOperation && !Kind &&
        Listed.Effect == EListEffect::Harmless && !Listed.bListedEntry &&
        (localAnnotatedContainer(Method->getParent()).first ||
         (Use.Receiver == EListReceiver::Collection &&
          isListedContainer(Use.Collection, Context) &&
          !entryListingOf(Method).bGivesEntry &&
          !entryListingOf(Method).bAdds)) &&
        !Method->isConst()) {
      CListEffect Effect;
      Effect.Effect = EListEffect::NotListed;
      return Effect;
    }
    return Listed;
  }
  if (!Kind) {
    CListEffect Effect;
    Effect.Effect = declaredEffect(*Declared, Method);
    return Effect;
  }
  // (A function that adds and gives an entry, `operator[]`, is both: only
  // removing against keeping is a disagreement. Declared to remove, it
  // removes: an entry may be destroyed, not only moved, whatever the lists
  // say of a vector's growth.)
  if ((Declared->Kind == "removes") == (llvm::StringRef(Kind) == "removes")) {
    if (Declared->Kind == "removes") {
      CListEffect Effect = Listed;
      Effect.Effect = EListEffect::Removes;
      return Effect;
    }
    return Listed;
  }
  if (Conflict)
    *Conflict = Method;
  if (ConflictText)
    *ConflictText =
        "'" + Method->getNameAsString() + "' is declared " +
        Declared->Macro.str() + ", but the options' lists say it " +
        (llvm::StringRef(Kind) == "removes" ? "removes entries"
                                            : "keeps every entry") +
        "; a declaration and the lists must agree (a configuration error) "
        "(names rule, declarations)";
  CListEffect Effect;
  Effect.Effect = declaredEffect(*Declared, Method);
  return Effect;
}

bool localGivesKey(const FunctionDecl *Method,
                   const CLocalEntriesConfig &Config) {
  if (const std::optional<CLocalDeclared> Declared =
          localDeclaredEntries(Method))
    return Declared->Kind == "gives" && Declared->Argument == "key";
  const auto *Member = dyn_cast<CXXMethodDecl>(Method);
  if (!Config.Lists && Member &&
      localAnnotatedContainer(Member->getParent()).first)
    return false;
  return entryListingOf(Method).bGivesKey;
}

/// Whether \p A and \p B are one class or specializations of one class
/// template.
static bool localSameKind(const CXXRecordDecl *A, const CXXRecordDecl *B) {
  if (!A || !B)
    return false;
  if (A->getCanonicalDecl() == B->getCanonicalDecl())
    return true;
  const auto *SpecializationA = dyn_cast<ClassTemplateSpecializationDecl>(A);
  const auto *SpecializationB = dyn_cast<ClassTemplateSpecializationDecl>(B);
  return SpecializationA && SpecializationB &&
         SpecializationA->getSpecializedTemplate()->getCanonicalDecl() ==
             SpecializationB->getSpecializedTemplate()->getCanonicalDecl();
}

/// The class of the collection \p Declared.
static const CXXRecordDecl *localCollectionRecord(const NamedDecl *Declared) {
  QualType Type;
  if (const auto *Function = dyn_cast_or_null<FunctionDecl>(Declared))
    Type = Function->getReturnType();
  else if (const auto *Value = dyn_cast_or_null<ValueDecl>(Declared))
    Type = Value->getType();
  if (Type.isNull())
    return nullptr;
  Type = Type.getNonReferenceType();
  if (Type->isPointerType())
    Type = Type->getPointeeType();
  while (const ArrayType *Array = Type->getAsArrayTypeUnsafe())
    Type = Array->getElementType();
  return Type->getAsCXXRecordDecl();
}

bool localOwnKind(const NamedDecl *Declared, const FunctionDecl *Function) {
  const CXXRecordDecl *Collection = localCollectionRecord(Declared);
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Function);
  const CXXRecordDecl *Own = Method ? Method->getParent() : nullptr;
  if (!Collection || !Own)
    return false;
  if (localSameKind(Collection, Own))
    return true;
  // (A function of a base of the collection's class.)
  return Collection->hasDefinition() && Own->hasDefinition() &&
         !Collection->forallBases([&](const CXXRecordDecl *Base) {
           return !localSameKind(Base, Own);
         });
}

bool localLeavesOnLinking(const NamedDecl *Declared,
                          const FunctionDecl *Linking) {
  return intrusiveCollection(localCollectionRecord(Declared)) ||
         localOwnKind(Declared, Linking);
}

bool localMutatesElements(const FunctionDecl *Callee,
                          const CLocalEntriesConfig &Config,
                          const ASTContext &Context) {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
  if (!Method || Method->isStatic())
    return false;
  CListUse Use;
  Use.Callee = Method;
  Use.Operand = EListOperand::Object;
  Use.Receiver = EListReceiver::Collection;
  Use.Collection = Context.getCanonicalTagType(Method->getParent());
  switch (localEffectOf(Use, Config, Context, nullptr, nullptr).Effect) {
  case EListEffect::Removes:
  case EListEffect::Consumes:
  case EListEffect::MovesElements:
  case EListEffect::Adds:
    return true;
  case EListEffect::ConstObject:
  case EListEffect::Lookup:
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
    return false;
  }
  return false;
}

bool localRemovesFromReceiver(const FunctionDecl *Callee,
                              const CMemberCall &Call,
                              const CLocalEntriesConfig &Config,
                              const ASTContext &Context) {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
  if (!Method || Method->isStatic())
    return false;
  CListUse Use;
  Use.Callee = Method;
  Use.Call = Call;
  Use.Operand = EListOperand::Object;
  Use.Receiver = EListReceiver::Collection;
  Use.Collection = Context.getCanonicalTagType(Method->getParent());
  switch (localEffectOf(Use, Config, Context, nullptr, nullptr).Effect) {
  case EListEffect::Removes:
  case EListEffect::Consumes:
    return true;
  default:
    return false;
  }
}

bool localUnlinksAnyEntry(const FunctionDecl *Callee) {
  if (!Callee)
    return false;
  for (const ParmVarDecl *Parameter : Callee->parameters())
    if (localAnnotation(Parameter, "malterlib-unlinks-entry"))
      return true;
  return unlinkedParameterOf(dyn_cast<CXXMethodDecl>(Callee)) != nullptr;
}

bool localRemovesParameter(const FunctionDecl *Callee, unsigned iParameter) {
  return Callee && iParameter < Callee->getNumParams() &&
         localAnnotation(Callee->getParamDecl(iParameter),
                         "malterlib-removes-entries");
}

/// Whether the parameter carries the word, also by what \p Callee overrides.
static bool keepsByWord(const FunctionDecl *Callee, unsigned iParameter) {
  if (localAnnotation(Callee->getParamDecl(iParameter),
                      "malterlib-keeps-entries"))
    return true;
  const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
  return Method &&
         llvm::any_of(Method->overridden_methods(),
                      [&](const CXXMethodDecl *Each) {
                        return keepsByWord(Each, iParameter);
                      });
}

bool localKeepsParameter(const FunctionDecl *Callee, unsigned iParameter) {
  return Callee && iParameter < Callee->getNumParams() &&
         keepsByWord(Callee, iParameter) &&
         localWordCanHold(Callee->getParamDecl(iParameter));
}

/// The function itself, the pattern it is instantiated from, and so on.
template <typename t_FCheck>
static bool localOfFunction(const FunctionDecl *Function, t_FCheck &&fCheck) {
  for (int Steps = 0; Function && Steps < 4; ++Steps) {
    if (fCheck(Function))
      return true;
    Function = Function->getTemplateInstantiationPattern();
  }
  return false;
}

ELocalContract localArgumentContract(const FunctionDecl *Callee,
                                     int iParameter) {
  if (!Callee)
    return ELocalContract::None;
  const auto Of = [](const Decl *D) {
    if (localAnnotation(D, "malterlib-ends-argument"))
      return ELocalContract::Ends;
    if (localAnnotation(D, "malterlib-moves-from-argument"))
      return ELocalContract::MovesFrom;
    if (localAnnotation(D, "malterlib-constructs-in-place"))
      return ELocalContract::ConstructsInPlace;
    return ELocalContract::None;
  };
  // Of a member function declared so: its object.
  if (iParameter < 0) {
    ELocalContract Found = ELocalContract::None;
    localOfFunction(Callee, [&](const FunctionDecl *Each) {
      Found = Of(Each);
      return Found != ELocalContract::None;
    });
    return isa<CXXMethodDecl>(Callee) ? Found : ELocalContract::None;
  }
  if (static_cast<unsigned>(iParameter) >= Callee->getNumParams())
    return ELocalContract::None;
  if (const ELocalContract Found =
          Of(Callee->getParamDecl(static_cast<unsigned>(iParameter)));
      Found != ELocalContract::None)
    return Found;
  // The library's own, which can't be annotated: `std::destroy_at` ends what
  // it is given, `std::construct_at` makes an object there.
  if (iParameter == 0 && placementOfCallee(Callee) == EPlacement::Ends)
    return Callee->getName() == "destroy_at"
               ? ELocalContract::Ends
               : ELocalContract::ConstructsInPlace;
  return ELocalContract::None;
}

int localForwardedParameter(const FunctionDecl *Callee) {
  for (unsigned i = 0; Callee && i < Callee->getNumParams(); ++i)
    if (resultRefersToParameter(Callee, i))
      return static_cast<int>(i);
  return -1;
}

void localElementTypes(QualType Type, const CLocalEntriesConfig &Config,
                       const ASTContext &Context,
                       llvm::SmallVectorImpl<QualType> &Out) {
  const CXXRecordDecl *Record = Type->getAsCXXRecordDecl();
  const auto [Container, Index] =
      Record ? localAnnotatedContainer(Record)
             : std::pair<const CXXRecordDecl *, unsigned>();
  if (const auto *Made =
          dyn_cast_or_null<ClassTemplateSpecializationDecl>(Container);
      Made && Index != LocalNoElement) {
    if (Index < Made->getTemplateArgs().size() &&
        Made->getTemplateArgs()[Index].getKind() == TemplateArgument::Type)
      Out.push_back(Made->getTemplateArgs()[Index].getAsType());
    return;
  }
  if (Container && !Config.Lists)
    return;
  elementTypesOf(Type, Context, Out);
}

bool localBytesFunction(const FunctionDecl *Callee) {
  if (!Callee || !Callee->getIdentifier())
    return false;
  const llvm::StringRef Name = Callee->getName();
  return Name == "memcpy" || Name == "memmove" || Name == "memset" ||
         Name == "bit_cast" || Name == "fg_BitCast" ||
         Name == "__builtin_memcpy" || Name == "__builtin_memmove" ||
         Name == "__builtin_memset";
}

std::string localWhat(const NamedDecl *Declared, unsigned Phases) {
  const unsigned EntryPhases = Phases & ~ActorPhase_Owner;
  if (localKeptByWord(Declared))
    return "'" + Declared->getNameAsString() +
           "' is declared to keep its entries where they are (DMibKeepsEntries)";
  return "'" + Declared->getNameAsString() + "'" +
         (EntryPhases ? " is declared to lose entries only in " +
                            phaseNames(EntryPhases)
                      : std::string(" is declared to never lose entries"));
}

bool localFrameworkActor(const CXXRecordDecl *Record) {
  if (!Record || !Record->hasDefinition())
    return false;
  Record = Record->getDefinition();
  const auto IsActor = [](const CXXRecordDecl *Each) {
    return Each->getQualifiedNameAsString() == "NMib::NConcurrency::CActor";
  };
  return IsActor(Record) || !Record->forallBases([&](const CXXRecordDecl *Base) {
    return !IsActor(Base);
  });
}

} // namespace clang::tidy::malterlib::flow
