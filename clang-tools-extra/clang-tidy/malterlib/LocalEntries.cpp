//===--- LocalEntries.cpp - clang-tidy ------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "LocalEntries.h"
#include "ActorAnnotations.h"
#include "ClosureBindings.h"
#include "CoroutineUtils.h"
#include "FlowLowering.h"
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

bool localHasOneCondition(const AnnotateAttr *Attribute) {
  return Attribute->args_size() + Attribute->delayedArgs_size() == 1;
}

/// Whether \p Attribute is a `DMibKeepsEntriesIf` whose condition holds. One that still
/// depends on a template's parameters says nothing. (One that isn't constant doesn't
/// compile, in an instantiation either.)
static bool localKeepsIf(const AnnotateAttr *Attribute,
                         const ASTContext &Context) {
  if (Attribute->getAnnotation() != AnnotationKeepsEntriesIf ||
      Attribute->args_size() != 1)
    return false;
  const Expr *Condition = *Attribute->args_begin();
  bool bHolds = false;
  return Condition && !Condition->isValueDependent() &&
         !Condition->isTypeDependent() &&
         Condition->EvaluateAsBooleanCondition(bHolds, Context,
                                               /*InConstantContext=*/true) &&
         bHolds;
}

/// The declaration that \p Function is made from, when it is an instantiation.
static const FunctionDecl *writtenFunction(const FunctionDecl *Function) {
  while (const FunctionDecl *Pattern =
             Function->getTemplateInstantiationPattern()) {
    if (Pattern == Function)
      break;
    Function = Pattern;
  }
  return Function;
}

/// The one condition of the first `DMibKeepsEntriesIf` of \p Function's own
/// declaration, by its canonical profile; \p bWritten: not one that it only has from an
/// earlier declaration. None where there is no such word, or none with a condition.
static std::optional<llvm::FoldingSetNodeID>
localConditionOf(const FunctionDecl *Function, bool bWritten) {
  for (const auto *Attribute : Function->specific_attrs<AnnotateAttr>()) {
    if (Attribute->getAnnotation() != AnnotationKeepsEntriesIf ||
        (bWritten && Attribute->isInherited()) || Attribute->args_size() != 1)
      continue;
    const Expr *Condition = *Attribute->args_begin();
    if (const auto *Constant = dyn_cast<ConstantExpr>(Condition))
      Condition = Constant->getSubExpr();
    llvm::FoldingSetNodeID Id;
    Condition->Profile(Id, Function->getASTContext(), /*Canonical=*/true);
    return Id;
  }
  return std::nullopt;
}

EKeepsIfPlace localKeepsIfPlace(const FunctionDecl *Function) {
  Function = writtenFunction(Function);
  const FunctionDecl *First = Function->getFirstDecl();
  const std::optional<llvm::FoldingSetNodeID> Condition =
      localConditionOf(First, false);
  if (!Condition)
    return EKeepsIfPlace::NotFirst;
  // (In an instantiation only one of them is left, the definition's when it was seen:
  // they are compared as they are written.)
  for (const FunctionDecl *Each : First->redecls())
    if (Each != First)
      if (const auto Other = localConditionOf(Each, true);
          Other && *Other != *Condition)
        return EKeepsIfPlace::OtherCondition;
  return EKeepsIfPlace::First;
}

namespace {
/// What the words on declarations of a function say of its object's entries.
struct CEntriesWords {
  bool bRemoves = false;
  bool bAdds = false;
  bool bKeeps = false;
  /// Of one declaration, the most `DMibKeepsEntriesIf` it has; whether one holds.
  unsigned nIf = 0;
  bool bHolds = false;
  /// The first word but `DMibRemovesEntries` and `DMibKeepsEntriesIf`.
  std::optional<CLocalDeclared> First;

  void add(const FunctionDecl *Function) {
    unsigned nIfHere = 0;
    for (const auto *Annotation : Function->specific_attrs<AnnotateAttr>()) {
      if (Annotation->getAnnotation() == AnnotationKeepsEntriesIf) {
        ++nIfHere;
        bHolds |= localKeepsIf(Annotation, Function->getASTContext());
        continue;
      }
      const std::optional<CLocalDeclared> Declared =
          declarationOf(Annotation->getAnnotation());
      if (!Declared)
        continue;
      bRemoves |= Declared->Kind == "removes";
      bAdds |= Declared->Kind == "adds";
      bKeeps |= Declared->Kind == "keeps";
      if (!First && Declared->Kind != "removes")
        First = Declared;
    }
    nIf = std::max(nIf, nIfHere);
  }

  /// The two that can't both be true; empty when there are none.
  std::pair<llvm::StringRef, llvm::StringRef> contradiction() const {
    const llvm::StringRef Keeps = bKeeps ? "DMibKeepsEntries"
                                  : nIf  ? "DMibKeepsEntriesIf"
                                         : "";
    if (bRemoves && (!Keeps.empty() || bAdds))
      return {"DMibRemovesEntries", Keeps.empty() ? "DMibAddsEntry" : Keeps};
    if (bAdds && !Keeps.empty())
      return {"DMibAddsEntry", Keeps};
    if (nIf > 1)
      return {"DMibKeepsEntriesIf", "DMibKeepsEntriesIf"};
    return {};
  }
};
} // namespace

/// The words of \p Function: of all its declarations, and of those of what it is
/// instantiated from.
static CEntriesWords entriesWords(const FunctionDecl *Function) {
  CEntriesWords Words;
  for (int Steps = 0; Function && Steps < 4; ++Steps) {
    for (const FunctionDecl *Each : Function->redecls())
      Words.add(Each);
    Function = Function->getTemplateInstantiationPattern();
  }
  return Words;
}

std::pair<llvm::StringRef, llvm::StringRef>
localContradictingWords(const FunctionDecl *Declaration) {
  CEntriesWords Words;
  Words.add(Declaration);
  return Words.contradiction();
}

bool localContradictsItself(const FunctionDecl *Function) {
  return !entriesWords(Function).contradiction().first.empty();
}

std::optional<CLocalDeclared>
localDeclaredEntries(const FunctionDecl *Function) {
  if (!Function)
    return std::nullopt;
  const CEntriesWords Words = entriesWords(Function);
  // (Whatever is written beside it, a call can remove: the answer nothing is lost by.)
  if (Words.bRemoves)
    return declarationOf("malterlib-removes-entries");
  if (!Words.contradiction().first.empty())
    return std::nullopt;
  if (Words.First)
    return Words.First;
  if (Words.bHolds && localKeepsIfPlace(Function) == EKeepsIfPlace::First)
    return CLocalDeclared{"keeps", "", "DMibKeepsEntriesIf"};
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

/// What is said where the declaration \p Declared of \p Method disagrees with the lists.
static std::string disagreement(const CXXMethodDecl *Method,
                                const CLocalDeclared &Declared, bool bRemoves) {
  return "'" + Method->getNameAsString() + "' is declared " +
         Declared.Macro.str() + ", but the options' lists say it " +
         (bRemoves ? "removes entries" : "keeps every entry") +
         "; a declaration and the lists must agree (a configuration error) "
         "(names rule, declarations)";
}

/// The member function that \p Owner is, or that the closure it is the call operator of is
/// made in, also deeper; or null. \p bCopied: whether one of them has a copy of its object.
static const CXXMethodDecl *makerOf(const Decl *Owner, bool &bCopied) {
  bCopied = false;
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Owner);
  while (Method && Method->getParent()->isLambda()) {
    bCopied |= llvm::any_of(Method->getParent()->captures(),
                            [](const LambdaCapture &Each) {
                              return Each.getCaptureKind() == LCK_StarThis;
                            });
    const DeclContext *Around = Method->getParent()->getDeclContext();
    while (Around && !isa<FunctionDecl>(Around))
      Around = Around->getParent();
    Method = dyn_cast_or_null<CXXMethodDecl>(Around);
  }
  return Method;
}

bool localCopiesThis(const Decl *Owner) {
  bool bCopied;
  makerOf(Owner, bCopied);
  return bCopied;
}

namespace {
struct CLocalOwnWords {
  llvm::DenseMap<const CXXMethodDecl *, std::optional<CLocalOwnWord>> Of;
};
} // namespace

std::optional<CLocalOwnWord> localOwnWord(const Decl *Owner, ASTContext &Context) {
  bool bCopied;
  const CXXMethodDecl *Method = makerOf(Owner, bCopied);
  if (!Method || Method->isStatic() || Method->isImplicit() || Method->isDefaulted() ||
      Method->isDependentContext())
    return std::nullopt;
  const auto [It, bNew] =
      astCache<CLocalOwnWords>(Context).Of.try_emplace(Method);
  if (!bNew)
    return It->second;
  CLocalOwnWord Word;
  Word.Method = Method;
  if (const std::optional<CLocalDeclared> Declared = localDeclaredEntries(Method)) {
    if (Declared->Kind == "removes" || unverifiedFunction(Method))
      return std::nullopt;
    Word.bAdds = Declared->Kind == "adds";
    Word.Macro = Declared->Macro;
    return It->second = Word;
  }
  // (A list entry is a declaration: what is believed of it at each call is held here. A
  // const one is believed by its const; one called on an rvalue isn't believed: each such
  // call takes the object.)
  const CListLists *Lists = astCache<CLocalListsAsked>(Context).Lists;
  if (!Lists || hasConstObject(Method) || Method->getRefQualifier() == RQ_RValue ||
      (Method->isExplicitObjectMemberFunction() &&
       Method->getParamDecl(0)->getType()->isRValueReferenceType()) || isa<CXXConstructorDecl, CXXDestructorDecl>(Method) ||
      (!isListedContainer(Context.getCanonicalTagType(Method->getParent()), Context) &&
       !localAnnotatedContainer(Method->getParent()).first) ||
      unverifiedFunction(Method))
    return std::nullopt;
  CLocalEntriesConfig Config;
  Config.Lists = Lists;
  CListUse Use;
  Use.Callee = Method;
  Use.Operand = EListOperand::Object;
  Use.Collection = Context.getCanonicalTagType(Method->getParent());
  Use.bByDeclaration = Use.bOwnObject = true;
  switch (localCallOnObject(Use, Config, Context).Does) {
  case EEntriesCall::Keeps:
    break;
  case EEntriesCall::Adds:
    Word.bAdds = true;
    break;
  case EEntriesCall::Removes:
  case EEntriesCall::NotListed:
  case EEntriesCall::Unsaid:
  case EEntriesCall::Ends:
  case EEntriesCall::Assigns:
    return std::nullopt;
  }
  Word.bListed = true;
  // (The map can have grown meanwhile.)
  return astCache<CLocalOwnWords>(Context).Of[Method] = Word;
}

/// Whether \p Type, past references and pointers, is a class of the line of \p Class. (What
/// makes the address of one anything else is a cast, which localCanBreakWord tells.)
static bool canBeOwn(QualType Type, const CXXRecordDecl *Class) {
  Type = Type.getNonReferenceType();
  while (Type->isPointerType())
    Type = Type->getPointeeType();
  return localSameLine(Type->getAsCXXRecordDecl(), Class);
}

/// Whether \p Callee, given \p Given for its parameter \p i, which can be the object of a
/// function that has a word, can take its entries by what is declared or listed: anything
/// it does to an argument that localUsesDecided reports of such an object.
static bool givenCanTake(const FunctionDecl *Callee, unsigned i, const Expr *Given,
                         const CLocalEntriesConfig &Config, ASTContext &Context) {
  if (Given->isXValue() || i >= Callee->getNumParams() ||
      localArgumentContract(Callee, static_cast<int>(i)) != ELocalContract::None ||
      localRemovesParameter(Callee, i) ||
      (Callee->getIdentifier() && (isSwapFunction(Callee->getName()) ||
                                   isExchangeFunction(Callee->getName()))))
    return true;
  const QualType Type = Callee->getParamDecl(i)->getType();
  if (Type->isRValueReferenceType())
    return true;
  CListUse Use;
  Use.Callee = Callee;
  Use.Given = Given;
  Use.Operand = EListOperand::Argument;
  Use.iParameter = i;
  switch (localEffectOf(Use, Config, Context, nullptr, nullptr).Effect) {
  case EListEffect::Removes:
  case EListEffect::MovesElements:
  case EListEffect::Consumes:
    return true;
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
    return false;
  }
  llvm_unreachable("every effect is decided above");
}

bool localCanBreakWord(const Decl *Owner, ASTContext &Context) {
  const std::optional<CLocalOwnWord> Word = localOwnWord(Owner, Context);
  const auto *Function = dyn_cast_or_null<FunctionDecl>(Owner);
  if (!Word || !Function)
    return false;
  const CXXRecordDecl *Class = Word->Method->getParent();
  CLocalEntriesConfig Config;
  Config.Lists = astCache<CLocalListsAsked>(Context).Lists;
  llvm::SmallVector<const Stmt *, 64> Work{Function->getBody()};
  if (const auto *Constructor = dyn_cast<CXXConstructorDecl>(Function))
    for (const CXXCtorInitializer *Init : Constructor->inits())
      Work.push_back(Init->getInit());
  while (!Work.empty()) {
    const Stmt *Each = Work.pop_back_val();
    if (!Each)
      continue;
    const auto Children = childrenOnce(Each);
    Work.append(Children.begin(), Children.end());
    if (const auto *E = dyn_cast<Expr>(Each); E && E->isInstantiationDependent())
      return true;
    // CAN IT is the default: only what is named here, with a `break`, does nothing by
    // itself to an object of the class (what is in it is asked for itself).
    switch (Each->getStmtClass()) {
    case Stmt::CompoundStmtClass:
    case Stmt::IfStmtClass:
    case Stmt::ForStmtClass:
    case Stmt::WhileStmtClass:
    case Stmt::DoStmtClass:
    case Stmt::SwitchStmtClass:
    case Stmt::CaseStmtClass:
    case Stmt::DefaultStmtClass:
    case Stmt::BreakStmtClass:
    case Stmt::ContinueStmtClass:
    case Stmt::GotoStmtClass:
    case Stmt::LabelStmtClass:
    case Stmt::NullStmtClass:
    case Stmt::ReturnStmtClass:
    case Stmt::AttributedStmtClass:
    case Stmt::CXXTryStmtClass:
    case Stmt::CXXCatchStmtClass:
    case Stmt::CXXForRangeStmtClass:
      break;
    // (The calls of a tuple's `get` are in the variables that hold what they give.)
    case Stmt::DeclStmtClass:
      for (const Decl *Declared : cast<DeclStmt>(Each)->decls()) {
        if (const auto *Parts = dyn_cast<DecompositionDecl>(Declared))
          for (const BindingDecl *Binding : Parts->bindings())
            if (Binding->getHoldingVar())
              return true;
        if (!isa<VarDecl, TypeDecl, StaticAssertDecl, UsingDecl, UsingDirectiveDecl,
                 UsingShadowDecl, EmptyDecl, FunctionDecl>(Declared))
          return true;
      }
      break;
    // (`int $3` of an assertion; what is given one is asked.)
    case Stmt::GCCAsmStmtClass:
      for (const Stmt *Operand : Children)
        if (const auto *Given = dyn_cast_or_null<Expr>(Operand);
            Given && canBeOwn(Given->getType(), Class))
          return true;
      break;
    case Stmt::IntegerLiteralClass:
    case Stmt::FloatingLiteralClass:
    case Stmt::CharacterLiteralClass:
    case Stmt::StringLiteralClass:
    case Stmt::CXXBoolLiteralExprClass:
    case Stmt::CXXNullPtrLiteralExprClass:
    case Stmt::GNUNullExprClass:
    case Stmt::PredefinedExprClass:
    case Stmt::SourceLocExprClass:
    case Stmt::DeclRefExprClass:
    case Stmt::MemberExprClass:
    case Stmt::CXXThisExprClass:
    case Stmt::ParenExprClass:
    case Stmt::ConstantExprClass:
    case Stmt::ExprWithCleanupsClass:
    case Stmt::MaterializeTemporaryExprClass:
    case Stmt::CXXBindTemporaryExprClass:
    case Stmt::SubstNonTypeTemplateParmExprClass:
    case Stmt::OpaqueValueExprClass:
    case Stmt::ConditionalOperatorClass:
    case Stmt::BinaryConditionalOperatorClass:
    case Stmt::ArraySubscriptExprClass:
    case Stmt::InitListExprClass:
    case Stmt::ImplicitValueInitExprClass:
    case Stmt::CXXScalarValueInitExprClass:
    case Stmt::CXXDefaultArgExprClass:
    case Stmt::CXXRewrittenBinaryOperatorClass:
    // (Not evaluated.)
    case Stmt::UnaryExprOrTypeTraitExprClass:
    case Stmt::SizeOfPackExprClass:
    case Stmt::TypeTraitExprClass:
    case Stmt::CXXNoexceptExprClass:
    case Stmt::RequiresExprClass:
    case Stmt::ConceptSpecializationExprClass:
      break;
    // (Built in: of a number or a pointer.)
    case Stmt::UnaryOperatorClass:
      break;
    // Written as a whole, not by its operator; called by a pointer to a member.
    case Stmt::BinaryOperatorClass:
    case Stmt::CompoundAssignOperatorClass: {
      const auto *Binary = cast<BinaryOperator>(Each);
      if ((Binary->isAssignmentOp() && Binary->getLHS()->getType()->isRecordType()) ||
          Binary->isPtrMemOp())
        return true;
      break;
    }
    // Its address as anything else, a number too, which can be made one again; and as a
    // class that is derived from it, whose other bases aren't of its line.
    case Stmt::ImplicitCastExprClass:
    case Stmt::CStyleCastExprClass:
    case Stmt::CXXFunctionalCastExprClass:
    case Stmt::CXXStaticCastExprClass:
    case Stmt::CXXDynamicCastExprClass:
    case Stmt::CXXReinterpretCastExprClass:
    case Stmt::CXXConstCastExprClass: {
      const auto *Cast = cast<CastExpr>(Each);
      switch (Cast->getCastKind()) {
      case CK_NoOp:
      case CK_LValueToRValue:
      case CK_DerivedToBase:
      case CK_UncheckedDerivedToBase:
      case CK_ToVoid:
      case CK_PointerToBoolean:
      case CK_ConstructorConversion:
      case CK_UserDefinedConversion:
        break;
      default:
        if (canBeOwn(Cast->getSubExpr()->getType(), Class))
          return true;
        break;
      }
      break;
    }
    // A closure made here: what it does can be done here. (One with an `auto` parameter
    // is written of types that aren't told: an operator or a `delete` there is no call
    // yet.)
    case Stmt::LambdaExprClass: {
      const auto *Lambda = cast<LambdaExpr>(Each);
      if (Lambda->isGenericLambda() ||
          (Lambda->getBody() && Lambda->getCallOperator()->isDependentContext()))
        return true;
      Work.push_back(Lambda->getBody());
      break;
    }
    case Stmt::CXXDeleteExprClass:
      if (canBeOwn(cast<CXXDeleteExpr>(Each)->getArgument()->getType(), Class))
        return true;
      break;
    case Stmt::CXXNewExprClass:
      if (llvm::any_of(cast<CXXNewExpr>(Each)->placement_arguments(),
                       [&](const Expr *Argument) {
                         return canBeOwn(Argument->getType(), Class);
                       }))
        return true;
      break;
    case Stmt::CXXConstructExprClass:
    case Stmt::CXXTemporaryObjectExprClass: {
      const auto *Construct = cast<CXXConstructExpr>(Each);
      for (unsigned i = 0; i < Construct->getNumArgs(); ++i)
        if (canBeOwn(Construct->getArg(i)->getType(), Class) &&
            givenCanTake(Construct->getConstructor(), i, Construct->getArg(i), Config,
                         Context))
          return true;
      break;
    }
    case Stmt::CallExprClass:
    case Stmt::CXXMemberCallExprClass:
    case Stmt::CXXOperatorCallExprClass:
    case Stmt::UserDefinedLiteralClass: {
      const auto *Call = cast<CallExpr>(Each);
      const CMemberCall Member = memberCallOf(Call, true);
      const CXXMethodDecl *Called = Member ? Member->getMethodDecl() : nullptr;
      const FunctionDecl *Callee = Call->getDirectCallee();
      unsigned nObject = 0;
      if (Called && Member->getImplicitObjectArgument()) {
        nObject = isa<CXXOperatorCallExpr>(Call) ||
                          Called->isExplicitObjectMemberFunction()
                      ? 1
                      : 0;
        if (localSameLine(Called->getParent(), Class)) {
          CListUse Use;
          Use.Callee = Called;
          Use.Call = Member;
          Use.Operand = EListOperand::Object;
          Use.Collection = Context.getCanonicalTagType(Class);
          Use.bByDeclaration = Use.bOwnObject = true;
          const CEntriesCall Of = localCallOnObject(Use, Config, Context);
          bool bOfFunction;
          if (Of.Conflict ||
              !localBrokenWord(*Word, Called, Of, bOfFunction).empty())
            return true;
        }
      }
      // Given to a function: what that declares to do to it; a swap; one a list names;
      // code that can't be named.
      const unsigned nBefore =
          Called && isa<CXXOperatorCallExpr>(Call) &&
                  !Called->isExplicitObjectMemberFunction()
              ? 1
              : 0;
      for (unsigned i = nObject; i < Call->getNumArgs(); ++i)
        if (canBeOwn(Call->getArg(i)->getType(), Class) &&
            (!Callee ||
             givenCanTake(Callee, i - nBefore, Call->getArg(i), Config, Context)))
          return true;
      break;
    }
    default:
      return true;
    }
  }
  return false;
}

const CXXMethodDecl *localOwnThis(const CXXThisExpr *This, ASTContext &Context) {
  DynTypedNode Node = DynTypedNode::create(*This);
  while (true) {
    const auto Parents = parentsOf(Context, Node);
    if (Parents.empty())
      return nullptr;
    Node = Parents[0];
    const auto *Lambda = Node.get<LambdaExpr>();
    const Decl *Owner = Lambda ? Lambda->getCallOperator() : Node.get<FunctionDecl>();
    if (!Owner)
      continue;
    if (localCopiesThis(Owner))
      return nullptr;
    const auto Word = localOwnWord(Owner, Context);
    return Word && !Word->Method->isExplicitObjectMemberFunction() ? Word->Method
                                                                   : nullptr;
  }
}

const CXXMethodDecl *localOwnExplicit(const Decl *Declared, ASTContext &Context) {
  const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(Declared);
  if (!Parameter || !Parameter->isExplicitObjectParameter() ||
      !Parameter->getType()->isReferenceType())
    return nullptr;
  const auto Word = localOwnWord(dyn_cast<Decl>(Parameter->getDeclContext()), Context);
  return Word && Word->Method == Parameter->getDeclContext() ? Word->Method : nullptr;
}

bool localSameLine(const CXXRecordDecl *One, const CXXRecordDecl *Other) {
  return One && Other && One->hasDefinition() && Other->hasDefinition() &&
         (declaresSameEntity(One, Other) || One->isDerivedFrom(Other) ||
          Other->isDerivedFrom(One));
}

bool localOwnLine(QualType Result, const CXXRecordDecl *Class) {
  return (Result->isPointerType() || Result->isReferenceType()) &&
         !Result->getPointeeType().isConstQualified() &&
         localSameLine(Result->getPointeeType()->getAsCXXRecordDecl(), Class);
}

std::string localBrokenWord(const CLocalOwnWord &Word, const CXXMethodDecl *Called,
                            const CEntriesCall &Of, bool &bOfFunction) {
  bOfFunction = false;
  const std::string Name =
      "'" + Word.Method->getNameAsString() + "' is " +
      (Word.bListed ? std::string("named by the options' lists as a function that keeps "
                                  "the entries")
                    : "declared " + Word.Macro.str());
  const std::string Calls = "'" + Called->getNameAsString() + "'";
  const std::optional<CLocalDeclared> Does = localDeclaredEntries(Called);
  switch (Of.Does) {
  case EEntriesCall::Removes:
    if (Does)
      return Name + ", but its object loses entries by " + Calls +
             " here, which is declared " + Does->Macro.str() +
             "; one of the two declarations is wrong (names rule N1a)";
    if (Word.bListed)
      return Name + ", but its object loses entries by " + Calls +
             " here; declare it DMibRemovesEntries (names rule N1a)";
    // (By its name.)
    bOfFunction = true;
    return "'" + Word.Method->getNameAsString() + "' is declared " + Word.Macro.str() +
           ", but the options' lists say it removes entries; a declaration and the "
           "lists must agree (a configuration error) (names rule, declarations)";
  case EEntriesCall::Adds:
    if (Word.bAdds)
      return {};
    return Name + ", but its object can get one more entry by " + Calls +
           " here; declare it DMibAddsEntry (names rule N1a)";
  case EEntriesCall::Keeps:
    return {};
  case EEntriesCall::NotListed:
  case EEntriesCall::Unsaid:
    return Name +
           ", which its callers take to keep the entries of its object, but " + Calls +
           ", which it calls on it here, isn't declared to keep entries "
           "(DMibAddsEntry, DMibGivesEntry, DMibKeepsEntries) or to remove "
           "them (DMibRemovesEntries); declare it (names rule N1a)";
  case EEntriesCall::Ends:
    return Name + ", but its object is ended here (names rule N1e)";
  case EEntriesCall::Assigns:
    return Name + ", but its object is assigned here, which replaces "
                  "its entries (names rule N1e)";
  }
  llvm_unreachable("every answer is decided above");
}

CEntriesCall localCallOnObject(const CListUse &Use,
                               const CLocalEntriesConfig &Config,
                               const ASTContext &Context) {
  CEntriesCall Of;
  const auto *Method = cast<CXXMethodDecl>(Use.Callee);
  if (isa<CXXDestructorDecl>(Method)) {
    Of.Does = EEntriesCall::Ends;
    return Of;
  }
  const bool bCollection = Use.Receiver == EListReceiver::Collection;
  // Assigned as a whole: its entries are replaced.
  if (bCollection && (Method->getOverloadedOperator() == OO_Equal ||
                      Method->isCopyAssignmentOperator() ||
                      Method->isMoveAssignmentOperator())) {
    Of.Does = EEntriesCall::Assigns;
    return Of;
  }
  Of.Effect = localEffectOf(Use, Config, Context, &Of.Conflict, &Of.ConflictText);
  // (A name of a class that has no way to a container is on no list: it contradicts none.)
  if (Of.Conflict && Use.bByDeclaration && bCollection &&
      !containerOrDerived(Method->getParent(), const_cast<ASTContext &>(Context)))
    Of.Conflict = nullptr;
  const bool bByWord = Use.bByDeclaration && !hasConstObject(Method);
  const std::optional<CLocalDeclared> Declared = localDeclaredEntries(Method);
  switch (Of.Effect.Effect) {
  case EListEffect::Removes:
  case EListEffect::MovesElements:
  case EListEffect::Consumes:
    Of.Does = EEntriesCall::Removes;
    break;
  // (Declared to keep its entries it gets none either.)
  case EListEffect::Adds:
    Of.Does = bByWord ? EEntriesCall::Adds : EEntriesCall::Keeps;
    break;
  // (`operator []` of a map adds what it doesn't find; one that is declared to give an
  // entry adds none.)
  case EListEffect::Lookup:
    Of.Does = bByWord && isLookupOperator(Method->getOverloadedOperator()) &&
                      !(Declared && Declared->Kind == "gives") &&
                      ownerKindOf(Use.Collection, Context) != EOwnerKind::Buffer
                  ? EEntriesCall::Adds
                  : EEntriesCall::Keeps;
    break;
  case EListEffect::ConstObject:
  case EListEffect::MakesValue:
  case EListEffect::ElementAccess:
  case EListEffect::Harmless:
  case EListEffect::Copies:
  case EListEffect::MakesIterator:
  case EListEffect::MakesView:
    Of.Does = EEntriesCall::Keeps;
    break;
  case EListEffect::NotListed:
    Of.Does = EEntriesCall::NotListed;
    break;
  case EListEffect::IsCollection:
  case EListEffect::GivesUnfollowed:
  case EListEffect::Virtual:
  case EListEffect::GivenCallable:
  case EListEffect::UnlinksEntry:
    Of.Does = EEntriesCall::Unsaid;
    break;
  }
  // (By their names: a container's own class. The entry lists name the class too.)
  if (bByWord && bCollection && !Declared && !Method->isStatic() &&
      !isListedContainer(Context.getCanonicalTagType(Method->getParent()), Context) &&
      !localAnnotatedContainer(Method->getParent()).first &&
      !entryListingOf(Method).bGivesEntry && !entryListingOf(Method).bAdds &&
      (Use.bOwnObject ||
       (!Use.Collection.isNull() &&
        containerOrDerived(Use.Collection->getAsCXXRecordDecl(),
                           const_cast<ASTContext &>(Context))))) {
    // (What it gives is followed as what the name would, where that keeps them.)
    if (Of.Does != EEntriesCall::Keeps && Of.Does != EEntriesCall::Adds)
      Of.Effect.Effect = EListEffect::NotListed;
    Of.Does = EEntriesCall::NotListed;
  }
  return Of;
}

CListEffect localEffectOf(const CListUse &Use, const CLocalEntriesConfig &Config,
                          const ASTContext &Context,
                          const CXXMethodDecl **Conflict,
                          std::string *ConflictText) {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Use.Callee);
  const bool bObject = Method && Use.Operand == EListOperand::Object;
  // (Neither of two words that can't both be true is credited, nor its name.)
  if (bObject && !localDeclaredEntries(Method) && localContradictsItself(Method)) {
    CListEffect Effect;
    Effect.Effect = EListEffect::NotListed;
    return Effect;
  }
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
          (isListedContainer(Use.Collection, Context) ||
           // (And of a class that is derived from a container: a function of it,
           // or of any other base, which nothing here tells what it can do.)
           (Use.bByDeclaration && !Use.Collection.isNull() &&
            (Use.bOwnObject ||
             containerOrDerived(Use.Collection->getAsCXXRecordDecl(),
                                const_cast<ASTContext &>(Context))))) &&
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
  // (Without the body, which can show that a listed name removes, `f_GetArray(_Len)`:
  // the declaration that says so is believed, and disagrees with nothing.)
  if (Use.bByDeclaration && Declared->Kind == "removes") {
    CListEffect Effect = Listed;
    Effect.Effect = EListEffect::Removes;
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
        disagreement(Method, *Declared, llvm::StringRef(Kind) == "removes");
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
  // (Of one that declares it no body tells it: a long one is dear to read, the intrusive
  // list's f_MergeSort.)
  Use.bByDeclaration = localDeclaredEntries(Method).has_value();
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
