//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "SelfMoveCheck.h"
#include "../utils/OptionsUtils.h"
#include "ActorAnnotations.h"
#include "AnnotationVerifier.h"
#include "ClosureBindings.h"
#include "CoroutineUtils.h"
#include "ListEffects.h"
#include "NamingUtils.h"
#include "OncePerTypeVisitor.h"
#include "StorageModel.h"
#include "clang/AST/ExprCXX.h"
#include "clang/AST/RecursiveASTVisitor.h"
#include "clang/ASTMatchers/ASTMatchFinder.h"
#include <map>
#include <memory>
#include <tuple>
#include <vector>

using namespace clang::ast_matchers;

namespace clang::tidy::malterlib {

namespace {

/// One step from an object to another, on the way that an expression names.
struct CStep {
  enum class EKind : uint8_t {
    /// Into a member: Of its declaration.
    Field,
    /// Into a base: Of its class.
    Base,
    /// Into an array, or from what a pointer points to: Of the variable that is
    /// the index, or null and Index.
    Element,
    /// To what a pointer or a reference member refers to.
    Referent,
    /// To what an owner owns.
    Owned,
    /// To what a function gives that declares that it is a part of the object
    /// (DMibReturnsPart()).
    Part,
  };
  EKind Kind;
  const Decl *Of = nullptr;
  int64_t Index = 0;
  /// Which of the entries it is isn't told.
  bool bUntold = false;
  /// Of Owned: another owner can keep it.
  bool bShares = false;

  bool same(const CStep &Other) const {
    return Kind == Other.Kind && Of == Other.Of && Index == Other.Index &&
           !bUntold && !Other.bUntold;
  }
};

/// The object that an expression names: a variable, or `*this`, and the way
/// from there.
struct CPlace {
  /// Null: the object that the function is called on.
  const VarDecl *Root = nullptr;
  llvm::SmallVector<CStep, 6> Steps;
  /// The local references and pointers that were read as what they are made of,
  /// each with how many of the first steps that has.
  llvm::SmallVector<std::pair<const VarDecl *, unsigned>, 2> Through;
  /// The calls that it is named by.
  llvm::SmallVector<const CallExpr *, 2> Calls;
};

/// Tells what an expression names. What isn't listed can't be told.
class CPlaces {
public:
  CPlaces(ASTContext &Context, bool bThroughLocals,
          llvm::ArrayRef<StringRef> ValueHolderTypes = {})
      : Context(Context), bThroughLocals(bThroughLocals),
        ValueHolderTypes(ValueHolderTypes) {}

  /// The object that the glvalue \p E names.
  bool object(const Expr *E, CPlace &Place, unsigned Depth = 0) const {
    if (!E || Depth > 64)
      return false;
    E = E->IgnoreParens();
    ++Depth;
    if (const auto *Full = dyn_cast<FullExpr>(E))
      return object(Full->getSubExpr(), Place, Depth);
    if (const auto *Cast = dyn_cast<CastExpr>(E))
      return Cast->isGLValue() && throughCast(Cast, Place) &&
             object(Cast->getSubExpr(), Place, Depth) && addBases(Cast, Place);
    if (const auto *Name = dyn_cast<DeclRefExpr>(E))
      return named(Name, Place, Depth);
    if (const auto *Member = dyn_cast<MemberExpr>(E)) {
      if (const auto *Static = dyn_cast<VarDecl>(Member->getMemberDecl())) {
        Place.Root = Static;
        return true;
      }
      const auto *Field = dyn_cast<FieldDecl>(Member->getMemberDecl());
      if (!Field || !(Member->isArrow()
                          ? pointee(Member->getBase(), Place, Depth)
                          : object(Member->getBase(), Place, Depth)))
        return false;
      Place.Steps.push_back({CStep::EKind::Field, Field->getCanonicalDecl()});
      if (Field->getType()->isReferenceType())
        Place.Steps.push_back({CStep::EKind::Referent});
      return true;
    }
    if (const auto *Unary = dyn_cast<UnaryOperator>(E))
      return Unary->getOpcode() == UO_Deref &&
             pointee(Unary->getSubExpr(), Place, Depth);
    if (const auto *Element = dyn_cast<ArraySubscriptExpr>(E)) {
      const Expr *Base = Element->getBase();
      const Expr *Array = Base->IgnoreParenImpCasts();
      if (!(Array->getType()->isArrayType() ? object(Array, Place, Depth)
                                            : pointee(Base, Place, Depth)))
        return false;
      addElement(Element->getIdx(), Place);
      return true;
    }
    if (const auto *Binary = dyn_cast<BinaryOperator>(E))
      return Binary->getOpcode() == BO_Comma &&
             object(Binary->getRHS(), Place, Depth);
    if (const auto *Call = dyn_cast<CallExpr>(E)) {
      if (isRecognisedMoveOrForward(Call))
        return Call->isGLValue() && object(Call->getArg(0), Place, Depth);
      return Call->isGLValue() && given(Call, Place, Depth);
    }
    return false;
  }

  /// The object that the pointer \p E points to.
  bool pointee(const Expr *E, CPlace &Place, unsigned Depth = 0) const {
    if (!E || Depth > 64)
      return false;
    E = E->IgnoreParens();
    ++Depth;
    if (const auto *Full = dyn_cast<FullExpr>(E))
      return pointee(Full->getSubExpr(), Place, Depth);
    if (const auto *Cast = dyn_cast<CastExpr>(E)) {
      const Expr *Below = Cast->getSubExpr();
      if (Cast->getCastKind() == CK_LValueToRValue)
        return heldPointer(Below, Place, Depth);
      if (Cast->getCastKind() == CK_ArrayToPointerDecay) {
        if (!object(Below, Place, Depth))
          return false;
        Place.Steps.push_back({CStep::EKind::Element});
        return true;
      }
      return throughCast(Cast, Place) && pointee(Below, Place, Depth) &&
             addBases(Cast, Place);
    }
    if (isa<CXXThisExpr>(E)) {
      Place.Root = nullptr;
      return true;
    }
    if (const auto *Unary = dyn_cast<UnaryOperator>(E))
      return Unary->getOpcode() == UO_AddrOf &&
             object(Unary->getSubExpr(), Place, Depth);
    if (const auto *Call = dyn_cast<CallExpr>(E))
      return given(Call, Place, Depth);
    return false;
  }

private:
  /// Whether \p Cast names the same object, or a base of it.
  static bool throughCast(const CastExpr *Cast, const CPlace &) {
    switch (Cast->getCastKind()) {
    case CK_NoOp:
    case CK_DerivedToBase:
    case CK_UncheckedDerivedToBase:
      return true;
    default:
      return false;
    }
  }

  static bool addBases(const CastExpr *Cast, CPlace &Place) {
    if (Cast->getCastKind() == CK_NoOp)
      return true;
    for (const CXXBaseSpecifier *Base : Cast->path()) {
      const CXXRecordDecl *Class = Base->getType()->getAsCXXRecordDecl();
      if (!Class)
        return false;
      Place.Steps.push_back({CStep::EKind::Base, Class->getCanonicalDecl()});
    }
    return true;
  }

  void addElement(const Expr *Index, CPlace &Place) const {
    CStep Step{CStep::EKind::Element};
    Expr::EvalResult Value;
    const auto *Name = dyn_cast<DeclRefExpr>(Index->IgnoreParenImpCasts());
    const auto *Variable = Name ? dyn_cast<VarDecl>(Name->getDecl()) : nullptr;
    if (!Index->isValueDependent() && Index->EvaluateAsInt(Value, Context) &&
        Value.Val.getInt().getSignificantBits() <= 64)
      Step.Index = Value.Val.getInt().getExtValue();
    else if (Variable && !Variable->getType().isVolatileQualified())
      Step.Of = Variable;
    else
      Step.bUntold = true;
    Place.Steps.push_back(Step);
  }

  /// Whether \p Local is read as what it is made of: a local that \p Name isn't
  /// a copy of in a closure, made once where it is declared.
  bool readThrough(const VarDecl *Local, const DeclRefExpr *Name) const {
    return bThroughLocals && Local->hasLocalStorage() &&
           !isa<ParmVarDecl>(Local) && !Local->isCXXForRangeDecl() &&
           !Local->isInitCapture() && Local->getInit() &&
           !Name->refersToEnclosingVariableOrCapture();
  }

  bool named(const DeclRefExpr *Name, CPlace &Place, unsigned Depth) const {
    if (const auto *Binding = dyn_cast<BindingDecl>(Name->getDecl()))
      return !Name->refersToEnclosingVariableOrCapture() &&
             !Binding->getHoldingVar() && object(Binding->getBinding(), Place, Depth);
    const auto *Variable = dyn_cast<VarDecl>(Name->getDecl());
    if (!Variable)
      return false;
    if (Variable->getType()->isReferenceType() && readThrough(Variable, Name)) {
      CPlace Made;
      if (object(Variable->getInit(), Made, Depth)) {
        Made.Through.push_back({Variable, Made.Steps.size()});
        Place = std::move(Made);
        return true;
      }
    }
    Place.Root = Variable->getCanonicalDecl();
    return true;
  }

  /// The object that the pointer which \p Variable names points to.
  bool heldPointer(const Expr *Held, CPlace &Place, unsigned Depth) const {
    if (const auto *Name = dyn_cast<DeclRefExpr>(Held->IgnoreParens()))
      if (const auto *Local = dyn_cast<VarDecl>(Name->getDecl());
          Local && Local->getType()->isPointerType() &&
          readThrough(Local, Name)) {
        CPlace Made;
        if (pointee(Local->getInit(), Made, Depth)) {
          Made.Through.push_back({Local, Made.Steps.size()});
          Place = std::move(Made);
          return true;
        }
      }
    if (!object(Held, Place, Depth))
      return false;
    Place.Steps.push_back({CStep::EKind::Referent});
    return true;
  }

  /// What \p Call gives of the object that it is made on: what an owner owns,
  /// an entry of a buffer, or a declared part.
  bool given(const CallExpr *Call, CPlace &Place, unsigned Depth) const {
    if (const auto Part = partOfArgument(Call, Place, Depth))
      return *Part;
    const auto *Method =
        dyn_cast_or_null<CXXMethodDecl>(Call->getDirectCallee());
    if (!Method || !Method->isImplicitObjectMemberFunction())
      return false;
    const Expr *On = nullptr;
    if (const auto *Named = dyn_cast<CXXMemberCallExpr>(Call))
      On = Named->getImplicitObjectArgument();
    else if (isa<CXXOperatorCallExpr>(Call) && Call->getNumArgs() > 0)
      On = Call->getArg(0);
    if (!On)
      return false;
    const auto KindOf = [&](QualType Type) {
      return ownerKindOf(Type->isPointerType() ? Type->getPointeeType() : Type,
                         Context);
    };
    // (Its access functions can be a base's.)
    EOwnerKind Kind = KindOf(On->getType());
    if (Kind == EOwnerKind::None)
      Kind = KindOf(On->IgnoreParenImpCasts()->getType());
    CStep Step{CStep::EKind::Part, nullptr, 0, /*bUntold=*/true};
    switch (Kind) {
    case EOwnerKind::Shared:
    case EOwnerKind::Unique:
      if (Method->getOverloadedOperator() != OO_Star &&
          Method->getOverloadedOperator() != OO_Arrow &&
          ownerAccessOf(Method).isNull())
        return false;
      Step = {CStep::EKind::Owned};
      Step.bShares = Kind == EOwnerKind::Shared;
      break;
    case EOwnerKind::Buffer:
    case EOwnerKind::SharedBuffer:
      if (Method->getOverloadedOperator() != OO_Subscript &&
          !returnsPart(Method))
        return false;
      Step.Kind = CStep::EKind::Owned;
      break;
    case EOwnerKind::Weak:
      return false;
    case EOwnerKind::None:
      if (!returnsPart(Method) && !givesValue(Method, On))
        return false;
      break;
    }
    if (!(On->getType()->isPointerType() ? pointee(On, Place, Depth)
                                         : object(On, Place, Depth)))
      return false;
    Place.Steps.push_back(Step);
    Place.Calls.push_back(Call);
    return true;
  }

  /// Of a call that gives a part of what one parameter refers or points to, by
  /// the declaration of that parameter alone (DMibReturnsPart()): that part of
  /// the argument; nothing for any other call.
  std::optional<bool> partOfArgument(const CallExpr *Call, CPlace &Place,
                                     unsigned Depth) const {
    const FunctionDecl *Callee = Call->getDirectCallee();
    if (!Callee || canReturnPartOfObject(Callee))
      return std::nullopt;
    std::optional<unsigned> Of;
    for (unsigned i = 0; i < Callee->getNumParams(); ++i)
      if (resultRefersToParameter(Callee, i) ||
          returnsPartOrStaticOfParameter(Callee, i)) {
        if (Of)
          return std::nullopt;
        Of = i;
      }
    if (!Of)
      return std::nullopt;
    // (Of an operator called by its sign the object is the first argument.)
    const auto *Method = dyn_cast<CXXMethodDecl>(Callee);
    const unsigned iArgument =
        *Of + (isa<CXXOperatorCallExpr>(Call) && Method &&
               Method->isImplicitObjectMemberFunction());
    const QualType Type = Callee->getParamDecl(*Of)->getType();
    if (iArgument >= Call->getNumArgs())
      return false;
    const Expr *Given = Call->getArg(iArgument);
    if (!(Type->isReferenceType() ? object(Given, Place, Depth)
          : Type->isPointerType() ? pointee(Given, Place, Depth)
                                  : false))
      return false;
    // (Of a pointer that it is given by reference: of what that points to; of an
    // owner: of what it owns, which another can keep when it shares it.)
    if (Type->isReferenceType() && Type.getNonReferenceType()->isPointerType())
      Place.Steps.push_back({CStep::EKind::Referent});
    const EOwnerKind Kind = ownerKindOf(Type->getPointeeType(), Context);
    CStep Step{Kind == EOwnerKind::None ? CStep::EKind::Part
                                        : CStep::EKind::Owned,
               nullptr, 0, /*bUntold=*/true};
    Step.bShares = Kind == EOwnerKind::Shared || Kind == EOwnerKind::Weak ||
                   Kind == EOwnerKind::SharedBuffer;
    Place.Steps.push_back(Step);
    Place.Calls.push_back(Call);
    return true;
  }

  /// Whether \p Method, called on \p On, is `*` or `->` of a class of
  /// ValueHolderTypes that holds no reference, and declares nothing else.
  bool givesValue(const CXXMethodDecl *Method, const Expr *On) const {
    const auto *Of =
        dyn_cast<ClassTemplateSpecializationDecl>(Method->getParent());
    if (returnsReachable(Method) || returnsPartOrStatic(Method) ||
        (Of && llvm::any_of(Of->getTemplateArgs().asArray(),
                            [](const TemplateArgument &Each) {
                              return Each.getKind() == TemplateArgument::Type &&
                                     Each.getAsType()->isReferenceType();
                            })))
      return false;
    if (ValueHolderTypes.empty() ||
        (Method->getOverloadedOperator() != OO_Star &&
         Method->getOverloadedOperator() != OO_Arrow) ||
        Method->getNumParams() != 0)
      return false;
    const auto Listed = [&](QualType Type) {
      return matchesTypeName(
          Type->isPointerType() ? Type->getPointeeType() : Type,
          ValueHolderTypes, Context);
    };
    return Listed(On->getType()) ||
           Listed(On->IgnoreParenImpCasts()->getType());
  }

  /// Whether what \p Method gives is declared to be a part of its object, and
  /// of nothing else (but what has static storage).
  static bool returnsPart(const CXXMethodDecl *Method) {
    if (!canReturnPartOfObject(Method))
      return false;
    for (unsigned i = 0; i < Method->getNumParams(); ++i)
      if (resultRefersToParameter(Method, i) ||
          returnsPartOrStaticOfParameter(Method, i))
        return false;
    return true;
  }

  ASTContext &Context;
  /// Whether a local reference or pointer is read as what it is made of.
  const bool bThroughLocals;
  /// The classes whose `*` and `->` give the value that they hold.
  const llvm::ArrayRef<StringRef> ValueHolderTypes;
};

/// Whether \p Target and \p Source name one object.
bool sameObject(const CPlace &Target, const CPlace &Source) {
  return Target.Root == Source.Root &&
         Target.Steps.size() == Source.Steps.size() &&
         llvm::all_of(llvm::zip(Target.Steps, Source.Steps), [](auto &&Each) {
           return std::get<0>(Each).same(std::get<1>(Each));
         });
}

/// Whether \p Source is in what the owner, or the holder of a value (\p
/// bHolder), that \p Target names has: a part of that, or in what an owner in
/// it owns; not what a pointer in it points to, which it doesn't end, nor what
/// a shared owner in it does, which another one can keep.
bool inOldValue(const CPlace &Target, const CPlace &Source, bool bHolder) {
  size_t nTarget = Target.Steps.size();
  while (nTarget && Target.Steps[nTarget - 1].Kind == CStep::EKind::Base)
    --nTarget;
  if (Target.Root != Source.Root || Source.Steps.size() <= nTarget)
    return false;
  for (size_t i = 0; i < nTarget; ++i)
    if (!Target.Steps[i].same(Source.Steps[i]))
      return false;
  llvm::ArrayRef<CStep> Rest = llvm::ArrayRef(Source.Steps).drop_front(nTarget);
  while (!Rest.empty() && Rest.front().Kind == CStep::EKind::Base)
    Rest = Rest.drop_front();
  return !Rest.empty() &&
         Rest.front().Kind ==
             (bHolder ? CStep::EKind::Part : CStep::EKind::Owned) &&
         llvm::none_of(Rest, [&](const CStep &Each) {
           return Each.Kind == CStep::EKind::Referent ||
                  (Each.bShares && &Each != Rest.begin());
         });
}

/// Whether \p Use, a name of an object, only reads it, goes on to a part of it
/// or to what it owns, or tests it: it stays what it is, and nobody else gets
/// it.
bool onlyRead(const Expr *Use, ASTContext &Context) {
  const Expr *Below = Use;
  for (int Depth = 0; Depth < 16; ++Depth) {
    const auto Parents = instantiatedParents(*Below, Context);
    if (Parents.empty())
      return false;
    const auto *Above = Parents[0].get<Expr>();
    // (A statement of its own.)
    if (!Above)
      return Parents[0].get<CompoundStmt>() != nullptr;
    if (const auto *Cast = dyn_cast<ImplicitCastExpr>(Above)) {
      if (Cast->getCastKind() == CK_LValueToRValue)
        return true;
      if (Cast->getCastKind() != CK_NoOp &&
          Cast->getCastKind() != CK_DerivedToBase &&
          Cast->getCastKind() != CK_UncheckedDerivedToBase)
        return false;
      Below = Above;
      continue;
    }
    if (isa<ParenExpr>(Above)) {
      Below = Above;
      continue;
    }
    // (Its function is asked with the call.)
    if (const auto *Member = dyn_cast<MemberExpr>(Above)) {
      const auto *Method = dyn_cast<CXXMethodDecl>(Member->getMemberDecl());
      return !Method || Method->isConst() || Method->isStatic();
    }
    if (const auto *Call = dyn_cast<CXXOperatorCallExpr>(Above)) {
      const auto *Method =
          dyn_cast_or_null<CXXMethodDecl>(Call->getDirectCallee());
      return Method && Method->isConst() && Call->getNumArgs() > 0 &&
             Call->getArg(0) == Below;
    }
    return false;
  }
  return false;
}

/// Whether calling \p Call can't change anything that is named by its caller: a
/// const member function, or what only moves or forwards a name. (Not one that is
/// called as a function: a closure changes what it captures by reference.)
bool changesNothing(const CallExpr *Call) {
  if (isRecognisedMoveOrForward(Call))
    return true;
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Call->getDirectCallee());
  return Method && Method->isConst() &&
         Method->getOverloadedOperator() != OO_Call;
}

/// The name of a place, for a table: nothing for one whose way has a step that
/// isn't told.
using CPlaceKey =
    std::pair<const VarDecl *,
              std::vector<std::tuple<CStep::EKind, const Decl *, int64_t>>>;
std::optional<CPlaceKey> keyOf(const CPlace &Place, size_t nSteps) {
  CPlaceKey Key{Place.Root, {}};
  for (const CStep &Each : llvm::ArrayRef(Place.Steps).take_front(nSteps)) {
    if (Each.bUntold)
      return std::nullopt;
    Key.second.push_back({Each.Kind, Each.Of, Each.Index});
  }
  return Key;
}

/// The object that \p E, a name, is of, as it is written; false for what is no
/// name.
bool namedPlace(const Expr *E, CPlace &Named, ASTContext &Context) {
  const CPlaces Places(Context, /*bThroughLocals=*/false);
  if (isa<CXXThisExpr>(E))
    return Places.pointee(E, Named);
  return isa<DeclRefExpr, MemberExpr>(E) && Places.object(E, Named);
}

/// What a body does, in the order it is written, that can change what a name in
/// it is of: noted in ONE walk of the body, which gives each expression and jump
/// a number. Every question of an assignment is a range of these numbers.
class CBodyNotes : public OncePerTypeVisitor<CBodyNotes> {
public:
  using CNumbers = std::vector<unsigned>;
  /// The numbers after First, up to and with Last.
  struct CRange {
    unsigned First = 0;
    unsigned Last = 0;
  };
  /// The uses of one object by its name, as it is written.
  struct CUses {
    /// Those that don't only read it (onlyRead).
    CNumbers Given;
    /// Those of them that can give it, or an owner in it, to someone else: not
    /// one that gives it something else to own.
    CNumbers Shared;
  };

  explicit CBodyNotes(ASTContext &Context) : Context(Context) {}

  bool shouldVisitImplicitCode() const { return true; }

  bool TraverseStmt(Stmt *S) {
    if (!S)
      return true;
    // (The scopes and declarations, and the assignments, with their sources.)
    const Expr *Source = sourceOf(dyn_cast<CallExpr>(S));
    if (Source)
      Sources.insert(Source);
    const bool bAsked = !isa<Expr>(S) || Source || Sources.contains(S);
    const unsigned Begin = Next;
    OncePerTypeVisitor::TraverseStmt(S);
    if (bAsked)
      In[S] = {Begin, Next};
    return true;
  }

  /// What \p Call, of an assignment operator, assigns; null for any other call.
  static const Expr *sourceOf(const CallExpr *Call) {
    const auto *Method =
        Call ? dyn_cast_or_null<CXXMethodDecl>(Call->getDirectCallee())
             : nullptr;
    return Method && Method->getOverloadedOperator() == OO_Equal &&
                   Call->getNumArgs() > 0
               ? Call->getArg(Call->getNumArgs() - 1)
               : nullptr;
  }

  bool VisitVarDecl(VarDecl *Variable) {
    const auto *Construct = dyn_cast_or_null<CXXConstructExpr>(
        Variable->getInit() ? Variable->getInit()->IgnoreImplicit() : nullptr);
    if (Construct && Construct->getNumArgs() > 0 &&
        Construct->getArg(0)->isLValue())
      Copies.try_emplace(Variable->getCanonicalDecl(), Next + 1);
    return true;
  }

  bool VisitExpr(Expr *E) {
    ++Next;
    if (isa<DeclRefExpr, MemberExpr, CXXThisExpr>(E)) {
      CPlace Named;
      if (!namedPlace(E, Named, Context))
        return true;
      std::optional<CPlaceKey> Key = keyOf(Named, Named.Steps.size());
      if (!Key || onlyRead(E, Context))
        return true;
      CUses &Of = Uses[std::move(*Key)];
      Of.Given.push_back(Next);
      if (!takesOver(E))
        Of.Shared.push_back(Next);
      return true;
    }
    bool bCalls = isa<CXXNewExpr, CXXDeleteExpr, CoawaitExpr, CoyieldExpr,
                      LambdaExpr, BlockExpr>(E);
    if (const auto *Call = dyn_cast<CallExpr>(E))
      bCalls = !changesNothing(Call);
    else if (const auto *Construct = dyn_cast<CXXConstructExpr>(E))
      bCalls = !Construct->getConstructor()->isTrivial();
    else if (const auto *Binary = dyn_cast<BinaryOperator>(E))
      bCalls = Binary->isAssignmentOp();
    else if (const auto *Unary = dyn_cast<UnaryOperator>(E))
      bCalls = Unary->isIncrementDecrementOp();
    if (bCalls)
      Calls.push_back(Next);
    return true;
  }

  bool VisitGotoStmt(GotoStmt *) { return jump(); }
  bool VisitIndirectGotoStmt(IndirectGotoStmt *) { return jump(); }
  bool VisitLabelStmt(LabelStmt *) { return jump(); }
  bool VisitGCCAsmStmt(GCCAsmStmt *) { return jump(); }
  bool VisitMSAsmStmt(MSAsmStmt *) { return jump(); }

  /// How many of \p Numbers, which are in order, are in \p Range.
  static size_t countIn(const CNumbers &Numbers, CRange Range) {
    if (Range.Last <= Range.First)
      return 0;
    return llvm::upper_bound(Numbers, Range.Last) -
           llvm::upper_bound(Numbers, Range.First);
  }
  static bool anyIn(const CNumbers &Numbers, CRange Range) {
    return countIn(Numbers, Range) != 0;
  }
  /// The numbers of what is in \p S: a statement, an assignment or its source.
  std::optional<CRange> rangeOf(const Stmt *S) const {
    const auto It = In.find(S);
    return It == In.end() ? std::nullopt : std::optional(It->second);
  }

  /// A call or a store that can change what the body doesn't name; a jump, by
  /// which what is written later can come earlier.
  CNumbers Calls, Jumps;
  std::map<CPlaceKey, CUses> Uses;
  /// The variables that are made as a copy: another owner has what such a one,
  /// itself an owner, owns.
  llvm::DenseMap<const VarDecl *, unsigned> Copies;
  /// The number of the last.
  unsigned Next = 0;

private:
  bool jump() {
    Jumps.push_back(++Next);
    return true;
  }

  /// Whether \p E is the target of an assignment of an rvalue: what it owned is
  /// shared with nobody by that.
  bool takesOver(const Expr *E) const {
    const auto Parents = instantiatedParents(*E, Context);
    const auto *Call =
        Parents.empty() ? nullptr : Parents[0].get<CXXOperatorCallExpr>();
    return Call && Call->getOperator() == OO_Equal && Call->getNumArgs() == 2 &&
           Call->getArg(0) == E && !Call->getArg(1)->isLValue();
  }

  ASTContext &Context;
  /// What is in each statement, and in each assignment by an operator and what
  /// that assigns.
  llvm::DenseMap<const Stmt *, CRange> In;
  llvm::DenseSet<const Stmt *> Sources;
};

/// The notes of the bodies, by the function: all of a body at once, when it is
/// first asked.
struct CNotesOf {
  llvm::DenseMap<const FunctionDecl *, std::unique_ptr<CBodyNotes>> Of;
};

const CBodyNotes &notesOf(const FunctionDecl *Function, ASTContext &Context) {
  auto &pNotes = flow::bodyCache<CNotesOf>(Context).Of[Function];
  if (!pNotes) {
    pNotes = std::make_unique<CBodyNotes>(Context);
    pNotes->TraverseStmt(Function->getBody());
  }
  return *pNotes;
}

/// Whether a use that can give \p Owner, or what it is in, away comes before \p
/// Assignment assigns in \p Function: written before it, or in what it assigns,
/// which runs first; not its target.
bool givenBefore(const FunctionDecl *Function, const CPlace &Owner,
                 const CallExpr *Assignment, ASTContext &Context) {
  const CBodyNotes &Notes = notesOf(Function, Context);
  const auto At = Notes.rangeOf(Assignment);
  const auto Source = Notes.rangeOf(CBodyNotes::sourceOf(Assignment));
  if (!At || !Source)
    return true;
  const CBodyNotes::CRange Before{0, At->First};
  if (Owner.Steps.empty())
    if (const auto Copy = Notes.Copies.find(Owner.Root);
        Copy != Notes.Copies.end() && Copy->second <= Before.Last)
      return true;
  for (size_t nSteps = 0; nSteps <= Owner.Steps.size(); ++nSteps) {
    const std::optional<CPlaceKey> Key = keyOf(Owner, nSteps);
    if (!Key)
      return true;
    if (const auto Uses = Notes.Uses.find(*Key);
        Uses != Notes.Uses.end() &&
        (CBodyNotes::anyIn(Uses->second.Shared, Before) ||
         CBodyNotes::anyIn(Uses->second.Shared, *Source)))
      return true;
  }
  return false;
}

/// Whether \p Assignment is in a loop in \p Scope: what is written after it can
/// come before it.
bool inLoopBelow(const Expr *Assignment, const Stmt *Scope,
                 ASTContext &Context) {
  DynTypedNode Node = DynTypedNode::create(*Assignment);
  while (true) {
    const auto Parents = instantiatedParents(Node, Context);
    if (Parents.empty())
      return true;
    Node = Parents[0];
    const auto *S = Node.get<Stmt>();
    if (S == Scope)
      return false;
    if (S && isa<ForStmt, WhileStmt, DoStmt, CXXForRangeStmt, LambdaExpr>(S))
      return true;
  }
}

/// Whether \p Local, a reference or pointer that is made of the first \p nSteps
/// steps of \p Place, is of the same object when \p Assignment assigns. A name on
/// the way that is given away, a jump, or a call that could change one of them,
/// from where the local is made, is enough for no; also in what is assigned,
/// which runs first: \p Named are the calls there that only name it.
bool stillNames(const VarDecl *Local, const CPlace &Place, unsigned nSteps,
                const FunctionDecl *Function, const CallExpr *Assignment,
                llvm::ArrayRef<const CallExpr *> Named, ASTContext &Context) {
  const bool bPointer = Local->getType()->isPointerType();
  unsigned nIndirect = 0;
  unsigned nNamed = 0;
  for (unsigned i = 0; i < nSteps; ++i)
    switch (Place.Steps[i].Kind) {
    case CStep::EKind::Element:
      // (An index that can change.)
      if (Place.Steps[i].Of)
        return false;
      break;
    case CStep::EKind::Referent:
    case CStep::EKind::Owned:
    case CStep::EKind::Part:
      ++nIndirect;
      nNamed = i;
      break;
    case CStep::EKind::Field:
    case CStep::EKind::Base:
      break;
    }
  // (A part of a variable, or of the object, is that as long as it lives.)
  if (nIndirect == 0 && !bPointer)
    return true;
  // The scope of the local: what its declaration is in; of one that is written
  // right after a label (`case 1: CS *q = &a;`) what the label is in.
  const auto Declared = instantiatedParents(*Local, Context);
  const auto *Made = Declared.empty() ? nullptr : Declared[0].get<DeclStmt>();
  const Stmt *Scope = Made;
  do {
    const auto Around = Scope ? instantiatedParents(*Scope, Context)
                              : llvm::SmallVector<DynTypedNode, 2>();
    Scope = Around.empty() ? nullptr : Around[0].get<Stmt>();
  } while (isa_and_nonnull<SwitchCase, LabelStmt, AttributedStmt>(Scope));
  if (!Scope)
    return false;
  const CBodyNotes &Notes = notesOf(Function, Context);
  const auto At = Notes.rangeOf(Assignment);
  const auto Source = Notes.rangeOf(CBodyNotes::sourceOf(Assignment));
  const auto Whole = Notes.rangeOf(Scope);
  const auto From = Notes.rangeOf(Made);
  if (!At || !Source || !Whole || !From || At->First < Whole->First ||
      At->Last > Whole->Last)
    return false;
  const bool bBlock = isa<CompoundStmt>(Scope);
  const CBodyNotes::CRange Before{bBlock ? From->First : Whole->First,
                                  At->First};
  const CBodyNotes::CRange After{At->Last, Whole->Last};
  // (After the assignment only what a loop comes back from; but the pointer is
  // set nowhere.)
  const bool bAgain = !bBlock || inLoopBelow(Assignment, Scope, Context);
  const auto Noted = [&](const CBodyNotes::CNumbers &Numbers, bool bAfterToo) {
    return CBodyNotes::anyIn(Numbers, Before) ||
           (bAfterToo && CBodyNotes::anyIn(Numbers, After));
  };
  const auto InSource = [&](const CBodyNotes::CNumbers &Numbers) {
    return CBodyNotes::countIn(Numbers, *Source);
  };
  const auto Given = [&](const std::optional<CPlaceKey> &Key, bool bAfterToo) {
    const auto Uses = Key ? Notes.Uses.find(*Key) : Notes.Uses.end();
    return Uses != Notes.Uses.end() && (Noted(Uses->second.Given, bAfterToo) ||
                                        InSource(Uses->second.Given));
  };
  if (Noted(Notes.Jumps, bAgain || bPointer) ||
      (bPointer && Given(CPlaceKey{Local->getCanonicalDecl(), {}}, true)))
    return false;
  if (nIndirect == 0)
    return true;
  for (unsigned i = 0; i <= nNamed; ++i)
    if (Given(keyOf(Place, i), bAgain))
      return false;
  const size_t nNaming =
      llvm::count_if(Named, [](const CallExpr *Call) {
        return !changesNothing(Call);
      });
  if (!Noted(Notes.Calls, bAgain) && InSource(Notes.Calls) <= nNaming)
    return true;
  // (What a call can't reach: a local that is given to nobody.)
  CPlace Root;
  Root.Root = Place.Root;
  return nIndirect == 1 && Place.Root && Place.Root->hasLocalStorage() &&
         !Place.Root->getType()->isReferenceType() &&
         !givenBefore(Function, Root, Assignment, Context);
}

} // namespace

/// The function whose body \p E is in, a closure's too; null when none is.
static const FunctionDecl *functionOf(const Expr *E, ASTContext &Context) {
  DynTypedNode Node = DynTypedNode::create(*E);
  while (true) {
    const auto Parents = instantiatedParents(Node, Context);
    if (Parents.empty())
      return nullptr;
    Node = Parents[0];
    if (const auto *Function = Node.get<FunctionDecl>())
      return Function->hasBody() ? Function : nullptr;
    if (const auto *Lambda = Node.get<LambdaExpr>())
      return Lambda->getCallOperator();
  }
}

/// How a message calls the object that \p E names.
static std::string nameOf(const Expr *E) {
  E = E->IgnoreParenImpCasts();
  // (An implicit object is given by its address.)
  bool bReferent = isa<CXXThisExpr>(E);
  if (const auto *Unary = dyn_cast<UnaryOperator>(E);
      Unary && Unary->getOpcode() == UO_Deref) {
    E = Unary->getSubExpr()->IgnoreParenImpCasts();
    bReferent = true;
  } else if (const auto *Call = dyn_cast<CXXOperatorCallExpr>(E);
             Call && Call->getOperator() == OO_Star &&
             Call->getNumArgs() == 1) {
    E = Call->getArg(0)->IgnoreParenImpCasts();
    bReferent = true;
  }
  std::string Name;
  if (isa<CXXThisExpr>(E))
    Name = "this";
  else if (const auto *Declared = dyn_cast<DeclRefExpr>(E))
    Name = Declared->getNameInfo().getAsString();
  else if (const auto *Member = dyn_cast<MemberExpr>(E))
    Name = Member->getMemberNameInfo().getAsString();
  else
    return "the target";
  return (bReferent ? "'*" : "'") + Name + "'";
}

SelfMoveCheck::SelfMoveCheck(StringRef Name, ClangTidyContext *Context)
    : MalterlibCheck(Name, Context),
      ValueHolderTypes(
          utils::options::parseStringList(listOption("ValueHolderTypes", ""))),
      SourceFirstTypes(utils::options::parseStringList(listOption(
          "SourceFirstTypes", "std::unique_ptr;std::shared_ptr"))) {}

void SelfMoveCheck::storeCheckOptions(ClangTidyOptions::OptionMap &Opts) {
  Options.store(Opts, "ValueHolderTypes",
                utils::options::serializeStringList(ValueHolderTypes));
  Options.store(Opts, "SourceFirstTypes",
                utils::options::serializeStringList(SourceFirstTypes));
}

void SelfMoveCheck::registerMatchers(MatchFinder *Finder) {
  registerFunctionBoundary(Finder);
  Finder->addMatcher(
      cxxOperatorCallExpr(hasOverloadedOperatorName("=")).bind("assignment"),
      this);
  // `Target.operator = (...)`
  Finder->addMatcher(
      callExpr(unless(cxxOperatorCallExpr()),
               callee(cxxMethodDecl(hasOverloadedOperatorName("="))))
          .bind("assignment"),
      this);
}

void SelfMoveCheck::check(const MatchFinder::MatchResult &Result) {
  const auto *Call = Result.Nodes.getNodeAs<CallExpr>("assignment");
  const auto *Method = dyn_cast_or_null<CXXMethodDecl>(Call->getDirectCallee());
  // A move: the operator takes what it is given by an rvalue reference. (One
  // that takes a value is given a new object, which was made first; the copy
  // of an object into itself, and of what the old value owns, isn't asked.)
  // (Of one with an explicit object parameter the source is the second.)
  const unsigned iTaken =
      Method && Method->isExplicitObjectMemberFunction() ? 1 : 0;
  if (!Method || Method->getNumParams() <= iTaken)
    return;
  const auto *Taken =
      Method->getParamDecl(iTaken)->getType()->getAs<RValueReferenceType>();
  if (!Taken || Taken->getPointeeType().isConstQualified())
    return;
  const Expr *Target = nullptr;
  const Expr *Source = nullptr;
  if (const auto *Named = dyn_cast<CXXMemberCallExpr>(Call)) {
    if (Named->getNumArgs() != 1)
      return;
    Target = Named->getImplicitObjectArgument();
    Source = Named->getArg(0);
  } else if (Call->getNumArgs() == 2) {
    Target = Call->getArg(0);
    Source = Call->getArg(1);
  }
  // (What is made for the assignment is another object.)
  if (!Target || !Source || !Source->isGLValue() ||
      isa<MaterializeTemporaryExpr>(Source->IgnoreParenImpCasts()))
    return;
  ASTContext &Context = *Result.Context;
  const bool bPointer = Target->getType()->isPointerType();
  // What the two name, as it is written, and then through the local references
  // and pointers: mostly two different variables, which is all there is to it.
  struct CNamed {
    CPlace To;
    CPlace From;
    bool bAsked = false;
  } Named[2];
  for (const bool bThroughLocals : {false, true}) {
    CNamed &Each = Named[bThroughLocals];
    const CPlaces Places(Context, bThroughLocals, ValueHolderTypes);
    if (!(bPointer ? Places.pointee(Target, Each.To)
                   : Places.object(Target, Each.To)) ||
        !Places.object(Source, Each.From))
      return;
    Each.bAsked = Each.To.Root == Each.From.Root;
  }
  if ((!Named[0].bAsked && !Named[1].bAsked) ||
      hasUncompilableErrors(Context) || Repeated.repeated(Result))
    return;

  const QualType Type = Context.getCanonicalType(
      (bPointer ? Target->getType()->getPointeeType() : Target->getType())
          .getUnqualifiedType());
  // (An operator of a base, of a variant that others are made of: what the
  // target is.)
  const Expr *Written = Target->IgnoreParenImpCasts();
  const QualType Whole = Context.getCanonicalType(
      (Written->getType()->isPointerType() ? Written->getType()->getPointeeType()
                                           : Written->getType())
          .getUnqualifiedType());
  const auto Matches = [&](llvm::ArrayRef<StringRef> Names) {
    return !Names.empty() && (matchesTypeName(Type, Names, Context) ||
                              matchesTypeName(Whole, Names, Context));
  };
  // What a trivial assignment copies into itself is as it was.
  const bool bSame =
      !Method->isTrivial() &&
      Context.hasSameUnqualifiedType(Type, Source->getType());
  EOwnerKind Kind = ownerKindOf(Type, Context);
  if (Kind == EOwnerKind::None)
    Kind = ownerKindOf(Whole, Context);
  const bool bShared =
      Kind == EOwnerKind::Shared || Kind == EOwnerKind::SharedBuffer;
  bool bOwner =
      bShared || Kind == EOwnerKind::Unique || Kind == EOwnerKind::Buffer;
  bool bHolder = !bOwner && Matches(ValueHolderTypes);
  if ((bOwner || bHolder) && Matches(SourceFirstTypes))
    bOwner = bHolder = false;
  if (!bSame && !bOwner && !bHolder)
    return;

  enum class EFound { Nothing, Itself, OldValue };
  EFound Found = EFound::Nothing;
  for (const auto &[To, From, bAsked] : Named) {
    if (!bAsked)
      continue;
    if (bSame && sameObject(To, From))
      Found = EFound::Itself;
    else if ((bOwner || bHolder) && inOldValue(To, From, bHolder))
      Found = EFound::OldValue;
    else
      continue;
    const FunctionDecl *Function = functionOf(Call, Context);
    const auto Still = [&](const CPlace &Place) {
      return llvm::all_of(Place.Through, [&](const auto &Each) {
        return Function && stillNames(Each.first, Place, Each.second, Function,
                                      Call, Named[0].From.Calls, Context);
      });
    };
    if (!Still(To) || !Still(From) ||
        (Found == EFound::OldValue && bShared &&
         (!Function || givenBefore(Function, To, Call, Context)))) {
      Found = EFound::Nothing;
      continue;
    }
    break;
  }
  if (Found == EFound::Nothing)
    return;
  // What a template is instantiated as, not the template, and what runs.
  const DynTypedNode Node = DynTypedNode::create(*Call);
  if (isInTemplatePattern(Node, Context) ||
      isInUnevaluatedOperand(Node, Context) ||
      isInDiscardedBranch(Node, Context))
    return;
  const SourceLocation Loc =
      reportLocation(Source->getBeginLoc(), *Result.SourceManager);
  if (Loc.isInvalid())
    return;
  if (Found == EFound::Itself)
    diag(Loc, "%0 is moved into itself, which a move assignment doesn't "
              "expect: what it holds can be lost, or read after it has ended")
        << nameOf(Target);
  else
    diag(Loc, "the source of this move is in what %0 %select{holds|owns}1, "
              "which the assignment %select{ends before it reads the source|"
              "can end before it reads the source: this is right only while "
              "another owner keeps the old object alive}2; move the source to a "
              "local first, and assign that")
        << nameOf(Target) << bOwner << bShared;
}

} // namespace clang::tidy::malterlib
