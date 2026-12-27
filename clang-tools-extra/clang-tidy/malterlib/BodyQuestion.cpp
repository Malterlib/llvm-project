//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "BodyQuestion.h"
#include "ActorAnnotations.h"
#include "CoroutineUtils.h"
#include "FlowEngine.h"
#include "FlowRules.h"
#include "llvm/ADT/BitVector.h"

namespace clang::tidy::malterlib::flow {

bool parameterWord(const FunctionDecl *Function, unsigned iParameter,
                   llvm::StringRef Word) {
  if (!Function || iParameter >= Function->getNumParams())
    return false;
  if (firstDeclarationParameterFact(Function, iParameter, Word))
    return true;
  const auto *Method = dyn_cast<CXXMethodDecl>(Function);
  return Method && llvm::any_of(Method->overridden_methods(),
                                [&](const CXXMethodDecl *Each) {
                                  return parameterWord(Each, iParameter, Word);
                                });
}

bool CAllowedWays::allows(EBodyWay Way, const NamedDecl *To) const {
  if (llvm::is_contained(Ways, Way))
    return true;
  const auto *Parameter = dyn_cast_or_null<ParmVarDecl>(To);
  if (!Parameter)
    return false;
  if (Way == EBodyWay::OtherObject)
    return llvm::is_contained(Into, Parameter);
  const auto *Function = dyn_cast<FunctionDecl>(Parameter->getDeclContext());
  return Way == EBodyWay::Parameter && Function &&
         llvm::any_of(ParameterWords, [&](llvm::StringRef Word) {
           return parameterWord(Function, Parameter->getFunctionScopeIndex(),
                                Word);
         });
}

CBodyQuestion constParameterQuestion(const FunctionDecl *Function,
                                     const ParmVarDecl *Parameter) {
  CBodyQuestion Question;
  Question.Subject.Of = Parameter;
  // (What a parameter declared DMibStaticStorage designates has static storage
  // and never ends: wherever it is kept, or returned, it is no lifetime
  // question. Of an array of pointers declared so, that is what its elements
  // point to, not the array.)
  if (staticStorageOfDeclaration(Parameter))
    Question.Allowed.Ways = {EBodyWay::Result,     EBodyWay::ResultObject,
                             EBodyWay::Parameter,
                             EBodyWay::ThisObject, EBodyWay::OtherObject,
                             EBodyWay::Static,     EBodyWay::Thrown};
  else if (returnedAsDeclared(Function, Parameter))
    Question.Allowed.Ways = {EBodyWay::Result, EBodyWay::ResultObject};
  return Question;
}

bool constObjectSubject(const FunctionDecl *Function) {
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Function);
  if (!Method || !Method->isUserProvided() || Method->isDeleted() ||
      Method->getParent()->isLambda())
    return false;
  if (Method->isExplicitObjectMemberFunction())
    return Method->getNumParams() &&
           carries(Method->getParamDecl(0), EAnnotation::KeepsArgument);
  return Method->isImplicitObjectMemberFunction() && Method->isConst();
}

CBodyQuestion objectQuestion(const CXXMethodDecl *Method) {
  CBodyQuestion Question;
  Question.Subject.What = CBodySubject::EWhat::Object;
  const bool bExplicit =
      Method->isExplicitObjectMemberFunction() && Method->getNumParams();
  Question.Subject.Of =
      bExplicit ? static_cast<const ValueDecl *>(Method->getParamDecl(0))
                : Method;
  Question.Allowed.Ways = {EBodyWay::ThisObject};
  if (bExplicit ? resultDesignatesParameter(Method, 0)
                : resultDesignatesObject(Method))
    Question.Allowed.Ways.append({EBodyWay::Result, EBodyWay::ResultObject});
  return Question;
}

CBodyQuestion onlyComparedQuestion(const FunctionDecl *Function,
                                   unsigned iParameter) {
  CBodyQuestion Question;
  Question.Subject.Of = Function->getParamDecl(iParameter);
  Question.Allowed.ParameterWords = {AnnotationOnlyCompared};
  Question.Allowed.bToGivenFunction = true;
  if (resultDesignatesParameter(Function, iParameter))
    Question.Allowed.Ways = {EBodyWay::Result, EBodyWay::ResultObject};
  return Question;
}

CBodyQuestion comparerQuestion(const FunctionDecl *Function,
                               unsigned iParameter) {
  CBodyQuestion Question = onlyComparedQuestion(Function, iParameter);
  Question.Allowed.Ways = {EBodyWay::Result, EBodyWay::ResultObject};
  return Question;
}

CBodyQuestion linkedBesideQuestion(const FunctionDecl *Function,
                                   unsigned iParameter) {
  CBodyQuestion Question;
  const ParmVarDecl *Parameter = Function->getParamDecl(iParameter);
  Question.Subject.Of = Parameter;
  Question.Allowed.ParameterWords = {AnnotationLinkedBeside,
                                     AnnotationOnlyCompared};
  if (resultDesignatesParameter(Function, iParameter))
    Question.Allowed.Ways = {EBodyWay::Result, EBodyWay::ResultObject};
  for (unsigned i = 0; i < Function->getNumParams(); ++i)
    if (i == iParameter || unlinksEntryParameter(Function, i))
      Question.Allowed.Into.push_back(Function->getParamDecl(i));
  const auto *Method = dyn_cast<CXXMethodDecl>(Function);
  const CXXRecordDecl *Link = Parameter->getType()->getPointeeCXXRecordDecl();
  if (Method && Link &&
      declaresSameEntity(Method->getParent(), Link))
    Question.Allowed.Ways.push_back(EBodyWay::ThisObject);
  return Question;
}

CBodyQuestion capturesQuestion(const CXXMethodDecl *Operator) {
  CBodyQuestion Question;
  Question.Subject.What = CBodySubject::EWhat::Captures;
  Question.Subject.Of = Operator;
  Question.Subject.bContent = true;
  return Question;
}

CBodyQuestion contentWithinQuestion(const CXXMethodDecl *Method) {
  CBodyQuestion Question;
  Question.Subject.What = CBodySubject::EWhat::Object;
  Question.Subject.Of = Method;
  Question.Subject.bContent = true;
  Question.Allowed.Ways = {EBodyWay::ThisObject};
  return Question;
}

CBodyQuestion contentIntoResultQuestion(const FunctionDecl *Function,
                                        unsigned iParameter) {
  CBodyQuestion Question;
  Question.Subject.Of = Function->getParamDecl(iParameter);
  Question.Subject.bContent = true;
  Question.Allowed.Ways = {EBodyWay::ResultObject};
  return Question;
}

/// Whether a value of \p Type is a number, which refers to nothing.
static bool isNumber(QualType Type) {
  if (Type.isNull())
    return false;
  if (const auto *Atomic = Type->getAs<AtomicType>())
    Type = Atomic->getValueType();
  return Type->isArithmeticType() || Type->isEnumeralType();
}

/// Whether \p Method, of a class that keeps its content within, puts what it is
/// given into the object, as a constructor or an assignment does: that is
/// content too, and its own body is held to it.
static bool putsWhatItIsGiven(const CXXMethodDecl *Method) {
  return isa<CXXConstructorDecl>(Method) ||
         Method->getOverloadedOperator() == OO_Equal;
}

/// Whether no code that is written in the class \p Class, a definition, runs
/// for an object of it or is given one: it has no function but those that the
/// compiler makes, whether it is only declared or defined here, and no friend
/// function, and its members' initializers are constants. Not of its members'
/// and its bases' classes.
static bool noWrittenCode(const CXXRecordDecl *Class, ASTContext &Context) {
  if (Class->isLambda())
    return false;
  for (const Decl *Each : Class->decls()) {
    if (const auto *Friend = dyn_cast<FriendDecl>(Each))
      Each = Friend->getFriendDecl();
    if (!Each)
      continue;
    if (const FunctionDecl *Function = Each->getAsFunction()) {
      if (!Function->isImplicit() && !Function->isDefaulted() &&
          !Function->isDeleted())
        return false;
    } else if (const auto *Field = dyn_cast<FieldDecl>(Each);
               Field && Field->hasInClassInitializer()) {
      const Expr *Given = Field->getInClassInitializer();
      if (!Given || Given->isValueDependent() || !Given->isEvaluatable(Context))
        return false;
    }
  }
  return true;
}

bool holdsOnlyWithin(const CXXRecordDecl *Class,
                     llvm::function_ref<bool(const CXXRecordDecl *)> OfContent,
                     ASTContext &Context) {
  llvm::SmallVector<const CXXRecordDecl *, 4> Work{Class};
  llvm::SmallPtrSet<const CXXRecordDecl *, 4> Seen;
  auto Holds = [&](QualType Type) {
    Type = Context.getBaseElementType(Type);
    if (const auto *Atomic = Type->getAs<AtomicType>())
      Type = Atomic->getValueType();
    const CXXRecordDecl *Of = Type->getAsCXXRecordDecl();
    if (!Of)
      return !canReferBack(Type, Context);
    if (!Of->hasDefinition())
      return false;
    if (OfContent(Of))
      return true;
    // (What its type can refer to says only what it holds: a function of a base
    // or of a member has the object around it by a cast of its own address.)
    Of = Of->getDefinition();
    Work.push_back(Of);
    return (keepsContentWithin(Of) && endRunsContent(Of)) ||
           (noWrittenCode(Of, Context) &&
            (!Of->isUnion() || !canReferBack(Type, Context)));
  };
  while (!Work.empty()) {
    const CXXRecordDecl *At = Work.pop_back_val()->getDefinition();
    if (!At)
      return false;
    if (!Seen.insert(At).second)
      continue;
    for (const CXXBaseSpecifier &Base : At->bases())
      if (!Holds(Base.getType()))
        return false;
    for (const FieldDecl *Field : At->fields())
      if (!Holds(Field->getType()))
        return false;
  }
  return true;
}

/// Whether \p Place is in the object its root is, and not reached through a
/// pointer, a reference or a member of a union.
static bool heldByRoot(const CPlace &Place) {
  return llvm::all_of(Place.Path, [](const CStep &Step) {
    switch (Step.Kind) {
    case EStep::Field: {
      const auto *Field = dyn_cast_or_null<FieldDecl>(Step.Declaration);
      return Field && !Field->getType()->isReferenceType() &&
             !Field->getParent()->isUnion();
    }
    case EStep::Base:
    case EStep::Element:
      return true;
    case EStep::Deref:
    case EStep::Any:
      return false;
    }
    llvm_unreachable("a step");
  });
}

/// Whether \p Place is the member \p Field of the object the function is called
/// on, or that as an object of a base, whose function is called on it.
static bool isOwnMember(const CPlace &Place, const FieldDecl *Field) {
  return Place.Root == ERoot::This && !Place.Path.empty() &&
         Place.Path[0].Kind == EStep::Field &&
         Place.Path[0].Declaration == Field &&
         llvm::all_of(llvm::drop_begin(Place.Path), [](const CStep &Step) {
           return Step.Kind == EStep::Base;
         });
}

namespace {

/// The registers of a body and what defines each.
class CDefined {
public:
  explicit CDefined(const CFunctionIR &IR) {
    for (const CBlock &Block : IR.Blocks)
      for (const CInstruction &Each : Block.Instructions)
        if (Each.Result)
          Of[Each.Result].push_back(&Each);
  }
  llvm::ArrayRef<const CInstruction *> all(unsigned Register) const {
    const auto Found = Of.find(Register);
    if (Found == Of.end())
      return {};
    return Found->second;
  }
  /// The one instruction that gives \p Operand, a register; null of any other.
  const CInstruction *one(const COperand &Operand) const {
    if (Operand.Kind != EOperand::Register)
      return nullptr;
    const auto Made = all(Operand.Id);
    return Made.size() == 1 ? Made.front() : nullptr;
  }

private:
  llvm::DenseMap<unsigned, llvm::SmallVector<const CInstruction *, 1>> Of;
};

/// One body that is asked where a content goes (contentLeaves).
class CContent {
public:
  /// \p bGiven: whether what the parameters are given is content too.
  CContent(const CFunctionIR &IR, const CBodyQuestion &Question,
           ASTContext &Context, CTypeSummary *Types, bool bGiven = false)
      : IR(IR), Question(Question), Context(Context), Contracts(Types),
        Defined(IR), What(Question.Subject.What), bGiven(bGiven) {
    // (A constructor or an assignment puts what it is given into the object:
    // that is held to it as what is held already.)
    if (const auto *Method =
            dyn_cast_or_null<CXXMethodDecl>(Question.Subject.Of);
        Method && What == CBodySubject::EWhat::Object)
      this->bGiven = bGiven || putsWhatItIsGiven(Method);
  }

  void leaves(llvm::SmallVectorImpl<CLeaving> &Out) const {
    for (const CBlock &Block : IR.Blocks)
      for (const CInstruction &Each : Block.Instructions) {
        unsigned iOperand = 0;
        std::optional<CLeaving> Leaving = leaving(Each, iOperand);
        if (!Leaving)
          continue;
        Leaving->Of = Question.Subject.Of;
        Leaving->At = iOperand < Each.OperandSources.size()
                          ? Each.OperandSources[iOperand]
                          : nullptr;
        if (!Leaving->At)
          Leaving->At = Each.Source;
        Leaving->Anchor = Each.Anchor;
        Out.push_back(*Leaving);
      }
  }

  /// Whether \p Instruction puts something of the content into the object the
  /// function is called on.
  bool putsIntoObject(const CInstruction &Instruction) const {
    const bool bOperator =
        Instruction.Op == EOp::Call && assigns(Instruction.Declaration) &&
        !Instruction.Operands.empty();
    if (Instruction.Op != EOp::Store && Instruction.Op != EOp::Construct &&
        !bOperator)
      return false;
    const COperand &Into =
        bOperator ? Instruction.Operands[0] : Instruction.Target;
    if (Into.Kind != EOperand::Place && Into.Kind != EOperand::Address)
      return false;
    const CPlace &Place = IR.Places[Into.Id];
    // (All of it, by another constructor or an assignment of the class: that is
    // asked itself.)
    return Place.Root == ERoot::This && !Place.Path.empty() &&
           llvm::any_of(llvm::drop_begin(Instruction.Operands, bOperator),
                        [&](const COperand &Each) { return content(Each); });
  }

private:
  const CFunctionIR &IR;
  const CBodyQuestion &Question;
  ASTContext &Context;
  CDefaultContracts Contracts;
  CDefined Defined;
  CBodySubject::EWhat What;
  /// Whether what the parameters are given is content too.
  bool bGiven;
  /// Of each register, whether something else is done with it than to compare it
  /// (onlyCompared); worked out when it is first asked.
  mutable std::optional<llvm::BitVector> UsedElsewhere;

  bool ofCaptures() const { return What == CBodySubject::EWhat::Captures; }

  /// The type of what \p Operand names or gives; null where it isn't told.
  QualType typeOf(const COperand &Operand) const {
    switch (Operand.Kind) {
    case EOperand::Place:
    case EOperand::Address:
    case EOperand::Object:
      return placeTypeOf(IR.Places[Operand.Id], IR, Context);
    case EOperand::Register: {
      const auto Made = Defined.all(Operand.Id);
      return Made.empty() ? QualType() : typeMade(*Made.front());
    }
    case EOperand::None:
    case EOperand::Null:
    case EOperand::Function:
    case EOperand::Number:
    case EOperand::Unknown:
      return {};
    }
    llvm_unreachable("an operand");
  }

  /// The type of what \p Made gives, or of the place it names: by what it reads
  /// or steps to. The expression it was lowered from can be one that does more:
  /// a bit cast to a number, which loads a pointer first, or an atomic that
  /// gives a `bool`.
  QualType typeMade(const CInstruction &Made) const {
    const auto *Source = dyn_cast_or_null<Expr>(Made.Source);
    const QualType Written = Source ? Source->getType() : QualType();
    auto To = [&](QualType Pointed) {
      return Pointed.isNull()
                 ? Pointed
                 : Context.getPointerType(Pointed.getNonReferenceType());
    };
    switch (Made.Op) {
    case EOp::Load:
      return typeOf(Made.Target);
    case EOp::Deref: {
      const QualType Type = typeOf(Made.Target);
      return !Type.isNull() &&
                     (Type->isPointerType() || Type->isReferenceType())
                 ? Type->getPointeeType()
                 : QualType();
    }
    case EOp::Element: {
      const QualType Type = typeOf(Made.Target);
      const ArrayType *Array =
          Type.isNull() ? nullptr
                        : Context.getAsArrayType(Type.getNonReferenceType());
      return Array ? Array->getElementType() : QualType();
    }
    case EOp::Field:
      if (const auto *Member = dyn_cast_or_null<ValueDecl>(Made.Declaration))
        return Member->getType();
      return {};
    case EOp::Base:
      if (const auto *Base = dyn_cast_or_null<CXXRecordDecl>(Made.Declaration))
        return Context.getCanonicalTagType(Base);
      return {};
    case EOp::Addr:
      return To(typeOf(Made.Target));
    case EOp::Pointer:
      if (static_cast<EPointer>(Made.Kind) == EPointer::ToInt)
        return Written;
      if (!Made.Type.isNull())
        return To(Made.Type);
      if (isa_and_nonnull<CastExpr>(Source) && Source->isGLValue())
        return To(Written);
      return !Written.isNull() && Written->isPointerType() ? Written
                                                           : QualType();
    case EOp::PtrAdd:
      if (isa_and_nonnull<ArraySubscriptExpr>(Source))
        return To(Written);
      return !Written.isNull() && Written->isPointerType() ? Written
                                                           : QualType();
    case EOp::Call:
      if (const auto *Callee = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
          Callee && !callNotNamed(static_cast<ECall>(Made.Kind)))
        return Callee->getReturnType().getNonReferenceType();
      return Written;
    case EOp::Move:
      // (Of each arm of a conditional: the register is the conditional's.)
      if (const auto *Whole =
              Made.Result < IR.RegisterSources.size()
                  ? dyn_cast_or_null<Expr>(IR.RegisterSources[Made.Result])
                  : nullptr)
        return Whole->getType();
      return {};
    // What these give is what the expression gives.
    case EOp::Compute:
    case EOp::MkClosure:
    case EOp::Suspend:
    case EOp::Default:
    case EOp::Unknown:
      return Written;
    case EOp::Store:
    case EOp::Construct:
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
      return {};
    }
    llvm_unreachable("an operation");
  }

  /// Whether \p Operand is the value of a number, not where one is.
  bool number(const COperand &Operand) const {
    if (Operand.Kind == EOperand::Number)
      return true;
    return Operand.Kind == EOperand::Register &&
           Operand.Id < IR.RegisterPlaces.size() &&
           !IR.RegisterPlaces[Operand.Id] && isNumber(typeOf(Operand));
  }

  /// Whether \p Id is storage of this body that holds the content no longer than
  /// the body runs, and whose end does nothing with it.
  bool ownStorage(unsigned Id) const {
    const CPlace &Place = IR.Places[Id];
    if (!heldByRoot(Place))
      return false;
    QualType Type;
    if (Place.Root == ERoot::Local) {
      const auto *Variable = dyn_cast_or_null<VarDecl>(Place.anchorDecl());
      if (!Variable || !Variable->hasLocalStorage())
        return false;
      Type = Variable->getType();
      // (What a reference is bound to is a value of it.)
      if (Type->isReferenceType())
        return Place.Path.empty();
    } else if (Place.Root == ERoot::Temporary)
      Type = Place.Type;
    if (Type.isNull())
      return false;
    const CXXRecordDecl *Class =
        Context.getBaseElementType(Type)->getAsCXXRecordDecl();
    return !Class ||
           (Class->hasDefinition() && Class->hasTrivialDestructor()) ||
           !canReferBack(Type, Context) ||
           (!ofCaptures() && keepsContentWithin(Class) &&
            (ofContent(Class) ||
             holdsOnlyWithin(
                 Class, [&](const CXXRecordDecl *Of) { return ofContent(Of); },
                 Context)));
  }

  /// Whether what a body of a holder does with an object of \p Class is told
  /// without asking its members: it is the holder's class, which who relies on
  /// it asks (holdsOnlyWithin), or what is asked about is held as such an
  /// object.
  bool ofContent(const CXXRecordDecl *Class) const {
    auto Is = [&](QualType Type) {
      return declaresSameEntity(
          Context.getBaseElementType(Type.getNonReferenceType())
              ->getAsCXXRecordDecl(),
          Class);
    };
    const auto *Function = dyn_cast_or_null<FunctionDecl>(IR.Owner);
    if (What == CBodySubject::EWhat::Parameter)
      return Is(Question.Subject.Of->getType()) ||
             (Function && Is(Function->getReturnType()));
    const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Function);
    return Method && (declaresSameEntity(Method->getParent(), Class) ||
                      llvm::any_of(Method->getParent()->fields(),
                                   [&](const FieldDecl *Field) {
                                     return Is(Field->getType());
                                   }));
  }

  /// Whether the function \p Method, a copy or a move into an object at \p Into
  /// where the content may be, puts it only there. Of a member of the object or
  /// of the result, who relies on the holder asks what class it is of
  /// (holdsOnlyWithin); any other class says nothing of its copies.
  bool copiesOnly(const CXXMethodDecl *Method, const COperand &Into) const {
    if (Method->isTrivial())
      return true;
    const CPlace &Place = IR.Places[Into.Id];
    return !ofCaptures() &&
           (Place.Root == ERoot::This || Place.Root == ERoot::ReturnSlot ||
            keepsContentWithin(Method->getParent()) ||
            ofContent(Method->getParent()));
  }

  /// Whether the content may be put at \p Operand.
  bool allowed(const COperand &Operand) const {
    if (Operand.Kind != EOperand::Place && Operand.Kind != EOperand::Object &&
        Operand.Kind != EOperand::Address)
      return false;
    const CPlace &Place = IR.Places[Operand.Id];
    if (!heldByRoot(Place))
      return false;
    if ((Place.Root == ERoot::This &&
         Question.Allowed.allows(EBodyWay::ThisObject, nullptr)) ||
        (Place.Root == ERoot::ReturnSlot &&
         Question.Allowed.allows(EBodyWay::ResultObject, nullptr)))
      return true;
    return ownStorage(Operand.Id);
  }

  bool contentPlace(const COperand &Operand) const {
    const CPlace &Place = IR.Places[Operand.Id];
    switch (Place.Root) {
    case ERoot::StaticLiteral:
      return false;
    case ERoot::Global:
    case ERoot::ThreadLocal:
      return ofCaptures();
    case ERoot::This:
      return What != CBodySubject::EWhat::Parameter;
    case ERoot::ParamReferent:
      return givenContent(Place);
    case ERoot::Local:
      if (const auto *Variable = dyn_cast_or_null<VarDecl>(Place.anchorDecl()))
        if (isa<ParmVarDecl>(Variable) || !Variable->hasLocalStorage())
          return isa<ParmVarDecl>(Variable) ? givenContent(Place)
                                            : ofCaptures();
      [[fallthrough]];
    case ERoot::Temporary:
    case ERoot::Heap:
    case ERoot::Exception:
    case ERoot::ReturnSlot: {
      // (A local that can refer to nothing holds none of it.)
      const QualType Type = typeOf(Operand);
      return ofCaptures() || Type.isNull() || canReferBack(Type, Context);
    }
    case ERoot::Captured:
    case ERoot::Synthetic:
    case ERoot::MakerObject:
      return true;
    }
    llvm_unreachable("a root");
  }

  bool givenContent(const CPlace &Place) const {
    switch (What) {
    case CBodySubject::EWhat::Captures:
      return true;
    case CBodySubject::EWhat::Parameter:
      return Place.anchorDecl() == Question.Subject.Of;
    case CBodySubject::EWhat::Object:
      return bGiven;
    case CBodySubject::EWhat::Member:
    case CBodySubject::EWhat::BehindMembers:
      return true;
    }
    llvm_unreachable("a subject");
  }

  /// Whether \p Operand can be, hold or lead to something of the content. What
  /// a closure's body names is taken for it, whatever it is, but for a number's
  /// value and a literal.
  bool content(const COperand &Operand) const {
    llvm::SmallVector<COperand, 4> Work{Operand};
    llvm::DenseSet<unsigned> Seen;
    while (!Work.empty()) {
      const COperand At = Work.pop_back_val();
      switch (At.Kind) {
      case EOperand::None:
      case EOperand::Null:
      case EOperand::Number:
      case EOperand::Function:
        continue;
      case EOperand::Unknown:
        return true;
      case EOperand::Place:
      case EOperand::Address:
      case EOperand::Object:
        if (contentPlace(At))
          return true;
        continue;
      case EOperand::Register:
        break;
      }
      if (number(At) || !Seen.insert(At.Id).second)
        continue;
      const auto Made = Defined.all(At.Id);
      if (ofCaptures() || Made.empty())
        return true;
      for (const CInstruction *Each : Made)
        switch (Each->Op) {
        case EOp::Load:
        case EOp::Field:
        case EOp::Base:
        case EOp::Element:
        case EOp::Deref:
        case EOp::Addr:
          Work.push_back(Each->Target);
          break;
        case EOp::Default:
          // (A default argument names nothing of the body that uses it. A default
          // member initializer is given its object.)
          Work.append(Each->Operands.begin(), Each->Operands.end());
          break;
        case EOp::PtrAdd:
        case EOp::Pointer:
        case EOp::Move:
          Work.append(Each->Operands.begin(), Each->Operands.end());
          if (Each->Operands.empty())
            Work.push_back(Each->Target);
          break;
        case EOp::Call:
          // (What any other function gives can be anything.)
          if (const COperand *Given = givenBack(*Each)) {
            Work.push_back(*Given);
            break;
          }
          return true;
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
        case EOp::Point:
        case EOp::Unknown:
          return true;
        }
    }
    return false;
  }

  /// The argument that the call \p Made gives back as it is, a move or a forward
  /// by its declaration; null of any other.
  const COperand *givenBack(const CInstruction &Made) const {
    const auto *Callee = dyn_cast_or_null<FunctionDecl>(Made.Declaration);
    if (Made.Op != EOp::Call || !Callee ||
        callNotNamed(static_cast<ECall>(Made.Kind)))
      return nullptr;
    const CCallContract Contract = Contracts.contractOf(
        Callee, Made.Operands.size(), ECallForm::Call);
    return Contract.bResolved && Contract.Result == EResult::Argument &&
                   Contract.ResultArgument < Made.Operands.size()
               ? &Made.Operands[Contract.ResultArgument]
               : nullptr;
  }

  static bool assigns(const Decl *Callee) {
    const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
    return Method && (Method->isCopyAssignmentOperator() ||
                      Method->isMoveAssignmentOperator());
  }

  /// Whether \p Instruction names a member of a union anywhere: what is put into
  /// one is read out of another.
  bool namesUnion(const CInstruction &Instruction) const {
    auto InUnion = [&](const COperand &Operand) {
      return (Operand.Kind == EOperand::Place ||
              Operand.Kind == EOperand::Address ||
              Operand.Kind == EOperand::Object) &&
             llvm::any_of(IR.Places[Operand.Id].Path, [](const CStep &Step) {
               const auto *Field = dyn_cast_or_null<FieldDecl>(Step.Declaration);
               return Field && Field->getParent()->isUnion();
             });
    };
    const auto *Field = Instruction.Op == EOp::Field
                            ? dyn_cast_or_null<FieldDecl>(Instruction.Declaration)
                            : nullptr;
    return (Field && Field->getParent()->isUnion()) ||
           InUnion(Instruction.Target) || InUnion(Instruction.Callee) ||
           llvm::any_of(Instruction.Operands, InUnion);
  }

  /// Where something is put that is stored or made at \p Into.
  CLeaving putInto(const COperand &Into) const {
    if (Into.Kind != EOperand::Place && Into.Kind != EOperand::Object &&
        Into.Kind != EOperand::Address)
      return {EBodyWay::OtherObject};
    const CPlace &Place = IR.Places[Into.Id];
    const auto *Root = dyn_cast_or_null<NamedDecl>(Place.anchorDecl());
    switch (Place.Root) {
    case ERoot::Global:
    case ERoot::ThreadLocal:
    case ERoot::StaticLiteral:
    case ERoot::Synthetic:
      return {EBodyWay::Static, Root};
    case ERoot::Local:
      if (const auto *Variable = dyn_cast_or_null<VarDecl>(Root);
          Variable && !Variable->hasLocalStorage())
        return {EBodyWay::Static, Root};
      return {EBodyWay::Untold};
    case ERoot::Captured:
    case ERoot::ParamReferent:
      return {EBodyWay::OtherObject, Root};
    case ERoot::ReturnSlot:
      return {EBodyWay::ResultObject};
    case ERoot::Exception:
      return {EBodyWay::Thrown};
    case ERoot::Temporary:
      return {EBodyWay::Untold};
    case ERoot::This:
    case ERoot::Heap:
    case ERoot::MakerObject:
      return {EBodyWay::OtherObject};
    }
    llvm_unreachable("a root");
  }

  /// That operand \p iOperand of \p Instruction, a call or a construction, is
  /// given to its parameter.
  static CLeaving givenTo(const CInstruction &Instruction, unsigned iOperand) {
    const auto *Callee =
        dyn_cast_or_null<FunctionDecl>(Instruction.Declaration);
    const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Callee);
    const unsigned Offset = Instruction.Op == EOp::Call && Method &&
                                    Method->isImplicitObjectMemberFunction()
                                ? 1
                                : 0;
    // (As the object of a member function.)
    if (iOperand < Offset)
      return {EBodyWay::Parameter, Callee};
    return {EBodyWay::Parameter,
            Callee && iOperand - Offset < Callee->getNumParams()
                ? Callee->getParamDecl(iOperand - Offset)
                : nullptr};
  }

  /// Whether the pointer that \p Made gives, one conversion of another, is only
  /// compared: every use of it is an operand of a comparison or of a test, or of a
  /// conversion that is, to a base, to a derived class, to const or to other bytes.
  /// Nothing is read or written through it, and it isn't put anywhere.
  bool onlyCompared(const CInstruction &Made) const {
    if (!UsedElsewhere) {
      UsedElsewhere.emplace(IR.RegisterPlaces.size());
      std::vector<llvm::SmallVector<unsigned, 1>> From(
          IR.RegisterPlaces.size());
      llvm::SmallVector<unsigned, 16> Work;
      auto Use = [&](const COperand &Operand) {
        if (Operand.Kind == EOperand::Register &&
            Operand.Id < UsedElsewhere->size() && !(*UsedElsewhere)[Operand.Id]) {
          UsedElsewhere->set(Operand.Id);
          Work.push_back(Operand.Id);
        }
      };
      for (const CBlock &Block : IR.Blocks) {
        Use(Block.Condition);
        for (const CInstruction &Each : Block.Instructions) {
          Use(Each.Target);
          Use(Each.Callee);
          if (Each.Op == EOp::Compute &&
              static_cast<ECompute>(Each.Kind) != ECompute::Other)
            continue;
          if (convertsPointer(Each)) {
            if (Each.Operands[0].Kind == EOperand::Register &&
                Each.Result < From.size())
              From[Each.Result].push_back(Each.Operands[0].Id);
            continue;
          }
          llvm::for_each(Each.Operands, Use);
        }
      }
      for (const CDiscard &Binding : IR.Bindings)
        Use(Binding.Value);
      while (!Work.empty())
        for (const unsigned Id : From[Work.pop_back_val()])
          Use({EOperand::Register, Id});
    }
    return convertsPointer(Made) && Made.Result < UsedElsewhere->size() &&
           !(*UsedElsewhere)[Made.Result];
  }

  /// Whether \p Made gives the value of a pointer as one of another type, by a
  /// conversion that changes no const and makes no number of it.
  bool convertsPointer(const CInstruction &Made) const {
    if (Made.Op != EOp::Pointer || Made.Operands.size() != 1 || !Made.Result ||
        Made.Result >= IR.RegisterPlaces.size() || IR.RegisterPlaces[Made.Result])
      return false;
    switch (static_cast<EPointer>(Made.Kind)) {
    case EPointer::Base:
    case EPointer::Derived:
    case EPointer::Const:
    case EPointer::Bits:
      return true;
    case EPointer::Unconst:
    case EPointer::FromInt:
    case EPointer::ToInt:
    case EPointer::Dynamic:
    case EPointer::OrNull:
      return false;
    }
    llvm_unreachable("a conversion");
  }

  /// The first operand of \p Instruction from \p First on that is content.
  std::optional<unsigned> firstContent(const CInstruction &Instruction,
                                       unsigned First = 0) const {
    for (unsigned i = First; i < Instruction.Operands.size(); ++i)
      if (content(Instruction.Operands[i]))
        return i;
    return std::nullopt;
  }

  /// Whether \p Operand is a member that the object holds, itself.
  bool ownMember(const COperand &Operand) const {
    if (Operand.Kind != EOperand::Place && Operand.Kind != EOperand::Address)
      return false;
    const CPlace &Place = IR.Places[Operand.Id];
    return Place.Root == ERoot::This && !Place.Path.empty() &&
           heldByRoot(Place);
  }

  /// The place that \p Object, the object of a call, is, also where a const
  /// function is called on it, so that its address is made one to const first.
  COperand objectOf(const COperand &Object) const {
    const CInstruction *Made = Defined.one(Object);
    if (!Made || Made->Op != EOp::Deref)
      return Object;
    COperand At = Made->Target;
    while ((Made = Defined.one(At)) && Made->Op == EOp::Pointer &&
           static_cast<EPointer>(Made->Kind) == EPointer::Const)
      At = Made->Operands[0];
    return At.Kind == EOperand::Address ? COperand{EOperand::Place, At.Id}
                                        : Object;
  }

  /// Whether \p Instruction, a call in a member function, runs what the object
  /// holds, calls another member function of its class on it, or replaces what
  /// a member of it holds. What is called is held to the same for its object
  /// alone, so what it is given besides is no content: neither of the object
  /// nor, in a constructor or an assignment, of what that was given. An
  /// assignment of the class is held to it for what it is given too.
  bool usesWithin(const CInstruction &Instruction, unsigned &iOperand) const {
    if (What != CBodySubject::EWhat::Object)
      return false;
    unsigned First = 0;
    const auto *Method =
        dyn_cast_or_null<CXXMethodDecl>(Instruction.Declaration);
    if (static_cast<ECall>(Instruction.Kind) == ECall::Indirect) {
      // (The value of a pointer to a function that is a member.)
      COperand Called = Instruction.Callee;
      for (int Depth = 0; Depth < 8; ++Depth) {
        const CInstruction *Made = Defined.one(Called);
        if (!Made || (Made->Op != EOp::Load && Made->Op != EOp::Deref &&
                      Made->Op != EOp::Addr))
          break;
        Called = Made->Target;
      }
      if (!ownMember(Called))
        return false;
    } else {
      if (!Method || !Method->isImplicitObjectMemberFunction() ||
          Instruction.Operands.empty())
        return false;
      First = 1;
      const COperand Object = objectOf(Instruction.Operands[0]);
      const bool bWhole =
          (Object.Kind == EOperand::Place ||
           Object.Kind == EOperand::Address) &&
          IR.Places[Object.Id].Root == ERoot::This &&
          IR.Places[Object.Id].Path.empty();
      const auto *Own = cast<CXXMethodDecl>(Question.Subject.Of);
      const bool bOwn =
          bWhole && declaresSameEntity(Method->getParent(), Own->getParent());
      // (A function of a base is called on the object, not on what that holds,
      // but where the base is a closure: that is held as it is.)
      const bool bHeld =
          ownMember(Object) &&
          (keepsContentWithin(Method->getParent()) ||
           Method->getParent()->isLambda() ||
           llvm::any_of(IR.Places[Object.Id].Path, [](const CStep &Step) {
             return Step.Kind == EStep::Field;
           }));
      if (!bOwn && !(bHeld && (Method->getOverloadedOperator() == OO_Call ||
                               (replacesHeldValueDeclared(Method) &&
                                (Method->getReturnType()->isVoidType() ||
                                 isNumber(Method->getReturnType()))))))
        return false;
      if (bOwn && putsWhatItIsGiven(Method))
        return true;
    }
    if (const auto Given = firstContent(Instruction, First)) {
      iOperand = *Given;
      return false;
    }
    return true;
  }

  /// Whether \p Instruction calls a function whose result keeps its content
  /// within itself, puts that result where the content may be, and gives
  /// something of the content only to parameters declared to be copied into the
  /// result: the function's own body is held to that.
  bool madeHolder(const CInstruction &Instruction) const {
    const auto *Callee =
        dyn_cast_or_null<FunctionDecl>(Instruction.Declaration);
    if (ofCaptures() || !Callee ||
        static_cast<ECall>(Instruction.Kind) != ECall::Direct ||
        !keepsContentWithin(Callee->getReturnType()->getAsCXXRecordDecl()) ||
        !allowed(Instruction.Target))
      return false;
    const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
    const unsigned Offset =
        Method && Method->isImplicitObjectMemberFunction() ? 1 : 0;
    for (unsigned i = 0; i < Instruction.Operands.size(); ++i)
      if (content(Instruction.Operands[i]) &&
          (i < Offset || !resultHoldsCopyOfParameter(Callee, i - Offset) ||
           keepsArgument(Callee, i - Offset)))
        return false;
    return true;
  }

  std::optional<CLeaving> call(const CInstruction &Instruction,
                               unsigned &iOperand) const {
    // (The end of an object: nothing reads it after that.)
    if (isa_and_nonnull<CXXDestructorDecl>(Instruction.Declaration) ||
        givenBack(Instruction))
      return std::nullopt;
    if (Instruction.BoundTarget && ofCaptures())
      return CLeaving{EBodyWay::Untold};
    iOperand = 0;
    if (usesWithin(Instruction, iOperand) || madeHolder(Instruction))
      return std::nullopt;
    // An assignment puts what it is given into what it is called on.
    const auto *Method =
        dyn_cast_or_null<CXXMethodDecl>(Instruction.Declaration);
    if (assigns(Method) && Method->isImplicitObjectMemberFunction() &&
        !Instruction.Operands.empty() && allowed(Instruction.Operands[0]) &&
        copiesOnly(Method, Instruction.Operands[0]))
      return std::nullopt;
    if (!iOperand) {
      if (const auto Given = firstContent(Instruction))
        iOperand = *Given;
      else if (!ofCaptures())
        return std::nullopt;
      else {
        // (A function that is given numbers alone. What it gives that can refer
        // to something is told of nowhere.)
        const QualType Gives = typeOf(Instruction.Target);
        if (static_cast<ECall>(Instruction.Kind) == ECall::Direct &&
            Instruction.Declaration &&
            (Instruction.Target.Kind == EOperand::None ||
             (Instruction.Target.Kind == EOperand::Place && !Gives.isNull() &&
              !canReferBack(Gives, Context) &&
              ownStorage(Instruction.Target.Id))))
          return std::nullopt;
        return CLeaving{EBodyWay::Untold};
      }
    }
    return givenTo(Instruction, iOperand);
  }

  std::optional<CLeaving> construction(const CInstruction &Instruction,
                                       unsigned &iOperand) const {
    const auto *Constructor =
        dyn_cast_or_null<CXXConstructorDecl>(Instruction.Declaration);
    const auto Given = firstContent(Instruction);
    if (!Given) {
      if (!ofCaptures())
        return std::nullopt;
      // (A constructor that is written has the object's address.)
      const QualType Type = typeOf(Instruction.Target);
      if (Constructor && allowed(Instruction.Target) && !Type.isNull() &&
          (Constructor->isTrivial() || !canReferBack(Type, Context)))
        return std::nullopt;
      return putInto(Instruction.Target);
    }
    iOperand = *Given;
    if (!allowed(Instruction.Target))
      return putInto(Instruction.Target);
    if (Constructor &&
        (Constructor->isCopyOrMoveConstructor()
             ? copiesOnly(Constructor, Instruction.Target)
             : !ofCaptures() && keepsContentWithin(Constructor->getParent())))
      return std::nullopt;
    return givenTo(Instruction, iOperand);
  }

  /// How something of the content leaves at \p Instruction, by its operand
  /// \p iOperand; none where it is shown to stay.
  std::optional<CLeaving> leaving(const CInstruction &Instruction,
                                  unsigned &iOperand) const {
    if (namesUnion(Instruction))
      return CLeaving{EBodyWay::Untold};
    switch (Instruction.Op) {
    // Names, reads and steps, and what marks a lifetime.
    case EOp::Field:
    case EOp::Base:
    case EOp::Element:
    case EOp::Deref:
    case EOp::Addr:
    case EOp::Load:
    case EOp::PtrAdd:
    case EOp::Move:
    case EOp::InitDone:
    case EOp::Decl:
    case EOp::Ends:
    case EOp::Unwound:
    case EOp::EndLife:
    case EOp::Param:
    case EOp::CatchParam:
    case EOp::FormFn:
    case EOp::Point:
      return std::nullopt;
    case EOp::Store: {
      const QualType Put = Instruction.Type.isNull()
                               ? typeOf(Instruction.Target)
                               : Instruction.Type.getNonReferenceType();
      if (static_cast<EStore>(Instruction.Kind) != EStore::Bind &&
          isNumber(Put))
        return std::nullopt;
      if ((!ofCaptures() && !firstContent(Instruction)) ||
          allowed(Instruction.Target))
        return std::nullopt;
      return putInto(Instruction.Target);
    }
    case EOp::Call:
      return call(Instruction, iOperand);
    case EOp::Construct:
      return construction(Instruction, iOperand);
    case EOp::Pointer:
      // (Not to other bytes, but where that is only compared, through a number,
      // or without const: a store there is one into something else.)
      switch (static_cast<EPointer>(Instruction.Kind)) {
      case EPointer::Base:
      case EPointer::Derived:
      case EPointer::Const:
        return std::nullopt;
      case EPointer::Bits:
      case EPointer::Unconst:
      case EPointer::FromInt:
      case EPointer::ToInt:
      case EPointer::Dynamic:
      case EPointer::OrNull:
        break;
      }
      if (!ofCaptures() && !firstContent(Instruction) &&
          !content(Instruction.Target))
        return std::nullopt;
      // (An address made one to `void` to compare it.)
      if (onlyCompared(Instruction))
        return std::nullopt;
      return CLeaving{EBodyWay::Untold};
    case EOp::Compute:
      if (static_cast<ECompute>(Instruction.Kind) != ECompute::Other)
        return std::nullopt;
      if (const QualType Gives =
              typeOf({EOperand::Register, Instruction.Result});
          Instruction.Result && !Gives.isNull() && Gives->isBooleanType())
        return std::nullopt;
      if (!firstContent(Instruction))
        return std::nullopt;
      return CLeaving{EBodyWay::Untold};
    case EOp::Ret: {
      const auto Given = firstContent(Instruction);
      if (!Given)
        return std::nullopt;
      const COperand &Returned = Instruction.Operands[*Given];
      const bool bPlace = Returned.Kind == EOperand::Place ||
                          Returned.Kind == EOperand::Address ||
                          Returned.Kind == EOperand::Object;
      const CPlace *Place = bPlace ? &IR.Places[Returned.Id] : nullptr;
      // (The result object: judged where it is made. The object itself, which the
      // caller has.)
      if (Place && Place->Path.empty() &&
          (Place->Root == ERoot::ReturnSlot
               ? !ofCaptures()
               : Place->Root == ERoot::This &&
                     What == CBodySubject::EWhat::Object &&
                     Returned.Kind != EOperand::Object))
        return std::nullopt;
      iOperand = *Given;
      return CLeaving{EBodyWay::Result};
    }
    case EOp::Throw:
      if (const auto Given = firstContent(Instruction)) {
        iOperand = *Given;
        return CLeaving{EBodyWay::Thrown};
      }
      return std::nullopt;
    case EOp::Default:
      if (!firstContent(Instruction))
        return std::nullopt;
      return CLeaving{EBodyWay::Untold};
    case EOp::Unknown:
      if (!ofCaptures() && !firstContent(Instruction))
        return std::nullopt;
      return CLeaving{EBodyWay::Untold};
    // (What a closure or a coroutine does with it isn't in this body.)
    case EOp::MkClosure:
    case EOp::Suspend:
    case EOp::Coret:
    case EOp::RampRet:
      return CLeaving{EBodyWay::Untold};
    }
    llvm_unreachable("an operation");
  }
};

} // namespace

void contentLeaves(const CFunctionIR &IR, const CBodyQuestion &Question,
                   ASTContext &Context, CTypeSummary *Types,
                   llvm::SmallVectorImpl<CLeaving> &Out) {
  CContent(IR, Question, Context, Types).leaves(Out);
}

/// Whether an object of \p Class can be called, by a function of its own or of a
/// base.
static bool canBeCalled(const CXXRecordDecl *Class) {
  llvm::SmallVector<const CXXRecordDecl *, 2> Work{Class};
  llvm::SmallPtrSet<const CXXRecordDecl *, 4> Seen;
  while (!Work.empty()) {
    const CXXRecordDecl *Of = Work.pop_back_val();
    if (!Of || !Of->hasDefinition() || !Seen.insert(Of->getCanonicalDecl()).second)
      continue;
    Of = Of->getDefinition();
    for (const CXXBaseSpecifier &Base : Of->bases())
      Work.push_back(Base.getType()->getAsCXXRecordDecl());
    for (const Decl *Each : Of->decls())
      if (const auto *Function =
              dyn_cast_or_null<FunctionDecl>(Each->getAsFunction());
          Function && Function->getOverloadedOperator() == OO_Call)
        return true;
  }
  return false;
}

std::optional<bool> runAtEnd(const FieldDecl *Field, ASTContext &Context) {
  const QualType Type = Context.getBaseElementType(Field->getType());
  if (Type->isFunctionPointerType() || Type->isFunctionReferenceType() ||
      Type->isMemberFunctionPointerType() || Type->isBlockPointerType())
    return true;
  // (What a pointer or a reference to an object leads to isn't held.)
  const CXXRecordDecl *Class = Type->getAsCXXRecordDecl();
  if (!Class)
    return false;
  if (endRunsContent(Class))
    return false;
  if (!Class->hasDefinition())
    return std::nullopt;
  if (canBeCalled(Class))
    return true;
  return canReferBack(Type, Context) ? std::optional<bool>() : false;
}

bool endsWithoutRunning(const CFunctionIR &IR, const FieldDecl *Field,
                        ASTContext &Context) {
  const CDefined Defined(IR);
  auto Names = [&](const COperand &Operand, const FieldDecl *Member) {
    return (Operand.Kind == EOperand::Place ||
            Operand.Kind == EOperand::Address ||
            Operand.Kind == EOperand::Object) &&
           isOwnMember(IR.Places[Operand.Id], Member);
  };
  // The member itself, or its value: what a pointer to a function is called by.
  auto IsIt = [&](COperand Operand, const FieldDecl *Member) {
    for (int Depth = 0; Depth < 8; ++Depth) {
      if (Names(Operand, Member))
        return true;
      const CInstruction *Made = Defined.one(Operand);
      if (!Made || (Made->Op != EOp::Load && Made->Op != EOp::Deref &&
                    Made->Op != EOp::Addr))
        return false;
      Operand = Made->Target;
    }
    return false;
  };
  auto Runs = [&](const CInstruction &Each) {
    if (Each.Op != EOp::Call)
      return false;
    if (static_cast<ECall>(Each.Kind) == ECall::Indirect)
      return IsIt(Each.Callee, Field);
    const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Each.Declaration);
    return Method && Method->getOverloadedOperator() == OO_Call &&
           Method->isImplicitObjectMemberFunction() &&
           !Each.Operands.empty() && Names(Each.Operands[0], Field);
  };
  // What a branch goes by has to be as it was when the destructor began: no
  // instruction before it, on any way, does anything with the member but read it.
  auto UntouchedAt = [&](const CInstruction *Read, const FieldDecl *Member) {
    llvm::SmallVector<unsigned, 8> Work{IR.Entry};
    llvm::BitVector Seen(IR.Blocks.size()), After(IR.Blocks.size());
    Seen.set(IR.Entry);
    while (!Work.empty()) {
      const unsigned At = Work.pop_back_val();
      bool bTouched = After[At], bRun = false;
      for (const CInstruction &Each : IR.Blocks[At].Instructions) {
        if (&Each == Read && bTouched)
          return false;
        // (A way that has run it is none that is asked about.)
        if ((bRun = Runs(Each)))
          break;
        bTouched = bTouched ||
                   (Each.Op != EOp::Load && Names(Each.Target, Member)) ||
                   llvm::any_of(Each.Operands, [&](const COperand &Operand) {
                     return Names(Operand, Member);
                   });
      }
      if (bRun)
        continue;
      for (const CEdge &Edge : IR.Blocks[At].Successors)
        if (!Seen[Edge.Block] || (bTouched && !After[Edge.Block])) {
          Seen.set(Edge.Block);
          if (bTouched)
            After.set(Edge.Block);
          Work.push_back(Edge.Block);
        }
    }
    return true;
  };
  // Which way of a branch on \p Condition is taken where nothing is held; none of
  // any other condition.
  auto HeldNothing = [&](COperand Condition) -> std::optional<bool> {
    bool bNot = false;
    for (int Depth = 0; Depth < 8; ++Depth) {
      const CInstruction *Made = Defined.one(Condition);
      if (!Made)
        return std::nullopt;
      if (Made->Op == EOp::Load && Made->Target.Kind == EOperand::Place) {
        const CPlace &Place = IR.Places[Made->Target.Id];
        const auto *Member =
            Place.Path.empty()
                ? nullptr
                : dyn_cast_or_null<FieldDecl>(Place.Path[0].Declaration);
        if (!Member || !isOwnMember(Place, Member) ||
            (Member != Field && !tellsContentHeld(Member)) ||
            !UntouchedAt(Made, Member))
          return std::nullopt;
        return bNot;
      }
      if (Made->Op != EOp::Compute || Made->Operands.empty())
        return std::nullopt;
      switch (static_cast<ECompute>(Made->Kind)) {
      case ECompute::Not:
        bNot = !bNot;
        Condition = Made->Operands[0];
        continue;
      case ECompute::Truth:
        Condition = Made->Operands[0];
        continue;
      case ECompute::Equal:
      case ECompute::NotEqual: {
        if (Made->Operands.size() != 2)
          return std::nullopt;
        const bool bFirst = Made->Operands[0].Kind == EOperand::Null;
        if (!bFirst && Made->Operands[1].Kind != EOperand::Null)
          return std::nullopt;
        if (static_cast<ECompute>(Made->Kind) == ECompute::Equal)
          bNot = !bNot;
        Condition = Made->Operands[bFirst ? 1 : 0];
        continue;
      }
      case ECompute::Other:
        return std::nullopt;
      }
    }
    return std::nullopt;
  };
  llvm::SmallVector<unsigned, 8> Work{IR.Entry};
  llvm::BitVector Seen(IR.Blocks.size());
  Seen.set(IR.Entry);
  while (!Work.empty()) {
    const CBlock &Block = IR.Blocks[Work.pop_back_val()];
    if (llvm::any_of(Block.Instructions, Runs))
      continue;
    if (Block.Successors.empty() && Block.Terminator != ETerminator::Terminate)
      return true;
    switch (Block.Terminator) {
    case ETerminator::Return:
    case ETerminator::Unwind:
      return true;
    case ETerminator::Terminate:
      continue;
    case ETerminator::Goto:
    case ETerminator::Branch:
    case ETerminator::Switch:
    case ETerminator::Once:
    case ETerminator::Dispatch:
      break;
    }
    std::optional<unsigned> Skipped;
    if (Block.Terminator == ETerminator::Branch && Block.Successors.size() == 2)
      if (const std::optional<bool> Way = HeldNothing(Block.Condition))
        Skipped = *Way ? 0 : 1;
    for (unsigned i = 0; i < Block.Successors.size(); ++i)
      if (i != Skipped && !Seen[Block.Successors[i].Block]) {
        Seen.set(Block.Successors[i].Block);
        Work.push_back(Block.Successors[i].Block);
      }
  }
  return false;
}

CTelling tellingOf(const CFunctionIR &IR, const FieldDecl *Flag,
                   ASTContext &Context, CTypeSummary *Types) {
  CTelling Found;
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(IR.Owner);
  if (!Method)
    return Found;
  const CBodyQuestion Question = contentWithinQuestion(Method);
  const CContent Content(IR, Question, Context, Types, /*bGiven=*/true);
  const CDefined Defined(IR);
  // (The constructor that this one is delegated to is asked itself.)
  auto Delegates = [&](const CInstruction &Each) {
    return Each.Op == EOp::Construct && Each.Target.Kind == EOperand::Place &&
           IR.Places[Each.Target.Id].Root == ERoot::This &&
           IR.Places[Each.Target.Id].Path.empty();
  };
  // What the member says after \p Each, where that gives it a value.
  auto Tells = [&](const CInstruction &Each) -> std::optional<bool> {
    if (Each.Op == EOp::Load ||
        (Each.Target.Kind != EOperand::Place &&
         Each.Target.Kind != EOperand::Address) ||
        !isOwnMember(IR.Places[Each.Target.Id], Flag))
      return std::nullopt;
    if (Each.Op == EOp::InitDone)
      return std::nullopt;
    if (Each.Op != EOp::Store || Each.Operands.empty())
      return false;
    // As that of the object it is taken from.
    if (const CInstruction *Made = Defined.one(Each.Operands[0]);
        Made && Made->Op == EOp::Load && Made->Target.Kind == EOperand::Place) {
      const CPlace &From = IR.Places[Made->Target.Id];
      return From.Root == ERoot::ParamReferent && From.Path.size() == 1 &&
             From.Path[0].Kind == EStep::Field &&
             From.Path[0].Declaration == Flag;
    }
    const auto *Value = Each.OperandSources.empty()
                            ? nullptr
                            : dyn_cast_or_null<Expr>(Each.OperandSources[0]);
    bool bHeld = false;
    return Value && !Value->isValueDependent() &&
           Value->EvaluateAsBooleanCondition(bHeld, Context) && bHeld;
  };
  // The states a block is reached in: whether something was put, and whether the
  // member says so.
  std::vector<uint8_t> In(IR.Blocks.size());
  In[IR.Entry] = 1;
  llvm::SmallVector<unsigned, 8> Work{IR.Entry};
  while (!Work.empty()) {
    const unsigned At = Work.pop_back_val();
    uint8_t Out = 0;
    for (unsigned State = 0; State < 4; ++State) {
      if (!(In[At] & (1u << State)))
        continue;
      bool bPut = State & 1, bTold = State & 2;
      for (const CInstruction &Each : IR.Blocks[At].Instructions) {
        if (Delegates(Each))
          bPut = bTold = true;
        bPut = bPut || Content.putsIntoObject(Each);
        if (const std::optional<bool> Told = Tells(Each))
          bTold = *Told;
      }
      if (IR.Blocks[At].Terminator == ETerminator::Return) {
        Found.bPutUntold |= bPut && !bTold;
        Found.bToldEmpty |= bTold && !bPut;
      }
      Out |= 1u << ((bPut ? 1 : 0) + (bTold ? 2 : 0));
    }
    for (const CEdge &Edge : IR.Blocks[At].Successors)
      if ((In[Edge.Block] | Out) != In[Edge.Block]) {
        In[Edge.Block] |= Out;
        Work.push_back(Edge.Block);
      }
  }
  return Found;
}

} // namespace clang::tidy::malterlib::flow
